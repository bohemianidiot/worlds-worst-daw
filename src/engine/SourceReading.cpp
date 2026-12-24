#include "SourceReading.h"

namespace wwd
{
namespace
{
/** 0 to 1, the same for the same source and step (splitmix64's finish). */
float rolled (const juce::String& id, juce::int64 step)
{
    auto z = (juce::uint64) id.hashCode64() + ((juce::uint64) step + 1) * 0x9e3779b97f4a7c15ull;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return (float) ((z ^ (z >> 31)) >> 40) / (float) (1 << 24);
}

/** `count` levels from 0 to 1, one after another. */
float stairs (float part, int count) { return (float) juce::jlimit (0, count - 1, (int) std::floor (part * (float) count)) / (float) (count - 1); }

constexpr int deepest = 16;   // sources moving sources' controls: canModulate allows no loops, a damaged song might have one
} // namespace

float SourceReading::valueAt (te::AutomatableParameter& param, const NoteMoment& at)
{
    auto known = controls.find (&param);
    if (known == controls.end())
    {
        Control c;
        for (const auto& m : modulationsOf (param))
            c.sources.emplace_back (m.source, m.amount());
        auto& curve = param.getCurve();
        c.hasLane = curve.getNumPoints() > 0 && ! curve.bypass.get();
        known = controls.emplace (&param, std::move (c)).first;
    }
    const auto& [sources, hasLane] = known->second;   // unordered_map keeps it in place as others come
    auto value = hasLane && at.lanes ? param.getCurve().getValueAt (te::TimePosition::fromSeconds (at.seconds)) : param.getCurrentExplicitValue();
    if (sources.empty() || depth >= deepest)
        return value;
    const juce::ScopedValueSetter<int> deeper (depth, depth + 1);
    auto part = param.valueRange.convertTo0to1 (param.valueRange.getRange().clipValue (value));
    for (const auto& [source, amount] : sources)
        part += levelAt (source, at) * amount;
    return param.snapToState (param.valueRange.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, part)));
}

SourceReading::Round SourceReading::roundAt (te::AutomatableParameter& speed, te::AutomatableParameter& restart, te::AutomatableParameter& rate,
                                             const NoteMoment& at, float startAt)
{
    auto rounds = 0.0;   // restarted by each note: every note is at its start
    if (juce::roundToInt (valueAt (restart, at)) != te::ModifierCommon::note)   // one that never restarts has no place in the song: read as if with it
    {
        const auto type = (te::ModifierCommon::RateType) juce::roundToInt (valueAt (speed, at));
        const auto by = (double) valueAt (rate, at);
        const auto time = te::TimePosition::fromSeconds (std::max (0.0, at.seconds));
        rounds = type == te::ModifierCommon::hertz ? time.inSeconds() * by
                                                   : edit.tempoSequence.toBeats (time).inBeats() / edit.tempoSequence.getTimeSigAt (time).numerator
                                                         * by / te::ModifierCommon::getBarFraction (type);
    }
    rounds += startAt;
    const auto whole = std::floor (rounds);
    return { (juce::int64) whole, std::min ((float) (rounds - whole), std::nextafter (1.0f, 0.0f)) };
}

/** Random's walk: each roll within `jump` of the last. */
float SourceReading::walked (const juce::String& id, juce::int64 step, float jump, bool bothWays)
{
    auto& walk = walks[id];
    if (! juce::exactlyEqual (walk.jump, jump) || walk.bothWays != bothWays)
        walk = { jump, bothWays, {} };
    const auto lowest = bothWays ? -1.0f : 0.0f, most = jump * (bothWays ? 1.0f : 0.5f);
    while ((juce::int64) walk.values.size() <= step)
    {
        const auto last = walk.values.empty() ? (bothWays ? 0.0f : 0.5f) : walk.values.back();
        const auto from = std::max (lowest, last - most), to = std::min (1.0f, last + most);
        walk.values.push_back (from + rolled (id, (juce::int64) walk.values.size()) * (to - from));
    }
    return walk.values[(size_t) step];
}

float SourceReading::levelAt (const juce::String& id, const NoteMoment& at)
{
    auto known = found.find (id);
    if (known == found.end())
        known = found.emplace (id, findSource (edit, id)).first;
    return known->second ? levelAt (known->second, at) : 0.0f;
}

