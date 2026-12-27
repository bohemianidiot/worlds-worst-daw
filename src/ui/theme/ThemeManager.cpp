#include "ThemeManager.h"
#include "RenderCaches.h"
#include "BinaryData.h"
#include "engine/WholeFile.h"
#include "platform/Platform.h"

namespace wwd
{
ThemeManager::ThemeManager (AppPropertyStorage& s)
    : storage (s), folder (s.getAppPrefsFolder().getChildFile ("themes")),
      trialLock ("WorldsWorstDAW-trial-" + juce::String::toHexString (s.getAppPrefsFolder().getFullPathName().hashCode64()))
{
    juce::Desktop::getInstance().setGlobalScaleFactor (getUiScale());
    fonts::registerBundled();   // before the font migration looks fonts up (graphiteFile registers them too, for tests)
    for (const auto& file : getFontsFolder().findChildFiles (juce::File::findFiles, false, "*.ttf;*.otf;*.woff;*.woff2"))
        fonts::registerFile (file);
    migrateFontChoice();
    loadColourLibrary();
    if (const auto marker = trialMarker(); marker.existsAsFile() && trialLock.enter (0))
    {
        trialLock.exit();
        closedInTheme = marker.loadFileAsString().trim();
        marker.deleteFile();
        storage.setThemeName (shippedName);
        // DRAFT wording
        notice ("The app closed just after \"" + closedInTheme + "\" was picked, so " + shippedName + " is on.");
    }
    reload();
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
    startTimer (500);
}

ThemeManager::~ThemeManager()
{
    endTrial();   // closed as it should be
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

ThemeFile ThemeManager::graphiteFile()
{
    fonts::registerBundled();
    return { shippedName, juce::JSON::parse (juce::String::fromUTF8 (BinaryData::graphite_json, BinaryData::graphite_jsonSize)), true };
}

const std::vector<ThemeFile>& ThemeManager::presets()
{
    // The shipped presets besides Graphite: resources/themes/presets/preset-*.json, by name (DRAFT taste, 11.8).
    static const auto files = []
    {
        std::vector<ThemeFile> out;
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
            if (juce::String (BinaryData::originalFilenames[i]).startsWith ("preset-"))
            {
                int size = 0;
                const auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
                const auto json = juce::JSON::parse (juce::String::fromUTF8 (data, size));
                out.push_back ({ json["name"].toString(), json, true });
            }
        std::sort (out.begin(), out.end(), [] (const ThemeFile& a, const ThemeFile& b) { return a.name < b.name; });
        return out;
    }();
    return files;
}

bool ThemeManager::isOwn (const juce::String& theme) const
{
    return theme != shippedName && std::none_of (presets().begin(), presets().end(), [&] (const ThemeFile& p) { return p.name == theme; });
}

ResolvedTheme ThemeManager::graphite()
{
    return resolveTheme ({ graphiteFile() });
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
    for (const auto& p : presets())
        taken.add (p.name);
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

void ThemeManager::rescan()
{
    juce::StringArray now { shippedName };
    for (const auto& p : presets())
        now.add (p.name);
    for (const auto& theme : scanUserThemes())
        now.add (theme.displayName);
    if (std::exchange (names, now) != now)
        sendChangeMessage();
}

//==============================================================================
std::optional<ThemeManager::UserTheme> ThemeManager::findUser (const juce::String& name) const
{
    for (const auto& user : scanUserThemes())
        if (user.displayName == name)
            return user;
    return std::nullopt;
}

ThemeManager::Chain ThemeManager::chainFor (const juce::String& selected) const
{
    const auto users = scanUserThemes();
    const auto findIn = [&] (const juce::String& name) -> const UserTheme*
    {
        for (const auto& user : users)
            if (user.displayName == name)
                return &user;
        return nullptr;
    };

    // Follow `extends` from the theme down to Graphite: links[0] is the theme itself.
    Chain out;
    std::vector<ThemeFile> links;
    for (auto name = selected; name != shippedName;)
    {
        const auto* user = findIn (name);
        const auto preset = std::find_if (presets().begin(), presets().end(), [&] (const ThemeFile& p) { return p.name == name; });
        if (user == nullptr && preset != presets().end())
        {
            links.push_back (*preset);   // a preset extends Graphite
            break;
        }
        if (user == nullptr)
        {
            if (links.empty())
                out.failure = "Theme \"" + name + "\" isn't in the themes folder.";
            else
                out.problems.add ("extends \"" + name + "\" isn't a theme");
            break;
        }

        out.watched.push_back (user->file);
        juce::var json;
        const auto parsed = juce::JSON::parse (user->file.loadFileAsString(), json);
        if (parsed.failed() || ! json.isObject())
        {
            out.failure = "Theme \"" + name + "\": the file can't be read ("
                          + (parsed.failed() ? parsed.getErrorMessage() : juce::String ("not a JSON object")) + ").";
            break;
        }

        links.push_back ({ name, json, false, folder });
        const auto parent = json.getProperty ("extends", shippedName).toString();
        if (std::any_of (links.begin(), links.end(), [&] (const auto& link) { return link.name == parent; }))
        {
            out.problems.add ("extends \"" + parent + "\" makes a loop");
            links.resize (1);   // a loop has no order to apply, so the theme extends Graphite
            break;
        }
        name = parent;
    }

    out.files.push_back (graphiteFile());
    if (out.failure.isEmpty())
        for (auto link = links.rbegin(); link != links.rend(); ++link)
            out.files.push_back (*link);
    return out;
}

void ThemeManager::reload()
{
    rescan();
    const auto selected = storage.getThemeName();
    auto c = chainFor (selected);

    if (c.failure.isNotEmpty() && started)
    {
        // An editor saving half a file, or deleting then renaming it: never flash. Keep watching the old files too,
        // so the fix (or the file coming back) is noticed.
        for (const auto& stamp : watched)
            if (std::find (c.watched.begin(), c.watched.end(), stamp.file) == c.watched.end())
                c.watched.push_back (stamp.file);

        watched = stampsOf (c.watched);
        notice (c.failure + " Keeping the current look.");
        return;
    }

    watched = stampsOf (c.watched);
    juce::StringArray notices;
    if (c.failure.isNotEmpty())
        notices.add (c.failure + " Using " + shippedName + ".");

    chain = c.files;
    const auto plain = resolveTheme (chain);
    themeOnly = plain.merged;
    auto problems = c.problems;
    problems.addArray (plain.problems);

    if (! problems.isEmpty())
    {
        const auto parent = chain.size() > 2 ? chain[chain.size() - 2].name : juce::String (shippedName);
        notices.add ("Theme \"" + selected + "\": " + problems[0]
                + (problems.size() > 1 ? " (+" + juce::String (problems.size() - 1) + " more)" : juce::String())
                + ". Using " + parent + " for those.");
    }

    if (! notices.isEmpty())
        notice (notices.joinIntoString (" "));

    resolveDraft();
}

void ThemeManager::resolveDraft()
{
    auto result = resolveTheme (chain, getDraft());
    result.theme.name = chain.size() > 1 ? chain.back().name : juce::String (shippedName);
    resolved = result;
    apply (resolved);
}

ResolvedTheme ThemeManager::preview (const juce::String& theme) const
{
    const auto it = drafts.find (theme);
    return resolveTheme (chainFor (theme).files, it != drafts.end() ? it->second : juce::var());
}

void ThemeManager::apply (const ResolvedTheme& theme)
{
    if (step == EffectsStep::full)
        lookAndFeel.apply (theme);
    else
    {
        auto drawn = theme;
        leaveOut (drawn, step);
        lookAndFeel.apply (drawn);
    }
    RenderCaches::clear();
    started = true;

    auto& desktop = juce::Desktop::getInstance();
    for (int i = 0; i < desktop.getNumComponents(); ++i)
    {
        ThemeLookAndFeel::updatePostEffects (*desktop.getComponent (i));
        desktop.getComponent (i)->sendLookAndFeelChange();   // repaints; ThemedWindows also update their title bar
    }
    sendChangeMessage();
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
    closedInTheme.clear();   // another was picked: that answers it
    if (name != getSelectedTheme())
    {
        endTrial();
        keepingUp.startAgain();
        if (name != shippedName)   // a theme can crash the app once, never every time
        {
            trialLock.enter (0);
            writeWhole (trialMarker(), name);
            onTrialUntil = juce::Time::getMillisecondCounterHiRes() + 20000.0;
        }
    }
    storage.setThemeName (name);
    reload();
}

void ThemeManager::endTrial()
{
    if (std::exchange (onTrialUntil, 0.0) > 0.0)
    {
        trialMarker().deleteFile();
        trialLock.exit();
    }
}

void ThemeManager::answerClosedIn (bool again)
{
    const auto name = std::exchange (closedInTheme, {});
    if (again && name.isNotEmpty())
        selectTheme (name);
}

//==============================================================================
EffectsStep ThemeManager::systemStep() const
{
    return ! platform::transparencyOn() ? EffectsStep::plainGlass : platform::savingBattery() ? EffectsStep::still : EffectsStep::full;
}

void ThemeManager::keepUp()
{
    const auto [drawing, frames] = frameTimes::take();
    const auto choice = storage.get (settings::effects);
    auto next = EffectsStep::full;
    asked = EffectsStep::full;
    if (choice != EffectsChoice::automatic)
        next = (EffectsStep) ((int) choice - 1);
    else if (! full)
    {
        const auto s = sound != nullptr ? sound() : Sound();
        keepingUp.look ({ juce::Time::getMillisecondCounterHiRes(), drawing, frames, s.playing, s.load, s.dropouts },
                        [this] (EffectsStep to) { return leavesOutAny (resolved, to); });
        next = asked = std::max (keepingUp.step(), systemStep());
    }
    if (! platform::animationsOn())   // no moving backgrounds, whatever else is chosen; you asked the system, so nothing is said
        next = std::max (next, EffectsStep::still);
    if (std::exchange (step, next) != next)
        apply (resolved);
}

juce::String ThemeManager::fewerEffects() const
{
    if (asked == EffectsStep::full)
        return {};
    // DRAFT wording
    juce::StringArray out;
    if (leavesOutAny (resolved, EffectsStep::still))
        out.add ("the background stands still");
    if (asked >= EffectsStep::plainGlass && leavesOutAny (resolved, EffectsStep::plainGlass))
        out.add ("glass has no blur");
    if (asked >= EffectsStep::flat && leavesOutAny (resolved, EffectsStep::flat))
        out.add ("shadows and glow are off");
    if (out.isEmpty())
        return {};
    const auto why = asked > keepingUp.step() ? (! platform::transparencyOn() ? "Your system has transparency switched off" : "The computer is saving its battery")
                   : keepingUp.why() == KeepingUp::Why::dropout     ? "The sound dropped out"
                   : keepingUp.why() == KeepingUp::Why::audioLoad   ? "The song needs most of the computer"
                   : keepingUp.why() == KeepingUp::Why::busyDrawing ? "Drawing took much of the computer with nothing playing"
                                                                    : "Drawing was slow";
    return juce::String (why) + ", so " + (out.size() > 1 ? out.joinIntoString (", ", 0, out.size() - 1) + " and " + out[out.size() - 1] : out[0]) + ".";
}

void ThemeManager::fullAnyway()
{
    full = true;
    keepUp();
}

void ThemeManager::scaleChanged()
{
    juce::Desktop::getInstance().setGlobalScaleFactor (getUiScale());
    apply (resolved);   // windows re-fit their displays on the look-and-feel change
}

//==============================================================================
bool ThemeManager::hasVariant (const juce::String& mode) const
{
    // The last preset's own variants: a parent's aren't inherited.
    const auto preset = std::find_if (chain.rbegin(), chain.rend(), [] (const ThemeFile& f) { return f.shipped; });
    return preset != chain.rend() && preset->json["variants"].getDynamicObject() != nullptr && preset->json["variants"].hasProperty (mode);
}

const juce::var& ThemeManager::getDraft() const
{
    static const juce::var none;
    const auto it = drafts.find (getSelectedTheme());
    return it != drafts.end() ? it->second : none;
}

bool ThemeManager::hasDraft (const juce::String& theme) const
{
    const auto it = drafts.find (theme);
    return it != drafts.end() && it->second.getDynamicObject() != nullptr && it->second.getDynamicObject()->getProperties().size() > 0;
}

void ThemeManager::setDraft (const juce::var& draft)
{
    drafts[getSelectedTheme()] = themeJson::clone (draft);
    triggerAsyncUpdate();
}

void ThemeManager::edit (const juce::String& path, const juce::var& value)
{
    if (recording != nullptr)
    {
        recording->paths.insert (path);
        if (recording->dry)
            return;
    }

    auto& draft = drafts[getSelectedTheme()];
    const auto theirs = themeJson::get (themeOnly, path);
    // Off (0) on an effect the theme never had is no line either; elsewhere 0 is a value like any other.
    const auto empty = value.isVoid() || (path.startsWith ("post/") && (value.isInt() || value.isDouble()) && (double) value == 0.0);
    if (themeJson::same (value, theirs) || (theirs.isVoid() && empty))
        themeJson::remove (draft, path);
    else
        themeJson::set (draft, path, value);
    triggerAsyncUpdate();
}

void ThemeManager::clear (const juce::String& path)
{
    if (recording != nullptr)
    {
        recording->paths.insert (path);
        if (recording->dry)
            return;
    }
    themeJson::remove (drafts[getSelectedTheme()], path);
    triggerAsyncUpdate();
}

// DRAFT wording
const char* const notSaved = "The theme couldn't be saved: is the disk full? Your changes are still here.";

juce::File ThemeManager::themeFile (const juce::String& name) const
{
    return folder.getChildFile (juce::File::createLegalFileName (name) + ".json");
}

juce::String ThemeManager::cantBeCalled (const juce::String& name) const
{
    if (name.isEmpty())
        return "A theme needs a name.";
    // "mine" and "Mine", or "A/B" and "AB", are one file.
    if (themeNames().contains (name, true) || themeFile (name).existsAsFile())
        return "There's already a theme called \"" + name + "\". Pick another name.";
    return {};
}

bool ThemeManager::writeTheme (const juce::String& name, const juce::var& json)
{
    folder.createDirectory();
    auto out = themeJson::clone (json);
    out.getDynamicObject()->setProperty ("name", name);
    return writeWhole (themeFile (name), juce::JSON::toString (out, juce::JSON::FormatOptions{}.withMaxDecimalPlaces (3)) + "\n");
}

juce::String ThemeManager::save()
{
    const auto name = getSelectedTheme();
    const auto user = findUser (name);
    if (! isOwn (name) || ! user.has_value())
        return name + " is built in: use Save as to keep your changes.";

    const auto file = juce::JSON::parse (user->file.loadFileAsString());
    if (! file.isObject())
        return "Theme \"" + name + "\": the file can't be read, so it isn't changed. Use Save as.";
    if (! writeWhole (user->file, juce::JSON::toString (themeJson::merge (file, bakeDraft (chain, getDraft())),
                                                          juce::JSON::FormatOptions{}.withMaxDecimalPlaces (3)) + "\n"))
        return notSaved;
    drafts.erase (name);
    reload();
    return {};
}

juce::String ThemeManager::saveAs (const juce::String& raw)
{
    const auto name = raw.trim();
    if (const auto problem = cantBeCalled (name); problem.isNotEmpty())
        return problem;

    const auto from = getSelectedTheme();
    const auto baked = bakeDraft (chain, getDraft());
    juce::var json;
    if (const auto user = findUser (from); isOwn (from) && user.has_value())
        json = themeJson::merge (juce::JSON::parse (user->file.loadFileAsString()), baked);
    else
        json = themeJson::merge (juce::JSON::parse ("{ \"extends\": " + juce::JSON::toString (from) + " }"), baked);

    if (! writeTheme (name, json))
        return notSaved;
    drafts.erase (from);
    selectTheme (name);
    return {};
}

void ThemeManager::revert()
{
    drafts.erase (getSelectedTheme());
    triggerAsyncUpdate();
}

void ThemeManager::deleteSelected()
{
    const auto name = getSelectedTheme();
    if (const auto user = findUser (name); isOwn (name) && user.has_value())
        user->file.moveToTrash();
    drafts.erase (name);
    selectTheme (shippedName);
}

juce::String ThemeManager::newTheme (const juce::String& raw)
{
    const auto name = raw.trim();
    if (const auto problem = cantBeCalled (name); problem.isNotEmpty())
        return problem;

    // DRAFT: Graphite's tokens with the Flat look, no effects, zone colours, lights or clip glow, and grey track colours.
    // Graphite's own panel touches (the transport's gradient, the mixer's square strips) get the Flat look's surfaces.
    if (! writeTheme (name, juce::JSON::parse (R"({ "extends": "Graphite",
        "adjust": { "look": "flat", "zoneColours": false },
        "zones": { "transport": { "materials": { "panel": { "fill": "surface", "edge": null, "stroke": { "width": 1, "color": "divider" }, "radius": 6 } } },
                   "mixer": { "materials": { "card": { "fill": "surface.card", "stroke": { "width": 1, "color": "edge" }, "radius": 8 } } } },
        "background": { "kind": "solid", "base": "n0", "grain": 0 },
        "tracks": ["#8A8F98", "#8A8F98", "#8A8F98", "#8A8F98", "#8A8F98"],
        "parts": { "track": { "lane": 0 }, "clip": { "glow": 0 } } })")))
        return notSaved;
    selectTheme (name);
    return {};
}

//==============================================================================
void ThemeManager::migrateFontChoice()
{
    // 1.4's Font preference becomes `adjust.fonts.ui` in a theme of yours, once (theme-engine.md "Appearance page").
    const auto choice = storage.getFontChoice();
    if (choice == "theme")
        return;
    storage.setFontChoice ("theme");
    if (! fonts::find (choice).has_value())
    {
        notice ("Your font \"" + choice + "\" isn't installed any more, so the theme's font is used.");
        return;
    }

    const auto selected = storage.getThemeName();
    auto user = findUser (selected);
    auto json = user.has_value() ? juce::JSON::parse (user->file.loadFileAsString())
                                 : juce::JSON::parse ("{ \"extends\": " + juce::JSON::toString (selected) + " }");
    if (! json.isObject())
        return;
    themeJson::set (json, "adjust/fonts/ui", choice);
    if (user.has_value())
    {
        if (! writeWhole (user->file, juce::JSON::toString (json, juce::JSON::FormatOptions{}.withMaxDecimalPlaces (3)) + "\n"))
            storage.setFontChoice (choice);   // tried again at the next start
    }
    else
    {
        auto name = selected + " (mine)";
        for (int n = 2; findUser (name).has_value(); ++n)
            name = selected + " (mine " + juce::String (n) + ")";
        if (writeTheme (name, json))
            storage.setThemeName (name);
        else
            storage.setFontChoice (choice);
    }
}

void ThemeManager::loadColourLibrary()
{
    const auto json = juce::JSON::parse (storage.getAppPrefsFolder().getChildFile ("colours.json").loadFileAsString());
    const auto strings = [] (const juce::var& v)
    {
        juce::StringArray out;
        if (const auto* a = v.getArray())
            for (const auto& c : *a)
                out.add (c.toString());
        return out;
    };
    colours.recent = strings (json["recent"]);
    colours.saved = strings (json["saved"]);
    if (const auto* groups = json["groups"].getArray())
        for (const auto& g : *groups)
            colours.groups.push_back ({ g["name"].toString(), strings (g["colours"]) });
}

void ThemeManager::saveColourLibrary()
{
    const auto array = [] (const juce::StringArray& s)
    {
        juce::Array<juce::var> out;
        for (const auto& c : s)
            out.add (c);
        return juce::var (out);
    };
    auto* root = new juce::DynamicObject();
    root->setProperty ("recent", array (colours.recent));
    root->setProperty ("saved", array (colours.saved));
    juce::Array<juce::var> groups;
    for (const auto& g : colours.groups)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", g.name);
        o->setProperty ("colours", array (g.colours));
        groups.add (juce::var (o));
    }
    root->setProperty ("groups", groups);
    if (! writeWhole (storage.getAppPrefsFolder().getChildFile ("colours.json"), juce::JSON::toString (juce::var (root)) + "\n"))
        notice ("Your colours couldn't be saved: is the disk full?");   // DRAFT wording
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
    if (onTrialUntil > 0.0 && juce::Time::getMillisecondCounterHiRes() > onTrialUntil)
        endTrial();
    keepUp();

    std::vector<juce::File> files;
    for (const auto& stamp : watched)
        files.push_back (stamp.file);

    if (stampsOf (files) != watched)
        reload();
}
} // namespace wwd
