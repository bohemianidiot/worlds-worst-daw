#include "Takes.h"
#include "Bounce.h"
#include "Editing.h"
#include "Song.h"

namespace wwd::takes
{
namespace
{
const juce::Identifier lanesID ("WWDTAKES"), laneID ("TAKE"), nameID ("name"), idID ("takeID"), shownID ("takesShown"),
                       fromID ("fromTake");   // on a clip the track plays: the lane it came from
constexpr double joinSeconds = 0.01;         // DRAFT: the crossfade between two takes
constexpr double nearSeconds = 0.002;
constexpr double pickupLevel = -36.0;        // DRAFT: dBFS, what counts as playing in a count-in

juce::UndoManager* um (te::Track& t) { return &t.edit.getUndoManager(); }

bool isMidiState (const juce::ValueTree& s) { return s.hasType (te::IDs::MIDICLIP); }

void setRange (juce::ValueTree& s, te::TimeRange range, te::TimeDuration offset)
{
    s.setProperty (te::IDs::start, range.getStart().inSeconds(), nullptr);
    s.setProperty (te::IDs::length, range.getLength().inSeconds(), nullptr);
    s.setProperty (te::IDs::offset, offset.inSeconds(), nullptr);
}

/** Whether a clip on the track was taken from a piece of a lane. Audio at its own speed: by which part of the recording it
    plays, as a tempo change moves a clip that starts partway into the take by a different time than the take. */
bool isFrom (const juce::ValueTree& clipState, const Lane& lane, const Piece& piece)
{
    if (clipState[fromID].toString() != idOf (lane) || isMidiState (clipState) != piece.isMidi)
        return false;
    const auto played = pieceOf (clipState);
    if (! piece.isMidi && ! (bool) piece.state[te::IDs::autoTempo])
    {
        const auto near = te::TimeDuration::fromSeconds (joinSeconds + nearSeconds);
        return clipState[te::IDs::source] == piece.state[te::IDs::source]
               && played.offset > piece.offset - near && played.offset + played.range.getLength() < piece.offset + piece.range.getLength() + near;
    }
    const auto source = (played.range.getStart() - played.offset).inSeconds();
    return std::abs (source - (piece.range.getStart() - piece.offset).inSeconds()) < nearSeconds;
}
/** Whether it also still lies where it did against the rest of the take, so the two can play as one clip. */
bool linesUp (const juce::ValueTree& clipState, const Piece& piece)
{
    const auto played = pieceOf (clipState);
    return std::abs (((played.range.getStart() - played.offset) - (piece.range.getStart() - piece.offset)).inSeconds()) < nearSeconds;
}
/** The clip from join to join: without the halves of its crossfades, so using pieces again and again doesn't creep. */
te::TimeRange joinedRange (te::ClipTrack& track, te::Clip& clip)
{
    auto range = clip.getEditTimeRange();
    if (auto* audio = dynamic_cast<te::AudioClipBase*> (&clip))
    {
        if (auto* left = clipBefore (*audio))
            range = range.withStart (joinOf (*left, *audio));
        for (auto* other : track.getClips())
            if (auto* right = dynamic_cast<te::AudioClipBase*> (other); right != nullptr && right != audio && clipBefore (*right) == audio)
                range = range.withEnd (joinOf (*audio, *right));
    }
    return range;
}
} // namespace

std::vector<Lane> lanesOf (te::Track& track)
{
    std::vector<Lane> lanes;
    for (auto lane : track.state.getChildWithName (lanesID))
        lanes.push_back (lane);
    return lanes;
}

Lane laneWithID (te::Track& track, const juce::String& id)
{
    return track.state.getChildWithName (lanesID).getChildWithProperty (idID, id);
}

juce::String idOf (const Lane& lane)   { return lane[idID].toString(); }
juce::String nameOf (const Lane& lane) { return lane[nameID].toString(); }
void rename (const Lane& lane, const juce::String& name, juce::UndoManager* undoManager) { Lane (lane).setProperty (nameID, name, undoManager); }

void remove (te::Track& track, Lane lane)
{
    auto lanes = track.state.getChildWithName (lanesID);
    lanes.removeChild (lane, um (track));
    if (lanes.getNumChildren() == 0)
        track.state.removeChild (lanes, um (track));
}

bool isShown (te::Track& track)             { return track.state[shownID]; }
void setShown (te::Track& track, bool show) { track.state.setProperty (shownID, show, nullptr); }

Piece pieceOf (const juce::ValueTree& s)
{
    const auto start = te::TimePosition::fromSeconds ((double) s[te::IDs::start]);
    return { s, { start, te::TimeDuration::fromSeconds ((double) s[te::IDs::length]) },
             te::TimeDuration::fromSeconds ((double) s[te::IDs::offset]), isMidiState (s) };
}

std::vector<Piece> piecesOf (const Lane& lane)
{
    std::vector<Piece> pieces;
    for (const auto& clip : lane)
        pieces.push_back (pieceOf (clip));
    return pieces;
}

juce::File fileOf (te::Edit& edit, const Piece& piece)
{
    return te::SourceFileReference::findFileFromString (edit, piece.state[te::IDs::source].toString());
}

Lane keep (te::Track& track, const juce::ValueTree& clipState)
{
    const auto range = pieceOf (clipState).range;
    auto lanes = track.state.getOrCreateChildWithName (lanesID, um (track));
    int index = 0;
    for (int i = 0; i < lanes.getNumChildren(); ++i)
        for (const auto& piece : piecesOf (lanes.getChild (i)))
            if (piece.range.getStart() + te::TimeDuration::fromSeconds (nearSeconds) < range.getEnd()
                && range.getStart() + te::TimeDuration::fromSeconds (nearSeconds) < piece.range.getEnd())
                index = i + 1;

    if (index >= lanes.getNumChildren())
    {
        // The next number no lane has: "Take 3" stays Take 3 when Take 2 is deleted.
        int number = 0;
        for (const auto& lane : lanes)
            if (nameOf (lane).startsWith ("Take "))
                number = std::max (number, nameOf (lane).fromFirstOccurrenceOf ("Take ", false, false).getIntValue());
        Lane lane (laneID);
        lane.setProperty (idID, juce::Uuid().toString(), nullptr);
        lane.setProperty (nameID, "Take " + juce::String (number + 1), nullptr);
        lanes.appendChild (lane, um (track));
    }
    auto lane = lanes.getChild (index);
    auto copy = clipState.createCopy();
    copy.removeProperty (fromID, nullptr);
    copy.removeProperty (te::IDs::mute, nullptr);   // or choosing the take later would play nothing
    copy.removeProperty (te::IDs::autoCrossfade, nullptr);   // or it would be left lying over what it replaces
    lane.appendChild (copy, um (track));
    return lane;
}

juce::Array<te::Clip*> use (te::Track& track, const Lane& lane, te::TimeRange wanted)
{
    juce::ReferenceCountedArray<te::Clip> made;
    juce::Array<te::Clip*> result;
    auto* owner = dynamic_cast<te::ClipTrack*> (&track);
    if (owner == nullptr || isFrozen (track))
        return result;

    const auto margin = te::TimeDuration::fromSeconds (joinSeconds);
    for (const auto& piece : piecesOf (lane))
    {
        if (! piece.range.overlaps (wanted))
            continue;
        auto range = piece.range.getIntersectionWith (wanted);
        juce::ReferenceCountedArray<te::Clip> joined;   // what already plays from this take beside it becomes part of the new piece
        for (auto* clip : owner->getClips())
            if (const auto there = joinedRange (*owner, *clip); ! clip->isMuted() && isFrom (clip->state, lane, piece) && linesUp (clip->state, piece)
                && there.getStart() <= range.getEnd() + margin && range.getStart() <= there.getEnd() + margin
                && piece.range.expanded (margin).contains (there))   // or it's another piece of the same recording
            {
                range = piece.range.getIntersectionWith ({ std::min (range.getStart(), there.getStart()), std::max (range.getEnd(), there.getEnd()) });
                joined.add (clip);
            }
        for (auto* clip : joined)
            clip->removeFromParent();

        auto state = piece.state.createCopy();
        te::EditItemID::remapIDs (state, nullptr, track.edit);
        setRange (state, range, piece.offset + (range.getStart() - piece.range.getStart()));
        state.setProperty (fromID, idOf (lane), nullptr);
        if (auto* clip = te::insertClipWithState (*owner, state))
        {
            overwriteUnder (*clip);
            made.add (clip);
        }
    }

    for (auto* clip : made)
        if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip))
        {
            if (auto* left = clipBefore (*audio))
                crossfade (*left, *audio, joinOf (*left, *audio), margin);
            for (auto* other : owner->getClips())
                if (auto* right = dynamic_cast<te::AudioClipBase*> (other); right != nullptr && right != audio && clipBefore (*right) == audio)
                    crossfade (*audio, *right, joinOf (*audio, *right), margin);
        }
    for (auto* clip : made)
        if (clip->getTrack() != nullptr)
            result.add (clip);
    return result;
}

