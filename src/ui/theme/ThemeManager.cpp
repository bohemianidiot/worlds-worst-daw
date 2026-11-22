#include "ThemeManager.h"
#include "BinaryData.h"

namespace wwd
{
ThemeManager::ThemeManager (AppPropertyStorage& s)
    : storage (s), folder (s.getAppPrefsFolder().getChildFile ("themes"))
{
    juce::Desktop::getInstance().setGlobalScaleFactor (storage.getUiScale());
    reload();
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
    startTimer (500);
}

ThemeManager::~ThemeManager()
{
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

ResolvedTheme ThemeManager::graphite()
{
    fonts::registerBundled();
    const auto json = juce::JSON::parse (juce::String::fromUTF8 (BinaryData::graphite_json, BinaryData::graphite_jsonSize));
    return resolveTheme (json, {});
}

juce::String ThemeManager::takeNotice()
{
    return std::exchange (pendingNotice, {});
}

//==============================================================================
std::vector<ThemeManager::UserTheme> ThemeManager::scanUserThemes() const
{
    auto files = folder.findChildFiles (juce::File::findFiles, false, "*.json");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFileName().compareIgnoreCase (b.getFileName()) < 0; });

    juce::StringArray taken { shippedName };
    std::vector<UserTheme> themes;

    for (const auto& file : files)
    {
        const auto json = juce::JSON::parse (file.loadFileAsString());
        const auto named = json.getProperty ("name", {}).toString();
        const auto base = named.isNotEmpty() ? named : file.getFileNameWithoutExtension();

        auto name = base;
        for (int n = 2; taken.contains (name); ++n)
            name = base + " (" + juce::String (n) + ")";

        taken.add (name);
        themes.push_back ({ name, file });
    }

    return themes;
}

juce::StringArray ThemeManager::themeNames() const
{
    juce::StringArray names { shippedName };
    for (const auto& theme : scanUserThemes())
        names.add (theme.displayName);
    return names;
}

//==============================================================================
void ThemeManager::reload()
{
    const auto selected = storage.getThemeName();
    const auto users = scanUserThemes();
    const auto findUser = [&] (const juce::String& name) -> const UserTheme*
    {
        for (const auto& user : users)
            if (user.displayName == name)
                return &user;
        return nullptr;
    };

    // Follow `extends` from the selected theme down to Graphite: chain[0] is the selected theme.
    std::vector<std::pair<juce::String, juce::var>> chain;
    std::vector<juce::File> files;
    juce::StringArray problems;
    juce::String failure;   // the selected theme can't be used at all

    for (auto name = selected; name != shippedName;)
    {
        const auto* user = findUser (name);
        if (user == nullptr)
        {
            if (chain.empty())
            {
                failure = "Theme \"" + name + "\" isn't in the themes folder.";
            }
            else
            {
                problems.add ("extends \"" + name + "\" isn't a theme");
            }
            break;
        }

        files.push_back (user->file);
        juce::var json;
        const auto parsed = juce::JSON::parse (user->file.loadFileAsString(), json);
        if (parsed.failed() || ! json.isObject())
        {
            failure = "Theme \"" + name + "\": the file can't be read ("
                      + (parsed.failed() ? parsed.getErrorMessage() : juce::String ("not a JSON object")) + ").";
            break;
        }

        chain.emplace_back (name, json);
        const auto parent = json.getProperty ("extends", shippedName).toString();

        if (std::any_of (chain.begin(), chain.end(), [&] (const auto& link) { return link.first == parent; }))
        {
            problems.add ("extends \"" + parent + "\" makes a loop");
            chain.resize (1);   // a loop has no order to apply, so the selected theme extends Graphite
            break;
        }

        name = parent;
    }

    if (failure.isNotEmpty() && started)
    {
        // An editor saving half a file, or deleting then renaming it: never flash. Keep watching the old files too,
        // so the fix (or the file coming back) is noticed.
        for (const auto& stamp : watched)
            if (std::find (files.begin(), files.end(), stamp.file) == files.end())
                files.push_back (stamp.file);

        watched = stampsOf (files);
        notice (failure + " Keeping the current look.");
        return;
    }

    watched = stampsOf (files);
    juce::StringArray notices;

    auto theme = graphite().theme;
    if (failure.isNotEmpty())
    {
        notices.add (failure + " Using " + shippedName + ".");
        chain.clear();
    }

    for (auto link = chain.rbegin(); link != chain.rend(); ++link)
    {
        auto result = resolveTheme (link->second, theme);
        theme = std::move (result.theme);
        problems.addArray (result.problems);
    }

    theme.name = chain.empty() ? juce::String (shippedName) : selected;
    resolved = theme;

    if (! problems.isEmpty())
    {
        const auto parent = chain.size() > 1 ? chain[1].first : juce::String (shippedName);
        notices.add ("Theme \"" + selected + "\": " + problems[0]
                + (problems.size() > 1 ? " (+" + juce::String (problems.size() - 1) + " more)" : juce::String())
                + ". Using " + parent + " for those.");
    }

    if (const auto choice = storage.getFontChoice(); choice != "theme")
    {
        if (const auto family = fonts::find (choice))
            theme.type.fonts.ui = *family;
        else
            notices.add ("Font \"" + choice + "\" isn't installed. Using the theme's font.");
    }

    if (! notices.isEmpty())
        notice (notices.joinIntoString (" "));

    apply (theme);
}

