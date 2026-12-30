#include "SongPiece.h"
#include "ClipTime.h"
#include "Clips.h"
#include "NoteDrives.h"
#include "Beat.h"
#include "Bounce.h"
#include "MidiEffects.h"
#include "Mixer.h"
#include "RackChains.h"
#include "Sampler.h"
#include "Session.h"
#include "Song.h"
#include "Tracks.h"

namespace wwd
{
namespace
{
const juce::Identifier outputID ("outputBus"), groupID ("group"), soloedID ("soloed"), lanesID ("wwdLanes"), takesID ("WWDTAKES"),
                       shownSourceID ("wwdShownSource"), inRackID ("wwdRack");

int trackIndex (te::Clip& clip)
{
    return te::getAudioTracks (clip.edit).indexOf (dynamic_cast<te::AudioTrack*> (clip.getTrack()));
}

/** Every control with a lane that belongs to a track: its devices', sources', macros' and sends'. */
juce::Array<te::AutomatableParameter*> controlsOf (te::Track& track)
{
    juce::Array<te::AutomatableParameter*> found;
    for (auto* param : track.edit.getAllAutomatableParams (true))
        if (auto* owner = param->getTrack(); owner == &track || (owner == nullptr && &track == &mainTrack (track.edit)))
            found.add (param);
    return found;
}

/** Which sort of device a control is on, and which of the track's of that sort. A send is known by its bus. */
std::pair<juce::String, int> kindAndPlace (te::AutomatableParameter& param, const juce::Array<te::AutomatableParameter*>& controls)
{
    const auto kindOfDevice = [] (te::AutomatableParameter& p) -> juce::String
    {
        auto* plugin = p.getPlugin();
        if (plugin == nullptr)
            return {};
        if (auto* send = dynamic_cast<te::AuxSendPlugin*> (plugin))
            if (auto* bus = busOf (*send))
                return "send " + bus->getName();
        return plugin->getIdentifierString();
    };
    const auto kind = kindOfDevice (param);
    int place = 0;
    for (auto* other : controls)
    {
        if (other == &param)
            break;
        if (other->paramID == param.paramID && kindOfDevice (*other) == kind)
            ++place;
    }
    return { kind, place };
}

constexpr double hair = 1.0e-3;   // beats: how far before a cut the value on that side is held, a jump you can't hear

te::TimePosition justBefore (const te::Edit& edit, te::TimePosition time)
{
    return edit.tempoSequence.toTime (edit.tempoSequence.toBeats (time) - te::BeatDuration::fromBeats (hair));
}

bool isInside (te::TimePosition time, te::TimeRange range)
{
    return time.inSeconds() > range.getStart().inSeconds() - 1.0e-9 && time.inSeconds() < range.getEnd().inSeconds() - 1.0e-9;
}

void clearInside (te::AutomationCurve& curve, te::TimeRange range)
{
    for (int i = curve.getNumPoints(); --i >= 0;)
        if (isInside (curve.getPointTime (i), range))
            curve.removePoint (i);
}

float bendAt (te::AutomationCurve& curve, te::TimePosition time)
{
    const auto before = curve.indexBefore (time);
    return before >= 0 ? curve.getPointCurve (before) : 0.0f;
}
} // namespace

void pinAt (te::AutomatableParameter& param, te::TimePosition time)
{
    auto& curve = param.getCurve();
    const auto before = justBefore (param.getEdit(), time);
    const auto empty = curve.getNumPoints() == 0;   // it's wherever its control is
    const auto own = param.getCurrentBaseValue();
    const auto valueBefore = empty ? own : curve.getValueAt (before), valueAt = empty ? own : curve.getValueAt (time);
    const auto has = [&curve] (te::TimePosition t)
    {
        for (int i = 0; i < curve.getNumPoints(); ++i)
            if (std::abs ((curve.getPointTime (i) - t).inSeconds()) < 1.0e-9)
                return true;
        return false;
    };
    // The pins take the cut segment's own bend, so a curved segment stays close to its shape on each side.
    if (before.inSeconds() > 0.0 && ! has (before))
        curve.addPoint (before, valueBefore, bendAt (curve, before));
    if (! has (time))
        curve.addPoint (time, valueAt, bendAt (curve, time));
}

namespace
{
void clearPart (te::AutomatableParameter& param, te::TimeRange range)
{
    auto& curve = param.getCurve();
    bool any = false;
    for (int i = 0; i < curve.getNumPoints(); ++i)
        any = any || isInside (curve.getPointTime (i), range);
    if (! any)
        return;
    pinAt (param, range.getStart());
    pinAt (param, range.getEnd());
    const auto value = curve.getValueAt (range.getStart());
    clearInside (curve, range);
    curve.addPoint (range.getStart(), value, 0.0f);
}
} // namespace

void clearAutomation (const juce::Array<te::Track*>& tracks, te::TimeRange range)
{
    for (auto* track : tracks)
        for (auto* param : isFrozen (*track) ? juce::Array<te::AutomatableParameter*>() : controlsOf (*track))   // unfrozen, it comes back exactly (bounce.md)
            clearPart (*param, range);
}

//==============================================================================
void SongPiece::clear()
{
    entries.clear();
    lines.clear();
    devices.clear();
    links = juce::var();
    points = {};
    length = {};
}

void SongPiece::addLines (te::Track& track, int trackOffset, te::TimeRange part, te::TimePosition from)
{
    const auto& tempo = track.edit.tempoSequence;
    const auto controls = controlsOf (track);
    const auto start = tempo.toBeats (part.getStart());
    for (auto* param : controls)
    {
        auto& curve = param->getCurve();
        if (curve.getNumPoints() == 0)
            continue;
        const auto [kind, place] = kindAndPlace (*param, controls);
        Line line { trackOffset, param->getOwnerID(), param->paramID, kind, place, start - tempo.toBeats (from), tempo.toBeats (part).getLength(), {} };
        const auto last = justBefore (track.edit, part.getEnd());
        for (int i = 0; i < curve.getNumPoints(); ++i)
            if (const auto time = curve.getPointTime (i); isInside (time, part))
                line.points.push_back ({ tempo.toBeats (time) - start, curve.getPointValue (i), curve.getPointCurve (i) });
        // The part of a bent segment that's inside isn't a bend itself: a cut one comes as short straight pieces.
        const auto cutPart = [&] (te::BeatDuration first, te::BeatDuration to)
        {
            const auto pieces = bendAt (curve, tempo.toTime (start + first)) == 0.0f ? 1 : 16;
            std::vector<Line::Point> part;
            for (int i = 0; i <= pieces; ++i)
            {
                const auto at = first + (to - first) * ((double) i / pieces);
                part.push_back ({ at, curve.getValueAt (tempo.toTime (start + at)), 0.0f });
            }
            return part;
        };
        const auto end = tempo.toBeats (last) - start;
        const te::BeatDuration none;
        if (line.points.empty() || line.points.front().at.inBeats() > 1.0e-6)
        {
            auto head = cutPart (none, line.points.empty() ? std::max (none, end) : line.points.front().at);
            if (! line.points.empty())
                head.pop_back();   // the point itself is there
            line.points.insert (line.points.begin(), head.begin(), head.end());
        }
        if (line.points.back().at < end)
        {
            const auto tail = cutPart (line.points.back().at, end);
            line.points.back().curve = tail.front().curve;
            line.points.insert (line.points.end(), tail.begin() + 1, tail.end());
        }
        lines.push_back (std::move (line));
    }
}

te::AutomatableParameter* SongPiece::controlFor (const Line& line, te::Track& track)
{
    const auto controls = controlsOf (track);
    te::AutomatableParameter* found = nullptr;   // the very one, else the same control of the same device in the row
    for (auto* param : controls)
    {
        if (param->paramID != line.control)
            continue;
        const auto [kind, place] = kindAndPlace (*param, controls);
        if (kind != line.kind)
            continue;
        if (param->getOwnerID() == line.owner)
            return param;
        if (place == line.nth && kind.isNotEmpty())
            found = param;
    }
    return found;
}

void SongPiece::pasteLines (te::Edit& edit, int top, te::TimePosition time, bool frozenToo) const
{
    const auto& tempo = edit.tempoSequence;
    const auto tracks = te::getAudioTracks (edit);
    for (const auto& line : lines)
    {
        te::Track* track = line.trackOffset == onMain ? &mainTrack (edit) : tracks[top + line.trackOffset];
        if (track == nullptr || (! frozenToo && isFrozen (*track)))
            continue;
        auto* target = controlFor (line, *track);
        if (target == nullptr)
            continue;

        auto& curve = target->getCurve();
        const auto value = line.points.front().value;
        const auto flat = [&]   // both hold one value all along: nothing would change
        {
            for (const auto& point : line.points)
                if (point.value != value)
                    return false;
            for (int i = 0; i < curve.getNumPoints(); ++i)
                if (curve.getPointValue (i) != value)
                    return false;
            return curve.getNumPoints() > 0 || target->getCurrentBaseValue() == value;
        };
        if (flat())
            continue;
        const auto start = tempo.toBeats (time) + line.start;
        const te::TimeRange over (tempo.toTime (start), tempo.toTime (start + line.beats));
        pinAt (*target, over.getEnd());
        pinAt (*target, over.getStart());
        clearInside (curve, over);
        for (const auto& point : line.points)
            curve.addPoint (tempo.toTime (start + point.at), point.value, point.curve);
    }
}

void SongPiece::copy (const juce::Array<te::Clip*>& clips, bool automation)
{
    clear();
    if (clips.isEmpty())
        return;

    auto start = clips[0]->getPosition().getStart();
    auto topTrack = trackIndex (*clips[0]);
    for (auto* clip : clips)
    {
        start = std::min (start, clip->getPosition().getStart());
        topTrack = std::min (topTrack, trackIndex (*clip));
    }

    if (isCell (*clips[0]))   // all of them start at 0: laid out scene after scene instead
    {
        std::map<int, te::TimeDuration> scenes;
        for (auto* clip : clips)
            scenes[sceneOf (*clip)] = std::max (scenes[sceneOf (*clip)], clip->getPosition().getLength());
        length = {};
        for (auto& [scene, longest] : scenes)
            length = length + std::exchange (longest, length);   // now where the scene starts
        for (auto* clip : clips)
        {
            add (*clip, trackIndex (*clip) - topTrack, clip->getEditTimeRange(), clip->getEditTimeRange().getStart() - scenes[sceneOf (*clip)]);
            entries.back().scene = sceneOf (*clip) - scenes.begin()->first;
        }
        return;
    }

    auto end = start;
    for (auto* clip : clips)
    {
        add (*clip, trackIndex (*clip) - topTrack, clip->getEditTimeRange(), start);
        if (automation)
            addLines (*clip->getTrack(), trackIndex (*clip) - topTrack, clip->getEditTimeRange(), start);
        end = std::max (end, clip->getPosition().getEnd());
    }
    length = end - start;
}

void SongPiece::copy (const juce::Array<te::Track*>& tracks, te::TimeRange range)
{
    clear();
    if (tracks.isEmpty())
        return;
    length = range.getLength();
    const auto all = te::getAudioTracks (tracks.getFirst()->edit);
    int top = all.size();
    for (auto* track : tracks)
        if (const auto index = all.indexOf (dynamic_cast<te::AudioTrack*> (track)); index >= 0)   // not Main
            top = std::min (top, index);
    for (auto* track : tracks)
    {
        const auto index = all.indexOf (dynamic_cast<te::AudioTrack*> (track));
        addLines (*track, index < 0 ? onMain : index - top, range, range.getStart());
        if (auto* owner = dynamic_cast<te::ClipTrack*> (track))
            for (auto* clip : owner->getClips())
                if (const auto part = clip->getEditTimeRange().getIntersectionWith (range); part.getLength().inSeconds() > 0.001)
                    add (*clip, index - top, part, range.getStart());
    }
}

void SongPiece::add (te::Clip& clip, int trackOffset, te::TimeRange part, te::TimePosition from)
{
    song = te::Edit::WeakRef (&clip.edit);
    Entry entry;
    entry.state = clip.state.createCopy();
    for (const auto& id : drivingSources (entry.state))
        if (const auto source = findSource (clip.edit, id))
            entry.sources[id] = lastingIdOf (source);
    entry.trackOffset = trackOffset;
    const auto& tempo = clip.edit.tempoSequence;
    const auto position = clip.getPosition();
    entry.start = tempo.toBeats (part.getStart()) - tempo.toBeats (from);
    entry.beats = tempo.toBeats (part).getLength();
    entry.into = tempo.toBeats (part.getStart()) - tempo.toBeats (position.getStartOfSource());
    if (part != position.time)
    {
        entry.state.setProperty (te::IDs::start, part.getStart().inSeconds(), nullptr);
        entry.state.setProperty (te::IDs::length, part.getLength().inSeconds(), nullptr);
        entry.state.setProperty (te::IDs::offset, (position.getOffset() + (part.getStart() - position.getStart())).inSeconds(), nullptr);
        if (part.getStart() > position.getStart())
            entry.state.removeProperty (te::IDs::fadeIn, nullptr);   // cut there, not faded
        if (part.getEnd() < position.getEnd())
            entry.state.removeProperty (te::IDs::fadeOut, nullptr);
    }
    if (auto* audio = dynamic_cast<te::AudioClipBase*> (&clip))
        entry.audio = audio->getSourceFileReference().getFile();
    if (auto* midi = dynamic_cast<te::MidiClip*> (&clip); midi != nullptr && isBeatTrack (*clip.getTrack()))
        for (auto* row : rowsOf (*clip.getTrack()))
            if (midi->getSequence().getNotes().end() != std::find_if (midi->getSequence().getNotes().begin(), midi->getSequence().getNotes().end(),
                                                                      [row] (auto* n) { return n->getNoteNumber() == row->getRowNote(); }))
            {
                RowSound sound { row->getRowNote(), {}, {}, row->getSampleName() };
                for (auto* param : row->getAutomatableParameters())
                    sound.values[param->paramID] = param->getCurrentBaseValue();
                if (const auto path = row->getSamplePath(); path.isNotEmpty())
                    sound.sample = songFolder (clip.edit).getChildFile (path);
                entry.rows.push_back (sound);
            }
    entries.push_back (entry);
}

juce::Array<te::Clip*> SongPiece::paste (te::Edit& edit, te::Track& firstTrack, te::TimePosition time, std::vector<int>* scenes, bool frozenToo) const
{
    juce::Array<te::Clip*> pasted;
    struct Placed { te::Clip::Ptr clip; te::TimePosition end; };   // `end`: where it ended in beats, which is where a sound may have to
    std::vector<Placed> placed;
    const auto tracks = te::getAudioTracks (edit);
    const auto top = tracks.indexOf (dynamic_cast<te::AudioTrack*> (&firstTrack));
    if (top < 0)
        return pasted;
    const auto& tempo = edit.tempoSequence;

    auto landing = *this;   // a lane goes only where the clips over it could
    const auto leftOut = [&landing] (const Entry& entry)
    {
        std::erase_if (landing.lines, [&] (const Line& line)
        {
            return line.trackOffset == entry.trackOffset && line.start < entry.start + entry.beats && entry.start < line.start + line.beats;
        });
    };
    for (const auto& entry : entries)
    {
        auto* track = tracks[top + entry.trackOffset];
        if (track == nullptr || (! frozenToo && ! takesClip (*track, entry.state)))
        {
            leftOut (entry);
            continue;
        }

        juce::String assetPath;
        if (entry.audio != juce::File() && song.get() != &edit)
        {
            const auto imported = importSample (edit, entry.audio);
            if (imported.error.isNotEmpty())
            {
                leftOut (entry);
                continue;
            }
            assetPath = imported.path;
        }

        auto state = entry.state.createCopy();
        dropDrives (state, [&] (const juce::String& id)
        {
            const auto source = findSource (edit, id);
            const auto was = entry.sources.find (id);
            return source && was != entry.sources.end() && was->second == lastingIdOf (source);
        });
        te::EditItemID::remapIDs (state, nullptr, edit);
        if (auto* clip = te::insertClipWithState (*track, state))
        {
            if (assetPath.isNotEmpty())
                if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip))
                {
                    audio->getSourceFileReference().setToDirectFileReference (songFolder (edit).getChildFile (assetPath), true);
                    audio->state.removeProperty (otherWayID, nullptr);   // that file isn't brought
                }
            const auto start = tempo.toBeats (time) + entry.start;
            const auto at = tempo.toTime (start);
            if (lastsInBeats (*clip))
                clip->setPosition ({ { at, tempo.toTime (start + entry.beats) }, at - tempo.toTime (start - entry.into) });
            else
                clip->setStart (at, false, true);
            if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip))
                settleStretch (*audio);
            for (const auto& sound : entry.rows)   // a note with no row here brings its own
                if (isBeatTrack (*track) && rowFor (*track, sound.note) == nullptr)
                    if (auto* row = addRow (*track, sound.note))
                    {
                        for (const auto& [id, value] : sound.values)
                            if (auto param = row->getAutomatableParameterByID (id))
                                setValue (*param, value);
                        if (sound.sample.existsAsFile())
                            if (const auto imported = importSample (edit, sound.sample); imported.error.isEmpty())
                                row->setSample (imported.path, sound.name);
                    }
            placed.push_back ({ clip, tempo.toTime (start + entry.beats) });
            if (scenes != nullptr)
                scenes->push_back (entry.scene);
        }
    }

    if (scenes == nullptr)   // cells aren't on the timeline: no lanes there
        landing.pasteLines (edit, top, time, frozenToo);
    if (scenes == nullptr)
    {
        // A sound keeps its seconds, so where the song is faster it can reach over what followed it: it ends there instead.
        for (auto& [clip, end] : placed)
            for (const auto& other : placed)
                if (const auto from = other.clip->getPosition().getStart(); other.clip->getTrack() == clip->getTrack() && from > clip->getPosition().getStart())
                    if (const auto last = std::max (end, from); clip->getPosition().getEnd() > last)
                        clip->setEnd (last, true);
        for (auto& p : placed)
            if (p.clip->getTrack() != nullptr)
                overwriteUnder (*p.clip);
    }
    for (auto& p : placed)
    {
        auto* clip = p.clip.get();
        if (clip->getTrack() == nullptr)
            continue;
        pasted.add (clip);
        if (isBeatTrack (*clip->getTrack()))
            addRowsForNotes (*clip->getTrack());   // any still missing: a row for each note it plays: none is silent and hidden
    }
    return pasted;
}

