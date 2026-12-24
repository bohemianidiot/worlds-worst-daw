#include "SongParts.h"
#include "ClipTime.h"
#include "Beat.h"
#include "Bounce.h"
#include "Devices.h"
#include "Editing.h"
#include "Mixer.h"
#include "Modulation.h"
#include "NoteDrives.h"
#include "Presets.h"
#include "Tracks.h"

namespace wwd
{
namespace
{
const juce::Identifier outputID ("outputBus"), groupID ("group"), soloedID ("soloed"), lanesID ("wwdLanes"), takesID ("WWDTAKES"),
                       sampleID ("sample"), shownSourceID ("wwdShownSource");

struct IDs
{
    std::map<juce::String, te::EditItemID> items;
    std::set<juce::String> macros;   // whose id is also their control's name; a plugin's control may be called by any number

    juce::String newOne (const juce::String& old) const { const auto found = items.find (old); return found != items.end() ? found->second.toString() : old; }
};

bool isNumber (const juce::String& text) { return text.isNotEmpty() && text.containsOnly ("0123456789"); }

void collectIDs (const juce::ValueTree& state, te::Edit& edit, IDs& ids)
{
    // Tracktion's items only: a rack's or a take's id is a word of ours, and only means something on its own track.
    for (const auto& name : { te::IDs::id, te::IDs::groupID })
        if (const auto old = state[name].toString(); isNumber (old) && ids.items.count (old) == 0)
            ids.items[old] = edit.createNewItemID();
    if (state.hasType (te::IDs::MACROPARAMETER))
        ids.macros.insert (state[te::IDs::id].toString());
    for (const auto& child : state)
        collectIDs (child, edit, ids);
}

void renumber (juce::ValueTree state, const IDs& ids)
{
    static const std::set<juce::Identifier> references { te::IDs::id, te::IDs::groupID, te::IDs::pluginID, te::IDs::source,
                                                         te::IDs::currentAutoParamPluginID, te::IDs::sidechainSourceID, groupID, outputID, shownSourceID };
    for (int i = 0; i < state.getNumProperties(); ++i)
    {
        const auto name = state.getPropertyName (i);
        if (name == lanesID)   // "device:control|macro:its id|..."
        {
            juce::StringArray lanes;
            for (const auto& lane : juce::StringArray::fromTokens (state[name].toString(), "|", {}))
            {
                const auto device = lane.upToFirstOccurrenceOf (":", false, false), control = lane.fromFirstOccurrenceOf (":", false, false);
                if (device == "macro")
                    lanes.add (device + ":" + ids.newOne (control));
                else if (ids.items.count (device) > 0)   // else it stayed behind (a send)
                    lanes.add (ids.newOne (device) + ":" + control);
            }
            state.setProperty (name, lanes.joinIntoString ("|"), nullptr);
        }
        else if (references.count (name) > 0 || (name == te::IDs::paramID && ids.macros.count (state[name].toString()) > 0))
        {
            const auto old = state[name].toString();
            if (const auto found = ids.newOne (old); found != old)
                state.setProperty (name, found, nullptr);
        }
    }
    for (auto child : state)
        renumber (child, ids);
}

/** From one song's bars to the same bars in another: clips and automation points, which are kept in seconds. */
void retime (juce::ValueTree state, const te::TempoSequence& from, const te::TempoSequence& to)
{
    const auto moved = [&] (double seconds) { return to.toTime (from.toBeats (te::TimePosition::fromSeconds (seconds))).inSeconds(); };
    if (state.hasType (te::IDs::MIDICLIP) || state.hasType (te::IDs::AUDIOCLIP))
    {
        const double start = state[te::IDs::start], length = state[te::IDs::length], offset = state[te::IDs::offset];
        const auto newStart = moved (start);
        state.setProperty (te::IDs::start, newStart, nullptr);
        if (state.hasType (te::IDs::MIDICLIP) && length > 0.0)   // audio keeps its speed, so its length
        {
            const auto newLength = moved (start + length) - newStart;
            state.setProperty (te::IDs::length, newLength, nullptr);
            state.setProperty (te::IDs::offset, offset * newLength / length, nullptr);
        }
        return;
    }
    if (state.hasType (te::IDs::AUTOMATIONCURVE))
    {
        for (auto point : state)
            if (point.hasProperty (te::IDs::t))
                point.setProperty (te::IDs::t, moved (point[te::IDs::t]), nullptr);
        return;
    }
    for (auto child : state)
        retime (child, from, to);
}

/** Copies the files a track or clip plays into the song, and points it at the copies. */
struct Files
{
    te::Edit &from, &to;
    juce::String& problem;
    std::map<juce::File, juce::String> brought;

