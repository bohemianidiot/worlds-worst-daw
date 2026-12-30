#include "Workspace.h"
#include "engine/WholeFile.h"

namespace wwd
{
LayoutNode LayoutNode::tabs (juce::StringArray ids, int size, bool grow)
{
    LayoutNode n;
    n.panels = std::move (ids);
    n.size = n.base = size;
    n.grow = grow;
    return n;
}

LayoutNode LayoutNode::split (Kind kind, std::vector<LayoutNode> children, int size, bool grow)
{
    LayoutNode n;
    n.kind = kind;
    n.children = std::move (children);
    n.size = n.base = size;
    n.grow = grow;
    return n;
}

bool LayoutNode::operator== (const LayoutNode& o) const
{
    return kind == o.kind && panels == o.panels && selected == o.selected && children == o.children && size == o.size
           && base == o.base && grow == o.grow;
}

bool Layout::operator== (const Layout& o) const
{
    return docked == o.docked && floats == o.floats && popOuts == o.popOuts && collapsed == o.collapsed && lastPlace == o.lastPlace
        && inner == o.inner;
}

namespace
{
using Path = std::vector<int>;

void collectIds (const LayoutNode& n, juce::StringArray& out)
{
    out.addArray (n.panels);
    for (const auto& c : n.children)
        collectIds (c, out);
}

juce::StringArray idsOf (const LayoutNode& n)
{
    juce::StringArray out;
    collectIds (n, out);
    return out;
}

/** The path to the tab group holding `id`. */
std::optional<Path> pathTo (const LayoutNode& n, const juce::String& id, Path path = {})
{
    if (! n.isSplit())
        return n.panels.contains (id) ? std::optional<Path> (path) : std::nullopt;
    for (int i = 0; i < (int) n.children.size(); ++i)
    {
        path.push_back (i);
        if (auto found = pathTo (n.children[(size_t) i], id, path))
            return found;
        path.pop_back();
    }
    return std::nullopt;
}

LayoutNode& at (LayoutNode& root, const Path& path)
{
    auto* n = &root;
    for (auto i : path)
        n = &n->children[(size_t) i];
    return *n;
}

const LayoutNode& at (const LayoutNode& root, const Path& path)
{
    return at (const_cast<LayoutNode&> (root), path);
}

/** Without `ids`, and normalised: nothing when nothing is left. A one-child split becomes its child, in its place. */
std::optional<LayoutNode> without (const LayoutNode& n, const juce::StringArray& ids)
{
    if (! n.isSplit())
    {
        auto out = n;
        const auto shown = n.panels[n.selected];
        out.panels.clear();
        for (const auto& p : n.panels)
            if (! ids.contains (p))
                out.panels.addIfNotAlreadyThere (p);
        if (out.panels.isEmpty())
            return std::nullopt;
        out.selected = std::max (0, out.panels.indexOf (shown));
        return out;
    }

    auto out = n;
    out.children.clear();
    for (const auto& c : n.children)
        if (auto kept = without (c, ids))
            out.children.push_back (std::move (*kept));
    if (out.children.empty())
        return std::nullopt;
    if (out.children.size() == 1)
    {
        auto only = std::move (out.children.front());
        only.size = n.size;
        only.base = n.base;
        only.grow = n.grow;
        return only;
    }
    return out;
}

/** A float's or pop-out's node is one tab group. */
LayoutNode asTabs (const LayoutNode& n)
{
    if (! n.isSplit())
        return n;
    return LayoutNode::tabs (idsOf (n));
}

juce::String shownOf (const LayoutNode& tabs) { return tabs.panels[juce::jlimit (0, std::max (0, tabs.panels.size() - 1), tabs.selected)]; }

/** Drops ids already `seen` (adding the rest), keeping which one shows. */
void keepFirst (LayoutNode& n, juce::StringArray& seen)
{
    if (n.isSplit())
    {
        for (auto& c : n.children)
            keepFirst (c, seen);
        return;
    }
    const auto shown = shownOf (n);
    juce::StringArray kept;
    for (const auto& p : n.panels)
        if (! seen.contains (p))
        {
            kept.add (p);
            seen.add (p);
        }
    n.panels = kept;
    n.selected = std::max (0, kept.indexOf (shown));
}

juce::String firstId (const LayoutNode& n) { return n.isSplit() ? firstId (n.children.front()) : shownOf (n); }
juce::String lastId (const LayoutNode& n) { return n.isSplit() ? lastId (n.children.back()) : shownOf (n); }

bool isRowSide (DockSide s) { return s == DockSide::left || s == DockSide::right; }
bool isBefore (DockSide s) { return s == DockSide::left || s == DockSide::top; }

// Two halves of a new split, as weights.
constexpr int halfWeight = 100;
} // namespace

Layout::Where Layout::where (const juce::String& id) const
{
    if (docked.has_value() && pathTo (*docked, id))
        return Where::docked;
    for (const auto& f : floats)
        if (f.node.panels.contains (id))
            return Where::floating;
    for (const auto& p : popOuts)
        if (p.node.panels.contains (id))
            return Where::poppedOut;
    return Where::closed;
}

juce::StringArray Layout::panelIds() const
{
    juce::StringArray out;
    if (docked.has_value())
        collectIds (*docked, out);
    for (const auto* placed : { &floats, &popOuts })
        for (const auto& p : *placed)
            out.addArray (p.node.panels);
    return out;
}

const LayoutNode* Layout::groupOf (const juce::String& id) const
{
    if (docked.has_value())
        if (const auto path = pathTo (*docked, id))
            return &at (*docked, *path);
    for (const auto* placed : { &floats, &popOuts })
        for (const auto& p : *placed)
            if (p.node.panels.contains (id))
                return &p.node;
    return nullptr;
}

namespace
{
/** Each float and pop-out as `clean` leaves it; those it leaves empty go. */
void prunePlaced (Layout& layout, const std::function<std::optional<LayoutNode> (const LayoutNode&)>& clean)
{
    for (auto* placed : { &layout.floats, &layout.popOuts })
        for (auto it = placed->begin(); it != placed->end();)
            if (auto kept = clean (it->node))
                (it++)->node = *kept;
            else
                it = placed->erase (it);
}

/** `ids` taken out of `layout` as one tab group (keeping which of them was shown), and where each docked one was. */
LayoutNode take (Layout& layout, const juce::StringArray& ids)
{
    auto moving = LayoutNode::tabs (ids);
    if (const auto* group = layout.groupOf (ids[0]))
        moving.selected = std::max (0, ids.indexOf (shownOf (*group)));

    if (layout.docked.has_value())
    {
        for (const auto& id : ids)
        {
            const auto path = pathTo (*layout.docked, id);
            if (! path)
                continue;
            const auto& group = at (*layout.docked, *path);
            juce::StringArray others;
            for (const auto& p : group.panels)
                if (! ids.contains (p))
                    others.add (p);
            if (! others.isEmpty())
            {
                layout.lastPlace[id] = { others.contains (shownOf (group)) ? shownOf (group) : others[0], DockSide::centre, 0, 0, true };
                continue;
            }
            // Beside the next sibling (on its near side), else the one before (on its far side), at the size it had.
            auto place = *path;
            layout.lastPlace.erase (id);
            while (! place.empty())
            {
                const auto index = place.back();
                place.pop_back();
                const auto& parent = at (*layout.docked, place);
                const auto& self = parent.children[(size_t) index];
                const auto row = parent.kind == LayoutNode::Kind::row;
                // A sibling made only of panels that move too doesn't count.
                const auto usable = [&] (const LayoutNode& n)
                {
                    const auto all = idsOf (n);
                    return std::any_of (all.begin(), all.end(), [&] (const auto& p) { return ! ids.contains (p); });
                };
                const auto remember = [&] (int sibling, const juce::String& beside, DockSide side)
                {
                    auto siblingPath = place;
                    siblingPath.push_back (sibling);
                    const auto up = (int) pathTo (*layout.docked, beside)->size() - (int) siblingPath.size();
                    layout.lastPlace[id] = { beside, side, up, self.size, self.grow };
                };
                if (index + 1 < (int) parent.children.size() && usable (parent.children[(size_t) index + 1]))
                {
                    remember (index + 1, firstId (parent.children[(size_t) index + 1]), row ? DockSide::left : DockSide::top);
                    break;
                }
                if (index > 0 && usable (parent.children[(size_t) index - 1]))
                {
                    remember (index - 1, lastId (parent.children[(size_t) index - 1]), row ? DockSide::right : DockSide::bottom);
                    break;
                }
            }
        }
        auto kept = without (*layout.docked, ids);
        layout.docked = kept;
    }

    prunePlaced (layout, [&ids] (const LayoutNode& n) { return without (n, ids); });
    return moving;
}

/** `moving` beside the node at `path` in `root`: at `remembered`'s size, else taking half of the node's room. */
void insertBeside (LayoutNode& root, const Path& path, LayoutNode moving, DockSide side, const LastPlace* remembered = nullptr)
{
    const auto kind = isRowSide (side) ? LayoutNode::Kind::row : LayoutNode::Kind::column;
    if (! path.empty())
    {
        auto parentPath = path;
        const auto index = parentPath.back();
        parentPath.pop_back();
        auto& parent = at (root, parentPath);
        if (parent.kind == kind)
        {
            auto& target = parent.children[(size_t) index];
            if (remembered != nullptr && remembered->size > 0)
            {
                moving.size = moving.base = remembered->size;
                moving.grow = remembered->grow;
            }
            else
            {
                const auto half = target.size / 2;
                moving.size = moving.base = half;
                moving.grow = target.grow;
                target.size -= half;
            }
            parent.children.insert (parent.children.begin() + index + (isBefore (side) ? 0 : 1), std::move (moving));
            return;
        }
    }
    auto& target = at (root, path);
    auto old = target;
    old.size = old.base = halfWeight;
    old.grow = true;
    const auto keep = remembered != nullptr && remembered->size > 0;
    moving.size = moving.base = keep ? remembered->size : halfWeight;
    moving.grow = keep ? remembered->grow : true;
    auto wrapper = LayoutNode::split (kind, isBefore (side) ? std::vector<LayoutNode> { moving, old } : std::vector<LayoutNode> { old, moving });
    wrapper.size = target.size;
    wrapper.base = target.base;
    wrapper.grow = target.grow;
    target = std::move (wrapper);
}

/** Along a whole outer edge of `root`. */
void insertAtEdge (std::optional<LayoutNode>& root, LayoutNode moving, DockSide side, int size)
{
    if (! root.has_value())
    {
        root = std::move (moving);
        return;
    }
    const auto kind = isRowSide (side) ? LayoutNode::Kind::row : LayoutNode::Kind::column;
    moving.size = moving.base = size > 0 ? size : isRowSide (side) ? edgeDockWidth : edgeDockHeight;
    moving.grow = false;
    if (root->kind != kind)
    {
        auto old = std::move (*root);
        old.size = old.base = halfWeight;
        old.grow = true;
        root = LayoutNode::split (kind, { std::move (old) });
    }
    root->children.insert (isBefore (side) ? root->children.begin() : root->children.end(), std::move (moving));
}
} // namespace

std::optional<Layout> Layout::dock (const juce::StringArray& ids, const juce::String& target, DockSide side, int size) const
{
    if (ids.isEmpty() || ids.contains (target) || (target.isEmpty() && side == DockSide::centre))
        return std::nullopt;
    const auto targetWhere = target.isEmpty() ? Where::docked : where (target);
    if (targetWhere == Where::closed || (targetWhere != Where::docked && side != DockSide::centre))
        return std::nullopt;

    auto out = *this;
    auto moving = take (out, ids);
    if (target.isEmpty())
        insertAtEdge (out.docked, std::move (moving), side, size);
    else if (side == DockSide::centre)
    {
        auto& group = const_cast<LayoutNode&> (*out.groupOf (target));
        group.panels.addArray (moving.panels);
        group.selected = group.panels.indexOf (moving.panels[moving.selected]);
    }
    else
        insertBeside (*out.docked, *pathTo (*out.docked, target), std::move (moving), side);
    return out.normalised();
}

std::optional<Layout> Layout::dockBetween (const juce::StringArray& ids, const juce::String& before, const juce::String& after) const
{
    if (ids.contains (before) || ids.contains (after) || where (before) != Where::docked || where (after) != Where::docked)
        return std::nullopt;
    auto out = *this;
    auto moving = take (out, ids);
    // Their nearest common split, and the child of it that holds `before`: the new group goes right after that child.
    const auto a = *pathTo (*out.docked, before), b = *pathTo (*out.docked, after);
    size_t common = 0;
    while (common < a.size() && common < b.size() && a[common] == b[common])
        ++common;
    if (common == a.size() || common == b.size())
        return std::nullopt;   // the same group
    const std::vector<int> child (a.begin(), a.begin() + (long) common + 1);
    std::vector<int> split (a.begin(), a.begin() + (long) common);
    // A share of the room of its own, as a grow child the size of the others' average (or half a weight when none
    // grows): the neighbours keep theirs.
    auto& parent = at (*out.docked, split);
    int total = 0, growing = 0;
    for (const auto& c : parent.children)
        if (c.grow)
        {
            total += c.size;
            ++growing;
        }
    moving.size = moving.base = growing > 0 ? total / growing : halfWeight;
    moving.grow = true;
    parent.children.insert (parent.children.begin() + child.back() + 1, std::move (moving));
    return out.normalised();
}

namespace
{
/** `ids` back at `place`, or nothing when its panel isn't docked any more (or moves with them). */
std::optional<Layout> dockAtPlace (const Layout& layout, const juce::StringArray& ids, const LastPlace& place)
{
    if (ids.contains (place.beside) || layout.where (place.beside) != Layout::Where::docked)
        return std::nullopt;
    if (place.side == DockSide::centre)
        return layout.dock (ids, place.beside, place.side);
    auto out = layout;
    auto moving = take (out, ids);
    auto path = pathTo (*out.docked, place.beside);
    path->resize (path->size() - (size_t) juce::jlimit (0, (int) path->size(), place.up));
    insertBeside (*out.docked, *path, std::move (moving), place.side, &place);
    return out.normalised();
}
} // namespace

Layout Layout::floatAt (const juce::StringArray& ids, juce::Rectangle<int> bounds) const
{
    auto out = *this;
    auto moving = take (out, ids);
    out.floats.push_back ({ std::move (moving), bounds });
    return out.normalised();
}

Layout Layout::popOut (const juce::StringArray& ids, juce::Rectangle<int> bounds) const
{
    auto out = *this;
    auto moving = take (out, ids);
    out.popOuts.push_back ({ std::move (moving), bounds });
    return out.normalised();
}

Layout Layout::close (const juce::String& id) const
{
    auto out = *this;
    take (out, { id });
    out.collapsed.erase (id);
    return out.normalised();
}

Layout Layout::reopen (const juce::String& id, juce::Rectangle<int> fallback) const
{
    if (contains (id))
        return select (id).collapse (id, false).raise (id);

    if (const auto place = lastPlace.find (id); place != lastPlace.end())
        if (auto back = dockAtPlace (*this, { id }, place->second))
            return *back;
    if (! docked.has_value())
        return *dock ({ id }, {}, DockSide::left);
    return floatAt ({ id }, fallback);
}

Layout Layout::dockBack (const juce::String& id) const
{
    const auto* group = groupOf (id);
    const auto place = lastPlace.find (id);
    if (group == nullptr || where (id) == Where::docked)
        return *this;
    const auto ids = group->panels;
    if (place != lastPlace.end())
        if (auto out = dockAtPlace (*this, ids, place->second))
            return *out;
    if (! docked.has_value())
        return *dock (ids, {}, DockSide::left);
    // Its place is gone: along the bottom of the window, where nothing else is lost under it.
    return *dock (ids, {}, DockSide::bottom);
}

Layout Layout::collapse (const juce::String& id, bool on) const
{
    auto out = *this;
    if (on && contains (id))
        out.collapsed.insert (id);
    else
        out.collapsed.erase (id);
    return out;
}

Layout Layout::select (const juce::String& id) const
{
    auto out = *this;
    if (auto* group = const_cast<LayoutNode*> (out.groupOf (id)))
        group->selected = group->panels.indexOf (id);
    return out;
}

Layout Layout::raise (const juce::String& id) const
{
    auto out = *this;
    const auto it = std::find_if (out.floats.begin(), out.floats.end(), [&] (const auto& f) { return f.node.panels.contains (id); });
    if (it != out.floats.end())
        std::rotate (it, it + 1, out.floats.end());
    return out;
}

Layout Layout::move (const juce::String& id, juce::Rectangle<int> bounds) const
{
    auto out = *this;
    for (auto* placed : { &out.floats, &out.popOuts })
        for (auto& p : *placed)
            if (p.node.panels.contains (id))
                p.bounds = bounds;
    return out;
}

namespace
{
/** The child after `divider` that is shown (has an extent): the other side of that divider. */
int nextShown (int divider, const std::vector<int>& extents)
{
    auto next = divider + 1;
    while (next < (int) extents.size() && extents[(size_t) next] <= 0)
        ++next;
    return next;
}
} // namespace

Layout Layout::resize (const std::vector<int>& path, int divider, int delta, const std::vector<int>& extents) const
{
    auto out = *this;
    if (! out.docked.has_value())
        return out;
    auto& split = at (*out.docked, path);
    const auto n = (int) split.children.size();
    if (divider < 0 || divider >= n || (int) extents.size() != n)
        return out;
    const auto next = nextShown (divider, extents);
    if (next >= n)
        return out;

    for (int i = 0; i < n; ++i)
        if (split.children[(size_t) i].grow && extents[(size_t) i] > 0)
            split.children[(size_t) i].size = extents[(size_t) i];
    auto& a = split.children[(size_t) divider];
    auto& b = split.children[(size_t) next];
    if (! a.grow || b.grow)
        a.size = std::max (1, a.size + delta);
    if (a.grow || ! b.grow)
        b.size = std::max (1, b.size - delta);
    return out;
}

Layout Layout::restoreSizes (const std::vector<int>& path, int divider, const std::vector<int>& extents) const
{
    auto out = *this;
    if (! out.docked.has_value())
        return out;
    auto& split = at (*out.docked, path);
    const auto n = (int) split.children.size();
    if (divider < 0 || divider >= n || (int) extents.size() != n || nextShown (divider, extents) >= n)
        return out;
    auto& a = split.children[(size_t) divider];
    auto& b = split.children[(size_t) nextShown (divider, extents)];
    if (a.grow && b.grow && a.base > 0 && b.base > 0)
    {
        // Grow sizes may have been re-based in px: share the two's room in their base proportion.
        const auto total = a.size + b.size;
        a.size = juce::roundToInt ((double) total * a.base / (a.base + b.base));
        b.size = total - a.size;
        return out;
    }
    for (auto* c : { &a, &b })
        if (! c->grow && c->base > 0)
            c->size = c->base;
    return out;
}

Layout Layout::normalised() const
{
    auto out = *this;
    juce::StringArray seen;   // every id once: the first place it appears wins
    const auto clean = [&seen] (LayoutNode n) { keepFirst (n, seen); return without (n, {}); };
    if (out.docked.has_value())
        out.docked = clean (*out.docked);
    prunePlaced (out, [&clean] (const LayoutNode& n) { return clean (asTabs (n)); });
    for (auto it = out.collapsed.begin(); it != out.collapsed.end();)
        it = out.contains (*it) ? std::next (it) : out.collapsed.erase (it);
    return out;
}

// ---------------------------------------------------------------------------------------------------------------------
namespace
{
struct Arranger
{
    int gap;
    std::set<juce::String> collapsed;
    const std::function<PanelInfo (const juce::String&)>& info;
    Arrangement out;

