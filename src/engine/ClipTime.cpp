#include "ClipTime.h"
#include "Session.h"
#include <regex>

namespace wwd
{
namespace
{
const juce::Identifier soundTempoID ("wwdSoundTempo");   // our property on an audio clip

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

/** File seconds per song second where the clip starts. */
double speedOf (const te::AudioClipBase& clip)
{
    const auto tempo = followedTempo (clip);
    return clip.getAutoTempo() && tempo > 0.0 ? beatsPerSecondAt (clip) * 60.0 / tempo : 1.0;
}

Part partOf (te::AudioClipBase& clip)
{
    const auto speed = speedOf (clip);
    const auto pos = clip.getPosition();
    Part part { pos.getOffset().inSeconds() * speed, pos.getLength().inSeconds(), clip.getLoopStart().inSeconds() * speed, clip.getLoopLength().inSeconds() * speed };
    if (const auto tempo = followedTempo (clip); clip.getAutoTempo() && tempo > 0.0)
        part.length = clip.getLengthInBeats().inBeats() * 60.0 / tempo;   // through any tempo changes
    return part;
}

/** Makes a clip play `part` of its file: following the song from a sound at `tempo`, or at its own speed (0). */
void layOut (te::AudioClipBase& clip, const Part& part, double tempo, bool keepsEnds)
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
    if (keepsEnds)
        end = pos.getEnd();
    else if (auto* track = clip.getClipTrack(); track != nullptr && ! isCell (clip) && end > pos.getEnd())
        for (auto* other : track->getClips())
            if (const auto start = other->getPosition().getStart(); other != &clip && start >= pos.getEnd() - te::TimeDuration::fromSeconds (0.001))
                end = std::max (pos.getEnd(), std::min (end, start));

    clip.setPosition ({ { pos.getStart(), end }, te::TimeDuration::fromSeconds (part.offset / speed) });
    if (part.loopLength <= 0.0)
        return;
    if (tempo > 0.0)
        clip.setLoopRangeBeats ({ te::BeatPosition::fromBeats (part.loopStart * tempo / 60.0), te::BeatDuration::fromBeats (part.loopLength * tempo / 60.0) });
    else
        clip.setLoopRange ({ te::TimePosition::fromSeconds (part.loopStart), te::TimeDuration::fromSeconds (part.loopLength) });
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

void setFollowsTempo (te::AudioClipBase& clip, bool follows)
{
    if (clip.getAutoTempo() == follows || (isCell (clip) && ! follows) || clip.getSourceLength().inSeconds() <= 0.0)
        return;
    const auto part = partOf (clip);
    const auto known = soundTempo (clip);
    const auto tempo = ! follows ? 0.0 : known > 0.0 ? known : beatsPerSecondAt (clip) * 60.0;
    layOut (clip, part, tempo, part.loopLength > 0.0);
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
    clip.setUsesProxy (! isStretched (clip) && ! isCell (clip));   // off: stretched as it plays, not from a stretched copy
}

void settleInCell (te::AudioClipBase& clip, const juce::ValueTree& before)
{
    if (before[te::IDs::autoTempo] || clip.getSourceLength().inSeconds() <= 0.0)
        return;   // it was following already
    const auto seconds = [&before] (const juce::Identifier& id) { return (double) before[id]; };
    const auto known = (double) before[soundTempoID];
    const auto songTempo = clip.edit.tempoSequence.getBeatsPerSecondAt (te::TimePosition::fromSeconds (seconds (te::IDs::start))) * 60.0;
    layOut (clip, { seconds (te::IDs::offset), seconds (te::IDs::length), seconds (te::IDs::loopStart), seconds (te::IDs::loopLength) },
            known > 0.0 ? known : songTempo, false);
}

te::TimeRange fileRange (te::AudioClipBase& clip, te::TimeRange content)
{
    const auto speed = speedOf (clip);
    return { te::TimePosition::fromSeconds (content.getStart().inSeconds() * speed), te::TimeDuration::fromSeconds (content.getLength().inSeconds() * speed) };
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
