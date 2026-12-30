#pragma once

#include "KeepingUp.h"
#include "Look.h"
#include "Pack.h"
#include "ThemeLookAndFeel.h"
#include "engine/AppSettings.h"

namespace wwd
{
/** Your recent and saved colours and colour groups (theme-engine.md "The colour picker and your colour library"):
    yours, not a theme's, so every theme sees them. Kept in colours.json beside the settings file. */
struct ColourLibrary
{
    juce::StringArray recent, saved;   // "#3FC1C9", or with an alpha "#3FC1C980"
    struct Group { juce::String name; juce::StringArray colours; };
    std::vector<Group> groups;
};

/** Owns the current theme and the app-wide ThemeLookAndFeel, the themes folder and your changes to each theme (watched,
    so a saved file repaints the app within a second), and the colour library. A theme is a `.look` file under your
    changes, a second small one (graphics.md); `.json` themes from before are read as one. Create it before any window
    and destroy it after the last one. Sends a change message whenever the look changes. Message thread only. */
class ThemeManager final : public juce::ChangeBroadcaster,
                           private juce::Timer,
                           private juce::DarkModeSettingListener,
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
    /** Yours, not one that comes with the app. */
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

    /** The JSON the other shipped presets were before `.look` files, by name: an old theme of yours may rest on one. */
    static const std::vector<ThemeFile>& presets();

    /** Graphite: the old JSON, and as it is now. */
    static ThemeFile graphiteFile();
    static ResolvedTheme graphite();

    /** The selected theme for the window and every zone, with your changes. */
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

    //==============================================================================
    // Your changes (graphics.md "The Look panel"): lines over the selected theme, kept until you save or drop them.

    /** The selected theme with your changes, and any theme with yours to it (for its picture). */
    const look::Look& getLook() const { return *worn; }
    look::Look lookOf (const juce::String& theme) const;

    /** Writes one of your lines, in one panel or everywhere (""). The look updates within a frame. */
    void set (const juce::String& key, const juce::String& value, const juce::String& panel = {});
    /** The same for a name the theme offers a slider for. */
    void setName (const juce::String& name, const juce::String& value);
    /** Takes your line away: back to the theme's own. */
    void clear (const juce::String& key, const juce::String& panel = {});
    void clearName (const juce::String& name);
    /** Whether you've changed a name. (For a setting: getLook().lineFor (key, panel, true).) */
    bool isNameChanged (const juce::String& name) const;

    /** Your changes, or the theme itself, as the code they are. Writing yours is a step for Undo; the theme's goes in its
        file (its name stays: Save as gives another). What can't be written is a notice. */
    enum class Source { changes, theme };
    juce::String textOf (Source) const;
    void writeText (Source, const juce::String& text);
    /** The same a moment after the last call, or before anything else changes the look, so neither is lost. */
    void typeText (Source, const juce::String& text);
    bool isTyping() const { return typed.has_value(); }
    void wearTyped();
    /** Whether the theme itself can be written: one of yours, in a `.look` file. */
    bool canWriteTheme() const;
    std::vector<look::Problem> problemsIn (Source) const;

    /** While held, every change is one step for Undo: a drag. */
    void hold (bool);
    bool canUndo() const { return ! history.empty(); }
    void undo();

    /** Anything changed but the mode, which is how you wear a theme and not part of it. */
    bool hasChanges (const juce::String& theme) const;
    void dropChanges();
    /** Puts your changes into your own theme's file. "" or a problem to show. */
    juce::String save();
    /** Writes the theme with your changes as a new theme of yours, and selects it. "" or a problem to show. */
    juce::String saveAs (const juce::String& name);
    /** Moves your own theme's file, or the whole pack it came in, to the recycle bin and selects Graphite. */
    void deleteSelected();
    /** A theme of yours that is Graphite so far, selected. "" or a problem. */
    juce::String newTheme (const juce::String& name);

    //==============================================================================
    // Packs (graphics.md "Packs"): themes with their fonts and corner marks in one file. One you've opened waits in a
    // folder of its own, where its themes can be looked at and worn, until you install it or let it go.

    /** Opens a pack, or a `.look` file, and offers it (a change message). "" or a problem to show, and nothing has changed. */
    juce::String offerPack (const juce::File&);
    struct Offer
    {
        int number = 0;                           // a new one each time
        pack::Pack pack;
        juce::StringArray themes;                 // as they're called here
        std::optional<pack::About> replaces;      // the pack of this name you have
        juce::String before;                      // the theme you wore, while you're
        bool trying = false;
        juce::StringArray tried;                  // what you change in these waits for your yes
    };
    const std::optional<Offer>& offered() const { return offer; }
    /** What installing this theme of the pack would mean, a line each: its cost, whether it reads, what won't work here. */
    juce::StringArray notesOn (const juce::String& offeredTheme) const;
    /** Wears one of its themes for now. */
    void tryOffered (const juce::String& theme);
    /** Keeps the pack, in place of the one of its name, and wears it. "" or a problem to show, and nothing has changed. */
    juce::String installOffered();
    /** Lets it go: back to what you wore. */
    void declineOffered();
    /** The pack an installed theme came in. */
    const pack::About* packOf (const juce::String& theme) const;
    /** The themes that came in the same one. */
    juce::StringArray themesBeside (const juce::String& theme) const;
    /** Themes of yours that rest on one of these. */
    juce::StringArray madeFrom (const juce::StringArray& themes) const;

