#pragma once

#include <tracktion_engine/tracktion_engine.h>

namespace wwd
{
namespace te = tracktion;

/** A setting as declared (docs/systems/settings.md): everything the Settings page, its search, Reset and a panel's
    Properties need to know. The list is AppSettings.h. */
struct SettingInfo
{
    struct Choice
    {
        const char* name;
        const char* key = nullptr;   // as saved (an enum's; none: its number)
        double value = 0.0;          // a number's
    };

    const char* id;                    // its key in Settings.xml: never changes
    const char* group;                 // where it is on the page (settings::groups)
    const char* name;
    const char* shortName = nullptr;   // in a panel's Properties, where a heading says the rest (none: the name)
    const char* help;                  // a line on what it does
    const char* words = "";            // others a search should find it by
    std::vector<Choice> choices {};    // an enum's, in its order; or the only values a number is offered
    double min = 0.0, max = 1.0, step = 1.0;   // a number's
    const char* suffix = "";           // and how it reads: " dB"
    const char* zero = nullptr;        // what its 0 means, in words
    const SettingInfo* under = nullptr;   // the switch it depends on

    enum class Kind { toggle, list, number };
    Kind kind = Kind::toggle;          // from its type
    double usual = 0.0;                // its default, as a number

    juce::String text (double value) const;
    /** The choice that holds a value: its place in `choices`, or -1. */
    int choiceOf (double value) const;
};

/** Whether two values are the same setting: a number may have been a float on the way. */
inline bool sameValue (double a, double b) { return std::abs (a - b) < 1.0e-4; }

/** Every setting, in the page's order; and one group's (settings::groups). */
std::vector<const SettingInfo*>& declaredSettings();
std::vector<const SettingInfo*> settingsIn (const char* group);

/** Whether every word typed is somewhere in `text` (settings.md "Search"). */
bool holdsWords (const juce::String& text, const juce::String& typed);

/** A group of the page with what a search found in it. */
struct FoundGroup
{
    int group = 0;                             // in settings::groups
    std::vector<const SettingInfo*> settings;
    bool named = false;                        // the group's name or a setting's has it, not only the help
    bool rest = false;                         // the search means what else the group holds (`settings::Group::holds`)
};

/** One setting: declaring it (in AppSettings.h, nowhere else) puts it on the page. bool: a switch; an enum: a list; a
    number: a slider, or a list if it has choices. */
template <typename T>
struct AppSetting final : SettingInfo
{
    AppSetting (SettingInfo info, T fallback) : SettingInfo (std::move (info))
    {
        kind = std::is_same_v<T, bool> ? Kind::toggle : std::is_enum_v<T> ? Kind::list : Kind::number;
        usual = (double) fallback;
        declaredSettings().push_back (this);
    }

    static T from (double value)
    {
        if constexpr (std::is_same_v<T, bool>)
            return value > 0.5;
        else if constexpr (std::is_enum_v<T> || std::is_integral_v<T>)
            return (T) juce::roundToInt (value);
        else
            return (T) value;
    }

    JUCE_DECLARE_NON_COPYABLE (AppSetting)
};

/** An output device as JUCE names it: driver type ("ASIO", "Windows Audio", ...) and device name. */
struct DeviceId
{
    juce::String type, name;
    bool operator== (const DeviceId&) const = default;
};

/** What the app keeps for you in Settings.xml, beside Tracktion's own device setup: the settings, and what it remembers. */
class AppPropertyStorage final : public te::PropertyStorage
{
public:
    static constexpr const char* appName = "WorldsWorstDAW";

    /** Defaults to %APPDATA%\WorldsWorstDAW. Tests pass a temporary folder. */
    explicit AppPropertyStorage (juce::File folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                                         .getChildFile (appName));
    /** The engine's, or null if it was made with another kind. */
    static AppPropertyStorage* of (te::Engine&);

    juce::File getAppPrefsFolder() override             { return folder; }
    juce::String getApplicationVersion() override       { return JUCE_APPLICATION_VERSION_STRING; }
    void flushSettingsToDisk() override                 { getPropertiesFile().saveIfNeeded(); }

    //==============================================================================
    // Settings. A saved value that's out of range reads as the nearest that isn't; one that means nothing, as the default.