    /** Its path in the song; one that can't be brought keeps the whole path to where it was, so it's shown as missing
        rather than being taken for a file of this song's by the same name. */
    juce::String bring (const juce::File& file)
    {
        if (const auto found = brought.find (file); found != brought.end())
            return found->second;
        auto& path = brought[file];
        const auto folder = songFolder (to);
        if (file.isAChildOf (folder))   // this song's own
            return path = file.getRelativePathFrom (folder).replaceCharacter ('\\', '/');
        const auto imported = importSample (to, file, false);
        if (problem.isEmpty())
            problem = imported.error;
        return path = imported.path.isNotEmpty() ? imported.path : file.getFullPathName();
    }

    void bringAll (juce::ValueTree state)
    {
        if (state.hasType (te::IDs::AUDIOCLIP))
        {
            const auto file = te::SourceFileReference::findFileFromString (from, state[te::IDs::source].toString());
            state.setProperty (te::IDs::source, bring (file), nullptr);
        }
        else if (state.hasType (te::IDs::PLUGIN) && state[te::IDs::type] == juce::var (SamplerPlugin::xmlTypeName) && state[sampleID].toString().isNotEmpty())
        {
            state.setProperty (sampleID, bring (songFolder (from).getChildFile (state[sampleID].toString())), nullptr);
        }
        for (auto child : state)
            bringAll (child);
    }
};

std::unique_ptr<te::Edit> open (te::Engine& engine, const juce::File& file, juce::String& problem)
{
    auto edit = openForCopying (engine, readSong (engine, file), file);
    if (edit == nullptr)
        problem = "Couldn't read " + file.getFileName() + ".";
    else
        for (auto* track : te::getAudioTracks (*edit))
            unfreeze (*track);
    return edit;
}

te::AudioTrack* trackOf (te::Edit& edit, const SongPart& part, juce::String& problem)
{
    auto* track = te::findAudioTrackForID (edit, part.track);
    if (track == nullptr)
        problem = part.name + " isn't in " + part.song.getFileNameWithoutExtension() + " any more.";
    return track;
}

te::Clip* clipOf (te::AudioTrack& track, const SongPart& part, juce::String& problem)
{
    for (auto* clip : track.getClips())
        if (clip->itemID == part.item)
            return clip;
    problem = part.name + " isn't in " + part.song.getFileNameWithoutExtension() + " any more.";
    return nullptr;
}

void dropAutomation (juce::ValueTree state)
{
    for (int i = state.getNumChildren(); --i >= 0;)
        if (auto child = state.getChild (i); child.hasType (te::IDs::AUTOMATIONCURVE))
            state.removeChild (i, nullptr);
        else
            dropAutomation (child);
}

/** The other song's Main moves things on these tracks: its sources that do, and those that move them, come to this one's. */
void bringSongSources (te::Edit& from, const juce::Array<te::AudioTrack*>& wanted, te::Edit& to, bool withAutomation, IDs& ids)
{
    if (&from == &to)
        return;
    listSongSources (from);   // what one of them does to another counts
    const auto sources = sourcesOf (mainTrack (from));
    std::vector<bool> coming (sources.size());
    std::set<juce::String> onNotes;
    for (auto* track : wanted)
        onNotes.merge (drivingSources (track->state));
    for (size_t i = 0; i < sources.size(); ++i)
        coming[i] = onNotes.contains (sources[i].id());
    for (bool more = true; std::exchange (more, false);)
        for (size_t i = 0; i < sources.size(); ++i)
            if (! coming[i])
                for (auto* param : targetsOf (sources[i]))
                {
                    auto* track = dynamic_cast<te::AudioTrack*> (param->getTrack());
                    const auto movesOne = [&]
                    {
                        for (size_t j = 0; j < sources.size(); ++j)
                            if (coming[j] && param->getOwnerID() == sources[j].modifier->itemID)
                                return true;
                        return false;
                    };
                    if ((track != nullptr && wanted.contains (track)) || movesOne())
                    {
                        coming[i] = more = true;
                        break;
                    }
                }
    std::vector<juce::ValueTree> states;
    for (size_t i = 0; i < sources.size(); ++i)
        if (coming[i])
        {
            auto state = sources[i].state().createCopy();
            if (! withAutomation)
                dropAutomation (state);
            retime (state, from.tempoSequence, to.tempoSequence);
            collectIDs (state, to, ids);
            states.push_back (state);
        }
    for (const auto& state : states)
    {
        renumber (state, ids);
        mainTrack (to).getModifierList()->state.addChild (state, -1, &to.getUndoManager());
    }
    if (! states.empty())
        listSongSources (to);
}

/** Copies tracks between songs. `from` is a copy nobody else uses, so what mustn't come is taken off it there. */
juce::Array<te::AudioTrack*> copyTracks (te::Edit& from, const juce::Array<te::AudioTrack*>& wanted, te::Edit& to, bool withAutomation,
                                         juce::String& problem)
{
    // Nothing brought may point at something that stayed behind.
    std::vector<std::pair<te::AuxSendPlugin*, te::AudioTrack*>> sends;
    for (auto* track : wanted)
    {
        if (auto* out = outputOf (*track); out != nullptr && ! wanted.contains (out))
            routeTo (*track, nullptr);
        if (auto* group = groupOf (*track); group == nullptr || ! wanted.contains (group))
            track->state.removeProperty (groupID, nullptr);
        track->state.removeProperty (te::IDs::playSlotClips, nullptr);
        track->state.removeProperty (soloedID, nullptr);   // or it would silence the song it lands in
        for (auto* send : sendsOf (*track))
        {
            if (auto* bus = busOf (*send); bus != nullptr && wanted.contains (bus))
                sends.push_back ({ send, bus });
            else
                send->deleteFromParent();
        }
        for (auto* plugin : track->pluginList)
            if (auto* source = dynamic_cast<te::AudioTrack*> (sidechainOf (*plugin)); source == nullptr || ! wanted.contains (source))
                plugin->state.removeProperty (te::IDs::sidechainSourceID, nullptr);
    }

    // Buses are known to their sends by number: ones no bus here has.
    std::set<int> used;
    for (auto* track : te::getAudioTracks (to))
        for (auto* ret : track->pluginList.getPluginsOfType<te::AuxReturnPlugin>())
            used.insert (ret->busNumber.get());
    std::map<te::AudioTrack*, int> numbers;
    for (auto* track : wanted)
        for (auto* ret : track->pluginList.getPluginsOfType<te::AuxReturnPlugin>())
        {
            int number = 0;
            while (used.count (number) > 0)
                ++number;
            used.insert (number);
            numbers[track] = number;
            ret->state.setProperty (te::IDs::busNum, number, nullptr);
        }
    for (const auto& [send, bus] : sends)
        send->state.setProperty (te::IDs::busNum, numbers[bus], nullptr);

    Files files { from, to, problem, {} };
    std::vector<juce::ValueTree> states;
    IDs ids;
    bringSongSources (from, wanted, to, withAutomation, ids);
    for (auto* track : wanted)
    {
        track->getOutput().flushStateToValueTree();
        auto state = track->state.createCopy();
        if (! withAutomation)
            dropAutomation (state);
        retime (state, from.tempoSequence, to.tempoSequence);
        files.bringAll (state);
        collectIDs (state, to, ids);
        states.push_back (state);
    }

    juce::Array<te::AudioTrack*> made;
    for (auto& state : states)
    {
        dropDrives (state, [&ids] (const juce::String& source) { return ids.items.count (source) > 0; });
        renumber (state, ids);
        const auto tracks = te::getAudioTracks (to);
        if (auto track = to.insertTrack (state, to.state, tracks.isEmpty() ? juce::ValueTree() : tracks.getLast()->state, nullptr))
            if (auto* audio = dynamic_cast<te::AudioTrack*> (track.get()))
                made.add (audio);
    }
    if (made.size() < (int) states.size() && problem.isEmpty())
        problem = "This song has no room for more tracks.";
    restoreOutputs (to);   // Tracktion says which track by its place among them, which is another one here
    updateAudibility (to);
    return made;
}
} // namespace

//==============================================================================
juce::var SongPart::toDrag() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("songPart", (int) kind);
    o->setProperty ("song", song.getFullPathName());
    o->setProperty ("track", track.toString());
    o->setProperty ("item", item.toString());
    o->setProperty ("name", name);
    o->setProperty ("trackKind", (int) trackKind);
    o->setProperty ("isMidi", isMidi);
    o->setProperty ("beats", beats);
    o->setProperty ("seconds", seconds);
    return o;
}

