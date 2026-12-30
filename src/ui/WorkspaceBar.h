#pragma once

#include "Workspace.h"
#include "StyleMenu.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The workspace bar (docs/systems/docking.md "Workspaces and presets"): a tab per workspace in the `tab` style (as panel
    tabs: the current one opens into the window below, the others sit back), and + for the preset list. It sits at the right of the menu row, always there.
    Click a tab to switch, drag it to reorder, right-click it for Reset, Save as preset, Rename, Duplicate and Close. */
class WorkspaceBar final : public juce::Component,
                           public DrawsElements,
                           public juce::TooltipClient
{
public:
    explicit WorkspaceBar (Workspaces&);

    /** After the bar changed the tabs: the current tab may be another, or its layout new. Called after the mouse
        event that caused it has returned (the bar's window may go). */
    std::function<void()> onChanged;

    /** Its width for its tabs and + (logical px). */
    int wantedWidth() const;

    /** The tabs there's no room for, to switch to. */
    void showHiddenTabs();
    /** The + list: the presets, a copy of this workspace, and the user's presets' management. */
    void showPresetMenu();
    /** Tab `index`'s menu. */
    void showTabMenu (int index);
    /** Asks a name and saves tab `index` as a preset (asking before replacing one of the user's). */
    void saveAsPreset (int index);

    /** The tabs there's room for, in order. The current one always is: it takes the last place if it has to. */
    std::vector<int> shownTabs() const;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    const char* elementAt (juce::Point<int>) const override;   // a tab: the `tab` style
    juce::String getTooltip() override;   // a tab that isn't as its preset has it says so

private:
    Workspaces& workspaces;
    int pressed = -1, dropAt = -1;   // the tab under the press, and where a drag would put it

    std::vector<juce::Rectangle<int>> tabAreas() const;   // of shownTabs()
    juce::Rectangle<int> moreArea() const;   // the button for the rest; empty when they all fit
    juce::Rectangle<int> plusArea() const;
    int tabAt (juce::Point<int>) const;
    void changed();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WorkspaceBar)
};
} // namespace wwd
