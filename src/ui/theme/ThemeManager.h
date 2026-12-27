#pragma once

#include "KeepingUp.h"
#include "ThemeLookAndFeel.h"
#include "engine/AppSettings.h"
#include <set>

namespace wwd
{
/** Your recent and saved colours and colour groups (theme-engine.md "The colour picker and your colour library"):
    yours, not a theme's, so every theme sees them. Kept in colours.json beside the settings file. */
struct ColourLibrary
{
    juce::StringArray recent, saved;   // colour strings as theme files write them ("#3FC1C9")
    struct Group { juce::String name; juce::StringArray colours; };
    std::vector<Group> groups;
};

/** Owns the current theme and the app-wide ThemeLookAndFeel, the user themes folder (watched, so a saved theme file
    repaints the app within a second), the Appearance page's drafts and the colour library. Create it before any
    window and destroy it after the last one. Sends a change message whenever the look changes. Message thread only. */
class ThemeManager final : public juce::ChangeBroadcaster,
                           private juce::Timer,
                           private juce::AsyncUpdater
{
public:
    static constexpr const char* shippedName = "Graphite";

    /** Registers the bundled fonts, applies the UI scale, resolves the selected theme and makes the LookAndFeel
        JUCE's default. User themes live in the "themes" folder beside the settings file. */
    explicit ThemeManager (AppPropertyStorage&);
    ~ThemeManager() override;

    const Theme& getTheme() const { return lookAndFeel.getTheme(); }

    /** Called with a short message when a load has problems. A notice from before it was set is kept: see takeNotice. */
    std::function<void (const juce::String&)> onNotice;

    /** The notice from a load that happened before onNotice was connected (e.g. at startup), then clears it. */
    juce::String takeNotice();

    /** Graphite, the other presets, then every user theme by display name (a repeated name gets " (2)", " (3)", ...), as of the last
        load or rescan. */
    const juce::StringArray& themeNames() const { return names; }
    /** Reads the themes folder again (themes added outside the app); a change message if the list changed. */
    void rescan();
    /** Whether the selected theme's preset declares its own "light" or "dark" variant. */
    bool hasVariant (const juce::String& mode) const;
    /** Not a shipped preset. */
    bool isOwn (const juce::String& theme) const;

    juce::String getSelectedTheme() const    { return storage.getThemeName(); }
    void selectTheme (const juce::String& name);

    float getUiScale() const                 { return storage.get (settings::uiScale); }
    AppPropertyStorage& getStorage() const   { return storage; }

    juce::File getThemesFolder() const       { return folder; }
    /** Font files you loaded, registered at startup. */
    juce::File getFontsFolder() const        { return folder.getChildFile ("fonts"); }

    /** Resolves the selected theme and applies it. An unreadable file keeps the current look once the app is running.
        The watcher calls this when a watched file changes. */
    void reload();

    /** The other shipped presets (DRAFT), by name. Each extends Graphite. */
    static const std::vector<ThemeFile>& presets();

    /** The shipped Graphite theme, as a file and resolved. */
    static ThemeFile graphiteFile();
    static ResolvedTheme graphite();

    /** The selected theme for the window and every zone, with its draft. */
    const ResolvedTheme& getResolved() const { return resolved; }

    //==============================================================================
    // Keeping up (graphics.md): a computer that can't draws less of the theme, which itself stays as it is.

    /** What the sound is doing, asked twice a second. */
    struct Sound { bool playing = false; float load = 0.0f; int dropouts = 0; };
    std::function<Sound()> sound;

    /** Why less is drawn than the theme asks for, in words, and what's left out; empty when nothing is, or when you chose it. */
    juce::String fewerEffects() const;
    /** Every effect, whatever it costs, until the app closes. */
    void fullAnyway();

    /** The theme that was on trial when the app last closed without saying goodbye (Graphite is on instead), or "". */
    const juce::String& closedIn() const { return closedInTheme; }
    /** Puts that theme on again, or (`again` false) lets it be. */
    void answerClosedIn (bool again);

    /** A theme with its draft, for the gallery's thumbnails. */
    ResolvedTheme preview (const juce::String& theme) const;

    //==============================================================================
    // Drafts and saving (theme-engine.md "Saving"). Paths are '/' paths into a theme file ("materials/panel/radius").

    /** The selected theme with its draft, and without it. */
    juce::var valueAt (const juce::String& path) const       { return themeJson::get (resolved.merged, path); }
    juce::var themeValueAt (const juce::String& path) const  { return themeJson::get (themeOnly, path); }

    /** Writes one line of the selected theme's draft; a value equal to the theme's own removes the line instead, and
        so does an empty value where the theme has none. A void value is JSON null. The look updates within a frame. */
    void edit (const juce::String& path, const juce::var& value);
    /** Removes a line (and everything under it) from the draft: back to the theme's value. */
    void clear (const juce::String& path);

    const juce::var& getDraft() const;
    void setDraft (const juce::var&);   // the Code tab
    bool hasDraft (const juce::String& theme) const;

    /** Merges the draft into your own theme's file. "" or a problem to show. */
    juce::String save();
    /** Writes the theme with its draft, baked, as a new theme of yours, and selects it. "" or a problem to show. */
    juce::String saveAs (const juce::String& name);
    void revert();
    /** Moves your own theme's file to the recycle bin and selects Graphite. */
    void deleteSelected();
    /** A plain theme of yours that extends Graphite with every flourish off (DRAFT values), selected. "" or a problem. */
    juce::String newTheme (const juce::String& name);

    /** While set, edits add their paths to `paths`; with `dry`, they write nothing (a setting learning which lines it
        writes, so it can reset them). */
    struct Recording
    {
        std::set<juce::String> paths;
        bool dry = false;
    };
    void setRecording (Recording* r) { recording = r; }

    ColourLibrary& colourLibrary() { return colours; }
    void saveColourLibrary();

private:
    struct UserTheme
    {
        juce::String displayName;
        juce::File file;
    };

    struct Stamp
    {
        juce::File file;
        juce::Time modified;
        juce::int64 size;
        bool operator== (const Stamp&) const = default;
    };

    /** A theme's files, Graphite first; the files to watch; problems on the way; or why it can't be used at all. */
    struct Chain
    {
        std::vector<ThemeFile> files;
        std::vector<juce::File> watched;
        juce::StringArray problems;
        juce::String failure;
    };
    Chain chainFor (const juce::String& name) const;

    AppPropertyStorage& storage;
    SettingsWatcher scaleWatcher { storage, { &settings::uiScale }, [this] { scaleChanged(); } };
    void scaleChanged();
    juce::File folder;
    ThemeLookAndFeel lookAndFeel;
    ResolvedTheme resolved;           // the selected theme with its draft
    std::vector<ThemeFile> chain;     // the selected theme's files
    juce::var themeOnly;              // the selected theme merged, without its draft
    std::map<juce::String, juce::var> drafts;   // by theme name, for this run
    juce::StringArray names;          // themeNames()
    Recording* recording = nullptr;
    ColourLibrary colours;
    std::vector<Stamp> watched;       // the selected user file and the user files it extends
    juce::String pendingNotice;
    bool started = false;             // false until the first load: an unreadable file then falls back to Graphite

    std::vector<UserTheme> scanUserThemes() const;
    std::optional<UserTheme> findUser (const juce::String& name) const;
    void migrateFontChoice();
    void loadColourLibrary();
    juce::File themeFile (const juce::String& name) const;
    /** Why a new theme can't be called this ("" if it can): one has the name, or the file it would be written to. */
    juce::String cantBeCalled (const juce::String& name) const;
    bool writeTheme (const juce::String& name, const juce::var& json);
    KeepingUp keepingUp;
    bool full = false;                         // fullAnyway()
    EffectsStep step = EffectsStep::full;      // what's drawn
    EffectsStep asked = EffectsStep::full;     // what keeping up made of it, less than the theme for a reason worth saying
    juce::String closedInTheme;
    double onTrialUntil = 0.0;                 // ms; a theme just picked has a marker file until then
    juce::File trialMarker() const { return storage.getAppPrefsFolder().getChildFile ("theme-on-trial.txt"); }
    juce::InterProcessLock trialLock;          // held during a trial, so a second copy of the app doesn't take it for a crash
    void endTrial();
    EffectsStep systemStep() const;
    void keepUp();
    void resolveDraft();
    void apply (const ResolvedTheme&);
    void notice (const juce::String&);
    std::vector<Stamp> stampsOf (const std::vector<juce::File>&) const;
    void timerCallback() override;
    void handleAsyncUpdate() override { resolveDraft(); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThemeManager)
};
} // namespace wwd
