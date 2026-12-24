#include "BeatView.h"
#include "ClipRows.h"
#include "ParameterRows.h"
#include "PortalRows.h"
#include "engine/AppSettings.h"
#include "engine/Devices.h"
#include "engine/Notes.h"
#include "engine/RowChannels.h"
#include "engine/Sampler.h"

namespace wwd
{
/** The Beat view's Properties (beat.md "Properties"). */
namespace
{
double stepsInBar (te::MidiClip& clip) { return stepsOf (clip) / std::max (1.0e-6, lengthInBars (clip)); }
} // namespace

SamplerPlugin* BeatView::selectedSampler() const
{
    if (showsBeatTrack())
        for (auto* sampler : rowsOf (*track))
            if (sampler->getRowNote() == selectedRow (*track))
                return sampler;
    return nullptr;
}

PortalDescription BeatView::describe()
{
    PortalDescription d;
    d.key = "beat";
    const auto hasClip = [this] { return clip() != nullptr; };
    const auto action = [this] (const char* id, std::function<bool()> shown, const juce::String& name = {}) { return actionButton (actions, this, id, std::move (shown), name); };
    auto next = action ("beat.nextVariation", [this] { return clip() != nullptr && hasVariations (*clip()); });
    PortalRow::Button remove { "Remove variation", "Takes the variation you're on out of the clip; the one before it shows", [this]
    {
        change ([] (te::MidiClip& m)
        {
            const auto gone = variationOf (m);
            auto to = gone;
            do
                to = (to + maxVariations - 1) % maxVariations;
            while (! hasVariation (m, to));
            showVariation (m, to);
            removeVariation (m, gone);
        });
    }, {}, next.shown };
    PortalRow::Button roll { "New chance roll", "Rolls the dice again for steps that don't always play", [this] { rollChance(); }, {}, [this] { return clip() != nullptr && usesChance (*clip()); } };
    d.now = { describeRow(), quickBlock ("beat", { action ("beat.editInPianoRoll", hasClip, "Edit in Notes"),
                                                   action ("edit.delete", [this] { return clip() != nullptr && selectedSampler() != nullptr; }, "Clear row"), roll, next, remove }) };

    const ClipRows shared { "beat.clip", { edit, [this]
    {
        auto* c = clip();
        return c != nullptr ? juce::Array<te::Clip*> { c } : juce::Array<te::Clip*>();
    }, [] { return 1.0; }, [this] { refresh(); } } };
    auto length = rowOf (PortalRow::Kind::number, "beat.clip.length", "Length", "How long the pattern is before it repeats. Type a number of steps, or bars like \"2 bars\"; or drag it, a step at a time");
    length.min = 1.0;
    length.max = 64.0;   // a drag's travel: longer can be typed
    length.highest = (double) mostSteps;
    length.neutral = 16.0;
    length.get = [this] { auto* c = clip(); return c != nullptr ? (double) stepsOf (*c) : 0.0; };
    length.set = [this] (double steps) { if (auto* c = clip()) { setLengthInSteps (*c, juce::roundToInt (steps)); refresh(); } };
    length.dragStarted = [this] { edit.getUndoManager().beginNewTransaction(); };
    length.text = [this] (double steps)
    {
        auto* c = clip();
        const auto bars = c != nullptr ? steps / stepsInBar (*c) : 0.0;
        return juce::approximatelyEqual (bars, std::round (bars)) ? juce::String (juce::roundToInt (bars)) + (bars == 1.0 ? " bar" : " bars") : juce::String (juce::roundToInt (steps)) + " steps";
    };
    length.parse = [this] (const juce::String& typed) -> std::optional<double>
    {
        auto* c = clip();
        const auto number = typed.trim().getDoubleValue();
        if (c == nullptr || number <= 0.0)
            return std::nullopt;
        return std::round (typed.containsIgnoreCase ("bar") ? number * stepsInBar (*c) : number);
    };
    juce::StringArray sizes;
    for (const auto& size : stepSizes)
        sizes.add (size.name);
    auto stepSize = choiceRow ("beat.clip.stepSize", "Step size", "How long one step is, in this clip. Notes already there stay where they are", sizes,
                               [this]
                               {
                                   auto* c = clip();
                                   const auto at = std::find_if (stepSizes.begin(), stepSizes.end(), [&] (const StepSize& s) { return c != nullptr && s.perBeat == stepsPerBeat (*c); });
                                   return at == stepSizes.end() ? -1 : (int) (at - stepSizes.begin());
                               },
                               [this] (int i) { change ([i] (te::MidiClip& m) { setStepsPerBeat (m, stepSizes[(size_t) i].perBeat); }); });
    d.settings = { { .id = "clip", .heading = [] { return juce::String ("Clip"); },
                     .rows = { shared.name(), shared.colour(), length, stepSize, grooveRow ("beat.clip.groove", [this] { return clip(); }, actions, *this), shared.repeat() },
                     .shown = hasClip, .tip = "Saved with this clip" },
                   { .id = "view", .heading = [] { return juce::String ("View"); },
                     .rows = { settingRow (&storage, settings::beatFirstRowAtTop, "beat.view.firstRowAtTop"), settingRow (&storage, settings::beatShowNotes, "beat.view.showNotes"),
                               settingRow (&storage, settings::beatRowHeight, "beat.view.rowHeight") }, .shown = {}, .tip = "Yours, the same in every song" } };
    return d;
}

PortalBlock BeatView::describeRow()
{
    const auto row = [this] { return selectedSampler(); };
    const auto onRow = [this, row] (std::function<void (SamplerPlugin&)> edits)
    {
        if (auto* sampler = row())
        {
            edit.getUndoManager().beginNewTransaction();
            edits (*sampler);
            refresh();
        }
    };
    const auto of = [row] (te::AutomatableParameter::Ptr SamplerPlugin::* which) -> ParameterOf
    {
        return [row, which]() -> te::AutomatableParameter* { auto* sampler = row(); return sampler != nullptr ? (sampler->*which).get() : nullptr; };
    };
    const auto more = [] (PortalRow r) { r.more = true; return r; };
    using S = SamplerPlugin;

    auto sample = rowOf (PortalRow::Kind::buttons, "beat.row.sample", {}, {});
    sample.buttons = { actionButton (actions, this, "beat.replaceSample", {}) };
    auto channel = toggleRow ("beat.row.channel", "Its own channel", findAction ("beat.rowChannel")->description,
                              [this] { return actions.isTicked ("beat.rowChannel", this); }, [this] (bool) { actions.run ("beat.rowChannel", this); });
    channel.enabled = [this] { return actions.isEnabled ("beat.rowChannel", this); };
    juce::StringArray chokes { "Off" };
    for (int i = 1; i <= 8; ++i)
        chokes.add (juce::String (i));

    return { .id = "row", .heading = [row] { auto* sampler = row(); return sampler != nullptr ? rowName (*sampler) : juce::String(); },
             .rows = {
                 fieldRow ("beat.row.name", "Name", "The row's name; at first, its sound's", [row] { auto* s = row(); return s != nullptr ? s->getSampleName() : juce::String(); },
                           [onRow] (const juce::String& typed) { if (typed.trim().isNotEmpty()) onRow ([&] (S& s) { s.setSampleName (typed.trim()); }); }),
                 sample,
                 fieldRow ("beat.row.note", "Note", "The note that plays this row: a name like F#1, or a number. A row already on it swaps places with this one; steps go with their rows",
                           [row] { auto* s = row(); return s != nullptr ? pitchName (s->getRowNote()) : juce::String(); },
                           [this, onRow] (const juce::String& typed)
                           {
                               if (const auto note = parsePitch (typed))
                                   onRow ([&] (S& s) { setRowNote (s, *note); setSelectedRow (*track, *note); });
                           }),
                 toggleRow ("beat.row.mute", "Mute", "This row is silent", [row] { auto* s = row(); return s != nullptr && ! s->isEnabled(); },
                            [row] (bool on) { if (auto* s = row()) setDeviceOn (*s, ! on); }),
                 channel,
                 parameterRow ("beat.row.volume", "Volume", "How loud this sound is", of (&S::volume), 0, 60.0 / 72.0),
                 parameterRow ("beat.row.pan", "Pan", "Left to right: type -30 for left, 30 for right", of (&S::pan), 0, 0.5),
                 parameterRow ("beat.row.tune", "Tune", "Raises or lowers the pitch in semitones", of (&S::tune), 48, 0.5),
                 parameterRow ("beat.row.start", "Start", "Skips the start of the sound", of (&S::start), 0, 0.0),
                 beside (parameterRow ("beat.row.end", "End", "Where the sound stops", of (&S::end), 0, 1.0), "beat.row.start"),
                 parameterChoice ("beat.row.noteLength", "Note length", "Whole sample: a hit plays it to the end. As played: it stops when the note does", { "Whole sample", "As played" }, of (&S::noteLength)),
                 more (parameterRow ("beat.row.fineTune", "Fine tune", "A small change of pitch, in hundredths of a semitone", of (&S::fineTune), 200, 0.5)),
                 more (parameterRow ("beat.row.attack", "Attack", "How long the sound takes to fade in", of (&S::attack), 0, 0.0)),
                 more (parameterRow ("beat.row.release", "Release", "How long it fades out after the note ends, with Note length As played", of (&S::release), 0, 0.02)),
                 more (parameterChoice ("beat.row.choke", "Choke", "A hit on another row with the same number stops this one, as a closed hat stops the open one", chokes, of (&S::choke))),
                 more (parameterSwitch ("beat.row.reverse", "Reverse", "Plays the sound backwards", of (&S::reverse))),
             },
             .shown = [row] { return row() != nullptr; } };
}
} // namespace wwd