//==============================================================================
static DeviceKind kindOfDevice (te::Plugin& plugin)
{
    return isInstrument (plugin) ? DeviceKind::instrument : isMidiEffect (plugin) ? DeviceKind::midiEffect : DeviceKind::effect;
}

void SongPiece::copy (te::Track& track, const juce::Array<te::Plugin*>& chosen, const Rack& rack)
{
    clear();
    song = te::Edit::WeakRef (&track.edit);
    for (auto* plugin : chosen)
    {
        collectState (*plugin);
        Device device { plugin->state.createCopy(), kindOfDevice (*plugin), {} };
        // Its points stay behind; its rack and what moves it are in the links.
        dropAutomation (device.state);
        device.state.removeChild (device.state.getChildWithName (te::IDs::MODIFIERASSIGNMENTS), nullptr);
        device.state.removeProperty (inRackID, nullptr);
        if (auto* sampler = dynamic_cast<SamplerPlugin*> (plugin); sampler != nullptr && sampler->getSamplePath().isNotEmpty())
            device.sample = songFolder (track.edit).getChildFile (sampler->getSamplePath());
        devices.push_back (std::move (device));
    }
    links = describeLinks (track, chosen, rack);
}

namespace
{
/** Whether a track takes all of these; `isSampler`: an instrument a beat track takes as a row. */
struct Sort { DeviceKind kind; bool isSampler; };
bool takesSorts (te::Track& track, const std::vector<Sort>& sorts)
{
    const auto instruments = (int) std::count_if (sorts.begin(), sorts.end(), [] (auto& s) { return s.kind == DeviceKind::instrument; });
    const auto rows = isBeatTrack (track) ? rowsOf (track) : juce::Array<SamplerPlugin*>();
    const auto room = ! isBeatTrack (track) ? 1 : rows.isEmpty() ? maxRows : std::min (maxRows - rows.size(), 127 - rows.getLast()->getRowNote());
    return ! sorts.empty() && instruments <= room && std::all_of (sorts.begin(), sorts.end(), [&track] (const Sort& s)
    {
        return s.kind == DeviceKind::effect || (s.kind == DeviceKind::midiEffect && playsMidi (track))
               || (s.kind == DeviceKind::instrument && (kindOf (track) == TrackKind::midi || (isBeatTrack (track) && s.isSampler)));
    });
}
} // namespace

