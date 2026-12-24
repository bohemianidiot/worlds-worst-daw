#include "NoteAdjustments.h"
#include "GrooveButton.h"
#include "Knob.h"
#include "MapSpot.h"
#include "ModulationRail.h"
#include "PortalIcons.h"
#include "PortalRows.h"
#include "StyleMenu.h"

// The adjustment tabs' controls and what each tab does with them (properties-portal.md "The tabs"). Ranges and starting
// values are DRAFT. What the values do is NoteLayers.cpp's; layers, saving and undo are NoteAdjustments.cpp's.

namespace wwd
{
namespace
{

juce::String plainText (double v)     { return juce::String (juce::roundToInt (v)); }
juce::String signedText (double v)    { return (v > 0.0 ? "+" : "") + plainText (v); }
juce::String eitherText (double v)    { return juce::String::fromUTF8 ("\xc2\xb1") + plainText (v); }
juce::String eitherSide (TimeValue v) { return juce::String::fromUTF8 ("\xc2\xb1") + v.number(); }
juce::String percents (double v)      { return plainText (v) + "%"; }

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

juce::StringArray rootNames()
{
    juce::StringArray names;
    for (int key = 0; key < 12; ++key)
        names.add (juce::MidiMessage::getMidiNoteName (key, true, false, 4));
    return names;
}
} // namespace

//======================================================================================================================
/** Adds controls to a tab, each reading and writing the tab's own values. Each names its value, says where it starts, and
    whether it's an amount (its first tweak puts the adjustment on the notes) or an option (says how; the last one used is
    where the next adjustment starts). A row returned is good until the next is added. */
class NoteAdjustments::Builder
{
public:
    enum Role { amount, option };

    Builder (NoteAdjustments& o, Kind& k, juce::String id) : owner (o), its (k), tab (std::move (id)) {}

    std::vector<PortalRow> rows;

    PortalRow& add (PortalRow row) { rows.push_back (std::move (row)); return rows.back(); }

    /** A control's full name. */
    juce::String declare (Role role, const juce::String& name, double start)
    {
        (role == amount ? its.amounts : its.options).addIfNotAlreadyThere (name);
        its.defaults[name] = start;
        return adjustPrefix + its.id + "." + name;
    }
    const juce::String& id() const { return tab; }
    std::function<double()> reads (const juce::String& name)       { return [&o = owner, t = tab, name] { return o.value (t, name); }; }
    std::function<void (double)> writes (const juce::String& name) { return [&o = owner, t = tab, name] (double v) { o.set (t, { { name, v } }); }; }
    std::function<int()> whole (const juce::String& name)          { return [get = reads (name)] { return juce::roundToInt (get()); }; }
    std::function<bool()> on (const juce::String& name)            { return [get = reads (name)] { return get() > 0.5; }; }
    std::function<bool()> is (const juce::String& name, int which) { return [get = whole (name), which] { return get() == which; }; }

