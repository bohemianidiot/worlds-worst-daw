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
    for (const auto& file : getFontsFolder().findChildFiles (juce::File::findFiles, false, "*.ttf;*.otf;*.woff;*.woff2"))
        fonts::registerFile (file);
    putBackReplaced();
    for (const auto& pack : packsFolder().findChildFiles (juce::File::findDirectories, false))
        registerFontsOf (pack);
    // A pack that was only being tried when the app went away: back to what you wore.
    const auto before = beforeFile().loadFileAsString().trim();
    offerFolder().deleteRecursively();
    if (before.isNotEmpty())
        storage.setThemeName (before);
    loadColourLibrary();
    migrateFontChoice();
    if (const auto marker = trialMarker(); marker.existsAsFile() && trialLock.enter (0))
    {
        trialLock.exit();
        closedInTheme = marker.loadFileAsString().trim();
        marker.deleteFile();
        if (before.isEmpty())
            storage.setThemeName (shippedName);
        // DRAFT wording
        notice ("The app closed just after \"" + closedInTheme + "\" was picked, so " + getSelectedTheme() + " is on.");
        if (before.isNotEmpty())   // it was only being tried, and is gone
            closedInTheme.clear();
    }
    reload();
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
    juce::Desktop::getInstance().addDarkModeSettingListener (this);
    startTimer (500);
}

ThemeManager::~ThemeManager()
{
    juce::Desktop::getInstance().removeDarkModeSettingListener (this);
    wearTyped();
    declineOffered();
    writeChanges();
    endTrial();   // closed as it should be
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

ThemeFile ThemeManager::graphiteFile()
{
    return { shippedName, juce::JSON::parse (juce::String::fromUTF8 (BinaryData::graphite_json, BinaryData::graphite_jsonSize)), true };
}

const std::vector<ThemeFile>& ThemeManager::presets()
{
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
    return std::none_of (look::shipped().begin(), look::shipped().end(), [&] (const look::Sheet& s) { return s.name == theme; });
}

ResolvedTheme ThemeManager::graphite()
{
    const auto painted = look::paint (look::Look ({ look::shipped().front() }));
    return resolveMerged (painted.window, painted.zones);
}

juce::String ThemeManager::takeNotice()
{
    return std::exchange (pendingNotice, {});
}

//==============================================================================
std::vector<ThemeManager::UserTheme> ThemeManager::scanUserThemes() const
{
    auto files = folder.findChildFiles (juce::File::findFiles, false, "*.look;*.json");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFileName().compareIgnoreCase (b.getFileName()) < 0; });

    juce::StringArray taken;
    for (const auto& s : look::shipped())
        taken.add (portableName (s.name));
    std::vector<UserTheme> themes;
    const auto add = [&] (const juce::File& file, const juce::String& said, const juce::File& pack)
    {
        const auto base = said.isNotEmpty() ? said : file.getFileNameWithoutExtension();
        auto name = base;
        // Names that differ only in capitals, or in what a file can't be called, would share one file of changes.
        for (int n = 2; taken.contains (portableName (name), true); ++n)
            name = base + " (" + juce::String (n) + ")";
        taken.add (portableName (name));
        themes.push_back ({ name, file, base, pack });
    };

    for (const auto& file : files)
    {
        const auto isOld = file.hasFileExtension ("json");
        if (isOld && file.withFileExtension ("look").existsAsFile())
            continue;   // saved since as a .look, and kept
        const auto text = file.loadFileAsString();
        add (file, isOld ? juce::JSON::parse (text).getProperty ("name", {}).toString() : look::read (text).name, {});
    }

    // Then what came in packs; one on offer stands where the one it would replace does.
    juce::Array<juce::File> folders;
    const auto waiting = offerFolder().findChildFiles (juce::File::findDirectories, false);
    for (const auto& pack : packsFolder().findChildFiles (juce::File::findDirectories, false))
        if (std::none_of (waiting.begin(), waiting.end(), [&] (const juce::File& o) { return o.getFileName().equalsIgnoreCase (pack.getFileName()); }))
            folders.add (pack);
    std::sort (folders.begin(), folders.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFileName().compareIgnoreCase (b.getFileName()) < 0; });
    folders.addArray (waiting);   // last, so it's the newcomer whose name gives way
    for (const auto& pack : folders)
    {
        auto looks = pack.findChildFiles (juce::File::findFiles, false, "*.look");
        std::sort (looks.begin(), looks.end(), [] (const juce::File& a, const juce::File& b)
                   { return a.getFileName().compareIgnoreCase (b.getFileName()) < 0; });
        for (const auto& file : looks)
            add (file, look::read (file.loadFileAsString()).name, pack);
    }

    return themes;
}

