#include "NoteAdjustments.h"
#include "GrooveButton.h"
#include "PortalIcons.h"
#include "PortalRows.h"

// The adjustment tabs' controls and what each tab does with them (properties-portal.md "The tabs"). Ranges and starting
// values are DRAFT. The previews, saving and undo are NoteAdjustments.cpp's.

namespace wwd
{
namespace
{
const juce::String prefix = "notes.adjust.";
using Values = std::map<juce::String, double>;

juce::String plainText (double v)     { return juce::String (juce::roundToInt (v)); }
juce::String signedText (double v)    { return (v > 0.0 ? "+" : "") + plainText (v); }
juce::String eitherText (double v)    { return juce::String::fromUTF8 ("\xc2\xb1") + plainText (v); }
juce::String eitherSide (TimeValue v) { return juce::String::fromUTF8 ("\xc2\xb1") + v.number(); }
juce::String percentText (double v)   { return plainText (v) + "%"; }

double valueOf (const Values& values, const juce::String& name, double otherwise = 0.0)
{
    const auto it = values.find (prefix + name);
    return it != values.end() ? it->second : otherwise;
}

TimeValue timeOf (const Values& values, const juce::String& name)
{
    return { valueOf (values, name), (TimeUnit) juce::jlimit (0, 3, juce::roundToInt (valueOf (values, name + ".unit"))) };
}

/** The grids a chooser lists between its first choice (no grid of its own) and Custom. Presets keep the index: add at the
    end only. */
using GridList = std::vector<const char*>;
const GridList quantizeGrids { "bar", "1/2", "1/4", "1/4t", "1/8", "1/8t", "1/16", "1/16t", "1/32", "1/32t", "1/64" };
const GridList accentGrids { "1 per beat", "1/8", "1/16" };

/** What a grid chooser named `name` has, with its typed division under `<name>.division`. */
std::optional<Grid> gridChosen (const Values& values, const juce::String& name, const GridList& list)
{
    const auto i = juce::roundToInt (valueOf (values, name));
    if (i <= 0)
        return std::nullopt;
    if (i <= (int) list.size())
        return parseGrid (list[(size_t) i - 1]);
    Grid g;
    g.value = Grid::Value::custom;
    g.custom = { (Grid::Division::Per) juce::jlimit (0, 2, juce::roundToInt (valueOf (values, name + ".division.unit"))), valueOf (values, name + ".division", 0.8) };
    return g;
}

/** A typed grid as a division (one of the list's by its length). */
std::optional<Grid::Division> divisionOf (const juce::String& typed)
{
    const auto g = parseGrid (typed);
    if (! g)
        return std::nullopt;
    if (g->value == Grid::Value::custom)
        return g->custom;
    if (g->value == Grid::Value::bar)
        return Grid::Division { Grid::Division::Per::bar, 1.0 };
    const auto beats = parseNoteValue (gridName (*g));   // none: Auto
    return beats ? std::optional<Grid::Division> (Grid::Division { Grid::Division::Per::noteValue, *beats }) : std::nullopt;
}

QuantizeOptions quantizeFrom (const Values& v)
{
    QuantizeOptions o;
    o.starts = valueOf (v, "quantize.starts") / 100.0;
    o.ends = valueOf (v, "quantize.ends") / 100.0;
    o.grid = gridChosen (v, "quantize.grid", quantizeGrids);
    o.tuplet = juce::jlimit (1, 64, juce::roundToInt (valueOf (v, "quantize.tuplet", 1.0)));
    o.keepLengths = valueOf (v, "quantize.keepLengths", 1.0) > 0.5;
    o.swing = valueOf (v, "quantize.swing") / 100.0;
    o.catchRange = timeOf (v, "quantize.catch");
    o.leaveAlone = timeOf (v, "quantize.leave");
    o.random = timeOf (v, "quantize.random");
    o.grooveOnTop = valueOf (v, "quantize.grooveOnTop", 1.0) > 0.5;
    return o;
}

juce::StringArray rootNames()
{
    juce::StringArray names;
    for (int key = 0; key < 12; ++key)
        names.add (juce::MidiMessage::getMidiNoteName (key, true, false, 4));
    return names;
}
} // namespace

//======================================================================================================================
/** Adds controls to a tab. Each names its value, says where it starts, and whether it's an amount (changes the notes, back
    to neutral after Apply) or an option (says how; stays). A row returned is good until the next is added. */
class NoteAdjustments::Builder
{
public:
    enum Role { amount, option };