float SourceReading::levelAt (const ModSource& source, const NoteMoment& at)
{
    if (source.macro != nullptr)
        return valueAt (*source.macro, at);   // 0 to 1, its whole travel
    if (valueAt (*source.modifier->enabledParam, at) < 0.5f)
        return 0.0f;
    if (auto* m = dynamic_cast<te::LFOModifier*> (source.modifier.get()))
    {
        const auto [whole, part] = roundAt (*m->rateTypeParam, *m->syncTypeParam, *m->rateParam, at, valueAt (*m->phaseParam, at));
        const auto wave = [&, w = whole, p = part]
        {
            switch ((te::LFOModifier::Wave) juce::roundToInt (valueAt (*m->waveParam, at)))
            {
                case te::LFOModifier::waveSine:        return (std::sin (p * juce::MathConstants<float>::twoPi) + 1.0f) / 2.0f;
                case te::LFOModifier::waveTriangle:    return p < 0.5f ? 2.0f * p : 2.0f - 2.0f * p;
                case te::LFOModifier::waveSawUp:       return p;
                case te::LFOModifier::waveSawDown:     return 1.0f - p;
                case te::LFOModifier::waveSquare:      return p < 0.5f ? 1.0f : 0.0f;
                case te::LFOModifier::fourStepsUp:     return stairs (p, 4);
                case te::LFOModifier::fourStepsDown:   return stairs (1.0f - p, 4);
                case te::LFOModifier::eightStepsUp:    return stairs (p, 8);
                case te::LFOModifier::eightStepsDown:  return stairs (1.0f - p, 8);
                case te::LFOModifier::random:          return rolled (source.id(), w);
                case te::LFOModifier::noise:           return juce::jmap (p, rolled (source.id(), w - 1), rolled (source.id(), w));
            }
            return 0.0f;
        }();
        const auto level = wave * valueAt (*m->depthParam, at) + valueAt (*m->offsetParam, at);   // a macro on Main: no depth, its offset is the knob
        return valueAt (*m->bipolarParam, at) >= 0.5f ? level * 2.0f - 1.0f : level;
    }
    if (auto* m = dynamic_cast<te::StepModifier*> (source.modifier.get()))
    {
        const auto steps = std::max (1, juce::roundToInt (valueAt (*m->numStepsParam, at)));
        const auto step = roundAt (*m->rateTypeParam, *m->syncTypeParam, *m->rateParam, at, 0.0f).whole;
        return m->getStep ((int) (step % steps)) * valueAt (*m->depthParam, at);
    }
    if (auto* m = dynamic_cast<te::RandomModifier*> (source.modifier.get()))
    {
        const auto [whole, part] = roundAt (*m->rateTypeParam, *m->syncTypeParam, *m->rateParam, at, 0.0f);
        const auto smooth = valueAt (*m->smoothParam, at), glide = valueAt (*m->shapeParam, at), jump = valueAt (*m->stepDepthParam, at);
        const auto bothWays = valueAt (*m->bipolarParam, at) >= 0.5f;
        const auto from = walked (source.id(), whole, jump, bothWays), to = walked (source.id(), whole + 1, jump, bothWays);
        const auto p = (1.0f - smooth) * part + smooth * te::AudioFadeCurve::SCurve::get (part);
        const auto through = p < 1.0f - glide || glide <= 0.0f ? 0.0f : (p - 1.0f) / glide + 1.0f;
        return (from + (to - from) * through) * valueAt (*m->depthParam, at);
    }
    if (auto* m = dynamic_cast<te::MIDITrackerModifier*> (source.modifier.get()))
    {
        const auto midi = (float) (juce::roundToInt (valueAt (*m->typeParam, at)) == te::MIDITrackerModifier::pitch ? at.key : at.velocity);
        if (juce::roundToInt (valueAt (*m->modeParam, at)) == te::MIDITrackerModifier::relative)
        {
            const auto spread = valueAt (*m->relativeSpreadParam, at);
            return juce::exactlyEqual (spread, 0.0f) ? 0.0f : (midi - valueAt (*m->relativeRootParam, at)) / spread;
        }
        const auto nodes = m->state.getChildWithName (te::IDs::NODES);
        for (int i = nodes.getNumChildren() - 1; --i >= 0;)
        {
            const auto low = nodes.getChild (i), high = nodes.getChild (i + 1);
            if (const auto from = (float) low[te::IDs::midi], to = (float) high[te::IDs::midi]; from <= midi && to > from)
                return juce::jmap (midi, from, to, (float) low[te::IDs::value], (float) high[te::IDs::value]);
        }
    }
    return 0.0f;
}
} // namespace wwd