bool SongPiece::devicesFit (te::Track& track) const
{
    std::vector<Sort> sorts;
    for (const auto& device : devices)
        sorts.push_back ({ device.kind, device.state[te::IDs::type].toString() == SamplerPlugin::xmlTypeName });
    return takesSorts (track, sorts);
}

juce::Array<te::Plugin*> SongPiece::pasteDevices (te::Track& track, te::Plugin* after, const juce::String& into) const
{
    auto& edit = track.edit;
    if (! devicesFit (track))
        return {};
    const auto isHere = song.get() == &edit;
    auto rack = into;
    juce::Array<te::Plugin*> made;   // one for each copied
    for (const auto& device : devices)
    {
        auto state = device.state.createCopy();
        NewIDs ids;
        ids.collect (state, edit);
        ids.renumber (state);
        if (! isHere)
            state.removeProperty (te::IDs::sidechainSourceID, nullptr);   // another song's track
        auto plugin = edit.getPluginCache().getOrCreatePluginFor (state);
        made.add (nullptr);
        if (plugin == nullptr)
            continue;
        if (sidechainOf (*plugin) == &track)
            plugin->state.removeProperty (te::IDs::sidechainSourceID, nullptr);   // it would listen to itself
        auto* sampler = dynamic_cast<SamplerPlugin*> (plugin.get());
        if (sampler != nullptr && ! isHere && device.sample != juce::File())
            if (const auto imported = importSample (edit, device.sample); imported.error.isEmpty())
                sampler->setSample (imported.path, sampler->getSampleName());
        auto* added = plugin.get();
        if (isBeatTrack (track) && sampler != nullptr)
        {
            added = addRow (track, -1, plugin);
            after = added;   // a rack of rows and effects stays in a row
            rack = rackOf (*added).id();
        }
        else if (device.kind == DeviceKind::instrument)
        {
            if (sampler != nullptr)
                sampler->setRowNote (-1);   // it plays every note here
            added = setInstrument (track, plugin);
            after = added;
            rack = rackOf (*added).id();
        }
        else
            insertDevice (track, plugin);
        made.set (made.size() - 1, added);
    }

    for (const auto kind : { DeviceKind::midiEffect, DeviceKind::effect })
    {
        juce::Array<te::Plugin*> moving;
        for (int i = 0; i < made.size(); ++i)
            if (made[i] != nullptr && devices[(size_t) i].kind == kind)
                moving.add (made[i]);
        if (moving.isEmpty() || (after == nullptr && rack.isEmpty()))
            continue;
        auto chain = deviceChain (track);
        chain.removeValuesIn (moving);
        // The first place after it that keeps MIDI effects first and effects last; past its rack, in none.
        const auto next = after != nullptr ? chain.indexOf (after) + 1 : chain.size();
        for (int i = next; i <= chain.size(); ++i)
            if (moveDevices (track, moving, chain[i], i == next ? rack : juce::String()))
                break;
    }
    applyLinks (track, links, made);
    made.removeAllInstancesOf (nullptr);
    return made;
}