    bool shows (const LayoutNode& n) const
    {
        if (n.isSplit())
            return std::any_of (n.children.begin(), n.children.end(), [this] (const auto& c) { return shows (c); });
        return std::any_of (n.panels.begin(), n.panels.end(), [this] (const auto& p) { return info (p).known; });
    }

    juce::String shown (const LayoutNode& tabs) const
    {
        const auto selected = shownOf (tabs);
        if (info (selected).known)
            return selected;
        for (const auto& p : tabs.panels)
            if (info (p).known)
                return p;
        return {};
    }

    /** A panel's minimum, where a size its content sets wins. */
    juce::Point<int> smallest (const juce::String& id) const
    {
        const auto i = info (id);
        return { i.measuredWidth > 0 ? i.measuredWidth : i.minimum.x, i.measuredHeight > 0 ? i.measuredHeight : i.minimum.y };
    }

    bool isCollapsed (const LayoutNode& n) const { return ! n.isSplit() && collapsed.count (shown (n)) > 0; }

    /** A row of a column with everything in it folded: one strip, their headers side by side. */
    bool isStrip (const LayoutNode& n) const
    {
        return n.kind == LayoutNode::Kind::row && shows (n)
               && std::all_of (n.children.begin(), n.children.end(), [this] (const auto& c) { return ! shows (c) || isCollapsed (c); });
    }