std::optional<SongPart> SongPart::fromDrag (const juce::var& drag)
{
    if (! drag.isObject() || ! drag.hasProperty ("songPart"))
        return {};
    SongPart part;
    part.kind = (Kind) (int) drag["songPart"];
    part.song = juce::File (drag["song"].toString());
    part.track = te::EditItemID::fromString (drag["track"].toString());
    part.item = te::EditItemID::fromString (drag["item"].toString());
    part.name = drag["name"].toString();
    part.trackKind = (TrackKind) (int) drag["trackKind"];
    part.isMidi = drag["isMidi"];
    part.beats = drag["beats"];
    part.seconds = drag["seconds"];
    return part;
}

bool isSongFile (const juce::File& file) { return file.hasFileExtension (Song::extension); }

juce::ValueTree readSong (te::Engine& engine, const juce::File& file)
{
    return file.existsAsFile() ? te::loadEditFromFile (engine, file, te::ProjectItemID()) : juce::ValueTree();
}

SongListing listSong (te::Engine& engine, const juce::ValueTree& state, const juce::File& file)
{
    SongListing listing;
    const auto edit = openForCopying (engine, state, file);
    if (edit == nullptr)
        return listing;
    for (auto* track : te::getAudioTracks (*edit))
    {
        unfreeze (*track);
        SongListing::Track listed;
        auto& part = listed.part;
        part.kind = SongPart::Kind::track;
        part.song = file;
        part.track = track->itemID;
        part.name = track->getName();
        part.trackKind = kindOf (*track);

        const auto chain = deviceChain (*track);
        for (auto* plugin : chain)
        {
            auto device = part;
            device.kind = SongPart::Kind::device;
            device.item = plugin->itemID;
            device.name = plugin->getName();
            if (auto* sampler = dynamic_cast<SamplerPlugin*> (plugin); sampler != nullptr && sampler->getSampleName().isNotEmpty())
                device.name = sampler->getSampleName();   // a kit's rows are all Samplers
            listed.devices.push_back (device);
        }
        if (chain.size() > 1)
        {
            auto all = part;
            all.kind = SongPart::Kind::chain;
            listed.devices.insert (listed.devices.begin(), all);
        }
        for (auto* clip : track->getClips())
        {
            auto listedClip = part;
            listedClip.kind = SongPart::Kind::clip;
            listedClip.item = clip->itemID;
            listedClip.name = clip->getName();
            listedClip.isMidi = dynamic_cast<te::MidiClip*> (clip) != nullptr;
            const auto time = clip->getEditTimeRange();
            listedClip.seconds = time.getLength().inSeconds();
            listedClip.beats = (edit->tempoSequence.toBeats (time.getEnd()) - edit->tempoSequence.toBeats (time.getStart())).inBeats();
            if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip))
                listedClip.audio = audio->getSourceFileReference().getFile();
            listed.clips.push_back (listedClip);
        }
        listing.tracks.push_back (std::move (listed));
    }
    return listing;
}