namespace
{
void moveCurve (te::AutomatableParameter& from, te::AutomatableParameter& to)
{
    const auto& curve = from.getCurve();
    for (int i = 0; i < curve.getNumPoints(); ++i)
        to.getCurve().addPoint (curve.getPointTime (i), curve.getPointValue (i), curve.getPointCurve (i));
}

/** The controls a rack has itself, and the racks in it: their macros, and their chains' levels, in the racks' order. */
juce::Array<te::AutomatableParameter*> ownControls (te::Track& track, const Rack& rack)
{
    juce::Array<te::AutomatableParameter*> found;
    for (const auto& one : racksOf (track))
    {
        auto around = one;
        while (around && ! (around == rack))
            around = findRack (track, around.parent());
        if (! around)
            continue;
        for (const auto& macro : macrosOf (track, one))
            found.add (macro.macro.get());
        if (auto* strip = stripOf (track, one))
            for (auto* param : strip->getAutomatableParameters())
                found.add (param);
    }
    return found;
}
} // namespace

bool canPlaceDevices (te::Track& from, const juce::Array<te::Plugin*>& moving, const Rack& rack, te::Track& to, const DevicePlace& place, bool copy)
{
    if (moving.isEmpty() || isChain (rack) || ! canHold (to, place.into, moving))
        return false;
    for (auto around = findRack (to, place.into); around; around = findRack (to, around.parent()))
        if (rack && around == rack)
            return false;
    if (&from == &to && ! copy)
        return canMoveDevices (to, moving, place.before) || (moving.size() == 1 && moving[0] == place.before);   // in or out of a rack where it stands
    if (isFrozen (from) || isFrozen (to))
        return false;
    std::vector<Sort> sorts;
    for (auto* plugin : moving)
    {
        sorts.push_back ({ kindOfDevice (*plugin), dynamic_cast<SamplerPlugin*> (plugin) != nullptr });
        if (&from == &to && sorts.back().kind == DeviceKind::instrument && ! isBeatTrack (to))
            return false;   // it would only replace itself
    }
    return takesSorts (to, sorts);
}