    /** What a folded child takes along its parent, or 0. */
    int folded (const LayoutNode& n, bool inRow) const
    {
        if (isCollapsed (n))
            return info (shown (n)).collapsedDepth;
        int depth = 0;
        if (! inRow && isStrip (n))
            for (const auto& c : n.children)
                if (shows (c))
                    depth = std::max (depth, info (shown (c)).collapsedDepth);
        return depth;
    }

    int minimum (const LayoutNode& n, bool width) const
    {
        if (! n.isSplit())
        {
            if (isCollapsed (n))
                return info (shown (n)).collapsedDepth;
            const auto m = smallest (shown (n));
            return width ? m.x : m.y;
        }
        const auto along = (n.kind == LayoutNode::Kind::row) == width;
        int total = 0, count = 0;
        for (const auto& c : n.children)
            if (shows (c))
            {
                const auto m = minimum (c, width);
                total = along ? total + m : std::max (total, m);
                ++count;
            }
        return along ? total + gap * std::max (0, count - 1) : total;
    }

    /** A size the content sets along this axis, or 0. */
    int measured (const LayoutNode& n, bool width) const
    {
        if (! n.isSplit())
        {
            const auto i = info (shown (n));
            return width ? i.measuredWidth : i.measuredHeight;
        }
        const auto along = (n.kind == LayoutNode::Kind::row) == width;
        int total = 0, count = 0;
        for (const auto& c : n.children)
            if (shows (c))
            {
                const auto m = measured (c, width);
                if (m <= 0)
                    return 0;
                total = along ? total + m : std::max (total, m);
                ++count;
            }
        return along ? total + gap * std::max (0, count - 1) : total;
    }