    template <typename T> T get (const AppSetting<T>& s)                 { return AppSetting<T>::from (value (s)); }
    template <typename T> void set (const AppSetting<T>& s, T v)         { setValue (s, (double) v); }
    double value (const SettingInfo&);
    void setValue (const SettingInfo&, double);
    bool isChanged (const SettingInfo& s)                             { return ! sameValue (value (s), s.usual); }
    /** Back to its default, and to a later version's if that changes. */
    void reset (const SettingInfo&);
    void resetAllSettings();
    /** The settings a search finds, by group: groups where a name says it first, then those where only the help does, each
        in the page's order. With `changedOnly`, those not at their default. */
    std::vector<FoundGroup> findSettings (const juce::String& typed, bool changedOnly);

    //==============================================================================
    // What the app remembers, and documents with an editor of their own. Not settings: Reset leaves them.

    /** The device the user chose. Kept apart from Tracktion's saved setup, which follows whatever
        device is open, so quitting while on a fallback doesn't forget the interface. */
    DeviceId getWantedDevice();
    void setWantedDevice (const DeviceId&);

    /** The theme's display name, default "Graphite" (docs/systems/theme.md). */
    juce::String getThemeName();
    void setThemeName (const juce::String&);
    /** 1.4's Font preference, "theme" or a font's name: ThemeManager moves it into the theme, once. */
    juce::String getFontChoice();
    void setFontChoice (const juce::String&);

    /** The mixer's strip width in logical px, set by its zoom bar; `fallback` (the theme's width) until it's moved. */
    int getStripWidth (int fallback);
    void setStripWidth (int);
    /** The Session grid's cells, in logical px, once a column or a scene has been dragged. */
    juce::Point<int> getCellSize();   // 0: the theme's own
    void setCellSize (juce::Point<int>);

    /** Whether the sound browser was left open, for sample work (at first, yes) and for everything else (docs/systems/browser.md). */
    bool getBrowserShown (bool forSamples);
    void setBrowserShown (bool forSamples, bool);

    /** The songs opened or saved last, newest first (File > Open recent). */
    juce::StringArray getRecentSongs();
    void addRecentSong (const juce::File&);
    /** Whether these plugins haven't been said to be missing from this song before; asked once, it's then said. */
    bool firstMissing (const juce::File& song, const juce::StringArray& plugins);
    /** The command palette's recently run actions, by id, most recent first (actions.md). */
    juce::StringArray getRecentActions();
    void setRecentActions (const juce::StringArray&);

    juce::String getShortcuts();   // Shortcuts::toText: what the user changed
    void setShortcuts (const juce::String&);
    juce::String getMidiMap();     // MidiMap::toText
    void setMidiMap (const juce::String&);

    /** The main window's size, place and maximised state when the app last closed, as JUCE's window-state string;
        empty until the app has closed once (it then opens maximised). */
    juce::String getWindowState();
    void setWindowState (const juce::String&);

    /** A Properties panel's layout, presets and slider ranges (properties-portal.md: yours, the same in every song), by
        name under the panel's key, e.g. "notes.order". Empty until set. */
    juce::String getPortalState (const juce::String& name);
    void setPortalState (const juce::String& name, const juce::String&);

private:
    juce::File folder;
    void openOlderSettings();
};

/** A setting read from the engine's storage (its default where there is none). */
template <typename T>
T settingOf (te::Engine& engine, const AppSetting<T>& s)
{
    auto* storage = AppPropertyStorage::of (engine);
    return storage != nullptr ? storage->get (s) : AppSetting<T>::from (s.usual);
}

/** Calls back when one of some settings changes, whoever changed it. For what keeps a copy, or draws by one. */
class SettingsWatcher final : private juce::ChangeListener
{
public:
    SettingsWatcher (AppPropertyStorage&, std::vector<const SettingInfo*>, std::function<void()> changed);
    ~SettingsWatcher() override;

private:
    AppPropertyStorage& storage;
    std::vector<const SettingInfo*> watched;
    std::vector<double> last;
    std::function<void()> changed;

    std::vector<double> now() const;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsWatcher)
};
} // namespace wwd