juce::Array<te::Plugin*> placeDevices (te::Track& from, const juce::Array<te::Plugin*>& moving, const Rack& rack, te::Track& to, const DevicePlace& place, bool copy)
{
    if (! canPlaceDevices (from, moving, rack, to, place, copy))
        return {};
    const auto chain = deviceChain (to);
    if (&from == &to && ! copy)
    {
        // Dropped where it stands, only which rack it's in changes.
        auto* before = moving.contains (place.before) ? chain[chain.indexOf (moving.getLast()) + 1] : place.before;
        return moveDevices (to, moving, before, place.into, rack) ? moving : juce::Array<te::Plugin*>();
    }

    SongPiece piece;
    piece.copy (from, moving, rack);
    const auto at = place.before != nullptr ? chain.indexOf (place.before) : chain.size();
    const auto made = piece.pasteDevices (to, chain[at - 1], place.into);
    if (made.size() != moving.size())   // all or none
    {
        to.edit.getUndoManager().undoCurrentTransactionOnly();
        return {};
    }
    auto whole = Rack();
    if (rack)
        for (const auto& around : racksAround (*made.getFirst()))
            if (! whole && devicesIn (to, around) == made)
                whole = around;
    if (at == 0)   // nothing to go after: before what was first, or as near as their order allows
        for (auto* before : chain)
            if (moveDevices (to, made, before, place.into, whole))
                break;
    if (copy)
        return made;

    for (int i = 0; i < made.size(); ++i)
        for (auto* param : moving[i]->getAutomatableParameters())
            if (const auto same = made[i]->getAutomatableParameterByID (param->paramID); same != nullptr)
                moveCurve (*param, *same);
    if (rack)
    {
        const auto old = ownControls (from, rack), now = whole ? ownControls (to, whole) : juce::Array<te::AutomatableParameter*>();
        if (old.size() == now.size())
            for (int i = 0; i < old.size(); ++i)
                moveCurve (*old[i], *now[i]);
        removeRack (from, rack);
    }
    else
        for (auto* plugin : moving)
            removeDevice (*plugin, false);
    return made;
}