    /** An amount sources can move: its travel is the engine's, which their share is of (NoteDrives.h). */
    std::vector<TimeTravel> travels (const juce::String& name) const { return noteAmount (its.id, name)->travels; }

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
        return slider (role, name, label, tip, min, max, start, percents);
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
    /** The last chooser as icons, with what each one does. */
    PortalRow& asIcons (std::function<Icon (int)> icon, juce::StringArray tips)
    {
        auto& row = rows.back();
        row.kind = PortalRow::Kind::icons;
        row.icon = std::move (icon);
        row.iconTips = std::move (tips);
        return row;
    }
    PortalRow& pitch (const juce::String& name, const juce::String& label, const juce::String& tip, int start)
    {
        const auto id = declare (option, name, start);
        return add (pitchRow (id, label, tip, start, whole (name), [set = writes (name)] (int v) { set (v); }));
    }
    PortalRow& time (Role role, const juce::String& name, const juce::String& label, const juce::String& tip, TimeValue start, std::vector<TimeTravel> travels,
                     const juce::String& zero = {}, std::function<juce::String (TimeValue)> format = {})
    {
        const auto id = declare (role, name, start.amount);
        declare (option, name + ".unit", (double) start.unit);
        return add (timeRow (id, label, tip, [&o = owner, t = tab, name] { return timeOf (o.valuesOfTab (t), name); },
                             [&o = owner, t = tab, name] (TimeValue v) { o.set (t, { { name, v.amount }, { name + ".unit", (double) v.unit } }); },
                             std::move (travels), [&o = owner] { return o.scaleHere(); }, zero, std::move (format)));
    }
    /** A grid: `first` (none of its own), the `list` as `names`, and Custom, with its typed division under it. */
    void grid (Role role, const juce::String& name, const juce::String& label, const juce::String& tip, const juce::String& first, const GridList& list, juce::StringArray names)
    {
        names.insert (0, first);
        names.add ("Custom");
        const auto custom = (int) list.size() + 1;
        choice (role, name, label, tip, names);
        const auto division = declare (option, name + ".division", 0.8);
        declare (option, name + ".division.unit", (double) Grid::Division::Per::noteValue);
        add (when (fieldRow (division, "Division", "Any division: a note value like 1/5 or 1/7 (five or seven to a bar of 4/4), 3 per beat, 5 per bar",
                             [&o = owner, t = tab, name, &list] { const auto g = gridChosen (o.valuesOfTab (t), name, list); return g ? gridName (*g) : juce::String(); },
                             [&o = owner, t = tab, name] (const juce::String& typed)
                             {
                                 if (const auto d = divisionOf (typed))
                                     o.set (t, { { name + ".division", d->amount }, { name + ".division.unit", (double) d->per } });
                             }),
                   is (name, custom)));
    }
    /** *Keep within*, with its lowest and highest note. */
    void within (Role role)
    {
        toggle (role, "keepWithin", "Keep within", "A note that would land past these two moves by octaves to fit between them", false);
        const auto shown = on ("keepWithin");
        under (pitch ("lowest", "Lowest", "The lowest note allowed", 36), shown);      // C2
        under (pitch ("highest", "Highest", "The highest note allowed", 84), shown);   // C6
        pair ("lowest", "highest");
    }