    void place (const LayoutNode& n, juce::Rectangle<int> area, Path path, std::vector<Side> sides, bool sideways)
    {
        if (! n.isSplit())
        {
            Arrangement::Group g { shown (n), area, isCollapsed (n), sideways && isCollapsed (n), std::move (sides) };
            if (! g.collapsed)
            {
                const auto m = smallest (g.shown);
                out.fits = out.fits && area.getWidth() >= m.x && area.getHeight() >= m.y;
            }
            out.groups.push_back (std::move (g));
            return;
        }

        const auto row = n.kind == LayoutNode::Kind::row, strip = ! path.empty() && isStrip (n);   // a strip's headers share its width
        std::vector<int> shownChildren;
        for (int i = 0; i < (int) n.children.size(); ++i)
            if (shows (n.children[(size_t) i]))
                shownChildren.push_back (i);
        const auto count = (int) shownChildren.size();
        if (count == 0)
            return;

        // Each shown child's wanted extent, its minimum, and whether it shares the rest.
        struct Item { double wanted, minimum, extent = 0; bool grow, fixedByContent; };
        std::vector<Item> items;
        for (auto i : shownChildren)
        {
            const auto& c = n.children[(size_t) i];
            const auto fold = strip ? 0 : folded (c, row);
            const auto byContent = ! strip && (fold > 0 || measured (c, row) > 0);
            const auto content = fold > 0 ? fold : measured (c, row);
            const auto grow = c.grow && ! byContent;
            items.push_back ({ (double) (byContent ? content : grow ? std::max (c.size, 1) : c.size),
                               (double) (byContent ? content : minimum (c, row)), 0, grow, byContent });
        }

        const auto available = (double) ((row ? area.getWidth() : area.getHeight()) - gap * (count - 1));
        // Shares `room` among `pool` by weight, none below its minimum (those take their minimum and leave the pool).
        const auto share = [&items] (std::vector<size_t> pool, double room)
        {
            for (bool again = true; again && ! pool.empty();)
            {
                again = false;
                double weights = 0;
                for (auto i : pool)
                    weights += items[i].wanted;
                for (auto it = pool.begin(); it != pool.end(); ++it)
                    if (const auto e = weights > 0 ? room * items[*it].wanted / weights : 0.0; e < items[*it].minimum)
                    {
                        items[*it].extent = items[*it].minimum;
                        room -= items[*it].minimum;
                        pool.erase (it);
                        again = true;
                        break;
                    }
                if (! again)
                    for (auto i : pool)
                        items[i].extent = weights > 0 ? room * items[i].wanted / weights : 0.0;
            }
        };

        std::vector<size_t> growing, fixed;
        double fixedSum = 0, growMinimum = 0;
        for (size_t i = 0; i < items.size(); ++i)
        {
            if (items[i].grow)
            {
                growing.push_back (i);
                growMinimum += items[i].minimum;
            }
            else
            {
                if (! items[i].fixedByContent)
                    fixed.push_back (i);
                items[i].wanted = std::max (items[i].wanted, items[i].minimum);   // nothing below its minimum
                fixedSum += items[i].wanted;
                items[i].extent = items[i].wanted;
            }
        }

        if (available - fixedSum >= growMinimum)
        {
            share (growing, available - fixedSum);
            if (growing.empty())
            {
                // Nothing grows: the last child that may takes the slack, so no hole is left.
                for (auto i = items.size(); i-- > 0;)
                    if (! items[i].fixedByContent)
                    {
                        items[i].extent += available - fixedSum;
                        break;
                    }
            }
        }
        else
        {
            // Grow children at their minimums, then fixed ones shrink in proportion, none below its minimum.
            for (auto i : growing)
                items[i].extent = items[i].minimum;
            double content = 0;
            for (size_t i = 0; i < items.size(); ++i)
                if (items[i].fixedByContent)
                    content += items[i].wanted;
            share (fixed, available - growMinimum - content);
        }

        double total = 0;
        for (const auto& item : items)
            total += item.extent;
        out.fits = out.fits && total <= available + 0.5;

        // Places, rounded so the children meet exactly.
        double at = row ? area.getX() : area.getY();
        std::vector<juce::Rectangle<int>> boxes;
        std::vector<int> extents (n.children.size(), 0);
        for (size_t k = 0; k < items.size(); ++k)
        {
            const auto from = juce::roundToInt (at);
            const auto to = k + 1 == items.size() ? (row ? area.getRight() : area.getBottom()) : juce::roundToInt (at + items[k].extent);
            boxes.push_back (row ? juce::Rectangle<int> (from, area.getY(), std::max (0, to - from), area.getHeight())
                                 : juce::Rectangle<int> (area.getX(), from, area.getWidth(), std::max (0, to - from)));
            extents[(size_t) shownChildren[k]] = boxes.back().getWidth() * (row ? 1 : 0) + boxes.back().getHeight() * (row ? 0 : 1);
            at += items[k].extent + gap;
        }

        for (size_t k = 0; k < items.size(); ++k)
        {
            auto childSides = sides;
            if (k + 1 < items.size())
            {
                childSides.push_back (row ? Side::right : Side::bottom);
                const auto& a = boxes[k];
                const auto& b = boxes[k + 1];
                const auto between = row ? juce::Rectangle<int> (a.getRight(), area.getY(), b.getX() - a.getRight(), area.getHeight())
                                         : juce::Rectangle<int> (area.getX(), a.getBottom(), area.getWidth(), b.getY() - a.getBottom());
                out.gaps.push_back ({ path, shownChildren[k], shownChildren[k + 1], row, between });
                if (! strip && ! items[k].fixedByContent && ! items[k + 1].fixedByContent)
                    out.dividers.push_back ({ path, shownChildren[k], row, between, extents });
            }
            auto childPath = path;
            childPath.push_back (shownChildren[k]);
            place (n.children[(size_t) shownChildren[k]], boxes[k], std::move (childPath), std::move (childSides), row && ! strip);
        }
    }
};
} // namespace

Arrangement arrange (const LayoutNode& tree, juce::Rectangle<int> area, int gap, const std::set<juce::String>& collapsed,
                     const std::function<PanelInfo (const juce::String&)>& info)
{
    std::set<juce::String> squeezed;
    for (;;)
    {
        auto all = collapsed;
        all.insert (squeezed.begin(), squeezed.end());
        Arranger a { gap, all, info, {} };
        if (a.shows (tree))
            a.place (tree, area, {}, {}, false);
        a.out.squeezed = squeezed;
        if (a.out.fits)
            return a.out;
        // Too small: collapse the last group (in tree order) that isn't yet.
        const auto last = std::find_if (a.out.groups.rbegin(), a.out.groups.rend(), [] (const auto& g) { return ! g.collapsed; });
        if (last == a.out.groups.rend() || std::next (last) == a.out.groups.rend())
            return a.out;   // never the only one left: it gets what there is
        squeezed.insert (last->shown);
    }
}

std::pair<juce::String, juce::String> gapNeighbours (const LayoutNode& tree, const Arrangement::Gap& gap, const juce::StringArray& except)
{
    const auto& split = at (tree, gap.path);
    const auto first = [&] (const LayoutNode& child)
    {
        for (const auto& id : idsOf (child))
            if (! except.contains (id))
                return id;
        return juce::String();
    };
    return { first (split.children[(size_t) gap.before]), first (split.children[(size_t) gap.after]) };
}

juce::Rectangle<int> dropBoxOf (juce::Rectangle<int> panel)
{
    return panel.reduced (panel.getWidth() / 6, panel.getHeight() / 6);
}

juce::Rectangle<int> dropCentreOf (juce::Rectangle<int> box)
{
    return box.reduced (box.getWidth() / 4, box.getHeight() / 4);
}

std::optional<DockSide> dropZoneAt (juce::Rectangle<int> panel, juce::Point<int> p)
{
    const auto box = dropBoxOf (panel);
    if (! box.contains (p))
        return std::nullopt;
    if (dropCentreOf (box).contains (p))
        return DockSide::centre;
    // Which side of the diagonals: the pointer's offset from the centre, in halves of the box.
    const auto u = (float) (p.x - box.getCentreX()) / (float) std::max (1, box.getWidth() / 2);
    const auto v = (float) (p.y - box.getCentreY()) / (float) std::max (1, box.getHeight() / 2);
    if (std::abs (u) > std::abs (v))
        return u < 0 ? DockSide::left : DockSide::right;
    return v < 0 ? DockSide::top : DockSide::bottom;
}

std::optional<DockSide> edgeBandAt (juce::Rectangle<int> area, int depth, juce::Point<int> p)
{
    if (! area.contains (p))
        return std::nullopt;
    const std::pair<int, DockSide> edges[] { { p.x - area.getX(), DockSide::left }, { area.getRight() - 1 - p.x, DockSide::right },
                                             { p.y - area.getY(), DockSide::top }, { area.getBottom() - 1 - p.y, DockSide::bottom } };
    const auto nearest = *std::min_element (std::begin (edges), std::end (edges), [] (auto& a, auto& b) { return a.first < b.first; });
    if (nearest.first >= depth)
        return std::nullopt;
    return nearest.second;
}

juce::Rectangle<int> snapped (juce::Rectangle<int> moving, juce::Rectangle<int> area, const std::vector<juce::Rectangle<int>>& others,
                              int distance)
{
    std::vector<int> xs { area.getX(), area.getRight() }, ys { area.getY(), area.getBottom() };
    for (const auto& o : others)
    {
        xs.insert (xs.end(), { o.getX(), o.getRight() });
        ys.insert (ys.end(), { o.getY(), o.getBottom() });
    }
    // The smallest move that puts either edge on a line, if any is within reach.
    const auto nudge = [distance] (const std::vector<int>& lines, int low, int high)
    {
        auto best = distance + 1;
        for (auto line : lines)
            for (auto edge : { low, high })
                if (std::abs (line - edge) < std::abs (best))
                    best = line - edge;
        return std::abs (best) <= distance ? best : 0;
    };
    return moving.translated (nudge (xs, moving.getX(), moving.getRight()), nudge (ys, moving.getY(), moving.getBottom()));
}

juce::Rectangle<int> placeOnDisplays (juce::Rectangle<int> bounds, const juce::Array<juce::Rectangle<int>>& displays, juce::Rectangle<int> fallback)
{
    for (const auto& d : displays)
        if (d.contains (bounds.getCentre()) && d.contains (bounds.getPosition()))   // its header (the way to move it) is on screen
            return bounds;
    return fallback.withSizeKeepingCentre (std::min (bounds.getWidth(), fallback.getWidth()), std::min (bounds.getHeight(), fallback.getHeight()));
}

// ---------------------------------------------------------------------------------------------------------------------
namespace layoutFile
{
namespace
{
const char* sideName (DockSide s)
{
    switch (s)
    {
        case DockSide::left:   return "left";
        case DockSide::right:  return "right";
        case DockSide::top:    return "top";
        case DockSide::bottom: return "bottom";
        default:               return "centre";
    }
}

DockSide sideFrom (const juce::String& s)
{
    for (auto side : { DockSide::left, DockSide::right, DockSide::top, DockSide::bottom })
        if (s == sideName (side))
            return side;
    return DockSide::centre;
}

juce::var rect (juce::Rectangle<int> r) { return juce::Array<juce::var> { r.getX(), r.getY(), r.getWidth(), r.getHeight() }; }

juce::Rectangle<int> rectFrom (const juce::var& v)
{
    if (! v.isArray() || v.size() != 4)
        return {};
    return { (int) v[0], (int) v[1], (int) v[2], (int) v[3] };
}

juce::var nodeVar (const LayoutNode& n)
{
    auto* o = new juce::DynamicObject();
    if (n.isSplit())
    {
        juce::Array<juce::var> children;
        for (const auto& c : n.children)
            children.add (nodeVar (c));
        o->setProperty (n.kind == LayoutNode::Kind::row ? "row" : "column", children);
    }
    else
    {
        juce::Array<juce::var> ids;
        for (const auto& p : n.panels)
            ids.add (p);
        o->setProperty ("tabs", ids);
        if (n.selected != 0)
            o->setProperty ("selected", n.selected);
    }
    if (n.size != 0)
        o->setProperty ("size", n.size);
    if (n.base != n.size)
        o->setProperty ("base", n.base);
    if (! n.grow)
        o->setProperty ("grow", false);
    return o;
}

std::optional<LayoutNode> nodeFrom (const juce::var& v)
{
    if (! v.isObject())
        return std::nullopt;
    LayoutNode n;
    if (const auto& tabs = v["tabs"]; tabs.isArray())
    {
        for (const auto& id : *tabs.getArray())
            if (id.toString().isNotEmpty())
                n.panels.add (id.toString());
        n.selected = juce::jlimit (0, std::max (0, n.panels.size() - 1), (int) v.getProperty ("selected", 0));
    }
    else
    {
        const auto row = v["row"].isArray();
        n.kind = row ? LayoutNode::Kind::row : LayoutNode::Kind::column;
        if (const auto* children = (row ? v["row"] : v["column"]).getArray())
            for (const auto& c : *children)
                if (auto child = nodeFrom (c))
                    n.children.push_back (std::move (*child));
    }
    n.size = std::max (0, (int) v.getProperty ("size", 0));
    n.base = std::max (0, (int) v.getProperty ("base", n.size));
    n.grow = (bool) v.getProperty ("grow", true);
    return n;
}
} // namespace

juce::var toVar (const Layout& layout)
{
    auto* o = new juce::DynamicObject();
    if (layout.docked.has_value())
        o->setProperty ("docked", nodeVar (*layout.docked));
    const auto placedVar = [] (const std::vector<PlacedNode>& placed)
    {
        juce::Array<juce::var> out;
        for (const auto& p : placed)
        {
            auto* e = new juce::DynamicObject();
            e->setProperty ("node", nodeVar (p.node));
            e->setProperty ("bounds", rect (p.bounds));
            out.add (e);
        }
        return out;
    };
    juce::Array<juce::var> collapsed;
    for (const auto& id : layout.collapsed)
        collapsed.add (id);
    o->setProperty ("floats", placedVar (layout.floats));
    o->setProperty ("popOuts", placedVar (layout.popOuts));
    o->setProperty ("collapsed", collapsed);
    auto* places = new juce::DynamicObject();
    for (const auto& [id, place] : layout.lastPlace)
    {
        auto* e = new juce::DynamicObject();
        e->setProperty ("beside", place.beside);
        e->setProperty ("side", sideName (place.side));
        if (place.up != 0)
            e->setProperty ("up", place.up);
        if (place.size != 0)
            e->setProperty ("size", place.size);
        if (! place.grow)
            e->setProperty ("grow", false);
        places->setProperty (id, e);
    }
    o->setProperty ("lastPlace", places);
    if (! layout.inner.empty())
    {
        auto* inner = new juce::DynamicObject();
        for (const auto& [id, parts] : layout.inner)
            inner->setProperty (id, juce::JSON::parse (parts));
        o->setProperty ("inner", inner);
    }
    return o;
}

Layout fromVar (const juce::var& v)
{
    Layout layout;
    layout.docked = nodeFrom (v["docked"]);
    for (auto [key, placed] : { std::pair { "floats", &layout.floats }, std::pair { "popOuts", &layout.popOuts } })
        if (const auto* list = v[key].getArray())
            for (const auto& p : *list)
                if (auto node = nodeFrom (p["node"]))
                    placed->push_back ({ *node, rectFrom (p["bounds"]) });
    if (const auto* collapsed = v["collapsed"].getArray())
        for (const auto& id : *collapsed)
            layout.collapsed.insert (id.toString());
    if (const auto* places = v["lastPlace"].getDynamicObject())
        for (const auto& p : places->getProperties())
            layout.lastPlace[p.name.toString()] = { p.value["beside"].toString(), sideFrom (p.value["side"].toString()),
                                                    std::max (0, (int) p.value.getProperty ("up", 0)), std::max (0, (int) p.value.getProperty ("size", 0)),
                                                    (bool) p.value.getProperty ("grow", true) };
    if (const auto* inner = v["inner"].getDynamicObject())
        for (const auto& p : inner->getProperties())
            if (p.value.isObject())
                layout.inner[p.name.toString()] = juce::JSON::toString (p.value, true);
    return layout.normalised();
}
} // namespace layoutFile

// ---------------------------------------------------------------------------------------------------------------------
Layout followEditor (const Layout& layout, const juce::String& editor, bool on)
{
    static const juce::StringArray editors { "devices", "notes", "audio", "beat" };
    const auto* group = layout.groupOf (editor);
    if (! on || group == nullptr)
        return layout;
    const auto shown = group->panels[group->selected];
    return shown != editor && editors.contains (shown) ? layout.select (editor) : layout;
}

std::optional<Layout> toggleEditorArea (const Layout& layout)
{
    // Every group showing an editor, so Devices and Notes side by side fold together, and a group an editor only shares
    // (with the arrangement, say) is left alone while it shows something else.
    juce::StringArray area;
    auto fold = false;
    for (const auto* id : { "devices", "notes", "audio" })
        if (const auto* group = layout.groupOf (id))
            if (const auto shown = group->panels[group->selected]; shown == "devices" || shown == "notes" || shown == "audio")
            {
                area.addArray (group->panels);
                fold = fold || layout.collapsed.count (shown) == 0;
            }
    if (area.isEmpty())
        return std::nullopt;
    auto out = layout;
    for (const auto& panel : area)
        out = out.collapse (panel, fold);
    return out;
}

const std::vector<LayoutPreset>& shippedPresets()
{
    // DRAFT contents (docs/systems/workspaces.md "What ships"). Sizes in logical px; grow sizes are proportions.
    static const std::vector<LayoutPreset> presets = []
    {
        using K = LayoutNode::Kind;
        const auto tabs = [] (juce::StringArray ids, int size = 100, bool grow = true) { return LayoutNode::tabs (std::move (ids), size, grow); };
        const auto split = [] (K kind, std::vector<LayoutNode> children, int size = 100, bool grow = true)
        {
            return LayoutNode::split (kind, std::move (children), size, grow);
        };
        const auto top = [&] { return tabs ({ "transport" }, 0, false); };
        const auto sounds = [&] { return tabs ({ "sounds" }, 240, false); };
        // The one editor area along the bottom; a large screen's has Devices beside it.
        const auto editor = [&] (int height) { return tabs ({ "devices", "notes", "audio" }, height, false); };
        const auto devicesAndNotes = [&] { return split (K::row, { tabs ({ "devices" }), tabs ({ "notes", "audio" }) }, 280, false); };
        // Where a panel goes when it shows in a workspace that doesn't start with it.
        const std::map<juce::String, LastPlace> places { { "sounds", { "arrangement", DockSide::left, 0, 240, false } },
                                                         { "notes", { "devices", DockSide::centre } },
                                                         { "audio", { "devices", DockSide::centre } },
                                                         { "beat", { "devices", DockSide::centre } } };
        const auto layout = [&places] (LayoutNode docked, std::set<juce::String> collapsed = {})
        {
            Layout l;
            l.docked = std::move (docked);
            l.collapsed = std::move (collapsed);
            for (const auto& [id, place] : places)
                if (! l.contains (id))
                    l.lastPlace[id] = place;
            return l.normalised();
        };
        // The panel a workspace is about starts with its Properties open.
        const auto about = [] (const char* panel, Layout l)
        {
            l.inner[panel] = juce::JSON::toString (juce::JSON::parse (R"({ "propertiesFolded": false })"), true);
            return l;
        };
        // At a small screen the Notes panel starts with its lanes folded, for an octave of keys.
        const auto lanesFolded = [] (Layout l)
        {
            l.inner["notes"] = juce::JSON::toString (juce::JSON::parse (R"({ "lanesFolded": true, "tools": "left" })"), true);
            return l;
        };
        // Mastering's Devices panel stays on Main.
        const auto onMain = [] (Layout l)
        {
            l.inner["devices"] = juce::JSON::toString (juce::JSON::parse (R"({ "pin": "main" })"), true);
            return l;
        };
        const auto column = [&] (std::vector<LayoutNode> children) { return split (K::column, std::move (children)); };
        const auto row = [&] (std::vector<LayoutNode> children, int size = 100, bool grow = true)
        {
            return split (K::row, std::move (children), size, grow);
        };

        return std::vector<LayoutPreset> {
            { "Arrange",
              lanesFolded (layout (column ({ top(), row ({ sounds(), tabs ({ "arrangement", "mixer" }) }), editor (272) }))),
              about ("arrangement", layout (column ({ top(), row ({ sounds(), tabs ({ "arrangement", "mixer" }) }), devicesAndNotes() }))),
              "Building the song" },
            { "Recording",
              about ("arrangement", layout (column ({ top(), tabs ({ "arrangement" }), tabs ({ "mixer", "devices" }, 260, false) }), { "mixer", "devices" })),
              about ("arrangement", layout (column ({ top(), tabs ({ "arrangement" }), tabs ({ "mixer", "devices" }, 340, false) }))),
              "Tracking and comping" },
            // Beat is what it's about: the arrangement under it shares a tab group with the mixer and the editors.
            { "Beatmaking",
              layout (column ({ top(), row ({ sounds(), column ({ tabs ({ "beat" }, 300), tabs ({ "arrangement", "mixer", "devices", "notes", "audio" }, 180, false) }) }) })),
              layout (column ({ top(), row ({ sounds(), column ({ tabs ({ "beat" }, 200), tabs ({ "arrangement", "mixer" }, 100) }) }), editor (250) })),
              "Beats from sounds" },
            { "Session",
              layout (column ({ top(), row ({ sounds(), tabs ({ "session", "arrangement", "mixer" }) }), editor (250) })),
              // The grid beside the arrangement, so clips drag between them (session.md).
              layout (column ({ top(), row ({ sounds(), tabs ({ "session", "mixer" }, 300), tabs ({ "arrangement" }, 200) }), devicesAndNotes() })),
              "Jamming with clips" },
            { "Mixing",
              layout (column ({ top(), tabs ({ "mixer", "arrangement", "routing" }), tabs ({ "devices" }, 240, false) }), { "devices" }),
              layout (column ({ top(), tabs ({ "arrangement" }, 100), tabs ({ "mixer", "routing" }, 200), tabs ({ "devices" }, 240, false) }), { "devices" }),
              "Balance and effects" },
            // Devices held on Main, the arrangement over it, the mixer's Main strip and loudness at the right.
            { "Mastering",
              onMain (layout (column ({ top(), row ({ column ({ tabs ({ "arrangement" }, 100), tabs ({ "devices" }, 150) }), tabs ({ "mixer" }, 150, false) }) }))),
              onMain (layout (column ({ top(), row ({ column ({ tabs ({ "arrangement" }, 100), tabs ({ "devices" }, 200) }), tabs ({ "mixer" }, 170, false) }) }))),
              "Finishing" },
            // Everything in view, for a large screen: in the + list, not a tab of its own.
            { "Everything",
              layout (column ({ top(),
                                row ({ sounds(), column ({ row ({ tabs ({ "arrangement" }, 300), tabs ({ "beat" }, 200) }), tabs ({ "mixer" }, 260, false) }) }),
                                devicesAndNotes() })),
              std::nullopt, "Every panel at once, for a large screen", false },
        };
    }();
    return presets;
}

// ---------------------------------------------------------------------------------------------------------------------
namespace
{
constexpr int layoutsVersion = 2;   // up when the shipped layouts change (workspaces.md "Keeping one")

/** A layout as far as the user's changes to it go: which tab shows, what's inside a panel and Sounds aside. */
Layout shapeOf (const Layout& from)
{
    auto l = from;
    for (const auto* id : { "sounds", "guide", "look", "settings" })   // no workspace's own
        l = l.close (id);
    l.lastPlace.clear();
    l.inner.clear();
    const std::function<void (LayoutNode&)> first = [&first] (LayoutNode& n)
    {
        n.selected = 0;
        for (auto& child : n.children)
            first (child);
    };
    if (l.docked.has_value())
        first (*l.docked);
    for (auto* placed : { &l.floats, &l.popOuts })
        for (auto& p : *placed)
            first (p.node);
    return l;
}
} // namespace

bool Workspaces::differsFromPreset (int index) const
{
    if (index < 0 || index >= (int) tabs.size())
        return false;
    const auto& tab = tabs[(size_t) index];
    const auto shape = shapeOf (tab.layout);
    auto found = false;
    for (const auto& p : presets())
        if (keyOf (p.name) == keyOf (tab.preset))
        {
            found = true;
            if (shape == shapeOf (p.layout))
                return false;
        }
    for (const auto& p : shippedPresets())   // either size's
        if (keyOf (p.name) == keyOf (tab.preset) && ! hasUserPreset (p.name))
            if (shape == shapeOf (p.layout) || (p.large.has_value() && shape == shapeOf (*p.large)))
                return false;
    return found;
}

bool Workspaces::saveOver (int index)
{
    return index >= 0 && index < (int) tabs.size() && hasUserPreset (tabs[(size_t) index].preset) && saveAsPreset (tabs[(size_t) index].preset, index);
}

Workspaces::Workspaces (juce::File f, std::function<bool()> large) : folder (std::move (f)), isLarge (std::move (large))
{
    const auto v = juce::JSON::parse (folder.getChildFile ("workspaces.json"));
    if (const auto* list = v["tabs"].getArray())
        for (const auto& t : *list)
            tabs.push_back ({ t["name"].toString(), t["preset"].toString(), orArrange (layoutFile::fromVar (t["layout"])) });
    for (const auto& file : folder.getChildFile ("presets").findChildFiles (juce::File::findFiles, false, "*.json"))
    {
        const auto p = juce::JSON::parse (file);
        if (const auto name = p["name"].toString().trim(); name.isNotEmpty() && ! hasUserPreset (name))
            addUser ({ name, orArrange (layoutFile::fromVar (p["layout"])) });
    }
    newLayouts = ! tabs.empty() && (int) v["layouts"] < layoutsVersion;
    if (tabs.empty())
    {
        unreadable = folder.getChildFile ("workspaces.json").existsAsFile();
        mayWrite = setUnreadableAside (folder.getChildFile ("workspaces.json"));
        for (const auto& p : presets())
            if (p.isTab && isShipped (p.name))
                tabs.push_back ({ p.name, p.name, p.layout });
        return;
    }
    // Essentials is Everything now: a tab made from it keeps its layout and resets to that.
    for (auto& t : tabs)
        if (keyOf (t.preset) == keyOf ("Essentials") && ! hasUserPreset (t.preset))
            t.preset = "Everything";
    current = juce::jlimit (0, (int) tabs.size() - 1, (int) v.getProperty ("current", 0));
}

void Workspaces::switchTo (int index)
{
    if (index >= 0 && index < (int) tabs.size())
        current = index;
}

juce::String Workspaces::uniqueName (const juce::String& base) const
{
    const auto taken = [this] (const juce::String& n) { return std::any_of (tabs.begin(), tabs.end(), [&] (const Tab& t) { return t.name == n; }); };
    auto name = base;
    for (int i = 2; taken (name); ++i)
        name = base + " " + juce::String (i);
    return name;
}

void Workspaces::openPreset (const juce::String& name)
{
    if (const auto l = preset (name))
    {
        tabs.push_back ({ uniqueName (name), name, *l });
        current = (int) tabs.size() - 1;
    }
}

void Workspaces::duplicate (int index)
{
    if (index < 0 || index >= (int) tabs.size())
        return;
    auto copy = tabs[(size_t) index];
    copy.name = uniqueName (copy.name);
    tabs.push_back (std::move (copy));
    current = (int) tabs.size() - 1;
}

void Workspaces::rename (int index, const juce::String& name)
{
    if (index >= 0 && index < (int) tabs.size() && name.trim().isNotEmpty())
        tabs[(size_t) index].name = name.trim();
}

bool Workspaces::close (int index)
{
    if (tabs.size() < 2 || index < 0 || index >= (int) tabs.size())
        return false;
    tabs.erase (tabs.begin() + index);
    if (current > index || current == (int) tabs.size())
        --current;
    return true;
}

void Workspaces::move (int from, int to)
{
    const auto n = (int) tabs.size();
    if (from < 0 || from >= n || to < 0 || to >= n || from == to)
        return;
    auto tab = std::move (tabs[(size_t) from]);
    tabs.erase (tabs.begin() + from);
    tabs.insert (tabs.begin() + to, std::move (tab));
    if (current == from)
        current = to;
    else if (from < current && current <= to)
        --current;
    else if (to <= current && current < from)
        ++current;
}

bool Workspaces::reset (int index)
{
    if (index < 0 || index >= (int) tabs.size())
        return false;
    const auto l = preset (tabs[(size_t) index].preset);
    if (! l.has_value())
        return false;
    tabs[(size_t) index].layout = *l;
    return true;
}

Layout Workspaces::withHome (Layout layout, const juce::String& id, const std::optional<Layout>& own)
{
    if (layout.contains (id) || layout.lastPlace.contains (id))
        return layout;
    for (auto from : { own, std::optional (shippedPresets().front().layout) })
        while (from.has_value())
        {
            const auto places = from->close (id).lastPlace;
            const auto place = places.find (id);
            if (place == places.end())
                break;
            const auto& beside = place->second.beside;
            if (layout.where (beside) == Layout::Where::docked)
            {
                layout.lastPlace[id] = place->second;
                return layout;
            }
            if (! from->contains (beside))
                break;
            from = from->close (beside);   // not here: the next neighbour along
        }
    return layout;
}

Layout Workspaces::withHome (const Layout& layout, const juce::String& id) const
{
    return withHome (layout, id, preset (tabs[(size_t) current].preset));
}

juce::StringArray Workspaces::newInPreset (int index) const
{
    const auto& tab = tabs[(size_t) index];
    juce::StringArray ids;
    if (const auto from = preset (tab.preset); from.has_value())
        for (const auto& id : from->panelIds())
            if (! tab.layout.contains (id) && ! tab.layout.lastPlace.contains (id))
                ids.add (id);
    return ids;
}

void Workspaces::addNew (int index)
{
    auto& layout = tabs[(size_t) index].layout;
    const auto from = preset (tabs[(size_t) index].preset);
    const auto ids = newInPreset (index);
    for (const auto& id : ids)
        layout = withHome (layout, id, from).reopen (id, {});
    for (const auto& id : ids)
        if (const auto* group = from->groupOf (id); group->panels[group->selected] == id)
            layout = layout.select (id);   // the one its preset shows, of those that share a place
}

std::vector<LayoutPreset> Workspaces::presets() const
{
    const auto large = isLarge != nullptr && isLarge();
    std::vector<LayoutPreset> out;
    for (const auto& p : shippedPresets())
    {
        const auto mine = std::find_if (user.begin(), user.end(), [&] (const auto& u) { return keyOf (u.name) == keyOf (p.name); });
        auto shipped = p;
        if (large && p.large.has_value())
            shipped.layout = *p.large;
        out.push_back (mine != user.end() ? *mine : shipped);
    }
    for (const auto& u : user)
        if (! isShipped (u.name))
            out.push_back (u);
    return out;
}

std::optional<Layout> Workspaces::preset (const juce::String& name) const
{
    for (const auto& p : presets())
        if (keyOf (p.name) == keyOf (name))
            return p.layout;
    return std::nullopt;
}

bool Workspaces::isShipped (const juce::String& name)
{
    const auto& s = shippedPresets();
    return std::any_of (s.begin(), s.end(), [&] (const auto& p) { return keyOf (p.name) == keyOf (name); });
}

bool Workspaces::hasUserPreset (const juce::String& name) const
{
    return std::any_of (user.begin(), user.end(), [&] (const auto& p) { return keyOf (p.name) == keyOf (name); });
}

juce::String Workspaces::keyOf (const juce::String& name)
{
    return juce::File::createLegalFileName (name.trim()).toLowerCase();
}

juce::File Workspaces::presetFile (const juce::String& name) const
{
    return folder.getChildFile ("presets").getChildFile (juce::File::createLegalFileName (name.trim()) + ".json");
}

bool Workspaces::writePreset (const juce::String& name, const Layout& l) const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("name", name);
    o->setProperty ("layout", layoutFile::toVar (l));
    const auto file = presetFile (name);
    return file.getParentDirectory().createDirectory() && writeWhole (file, juce::JSON::toString (juce::var (o)));
}