juce::Array<te::AudioTrack*> bringTracks (te::Edit& edit, const SongPart& part, juce::String& problem)
{
    const auto from = open (edit.engine, part.song, problem);
    if (from == nullptr)
        return {};
    juce::Array<te::AudioTrack*> wanted;
    if (part.kind == SongPart::Kind::song)
        wanted = te::getAudioTracks (*from);
    else if (auto* track = trackOf (*from, part, problem))
    {
        wanted.add (track);
        wanted.addArray (everythingIn (*track));
    }
    return copyTracks (*from, wanted, edit, true, problem);
}

namespace
{
/** Puts a clip that has just come at a time, with its beats if it's a MIDI one, whatever the tempo is there. */
void place (te::Clip& clip, const SongPart& part, te::TimePosition time)
{
    clip.setStart (time, false, true);
    if (const auto& tempo = clip.edit.tempoSequence; part.isMidi || followsTempo (clip))
        clip.setLength (tempo.toTime (tempo.toBeats (time) + te::BeatDuration::fromBeats (part.beats)) - time, true);
}
} // namespace

te::Clip* bringClip (te::Edit& edit, const SongPart& part, te::AudioTrack* track, te::TimePosition time, juce::String& problem)
{
    const auto from = open (edit.engine, part.song, problem);
    auto* source = from != nullptr ? trackOf (*from, part, problem) : nullptr;
    auto* clip = source != nullptr ? clipOf (*source, part, problem) : nullptr;
    if (clip == nullptr)
        return nullptr;

    if (track == nullptr)   // its own track, with only it: automation that belonged to other bars stays behind
    {
        const auto others = source->getClips();
        for (auto* other : juce::Array<te::Clip*> (others))
            if (other != clip)
                other->removeFromParent();
        source->state.removeChild (source->state.getChildWithName (takesID), nullptr);
        for (auto* slot : source->getClipSlotList().getClipSlots())
            if (auto* cell = slot->getClip())
                cell->removeFromParent();
        const auto made = copyTracks (*from, { source }, edit, false, problem);
        auto* brought = made.isEmpty() || made[0]->getClips().isEmpty() ? nullptr : made[0]->getClips()[0];
        if (brought != nullptr)
            place (*brought, part, time);
        return brought;
    }

    if (! takesClip (*track, clip->state))
    {
        problem = part.name + " doesn't fit this track.";
        return nullptr;
    }
    auto state = clip->state.createCopy();
    retime (state, from->tempoSequence, edit.tempoSequence);
    Files { *from, edit, problem, {} }.bringAll (state);
    dropDrives (state);   // its sources stay behind
    IDs ids;
    collectIDs (state, edit, ids);
    renumber (state, ids);
    auto* made = te::insertClipWithState (*track, state);
    if (made == nullptr)
    {
        problem = "Couldn't add " + part.name + ".";
        return nullptr;
    }
    place (*made, part, time);
    overwriteUnder (*made);
    if (isBeatTrack (*track))
        addRowsForNotes (*track);
    return made;
}

