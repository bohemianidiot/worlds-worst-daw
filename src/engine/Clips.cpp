#include "Clips.h"
#include "Beat.h"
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

std::vector<PlayedNote> playedNotes (te::MidiClip& clip)
{
    // Tracktion's looped sequence has each repeat's notes, from the loop's start; unlooped it's the clip's own.
    const auto origin = clip.getContentStartBeat().inBeats();
    const auto from = clip.getStartBeat().inBeats(), to = clip.getEndBeat().inBeats();
    const auto loopLength = clip.isLooping() ? clip.getLoopLengthBeats().inBeats() : 0.0;
    std::vector<PlayedNote> played;
    for (auto* n : clip.getSequenceLooped().getNotes())
    {
        const auto start = origin + n->getStartBeat().inBeats(), end = origin + n->getEndBeat().inBeats();
        if (end <= from || start >= to)
            continue;
        const auto repeat = loopLength > 0.0 ? (int) std::floor (n->getStartBeat().inBeats() / loopLength + 1.0e-9) : 0;
        played.push_back ({ std::max (from, start), std::min (to, end), n->getNoteNumber(), n->getVelocity(), repeat, n });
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
    return playsMidi (track);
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

juce::MidiMessageSequence playbackSequence (const te::MidiList& list, te::MidiClip& clip, te::MidiList::TimeBase timeBase, bool generateMPE)
{
    // Swing, chance and (on a beat track) each note's Pitch, applied to a copy of what plays (beat.md "Playback").
    auto* track = clip.getTrack();
    const auto beatTrack = track != nullptr && isBeatTrack (*track);
    const auto swing = getSwing (clip);
    const auto changes = [&]
    {
        for (auto* note : list.getNotes())
            if (getValue (*note, StepValue::chance) < 100 || (beatTrack && getValue (*note, StepValue::pitch) != 0))
                return true;
        return swing > 0.0f;
    }();
    if (! changes || clip.getSelectedEvents() != nullptr)   // playing selected notes only: Tracktion's own, unchanged
        return te::MidiList::createDefaultPlaybackMidiSequence (list, clip, timeBase, generateMPE);

    te::MidiList played (list.state.createCopy(), nullptr);
    const auto seed = chanceSeed (clip);
    const auto shownFrom = (clip.edit.tempoSequence.toBeats (clip.getPosition().getStart()) - clip.getContentStartBeat()).inBeats();

    std::vector<te::MidiNote*> dropped, kept;
    for (auto* note : played.getNotes())
    {
        const auto chance = getValue (*note, StepValue::chance);
        const auto fails = chance < 100 && chanceRoll (seed, note->getStartBeat().inBeats(), note->getNoteNumber()) >= chance;
        (fails ? dropped : kept).push_back (note);
    }
    for (auto* note : dropped)
        played.removeNote (*note, nullptr);

    for (auto* note : kept)
    {
        const auto start = swung (note->getStartBeat().inBeats(), swing);
        if (start != note->getStartBeat().inBeats())
            note->setStartAndLength (te::BeatPosition::fromBeats (start), note->getLengthBeats(), nullptr);

        // A row's Pitch travels as polyphonic aftertouch for its note, just before the note-on (Tracktion sends a
        // clip's controllers before its notes at the same time).
        if (const auto pitch = getValue (*note, StepValue::pitch); beatTrack && pitch != 0 && start >= shownFrom - 1.0e-6)
            played.addControllerEvent (te::BeatPosition::fromBeats (start), te::MidiControllerEvent::aftertouchType,
                                       (SamplerPlugin::pitchCentre + pitch) << 7, note->getNoteNumber(), nullptr);
    }
    return te::MidiList::createDefaultPlaybackMidiSequence (played, clip, timeBase, generateMPE);
}
} // namespace wwd
