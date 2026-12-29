#include "ClipTime.h"
#include "Session.h"
#include <regex>

namespace wwd
{
namespace
{
const juce::Identifier soundTempoID ("wwdSoundTempo");   // our properties on an audio clip
/** Lengthening stopped at the next clip: how much of the file it would have played, and how much it does. A later change of
    tempo starts from the first while the second still holds (nobody has trimmed or slipped it since), so nothing is lost for good. */
const juce::Identifier wantedID ("wwdWantedLength"), gotID ("wwdCutLength"), cutAtID ("wwdCutOffset");

/** What a clip plays, in seconds of its file. */
struct Part
{
    double offset = 0.0, length = 0.0, loopStart = 0.0, loopLength = 0.0;
};

double beatsPerSecondAt (const te::Clip& clip)
{
    return clip.edit.tempoSequence.getBeatsPerSecondAt (clip.getPosition().getStart());
}

double followedTempo (const te::AudioClipBase& clip)
{
    const auto length = clip.getSourceLength().inSeconds();
    return length > 0.0 ? clip.getLoopInfo().getNumBeats() * 60.0 / length : 0.0;
}

Part partOf (te::AudioClipBase& clip)
{
    const auto speed = playSpeed (clip);
    const auto pos = clip.getPosition();
    Part part { pos.getOffset().inSeconds() * speed, pos.getLength().inSeconds(), clip.getLoopStart().inSeconds() * speed, clip.getLoopLength().inSeconds() * speed };
    if (const auto tempo = followedTempo (clip); clip.getAutoTempo() && tempo > 0.0)
        part.length = clip.getLengthInBeats().inBeats() * 60.0 / tempo;   // through any tempo changes
    if (clip.state.hasProperty (gotID) && std::abs ((double) clip.state[gotID] - part.length) < 0.002 && std::abs ((double) clip.state[cutAtID] - part.offset) < 0.002)
        part.length = clip.state[wantedID];
    return part;
}

/** Makes a clip play `part` of its file: following the song from a sound at `tempo`, or at its own speed (0). */
void layOut (te::AudioClipBase& clip, const Part& part, double tempo, bool keepsEnds, bool stopsAtNext = true)
{
    const auto& song = clip.edit.tempoSequence;
    const auto pos = clip.getPosition();
    clip.setLoopRange ({});
    clip.setAutoTempo (tempo > 0.0);
    auto speed = 1.0;
    auto end = pos.getStart() + te::TimeDuration::fromSeconds (part.length);
    if (tempo > 0.0)
    {
        auto& info = clip.getLoopInfo();   // its beats, spread over the file, are what the song's beats are matched with
        info.setInMarker (0);
        info.setOutMarker (-1);
        info.setDenominator (4);
        info.setNumerator (4);
        info.setNumBeats (tempo * clip.getSourceLength().inSeconds() / 60.0);
        speed = beatsPerSecondAt (clip) * 60.0 / tempo;
        end = song.toTime (song.toBeats (pos.getStart()) + te::BeatDuration::fromBeats (part.length * tempo / 60.0));
    }
    auto* um = clip.getUndoManager();
    clip.state.removeProperty (wantedID, um);
    clip.state.removeProperty (gotID, um);
    clip.state.removeProperty (cutAtID, um);
    const auto whole = end;
    if (keepsEnds)
        end = pos.getEnd();
    else if (auto* track = clip.getClipTrack(); track != nullptr && stopsAtNext && ! isCell (clip) && end > pos.getEnd())
        for (auto* other : track->getClips())
            if (const auto start = other->getPosition().getStart(); other != &clip && start >= pos.getEnd() - te::TimeDuration::fromSeconds (0.001))
                end = std::max (pos.getEnd(), std::min (end, start));

    clip.setPosition ({ { pos.getStart(), end }, te::TimeDuration::fromSeconds (part.offset / speed) });
    if (! keepsEnds && end < whole)
    {
        const auto got = partOf (clip);
        clip.state.setProperty (wantedID, part.length, um);
        clip.state.setProperty (gotID, got.length, um);
        clip.state.setProperty (cutAtID, got.offset, um);
    }
    if (part.loopLength <= 0.0)
        return;
    if (tempo > 0.0)
        clip.setLoopRangeBeats ({ te::BeatPosition::fromBeats (part.loopStart * tempo / 60.0), te::BeatDuration::fromBeats (part.loopLength * tempo / 60.0) });
    else
        clip.setLoopRange ({ te::TimePosition::fromSeconds (part.loopStart), te::TimeDuration::fromSeconds (part.loopLength) });
}

/** Every marker with the file's two ends, which are never moved. */
std::vector<WarpMark> withEnds (const std::vector<WarpMark>& marks, double fileLength)
{
    std::vector<WarpMark> all { {} };
    all.insert (all.end(), marks.begin(), marks.end());
    all.push_back ({ fileLength, fileLength });
    return all;
}

double between (double value, double from1, double to1, double from2, double to2)
{
    return to1 > from1 ? from2 + (value - from1) * (to2 - from2) / (to1 - from1) : from2;
}

juce::ValueTree markersOf (const te::AudioClipBase& clip)
{
    return clip.state.getChildWithName (te::IDs::WARPTIME).getChildWithName (te::IDs::WARPMARKERS);
}

/** Tracktion's list of them, made with only the file's ends in it. That's outside undo: Tracktion holds on to the list once
    it has seen it, and on its own it changes nothing. */
juce::ValueTree markersToEdit (te::AudioClipBase& clip)
{
    if (auto list = markersOf (clip); list.isValid())
        return list;
    const auto length = clip.getSourceLength().inSeconds();
    juce::ValueTree warp (te::IDs::WARPTIME), list (te::IDs::WARPMARKERS);
    for (const auto end : { 0.0, length })
        list.appendChild (te::createValueTree (te::IDs::WARPMARKER, te::IDs::sourceTime, end, te::IDs::warpTime, end), nullptr);
    warp.setProperty (te::IDs::warpEndMarkerTime, length, nullptr);
    warp.appendChild (list, nullptr);
    clip.state.appendChild (warp, nullptr);
    return list;
}

bool isStretched (const te::AudioClipBase& clip) { return clip.getAutoTempo() || clip.getPitchChange() != 0.0f; }
} // namespace

double tempoInName (const juce::String& name)
{
    static const std::regex before (R"((?:^|[^0-9.])(\d{2,3}(?:\.\d{1,3})?)[ _-]?bpm(?![a-z]))", std::regex::icase);
    static const std::regex after (R"((?:^|[^a-z])bpm[ _-]?(\d{2,3}(?:\.\d{1,3})?)(?![0-9]))", std::regex::icase);
    const auto text = name.toStdString();
    for (const auto* pattern : { &before, &after })
        if (std::smatch found; std::regex_search (text, found, *pattern))
            if (const auto tempo = juce::String (found[1].str()).getDoubleValue(); soundTempos.contains (tempo))
                return tempo;
    return 0.0;
}

double tempoOfFile (te::Engine& engine, const juce::File& file)
{
    const te::LoopInfo info (engine, file);
    const auto length = te::AudioFile (engine, file).getLength();
    if (length > 0.0 && info.getNumBeats() > 0.0 && ! info.isOneShot())
        if (const auto tempo = info.getNumBeats() * 60.0 / length; soundTempos.contains (tempo))
            return tempo;
    return tempoInName (file.getFileNameWithoutExtension());
}

bool followsTempo (const te::Clip& clip)
{
    const auto* audio = dynamic_cast<const te::AudioClipBase*> (&clip);
    return audio != nullptr && audio->getAutoTempo();
}

bool lastsInBeats (const te::Clip& clip) { return dynamic_cast<const te::MidiClip*> (&clip) != nullptr || followsTempo (clip); }

void keepBeats (te::Clip& clip, te::BeatDuration beats)
{
    if (! lastsInBeats (clip))
        return;
    const auto& tempo = clip.edit.tempoSequence;
    const auto position = clip.getPosition();
    const auto length = tempo.toTime (tempo.toBeats (position.getStart()) + beats) - position.getStart();
    if (std::abs ((length - position.getLength()).inSeconds()) > 1.0e-6)
        clip.setLength (length, true);
}

void setFollowsTempo (te::AudioClipBase& clip, bool follows, bool stopsAtNext)
{
    if (clip.getAutoTempo() == follows || (isCell (clip) && ! follows) || clip.getSourceLength().inSeconds() <= 0.0)
        return;
    const auto part = partOf (clip);
    const auto known = soundTempo (clip);
    const auto tempo = ! follows ? 0.0 : known > 0.0 ? known : beatsPerSecondAt (clip) * 60.0;
    layOut (clip, part, tempo, part.loopLength > 0.0, stopsAtNext);
    settleStretch (clip);
}

double soundTempo (const te::AudioClipBase& clip)
{
    return clip.getAutoTempo() ? followedTempo (clip) : (double) clip.state.getProperty (soundTempoID, 0.0);
}

void setSoundTempo (te::AudioClipBase& clip, double bpm)
{
    bpm = soundTempos.clipValue (bpm);
    if (clip.getAutoTempo())
        if (const auto part = partOf (clip); clip.getSourceLength().inSeconds() > 0.0)
            layOut (clip, part, bpm, part.loopLength > 0.0);
    clip.state.setProperty (soundTempoID, bpm, clip.getUndoManager());
}

void stretchSound (te::AudioClipBase& clip, bool end, te::TimePosition to)
{
    auto* um = clip.getUndoManager();
    for (const auto& id : { wantedID, gotID, cutAtID })   // what it plays now, not what a neighbour cut off
        clip.state.removeProperty (id, um);
    const auto part = partOf (clip);
    if (clip.getSourceLength().inSeconds() <= 0.0 || part.length <= 0.0)
        return;
    const auto& song = clip.edit.tempoSequence;
    const auto was = clip.getEditTimeRange();
    const auto wanted = song.toBeats (end ? te::TimeRange (was.getStart(), std::max (was.getStart(), to)) : te::TimeRange (std::min (to, was.getEnd()), was.getEnd())).getLength();
    const auto tempo = soundTempos.clipValue (wanted.inBeats() * 60.0 / part.length);
    if (! end)
        clip.setStart (std::max (te::TimePosition(), song.toTime (song.toBeats (was.getEnd()) - te::BeatDuration::fromBeats (part.length * tempo / 60.0))), false, true);
    layOut (clip, part, tempo, false, false);
    clip.state.setProperty (soundTempoID, tempo, um);
    settleStretch (clip);
}

double transposeOf (const te::AudioClipBase& clip) { return clip.getPitchChange(); }

void setTranspose (te::AudioClipBase& clip, double semitones)
{
    clip.setPitchChange ((float) juce::jlimit (-mostTranspose, mostTranspose, semitones));
    settleStretch (clip);
}

bool isPercussive (const te::AudioClipBase& clip) { return clip.getTimeStretchMode() == te::TimeStretcher::rubberbandPercussive; }

void setPercussive (te::AudioClipBase& clip, bool percussive)
{
    clip.setTimeStretchMode (percussive ? te::TimeStretcher::rubberbandPercussive : te::TimeStretcher::rubberbandMelodic);
}

void settleStretch (te::AudioClipBase& clip)
{
    const auto pinned = clip.getAutoTempo() && markersOf (clip).getNumChildren() > 2;
    clip.setWarpTime (pinned);
    // With markers Tracktion stretches twice. The plain resampler would ask the first stretcher for more at once than its
    // buffer holds, and wait for ever; this one reads a block at a time.
    clip.setResamplingQuality (pinned ? te::ResamplingQuality::sincFast : te::ResamplingQuality::lagrange);
    clip.setUsesProxy (! isStretched (clip) && ! isCell (clip));   // off: stretched as it plays, not from a stretched copy
}

void settleInCell (te::AudioClipBase& clip, const juce::ValueTree& before)
{
    if (before[te::IDs::autoTempo] || clip.getSourceLength().inSeconds() <= 0.0)
        return settleStretch (clip);   // it was following already
    const auto seconds = [&before] (const juce::Identifier& id) { return (double) before[id]; };
    const auto known = (double) before[soundTempoID];
    const auto songTempo = clip.edit.tempoSequence.getBeatsPerSecondAt (te::TimePosition::fromSeconds (seconds (te::IDs::start))) * 60.0;
    layOut (clip, { seconds (te::IDs::offset), seconds (te::IDs::length), seconds (te::IDs::loopStart), seconds (te::IDs::loopLength) },
            known > 0.0 ? known : songTempo, false);
    settleStretch (clip);
}

std::vector<WarpMark> warpMarks (const te::AudioClipBase& clip)
{
    std::vector<WarpMark> marks;
    if (const auto list = markersOf (clip); clip.getAutoTempo())
        for (int i = 1; i < list.getNumChildren() - 1; ++i)
            marks.push_back ({ (double) list.getChild (i)[te::IDs::sourceTime], (double) list.getChild (i)[te::IDs::warpTime] });
    return marks;
}

int addWarpMark (te::AudioClipBase& clip, double sound)
{
    const auto length = clip.getSourceLength().inSeconds();
    constexpr auto closest = 0.01;
    if (sound < closest || sound > length - closest)
        return -1;
    setFollowsTempo (clip, true);
    const auto marks = warpMarks (clip);
    int index = 0;
    for (; index < (int) marks.size() && marks[(size_t) index].sound < sound + closest; ++index)
        if (std::abs (marks[(size_t) index].sound - sound) < closest)
            return index;
    markersToEdit (clip).addChild (te::createValueTree (te::IDs::WARPMARKER, te::IDs::sourceTime, sound, te::IDs::warpTime, placeOfSound (marks, length, sound)),
                                   index + 1, clip.getUndoManager());
    settleStretch (clip);
    return index;
}

void moveWarpMark (te::AudioClipBase& clip, int index, double at)
{
    const auto all = withEnds (warpMarks (clip), clip.getSourceLength().inSeconds());
    if (index < 0 || index + 2 >= (int) all.size())
        return;
    constexpr auto most = 4.0;
    const auto& before = all[(size_t) index];
    const auto& mark = all[(size_t) index + 1];
    const auto& after = all[(size_t) index + 2];
    const auto left = mark.sound - before.sound, right = after.sound - mark.sound;
    const auto lowest = std::max (before.at + left / most, after.at - right * most), highest = std::min (before.at + left * most, after.at - right / most);
    if (lowest <= highest)
        markersOf (clip).getChild (index + 1).setProperty (te::IDs::warpTime, juce::jlimit (lowest, highest, at), clip.getUndoManager());
}

void removeWarpMark (te::AudioClipBase& clip, int index)
{
    if (juce::isPositiveAndBelow (index, (int) warpMarks (clip).size()))
        markersOf (clip).removeChild (index + 1, clip.getUndoManager());
    settleStretch (clip);
}

void clearWarpMarks (te::AudioClipBase& clip)
{
    for (int i = (int) warpMarks (clip).size(); --i >= 0;)
        markersOf (clip).removeChild (i + 1, clip.getUndoManager());
    settleStretch (clip);
}

double placeOfSound (const std::vector<WarpMark>& marks, double fileLength, double sound)
{
    const auto all = withEnds (marks, fileLength);
    for (size_t i = 1; i < all.size(); ++i)
        if (sound <= all[i].sound || i + 1 == all.size())
            return between (sound, all[i - 1].sound, all[i].sound, all[i - 1].at, all[i].at);
    return sound;
}

double soundAtPlace (const std::vector<WarpMark>& marks, double fileLength, double at)
{
    const auto all = withEnds (marks, fileLength);
    for (size_t i = 1; i < all.size(); ++i)
        if (at <= all[i].at || i + 1 == all.size())
            return between (at, all[i - 1].at, all[i].at, all[i - 1].sound, all[i].sound);
    return at;
}

double playSpeed (const te::AudioClipBase& clip)
{
    const auto tempo = followedTempo (clip);
    return clip.getAutoTempo() && tempo > 0.0 ? beatsPerSecondAt (clip) * 60.0 / tempo : 1.0;
}

double beatOfPlace (const te::AudioClipBase& clip, double at)
{
    const auto start = clip.getStartBeat() - clip.getOffsetInBeats();
    if (const auto tempo = followedTempo (clip); clip.getAutoTempo() && tempo > 0.0)
        return start.inBeats() + at * tempo / 60.0 - (clip.isLooping() ? clip.getLoopStartBeats().inBeats() : 0.0);
    return clip.edit.tempoSequence.toBeats (clip.getPosition().getStartOfSource() + te::TimeDuration::fromSeconds (at) - (clip.isLooping() ? toDuration (clip.getLoopStart()) : te::TimeDuration())).inBeats();
}

double placeOfBeat (const te::AudioClipBase& clip, double beat)
{
    if (const auto tempo = followedTempo (clip); clip.getAutoTempo() && tempo > 0.0)
        return (beat - beatOfPlace (clip, 0.0)) * 60.0 / tempo;
    return (clip.edit.tempoSequence.toTime (te::BeatPosition::fromBeats (beat)) - clip.getPosition().getStartOfSource()).inSeconds() + (clip.isLooping() ? clip.getLoopStart().inSeconds() : 0.0);
}

juce::Range<double> playedPlaces (const te::AudioClipBase& clip)
{
    const auto speed = playSpeed (clip);
    if (clip.isLooping())
        return { clip.getLoopStart().inSeconds() * speed, (clip.getLoopStart() + clip.getLoopLength()).inSeconds() * speed };
    const auto from = clip.getPosition().getOffset().inSeconds() * speed;
    return { from, std::max (from, placeOfBeat (clip, clip.getEndBeat().inBeats())) };
}

std::vector<FilePiece> filePieces (const te::AudioClipBase& clip, te::TimeRange content)
{
    const auto speed = playSpeed (clip);
    const auto marks = warpMarks (clip);
    const auto length = clip.getSourceLength().inSeconds();
    auto from = content.getStart().inSeconds() * speed;
    const auto to = content.getEnd().inSeconds() * speed;
    std::vector<double> ends;
    for (const auto& mark : marks)
        if (mark.at > from && mark.at < to)
            ends.push_back (mark.at);
    ends.push_back (to);
    const auto seconds = [] (double s) { return te::TimePosition::fromSeconds (s); };
    std::vector<FilePiece> pieces;
    for (const auto end : ends)
    {
        const auto file = [&] (double at) { return marks.empty() ? at : soundAtPlace (marks, length, at); };
        pieces.push_back ({ { seconds (from / speed), seconds (end / speed) }, { seconds (file (from)), seconds (file (end)) } });
        from = end;
    }
    return pieces;
}

te::TimeDuration wholeLength (te::AudioClipBase& clip)
{
    if (! clip.getAutoTempo())
        return clip.getSourceLength();
    const auto& song = clip.edit.tempoSequence;
    const auto from = clip.getPosition().getStartOfSource();
    return song.toTime (song.toBeats (from) + te::BeatDuration::fromBeats (clip.getLoopInfo().getNumBeats())) - from;
}
} // namespace wwd