    /** A random amount's two ways, after its value: turning the last one off turns the other on. */
    void ways (const char* name, const juce::String& less, const juce::String& more)
    {
        const auto mark = [&] (const juce::String& text, juce::juce_wchar key, const juce::String& way, const juce::String& own, const juce::String& other)
        {
            return PortalRow::Mark { text, "Notes may get " + way + "; off, they only get " + (own == ".less" ? more : less), key, on (name + own),
                                     [&o = owner, t = tab, mine = name + own, others = name + other, otherOn = on (name + other)] (bool to)
                                     {
                                         o.set (t, ! to && ! otherOn() ? LayerValues { { mine, 0.0 }, { others, 1.0 } } : LayerValues { { mine, to ? 1.0 : 0.0 } });
                                     } };
        };
        declare (option, name + juce::String (".less"), 1.0);
        declare (option, name + juce::String (".more"), 1.0);
        named (name).marks = { mark (juce::String::fromUTF8 ("\xe2\x88\x92"), '-', less, ".less", ".more"), mark ("+", '+', more, ".more", ".less") };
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
    Kind& its;
    const juce::String tab;

    PortalRow& named (const char* name)
    {
        for (auto& row : rows)
            if (row.id == adjustPrefix + its.id + "." + name)
                return row;
        jassertfalse;
        return rows.back();
    }

    PortalRow valueRow (PortalRow::Kind kind, Role role, const juce::String& name, const juce::String& label, const juce::String& tip, double start)
    {
        auto row = rowOf (kind, declare (role, name, start), label, tip);
        row.get = reads (name);
        row.set = writes (name);
        return row;
    }
};

//======================================================================================================================
std::vector<PortalRow> NoteAdjustments::rowsOf (const juce::String& kind, const juce::String& tab)
{
    static const std::map<juce::String, void (NoteAdjustments::*) (Builder&)> all {
        { "quantize", &NoteAdjustments::describeQuantize }, { "velocity", &NoteAdjustments::describeVelocity }, { "groove", &NoteAdjustments::describeGroove },
        { "humanize", &NoteAdjustments::describeHumanize }, { "length", &NoteAdjustments::describeLength }, { "transpose", &NoteAdjustments::describeTranspose },
        { "reverse", &NoteAdjustments::describeReverse }, { "mirror", &NoteAdjustments::describeMirror } };
    Builder b (*this, *std::find_if (kinds.begin(), kinds.end(), [&kind] (auto& k) { return k.id == kind; }), tab);
    (this->*all.at (kind)) (b);
    auto rows = withSources (std::move (b.rows), kind, tab);
    for (auto& row : rows)   // each drag, typed value or choice: one undo step
    {
        row.dragStarted = [this] { startStep(); };
        row.dragEnded = [this] { dragEnds(); };
    }
    return rows;
}

namespace
{
/** Whether a source's value for a note is the one it starts from, whichever note it is. */
bool startsWithEachNote (const ModSource& source)
{
    for (const auto& c : source.controls())
        if (c.name == "Restart" && baseValue (*c.param) > (float) te::ModifierCommon::transport)
            return true;
    return false;
}

/** An amount as its row counts it: a length by its slider's place. */
double asRowCounts (const NoteAmount& a, double amount, TimeUnit unit) { return a.travels.size() > 1 ? timeToSlider ({ amount, unit }) : amount; }
} // namespace

/** The rows with what moves them (modulation.md "Note amounts"): each amount a source can move takes a click while Map to... waits,
    shows how far it's taken, and has a row under it for each source: how far, and an x. */
std::vector<PortalRow> NoteAdjustments::withSources (std::vector<PortalRow> rows, const juce::String& kind, const juce::String& tab)
{
    std::vector<PortalRow> out, waiting;   // waiting: until after the second of a pair, which shares the first one's line
    for (size_t i = 0; i < rows.size(); ++i)
    {
        auto& row = rows[i];
        const auto name = row.id.fromFirstOccurrenceOf (adjustPrefix + kind + ".", false, false);
        const auto next = i + 1 < rows.size() && rows[i + 1].pairWith.isNotEmpty() && rows[i + 1].pairWith == row.id;
        const auto paired = next || row.pairWith.isNotEmpty();
        if (const auto* amount = noteAmount (kind, name))
        {
            row.moved = [this, tab, amount] { return movedNow (tab, *amount); };
            row.openMenu = [this, tab, name] (juce::PopupMenu menu)
            {
                menu.addSubMenu ("Modulate", sourceMenu (tab, name));
                styleMenu::show (std::move (menu));
            };
            row.mapSpot = [this, tab, name, enabled = row.enabled]
            {
                return std::make_unique<MapSpot> ([this] { return &edit; },
                                                  [this, enabled] (const ModSource& source)
                                                  {
                                                      auto* clip = host.clip();
                                                      return clip != nullptr && canDrive (source, *clip) && (enabled == nullptr || enabled());
                                                  },
                                                  [this, tab, name] (ControlLearn& learn, const ModSource& source, bool another)
                                                  {
                                                      if (! another)
                                                          learn.stop();
                                                      const auto& now = drivesOf (tab);
                                                      if (std::any_of (now.begin(), now.end(), [&] (auto& d) { return d.source == source.id() && d.amount == name; }))
                                                          return;
                                                      edit.getUndoManager().beginNewTransaction();
                                                      setDrive (tab, name, source.id(), firstAmount);
                                                  });
            };
            for (const auto& d : drivesOf (tab))
                if (const auto source = d.amount == name ? findSource (edit, d.source) : ModSource())
                {
                    auto its = rowOf (PortalRow::Kind::number, row.id + ".by." + d.source, source.name() + (paired ? ": " + row.label : juce::String()),
                                      "How far " + source.name() + " moves " + row.label + ", of its whole travel; below 0, the other way");
                    its.min = -100.0;
                    its.max = 100.0;
                    its.neutral = firstAmount * 100.0;
                    its.get = [this, tab, name, id = d.source]
                    {
                        for (const auto& one : drivesOf (tab))
                            if (one.source == id && one.amount == name)
                                return (double) one.by * 100.0;
                        return 0.0;
                    };
                    its.set = [this, tab, name, id = d.source] (double v) { setDrive (tab, name, id, (float) (v / 100.0)); };
                    its.text = [] (double v) { return percentText ((float) (v / 100.0)); };
                    its.parse = [] (const juce::String& typed) { const auto by = parseAmount (typed); return by ? std::optional<double> (*by * 100.0) : std::nullopt; };
                    its.marks = { { juce::String::fromUTF8 ("\xc3\x97"), "Stop " + source.name() + " moving this (X)", 'x', [] { return false; },
                                    [this, tab, name, id = d.source] (bool) { setDrive (tab, name, id, std::nullopt); } } };
                    its.swatch = source.colour();
                    its.indent = row.indent + 1;
                    its.more = row.more;
                    its.shown = row.shown;
                    its.enabled = row.enabled;
                    waiting.push_back (std::move (its));
                }
        }
        out.push_back (std::move (row));
        if (! next)
        {
            std::move (waiting.begin(), waiting.end(), std::back_inserter (out));
            waiting.clear();
        }
    }
    return out;
}

std::optional<PortalRow::Moved> NoteAdjustments::movedNow (const juce::String& tab, const NoteAmount& amount) const
{
    const auto& values = valuesOfTab (tab);
    const auto setting = valueOf (values, amount.name);
    const auto unit = (TimeUnit) juce::roundToInt (valueOf (values, amount.name + ".unit"));
    const auto counted = [&] (double share) { return asRowCounts (amount, driven (amount, setting, unit, share), unit); };
    std::optional<PortalRow::Moved> moved;   // the first one's reach, as a knob's ring has it; the dot is what they all give
    auto share = 0.0;
    const auto at = host.now != nullptr ? host.now() : std::nullopt;
    auto known = at.has_value();
    SourceReading reading (edit);
    for (const auto& d : drivesOf (tab))
        if (const auto source = d.amount == amount.name ? findSource (edit, d.source) : ModSource())
        {
            if (! moved)
                moved = { source.colour(), counted (source.goesBothWays() ? -d.by : 0.0), counted (d.by), std::nullopt };
            known = known && source.kind() != SourceKind::keys;   // which goes by the note
            if (known)
                share += (double) reading.levelAt (source, *at) * d.by;
        }
    if (moved && known)
        moved->now = counted (share);
    return moved;
}

juce::PopupMenu NoteAdjustments::sourceMenu (const juce::String& tab, const juce::String& amount)
{
    juce::PopupMenu menu;
    auto* clip = host.clip();
    auto* track = clip != nullptr ? clip->getTrack() : nullptr;
    if (track == nullptr)
        return menu;
    const auto pick = [this, tab, amount] (const ModSource& source, bool on) { setDrive (tab, amount, source.id(), on ? std::optional<float> (firstAmount) : std::nullopt); };
    addSources (menu, *track, { [this, tab, amount] (const ModSource& source)
                                {
                                    const auto& now = drivesOf (tab);
                                    return std::any_of (now.begin(), now.end(), [&] (auto& d) { return d.source == source.id() && d.amount == amount; });
                                },
                                [clip] (const ModSource& source) { return canDrive (source, *clip); }, pick,
                                [] (const ModSource& source) -> juce::String
                                {
                                    return source.kind() == SourceKind::follower ? notForNotes : startsWithEachNote (source) ? "The same for every note: it restarts with each" : "";
                                } });
    if (menu.getNumItems() > 0)
        menu.addSeparator();
    menu.addSubMenu ("New", newSourceMenu (*track, [pick] (const ModSource& made) { pick (made, true); }, true));
    return menu;
}

void NoteAdjustments::describeGroove (Builder& b)
{
    const auto hasGroove = [this] { auto* clip = host.clip(); return clip != nullptr && ! grooveOf (*clip).isOff(); };
    auto picker = rowOf (PortalRow::Kind::custom, adjustPrefix + "groove.template", "Template", "The clip's groove: swing, or a feel taken from another clip");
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
            b.travels ("random"), "Off", eitherSide);
    b.choice (Builder::amount, "base", "Base", "The grid the template's steps sit on: Swing 16ths on 1/8 swings the 8ths", juce::StringArray { "The template's", "1/8", "1/16", "1/8T", "1/16T" });
    for (auto& row : b.rows)
        if (row.kind != PortalRow::Kind::custom)
            row.enabled = hasGroove;
    b.choice (Builder::option, "take", "Take", "What From this clip takes as a new groove", juce::StringArray { "Timing and velocity", "Timing only", "Velocity only" });
    b.numbers ({ "random" });
    b.more ({ "random", "base", "take" });
    PortalRow keep;   // it's live, so it's kept by its own button
    keep.kind = PortalRow::Kind::buttons;
    keep.footer = true;
    const auto hasNotes = [this] { auto* clip = host.clip(); return clip != nullptr && clip->getSequence().getNumNotes() > 0; };
    keep.buttons.push_back ({ "Shape...", findAction ("notes.shapeGroove")->description, [this] { actions.run ("notes.shapeGroove", &scope); }, hasGroove });
    keep.buttons.push_back ({ "Commit", findAction ("notes.commitGroove")->description, [this] { actions.run ("notes.commitGroove", &scope); }, hasGroove });
    keep.buttons.push_back ({ "From this clip", findAction ("notes.extractGroove")->description, [this] { actions.run ("notes.extractGroove", &scope); }, hasNotes });
    b.add (std::move (keep));
}

void NoteAdjustments::describeQuantize (Builder& b)
{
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
    b.toggle (Builder::option, "grooveOnTop", "Groove on top", "The clip's groove still plays over the result; off, quantizing takes the clip's groove off, so it plays exactly on the grid", true);
    b.numbers ({ "tuplet", "swing", "catch", "leave" });
    b.pair ("tuplet", "swing");
    b.more ({ "catch", "leave", "grooveOnTop" });
}

void NoteAdjustments::describeHumanize (Builder& b)
{
    b.time (Builder::amount, "timing", "Timing", "How far each note may move early or late, at random", { 0.0 },
            b.travels ("timing"), "Off", eitherSide);
    b.slider (Builder::amount, "velocity", "Velocity", "How much louder or softer each note may get, at random", 0.0, 64.0, 0.0, eitherText).highest = 127.0;
    b.time (Builder::amount, "length", "Length", "How much longer or shorter each note may get, at random", { 0.0, TimeUnit::percentOfNote },
            b.travels ("length"), "Off", eitherSide);
    b.choice (Builder::option, "spread", "Spread", "Even: any amount as likely as another. Natural: most notes move a little and a few a lot, as a player's do", juce::StringArray { "Even", "Natural" });
    b.asIcons (portalIcons::spread, { "Any amount is as likely as another", "Most notes move a little and a few a lot, as a player's do" });
    b.toggle (Builder::option, "chords", "Keep chords together", "Notes starting together move together", true);
    b.toggle (Builder::option, "leaveOnBeat", "Leave on-beat notes", "Notes on a beat keep their timing; the ones between loosen", false);
    b.ways ("timing", "earlier", "later");
    b.ways ("velocity", "softer", "louder");
    b.ways ("length", "shorter", "longer");
    b.more ({ "spread", "chords", "leaveOnBeat" });
    PortalRow roll;
    roll.kind = PortalRow::Kind::buttons;
    roll.footer = true;
    roll.buttons.push_back ({ "New roll", "Rolls the random amounts again", [this, tab = b.id()] { newRoll (tab); },
                               [this, tab = b.id()] { const auto* t = find (tab); return t != nullptr && t->layer != 0; } });
    b.add (std::move (roll));
}

void NoteAdjustments::describeVelocity (Builder& b)
{
    b.slider (Builder::amount, "add", "Add", "Every note louder or softer by this much", -127.0, 127.0, 0.0, signedText);
    b.percent (Builder::amount, "uniformity", "Uniformity", "Toward the average: 0% leaves them, 100% makes them all the average, below 0 spreads them apart", -100.0, 100.0);
    b.toggle (Builder::amount, "setAll", "Set all to", "Every note the same velocity, before the rest of this tab", false);
    Builder::under (b.slider (Builder::option, "all", "Velocity", "Every note's velocity", 1.0, 127.0, 100.0, plainText), b.on ("setAll"));

    b.choice (Builder::amount, "ramp", "Ramp", "A crescendo or a fade across the notes, first to last: to velocities you set, or louder and softer by amounts", juce::StringArray { "Off", "Set velocities", "By amounts" });
    Builder::under (b.slider (Builder::option, "from", "From", "The first note's velocity", 1.0, 127.0, 40.0, plainText), b.is ("ramp", 1));
    Builder::under (b.slider (Builder::option, "to", "To", "The last note's velocity", 1.0, 127.0, 100.0, plainText), b.is ("ramp", 1));
    Builder::under (b.slider (Builder::option, "fromBy", "From", "How much is added to the first note", -127.0, 127.0, 0.0, signedText), b.is ("ramp", 2));
    Builder::under (b.slider (Builder::option, "toBy", "To", "How much is added to the last note", -127.0, 127.0, 30.0, signedText), b.is ("ramp", 2));
    Builder::under (b.choice (Builder::option, "curve", "Curve", "How the ramp gets there: evenly, slow at first, slow at the end, or slow at both", juce::StringArray { "Straight", "Ease in", "Ease out", "S" }),
                    b.on ("ramp"));
    b.asIcons (portalIcons::curve, { "The ramp climbs evenly", "Slow at first, then faster", "Fast at first, then slower", "Slow at both ends" });

    b.grid (Builder::amount, "accent", "Accent", "The notes on these steps get louder or softer", "Off", accentGrids, { "Every beat", "Every 1/8", "Every 1/16" });
    auto& by = b.slider (Builder::option, "accentBy", "By", "How much louder or softer the accented notes are", -64.0, 64.0, 20.0, signedText);
    by.lowest = -127.0;
    by.highest = 127.0;
    Builder::under (by, b.on ("accent"));
    b.slider (Builder::amount, "lowest", "Softest", "The softest a note can end up, after everything else in this tab", 1.0, 127.0, 1.0, plainText);
    b.slider (Builder::amount, "highest", "Loudest", "The loudest a note can end up, after everything else in this tab", 1.0, 127.0, 127.0, plainText);
    b.numbers ({ "all", "from", "to", "fromBy", "toBy", "accentBy", "lowest", "highest" });
    b.pair ("setAll", "all");
    b.pair ("from", "to");
    b.pair ("fromBy", "toBy");
    b.pair ("lowest", "highest");
}

void NoteAdjustments::describeLength (Builder& b)
{
    b.percent (Builder::amount, "legato", "Legato", "How far each note reaches toward the next", 0.0, 100.0);
    b.time (Builder::amount, "gap", "Gap or overlap", "Legato stops this short of the next note (a gap, below 0), or runs this far into it (an overlap, above 0); by itself, fully legato with it", { 0.0 },
            b.travels ("gap"), "None",
            [] (TimeValue v) { return (v.amount < 0.0 ? "-" : "+") + TimeValue { std::abs (v.amount), v.unit }.number(); });
    auto& scale = b.percent (Builder::amount, "scale", "Scale", "Every note's length times this: clipped short below 100%, held above", 10.0, 400.0, 100.0);
    scale.lowest = 1.0;
    scale.highest = 6400.0;
    b.toggle (Builder::amount, "setAll", "Set all to", "Every note the same length, before the rest of this tab", false);
    Builder::under (b.time (Builder::option, "all", "Length", "Every note's length", { 1.0, TimeUnit::gridSteps },
                            { { TimeUnit::gridSteps, 0.25, 8.0 }, { TimeUnit::noteValue, 1.0 / 16.0, 4.0 }, { TimeUnit::milliseconds, 5.0, 2000.0 } }),
                    b.on ("setAll"));
    const std::vector<TimeTravel> limits { { TimeUnit::noteValue, 0.0, 4.0 }, { TimeUnit::milliseconds, 0.0, 1000.0 } };
    b.time (Builder::amount, "shortest", "Shortest", "No note ends up shorter than this", { 0.0 }, limits, "Off");
    b.time (Builder::amount, "longest", "Longest", "No note ends up longer than this", { 0.0 }, limits, "Off");
    b.choice (Builder::amount, "overlaps", "Remove overlaps", "Cuts a note where the next begins: the next of the same pitch, or of any pitch, so one note or chord sounds at a time",
              juce::StringArray { "Off", "Same pitch", "Any pitch" });
    b.numbers ({ "all", "shortest", "longest" });
    b.more ({ "shortest", "longest" });
    b.percent (Builder::amount, "ends", "Ends to the grid", "How far each note's end moves to the grid", 0.0, 100.0);
}

void NoteAdjustments::describeTranspose (Builder& b)
{
    b.declare (Builder::option, "countIn", 0.0);
    auto& steps = b.slider (Builder::amount, "steps", "Move by", "Every note up or down, by semitones or by a scale's notes (the button switches), so a part can stay in key", -48.0, 48.0, 0.0, signedText);
    steps.lowest = -127.0;
    steps.highest = 127.0;
    steps.units = { { "semi", -48.0, 48.0, 1.0 }, { "scale", -28.0, 28.0, 1.0 } };   // four octaves of a seven-note scale
    steps.unit = b.whole ("countIn");
    steps.setUnit = [set = b.writes ("countIn")] (int i) { set ((double) i); };
    auto& octaves = b.slider (Builder::amount, "octaves", "Octaves", "And by whole octaves", -4.0, 4.0, 0.0, signedText);
    octaves.lowest = -10.0;
    octaves.highest = 10.0;
    b.numbers ({ "steps", "octaves" });

    b.choice (Builder::option, "scale", "Scale", "The scale this tab counts and fits in: the song's (Properties, Settings), one of its own, or none",
              std::function<juce::StringArray()> ([this] { return juce::StringArray { "Song: " + songScaleName(), "Choose", "Off" }; }));
    const auto chosen = b.is ("scale", 1);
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
}

void NoteAdjustments::describeReverse (Builder& b)
{
    b.toggle (Builder::amount, "on", "Reverse", "Runs the notes backwards, as the rows below say", false);
    b.choice (Builder::option, "what", "What", "Play the notes backwards, or keep the rhythm and run only the melody, the velocities or the lengths backwards",
              juce::StringArray { "Timing and pitch", "Pitch only", "Velocity only", "Lengths only" });
    b.asIcons (portalIcons::backwards, { "The notes play backwards, rhythm and all", "The rhythm stays; the melody runs backwards", "Only the velocities run backwards", "Only the lengths run backwards" });
    b.choice (Builder::option, "within", "Within", "Backwards from end to end, or piece by piece, each bar or beat in its own place",
              juce::StringArray { "The selection", "Each bar", "Each beat", "Each length" });
    Builder::under (b.time (Builder::option, "each", "Each", "How long each piece is, counted from its bar's start", { 2.0 },
                            { { TimeUnit::noteValue, 0.125, 16.0 }, { TimeUnit::gridSteps, 1.0, 16.0 } }),
                    b.is ("within", 3));
    b.numbers ({ "each" });
    Builder::under (b.toggle (Builder::option, "keepStarts", "Keep starts on the grid", "Each note lands where another one started, so the rhythm stays tight; off, a mirror image in time: ends become starts", true),
                    b.is ("what", 0), 0);
}

void NoteAdjustments::describeMirror (Builder& b)
{
    b.toggle (Builder::amount, "on", "Mirror", "Turns the melody upside down: what went up goes down", false);
    b.choice (Builder::option, "around", "Around", "The pitch that stays where it is, with the rest flipped round it",
              juce::StringArray { "The middle", "The highest note", "The lowest note", "The scale's root", "A note" });
    Builder::under (b.pitch ("note", "Note", "The note that stays where it is", 60), b.is ("around", 4));
    b.choice (Builder::option, "countIn", "Count in", "Semitones flip it exactly; scale steps keep it in the song's scale (Properties, Settings)",
              std::function<juce::StringArray()> ([this] { return juce::StringArray { "Semitones", "Scale steps (" + songScaleName() + ")" }; }));
    b.toggle (Builder::option, "velocity", "Also mirror velocity", "Loud notes become soft and soft ones loud, around their average", false);
    b.within (Builder::option);
}

//======================================================================================================================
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
    const auto notes = host.targets();
    const auto place = host.place();
    auto length = 0.0;
    for (const auto& n : notes)
        length += n.length / (double) notes.size();
    const auto start = notes.empty() ? 0.0 : notes.front().start;
    const auto at = edit.tempoSequence.toTime (te::BeatPosition::fromBeats (std::max (0.0, start + place.songOffset)));
    return { place.gridStep, edit.tempoSequence.getBeatsPerSecondAt (at), length > 0.0 ? length : 1.0 };
}
} // namespace wwd
