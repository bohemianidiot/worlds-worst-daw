#include "Timeline.h"

namespace wwd
{
namespace
{
const juce::Identifier rulerRowsID ("rulerRows");   // our property on the Edit: the rows hidden, e.g. "markers tempo"
const juce::Identifier paletteColourID ("paletteColour");   // our property on a marker or section clip, as on tracks

const char* nameOf (RulerRow row)
{
    switch (row)
    {
        case RulerRow::sections: return "sections";
        case RulerRow::markers:  return "markers";
        case RulerRow::tempo:    return "tempo";
    }
    return "";
}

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
    tempo.toBeats (te::TimePosition());   // runs the rebuilds the tempo and signature lists have queued (toBeats does)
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

void setSignatureAt (te::Edit& edit, te::TimePosition time, int numerator, int denominator)
{
    // Keeps the change's own bottom number: new changes are x/4 (decision 5); a song from before 9.3 in 6/8 stays in
    // eighths. In x/4 nothing moves (only the bar lines); keepingBars covers the old x/8 songs, whose beat is an eighth.
    auto& change = signatureChangeAt (edit, time);
    keepingBars (edit, [&] { change.setStringTimeSig (juce::String (juce::jlimit (1, 16, numerator)) + "/" + juce::String (denominator > 0 ? denominator : change.denominator.get())); });
}

te::TimeSigSetting& addSignatureChange (te::Edit& edit, te::TimePosition time)
{
    const auto at = nearestBar (edit, time);
    te::TimeSigSetting* change = nullptr;
    keepingBars (edit, [&]
    {
        const auto before = edit.tempoSequence.getNumTimeSigs();
        change = edit.tempoSequence.insertTimeSig (at).get();   // a copy of the one in effect, made x/4 (decision 5)
        if (edit.tempoSequence.getNumTimeSigs() > before)
            change->setStringTimeSig (juce::String (change->numerator.get()) + "/4");
    });
    return *change;
}

void moveSignatureChange (te::TimeSigSetting& change, te::TimePosition time)
{
    auto& edit = change.edit;
    auto& tempo = edit.tempoSequence;
    const auto index = tempo.indexOfTimeSig (&change);
    if (index <= 0)
        return;

    // Onto a bar line of the signature before it (its own bar lines move with it), at least a bar after that change,
    // and a bar of its own before the next one.
    const auto& before = *tempo.getTimeSig (index - 1);
    const auto from = before.getStartBeat().inBeats();
    const auto perBar = (double) before.numerator.get();
    auto beat = from + std::max (1.0, std::round ((tempo.toBeats (time).inBeats() - from) / perBar)) * perBar;
    if (index + 1 < tempo.getNumTimeSigs())
        beat = std::min (beat, tempo.getTimeSig (index + 1)->getStartBeat().inBeats() - change.numerator.get());
    if (beat > from && te::BeatPosition::fromBeats (beat) != change.getStartBeat())
        keepingBars (edit, [&] { change.startBeatNumber = te::BeatPosition::fromBeats (beat); });
}

void removeSignatureChange (te::TimeSigSetting& change)
{
    auto& tempo = change.edit.tempoSequence;
    const auto index = tempo.indexOfTimeSig (&change);
    if (index > 0)   // the first is never removed
        keepingBars (change.edit, [&] { tempo.removeTimeSig (index); });
}

//==============================================================================
bool showsRow (const te::Edit& edit, RulerRow row)
{
    return ! juce::StringArray::fromTokens (edit.state[rulerRowsID].toString(), false).contains (nameOf (row));
}

void showRow (te::Edit& edit, RulerRow row, bool shown)
{
    auto hidden = juce::StringArray::fromTokens (edit.state[rulerRowsID].toString(), false);
    hidden.removeString (nameOf (row));
    if (! shown)
        hidden.add (nameOf (row));
    if (hidden.isEmpty())
        edit.state.removeProperty (rulerRowsID, nullptr);
    else
        edit.state.setProperty (rulerRowsID, hidden.joinIntoString (" "), nullptr);
    edit.markAsChanged();   // not an undo step, but saved (as the loop is)
}

//==============================================================================
te::MarkerClip* addMarker (te::Edit& edit, te::TimePosition time)
{
    for (auto* marker : markers (edit))
        if (std::abs ((marker->getPosition().getStart() - time).inSeconds()) < 1.0e-6)
            return nullptr;
    auto& manager = edit.getMarkerManager();
    auto marker = manager.createMarker (manager.getNextUniqueID(), time, {}, te::Clip::syncBarsBeats, nullptr);
    if (marker != nullptr)
        marker->setName ({});
    return dynamic_cast<te::MarkerClip*> (marker.get());
}

std::vector<te::MarkerClip*> markers (te::Edit& edit)
{
    std::vector<te::MarkerClip*> found;
    for (auto* marker : edit.getMarkerManager().getMarkers())
        found.push_back (marker);
    return found;
}

te::MarkerClip* markerNumbered (te::Edit& edit, int number)
{
    return edit.getMarkerManager().getMarkerByID (number);
}

te::MarkerClip* nextMarker (te::Edit& edit, te::TimePosition time)
{
    return edit.getMarkerManager().getNextMarker (time);
}

te::MarkerClip* previousMarker (te::Edit& edit, te::TimePosition time)
{
    return edit.getMarkerManager().getPrevMarker (time);
}

void moveMarker (te::MarkerClip& marker, te::TimePosition time)
{
    marker.setStart (te::TimePosition::fromSeconds (std::max (0.0, time.inSeconds())), false, true);
}

std::optional<int> paletteColour (const te::Clip& clip)
{
    if (! clip.state.hasProperty (paletteColourID))
        return std::nullopt;
    return (int) clip.state[paletteColourID];
}

void setPaletteColour (te::Clip& clip, std::optional<int> index)
{
    auto* um = &clip.edit.getUndoManager();
    if (index.has_value())
        clip.state.setProperty (paletteColourID, *index, um);
    else
        clip.state.removeProperty (paletteColourID, um);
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