juce::Array<te::Clip*> duplicateClips (const juce::Array<te::Clip*>& chosen, bool automation)
{
    auto clips = chosen;
    clips.removeIf ([] (auto* clip) { return isCell (*clip) || ! takesClip (*clip->getTrack(), clip->state); });   // the grid copies its own
    if (clips.isEmpty())
        return {};
    auto* top = clips[0];
    auto end = top->getPosition().getEnd();
    for (auto* clip : clips)
    {
        end = std::max (end, clip->getPosition().getEnd());
        if (trackIndex (*clip) < trackIndex (*top))
            top = clip;
    }
    SongPiece piece;
    piece.copy (clips, automation);
    return piece.paste (top->edit, *top->getTrack(), end);
}

void bringAutomation (const std::vector<ClipFrom>& clips)
{
    std::vector<std::pair<const ClipFrom*, SongPiece>> moved;
    for (const auto& c : clips)
    {
        if (c.clip->getTrack() == nullptr)
            continue;
        auto* from = te::getAudioTracks (c.clip->edit)[c.track];
        if (from == nullptr || (from == c.clip->getTrack() && c.clip->getPosition().getStart() == c.position.getStart()))
            continue;
        SongPiece piece;
        piece.addLines (*from, 0, c.position.time, c.position.getStart());
        std::erase_if (piece.lines, [&] (const auto& line)   // with nowhere to go, it stays
        {
            return isFrozen (*from) || isFrozen (*c.clip->getTrack()) || SongPiece::controlFor (line, *c.clip->getTrack()) == nullptr;
        });
        if (! piece.isEmpty())
            moved.emplace_back (&c, std::move (piece));
    }
    for (const auto& [c, piece] : moved)
        for (const auto& line : piece.lines)
            if (auto* control = SongPiece::controlFor (line, *te::getAudioTracks (c->clip->edit)[c->track]))
                clearPart (*control, c->position.time);
    for (const auto& [c, piece] : moved)
        piece.pasteLines (c->clip->edit, trackIndex (*c->clip), c->clip->getPosition().getStart(), false);
}