    Builder (NoteAdjustments& o, const juce::String& id, const juce::String& name) : owner (o), tab (id)
    {
        owner.adjustments.push_back ({ id, name, {}, {}, {}, nullptr });
    }

    Adjustment& get() { return owner.adjustments.back(); }
    void op (std::function<std::vector<Note> (const std::vector<Note>&)> f) { get().op = std::move (f); }
    PortalRow& add (PortalRow row) { get().rows.push_back (std::move (row)); return get().rows.back(); }

    juce::String declare (Role role, const juce::String& name, double start)
    {
        const auto id = prefix + tab + "." + name;
        (role == amount ? get().amounts : get().options).add (id);
        owner.defaults[id] = owner.values[id] = start;
        return id;
    }

    PortalRow& slider (Role role, const juce::String& name, const juce::String& label, const juce::String& tip, double min, double max, double start,
                       std::function<juce::String (double)> text)
    {
        auto row = valueRow (PortalRow::Kind::slider, role, name, label, tip, start);
        row.min = min;
        row.max = max;
        row.neutral = start;
        row.text = std::move (text);
        return add (std::move (row));
    }
    PortalRow& percent (Role role, const juce::String& name, const juce::String& label, const juce::String& tip, double min, double max, double start = 0.0)
    {
        return slider (role, name, label, tip, min, max, start, percentText);
    }
    PortalRow& toggle (Role role, const juce::String& name, const juce::String& label, const juce::String& tip, bool start)
    {
        return add (valueRow (PortalRow::Kind::toggle, role, name, label, tip, start ? 1.0 : 0.0));
    }
    PortalRow& choice (Role role, const juce::String& name, const juce::String& label, const juce::String& tip, std::function<juce::StringArray()> items)
    {
        auto row = valueRow (PortalRow::Kind::choice, role, name, label, tip, 0.0);
        row.options = std::move (items);
        return add (std::move (row));
    }
    PortalRow& choice (Role role, const juce::String& name, const juce::String& label, const juce::String& tip, const juce::StringArray& items)
    {
        return choice (role, name, label, tip, std::function<juce::StringArray()> ([items] { return items; }));
    }
    /** The last row added, drawn as icons. */
    /** The last chooser as icons, with what each one does. */
    PortalRow& asIcons (std::function<Icon (int)> icon, juce::StringArray tips)
    {
        auto& row = get().rows.back();
        row.kind = PortalRow::Kind::icons;
        row.icon = std::move (icon);
        row.iconTips = std::move (tips);
        return row;
    }
    PortalRow& pitch (const juce::String& name, const juce::String& label, const juce::String& tip, int start)
    {
        const auto id = declare (option, name, start);
        return add (pitchRow (id, label, tip, start, [get = reads (id)] { return juce::roundToInt (get()); }, [set = writes (id)] (int v) { set (v); }));
    }
    PortalRow& time (Role role, const juce::String& name, const juce::String& label, const juce::String& tip, TimeValue start, std::vector<TimeTravel> travels,
                     const juce::String& zero = {}, std::function<juce::String (TimeValue)> format = {})
    {
        const auto id = declare (role, name, start.amount);
        const auto unit = declare (option, name + ".unit", (double) start.unit);
        return add (timeRow (id, label, tip, [&o = owner, full = tab + "." + name] { return timeOf (o.values, full); },
                             [&o = owner, t = tab, id, unit] (TimeValue v) { o.set (t, { { id, v.amount }, { unit, (double) v.unit } }); },
                             std::move (travels), [&o = owner] { return o.scaleHere(); }, zero, std::move (format)));
    }
    /** A grid: `first` (none of its own), the `list` as `names`, and Custom, with its typed division under it. */
    void grid (Role role, const juce::String& name, const juce::String& label, const juce::String& tip, const juce::String& first, const GridList& list, juce::StringArray names)
    {
        names.insert (0, first);
        names.add ("Custom");
        const auto custom = (int) list.size() + 1;
        const auto id = choice (role, name, label, tip, names).id;
        const auto division = declare (option, name + ".division", 0.8);
        const auto per = declare (option, name + ".division.unit", (double) Grid::Division::Per::noteValue);
        add (when (fieldRow (division, "Division", "Any division: a note value like 1/5 or 1/7 (five or seven to a bar of 4/4), 3 per beat, 5 per bar",
                             [&o = owner, full = tab + "." + name, &list] { const auto g = gridChosen (o.values, full, list); return g ? gridName (*g) : juce::String(); },
                             [&o = owner, t = tab, division, per] (const juce::String& typed)
                             {
                                 if (const auto d = divisionOf (typed))
                                     o.set (t, { { division, d->amount }, { per, (double) d->per } });
                             }),
                   [get = reads (id), custom] { return juce::roundToInt (get()) == custom; }));
    }
    /** *Keep within*, with its lowest and highest note. */
    void within (Role role)
    {
        const auto id = toggle (role, "keepWithin", "Keep within", "A note that would land past these two moves by octaves to fit between them", false).id;
        const auto shown = [get = reads (id)] { return get() > 0.5; };
        under (pitch ("lowest", "Lowest", "The lowest note allowed", 36), shown);      // C2
        under (pitch ("highest", "Highest", "The highest note allowed", 84), shown);   // C6
        pair ("lowest", "highest");
    }

