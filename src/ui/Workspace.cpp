#include "Workspace.h"

namespace wwd
{
Workspace Workspace::standard()
{
    const auto panel = [] (const char* id) { return Workspace { Kind::panel, id, {} }; };
    return { Kind::column, {}, { panel ("menu"), panel ("transport"),
                                 Workspace { Kind::row, {}, { panel ("browser"), panel ("view") } },
                                 panel ("devices"), panel ("status") } };
}

namespace
{
using Find = std::function<Panel* (const juce::String&)>;
using SizeOf = std::function<int (const juce::String&)>;

bool shows (const Workspace& w, const Find& find)
{
    if (w.kind == Workspace::Kind::panel)
        return find (w.panel) != nullptr;
    return std::any_of (w.children.begin(), w.children.end(), [&] (const auto& c) { return shows (c, find); });
}

// `dividers`: the sides this node borders a later panel on. Each shared edge gets one divider, on the earlier panel.
void place (const Workspace& w, juce::Rectangle<int> area, int gap, const Find& find, const SizeOf& sizeOf, std::vector<Side> dividers)
{
    if (w.kind == Workspace::Kind::panel)
    {
        if (auto* p = find (w.panel))
        {
            p->setBounds (area);
            p->setDividers (std::move (dividers));
        }
        return;
    }

    const auto row = w.kind == Workspace::Kind::row;
    std::vector<const Workspace*> shown;
    for (const auto& c : w.children)
        if (shows (c, find))
            shown.push_back (&c);

    juce::FlexBox box;
    box.flexDirection = row ? juce::FlexBox::Direction::row : juce::FlexBox::Direction::column;
    for (size_t i = 0; i < shown.size(); ++i)
    {
        juce::FlexItem item;
        if (const auto size = shown[i]->kind == Workspace::Kind::panel ? sizeOf (shown[i]->panel) : 0; size > 0)
            item = row ? item.withWidth ((float) size) : item.withHeight ((float) size);
        else
            item = item.withFlex (1.0f);
        if (i > 0)
            item = item.withMargin (row ? juce::FlexItem::Margin (0, 0, 0, (float) gap) : juce::FlexItem::Margin ((float) gap, 0, 0, 0));
        box.items.add (item);
    }
    box.performLayout (area);

    for (size_t i = 0; i < shown.size(); ++i)
    {
        auto sides = dividers;
        if (i + 1 < shown.size())
            sides.push_back (row ? Side::right : Side::bottom);
        place (*shown[i], box.items[(int) i].currentBounds.toNearestInt(), gap, find, sizeOf, std::move (sides));
    }
}
} // namespace

void layOut (const Workspace& tree, juce::Rectangle<int> area, int gap, const Find& find, const SizeOf& sizeOf)
{
    place (tree, area, gap, find, sizeOf, {});
}
} // namespace wwd
