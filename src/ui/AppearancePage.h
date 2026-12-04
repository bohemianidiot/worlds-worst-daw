#pragma once

#include "AppearanceControls.h"
#include "StyleMenu.h"

namespace wwd
{
/** Settings › Appearance (theme-engine.md "Appearance page"): a header with the theme's name, whether it has unsaved
    changes, and Save, Save as…, Revert and Delete; then three tabs. Settings holds the whole-window controls, Style
    edits a tier picked by right-clicking anything, and Code shows the draft as theme-file lines and takes edits as you
    type. All three write the same draft. */
class AppearancePage final : public juce::Component,
                             private juce::ChangeListener
{
public:
    explicit AppearancePage (ThemeManager&);
    ~AppearancePage() override;

    /** Opens the Style tab at a tier (the right-click menu's Style items). */
    void showStyle (const StyleTarget&);

    void resized() override;

    class Sheet;

private:
    ThemeManager& themes;
    juce::Label title, status, notice;
    appearance::Press save { "Save" }, saveAs { juce::String (juce::CharPointer_UTF8 ("Save as\xe2\x80\xa6")) },
        revert { "Revert" }, remove { "Delete" }, openFolder { "Open themes folder" };
    juce::OwnedArray<appearance::Press> tabButtons;   // Settings, Style, Code
    int tab = 0;

    std::unique_ptr<Sheet> settings, style;
    juce::Viewport settingsView, styleView;
    juce::TextEditor code;
    juce::Label codeNote;
    StyleTarget target;
    bool onlyHere = false;    // Style tab's Where: only in the clicked panel
    int point = 0;            // the freeform point being edited
    std::unique_ptr<juce::Component> outline;   // the hovered tier, outlined in its window

    void showTab (int);
    void buildSettings();
    void buildStyle();
    void refresh();
    void say (const juce::String& problem);
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void outlineTier (int index);   // -1: none

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AppearancePage)
};
} // namespace wwd
