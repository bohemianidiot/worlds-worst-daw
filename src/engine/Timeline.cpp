#include "Timeline.h"

namespace wwd
{
namespace
{
constexpr float step = 1.0f;   // Tracktion's curve value for a tempo that holds until the next change (no ramp)

te::BeatPosition wholeBeat (const te::Edit& edit, te::TimePosition time)
{
    return te::BeatPosition::fromBeats (std::round (edit.tempoSequence.toBeats (time).inBeats()));
}

/** Runs `change` so that every clip, automation point, marker, section and the loop keep their beats. */
void keepingBars (te::Edit& edit, const std::function<void()>& change)
{
    te::EditTimecodeRemapperSnapshot snapshot;
    snapshot.savePreChangeState (edit);
    change();
    snapshot.remapEdit (edit);
    applyTempoMap (edit);
}

/** The beat a change at `index` may sit on: after the one before it, before the one after it. */
te::BeatPosition between (te::BeatPosition beat, te::BeatPosition before, std::optional<te::BeatPosition> after, double gap)
{
    auto b = std::max (beat.inBeats(), before.inBeats() + gap);
    if (after.has_value())
        b = std::min (b, after->inBeats() - gap);
    return te::BeatPosition::fromBeats (b);
}
} // namespace

void applyTempoMap (te::Edit& edit)
{
    auto& tempo = edit.tempoSequence;
    tempo.getTimeSigAt (te::TimePosition());   // runs any rebuild the tempo and signature lists have queued
    tempo.updateTempoData();
}

//==============================================================================
double tempoAt (const te::Edit& edit, te::TimePosition time)
{
    return edit.tempoSequence.getBpmAt (time);
}

te::TempoSetting& tempoChangeAt (const te::Edit& edit, te::TimePosition time)
{
    return edit.tempoSequence.getTempoAt (time);
}

void setTempoAt (te::Edit& edit, te::TimePosition time, double bpm)
{
    tempoChangeAt (edit, time).setBpm (bpm);   // Tracktion keeps content on its bars here
    applyTempoMap (edit);
}

te::TempoSetting& addTempoChange (te::Edit& edit, te::TimePosition time)
{
    auto& tempo = edit.tempoSequence;
    const auto beat = wholeBeat (edit, time);
    auto& current = tempo.getTempoAt (beat);
    if (current.getStartBeat() == beat)
        return current;

    current.setCurve (step);   // steps, never ramps (timeline.md decision 4), even in a song that had a ramp
    tempo.insertTempo (beat, current.getBpm(), step);   // the same tempo: nothing moves yet
    applyTempoMap (edit);
    return tempo.getTempoAt (beat);
}

void moveTempoChange (te::TempoSetting& change, te::TimePosition time)
{
    auto& edit = change.getEdit();
    auto& tempo = edit.tempoSequence;
    const auto index = tempo.indexOfTempo (&change);
    if (index <= 0)
        return;

    const auto after = index + 1 < tempo.getNumTempos() ? std::optional (tempo.getTempo (index + 1)->getStartBeat()) : std::nullopt;
    const auto beat = between (wholeBeat (edit, time), tempo.getTempo (index - 1)->getStartBeat(), after, 1.0);
    if (beat != change.getStartBeat())
        keepingBars (edit, [&] { change.setStartBeat (beat); });
}

void removeTempoChange (te::TempoSetting& change)
{
    auto& edit = change.getEdit();
    const auto index = edit.tempoSequence.indexOfTempo (&change);
    if (index <= 0)
        return;
    edit.tempoSequence.removeTempo (index, true);   // true: content stays on its bars
    applyTempoMap (edit);
}

//==============================================================================
te::TimeSigSetting& signatureChangeAt (const te::Edit& edit, te::TimePosition time)
{
    return edit.tempoSequence.getTimeSigAt (time);
}

void setSignatureAt (te::Edit& edit, te::TimePosition time, int numerator)
{
    // Every beat is a quarter note, so a signature change moves no content: only the bar lines (timeline.md).
    signatureChangeAt (edit, time).setStringTimeSig (juce::String (juce::jlimit (1, 16, numerator)) + "/4");
    applyTempoMap (edit);
}

te::TimeSigSetting& addSignatureChange (te::Edit& edit, te::TimePosition time)
{
    auto& change = *edit.tempoSequence.insertTimeSig (nearestBar (edit, time));   // a copy of the one in effect
    applyTempoMap (edit);
    return change;
}

void moveSignatureChange (te::TimeSigSetting& change, te::TimePosition time)
{
    auto& tempo = change.edit.tempoSequence;
    const auto index = tempo.indexOfTimeSig (&change);
    if (index <= 0)
        return;

    // Bar lines are counted from the changes before this one, so it can't move its own target.
    const auto before = tempo.getTimeSig (index - 1)->getStartBeat();
    const auto after = index + 1 < tempo.getNumTimeSigs() ? std::optional (tempo.getTimeSig (index + 1)->getStartBeat()) : std::nullopt;
    const auto beat = between (tempo.toBeats (nearestBar (change.edit, time)), before, after, 1.0);
    if (beat != change.getStartBeat())
    {
        change.startBeatNumber = beat;
        applyTempoMap (change.edit);
    }
}

void removeSignatureChange (te::TimeSigSetting& change)
{
    auto& tempo = change.edit.tempoSequence;
    tempo.removeTimeSig (tempo.indexOfTimeSig (&change));   // the first is never removed
    applyTempoMap (change.edit);
}

//==============================================================================
te::TimePosition barStart (const te::Edit& edit, te::TimePosition time)
{
    auto bar = edit.tempoSequence.toBarsAndBeats (time);
    bar.beats = {};
    return edit.tempoSequence.toTime (bar);
}

te::TimePosition nearestBar (const te::Edit& edit, te::TimePosition time)
{
    const auto start = barStart (edit, time);
    auto bar = edit.tempoSequence.toBarsAndBeats (time);
    bar.beats = {};
    bar.bars += 1;
    const auto next = edit.tempoSequence.toTime (bar);
    return time - start <= next - time ? start : next;
}
} // namespace wwd