juce::Array<te::Clip*> useAll (te::Track& track, const Lane& lane)
{
    juce::Array<te::Clip*> made;
    for (const auto& piece : piecesOf (lane))
        made.addArray (use (track, lane, piece.range));
    return made;
}

Lane useNext (te::Track& track, int step)
{
    const auto lanes = lanesOf (track);
    if (lanes.empty())
        return {};
    auto now = -1;
    auto longest = 0.0;
    for (int i = 0; i < (int) lanes.size(); ++i)
    {
        auto seconds = 0.0;
        for (const auto& range : playing (track, lanes[(size_t) i]))
            seconds += range.getLength().inSeconds();
        if (seconds > longest)
        {
            longest = seconds;
            now = i;
        }
    }
    const auto count = (int) lanes.size();
    const auto next = now < 0 ? (step > 0 ? 0 : count - 1) : (now + step + count) % count;
    useAll (track, lanes[(size_t) next]);
    return lanes[(size_t) next];
}

std::vector<te::TimeRange> playing (te::Track& track, const Lane& lane)
{
    std::vector<te::TimeRange> ranges;
    if (auto* owner = dynamic_cast<te::ClipTrack*> (&track))
        for (const auto& piece : piecesOf (lane))
            for (auto* clip : owner->getClips())
                if (isFrom (clip->state, lane, piece) && clip->getEditTimeRange().overlaps (piece.range))
                    ranges.push_back (clip->getEditTimeRange().getIntersectionWith (piece.range));
    return ranges;
}