juce::File presetOf (te::Engine& engine, const SongPart& part, const juce::File& folder, juce::String& problem)
{
    const auto from = open (engine, part.song, problem);
    auto* track = from != nullptr ? trackOf (*from, part, problem) : nullptr;
    if (track == nullptr)
        return {};
    auto devices = deviceChain (*track);
    const auto whole = part.kind == SongPart::Kind::chain;
    if (! whole)
        devices.removeIf ([&] (auto* plugin) { return plugin->itemID != part.item; });
    if (devices.isEmpty())
    {
        problem = part.name + " isn't in " + part.song.getFileNameWithoutExtension() + " any more.";
        return {};
    }
    juce::String missing;   // a Sampler whose sound has gone comes without it
    for (auto* plugin : devices)
        if (auto* sampler = dynamic_cast<SamplerPlugin*> (plugin); sampler != nullptr && sampler->getSamplePath().isNotEmpty())
            if (const auto file = songFolder (*from).getChildFile (sampler->getSamplePath()); ! file.existsAsFile())
            {
                missing = "Couldn't find " + file.getFileName() + ".";
                sampler->state.removeProperty (sampleID, nullptr);
            }
    const auto file = savePreset (devices, folder, part.name, problem, whole);
    if (problem.isEmpty())
        problem = missing;
    return file;
}
} // namespace wwd
