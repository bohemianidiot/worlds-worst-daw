#pragma once

#include "engine/AppSettings.h"
#include "engine/Browser.h"
#include "engine/PluginScanner.h"
#include "theme/ThemeManager.h"
#include "KeysPage.h"
#include "Panel.h"

namespace wwd
{
/** Settings (docs/systems/settings.md), a panel that opens floating: the groups down the left, the chosen one beside
    them, a search over all of them and Changed at the top. The rows come from AppSettings.h; Audio adds the device and
    its latency, Sounds the sample folders, Plugins the plugin list; Appearance and Keys and MIDI are pages of their own. */
class SettingsPage final : public juce::Component,
                           private juce::ListBoxModel
{
public:
    SettingsPage (juce::AudioDeviceManager&, AppPropertyStorage&, ThemeManager&, PluginScanner&, Places&, Shortcuts&, MidiMap&);
    ~SettingsPage() override;

    /** As it opens: no search, the group it had last, the keys in the search field. */
    void start();
    /** One of settings::groups, by name. */
    void showGroup (const juce::String& name);
    /** What typing `text` finds; with `changed`, only what isn't at its default. */
    void find (const juce::String& text, bool changed);

    /** Appearance's button: the Look panel beside the song instead of here. */
    std::function<void()> onLookBeside;

    void resized() override;
    void lookAndFeelChanged() override;

private:
    class Sheet;
    class Appearance;
    /** Esc empties it, then goes on to close Settings. It has the keys from the start, so it says what it's for even then. */
    struct Search final : juce::TextEditor
    {
        void paintOverChildren (juce::Graphics&) override;
        bool keyPressed (const juce::KeyPress&) override;
    };

    AppPropertyStorage& storage;
    Search search;
    juce::TextButton changedOnly { "Changed" }, resetAll { "Reset all" };
    juce::ListBox list { {}, this };
    PartEdge listEdge;
    juce::Label yours;
    juce::Viewport view;
    std::unique_ptr<Sheet> sheet;
    std::unique_ptr<Appearance> appearance;
    KeysPage keys;
    int group = 0;
    SettingsWatcher watcher;

    void show (juce::Component& page);
    void showFound();
    void countChanged();
    int listWidth() const;

    int getNumRows() override { return (int) std::size (settings::groups); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void selectedRowsChanged (int row) override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsPage)
};
} // namespace wwd
