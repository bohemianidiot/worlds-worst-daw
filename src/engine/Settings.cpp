#include "AppSettings.h"

namespace wwd
{
std::vector<const SettingInfo*>& declaredSettings()
{
    static std::vector<const SettingInfo*> all;
    return all;
}

std::vector<const SettingInfo*> settingsIn (const char* group)
{
    auto in = declaredSettings();
    std::erase_if (in, [&] (const SettingInfo* s) { return juce::String (s->group) != group; });
    return in;
}

int SettingInfo::choiceOf (double value) const
{
    for (int i = 0; i < (int) choices.size(); ++i)
        if (sameValue (kind == Kind::list ? (double) i : choices[(size_t) i].value, value))
            return i;
    return -1;
}

juce::String SettingInfo::text (double value) const
{
    if (kind == Kind::toggle)
        return value > 0.5 ? "On" : "Off";
    if (const auto i = choiceOf (value); i >= 0)
        return juce::String::fromUTF8 (choices[(size_t) i].name);
    if (zero != nullptr && juce::exactlyEqual (value, 0.0))
        return zero;
    return (step >= 1.0 ? juce::String (juce::roundToInt (value)) : juce::String (value, 1)) + juce::String::fromUTF8 (suffix);
}

bool holdsWords (const juce::String& text, const juce::String& typed)
{
    const auto words = juce::StringArray::fromTokens (typed, " ,", {});
    return std::all_of (words.begin(), words.end(), [&] (const juce::String& w) { return text.containsIgnoreCase (w); });
}

//==============================================================================
AppPropertyStorage::AppPropertyStorage (juce::File f)
    : PropertyStorage (appName), folder (std::move (f))
{
    folder.createDirectory();
    openOlderSettings();
}

AppPropertyStorage* AppPropertyStorage::of (te::Engine& engine)
{
    return dynamic_cast<AppPropertyStorage*> (&engine.getPropertyStorage());
}

double AppPropertyStorage::value (const SettingInfo& s)
{
    auto& props = getPropertiesFile();
    if (s.kind == SettingInfo::Kind::toggle)
        return props.getBoolValue (s.id, s.usual > 0.5) ? 1.0 : 0.0;
    const auto saved = props.getValue (s.id).trim();
    if (saved.isEmpty())
        return s.usual;
    if (s.kind == SettingInfo::Kind::number)
        return saved.containsAnyOf ("0123456789") ? juce::jlimit (s.min, s.max, saved.getDoubleValue()) : s.usual;
    for (int i = 0; i < (int) s.choices.size(); ++i)
        if (saved == (s.choices[(size_t) i].key != nullptr ? juce::String (s.choices[(size_t) i].key) : juce::String (i)))
            return i;
    return s.usual;
}

void AppPropertyStorage::setValue (const SettingInfo& s, double v)
{
    auto& props = getPropertiesFile();
    switch (s.kind)
    {
        case SettingInfo::Kind::toggle:
            return props.setValue (s.id, v > 0.5);
        case SettingInfo::Kind::number:
            v = juce::jlimit (s.min, s.max, v);
            return s.step >= 1.0 ? props.setValue (s.id, juce::roundToInt (v)) : props.setValue (s.id, v);
        case SettingInfo::Kind::list:
            const auto i = juce::roundToInt (v);
            if (juce::isPositiveAndBelow (i, (int) s.choices.size()))
                props.setValue (s.id, s.choices[(size_t) i].key != nullptr ? juce::var (s.choices[(size_t) i].key) : juce::var (i));
            return;
    }
}

void AppPropertyStorage::reset (const SettingInfo& s) { getPropertiesFile().removeValue (s.id); }

void AppPropertyStorage::resetAllSettings()
{
    for (const auto* s : declaredSettings())
        reset (*s);
}

std::vector<FoundGroup> AppPropertyStorage::findSettings (const juce::String& typed, bool changedOnly)
{
    std::vector<FoundGroup> found;
    for (int i = 0; i < (int) std::size (settings::groups); ++i)
    {
        const auto& group = settings::groups[i];
        FoundGroup in { i };
        for (const auto* s : declaredSettings())
        {
            if (juce::String (s->group) != group.name || (changedOnly && ! isChanged (*s)))
                continue;
            juce::StringArray text { s->group, s->name, s->help, s->words };
            for (const auto& c : s->choices)
                text.add (juce::String::fromUTF8 (c.name));
            if (! holdsWords (text.joinIntoString (" "), typed))
                continue;
            in.settings.push_back (s);
            in.named = in.named || holdsWords (juce::String (s->group) + " " + s->name, typed);
        }
        in.rest = ! changedOnly && typed.trim().isNotEmpty() && group.holds[0] != 0
                    && holdsWords (juce::StringArray { group.name, group.holds, group.words }.joinIntoString (" "), typed);
        if (in.rest || ! in.settings.empty())
            found.push_back (std::move (in));
    }
    std::stable_partition (found.begin(), found.end(), [] (const FoundGroup& in) { return in.named; });
    return found;
}

void AppPropertyStorage::openOlderSettings()
{
    // The Notes panel's View options were one block of JSON until 2026-12-23: each is its own setting now.
    constexpr auto block = "portal.notes.viewOptions";
    auto& props = getPropertiesFile();
    if (! props.containsKey (block))
        return;
    const auto old = juce::JSON::parse (props.getValue (block));
    const std::pair<const char*, const SettingInfo*> moved[] {
        { "otherClips", &settings::notesOtherClips }, { "otherClipsStrength", &settings::notesOtherStrength }, { "from", &settings::notesOtherFrom },
        { "follow", &settings::notesFollow }, { "velocityAsStrength", &settings::notesVelocityStrength }, { "hearKeys", &settings::notesHearKeys },
        { "velocityLane", &settings::notesVelocityLane }, { "dataLanes", &settings::notesDataLanes }, { "bendSnap", &settings::notesBendSnap } };
    for (const auto& [name, setting] : moved)
        if (old.hasProperty (name) && ! props.containsKey (setting->id))
            setValue (*setting, (double) old[name]);
    props.removeValue (block);
}

//==============================================================================
DeviceId AppPropertyStorage::getWantedDevice()
{
    auto& props = getPropertiesFile();
    return { props.getValue ("wantedDeviceType"), props.getValue ("wantedDeviceName") };
}

void AppPropertyStorage::setWantedDevice (const DeviceId& d)
{
    auto& props = getPropertiesFile();
    props.setValue ("wantedDeviceType", d.type);
    props.setValue ("wantedDeviceName", d.name);
}

juce::String AppPropertyStorage::getThemeName()               { return getPropertiesFile().getValue ("theme", "Graphite"); }
void AppPropertyStorage::setThemeName (const juce::String& n) { getPropertiesFile().setValue ("theme", n); }
juce::String AppPropertyStorage::getFontChoice()              { return getPropertiesFile().getValue ("font", "theme"); }
void AppPropertyStorage::setFontChoice (const juce::String& f) { getPropertiesFile().setValue ("font", f); }

int AppPropertyStorage::getStripWidth (int fallback)     { return getPropertiesFile().getIntValue ("stripWidth", fallback); }
void AppPropertyStorage::setStripWidth (int w)            { getPropertiesFile().setValue ("stripWidth", w); }

juce::Point<int> AppPropertyStorage::getCellSize()
{
    return { getPropertiesFile().getIntValue ("cellWidth", 0), getPropertiesFile().getIntValue ("cellHeight", 0) };
}
void AppPropertyStorage::setCellSize (juce::Point<int> size)
{
    getPropertiesFile().setValue ("cellWidth", size.x);
    getPropertiesFile().setValue ("cellHeight", size.y);
}

static const char* browserShownKey (bool forSamples)   { return forSamples ? "browserShownSamples" : "browserShownOther"; }
bool AppPropertyStorage::getBrowserShown (bool forSamples) { return getPropertiesFile().getBoolValue (browserShownKey (forSamples), forSamples); }
void AppPropertyStorage::setBrowserShown (bool forSamples, bool shown) { getPropertiesFile().setValue (browserShownKey (forSamples), shown); }

juce::StringArray AppPropertyStorage::getRecentSongs()    { return juce::StringArray::fromLines (getPropertiesFile().getValue ("recentSongs")); }
void AppPropertyStorage::addRecentSong (const juce::File& file)
{
    constexpr int most = 10;   // DRAFT
    auto songs = getRecentSongs();
    songs.removeEmptyStrings();
    songs.removeString (file.getFullPathName());
    songs.insert (0, file.getFullPathName());
    songs.removeRange (most, songs.size());
    getPropertiesFile().setValue ("recentSongs", songs.joinIntoString ("\n"));
}

bool AppPropertyStorage::firstMissing (const juce::File& song, const juce::StringArray& plugins)
{
    constexpr int most = 100;
    auto said = juce::StringArray::fromLines (getPropertiesFile().getValue ("missingSaid"));
    said.removeEmptyStrings();
    const auto entry = juce::String::toHexString ((song.getFullPathName() + "|" + plugins.joinIntoString ("|")).hashCode64());
    if (said.contains (entry))
        return false;
    said.insert (0, entry);
    said.removeRange (most, said.size());
    getPropertiesFile().setValue ("missingSaid", said.joinIntoString ("\n"));
    return true;
}

juce::StringArray AppPropertyStorage::getRecentActions()
{
    return juce::StringArray::fromTokens (getPropertiesFile().getValue ("recentActions"), " ", "");
}
void AppPropertyStorage::setRecentActions (const juce::StringArray& ids) { getPropertiesFile().setValue ("recentActions", ids.joinIntoString (" ")); }

juce::String AppPropertyStorage::getShortcuts()           { return getPropertiesFile().getValue ("shortcuts"); }
void AppPropertyStorage::setShortcuts (const juce::String& s) { getPropertiesFile().setValue ("shortcuts", s); }
juce::String AppPropertyStorage::getMidiMap()             { return getPropertiesFile().getValue ("midiMap"); }
void AppPropertyStorage::setMidiMap (const juce::String& s) { getPropertiesFile().setValue ("midiMap", s); }
juce::String AppPropertyStorage::getWindowState()          { return getPropertiesFile().getValue ("windowState"); }
void AppPropertyStorage::setWindowState (const juce::String& s) { getPropertiesFile().setValue ("windowState", s); }
juce::String AppPropertyStorage::getPortalState (const juce::String& name) { return getPropertiesFile().getValue ("portal." + name); }
void AppPropertyStorage::setPortalState (const juce::String& name, const juce::String& v) { getPropertiesFile().setValue ("portal." + name, v); }

//==============================================================================
SettingsWatcher::SettingsWatcher (AppPropertyStorage& s, std::vector<const SettingInfo*> settings, std::function<void()> f)
    : storage (s), watched (std::move (settings)), changed (std::move (f))
{
    last = now();
    storage.getPropertiesFile().addChangeListener (this);
}

SettingsWatcher::~SettingsWatcher() { storage.getPropertiesFile().removeChangeListener (this); }

std::vector<double> SettingsWatcher::now() const
{
    std::vector<double> values;
    for (const auto* s : watched)
        values.push_back (storage.value (*s));
    return values;
}

void SettingsWatcher::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (auto values = now(); values != last)
    {
        last = std::move (values);
        changed();
    }
}
} // namespace wwd