void Workspaces::addUser (LayoutPreset p)
{
    const auto at = std::find_if (user.begin(), user.end(), [&] (const auto& u) { return u.name.compareNatural (p.name) > 0; });
    user.insert (at, std::move (p));
}

bool Workspaces::saveAsPreset (const juce::String& name, int index)
{
    const auto n = name.trim();
    if (n.isEmpty() || index < 0 || index >= (int) tabs.size())
        return false;
    if (! writePreset (n, tabs[(size_t) index].layout))
        return false;   // the one it would replace is still there
    std::erase_if (user, [&] (const auto& p) { return keyOf (p.name) == keyOf (n); });   // the same file, written over
    addUser ({ n, tabs[(size_t) index].layout });
    return true;
}

bool Workspaces::renamePreset (const juce::String& from, const juce::String& to)
{
    const auto it = std::find_if (user.begin(), user.end(), [&] (const auto& p) { return p.name == from; });
    const auto n = to.trim();
    if (it == user.end() || n.isEmpty() || (hasUserPreset (n) && keyOf (n) != keyOf (from)))
        return false;
    auto preset = *it;
    preset.name = n;
    if (! writePreset (n, preset.layout))
        return false;   // the old one is still there
    if (keyOf (n) != keyOf (from))   // else the same file, written over
        presetFile (from).deleteFile();
    user.erase (it);
    for (auto& t : tabs)   // tabs made from it reset to it under its new name
        if (t.preset == from)
            t.preset = n;
    addUser (std::move (preset));
    return true;
}

bool Workspaces::deletePreset (const juce::String& name)
{
    const auto it = std::find_if (user.begin(), user.end(), [&] (const auto& p) { return p.name == name; });
    if (it == user.end())
        return false;
    presetFile (name).deleteFile();
    user.erase (it);
    return true;
}

void Workspaces::restoreShipped()
{
    for (const auto& p : shippedPresets())
        deletePreset (p.name);
}

Layout Workspaces::orArrange (Layout l)
{
    return l.docked.has_value() ? l : shippedPresets().front().layout;
}

void Workspaces::setLayout (Layout l)
{
    tabs[(size_t) current].layout = orArrange (std::move (l));
}

bool Workspaces::save() const
{
    juce::Array<juce::var> list;
    for (const auto& t : tabs)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", t.name);
        o->setProperty ("preset", t.preset);
        o->setProperty ("layout", layoutFile::toVar (t.layout));
        list.add (o);
    }
    auto* root = new juce::DynamicObject();
    root->setProperty ("current", current);
    root->setProperty ("layouts", layoutsVersion);
    root->setProperty ("tabs", list);
    return mayWrite && folder.createDirectory() && writeWhole (folder.getChildFile ("workspaces.json"), juce::JSON::toString (juce::var (root)));
}
} // namespace wwd