std::vector<juce::ValueTree> splitIntoPasses (te::Clip& clip, te::TimeRange loop)
{
    std::vector<juce::ValueTree> states;
    const auto loopStart = loop.getStart().inSeconds(), length = loop.getLength().inSeconds();
    const auto start = clip.getPosition().getStart().inSeconds(), end = clip.getPosition().getEnd().inSeconds();
    const auto& tempo = clip.edit.tempoSequence;
    const auto beatAt = [&tempo] (double s) { return tempo.toBeats (te::TimePosition::fromSeconds (s)).inBeats(); };

    if (length <= 0.0 || start >= loopStart + length)   // recorded past the loop: it never went round
    {
        states.push_back (clip.state.createCopy());
        return states;
    }

    for (int i = 0; ; ++i)
    {
        // In the recording's own time, which runs on as the loop goes round.
        const auto from = i == 0 ? start : loopStart + i * length;
        const auto to = std::min (end, loopStart + (i + 1) * length);
        if (from >= end || (i > 0 && to - from < std::min (0.5, length / 10.0)))
            break;

        auto state = clip.state.createCopy();
        te::EditItemID::remapIDs (state, nullptr, clip.edit);
        const auto placed = from - i * length;
        if (! isMidiState (state))
        {
            setRange (state, { te::TimePosition::fromSeconds (placed), te::TimeDuration::fromSeconds (to - from) },
                      clip.getPosition().getOffset() + te::TimeDuration::fromSeconds (from - start));
        }
        else
        {
            // This pass's notes only. Their times run on past the loop's end, where the tempo may differ, so they're
            // brought back in seconds and read as beats inside the loop. A note belongs to the pass it starts in.
            setRange (state, { te::TimePosition::fromSeconds (placed), te::TimeDuration::fromSeconds (to - from) }, {});
            const auto clipBeat = beatAt (start), passBeat = beatAt (placed);
            const auto shift = i * length;
            for (auto sequence : state)
            {
                if (! sequence.hasType (te::IDs::SEQUENCE))
                    continue;
                for (int e = sequence.getNumChildren(); --e >= 0;)
                {
                    auto event = sequence.getChild (e);
                    const auto beat = clipBeat + (double) event[te::IDs::b];
                    const auto time = tempo.toTime (te::BeatPosition::fromBeats (beat)).inSeconds() - shift;
                    // The first pass keeps what came just early (latency), the last what a quantize pushed past its end.
                    if ((time < placed && i > 0) || time < placed - 0.5 || time >= loopStart + length)
                    {
                        sequence.removeChild (e, nullptr);
                        continue;
                    }
                    const auto local = std::max (0.0, beatAt (time) - passBeat);
                    if (event.hasType (te::IDs::NOTE))
                    {
                        const auto noteEnd = tempo.toTime (te::BeatPosition::fromBeats (beat + (double) event[te::IDs::l])).inSeconds() - shift;
                        const auto last = beatAt (std::min (noteEnd, loopStart + length)) - passBeat;
                        event.setProperty (te::IDs::l, std::max (1.0 / 64.0, last - local), nullptr);
                    }
                    event.setProperty (te::IDs::b, local, nullptr);
                }
            }
        }
        states.push_back (state);
    }
    return states;
}