void ThemeManager::apply (const Theme& theme)
{
    lookAndFeel.apply (theme);
    started = true;

    auto& desktop = juce::Desktop::getInstance();
    for (int i = 0; i < desktop.getNumComponents(); ++i)
        desktop.getComponent (i)->sendLookAndFeelChange();   // repaints; ThemedWindows also update their title bar
}

void ThemeManager::notice (const juce::String& message)
{
    if (onNotice != nullptr)
        onNotice (message);
    else
        pendingNotice = message;
}

//==============================================================================
void ThemeManager::selectTheme (const juce::String& name)
{
    storage.setThemeName (name);
    reload();
}

void ThemeManager::setFontChoice (const juce::String& choice)
{
    storage.setFontChoice (choice);
    reload();
}

void ThemeManager::setUiScale (float scale)
{
    storage.setUiScale (scale);
    juce::Desktop::getInstance().setGlobalScaleFactor (storage.getUiScale());
    apply (getTheme());   // windows re-fit their displays on the look-and-feel change
}

void ThemeManager::duplicateTheme()
{
    folder.createDirectory();

    auto base = resolved.name + " copy";
    for (int n = 2; folder.getChildFile (base + ".json").exists(); ++n)
        base = resolved.name + " copy " + juce::String (n);

    // Every key, plus `extends` so keys added in later versions still get Graphite's values.
    const auto full = themeToJson (resolved);
    auto* out = new juce::DynamicObject();
    out->setProperty ("name", base);
    out->setProperty ("extends", shippedName);
    for (const auto& property : full.getDynamicObject()->getProperties())
        if (property.name.toString() != "name")
            out->setProperty (property.name, property.value);

    const auto file = folder.getChildFile (base + ".json");
    file.replaceWithText (juce::JSON::toString (juce::var (out), juce::JSON::FormatOptions{}.withMaxDecimalPlaces (3)) + "\n");

    for (const auto& user : scanUserThemes())
        if (user.file == file)
            selectTheme (user.displayName);
}

//==============================================================================
std::vector<ThemeManager::Stamp> ThemeManager::stampsOf (const std::vector<juce::File>& files) const
{
    std::vector<Stamp> stamps;
    for (const auto& file : files)
        stamps.push_back ({ file, file.getLastModificationTime(), file.getSize() });
    return stamps;
}

void ThemeManager::timerCallback()
{
    std::vector<juce::File> files;
    for (const auto& stamp : watched)
        files.push_back (stamp.file);

    if (stampsOf (files) != watched)
        reload();
}
} // namespace wwd