//==============================================================================
namespace
{
bool isNumber (const juce::String& text) { return text.isNotEmpty() && text.containsOnly ("0123456789"); }

void visit (juce::ValueTree state, const std::function<void (juce::ValueTree&)>& each)
{
    each (state);
    for (auto child : state)
        visit (child, each);
}
} // namespace

void NewIDs::collect (const juce::ValueTree& state, te::Edit& edit)
{
    // Tracktion's items only: a rack's or a take's id is a word of ours, and only means something on its own track.
    for (const auto& name : { te::IDs::id, te::IDs::groupID })
        if (const auto old = state[name].toString(); isNumber (old) && items.count (old) == 0)
            items[old] = edit.createNewItemID();
    if (state.hasType (te::IDs::MACROPARAMETER))
        macros.insert (state[te::IDs::id].toString());
    for (const auto& child : state)
        collect (child, edit);
}

void NewIDs::renumber (juce::ValueTree state) const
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
                    lanes.add (device + ":" + newOne (control));
                else if (items.count (device) > 0)   // else it stayed behind (a send)
                    lanes.add (newOne (device) + ":" + control);
            }
            state.setProperty (name, lanes.joinIntoString ("|"), nullptr);
        }
        else if (references.count (name) > 0 || (name == te::IDs::paramID && macros.count (state[name].toString()) > 0))
        {
            const auto old = state[name].toString();
            if (const auto found = newOne (old); found != old)
                state.setProperty (name, found, nullptr);
        }
    }
    for (auto child : state)
        renumber (child);
}