void trimCountIn (te::Clip& clip, te::TimePosition start)
{
    const auto from = clip.getPosition().getStart();
    if (from >= start)
        return;
    const auto early = start - te::TimeDuration::fromSeconds (earlySeconds);
    if (auto* midi = dynamic_cast<te::MidiClip*> (&clip))
    {
        auto& list = midi->getSequence();
        const auto& tempo = clip.edit.tempoSequence;
        auto begins = start;
        for (auto* note : list.getNotes())
            if (const auto played = note->getEditTimeRange (*midi).getStart(); played < std::min (early, begins))
                begins = std::max (from, tempo.toTime (te::BeatPosition::fromBeats (std::floor (tempo.toBeats (played).inBeats() + 1.0e-6))));   // on the beat before
        const auto cut = te::BeatPosition() + (tempo.toBeats (begins) - tempo.toBeats (from));
        auto* undo = &clip.edit.getUndoManager();
        for (auto* note : list.getNotes())   // only just early ones: they count from the start
            if (note->getStartBeat() < cut)
                note->setStartAndLength (cut, std::max (te::BeatDuration::fromBeats (1.0 / 64.0), note->getEndBeat() - cut), undo);
        std::set<int> held;   // a pedal, wheel or bend set before the cut is still so at it: the last of each stays
        const auto controllers = list.getControllerEvents();   // a copy, in time order
        for (int i = controllers.size(); --i >= 0;)
            if (auto* one = controllers[i]; one->getBeatPosition() < cut)
                held.insert (one->getType()).second ? one->setBeatPosition (cut, undo) : list.removeControllerEvent (*one, undo);
        list.moveAllBeatPositions (te::BeatPosition() - cut, undo);
        clip.setStart (begins, false, false);
        return;
    }
    auto begins = start;
    if (auto* audio = dynamic_cast<te::WaveAudioClip*> (&clip))
        if (std::unique_ptr<juce::AudioFormatReader> reader (te::AudioFileUtils::createReaderFor (clip.edit.engine, audio->getCurrentSourceFile())); reader != nullptr)
        {
            const auto source = clip.getPosition().getStartOfSource();
            const auto first = reader->searchForLevel (0, (juce::int64) ((early - source).inSeconds() * reader->sampleRate), juce::Decibels::decibelsToGain (pickupLevel), 1000.0, 1);
            if (first >= 0)
                begins = std::max (from, source + te::TimeDuration::fromSeconds ((double) first / reader->sampleRate - 0.05));   // with its attack
        }
    clip.setStart (begins, true, false);
}