    /** The named rows go under the block's *More*. */
    void more (std::initializer_list<const char*> names) { for (const auto* name : names) named (name).more = true; }
    /** The named rows are numbers: fields without a slider's track. */
    void numbers (std::initializer_list<const char*> names) { for (const auto* name : names) named (name).kind = PortalRow::Kind::number; }
    /** The second row shares the first one's line. */
    void pair (const char* first, const char* second) { named (second).pairWith = named (first).id; }

    /** Makes a row the one above's option: shown while `shown` holds, and indented. */
    static void under (PortalRow& row, std::function<bool()> shown, int indent = 1) { row = when (std::move (row), std::move (shown), indent); }

private:
    NoteAdjustments& owner;
    const juce::String tab;

    PortalRow& named (const char* name)
    {
        for (auto& row : get().rows)
            if (row.id == prefix + tab + "." + name)
                return row;
        jassertfalse;
        return get().rows.back();
    }

    PortalRow valueRow (PortalRow::Kind kind, Role role, const juce::String& name, const juce::String& label, const juce::String& tip, double start)
    {
        auto row = rowOf (kind, declare (role, name, start), label, tip);
        row.get = reads (row.id);
        row.set = writes (row.id);
        return row;
    }
    std::function<double()> reads (const juce::String& id)       { return [&o = owner, id] { return o.values.at (id); }; }
    std::function<void (double)> writes (const juce::String& id) { return [&o = owner, t = tab, id] (double v) { o.set (t, { { id, v } }); }; }
};

//======================================================================================================================
void NoteAdjustments::describe()   // in their first order
{
    describeQuantize();
    describeVelocity();
    describeGroove();
    describeHumanize();
    describeLength();
    describeTranspose();
    describeReverse();
    describeMirror();
}

void NoteAdjustments::describeGroove()
{
    Builder b (*this, "groove", "Groove");
    auto picker = rowOf (PortalRow::Kind::custom, prefix + "groove.template", "Template", "The clip's groove: swing, or a feel taken from another clip");
    picker.make = [this]
    {
        auto button = std::make_unique<GrooveButton> (host.clip, actions, scope);
        button->listsAmounts = false;
        button->dropDown = true;
        return std::unique_ptr<juce::Component> (std::move (button));
    };
    picker.update = [] (juce::Component& c) { static_cast<GrooveButton&> (c).refresh(); };
    picker.beside = true;
    b.add (std::move (picker));
    b.percent (Builder::amount, "amount", "Amount", "How much of the groove's timing plays", 0.0, 100.0);
    b.percent (Builder::amount, "velocity", "Velocity", "How much of the groove's loud and soft plays; below 0, the other way round", -100.0, 100.0);
    b.time (Builder::amount, "random", "Random", "A little random timing on every play, up to this much early or late", { 0.0 },
            { { TimeUnit::noteValue, 0.0, 0.125 }, { TimeUnit::milliseconds, 0.0, 60.0 } }, "Off", eitherSide);
    b.choice (Builder::amount, "base", "Base", "The grid the template's steps sit on: Swing 16ths on 1/8 swings the 8ths", juce::StringArray { "The template's", "1/8", "1/16", "1/8T", "1/16T" });
    for (auto& row : b.get().rows)
        if (row.kind != PortalRow::Kind::custom)
        {
            row.dragStarted = [this] { edit.getUndoManager().beginNewTransaction(); };
            row.enabled = [this] { auto* clip = host.clip(); return clip != nullptr && ! grooveOf (*clip).isOff(); };
        }
    b.choice (Builder::option, "take", "Take", "What From this clip takes as a new groove", juce::StringArray { "Timing and velocity", "Timing only", "Velocity only" });
    b.numbers ({ "random" });
    b.more ({ "random", "base", "take" });
}

void NoteAdjustments::describeQuantize()
{
    Builder b (*this, "quantize", "Quantize");
    juce::StringArray names;
    for (const auto* g : quantizeGrids)
        names.add (gridName (*parseGrid (g)));
    b.grid (Builder::option, "grid", "Grid", "What the notes go to: the song's grid, or one of this tab's own. The Q key uses this and the rows below too", "The song's", quantizeGrids, names);
    b.slider (Builder::option, "tuplet", "Tuplet", "Cuts each step of the grid into this many: 3, 5, 7, or any number you type", 1.0, 9.0, 1.0,
              [] (double v) { return v < 1.5 ? juce::String ("Off") : plainText (v); }).highest = 64.0;
    b.percent (Builder::option, "swing", "Swing", "Every second line of the grid is late: at 100% the triplet", 0.0, 100.0);
    b.percent (Builder::amount, "starts", "Starts", "How far each note's start moves to the grid", 0.0, 100.0);
    b.percent (Builder::amount, "ends", "Ends", "How far each note's end moves to the grid", 0.0, 100.0);
    b.toggle (Builder::option, "keepLengths", "Keep lengths", "Each note's end moves with its start; off, ends stay where they are and the notes stretch", true);
    b.time (Builder::option, "catch", "Catch range", "Only notes this close to a line move", { 0.0 },
            { { TimeUnit::noteValue, 0.0, 0.5 }, { TimeUnit::milliseconds, 0.0, 200.0 } }, "All");
    b.time (Builder::option, "leave", "Leave alone within", "Notes already this close to a line stay as played", { 0.0 },
            { { TimeUnit::noteValue, 0.0, 0.25 }, { TimeUnit::milliseconds, 0.0, 100.0 } }, "Off");
    b.time (Builder::option, "random", "Random", "Each note lands up to this much off its line, so it isn't machine-tight", { 0.0 },
            { { TimeUnit::noteValue, 0.0, 0.125 }, { TimeUnit::milliseconds, 0.0, 50.0 } }, "Off", eitherSide);
    b.toggle (Builder::option, "grooveOnTop", "Groove on top", "The clip's groove still plays over the result; off, quantizing takes the clip's groove off, so it plays exactly on the grid", true);
    b.numbers ({ "tuplet", "swing", "catch", "leave", "random" });
    b.pair ("tuplet", "swing");
    b.more ({ "catch", "leave", "random", "grooveOnTop" });
    b.op ([this] (const std::vector<Note>& some)
    {
        return quantized (some, host.place(), quantizeOptions(), seed);
    });
}

void NoteAdjustments::describeHumanize()
{
    Builder b (*this, "humanize", "Humanize");
    b.time (Builder::amount, "timing", "Timing", "How far each note may move early or late, at random", { 0.0 },
            { { TimeUnit::noteValue, 0.0, 0.5 }, { TimeUnit::milliseconds, 0.0, 100.0 } }, "Off", eitherSide);
    b.slider (Builder::amount, "velocity", "Velocity", "How much louder or softer each note may get, at random", 0.0, 64.0, 0.0, eitherText).highest = 127.0;
    b.time (Builder::amount, "length", "Length", "How much longer or shorter each note may get, at random", { 0.0, TimeUnit::percentOfNote },
            { { TimeUnit::percentOfNote, 0.0, 100.0 }, { TimeUnit::noteValue, 0.0, 0.5 }, { TimeUnit::milliseconds, 0.0, 200.0 } }, "Off", eitherSide);
    b.choice (Builder::option, "spread", "Spread", "Even: any amount as likely as another. Natural: most notes move a little and a few a lot, as a player's do", juce::StringArray { "Even", "Natural" });
    b.asIcons (portalIcons::spread, { "Any amount is as likely as another", "Most notes move a little and a few a lot, as a player's do" });
    b.slider (Builder::option, "lean", "Lean", "Which way the timing leans: early pushes, late drags", -100.0, 100.0, 0.0,
              [] (double v) { return std::abs (v) < 0.5 ? juce::String ("Neither") : percentText (std::abs (v)) + (v < 0.0 ? " early" : " late"); });
    b.toggle (Builder::option, "chords", "Keep chords together", "Notes starting together move together", true);
    b.toggle (Builder::option, "leaveOnBeat", "Leave on-beat notes", "Notes on a beat keep their timing; the ones between loosen", false);
    b.more ({ "spread", "lean", "chords", "leaveOnBeat" });
    PortalRow again;
    again.kind = PortalRow::Kind::buttons;
    again.footer = true;
    again.buttons.push_back ({ "New roll", "Rolls the random amounts again", [this]
    {
        seed = juce::Random::getSystemRandom().nextInt64();
        moved (*find ("humanize"));
    }, [this] { return previewing && active == "humanize"; } });
    b.add (std::move (again));
    b.op ([this] (const std::vector<Note>& some)
    {
        auto o = humanizeOptions();
        o.timing = time ("humanize.timing");
        o.velocity = whole ("humanize.velocity");
        o.length = time ("humanize.length");
        return humanized (some, host.place(), o, seed);
    });
}

void NoteAdjustments::describeVelocity()
{
    Builder b (*this, "velocity", "Velocity");
    b.slider (Builder::amount, "add", "Add", "Every note louder or softer by this much", -127.0, 127.0, 0.0, signedText);
    b.percent (Builder::amount, "uniformity", "Uniformity", "Toward the average: 0% leaves them, 100% makes them all the average, below 0 spreads them apart", -100.0, 100.0);
    b.toggle (Builder::amount, "setAll", "Set all to", "Every note the same velocity, before the rest of this tab", false);
    Builder::under (b.slider (Builder::option, "all", "Velocity", "Every note's velocity", 1.0, 127.0, 100.0, plainText), [this] { return on ("velocity.setAll"); });
    b.slider (Builder::amount, "random", "Random", "How much louder or softer each note may get, at random", 0.0, 64.0, 0.0, eitherText).highest = 127.0;

    b.choice (Builder::amount, "ramp", "Ramp", "A crescendo or a fade across the notes, first to last: to velocities you set, or louder and softer by amounts", juce::StringArray { "Off", "Set velocities", "By amounts" });
    const auto ramp = [this] (int mode) { return [this, mode] { return whole ("velocity.ramp") == mode; }; };
    Builder::under (b.slider (Builder::option, "from", "From", "The first note's velocity", 1.0, 127.0, 40.0, plainText), ramp (1));
    Builder::under (b.slider (Builder::option, "to", "To", "The last note's velocity", 1.0, 127.0, 100.0, plainText), ramp (1));
    Builder::under (b.slider (Builder::option, "fromBy", "From", "How much is added to the first note", -127.0, 127.0, 0.0, signedText), ramp (2));
    Builder::under (b.slider (Builder::option, "toBy", "To", "How much is added to the last note", -127.0, 127.0, 30.0, signedText), ramp (2));
    Builder::under (b.choice (Builder::option, "curve", "Curve", "How the ramp gets there: evenly, slow at first, slow at the end, or slow at both", juce::StringArray { "Straight", "Ease in", "Ease out", "S" }),
                    [this] { return on ("velocity.ramp"); });
    b.asIcons (portalIcons::curve, { "The ramp climbs evenly", "Slow at first, then faster", "Fast at first, then slower", "Slow at both ends" });

    b.grid (Builder::amount, "accent", "Accent", "The notes on these steps get louder or softer", "Off", accentGrids, { "Every beat", "Every 1/8", "Every 1/16" });
    auto& by = b.slider (Builder::option, "accentBy", "By", "How much louder or softer the accented notes are", -64.0, 64.0, 20.0, signedText);
    by.lowest = -127.0;
    by.highest = 127.0;
    Builder::under (by, [this] { return on ("velocity.accent"); });
    b.slider (Builder::amount, "lowest", "Softest", "The softest a note can end up, after everything else in this tab", 1.0, 127.0, 1.0, plainText);
    b.slider (Builder::amount, "highest", "Loudest", "The loudest a note can end up, after everything else in this tab", 1.0, 127.0, 127.0, plainText);
    b.numbers ({ "all", "from", "to", "fromBy", "toBy", "accentBy", "lowest", "highest" });
    b.pair ("setAll", "all");
    b.pair ("from", "to");
    b.pair ("fromBy", "toBy");
    b.pair ("lowest", "highest");
    b.op ([this] (const std::vector<Note>& some)
    {
        VelocityOptions o;
        o.add = whole ("velocity.add");
        o.uniformity = whole ("velocity.uniformity");
        if (on ("velocity.setAll"))
            o.setAll = whole ("velocity.all");
        o.random = whole ("velocity.random");
        o.ramp = (VelocityOptions::Ramp) juce::jlimit (0, 2, whole ("velocity.ramp"));
        const auto byAmounts = o.ramp == VelocityOptions::Ramp::amounts;
        o.from = whole (byAmounts ? "velocity.fromBy" : "velocity.from");
        o.to = whole (byAmounts ? "velocity.toBy" : "velocity.to");
        o.curve = (VelocityOptions::Curve) juce::jlimit (0, 3, whole ("velocity.curve"));
        o.accentEvery = gridChosen (values, "velocity.accent", accentGrids);
        o.accentBy = whole ("velocity.accentBy");
        o.lowest = whole ("velocity.lowest");
        o.highest = whole ("velocity.highest");
        return withVelocities (some, host.place(), o, seed);
    });
}

void NoteAdjustments::describeLength()
{
    Builder b (*this, "length", "Length");
    b.percent (Builder::amount, "legato", "Legato", "How far each note reaches toward the next", 0.0, 100.0);
    b.time (Builder::amount, "gap", "Gap or overlap", "Legato stops this short of the next note (a gap, below 0), or runs this far into it (an overlap, above 0); by itself, fully legato with it", { 0.0 },
            { { TimeUnit::noteValue, -0.25, 0.25 }, { TimeUnit::milliseconds, -100.0, 100.0 } }, "None",
            [] (TimeValue v) { return (v.amount < 0.0 ? "-" : "+") + TimeValue { std::abs (v.amount), v.unit }.number(); });
    auto& scale = b.percent (Builder::amount, "scale", "Scale", "Every note's length times this: clipped short below 100%, held above", 10.0, 400.0, 100.0);
    scale.lowest = 1.0;
    scale.highest = 6400.0;
    b.toggle (Builder::amount, "setAll", "Set all to", "Every note the same length, before the rest of this tab", false);
    Builder::under (b.time (Builder::option, "all", "Length", "Every note's length", { 1.0, TimeUnit::gridSteps },
                            { { TimeUnit::gridSteps, 0.25, 8.0 }, { TimeUnit::noteValue, 1.0 / 16.0, 4.0 }, { TimeUnit::milliseconds, 5.0, 2000.0 } }),
                    [this] { return on ("length.setAll"); });
    const std::vector<TimeTravel> limits { { TimeUnit::noteValue, 0.0, 4.0 }, { TimeUnit::milliseconds, 0.0, 1000.0 } };
    b.time (Builder::amount, "shortest", "Shortest", "No note ends up shorter than this", { 0.0 }, limits, "Off");
    b.time (Builder::amount, "longest", "Longest", "No note ends up longer than this", { 0.0 }, limits, "Off");
    b.choice (Builder::amount, "overlaps", "Remove overlaps", "Cuts a note where the next begins: the next of the same pitch, or of any pitch, so one note or chord sounds at a time",
              juce::StringArray { "Off", "Same pitch", "Any pitch" });
    b.numbers ({ "all", "shortest", "longest" });
    b.more ({ "shortest", "longest" });
    // Quantize's Ends, here too because it's about length: one value, shown in both tabs.
    auto ends = rowOf (PortalRow::Kind::slider, prefix + "quantize.ends", "Ends to the grid", "How far each note's end moves to the grid (the Quantize tab's Ends, with that tab's grid)");
    ends.max = 100.0;
    ends.text = percentText;
    ends.get = [this, id = ends.id] { return values.at (id); };
    ends.set = [this, id = ends.id] (double v) { set ("length", { { id, v } }); };
    b.get().amounts.add (ends.id);
    b.add (std::move (ends));
    b.op ([this] (const std::vector<Note>& some)
    {
        LengthOptions o;
        if (on ("length.setAll"))
            o.setAll = time ("length.all");
        o.scale = num ("length.scale") / 100.0;
        o.legato = num ("length.legato") / 100.0;
        o.gap = time ("length.gap");
        o.shortest = time ("length.shortest");
        o.longest = time ("length.longest");
        o.overlaps = (LengthOptions::Overlaps) juce::jlimit (0, 2, whole ("length.overlaps"));
        o.endsToGrid = num ("quantize.ends") / 100.0;
        o.grid = quantizeOptions();
        return withLengths (some, host.place(), o);
    });
}

void NoteAdjustments::describeTranspose()
{
    Builder b (*this, "transpose", "Transpose");
    const auto countIn = b.declare (Builder::option, "countIn", 0.0);
    auto& steps = b.slider (Builder::amount, "steps", "Move by", "Every note up or down, by semitones or by a scale's notes (the button switches), so a part can stay in key", -48.0, 48.0, 0.0, signedText);
    steps.lowest = -127.0;
    steps.highest = 127.0;
    steps.units = { { "semi", -48.0, 48.0, 1.0 }, { "scale", -28.0, 28.0, 1.0 } };   // four octaves of a seven-note scale
    steps.unit = [this] { return on ("transpose.countIn") ? 1 : 0; };
    steps.setUnit = [this, countIn] (int i) { set ("transpose", { { countIn, (double) i } }); };
    auto& octaves = b.slider (Builder::amount, "octaves", "Octaves", "And by whole octaves", -4.0, 4.0, 0.0, signedText);
    octaves.lowest = -10.0;
    octaves.highest = 10.0;
    b.numbers ({ "steps", "octaves" });

    b.choice (Builder::option, "scale", "Scale", "The scale this tab counts and fits in: the song's (Properties, Settings), one of its own, or none",
              std::function<juce::StringArray()> ([this] { return juce::StringArray { "Song: " + songScaleName(), "Choose", "Off" }; }));
    const auto chosen = [this] { return whole ("transpose.scale") == 1; };
    Builder::under (b.choice (Builder::option, "root", "Root", "The scale's first note", rootNames()), chosen);
    const auto list = scaleList();
    auto& kind = b.choice (Builder::option, "kind", "Notes", "Which scale", list.names);
    kind.get = [list, get = kind.get] { return (double) list.itemOf (juce::roundToInt (get())); };   // the value is the scale's own index
    kind.set = [list, set = kind.set] (double item) { set (list.order[(size_t) juce::roundToInt (item)]); };
    Builder::under (kind, chosen);
    b.choice (Builder::amount, "outside", "Outside the scale", "What to do with notes that aren't in the scale. With Move by at 0, only those notes change",
              juce::StringArray { "Leave it", "To the nearest", "Move up", "Move down" });
    b.asIcons (portalIcons::outside, { "Notes outside the scale stay where they are", "Each goes to the closest note in the scale, up or down", "Each goes up to the next note in the scale", "Each goes down to the next note in the scale" });
    b.within (Builder::amount);
    b.op ([this] (const std::vector<Note>& some)
    {
        TransposeOptions o;
        o.steps = whole ("transpose.steps");
        o.octaves = whole ("transpose.octaves");
        o.scaleSteps = on ("transpose.countIn");
        const auto which = whole ("transpose.scale");
        o.scale = which == 0 ? songScale() : which == 1 ? ScaleChoice { whole ("transpose.root"), whole ("transpose.kind") } : ScaleChoice();
        o.outside = (TransposeOptions::Outside) juce::jlimit (0, 3, whole ("transpose.outside"));
        if (on ("transpose.keepWithin"))
            o.within = juce::Range<int>::between (whole ("transpose.lowest"), whole ("transpose.highest"));
        return transposed (some, o);
    });
}

void NoteAdjustments::describeReverse()
{
    Builder b (*this, "reverse", "Reverse");
    b.toggle (Builder::amount, "on", "Reverse", "Runs the notes backwards, as the rows below say", false);
    b.choice (Builder::option, "what", "What", "Play the notes backwards, or keep the rhythm and run only the melody, the velocities or the lengths backwards",
              juce::StringArray { "Timing and pitch", "Pitch only", "Velocity only", "Lengths only" });
    b.asIcons (portalIcons::backwards, { "The notes play backwards, rhythm and all", "The rhythm stays; the melody runs backwards", "Only the velocities run backwards", "Only the lengths run backwards" });
    b.choice (Builder::option, "within", "Within", "Backwards from end to end, or piece by piece, each bar or beat in its own place",
              juce::StringArray { "The selection", "Each bar", "Each beat", "Each length" });
    Builder::under (b.time (Builder::option, "each", "Each", "How long each piece is, counted from its bar's start", { 2.0 },
                            { { TimeUnit::noteValue, 0.125, 16.0 }, { TimeUnit::gridSteps, 1.0, 16.0 } }),
                    [this] { return whole ("reverse.within") == 3; });
    b.numbers ({ "each" });
    Builder::under (b.toggle (Builder::option, "keepStarts", "Keep starts on the grid", "Each note lands where another one started, so the rhythm stays tight; off, a mirror image in time: ends become starts", true),
                    [this] { return whole ("reverse.what") == 0; }, 0);
    b.op ([this] (const std::vector<Note>& some)
    {
        if (! on ("reverse.on"))
            return some;
        ReverseOptions o;
        o.what = (ReverseOptions::What) juce::jlimit (0, 3, whole ("reverse.what"));
        o.within = (ReverseOptions::Within) juce::jlimit (0, 3, whole ("reverse.within"));
        o.each = time ("reverse.each");
        o.keepStarts = on ("reverse.keepStarts");
        return reversed (some, host.place(), o);
    });
}

void NoteAdjustments::describeMirror()
{
    Builder b (*this, "mirror", "Mirror");
    b.toggle (Builder::amount, "on", "Mirror", "Turns the melody upside down: what went up goes down", false);
    b.choice (Builder::option, "around", "Around", "The pitch that stays where it is, with the rest flipped round it",
              juce::StringArray { "The middle", "The highest note", "The lowest note", "The scale's root", "A note" });
    Builder::under (b.pitch ("note", "Note", "The note that stays where it is", 60), [this] { return whole ("mirror.around") == 4; });
    b.choice (Builder::option, "countIn", "Count in", "Semitones flip it exactly; scale steps keep it in the song's scale (Properties, Settings)",
              std::function<juce::StringArray()> ([this] { return juce::StringArray { "Semitones", "Scale steps (" + songScaleName() + ")" }; }));
    b.toggle (Builder::option, "velocity", "Also mirror velocity", "Loud notes become soft and soft ones loud, around their average", false);
    b.within (Builder::option);
    b.op ([this] (const std::vector<Note>& some)
    {
        if (! on ("mirror.on"))
            return some;
        MirrorOptions o;
        o.around = (MirrorOptions::Around) juce::jlimit (0, 4, whole ("mirror.around"));
        o.note = whole ("mirror.note");
        o.scaleSteps = on ("mirror.countIn");
        o.scale = songScale();
        o.velocity = on ("mirror.velocity");
        if (on ("mirror.keepWithin"))
            o.within = juce::Range<int>::between (whole ("mirror.lowest"), whole ("mirror.highest"));
        return mirrored (some, o);
    });
}

//======================================================================================================================
double NoteAdjustments::num (const char* name) const      { return values.at (prefix + name); }
TimeValue NoteAdjustments::time (const char* name) const  { return timeOf (values, name); }

ScaleChoice NoteAdjustments::songScale() const
{
    const auto s = notesSettingsOf (edit);
    return { s.scaleRoot, s.scale };
}

juce::String NoteAdjustments::songScaleName() const
{
    const auto s = songScale();
    return s.scale < 0 ? juce::String ("none set") : rootNames()[s.root] + " " + juce::String (scales()[(size_t) s.scale].name).toLowerCase();
}

TimeScale NoteAdjustments::scaleHere() const
{
    const auto notes = previewing ? base : host.targets();
    const auto place = host.place();
    auto length = 0.0;
    for (const auto& n : notes)
        length += n.length / (double) notes.size();
    const auto start = notes.empty() ? 0.0 : notes.front().start;
    const auto at = edit.tempoSequence.toTime (te::BeatPosition::fromBeats (std::max (0.0, start + place.songOffset)));
    return { place.gridStep, edit.tempoSequence.getBeatsPerSecondAt (at), length > 0.0 ? length : 1.0 };
}

HumanizeOptions NoteAdjustments::humanizeOptions() const
{
    HumanizeOptions o;
    o.natural = on ("humanize.spread");
    o.lean = num ("humanize.lean") / 100.0;
    o.keepChords = on ("humanize.chords");
    o.leaveOnBeat = on ("humanize.leaveOnBeat");
    return o;
}

QuantizeOptions NoteAdjustments::quantizeOptions() const                         { return quantizeFrom (values); }
QuantizeOptions NoteAdjustments::quantizeOptions (AppPropertyStorage* storage)  { return quantizeFrom (stored (storage)); }
GrooveTake NoteAdjustments::grooveTake() const                                   { return (GrooveTake) juce::jlimit (0, 2, whole ("groove.take")); }
} // namespace wwd
