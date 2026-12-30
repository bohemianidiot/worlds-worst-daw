#include "WorkspaceBar.h"
#include "AskForName.h"
#include "Panel.h"
#include "theme/Material.h"
#include "theme/ThemeText.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
namespace
{
constexpr auto tabText = TextStyle::body;
int tabWidth (const Theme& t, const juce::String& name) { return ThemeText::fitWidth (t, tabText, name) + 2 * t.space.m + t.space.xs; }   // and the gap to the next
/** A preset in the + list: a small drawing of its layout, made from the layout itself, its name and what it's for. */
struct PresetItem final : juce::PopupMenu::CustomComponent
{
    PresetItem (Layout l, juce::String n, juce::String a) : layout (std::move (l)), name (std::move (n)), about (std::move (a))
    {
        tagElement (*this, "window/workspace-drawing");
    }

    void getIdealSize (int& width, int& height) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        width = 3 * t.size.field;
        height = 2 * t.size.row + t.space.m;
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        if (isItemHighlighted())
        {
            g.setColour (t.roles.accent.withAlpha (0.2f));
            g.fillRect (getLocalBounds().reduced (t.space.xxs));
        }
        auto area = getLocalBounds().reduced (t.space.m, t.space.s);
        const auto drawing = area.removeFromLeft (area.getHeight() * 16 / 9);
        area.removeFromLeft (t.space.m);
        drawLayout (g, t, drawing);
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::body, name, area.removeFromTop (area.getHeight() / 2).toFloat(), juce::Justification::centredLeft);
        g.setColour (t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::small, about, area.toFloat(), juce::Justification::centredLeft);
    }

private:
    void drawLayout (juce::Graphics& g, const Theme& t, juce::Rectangle<int> area)
    {
        if (! layout.docked.has_value())
            return;
        // Arranged as in a window, then shrunk, so its fixed sizes keep their proportions.
        const auto window = juce::Rectangle<int> (largeWidth * 4 / 5, largeHeight * 4 / 5);
        const auto gap = window.getWidth() / 80;
        const auto drawn = arrange (*layout.docked, window, gap, layout.collapsed, [&] (const juce::String& id)
        {
            PanelInfo info;
            info.known = true;
            info.minimum = { gap, gap };
            info.collapsedDepth = 4 * gap;
            if (id == "transport")
                info.measuredHeight = 3 * gap;
            return info;
        });
        const auto shrink = juce::RectanglePlacement (juce::RectanglePlacement::stretchToFit).getTransformToFit (window.toFloat(), area.toFloat());
        for (const auto& group : drawn.groups)
        {
            PaintContext context { t, this };
            context.outline = t.roles.textMuted;
            paintMaterial (g, group.bounds.toFloat().transformedBy (shrink), t.material (MaterialRole::raised, "window/workspace-drawing"), context, 0.0f);
        }
    }

    Layout layout;
    juce::String name, about;
};
} // namespace

WorkspaceBar::WorkspaceBar (Workspaces& w) : workspaces (w) {}

std::vector<int> WorkspaceBar::shownTabs() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto& tabs = workspaces.getTabs();
    std::vector<int> shown;
    const auto fits = wantedWidth() <= getWidth();
    auto room = getWidth() - t.size.row * (fits ? 1 : 2);   // + and the button for the rest
    for (int i = 0; i < (int) tabs.size(); ++i)
        if ((room -= tabWidth (t, tabs[(size_t) i].name)) >= 0 || fits)
            shown.push_back (i);
        else
            break;
    if (const auto current = workspaces.getCurrent(); current >= (int) shown.size())
    {
        const auto width = [&] (int i) { return tabWidth (t, tabs[(size_t) i].name); };
        auto used = width (current);
        for (const auto i : shown)
            used += width (i);
        while (! shown.empty() && used > getWidth() - 2 * t.size.row)
        {
            used -= width (shown.back());
            shown.pop_back();
        }
        shown.push_back (current);
    }
    return shown;
}

std::vector<juce::Rectangle<int>> WorkspaceBar::tabAreas() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    std::vector<juce::Rectangle<int>> out;
    auto x = 0;
    for (const auto index : shownTabs())
    {
        const auto w = tabWidth (t, workspaces.getTabs()[(size_t) index].name);
        out.emplace_back (x, 0, w - t.space.xs, getHeight());
        x += w;
    }
    return out;
}

juce::Rectangle<int> WorkspaceBar::plusArea() const
{
    const auto tabs = tabAreas();
    return { std::max (moreArea().getRight(), tabs.empty() ? 0 : tabs.back().getRight()), 0, ThemeLookAndFeel::theme (*this).size.row, getHeight() };
}

juce::Rectangle<int> WorkspaceBar::moreArea() const
{
    const auto tabs = tabAreas();
    if (tabs.empty() || tabs.size() == workspaces.getTabs().size())
        return {};
    return { tabs.back().getRight(), 0, ThemeLookAndFeel::theme (*this).size.row, getHeight() };
}