    /** The selected theme as you see it, ready to pass on, with the themes of others it rests on. `notes`: what the
        person getting it won't have, or you should know. "" or a problem to show. */
    juce::String packSelected (pack::Pack& out, juce::StringArray& notes) const;

    /** A colour as the language or an old file writes it ("#3FC1C980", "accent", a theme's name), in the selected theme. */
    juce::Colour colourOf (const juce::String& text) const;
    /** The names it gives colours of its own. */
    juce::StringArray colourNames() const;

    ColourLibrary& colourLibrary() { return colours; }
    void saveColourLibrary();

private:
    struct UserTheme
    {
        juce::String displayName;
        juce::File file;
        juce::String said;     // the name in the file: another may have taken it
        juce::File pack;       // the folder of the pack it came in
    };
    juce::File packsFolder() const { return folder.getChildFile ("packs"); }
    juce::File offerFolder() const { return folder.getChildFile ("trying"); }
    juce::File beforeFile() const  { return offerFolder().getChildFile ("before.txt"); }
    juce::File replacedFolder() const { return folder.getChildFile ("replaced"); }
    void putBackReplaced();
    void registerFontsOf (const juce::File& pack);
    void beginTrial (const juce::String& theme);
    std::optional<Offer> offer;
    int offers = 0;
    struct CameIn { juce::File folder; pack::About about; };
    std::map<juce::String, CameIn> packs;   // by theme, as of the last rescan

    struct Stamp
    {
        juce::File file;
        juce::Time modified;
        juce::int64 size;
        bool operator== (const Stamp&) const = default;
    };

    /** A theme's sheets, Graphite first; the files to watch; problems on the way; or why it can't be used at all. */
    struct Chain
    {
        std::vector<look::Sheet> sheets;
        std::vector<UserTheme> yours;       // the files of those that aren't the app's, the theme's own first
        std::vector<juce::File> watched;
        juce::StringArray problems;
        juce::String failure;
    };
    Chain chainFor (const juce::String& name) const;

    /** A `.json` theme read as a `.look` one, kept until one of its files changes. */
    struct Converted
    {
        std::vector<Stamp> files;
        juce::String text, failure;
        juce::StringArray problems;
    };
    const Converted& converted (const UserTheme&, const std::vector<UserTheme>&) const;
    mutable std::map<juce::String, Converted> conversions;   // by file

    AppPropertyStorage& storage;
    SettingsWatcher scaleWatcher { storage, { &settings::uiScale }, [this] { scaleChanged(); } };
    void scaleChanged();
    juce::File folder;
    juce::Time folderSeen;                  // when a file last came or went there
    ThemeLookAndFeel lookAndFeel;
    ResolvedTheme resolved;                 // the selected theme with your changes
    std::unique_ptr<look::Look> worn;       // the same, as settings
    std::vector<look::Sheet> sheets;        // the selected theme's, without your changes
    std::map<bool, Theme> plain;            // the Look panel's own, dark and light

    struct Changes { juce::String text; bool unsaved = false, said = false; };
    mutable std::map<juce::String, Changes> changes;   // by theme name, as each is first asked for
    Changes& changesTo (const juce::String& theme) const;
    juce::File changesFile (const juce::String& theme) const;
    void change (const juce::String& text, const juce::String& what);
    void writeChanges();

    struct Typed { Source source; juce::String text; };
    std::optional<Typed> typed;             // not worn yet
    juce::TimedCallback typedTimer { [this] { wearTyped(); } };

    struct Step { juce::String theme, text; };
    std::vector<Step> history;
    void forgetSteps (const juce::String& theme);
    juce::String lastChanged;               // what the last step changed, so a run of the same is one
    double lastChange = 0.0;
    bool held = false;

    juce::StringArray names;          // themeNames()
    ColourLibrary colours;
    bool mayWriteColours = true;   // not over a file that couldn't be read or moved aside
    std::vector<Stamp> watched;       // the selected theme's own files and your changes to it
    juce::String pendingNotice;
    bool started = false;             // false until the first load: an unreadable file then falls back to Graphite

    std::vector<UserTheme> scanUserThemes() const;
    std::optional<UserTheme> findUser (const juce::String& name) const;
    void migrateFontChoice();
    void loadColourLibrary();
    juce::File themeFile (const juce::String& name) const;
    /** Why a new theme can't be called this ("" if it can): one has the name, or the file it would be written to. */
    juce::String cantBeCalled (const juce::String& name) const;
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
    void wear();   // the sheets with your changes
    void apply (const ResolvedTheme&);
    void notice (const juce::String&);
    std::vector<Stamp> stampsOf (const std::vector<juce::File>&) const;
    void timerCallback() override;
    void handleAsyncUpdate() override { wear(); }
    void darkModeSettingChanged() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThemeManager)
};
} // namespace wwd
