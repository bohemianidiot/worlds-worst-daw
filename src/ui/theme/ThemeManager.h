#pragma once

#include "ThemeLookAndFeel.h"
#include "engine/AudioEngine.h"

namespace wwd
{
/** Owns the current theme and the app-wide ThemeLookAndFeel, the Appearance preferences, and the user themes folder,
    which it watches so a saved theme file repaints the app within a second. Create it before any window and destroy
    it after the last one. Message thread only. */
class ThemeManager final : private juce::Timer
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

    /** Graphite, then every user theme by display name (a repeated name gets " (2)", " (3)", ...). */
    juce::StringArray themeNames() const;

    juce::String getSelectedTheme() const    { return storage.getThemeName(); }
    void selectTheme (const juce::String& name);

    float getUiScale() const                 { return storage.getUiScale(); }
    void setUiScale (float);

    juce::String getFontChoice() const       { return storage.getFontChoice(); }
    void setFontChoice (const juce::String&);

    /** Writes the current theme with every key to "<name> copy.json" in the themes folder and selects it. */
    void duplicateTheme();

    juce::File getThemesFolder() const       { return folder; }

    /** Resolves the selected theme and applies it. An unreadable file keeps the current look once the app is running.
        The watcher calls this when a watched file changes. */
    void reload();

    /** The shipped Graphite theme, as a file and resolved. */
    static ThemeFile graphiteFile();
    static ResolvedTheme graphite();

    /** The selected theme for the window and every zone. */
    const ResolvedTheme& getResolved() const { return resolved; }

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

    AppPropertyStorage& storage;
    juce::File folder;
    ThemeLookAndFeel lookAndFeel;
    ResolvedTheme resolved;       // the selected theme; Duplicate writes its merged file
    std::vector<Stamp> watched;   // the selected user file and the user files it extends
    juce::String pendingNotice;
    bool started = false;         // false until the first load: an unreadable file then falls back to Graphite

    std::vector<UserTheme> scanUserThemes() const;
    void apply (const ResolvedTheme&);
    void notice (const juce::String&);
    std::vector<Stamp> stampsOf (const std::vector<juce::File>&) const;
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThemeManager)
};
} // namespace wwd