int WorkspaceBar::wantedWidth() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto w = t.size.row;   // +
    for (const auto& tab : workspaces.getTabs())
        w += tabWidth (t, tab.name);
    return w;
}

int WorkspaceBar::tabAt (juce::Point<int> p) const
{
    const auto tabs = tabAreas();
    for (size_t i = 0; i < tabs.size(); ++i)
        if (tabs[i].contains (p))
            return shownTabs()[i];
    return -1;
}

void WorkspaceBar::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto tabs = tabAreas();
    const auto shown = shownTabs();
    juce::StringArray names;
    for (const auto index : shown)
        names.add (workspaces.getTabs()[(size_t) index].name);
    paintTabStrip (g, t, t, *this, tabs, names, (int) (std::find (shown.begin(), shown.end(), workspaces.getCurrent()) - shown.begin()), false, tabText);
    if (const auto more = moreArea(); ! more.isEmpty())
    {
        g.setColour (t.roles.textMuted);
        ThemeText::draw (g, t, tabText, juce::String (juce::CharPointer_UTF8 ("\xc2\xbb")), more.toFloat(), juce::Justification::centred);
    }
    // + as two strokes, a line wide (DRAFT icon).
    const auto plus = plusArea().toFloat().withSizeKeepingCentre ((float) t.space.m, (float) t.space.m);
    const auto line = (float) std::max (1, t.line);
    g.setColour (t.roles.textMuted);
    g.fillRect (plus.withSizeKeepingCentre (plus.getWidth(), line));
    g.fillRect (plus.withSizeKeepingCentre (line, plus.getHeight()));
    // While a tab is dragged: where it would go, as an accent line (DRAFT).
    if (dropAt >= 0 && ! tabs.empty())
    {
        const auto at = (size_t) (std::lower_bound (shown.begin(), shown.end(), dropAt) - shown.begin());
        const auto x = at < tabs.size() ? tabs[at].getX() : tabs.back().getRight();
        g.setColour (t.roles.accent);
        g.fillRect (juce::Rectangle<float> ((float) x - line, 0.0f, 2.0f * line, (float) getHeight()));
    }
}

void WorkspaceBar::mouseDown (const juce::MouseEvent& e)
{
    pressed = tabAt (e.getPosition());
    dropAt = -1;
}

void WorkspaceBar::mouseDrag (const juce::MouseEvent& e)
{
    if (pressed < 0 || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < ThemeLookAndFeel::theme (*this).space.s)
        return;
    // The gap nearest the pointer.
    const auto tabs = tabAreas();
    const auto shown = shownTabs();
    dropAt = tabs.size() == workspaces.getTabs().size() ? (int) tabs.size() : shown.back() + 1;
    for (size_t i = 0; i < tabs.size(); ++i)
        if (e.x < tabs[i].getCentreX())
        {
            dropAt = i == 0 ? shown[i] : shown[i - 1] + 1;   // beside the tab you see, not after the hidden ones
            break;
        }
    repaint();
}

void WorkspaceBar::mouseUp (const juce::MouseEvent& e)
{
    const auto from = std::exchange (pressed, -1);
    const auto to = std::exchange (dropAt, -1);
    repaint();
    if (to >= 0)
    {
        workspaces.move (from, to > from ? to - 1 : to);
        return changed();
    }
    if (e.mouseWasDraggedSinceMouseDown())
        return;
    if (plusArea().contains (e.getPosition()))
        return showPresetMenu();
    if (moreArea().contains (e.getPosition()))
        return showHiddenTabs();
    const auto tab = tabAt (e.getPosition());
    if (tab < 0)
        return;
    if (e.mods.isPopupMenu())
        return showTabMenu (tab);
    workspaces.switchTo (tab);
    changed();
}

const char* WorkspaceBar::elementAt (juce::Point<int> p) const
{
    return tabAt (p) >= 0 ? "window/tab" : nullptr;
}

juce::String WorkspaceBar::getTooltip()
{
    const auto tab = tabAt (getMouseXYRelative());
    return tab >= 0 && workspaces.differsFromPreset (tab)
             ? "Changed from \"" + workspaces.getTabs()[(size_t) tab].preset + "\". Right-click to reset it or save it as a preset."
             : juce::String();
}

void WorkspaceBar::changed()
{
    repaint();
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<WorkspaceBar> (this)]
    {
        if (safe != nullptr && safe->onChanged != nullptr)
            safe->onChanged();
    });
}

void WorkspaceBar::showHiddenTabs()
{
    juce::PopupMenu menu;
    const auto shown = shownTabs();
    for (int i = 0; i < (int) workspaces.getTabs().size(); ++i)
        if (std::find (shown.begin(), shown.end(), i) == shown.end())
            menu.addItem (workspaces.getTabs()[(size_t) i].name, [this, i]
            {
                workspaces.switchTo (i);
                changed();
            });
    styleMenu::show (std::move (menu));
}