void ThemeManager::rescan()
{
    juce::StringArray now;
    for (const auto& s : look::shipped())
        now.add (s.name);
    packs.clear();
    for (const auto& theme : scanUserThemes())
    {
        now.add (theme.displayName);
        if (theme.pack != juce::File())
            packs[theme.displayName] = { theme.pack, pack::readAbout (theme.pack) };
    }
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

const ThemeManager::Converted& ThemeManager::converted (const UserTheme& theme, const std::vector<UserTheme>& users) const
{
    auto& out = conversions[theme.file.getFullPathName()];
    std::vector<juce::File> files;
    for (const auto& stamp : out.files)
        files.push_back (stamp.file);
    if (! files.empty() && stampsOf (files) == out.files)
        return out;

    // Follow `extends` from the theme down to Graphite: links[0] is the theme itself.
    out = {};
    files.clear();
    std::vector<ThemeFile> links;
    juce::String restsOn;   // a .look theme that was never a .json one
    for (auto name = theme.displayName; name != shippedName;)
    {
        const auto user = std::find_if (users.begin(), users.end(), [&] (const UserTheme& u) { return u.displayName == name; });
        const auto preset = std::find_if (presets().begin(), presets().end(), [&] (const ThemeFile& p) { return p.name == name; });
        if (preset != presets().end())
        {
            links.push_back (*preset);   // a preset extends Graphite
            break;
        }
        if (user == users.end())
        {
            out.problems.add ("extends \"" + name + "\" isn't a theme");
            break;
        }
        // One saved since as a .look still has its old file, which is what this one was made on.
        const auto file = user->file.withFileExtension ("json");
        files.push_back (file);
        if (! file.existsAsFile())
        {
            restsOn = name;
            break;
        }
        juce::var json;
        const auto parsed = juce::JSON::parse (file.loadFileAsString(), json);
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
    out.files = stampsOf (files);
    if (out.failure.isEmpty())
    {
        std::vector<ThemeFile> chain { graphiteFile() };
        chain.insert (chain.end(), links.rbegin(), links.rend());
        out.text = look::fromOld (chain, {}, theme.displayName, look::shipped().front(), out.problems);
        if (restsOn.isNotEmpty())
            out.text = look::titled (out.text, theme.displayName, restsOn);
    }
    return out;
}

ThemeManager::Chain ThemeManager::chainFor (const juce::String& selected) const
{
    const auto users = scanUserThemes();
    Chain out;
    std::vector<look::Sheet> links;   // the theme itself first
    juce::StringArray seen;
    for (auto name = selected; name != shippedName;)
    {
        const auto user = std::find_if (users.begin(), users.end(), [&] (const UserTheme& u) { return u.displayName == name; });
        const auto ours = std::find_if (look::shipped().begin(), look::shipped().end(), [&] (const look::Sheet& s) { return s.name == name; });
        look::Sheet sheet;
        if (ours != look::shipped().end())
            sheet = *ours;
        else if (user == users.end())
        {
            if (links.empty())
                out.failure = "Theme \"" + name + "\" isn't in the themes folder.";
            else
                out.problems.add ("it is from \"" + name + "\", which isn't here, so it is from " + shippedName);
            break;
        }
        else if (user->file.hasFileExtension ("json"))
        {
            const auto& old = converted (*user, users);
            for (const auto& stamp : old.files)
                out.watched.push_back (stamp.file);
            out.problems.addArray (old.problems);
            if (old.failure.isNotEmpty())
            {
                out.failure = old.failure;
                break;
            }
            sheet = look::read (old.text);
        }
        else
        {
            out.watched.push_back (user->file);
            const auto text = user->file.loadFileAsString().replace ("\r\n", "\n");
            if (text.trim().isEmpty())
            {
                out.failure = "Theme \"" + name + "\": the file is empty or can't be read.";
                break;
            }
            sheet = look::read (text);
            if (user->pack != juce::File())
                sheet.marksIn = user->pack.getRelativePathFrom (folder).replaceCharacter ('\\', '/') + "/marks/";
        }
        sheet.name = name;
        auto parent = sheet.from.isNotEmpty() ? sheet.from : juce::String (shippedName);
        if (ours == look::shipped().end())
        {
            out.yours.push_back (*user);
            // One from a pack rests on another in it or on one of the app's, never on whatever of yours has that name.
            if (user->pack != juce::File())
            {
                const auto beside = std::find_if (users.begin(), users.end(), [&] (const UserTheme& u)
                                                  { return u.pack == user->pack && u.said == parent && u.file != user->file; });
                if (beside != users.end())
                    parent = beside->displayName;
                else if (isOwn (parent))
                {
                    out.problems.add ("it is from \"" + parent + "\", which isn't in its pack, so it is from " + shippedName);
                    parent = shippedName;
                }
            }
        }
        links.push_back (std::move (sheet));
        seen.add (name);
        if (seen.contains (parent))
        {
            out.problems.add ("it is from \"" + parent + "\", which is from it: that makes a loop");
            links.resize (1);
            break;
        }
        name = parent;
    }

    out.sheets.push_back (look::shipped().front());
    if (out.failure.isEmpty())
        out.sheets.insert (out.sheets.end(), links.rbegin(), links.rend());
    return out;
}

void ThemeManager::reload()
{
    rescan();
    const auto selected = storage.getThemeName();
    auto c = chainFor (selected);
    c.watched.push_back (changesFile (selected));
    if (auto& mine = changesTo (selected); ! mine.unsaved)   // edited by hand
        mine.text = changesFile (selected).loadFileAsString().replace ("\r\n", "\n");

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
    sheets = std::move (c.sheets);
    wear();

    juce::StringArray notices;
    if (c.failure.isNotEmpty())
        notices.add (c.failure + " Using " + shippedName + ".");
    // What can't be used: in the files on the way, in your own themes' lines, then in your changes.
    auto problems = c.problems;
    const auto found = worn->problems();
    for (size_t i = 0; i < sheets.size(); ++i)
        if (isOwn (sheets[i].name))
            for (const auto& p : found[i])
                problems.add (p.shown());
    if (! problems.isEmpty())
        notices.add ("Theme \"" + selected + "\": " + problems[0] + (problems.size() > 1 ? " (+" + juce::String (problems.size() - 1) + " more)" : juce::String()));
    if (const auto& mine = found.back(); ! mine.empty())
        notices.add ("Your changes to " + selected + ": " + mine[0].shown() + (mine.size() > 1 ? " (+" + juce::String ((int) mine.size() - 1) + " more)" : juce::String()));
    if (! notices.isEmpty())
        notice (notices.joinIntoString (" "));
}

void ThemeManager::wear()
{
    cancelPendingUpdate();
    auto all = sheets;
    all.push_back (look::read (changesTo (getSelectedTheme()).text));
    all.back().mine = true;
    worn = std::make_unique<look::Look> (std::move (all), juce::Desktop::getInstance().isDarkModeActive());
    const auto painted = look::paint (*worn);
    resolved = resolveMerged (painted.window, painted.zones, folder);
    resolved.theme.name = sheets.back().name;

    const auto dark = worn->isDark();
    if (! plain.contains (dark))
    {
        std::vector<look::Sheet> graphite { look::shipped().front(), look::read (dark ? "mode: dark" : "mode: light") };
        graphite.back().mine = true;
        plain[dark] = resolveZone (look::paint (look::Look (std::move (graphite)), look::panelKey (Zone::settings)), Zone::look);
    }
    auto own = plain[dark];
    own.gap = resolved.theme.gap;   // it's docked among the others
    lookAndFeel.applyPlain (own);
    apply (resolved);
}

look::Look ThemeManager::lookOf (const juce::String& theme) const
{
    auto all = chainFor (theme).sheets;
    all.push_back (look::read (changesTo (theme).text));
    all.back().mine = true;
    return look::Look (std::move (all), juce::Desktop::getInstance().isDarkModeActive());
}

void ThemeManager::darkModeSettingChanged()
{
    triggerAsyncUpdate();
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
    if (offer.has_value())
    {
        if (offer->themes.contains (name))
            return tryOffered (name);
        offer->trying = false;
        beforeFile().deleteFile();
    }
    wearTyped();
    closedInTheme.clear();   // another was picked: that answers it
    if (name != getSelectedTheme())
        beginTrial (name);
    storage.setThemeName (name);
    reload();
}

void ThemeManager::beginTrial (const juce::String& theme)
{
    endTrial();
    keepingUp.startAgain();
    if (theme != shippedName)   // a theme can crash the app once, never every time
    {
        trialLock.enter (0);
        writeWhole (trialMarker(), theme);
        onTrialUntil = juce::Time::getMillisecondCounterHiRes() + 20000.0;
    }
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
// DRAFT wording
const char* const notSaved = "The theme couldn't be saved: is the disk full? Your changes are still here.";

juce::File ThemeManager::changesFile (const juce::String& theme) const
{
    return folder.getSiblingFile ("changes").getChildFile (portableName (theme) + ".look");
}

ThemeManager::Changes& ThemeManager::changesTo (const juce::String& theme) const
{
    if (const auto known = changes.find (theme); known != changes.end())
        return known->second;
    return changes[theme] = { changesFile (theme).loadFileAsString().replace ("\r\n", "\n"), false };
}

void ThemeManager::writeChanges()
{
    for (auto& [theme, c] : changes)
        if (c.unsaved && ! (offer.has_value() && offer->tried.contains (theme)))   // those wait for your yes
        {
            const auto file = changesFile (theme);
            const auto ok = c.text.trim().isEmpty() ? ! file.existsAsFile() || file.deleteFile()
                                                    : file.getParentDirectory().createDirectory().wasOk() && writeWhole (file, c.text);
            if (! ok && ! c.said)
                notice ("Your changes to " + theme + " couldn't be saved: is the disk full?");   // DRAFT wording
            c.unsaved = c.said = ! ok;   // said once, and tried until it works
            for (auto& stamp : watched)
                if (stamp.file == file)
                    stamp = stampsOf ({ file }).front();
        }
}

void ThemeManager::change (const juce::String& text, const juce::String& what)
{
    const auto theme = getSelectedTheme();
    auto& mine = changesTo (theme);
    if (text == mine.text)
        return;
    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (history.empty() || what.isEmpty() || history.back().theme != theme || what != lastChanged || (! held && now - lastChange > 900.0))
        history.push_back ({ theme, mine.text });
    if (history.size() > 200)
        history.erase (history.begin());
    mine.text = text;
    mine.unsaved = true;
    triggerAsyncUpdate();
    lastChanged = what;
    lastChange = now;
}

void ThemeManager::set (const juce::String& key, const juce::String& value, const juce::String& panel)
{
    wearTyped();
    change (look::withLine (changesTo (getSelectedTheme()).text, key, panel, value, worn->isDark() ? "dark" : "light"), panel + ">" + key);
}

void ThemeManager::setName (const juce::String& name, const juce::String& value)
{
    wearTyped();
    change (look::withName (changesTo (getSelectedTheme()).text, name, value), "let " + name);
}

void ThemeManager::clear (const juce::String& key, const juce::String& panel)
{
    wearTyped();
    change (look::withoutLine (changesTo (getSelectedTheme()).text, key, panel, worn->isDark() ? "dark" : "light"), {});
}

void ThemeManager::clearName (const juce::String& name)
{
    wearTyped();
    change (look::withoutName (changesTo (getSelectedTheme()).text, name), {});
}

bool ThemeManager::isNameChanged (const juce::String& name) const
{
    return look::read (changesTo (getSelectedTheme()).text).findName (name) != nullptr;
}

juce::String ThemeManager::textOf (Source source) const
{
    return source == Source::changes ? changesTo (getSelectedTheme()).text : sheets.back().text.replace ("\r\n", "\n");
}

bool ThemeManager::canWriteTheme() const
{
    const auto user = findUser (getSelectedTheme());
    return user.has_value() && user->pack == juce::File() && user->file.hasFileExtension ("look") && sheets.back().name == getSelectedTheme();
}

void ThemeManager::writeText (Source source, const juce::String& text)
{
    if (source == Source::changes)
        return change (text, "code");
    if (! canWriteTheme())
        return notice (getSelectedTheme() + " can't be changed here. Use Save as.");
    const auto file = findUser (getSelectedTheme())->file;
    const auto named = look::titled (text, getSelectedTheme(), {});
    if (! writeWhole (file, file.loadFileAsString().contains ("\r\n") ? named.replace ("\n", "\r\n") : named))
        return notice (notSaved);
    auto now = look::read (named);
    if (now.from != sheets.back().from)
        return reload();   // it rests on another theme
    for (auto& stamp : watched)
        if (stamp.file == file)
            stamp = stampsOf ({ file }).front();
    sheets.back() = std::move (now);
    triggerAsyncUpdate();
}

void ThemeManager::typeText (Source source, const juce::String& text)
{
    typed = Typed { source, text };
    typedTimer.startTimer (300);
}

void ThemeManager::wearTyped()
{
    typedTimer.stopTimer();
    if (const auto t = std::exchange (typed, std::nullopt))
        writeText (t->source, t->text);
}

std::vector<look::Problem> ThemeManager::problemsIn (Source source) const
{
    auto found = worn->problems();
    return found[found.size() - (source == Source::changes ? 1 : 2)];
}

void ThemeManager::hold (bool on)
{
    if (std::exchange (held, on) != on)
        lastChanged = {};   // a drag is a step of its own
}

void ThemeManager::undo()
{
    wearTyped();
    if (history.empty())
        return;
    const auto step = history.back();
    history.pop_back();
    lastChanged = {};
    changes[step.theme] = { step.text, true };
    if (step.theme != getSelectedTheme() && themeNames().contains (step.theme))
        selectTheme (step.theme);
    else
        triggerAsyncUpdate();
}

bool ThemeManager::hasChanges (const juce::String& theme) const
{
    const auto s = look::read (changesTo (theme).text);
    return ! s.names.empty() || std::any_of (s.lines.begin(), s.lines.end(), [] (const look::Line& l) { return l.key != "mode"; });
}

void ThemeManager::dropChanges()
{
    wearTyped();
    // The mode is how you wear it, so it stays.
    juce::String kept;
    for (const auto& l : look::read (changesTo (getSelectedTheme()).text).lines)
        if (l.key == "mode")
            kept = "mode: " + l.value + "\n";
    change (kept, {});
}

void ThemeManager::forgetSteps (const juce::String& theme)
{
    std::erase_if (history, [&] (const Step& s) { return s.theme == theme; });
}

juce::File ThemeManager::themeFile (const juce::String& name) const
{
    return folder.getChildFile (portableName (name) + ".look");
}

juce::String ThemeManager::cantBeCalled (const juce::String& name) const
{
    if (name.isEmpty())
        return "A theme needs a name.";
    // "mine" and "Mine", or "A/B" and "A:B", are one file.
    if (themeNames().contains (name, true) || themeFile (name).existsAsFile() || themeFile (name).withFileExtension ("json").existsAsFile())
        return "There's already a theme called \"" + name + "\". Pick another name.";
    return {};
}

juce::String ThemeManager::save()
{
    wearTyped();
    const auto name = getSelectedTheme();
    const auto user = findUser (name);
    if (! user.has_value())
        return name + " comes with the app: use Save as to keep your changes.";
    if (user->pack != juce::File())
        return name + " came in a pack: use Save as to keep your changes in a theme of your own.";
    const auto c = chainFor (name);
    if (c.failure.isNotEmpty())
        return c.failure + " It isn't changed. Use Save as.";
    // A .json theme gets a .look beside it, which is the one read from now on; the old file stays.
    const std::vector<look::Sheet> under (c.sheets.begin(), c.sheets.end() - 1);
    if (! writeWhole (user->file.withFileExtension ("look"),
                      look::withChanges (under, look::titled (c.sheets.back().text, name, {}), look::read (changesTo (name).text))))
        return notSaved;
    dropChanges();
    forgetSteps (name);   // your changes are the theme's now: a step back would lay them over it again
    reload();
    return {};
}

juce::String ThemeManager::saveAs (const juce::String& raw)
{
    wearTyped();
    const auto name = raw.trim();
    if (const auto problem = cantBeCalled (name); problem.isNotEmpty())
        return problem;

    const auto from = getSelectedTheme();
    const auto c = chainFor (from);
    if (c.failure.isNotEmpty())
        return c.failure;
    if (offer.has_value() && offer->themes.contains (from))
        return "You're only trying " + from + ". Install it first.";
    // One of the app's themes, or of a pack's, is what the new one is from; one of yours is copied, so it can be deleted.
    const auto own = isOwn (from) && packOf (from) == nullptr;
    const std::vector<look::Sheet> under (c.sheets.begin(), c.sheets.end() - (own ? 1 : 0));
    const auto start = own ? look::titled (c.sheets.back().text, name, {}) : look::titled ({}, name, from);
    if (! folder.createDirectory().wasOk() || ! writeWhole (themeFile (name), look::withChanges (under, start, look::read (changesTo (from).text))))
        return notSaved;
    juce::String mode;
    for (const auto& l : look::read (changesTo (from).text).lines)
        if (l.key == "mode")
            mode = "mode: " + l.value + "\n";
    changes[name] = { mode, true };
    dropChanges();
    forgetSteps (from);
    selectTheme (name);
    return {};
}

void ThemeManager::deleteSelected()
{
    wearTyped();
    const auto name = getSelectedTheme();
    if (offer.has_value() && offer->themes.contains (name))
        return declineOffered();
    const auto user = findUser (name);
    if (user.has_value() && user->pack != juce::File())
    {
        const auto beside = themesBeside (name);
        fonts::forgetFilesIn (user->pack);
        if (! user->pack.moveToTrash())
        {
            registerFontsOf (user->pack);
            return notice ("\"" + name + "\" couldn't be removed.");   // DRAFT wording
        }
        for (const auto& theme : beside)
        {
            changes[theme] = { {}, true };
            forgetSteps (theme);
        }
    }
    else if (user.has_value())
        for (const auto* ending : { "look", "json" })   // both, or the old one would come back
            if (const auto file = user->file.withFileExtension (ending); file.existsAsFile() && ! file.moveToTrash())
                return notice ("\"" + name + "\" couldn't be removed.");   // DRAFT wording
    changes[name] = { {}, true };
    writeChanges();
    forgetSteps (name);
    selectTheme (shippedName);
}

juce::String ThemeManager::newTheme (const juce::String& raw)
{
    wearTyped();
    const auto name = raw.trim();
    if (const auto problem = cantBeCalled (name); problem.isNotEmpty())
        return problem;
    if (! folder.createDirectory().wasOk() || ! writeWhole (themeFile (name), look::titled ({}, name, shippedName)))
        return notSaved;
    selectTheme (name);
    return {};
}

juce::StringArray ThemeManager::colourNames() const
{
    juce::StringArray out;
    for (const auto& s : sheets)
        for (const auto& n : s.names)
            if (const auto v = worn->trial ("accent", n.name, {}); v.has_value() && v->kind == look::Value::Kind::colour)
                out.addIfNotAlreadyThere (n.name);
    return out;
}

juce::Colour ThemeManager::colourOf (const juce::String& text) const
{
    if (text.startsWithChar ('#') && text.length() == 9)   // as colours.json has always kept them
        return juce::Colour ((juce::uint32) text.substring (1, 7).getHexValue32()).withAlpha ((juce::uint8) text.substring (7).getHexValue32());
    const auto v = worn->trial ("accent", text, {});
    return v.has_value() ? v->colour : juce::Colours::transparentBlack;
}

//==============================================================================
// Packs. All wording is DRAFT.

namespace
{
/** A theme's text with a first line that says what it's called here, and what it rests on here. */
juce::String headed (const juce::String& text, const juce::String& name, const juce::String& from)
{
    auto lines = juce::StringArray::fromLines (text);
    for (auto& l : lines)
        if ((l.trim() + " ").startsWith ("theme "))   // in its place, so the lines keep their numbers
        {
            l = look::titled ({}, name, from).trim();
            return lines.joinIntoString ("\n");
        }
    return look::titled (text, name, from);
}
} // namespace

void ThemeManager::registerFontsOf (const juce::File& pack)
{
    auto files = pack.getChildFile ("fonts").findChildFiles (juce::File::findFiles, false, "*.ttf;*.otf");
    files.sort();
    for (const auto& file : files)
    {
        // This computer's own font of that name stays the one everything uses.
        juce::MemoryBlock data;
        if (file.loadFileAsData (data) && ! fonts::installedNames().contains (fonts::nameIn (data)))
            fonts::registerFile (file);
    }
}

juce::String ThemeManager::offerPack (const juce::File& file)
{
    wearTyped();
    pack::Pack pack;
    if (const auto problem = pack::open (file, pack); problem.isNotEmpty())
        return "\"" + file.getFileName() + "\" can't be installed. " + problem;
    declineOffered();

    writeChanges();
    const auto name = portableName (pack.about.name);
    auto written = pack::writeFolder (pack, offerFolder().getChildFile (name));
    // What each is called here goes in its file: a name that was free or taken today is the same theme tomorrow.
    std::vector<UserTheme> found;
    for (const auto& theme : scanUserThemes())
        if (theme.pack.isAChildOf (offerFolder()))
            found.push_back (theme);
    for (const auto& theme : found)
    {
        const auto text = theme.file.loadFileAsString();
        auto from = look::read (text).from;
        const auto parent = std::find_if (found.begin(), found.end(), [&] (const UserTheme& u) { return u.said == from && u.file != theme.file; });
        if (parent != found.end())
            from = parent->displayName;
        written = written && writeWhole (theme.file, headed (text, theme.displayName, from));
    }
    if (! written)
    {
        offerFolder().deleteRecursively();
        return "\"" + file.getFileName() + "\" couldn't be unpacked: is the disk full?";
    }
    registerFontsOf (offerFolder().getChildFile (name));
    Offer o { ++offers, std::move (pack), {}, std::nullopt, {}, false };
    if (const auto old = packsFolder().getChildFile (name); old.isDirectory())
        o.replaces = pack::readAbout (old);
    for (const auto& theme : found)   // the one it's named after first: others may only be what that rests on
        o.themes.insert (theme.said == o.pack.about.name ? 0 : -1, theme.displayName);
    offer = std::move (o);
    rescan();
    sendChangeMessage();
    return {};
}

namespace
{
/** The files and fonts a theme's lines name. */
struct Named { juce::StringArray marks, fonts; };

Named namedIn (const look::Sheet& sheet)
{
    Named out;
    const auto look = [&out] (juce::String rest, bool isFont)
    {
        while (rest.containsChar ('"'))
        {
            const auto isMark = rest.upToFirstOccurrenceOf ("\"", false, false).removeCharacters (" ").endsWith ("mark(");
            rest = rest.fromFirstOccurrenceOf ("\"", false, false);
            const auto said = rest.upToFirstOccurrenceOf ("\"", false, false).trim();
            rest = rest.fromFirstOccurrenceOf ("\"", false, false);
            if (isMark)
                out.marks.addIfNotAlreadyThere (said);
            else if (isFont)
                for (const auto& f : juce::StringArray::fromTokens (said, ",", "'"))
                    if (const auto font = f.trim().unquoted(); font.isNotEmpty())
                        out.fonts.addIfNotAlreadyThere (font);
        }
    };
    for (const auto& l : sheet.lines)
        if (const auto* row = look::findRow (l.key))
            look (l.value, row->setting->type == look::Type::font);
    for (const auto& n : sheet.names)
        look (n.value, true);
    return out;
}

/** The name of a mark's file, without where it is. */
juce::String markName (const juce::String& said) { return portableName (said.replaceCharacter ('\\', '/').fromLastOccurrenceOf ("/", false, false)); }
} // namespace

juce::StringArray ThemeManager::notesOn (const juce::String& theme) const
{
    const auto c = chainFor (theme);
    auto all = c.sheets;
    all.push_back (look::read (changesTo (theme).text));
    all.back().mine = true;
    const look::Look look (std::move (all), juce::Desktop::getInstance().isDarkModeActive());
    const auto painted = look::paint (look);
    const auto shown = resolveMerged (painted.window, painted.zones, folder);

    juce::StringArray out;
    const auto drawing = renderingCost (shown);
    out.add ("Drawing cost: " + drawing.level + (drawing.drivers.isEmpty() ? juce::String() : " (" + drawing.drivers.joinIntoString (", ") + ")") + ".");
    const auto text = readability (shown);
    out.add (text.passes() ? juce::String ("Text is readable everywhere.") : "Some text is hard to read in " + juce::String (zoneLabel (text.zone)) + ".");
    for (const auto& p : c.problems)
        out.add (p.substring (0, 1).toUpperCase() + p.substring (1) + ".");
    const auto found = look.problems();
    const auto list = [&out] (const juce::String& what, const std::vector<look::Problem>& problems)
    {
        for (size_t i = 0; i < std::min (problems.size(), (size_t) 5); ++i)
            out.add (what + problems[i].shown().substring (0, 160));
        if (problems.size() > 5)
            out.add ("And " + juce::String (problems.size() - 5) + " more lines that won't work.");
    };
    list ("Won't work here: ", found[found.size() - 2]);
    list ("Your change that no longer fits: ", found.back());
    for (const auto& sheet : c.sheets)
        if (sheet.marksIn.isNotEmpty())
        {
            const auto named = namedIn (sheet);
            for (const auto& mark : named.marks)
                if (pack::shapesOf (folder.getChildFile (sheet.marksIn + markName (mark)).loadFileAsString()) == nullptr)
                    out.addIfNotAlreadyThere ("The corner mark \"" + markName (mark).substring (0, 60) + "\" isn't in the pack, so there is none.");
            for (const auto& font : named.fonts)
                if (! fonts::find (font).has_value())
                    out.addIfNotAlreadyThere ("The font \"" + font.substring (0, 60) + "\" isn't here, so the main font stands in.");
        }
    return out;
}

void ThemeManager::tryOffered (const juce::String& theme)
{
    if (! offer.has_value() || ! offer->themes.contains (theme))
        return;
    wearTyped();
    closedInTheme.clear();
    if (! std::exchange (offer->trying, true))
    {
        offer->before = getSelectedTheme();
        writeWhole (beforeFile(), offer->before);
    }
    if (! offer->tried.contains (theme))
    {
        writeChanges();   // what you changed before trying it is yours
        offer->tried.add (theme);
    }
    beginTrial (theme);   // also when it has the name of the one you're wearing
    storage.setThemeName (theme);
    reload();
}

/** A pack an install moved aside: back where it was if nothing took its place, else to the bin. */
void ThemeManager::putBackReplaced()
{
    for (const auto& old : replacedFolder().findChildFiles (juce::File::findDirectories, false))
        if (const auto place = packsFolder().getChildFile (old.getFileName()); place.isDirectory())
            old.moveToTrash();
        else
            old.moveFileTo (place);
}

juce::String ThemeManager::installOffered()
{
    if (! offer.has_value())
        return {};
    const auto from = offerFolder().getChildFile (portableName (offer->pack.about.name));
    const auto to = packsFolder().getChildFile (from.getFileName()), old = replacedFolder().getChildFile (from.getFileName());
    // The old one steps aside, and comes back if the new one can't take its place, at the next start if need be.
    wearTyped();
    putBackReplaced();
    if (! packsFolder().createDirectory().wasOk() || ! replacedFolder().createDirectory().wasOk() || (to.isDirectory() && ! to.moveFileTo (old)))
        return "The pack couldn't be installed: another program may be using its folder.";
    if (! from.moveFileTo (to))
    {
        old.moveFileTo (to);
        return "The pack couldn't be installed: is the disk full?";
    }
    fonts::forgetFilesIn (to);
    fonts::forgetFilesIn (offerFolder());
    registerFontsOf (to);
    putBackReplaced();
    offerFolder().deleteRecursively();
    const auto theme = offer->themes.contains (getSelectedTheme()) ? getSelectedTheme() : offer->themes[0];
    offer.reset();
    beginTrial (theme);
    storage.setThemeName (theme);
    reload();
    sendChangeMessage();
    return {};
}

void ThemeManager::declineOffered()
{
    if (! offer.has_value())
        return;
    wearTyped();
    const auto gone = *std::exchange (offer, std::nullopt);
    fonts::forgetFilesIn (offerFolder());
    offerFolder().deleteRecursively();
    rescan();
    for (const auto& theme : gone.tried)   // what you changed while trying it goes with it: the file has what was there before
    {
        changes.erase (theme);
        forgetSteps (theme);
    }
    if (gone.trying)
    {
        endTrial();
        storage.setThemeName (gone.before);
        reload();
    }
    sendChangeMessage();
}

const pack::About* ThemeManager::packOf (const juce::String& theme) const
{
    const auto found = packs.find (theme);
    return found != packs.end() ? &found->second.about : nullptr;
}

juce::StringArray ThemeManager::madeFrom (const juce::StringArray& themes) const
{
    juce::StringArray out;
    for (const auto& user : scanUserThemes())
        if (user.pack == juce::File() && user.file.hasFileExtension ("look") && themes.contains (look::read (user.file.loadFileAsString()).from))
            out.add (user.displayName);
    return out;
}

juce::StringArray ThemeManager::themesBeside (const juce::String& theme) const
{
    juce::StringArray out;
    if (const auto found = packs.find (theme); found != packs.end())
        for (const auto& [name, in] : packs)
            if (in.folder == found->second.folder)
                out.add (name);
    return out;
}

juce::String ThemeManager::packSelected (pack::Pack& out, juce::StringArray& notes) const
{
    const auto name = getSelectedTheme();
    if (! isOwn (name))
        return name + " comes with the app, so everyone has it. Save as makes one of your own to share.";
    const auto c = chainFor (name);
    if (c.failure.isNotEmpty())
        return c.failure;
    out = {};
    out.about.name = name;
    const auto bytes = [] (const juce::String& text) { return juce::MemoryBlock (text.toRawUTF8(), text.getNumBytesAsUTF8()); };
    juce::StringArray fontsDone;
    const auto mine = c.sheets.size() - 1;
    for (size_t i = c.sheets.size(); i-- > 0;)
    {
        const auto& sheet = c.sheets[i];
        if (! isOwn (sheet.name))
            break;   // the app's: everyone has it, and it rests on no one else's
        auto text = headed (sheet.text, sheet.name, c.sheets[i - 1].name);
        const auto& changed = changesTo (name).text;
        if (i == mine && hasChanges (name))
            text = look::withChanges ({ c.sheets.begin(), c.sheets.end() - 1 }, text, look::read (changed));
        out.looks.push_back ({ portableName (sheet.name) + ".look", bytes (text) });
        if (i != mine)
            notes.add ("\"" + sheet.name + "\" goes with it, because yours is made from it" + (packOf (sheet.name) != nullptr ? ". It isn't yours: check its licence" : "") + ".");

        // The files its lines name. A mark in your changes is beside your themes, like your own.
        const auto now = namedIn (look::read (text));
        for (const auto& said : now.marks)
        {
            const auto fileName = markName (said);
            auto file = folder.getChildFile (sheet.marksIn + fileName);
            if (sheet.marksIn.isEmpty() || ! file.existsAsFile())
                file = folder.getChildFile (said);
            const auto shapes = pack::cleanMark (file.isAChildOf (folder) ? file.loadFileAsString() : juce::String());
            const auto known = std::find_if (out.marks.begin(), out.marks.end(), [&] (const pack::Part& p) { return p.name.equalsIgnoreCase (fileName); });
            if (shapes.isEmpty())
                notes.addIfNotAlreadyThere ("The corner mark \"" + fileName + "\" can't be read, so it's left out.");
            else if (known == out.marks.end())
                out.marks.push_back ({ fileName, bytes (shapes) });
            else if (known->data != bytes (shapes))
                return "Two corner marks are both called \"" + fileName + "\". Give one another name first.";
        }
        for (const auto& font : now.fonts)
        {
            if (fontsDone.contains (font))
                continue;
            fontsDone.add (font);
            const auto files = fonts::filesOf (font);
            if (files.empty() && fonts::choices().installed.contains (font))
                notes.add ("The font \"" + font + "\" is only on this computer. Whoever doesn't have it sees the main font.");
            for (const auto& file : files)
            {
                juce::MemoryBlock data;
                if (! file.hasFileExtension ("ttf;otf") || ! file.loadFileAsData (data))
                    notes.addIfNotAlreadyThere ("The font \"" + font + "\" is a kind a pack can't hold (it takes .ttf and .otf), so it's left out.");
                else
                {
                    if (pack::isRestricted (data))
                        notes.addIfNotAlreadyThere ("The font \"" + font + "\" says it may not be passed on.");
                    // Numbered: two families may both have a Regular.ttf.
                    out.fonts.push_back ({ juce::String (out.fonts.size() + 1) + " " + file.getFileName(), data });
                }
            }
        }
    }
    // What came with the themes of others stays with them.
    for (const auto& user : c.yours)
        if (user.pack != juce::File())
            for (const auto& file : user.pack.findChildFiles (juce::File::findFiles, false, "*"))
                if (juce::MemoryBlock data; pack::isLicence (file.getFileName()) && std::none_of (out.licences.begin(), out.licences.end(), [&] (const pack::Part& p) { return p.name == file.getFileName(); })
                                            && file.loadFileAsData (data))
                    out.licences.push_back ({ file.getFileName(), data });
    const auto& own = c.sheets.back();
    out.about.by = own.by;
    out.about.version = own.version;
    out.about.licence = own.licence;
    return {};
}

//==============================================================================
void ThemeManager::migrateFontChoice()
{
    // 1.4's Font preference becomes a line in your changes to the theme you had, once.
    const auto choice = storage.getFontChoice();
    if (choice == "theme")
        return;
    storage.setFontChoice ("theme");
    if (! fonts::find (choice).has_value())
    {
        notice ("Your font \"" + choice + "\" isn't installed any more, so the theme's font is used.");
        return;
    }
    auto& mine = changesTo (storage.getThemeName());
    mine = { look::withLine (mine.text, "text.font", {}, choice.quoted(), {}), true };
}

void ThemeManager::loadColourLibrary()
{
    const auto file = storage.getAppPrefsFolder().getChildFile ("colours.json");
    const auto json = juce::JSON::parse (file.loadFileAsString());
    if (! json.isObject())   // never written over: they may be your saved colours
        mayWriteColours = setUnreadableAside (file);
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
    if (! mayWriteColours || ! writeWhole (storage.getAppPrefsFolder().getChildFile ("colours.json"), juce::JSON::toString (juce::var (root)) + "\n"))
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
    if (! held)
        writeChanges();
    if (const auto now = folder.getLastModificationTime(); std::exchange (folderSeen, now) != now)
        rescan();   // a theme put there, or taken away

    std::vector<juce::File> files;
    for (const auto& stamp : watched)
        files.push_back (stamp.file);

    if (stampsOf (files) != watched)
        reload();
}
} // namespace wwd