void dropAutomation (juce::ValueTree state)
{
    for (int i = state.getNumChildren(); --i >= 0;)
        if (auto child = state.getChild (i); child.hasType (te::IDs::AUTOMATIONCURVE))
            state.removeChild (i, nullptr);
        else
            dropAutomation (child);
}

juce::Array<te::AudioTrack*> addTracks (te::Edit& edit, std::vector<juce::ValueTree> states, const NewIDs& ids, te::Track* after)
{
    std::set<int> used;
    for (auto* track : te::getAudioTracks (edit))
        for (auto* ret : track->pluginList.getPluginsOfType<te::AuxReturnPlugin>())
            used.insert (ret->busNumber.get());
    const auto each = [&states] (const char* type, const std::function<void (juce::ValueTree&)>& change)
    {
        for (auto& state : states)
            visit (state, [&] (juce::ValueTree& plugin)
            {
                if (plugin.hasType (te::IDs::PLUGIN) && plugin[te::IDs::type].toString() == type)
                    change (plugin);
            });
    };
    std::map<int, int> numbers;   // buses are known to their sends by number
    each (te::AuxReturnPlugin::xmlTypeName, [&] (juce::ValueTree& ret)
    {
        int number = 0;
        while (used.count (number) > 0)
            ++number;
        used.insert (number);
        numbers[ret[te::IDs::busNum]] = number;
        ret.setProperty (te::IDs::busNum, number, nullptr);
    });
    each (te::AuxSendPlugin::xmlTypeName, [&] (juce::ValueTree& send)
    {
        if (const auto found = numbers.find (send[te::IDs::busNum]); found != numbers.end())
            send.setProperty (te::IDs::busNum, found->second, nullptr);
    });

    juce::Array<te::AudioTrack*> made;
    for (auto& state : states)
    {
        ids.renumber (state);
        if (auto track = edit.insertTrack (state, edit.state, after != nullptr ? after->state : juce::ValueTree(), nullptr))
            if (auto* audio = dynamic_cast<te::AudioTrack*> (track.get()))
            {
                made.add (audio);
                after = audio;
            }
    }
    restoreOutputs (edit);   // Tracktion says which track by its place among them, which is another one here
    updateAudibility (edit);
    return made;
}

juce::Array<te::Track*> duplicateTracks (te::Edit& edit, const juce::Array<te::Track*>& chosen, bool clips)
{
    juce::Array<te::AudioTrack*> wanted;
    for (auto* track : te::getAudioTracks (edit))   // in the song's order, each once
    {
        auto comes = chosen.contains (track);
        for (auto* group = groupOf (*track); group != nullptr && ! comes; group = groupOf (*group))
            comes = chosen.contains (group);
        if (comes)
            wanted.add (track);
    }
    if (wanted.isEmpty())
        return {};

    NewIDs ids;
    std::vector<juce::ValueTree> states;
    for (auto* track : wanted)
    {
        for (auto* plugin : track->pluginList)
            plugin->flushPluginStateToValueTree();
        track->getOutput().flushStateToValueTree();
        auto state = track->state.createCopy();
        state.removeProperty (soloedID, nullptr);
        if (state[te::IDs::name].toString().isNotEmpty())
            state.setProperty (te::IDs::name, track->getName() + " copy", nullptr);
        if (! clips)
        {
            dropAutomation (state);
            state.removeChild (state.getChildWithName (takesID), nullptr);
            visit (state, [] (juce::ValueTree& tree)
            {
                for (int i = tree.getNumChildren(); --i >= 0;)
                    if (const auto child = tree.getChild (i); child.hasType (te::IDs::AUDIOCLIP) || child.hasType (te::IDs::MIDICLIP))
                        tree.removeChild (i, nullptr);
            });
        }
        ids.collect (state, edit);
        states.push_back (state);
    }
    juce::Array<te::Track*> made;
    for (auto* track : addTracks (edit, std::move (states), ids, wanted.getLast()))
    {
        unfreeze (*track);
        made.add (track);
    }
    return made;
}
} // namespace wwd