void WorkspaceBar::showTabMenu (int index)
{
    const auto& tab = workspaces.getTabs()[(size_t) index];
    juce::PopupMenu menu;
    menu.addItem ("Reset to \"" + tab.preset + "\"", workspaces.preset (tab.preset).has_value(), false, [this, index]
    {
        workspaces.reset (index);
        changed();
    });
    if (const auto added = workspaces.newInPreset (index); ! added.isEmpty())
    {
        juce::StringArray names;
        for (const auto& id : added)
            names.add (id.substring (0, 1).toUpperCase() + id.substring (1));
        menu.addItem ("Add what's new in \"" + tab.preset + "\" (" + names.joinIntoString (", ") + ")", [this, index]
        {
            workspaces.addNew (index);
            changed();
        });
    }
    if (workspaces.hasUserPreset (tab.preset))
        menu.addItem ("Save over \"" + tab.preset + "\"", workspaces.differsFromPreset (index), false, [this, index]
        {
            workspaces.saveOver (index);
            changed();
        });
    menu.addItem ("Save as preset...", [this, index] { saveAsPreset (index); });
    menu.addSeparator();
    menu.addItem ("Rename...", [this, index]
    {
        askForName ("Rename workspace", workspaces.getTabs()[(size_t) index].name, [safe = juce::Component::SafePointer<WorkspaceBar> (this), index] (juce::String name)
        {
            if (safe != nullptr && index < (int) safe->workspaces.getTabs().size())
            {
                safe->workspaces.rename (index, name);
                safe->changed();
            }
        });
    });
    menu.addItem ("Duplicate", [this, index] { workspaces.duplicate (index); changed(); });
    menu.addItem ("Close tab", workspaces.getTabs().size() > 1, false, [this, index] { workspaces.close (index); changed(); });
    styleMenu::show (std::move (menu));   // with Style panel tabs…, as a panel tab's menu
}

void WorkspaceBar::saveAsPreset (int index)
{
    const auto save = [safe = juce::Component::SafePointer<WorkspaceBar> (this), index] (const juce::String& name)
    {
        if (safe == nullptr || index >= (int) safe->workspaces.getTabs().size())
            return;
        if (! safe->workspaces.saveAsPreset (name, index))
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon).withTitle ("Save as preset")
                                              .withMessage ("Couldn't save the preset.").withButton ("OK").withAssociatedComponent (safe), nullptr);
        safe->changed();
    };
    askForName ("Save workspace as preset", workspaces.getTabs()[(size_t) index].name,
                            [safe = juce::Component::SafePointer<WorkspaceBar> (this), save] (juce::String name)
    {
        name = name.trim();
        if (safe == nullptr || name.isEmpty())
            return;
        if (! safe->workspaces.hasUserPreset (name))
            return save (name);
        const auto options = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon).withTitle ("Save as preset")
                                 .withMessage ("Replace your preset \"" + name + "\"?").withButton ("Replace").withButton ("Cancel")
                                 .withAssociatedComponent (safe);
        juce::AlertWindow::showAsync (options, [save, name] (int result) { if (result == 1) save (name); });
    });
}

void WorkspaceBar::showPresetMenu()
{
    juce::PopupMenu menu, rename, remove;
    auto itemID = 0;
    for (const auto& p : workspaces.presets())
    {
        const auto name = p.name;
        juce::PopupMenu::Item item (name);
        item.itemID = ++itemID;
        item.customComponent = new PresetItem (p.layout, name, workspaces.hasUserPreset (name) ? juce::String ("Yours") : p.about);
        item.action = [this, name] { workspaces.openPreset (name); changed(); };
        menu.addItem (std::move (item));
        if (! workspaces.hasUserPreset (name))
            continue;
        rename.addItem (name, [this, name]
        {
            askForName ("Rename preset", name, [safe = juce::Component::SafePointer<WorkspaceBar> (this), name] (juce::String to)
            {
                if (safe != nullptr && safe->workspaces.renamePreset (name, to))
                    safe->changed();
            });
        });
        remove.addItem (name, [this, name]
        {
            const auto options = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon).withTitle ("Delete preset")
                                     .withMessage ("Delete your preset \"" + name + "\"? Workspaces made from it stay.")
                                     .withButton ("Delete").withButton ("Cancel").withAssociatedComponent (this);
            juce::AlertWindow::showAsync (options, [safe = juce::Component::SafePointer<WorkspaceBar> (this), name] (int result)
            {
                if (safe != nullptr && result == 1 && safe->workspaces.deletePreset (name))
                    safe->changed();
            });
        });
    }
    menu.addSeparator();
    menu.addItem ("Copy of this workspace", [this] { workspaces.duplicate (workspaces.getCurrent()); changed(); });
    menu.addSeparator();
    menu.addSubMenu ("Rename preset...", rename, rename.getNumItems() > 0);
    menu.addSubMenu ("Delete preset...", remove, remove.getNumItems() > 0);
    const auto& shipped = shippedPresets();
    const auto anyShadowed = std::any_of (shipped.begin(), shipped.end(), [this] (const auto& p) { return workspaces.hasUserPreset (p.name); });
    menu.addItem ("Restore shipped presets", anyShadowed, false, [this] { workspaces.restoreShipped(); changed(); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (plusArea())));
}
} // namespace wwd
