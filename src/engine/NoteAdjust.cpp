#include "NoteAdjust.h"
#include "Groove.h"

namespace wwd
{
namespace
{
constexpr double eps = 1.0e-6;              // beats
constexpr double shortestNote = 1.0 / 64.0; // beats, a 1/256: no adjustment makes a note shorter

double endOf (const Note& n)                { return n.start + n.length; }
int toVelocity (double v)                   { return juce::jlimit (1, 127, juce::roundToInt (v)); }

/** Notes' indices in time order (low to high within a chord). */
std::vector<size_t> inTimeOrder (const std::vector<Note>& notes)
{
    std::vector<size_t> order (notes.size());
    for (size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    std::stable_sort (order.begin(), order.end(), [&] (size_t a, size_t b)
    {
        return notes[a].start != notes[b].start ? notes[a].start < notes[b].start : notes[a].pitch < notes[b].pitch;
    });
    return order;
}

/** The notes as chords in time order: those starting within chordTogether of a chord's first are in it. */
std::vector<std::vector<size_t>> chordsOf (const std::vector<Note>& notes, const std::vector<size_t>& order)
{
    std::vector<std::vector<size_t>> chords;
    for (const auto i : order)
    {
        if (chords.empty() || notes[i].start - notes[chords.back().front()].start > chordTogether)
            chords.emplace_back();
        chords.back().push_back (i);
    }
    return chords;
}

/** -1 to 1, even, or a bell round 0 (`natural`), kept to one side by `ways`. Always as many draws, so one option leaves the
    others' rolls alone. */
double roll (juce::Random& random, bool natural, Ways ways)
{
    const auto a = random.nextDouble() * 2.0 - 1.0, b = random.nextDouble() * 2.0 - 1.0, c = random.nextDouble() * 2.0 - 1.0;
    const auto by = natural ? (a + b + c) / 3.0 : a;
    return ways == Ways::both ? by : ways == Ways::more ? std::abs (by) : -std::abs (by);
}

/** A seed for one note: neighbouring keys give unrelated ones (splitmix64's finish; juce::Random alone rolls alike for them). */
juce::int64 seedFor (juce::int64 seed, int key)
{
    auto z = (juce::uint64) seed + ((juce::uint64) (juce::uint32) key + 1) * 0x9e3779b97f4a7c15ull;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return (juce::int64) (z ^ (z >> 31));
}

int wrappedInto (int pitch, int lowest, int highest)
{
    while (pitch > highest)
        pitch -= 12;
    while (pitch < lowest && pitch + 12 <= highest)
        pitch += 12;
    return pitch;
}

/** Kept to a MIDI note, and to `within` when it's set: octaves away, so the note's name stays. */
int kept (int pitch, const std::optional<juce::Range<int>>& within)
{
    if (within)
        pitch = wrappedInto (pitch, within->getStart(), within->getEnd());
    return juce::jlimit (0, 127, wrappedInto (pitch, 0, 127));
}
} // namespace

//==============================================================================
double NotePlace::beats (const TimeValue& value, const Note& note) const
{
    const auto at = tempo.toTime (te::BeatPosition::fromBeats (std::max (0.0, note.start + songOffset)));
    return value.toBeats ({ gridStep, tempo.getBeatsPerSecondAt (at), note.length });
}

double NotePlace::nearestLine (double beat, double step, double swing) const
{
    if (step <= 0.0)
        return beat;
    const auto at = beat + songOffset;
    auto bar = tempo.toBarsAndBeats (tempo.toTime (te::BeatPosition::fromBeats (at)));
    const auto perBar = (double) bar.numerator;
    if (step >= perBar)   // whole bars
    {
        const auto line = snapBeat (tempo, at, step) - songOffset;
        return line >= -eps ? std::max (0.0, line) : snapBeat (tempo, songOffset, step, true) + step - songOffset;
    }
    const auto inBar = bar.beats.inBeats();
    bar.beats = {};
    const auto start = tempo.toBeats (bar).inBeats();
    const auto k = (int) std::floor (inBar / step + eps);
    auto best = start + perBar;
    for (int i = k + 1; i >= std::max (0, k - 1); --i)   // later lines first, so half way between two goes to the later
    {
        const auto line = std::min (start + perBar, start + i * step + (i % 2 != 0 ? swing * step / 3.0 : 0.0));
        if (line >= songOffset - eps && std::abs (line - at) < std::abs (best - at) - eps)
            best = line;
    }
    return std::max (0.0, best - songOffset);
}

juce::Range<double> NotePlace::piece (double beat, double step) const
{
    auto bar = tempo.toBarsAndBeats (tempo.toTime (te::BeatPosition::fromBeats (beat + songOffset)));
    const auto perBar = (double) bar.numerator;
    const auto inBar = bar.beats.inBeats();
    bar.beats = {};
    if (step > 0.0 && step < perBar)
    {
        const auto start = tempo.toBeats (bar).inBeats();
        const auto from = start + std::floor (inBar / step + eps) * step;
        return { std::max (0.0, from - songOffset), std::min (from + step, start + perBar) - songOffset };
    }
    if (perBar - inBar < eps)   // a hair before the bar line is on it
        ++bar.bars;
    const auto bars = step > 0.0 ? std::max (1, juce::roundToInt (step / perBar)) : 1;
    bar.bars = (int) std::floor ((double) bar.bars / bars) * bars;
    const auto from = tempo.toBeats (bar).inBeats();
    bar.bars += bars;
    return { std::max (0.0, from - songOffset), tempo.toBeats (bar).inBeats() - songOffset };
}

//==============================================================================
namespace
{
/** Quantize's grid at a note, in beats: the tab's own or the one in use, cut by the tuplet. */
double stepAt (const NotePlace& place, const QuantizeOptions& o, double beat)
{
    auto step = place.gridStep;
    if (auto grid = o.grid)
    {
        grid->snap = true;
        step = gridBeats (*grid, place.tempo, place.tempo.toTime (te::BeatPosition::fromBeats (std::max (0.0, beat + place.songOffset))), 0.0, 0);
    }
    return step / std::max (1, o.tuplet);
}

/** `beat` (a start or an end of `note`) moved toward its line by `amount`; nothing when Catch range or Leave alone says
    it stays. */
std::optional<double> towardLine (double beat, const Note& note, const NotePlace& place, const QuantizeOptions& o, double amount)
{
    const auto line = place.nearestLine (beat, stepAt (place, o, beat), o.swing);
    const auto away = std::abs (line - beat);
    const auto within = place.beats (o.catchRange, note), leave = place.beats (o.leaveAlone, note);
    if ((within > 0.0 && away > within + eps) || (leave > 0.0 && away <= leave + eps))
        return std::nullopt;
    return beat + (line - beat) * amount;
}

/** An end toward the grid; a moved one leaves the note a step long at least. */
void moveEnd (Note& n, const NotePlace& place, const QuantizeOptions& o, double amount)
{
    if (amount > 0.0)
        if (const auto to = towardLine (endOf (n), n, place, o, amount); to && std::abs (*to - endOf (n)) > eps)
            n.length = std::max (stepAt (place, o, endOf (n)), *to - n.start);
}
} // namespace

std::vector<Note> quantized (const std::vector<Note>& notes, const NotePlace& place, const Each<QuantizeOptions>& options)
{
    auto out = notes;
    for (size_t i = 0; i < out.size(); ++i)
    {
        auto& n = out[i];
        const auto& o = options[i];
        const auto end = endOf (n);
        if (const auto to = o.starts > 0.0 ? towardLine (n.start, n, place, o, o.starts) : std::nullopt)
        {
            n.start = std::max (0.0, *to);
            if (! o.keepLengths)
                n.length = std::max (shortestNote, end - n.start);
        }
        moveEnd (n, place, o, o.ends);
    }
    return out;
}

std::vector<Note> humanized (const std::vector<Note>& notes, const NotePlace& place, const Each<HumanizeOptions>& options, juce::int64 seed, const std::vector<int>& keys)
{
    auto out = notes;
    for (const auto& chord : chordsOf (notes, inTimeOrder (notes)))
    {
        auto together = 0.0;
        for (const auto i : chord)
        {
            auto& n = out[i];
            const auto& o = options[i];
            juce::Random random (seedFor (seed, i < keys.size() ? keys[i] : (int) i));
            const auto timing = roll (random, o.natural, o.timingWays), velocity = roll (random, o.natural, o.velocityWays), length = roll (random, o.natural, o.lengthWays);
            if (i == chord.front())
                together = timing;
            const auto onBeat = std::abs (place.nearestLine (n.start, 1.0) - n.start) <= onTheLine;
            if (! (o.leaveOnBeat && onBeat))
                n.start = std::max (0.0, n.start + (o.keepChords ? together : timing) * place.beats (o.timing, notes[i]));
            n.velocity = toVelocity (n.velocity + velocity * o.velocity);
            if (o.length.amount > 0.0)
                n.length = std::max (shortestNote, n.length + length * place.beats (o.length, notes[i]));
        }
    }
    return out;
}

//==============================================================================
std::vector<Note> withVelocities (const std::vector<Note>& notes, const NotePlace& place, const Each<VelocityOptions>& options)
{
    if (notes.empty())
        return notes;
    const auto curved = [&o = options[0]] (double x)
    {
        switch (o.curve)
        {
            case VelocityOptions::Curve::easeIn:   return x * x;
            case VelocityOptions::Curve::easeOut:  return 1.0 - (1.0 - x) * (1.0 - x);
            case VelocityOptions::Curve::s:        return x * x * (3.0 - 2.0 * x);
            case VelocityOptions::Curve::straight: break;
        }
        return x;
    };
    const auto [first, last] = std::minmax_element (notes.begin(), notes.end(), [] (auto& a, auto& b) { return a.start < b.start; });
    std::vector<double> v;
    auto average = 0.0;
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const auto& n = notes[i];
        const auto& o = options[i];
        auto to = (double) o.setAll.value_or (n.velocity);
        if (o.ramp != VelocityOptions::Ramp::off)
        {
            const auto through = last->start - first->start > eps ? (n.start - first->start) / (last->start - first->start) : 0.0;
            const auto ramped = o.from + curved (through) * (o.to - o.from);
            to = o.ramp == VelocityOptions::Ramp::values ? ramped : to + ramped;
        }
        v.push_back (to);
        average += to / (double) notes.size();
    }
    auto out = notes;
    for (size_t i = 0; i < out.size(); ++i)
    {
        auto& n = out[i];
        const auto& o = options[i];
        auto to = average + (v[i] - average) * (100 - o.uniformity) / 100.0 + o.add;
        if (auto grid = o.accentEvery)
        {
            const auto step = gridBeats (*grid, place.tempo, place.tempo.toTime (te::BeatPosition::fromBeats (std::max (0.0, n.start + place.songOffset))), 0.0, 0);
            if (std::abs (place.nearestLine (n.start, step) - n.start) <= std::min (onTheLine, step / 4.0))
                to += o.accentBy;
        }
        n.velocity = juce::jlimit (std::min (o.lowest, o.highest), std::max (o.lowest, o.highest), toVelocity (to));
    }
    return out;
}

std::vector<Note> withLengths (const std::vector<Note>& notes, const NotePlace& place, const Each<LengthOptions>& options)
{
    std::vector<double> starts;
    for (const auto& n : notes)
        starts.push_back (n.start);
    std::sort (starts.begin(), starts.end());
    const auto legatoOf = [] (const LengthOptions& o) { return o.legato > 0.0 || juce::exactlyEqual (o.gap.amount, 0.0) ? o.legato : 1.0; };   // the gap alone: fully legato with it
    auto out = notes;
    for (size_t i = 0; i < out.size(); ++i)
    {
        auto& n = out[i];
        const auto& o = options[i];
        const auto legato = legatoOf (o);
        const auto& was = notes[i];   // lengths in milliseconds are measured at the note as it was
        if (o.setAll)
            n.length = place.beats (*o.setAll, was);
        n.length *= o.scale;
        if (const auto next = std::upper_bound (starts.begin(), starts.end(), n.start + eps); legato > 0.0 && next != starts.end())
            n.length += legato * (*next - n.start + place.beats (o.gap, was) - n.length);
        if (const auto most = place.beats (o.longest, was); most > 0.0)
            n.length = std::min (n.length, most);
        n.length = std::max ({ n.length, place.beats (o.shortest, was), std::min (shortestNote, was.length) });
    }
    if (const auto overlaps = options[0].overlaps; overlaps != LengthOptions::Overlaps::leave)
        out = removeOverlaps (out, overlaps == LengthOptions::Overlaps::anyPitch);
    for (size_t i = 0; i < out.size(); ++i)
        moveEnd (out[i], place, {}, options[i].endsToGrid);
    return out;
}

//==============================================================================
std::vector<Note> transposed (const std::vector<Note>& notes, const Each<TransposeOptions>& options)
{
    auto out = notes;
    for (size_t i = 0; i < out.size(); ++i)
    {
        auto& n = out[i];
        const auto& o = options[i];
        const auto hasScale = juce::isPositiveAndBelow (o.scale.scale, (int) scales().size());
        auto pitch = n.pitch;
        if (o.scaleSteps && hasScale)
        {
            const auto way = o.steps < 0 ? -1 : 1;
            for (int k = 0; k < std::abs (o.steps); ++k)   // from a note outside the scale, the first step is to the scale's next
                for (pitch += way; ! inScale (pitch, o.scale.root, o.scale.scale);)
                    pitch += way;
        }
        else
            pitch += o.steps;
        pitch = kept (pitch + 12 * o.octaves, {});
        if (o.outside != TransposeOptions::Outside::leave)
            pitch = fitToScale (pitch, o.scale.root, o.scale.scale,
                                o.outside == TransposeOptions::Outside::up ? 1 : o.outside == TransposeOptions::Outside::down ? -1 : 0);
        n.pitch = kept (pitch, o.within);
    }
    return out;
}

std::vector<Note> reversed (const std::vector<Note>& notes, const NotePlace& place, const ReverseOptions& o)
{
    using What = ReverseOptions::What;
    using Within = ReverseOptions::Within;
    if (notes.empty())
        return notes;
    auto whole = juce::Range<double>::withStartAndLength (notes.front().start, 0.0);
    for (const auto& n : notes)
        whole = whole.getUnionWith (juce::Range<double> (n.start, endOf (n)));

    // The notes in time order, piece by piece.
    const auto order = inTimeOrder (notes);
    auto out = notes;
    for (size_t from = 0; from < order.size();)
    {
        const auto& first = notes[order[from]];
        const auto piece = o.within == Within::selection ? whole
                         : place.piece (first.start, o.within == Within::bar ? 0.0 : o.within == Within::beat ? 1.0 : std::max (shortestNote, place.beats (o.each, first)));
        auto to = from + 1;
        while (to < order.size() && (o.within == Within::selection || notes[order[to]].start < piece.getEnd() - eps))
            ++to;
        const std::vector<size_t> some (order.begin() + (std::ptrdiff_t) from, order.begin() + (std::ptrdiff_t) to);
        from = to;

        if (o.what != What::timingAndPitch)   // the notes stay; one thing about them runs backwards
        {
            for (size_t i = 0; i < some.size(); ++i)
            {
                auto& n = out[some[i]];
                const auto& other = notes[some[some.size() - 1 - i]];
                if (o.what == What::pitches)          n.pitch = other.pitch;
                else if (o.what == What::velocities)  n.velocity = other.velocity;
                else                                  n.length = other.length;
            }
        }
        else if (o.keepStarts)   // chord by chord, the last where the first began
        {
            const auto chords = chordsOf (notes, some);
            for (size_t i = 0; i < chords.size(); ++i)
            {
                const auto by = notes[chords[chords.size() - 1 - i].front()].start - notes[chords[i].front()].start;
                for (const auto k : chords[i])
                    out[k].start = notes[k].start + by;
            }
        }
        else
            for (const auto k : some)
                out[k].start = std::max (piece.getStart(), piece.getStart() + piece.getEnd() - endOf (notes[k]));
    }
    return out;
}

std::vector<Note> mirrored (const std::vector<Note>& notes, const MirrorOptions& o)
{
    using Around = MirrorOptions::Around;
    if (notes.empty())
        return notes;
    const auto [low, high] = std::minmax_element (notes.begin(), notes.end(), [] (auto& a, auto& b) { return a.pitch < b.pitch; });

    // Twice the axis (the middle can be between two notes), in semitones or in the scale's notes.
    const auto inSteps = o.scaleSteps && juce::isPositiveAndBelow (o.scale.scale, (int) scales().size());
    std::vector<int> ladder;   // the scale's notes, past MIDI's at both ends (what lands there comes back by octaves)
    if (inSteps)
        for (int p = -132; p < 264; ++p)
            if (inScale (p, o.scale.root, o.scale.scale))
                ladder.push_back (p);
    const auto toStep = [&] (int pitch)
    {
        return inSteps ? (int) (std::lower_bound (ladder.begin(), ladder.end(), fitToScale (pitch, o.scale.root, o.scale.scale)) - ladder.begin()) : pitch;
    };
    auto around = o.note;
    if (o.around == Around::highest)
        around = high->pitch;
    else if (o.around == Around::lowest)
        around = low->pitch;
    else if (o.around == Around::root)   // the root nearest the notes' middle
    {
        const auto middle = (low->pitch + high->pitch) / 2.0;
        around = o.scale.root + 12 * juce::roundToInt ((middle - o.scale.root) / 12.0);
    }
    const auto twice = o.around == Around::middle ? toStep (low->pitch) + toStep (high->pitch) : 2 * toStep (juce::jlimit (0, 127, around));

    auto average = 0.0;
    for (const auto& n : notes)
        average += (double) n.velocity / (double) notes.size();
    auto out = notes;
    for (auto& n : out)
    {
        const auto to = twice - toStep (n.pitch);
        n.pitch = kept (inSteps ? ladder[(size_t) juce::jlimit (0, (int) ladder.size() - 1, to)] : to, o.within);
        if (o.velocity)
            n.velocity = toVelocity (2.0 * average - n.velocity);
    }
    return out;
}

void quantizeClips (te::Edit& edit, const juce::Array<te::Clip*>& clips, QuantizeOptions options)
{
    options.starts = notesSettingsOf (edit).quantizeAmount;
    options.ends = 0.0;
    edit.getUndoManager().beginNewTransaction();
    for (auto* c : clips)
        if (auto* midi = dynamic_cast<te::MidiClip*> (c))
        {
            ClipNotes source (*midi);
            const NotePlace place { edit.tempoSequence, source.songOffset(), quantizeBeats (edit, midi->getPosition().getStart()) };
            source.change (quantized (source.notes(), place, options));
            if (options.takesGrooveOff() && ! source.notes().empty())
                setGroove (*midi, {});
        }
}
} // namespace wwd
