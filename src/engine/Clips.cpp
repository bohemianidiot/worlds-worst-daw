#include "Clips.h"
#include <map>
#include "Beat.h"
#include "Bounce.h"
#include "Controllers.h"
#include "Groove.h"
#include "Mixer.h"
#include "NoteDrives.h"
#include "NoteLines.h"
#include "Song.h"

namespace wwd
{
namespace
{
constexpr double shortestLoop = 1.0 / 16.0;   // beats: a 64th note

double barBeatsAt (te::Edit& edit, te::TimePosition time)
{
    auto& tempo = edit.tempoSequence;
    auto bar = tempo.toBarsAndBeats (time);
    bar.beats = {};
    const auto start = tempo.toBeats (bar);
    ++bar.bars;
    return (tempo.toBeats (bar) - start).inBeats();
}
} // namespace

bool loops (const te::Clip& clip)
{
    return clip.isLooping();
}

void setLooping (te::Clip& clip, bool on)
{
    if (! clip.canLoop() || loops (clip) == on)
        return;

    auto pos = clip.getPosition();
    if (auto* midi = dynamic_cast<te::MidiClip*> (&clip))
    {
        const auto offset = midi->getOffsetInBeats();
        if (on)
        {
            midi->setLoopRangeBeats ({ te::BeatPosition() + offset, midi->getLengthInBeats() });
            midi->setOffset ({});
        }
        else
        {
            const auto from = toDuration (midi->getLoopStartBeats()) + offset;
            midi->setLoopRangeBeats ({});
            midi->setOffset (midi->getTimeOfRelativeBeat (from) - pos.getStart());
        }
        return;
    }

    if (on)
    {
        clip.setLoopRange ({ te::TimePosition() + pos.getOffset(), pos.getLength() });
        clip.setOffset ({});
    }
    else
    {
        const auto from = toDuration (clip.getLoopStart()) + pos.getOffset();
        clip.setLoopRange ({});
        clip.setOffset (from);
    }
}

juce::Range<double> loopBeats (const te::MidiClip& clip)
{
    if (! clip.isLooping())
        return {};
    const auto start = clip.getLoopStartBeats().inBeats();
    return { start, start + clip.getLoopLengthBeats().inBeats() };
}

void setLoopBeats (te::MidiClip& clip, juce::Range<double> beats)
{
    if (! clip.isLooping())
        return;
    const auto start = std::max (0.0, beats.getStart());
    clip.setLoopRangeBeats ({ te::BeatPosition::fromBeats (start), te::BeatDuration::fromBeats (std::max (shortestLoop, beats.getLength())) });
}

double contentOffsetBeats (const te::MidiClip& clip)
{
    return clip.getContentStartBeat().inBeats() - (clip.isLooping() ? clip.getLoopStartBeats().inBeats() : 0.0);
}

juce::Range<double> extentBeats (const te::MidiClip& clip)
{
    const auto start = (clip.isLooping() ? clip.getLoopStartBeats().inBeats() : 0.0) + clip.getOffsetInBeats().inBeats();
    return { start, start + clip.getLengthInBeats().inBeats() };
}

namespace
{
const juce::Identifier earlyNotesID ("wwdEarlyNotes");
}

bool isEarlyNotesProperty (const juce::Identifier& id)  { return id == earlyNotesID; }

bool playsEarlyNotes (const te::MidiClip& clip)  { return clip.state.getProperty (earlyNotesID, true); }

void setPlaysEarlyNotes (te::MidiClip& clip, bool on)
{
    if (on)
        clip.state.removeProperty (earlyNotesID, &clip.edit.getUndoManager());
    else
        clip.state.setProperty (earlyNotesID, false, &clip.edit.getUndoManager());
}

namespace
{
const juce::Identifier ownColourID ("paletteColour");   // as on tracks, markers and sections
}

int ownColour (const te::Clip& clip)  { return clip.state.getProperty (ownColourID, -1); }

void setOwnColour (te::Clip& clip, int index)
{
    if (index < 0)
        clip.state.removeProperty (ownColourID, &clip.edit.getUndoManager());
    else
        clip.state.setProperty (ownColourID, index, &clip.edit.getUndoManager());
}

int colourIndex (te::Clip& clip)
{
    const auto own = ownColour (clip);
    auto* track = clip.getTrack();
    return own >= 0 || track == nullptr ? std::max (0, own) : colourIndex (*track);
}

std::vector<PlayedNote> playedNotes (te::MidiClip& clip)
{
    // Tracktion's looped sequence has each repeat's notes, from the loop's start; unlooped it's the clip's own.
    const auto origin = clip.getContentStartBeat().inBeats();
    const auto from = clip.getStartBeat().inBeats(), to = clip.getEndBeat().inBeats();
    const auto loopLength = clip.isLooping() ? clip.getLoopLengthBeats().inBeats() : 0.0;
    const auto early = playsEarlyNotes (clip) || clip.isLooping();   // a loop plays what's in it, as playback does
    std::vector<PlayedNote> played;
    auto& copies = clip.getSequenceLooped();
    DrivenCopy driven (clip, copies);
    for (auto* copy : copies.getNotes())
    {
        if (copy->isMute())   // what plays: a muted note doesn't (midi-tools.md)
            continue;
        const auto n = driven.note (*copy);   // as the clip's sources have it, this time round
        const auto start = origin + n.start, end = start + n.length;
        if (end <= from || start >= to || (start < from - 1.0e-9 && ! early))
            continue;
        const auto repeat = loopLength > 0.0 ? (int) std::floor (copy->getStartBeat().inBeats() / loopLength + 1.0e-9) : 0;
        played.push_back ({ std::max (from, start), std::min (to, end), n.pitch, n.velocity, repeat, copy });
    }
    return played;
}

std::vector<double> repeatStarts (te::Clip& clip)
{
    std::vector<double> starts;
    if (! clip.isLooping())
        return starts;

    auto& tempo = clip.edit.tempoSequence;
    const auto from = clip.getStartBeat().inBeats(), to = clip.getEndBeat().inBeats();
    if (auto* midi = dynamic_cast<te::MidiClip*> (&clip))
    {
        const auto length = midi->getLoopLengthBeats().inBeats();
        for (auto beat = midi->getContentStartBeat().inBeats() + length; length > 0.0 && beat < to - 1.0e-9; beat += length)
            if (beat > from + 1.0e-9)
                starts.push_back (beat);
        return starts;
    }

    const auto length = clip.getLoopLength().inSeconds();
    const auto origin = clip.getPosition().getStartOfSource();
    for (int k = 1; length > 0.0; ++k)
    {
        const auto beat = tempo.toBeats (origin + te::TimeDuration::fromSeconds (k * length)).inBeats();
        if (beat >= to - 1.0e-9)
            break;
        if (beat > from + 1.0e-9)
            starts.push_back (beat);
    }
    return starts;
}

te::TimeRange newClipRange (te::Edit& edit, te::TimePosition time)
{
    auto& tempo = edit.tempoSequence;
    auto bar = tempo.toBarsAndBeats (te::TimePosition::fromSeconds (std::max (0.0, time.inSeconds())));
    bar.beats = {};
    const auto start = tempo.toTime (bar);
    ++bar.bars;
    return { start, tempo.toTime (bar) };
}

bool takesNewClips (te::Track& track)
{
    return playsMidi (track) && ! isFrozen (track);
}

te::MidiClip* addClip (te::AudioTrack& track, te::TimeRange range)
{
    if (! takesNewClips (track) || range.isEmpty())
        return nullptr;

    juce::StringArray names;
    for (auto* other : track.getClips())
        names.add (other->getName());
    int n = 1;
    while (names.contains (track.getName() + " " + juce::String (n)))
        ++n;

    auto clip = track.insertMIDIClip (track.getName() + " " + juce::String (n), range, nullptr);
    if (clip == nullptr)
        return nullptr;
    if (kindOf (track) == TrackKind::beat)   // a beat that repeats (FL); MIDI clips are phrases you extend (DRAFT)
        clip->setLoopRangeBeats ({ te::BeatPosition(), te::BeatDuration::fromBeats (barBeatsAt (track.edit, range.getStart())) });
    overwriteUnder (*clip);
    return clip.get();
}

namespace
{
/** A note that began before the loop starts part-way in on each pass: Tracktion's copy of it doesn't say how far. By
    the copies among `notes`, the beats of them gone. */
std::map<const te::MidiNote*, double> cutByLoop (te::MidiClip& clip, const std::vector<te::MidiNote*>& notes)
{
    std::map<const te::MidiNote*, double> gone;
    if (clip.isLooping())
    {
        const auto loopStart = clip.getLoopStartBeats().inBeats(), loopLength = clip.getLoopLengthBeats().inBeats();
        for (auto* note : notes)
        {
            const auto passes = note->getStartBeat().inBeats() / loopLength;
            if (std::abs (passes - std::round (passes)) * loopLength > 1.0e-6 || lineOf (*note).empty())
                continue;
            const auto line = lineOf (*note);
            const te::MidiNote* cut = nullptr;
            for (auto* original : clip.getSequence().getNotes())
            {
                if (original->getNoteNumber() != note->getNoteNumber() || lineOf (*original) != line)
                    continue;
                const auto start = original->getStartBeat().inBeats();
                if (std::abs (start - loopStart) < 1.0e-6)   // one that starts right there: whole
                {
                    cut = nullptr;
                    break;
                }
                if (start < loopStart && original->getEndBeat().inBeats() > loopStart)
                    cut = original;
            }
            if (cut != nullptr)
                gone[note] = loopStart - cut->getStartBeat().inBeats();
        }
    }
    return gone;
}
} // namespace

std::vector<Note> notesAsPlayed (te::MidiClip& clip, juce::Range<double> song)
{
    const auto origin = clip.getContentStartBeat().inBeats();
    const auto from = clip.getStartBeat().inBeats(), to = clip.getEndBeat().inBeats();
    const auto early = playsEarlyNotes (clip) || clip.isLooping();
    auto& copies = clip.getSequenceLooped();
    DrivenCopy driven (clip, copies);
    std::vector<te::MidiNote*> kept;
    std::vector<Note> moved;
    for (auto* copy : copies.getNotes())
        if (const auto note = driven.note (*copy); early || origin + note.start >= from - 1.0e-9)
        {
            kept.push_back (copy);
            moved.push_back (note);
        }
    const auto gone = cutByLoop (clip, kept);
    GroovePlay groove (clip);
    const auto grooves = driven.groove (moved);
    std::vector<Note> played;
    for (size_t i = 0; i < moved.size(); ++i)
    {
        auto note = moved[i];
        if (! grooves.empty())
            groove.setAmounts (grooves[i]);
        note.velocity = groove.velocity (note.start, note.pitch, note.velocity);
        const auto start = origin + groove.start (note.start, note.pitch), end = start + note.length;
        const auto first = std::max ({ start, from, song.getStart() }), last = std::min ({ end, to, song.getEnd() });
        if (last <= first + 1.0e-9)
            continue;
        const auto cut = gone.find (kept[i]);
        const auto into = first - start + (cut != gone.end() ? cut->second : 0.0);
        if (into > 0.0 && ! note.line.empty())
            note.line = lineFrom (note.line, into);
        note.id = 0;
        note.start = first - song.getStart();
        note.length = last - first;
        played.push_back (note);
    }
    return played;
}

juce::MidiMessageSequence playbackSequence (const te::MidiList& list, te::MidiClip& clip, te::MidiList::TimeBase timeBase, bool generateMPE,
                                            std::optional<NoteChannels> channels)
{
    // The groove, chance, release velocity, controller ramps and (on a beat track) each note's Pitch, applied to a copy
    // of what plays (beat.md "Playback", midi-tools.md "Playback"). Mute is Tracktion's own: a muted note isn't sent.
    if (clip.getSelectedEvents() != nullptr)   // playing selected notes only: Tracktion's own, unchanged
        return te::MidiList::createDefaultPlaybackMidiSequence (list, clip, timeBase, generateMPE);

    auto* track = clip.getTrack();
    const auto beatTrack = track != nullptr && isBeatTrack (*track);
    GroovePlay groove (clip);
    DrivenCopy driven (clip, list);
    te::MidiList played (list.state.createCopy(), nullptr);
    const auto seed = chanceSeed (clip);
    const auto shownFrom = (clip.edit.tempoSequence.toBeats (clip.getPosition().getStart()) - clip.getContentStartBeat()).inBeats();
    const auto shownTo = (clip.edit.tempoSequence.toBeats (clip.getPosition().getEnd()) - clip.getContentStartBeat()).inBeats();
    if (! beatTrack)   // controller lanes: ramps, each lane's value at the start, resets at the end (beat clips have none)
        writeControllerPlayback (played, clip, { shownFrom, shownTo });

    // A note starting before the clip's start plays from it (Tracktion cuts it there) unless the clip says not.
    const auto early = playsEarlyNotes (clip) || clip.isLooping();
    std::vector<te::MidiNote*> dropped, kept;
    for (auto* note : played.getNotes())
    {
        // Chance rolls at the note's place in the clip, so a source that moves the note doesn't roll it again.
        const auto chance = getValue (*note, StepValue::chance);
        const auto fails = (chance < 100 && chanceRoll (seed, note->getStartBeat().inBeats(), note->getNoteNumber()) >= chance)
                        || (! early && driven.note (*note).start < shownFrom - 1.0e-9);
        (fails ? dropped : kept).push_back (note);
    }
    for (auto* note : dropped)
        played.removeNote (*note, nullptr);

    const auto gone = cutByLoop (clip, kept);

    std::vector<Note> moved;   // by the sources that drive the clip's adjustments
    for (auto* note : kept)
        moved.push_back (driven.note (*note));
    const auto grooves = driven.groove (moved);
    for (size_t i = 0; i < kept.size(); ++i)
    {
        auto* note = kept[i];
        if (const auto& to = moved[i]; ! (to == noteOf (*note)))
        {
            note->setStartAndLength (te::BeatPosition::fromBeats (to.start), te::BeatDuration::fromBeats (to.length), nullptr);
            note->setNoteNumber (to.pitch, nullptr);
            note->setVelocity (to.velocity, nullptr);
        }
        if (! grooves.empty())
            groove.setAmounts (grooves[i]);
        const auto beat = note->getStartBeat().inBeats();
        const auto start = groove.start (beat, note->getNoteNumber());
        if (const auto velocity = groove.velocity (beat, note->getNoteNumber(), note->getVelocity()); velocity != note->getVelocity())
            note->setVelocity (velocity, nullptr);
        if (start != beat)
            note->setStartAndLength (te::BeatPosition::fromBeats (start), note->getLengthBeats(), nullptr);

        // A row's Pitch travels as polyphonic aftertouch for its note, just before the note-on (Tracktion sends a
        // clip's controllers before its notes at the same time).
        if (const auto pitch = getValue (*note, StepValue::pitch); beatTrack && pitch != 0 && start >= shownFrom - 1.0e-6)
            played.addControllerEvent (te::BeatPosition::fromBeats (start), te::MidiControllerEvent::aftertouchType,
                                       (SamplerPlugin::pitchCentre + pitch) << 7, note->getNoteNumber(), nullptr);
    }
    auto sequence = te::MidiList::createDefaultPlaybackMidiSequence (played, clip, timeBase, generateMPE);
    if (generateMPE)   // MPE sends Tracktion's own note-off velocities
        return sequence;

    // Release velocity: Tracktion sends note-offs at 0, so each takes its note's release, found by when and what the
    // note-on is (the same times Tracktion gives it).
    std::map<std::pair<int, juce::int64>, SoundingNote> byStart;   // (pitch, note-on time in microbeats/microseconds)
    const auto key = [] (double time) { return (juce::int64) std::llround (time * 1.0e6); };
    for (auto* note : played.getNotes())
    {
        const auto at = timeBase == te::MidiList::TimeBase::beatsRaw ? note->getStartBeat().inBeats()
                      : timeBase == te::MidiList::TimeBase::beats    ? note->getPlaybackBeats (te::MidiNote::startEdge, clip, nullptr).inBeats()
                                                                     : note->getPlaybackTime (te::MidiNote::startEdge, clip, nullptr).inSeconds();
        SoundingNote sounding { note, 0.0, 1.0 };
        if (timeBase == te::MidiList::TimeBase::seconds)
            sounding.beatsPerUnit = note->getLengthBeats().inBeats() / std::max (1.0e-6, (note->getEditEndTime (clip) - note->getEditStartTime (clip)).inSeconds());
        if (const auto g = gone.find (note); g != gone.end())
            sounding.into = g->second;
        sounding.into += std::max (0.0, -at) * sounding.beatsPerUnit;   // cut by the clip's start
        byStart.emplace (std::pair { note->getNoteNumber(), key (std::max (0.0, at)) }, sounding);
    }
    const auto noteFor = [&] (const juce::MidiMessage& on) -> SoundingNote
    {
        const auto found = byStart.find ({ on.getNoteNumber(), key (on.getTimeStamp()) });
        return found != byStart.end() ? found->second : SoundingNote();
    };
    sequence.updateMatchedPairs();
    for (auto* e : sequence)
        if (e->message.isNoteOn() && e->noteOffObject != nullptr)
            if (const auto* note = noteFor (e->message).note)
                e->noteOffObject->message = juce::MidiMessage::noteOff (e->noteOffObject->message.getChannel(), e->message.getNoteNumber(), (juce::uint8) getValue (*note, StepValue::release))
                                                .withTimeStamp (e->noteOffObject->message.getTimeStamp());
    return withLines (std::move (sequence), channels.value_or (track != nullptr ? noteChannelsOf (*track) : NoteChannels::none), noteFor);
}
} // namespace wwd