std::vector<juce::ValueTree> passesInside (te::Clip& clip, te::TimeRange loop)
{
    std::vector<juce::ValueTree> states;
    const auto takes = clip.state.getChildWithName (te::IDs::TAKES);
    const auto range = clip.getEditTimeRange();
    const auto add = [&] (const juce::ValueTree& take, te::TimeRange where, te::TimeDuration offset)
    {
        if (where.getLength().inSeconds() < 0.05)
            return;
        auto state = clip.state.createCopy();
        te::EditItemID::remapIDs (state, nullptr, clip.edit);
        state.removeChild (state.getChildWithName (te::IDs::TAKES), nullptr);
        state.removeProperty (te::IDs::currentTake, nullptr);
        if (isMidiState (state))
            state.appendChild (take.createCopy(), nullptr);
        else
            state.setProperty (te::IDs::source, take[te::IDs::source], nullptr);
        setRange (state, where, offset);
        states.push_back (state);
    };
    juce::StringArray seen;   // Tracktion lists the first file twice
    for (const auto& take : takes)
    {
        if (! isMidiState (clip.state) && ! seen.addIfNotAlreadyThere (take[te::IDs::source].toString()))
            continue;
        if (isMidiState (clip.state))
        {
            add (take, range, clip.getPosition().getOffset());
            continue;
        }
        // Each file is a loop long from where recording began, which may be partway round, or in a count-in before it.
        const auto length = te::TimeDuration::fromSeconds (te::AudioFile (clip.edit.engine, te::SourceFileReference::findFileFromString (clip.edit, take[te::IDs::source].toString())).getLength());
        const auto round = loop.getLength().inSeconds();
        auto into = (range.getStart() - loop.getStart()).inSeconds() + (seen.size() - 1) * round;
        if (into >= round)
            into = std::fmod (into, round);
        const auto countIn = te::TimeDuration::fromSeconds (std::max (0.0, -into));
        const auto from = loop.getStart() + te::TimeDuration::fromSeconds (into);
        const auto first = std::min (length, loop.getEnd() - from);
        add (take, { from + countIn, first - countIn }, countIn);
        add (take, { loop.getStart(), length - first }, first);
    }
    return states;
}

bool holds (te::Track& track, const juce::ValueTree& clipState)
{
    const auto played = pieceOf (clipState);
    for (const auto& lane : lanesOf (track))
        for (const auto& piece : piecesOf (lane))
        {
            if (! isFrom (clipState, lane, piece) || (piece.isMidi && ! piece.range.expanded (te::TimeDuration::fromSeconds (joinSeconds)).contains (played.range)))
                continue;
            const auto same = piece.isMidi ? clipState.getChildWithName (te::IDs::SEQUENCE).isEquivalentTo (piece.state.getChildWithName (te::IDs::SEQUENCE))
                                           : clipState[te::IDs::source] == piece.state[te::IDs::source];
            if (same)
                return true;
        }
    return false;
}
} // namespace wwd::takes
