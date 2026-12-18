#include "NotesView.h"
#include "engine/AudioEngine.h"
#include "theme/Material.h"

// What the Notes panel puts in its Properties panel (properties-portal.md "Now, in the Notes panel", "Notes settings").

namespace wwd
{
namespace
{
/** A pen shape's icon in a unit square: a small drawing of the line it draws (DRAFT, until M14's icon pass). */
juce::Path penIcon (PenShape shape)
{
    juce::Path p;
    switch (shape)
    {
        case PenShape::free:
            p.startNewSubPath (0.05f, 0.7f); p.cubicTo (0.2f, 0.1f, 0.35f, 0.9f, 0.5f, 0.4f); p.cubicTo (0.6f, 0.1f, 0.8f, 0.8f, 0.95f, 0.3f);
            break;
        case PenShape::line:
            p.startNewSubPath (0.1f, 0.85f); p.lineTo (0.9f, 0.15f);
            break;
        case PenShape::sine:
            p.startNewSubPath (0.05f, 0.5f); p.cubicTo (0.2f, 0.0f, 0.3f, 0.0f, 0.5f, 0.5f); p.cubicTo (0.7f, 1.0f, 0.8f, 1.0f, 0.95f, 0.5f);
            break;
        case PenShape::triangle:
            p.startNewSubPath (0.05f, 0.8f); p.lineTo (0.275f, 0.2f); p.lineTo (0.5f, 0.8f); p.lineTo (0.725f, 0.2f); p.lineTo (0.95f, 0.8f);
            break;
        case PenShape::square:
            p.startNewSubPath (0.05f, 0.8f); p.lineTo (0.05f, 0.2f); p.lineTo (0.35f, 0.2f); p.lineTo (0.35f, 0.8f);
            p.lineTo (0.65f, 0.8f); p.lineTo (0.65f, 0.2f); p.lineTo (0.95f, 0.2f);
            break;
        case PenShape::random:
            for (const auto& bar : { std::pair { 0.15f, 0.6f }, std::pair { 0.35f, 0.2f }, std::pair { 0.55f, 0.75f }, std::pair { 0.75f, 0.4f } })
            {
                p.startNewSubPath (bar.first, 0.9f);
                p.lineTo (bar.first, bar.second);
            }
            break;
    }
    return p;
}

/** The Draw tool's pen shapes: an icon button each, the current one lit. */
class PenPicker final : public juce::Component
{
public:
    explicit PenPicker (std::function<void (PenShape)> choose)
    {
        for (const auto& [shape, name] : penShapes())
        {
            auto* b = buttons.add (new Button (shape));
            b->setTooltip (juce::String (name) + ": what the Draw tool paints in the velocity and controller lanes. Shift+P cycles the shapes.");
            b->onClick = [choose, s = shape] { choose (s); };
            addAndMakeVisible (b);
        }
    }

    void show (PenShape current)
    {
        for (auto* b : buttons)
            b->setToggleState (b->shape == current, juce::dontSendNotification);
    }

    void resized() override
    {
        const auto gap = ThemeLookAndFeel::theme (*this).space.xxs;
        auto area = getLocalBounds().reduced (0, gap);
        const auto each = (area.getWidth() - gap * (buttons.size() - 1)) / std::max (1, buttons.size());
        for (auto* b : buttons)
        {
            b->setBounds (area.removeFromLeft (each));
            area.removeFromLeft (gap);
        }
    }

private:
    struct Button final : juce::TextButton
    {
        explicit Button (PenShape s) : shape (s) { setWantsKeyboardFocus (false); }

        void paintButton (juce::Graphics& g, bool highlighted, bool down) override
        {
            const auto& t = ThemeLookAndFeel::theme (*this);
            const auto on = getToggleState();
            getLookAndFeel().drawButtonBackground (g, *this, findColour (on ? buttonOnColourId : buttonColourId), highlighted, down);
            const auto area = getLocalBounds().toFloat().reduced ((float) t.space.xs);
            const auto side = std::min (area.getWidth(), area.getHeight());
            auto icon = penIcon (shape);
            icon.applyTransform (juce::AffineTransform::scale (side).translated (area.getCentreX() - side / 2, area.getCentreY() - side / 2));
            g.setColour (findColour (on ? textColourOnId : textColourOffId));
            g.strokePath (icon, juce::PathStrokeType ((float) t.line * 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const PenShape shape;
    };

    juce::OwnedArray<Button> buttons;
};

//==============================================================================
// Rows, from the values they show. `changed` is called after the value changed.

PortalRow rowOf (PortalRow::Kind kind, const juce::String& id, const juce::String& label, const juce::String& tip)
{
    PortalRow row;
    row.kind = kind;
    row.id = id;
    row.label = label;
    row.tip = tip;
    return row;
}

PortalRow toggleRow (const juce::String& id, const juce::String& label, const juce::String& tip, std::function<bool()> get, std::function<void (bool)> set)
{
    auto row = rowOf (PortalRow::Kind::toggle, id, label, tip);
    row.get = [get = std::move (get)] { return get() ? 1.0 : 0.0; };
    row.set = [set = std::move (set)] (double v) { set (v > 0.5); };
    return row;
}

PortalRow choiceRow (const juce::String& id, const juce::String& label, const juce::String& tip, juce::StringArray options,
                     std::function<int()> get, std::function<void (int)> set)
{
    auto row = rowOf (PortalRow::Kind::choice, id, label, tip);
    row.options = [options = std::move (options)] { return options; };
    row.get = [get = std::move (get)] { return (double) get(); };
    row.set = [set = std::move (set)] (double v) { set (juce::roundToInt (v)); };
    return row;
}

PortalRow velocityRow (const juce::String& id, const juce::String& label, const juce::String& tip, int& value, std::function<void()> changed)
{
    auto row = rowOf (PortalRow::Kind::slider, id, label, tip);
    row.min = 1.0;
    row.max = 127.0;
    row.neutral = value;
    row.get = [&value] { return (double) value; };
    row.set = [&value, changed = std::move (changed)] (double v) { value = juce::roundToInt (v); changed(); };
    return row;
}

/** A length in any of `units`, switched by the button after it. Note values and grid steps slide by halving and doubling
    (the slider holds the power of two), milliseconds evenly; any length can be typed, in any of the units. */
PortalRow lengthRow (const juce::String& id, const juce::String& label, const juce::String& tip, TimeValue& value, std::vector<TimeUnit> units,
                     std::function<TimeScale()> scale, std::function<void()> changed)
{
    using Options = NoteToolOptions;
    const auto toSlider = [] (const TimeValue& v) { return v.unit == TimeUnit::milliseconds ? v.amount : std::log2 (v.amount); };
    auto row = rowOf (PortalRow::Kind::slider, id, label, tip + ". Click the number to type any length, like 1/16, 1/8T or 20 ms");
    for (const auto u : units)
        row.units.push_back (u == TimeUnit::milliseconds ? PortalRow::Unit { "ms", 5.0, 2000.0, 1.0 }
                           : u == TimeUnit::gridSteps    ? PortalRow::Unit { "grid", std::log2 (Options::penStepsMin), std::log2 (Options::penStepsMax), 1.0 }
                                                         : PortalRow::Unit { "note", std::log2 (Options::penNoteMin), std::log2 (Options::penNoteMax), 1.0 });
    row.lowest = -8.0;       // for what's typed: a 1/1024
    row.highest = 10000.0;   // ten seconds
    row.get = [&value, toSlider] { return toSlider (value); };
    row.set = [&value, changed] (double v)
    {
        value.amount = value.unit == TimeUnit::milliseconds ? std::max (1.0, v) : std::pow (2.0, std::min (v, 6.0));   // at most 16 bars of 4/4
        changed();
    };
    row.unit = [&value, units] { return std::max (0, (int) (std::find (units.begin(), units.end(), value.unit) - units.begin())) % (int) units.size(); };
    row.setUnit = [&value, units, scale, changed] (int i) { value = value.in (units[(size_t) i], scale()); changed(); };
    row.text = [&value] (double) { return value.text(); };
    row.parse = [&value, units, scale, toSlider] (const juce::String& typed) -> std::optional<double>
    {
        auto v = TimeValue::parse (typed, value.unit);
        if (! v || v->amount <= 0.0)
            return std::nullopt;
        if (std::find (units.begin(), units.end(), v->unit) == units.end())
            v = v->in (value.unit, scale());
        value.unit = v->unit;   // "20 ms" typed over a note value switches the row to ms
        return toSlider (*v);
    };
    return row;
}

/** Shown while `shown` holds; indented under the row above when it's that row's option. */
PortalRow when (PortalRow row, std::function<bool()> shown, int indent = 1)
{
    row.shown = std::move (shown);
    row.indent = indent;
    return row;
}
} // namespace

std::vector<PortalBlock> NotesView::describeNow()
{
    using Options = NoteToolOptions;
    const auto changed = [this] { toolsChanged(); };
    const auto scale = [this] { return timeScaleAt (viewStart); };
    const auto block = [this] (Tool t, const juce::String& id, const juce::String& name)
    {
        PortalBlock b;
        b.id = id;
        b.heading = [name] { return name; };
        b.shown = [this, t] { return tool == t; };
        return b;
    };

    auto pointer = block (Tool::pointer, "pointer", "Pointer tool");
    pointer.rows = {
        choiceRow ("notes.tool.align", "Align selection to", "Where the box round several selected notes goes: out to the grid's lines, or hugging the notes' own edges (Duplicate then follows the notes)",
                   { "Grid", "Notes' own edges" }, [this] { return alignToNotes() ? 1 : 0; }, [this] (int i) { setAlignToNotes (i == 1); }),
        toggleRow ("notes.tool.hearMoves", "Hear notes as you move them", "A note sounds when you click it and as you drag or nudge it to a new pitch",
                   [this] { return tools.hearMoves; }, [this, changed] (bool on) { tools.hearMoves = on; changed(); }),
    };

    auto draw = block (Tool::draw, "draw", "Draw tool");
    auto pens = rowOf (PortalRow::Kind::custom, "notes.tool.pen", "Pen shape", "What the Draw tool paints in the velocity and controller lanes");
    pens.make = [this] { return std::make_unique<PenPicker> ([this] (PenShape shape) { actions.run (penActionOf (shape), this); }); };
    pens.update = [this] (juce::Component& c) { static_cast<PenPicker&> (c).show (tools.pen); };
    draw.rows = {
        pens,
        when (lengthRow ("notes.tool.step", "Step width", "How wide each step is, for the Sine, Triangle, Square and Random pens and for a Ctrl-drag's run of notes; the wheel while drawing in a lane changes it too",
                         tools.penStep, { TimeUnit::gridSteps, TimeUnit::noteValue }, scale, changed),
              [this] { return penUsesStep (tools.pen) || tools.paintRuns; }, 0),
        toggleRow ("notes.tool.paintRuns", "Ctrl-drag paints a run", "Holding Ctrl as you drag lays a run of notes, one every step width",
                   [this] { return tools.paintRuns; }, [this, changed] (bool on) { tools.paintRuns = on; changed(); }),
        choiceRow ("notes.tool.length", "New note length", "How long a new note is (keep dragging as you draw it to set its length by hand)",
                   { "Last drawn", "Grid step", "Fixed" }, [this] { return (int) tools.newLength; }, [this, changed] (int i) { tools.newLength = (Options::Length) i; changed(); }),
        when (lengthRow ("notes.tool.fixedLength", "Length", "How long every new note is", tools.fixedLength, { TimeUnit::noteValue, TimeUnit::milliseconds }, scale, changed),
              [this] { return tools.newLength == Options::Length::fixed; }),
        choiceRow ("notes.tool.velocity", "New note velocity", "How hard a new note plays: always the same, like the note you last clicked or changed, or at random between two values",
                   { "Fixed", "Last used", "Random" }, [this] { return (int) tools.newVelocity; }, [this, changed] (int i) { tools.newVelocity = (Options::Velocity) i; changed(); }),
        when (velocityRow ("notes.tool.velocityFixed", "Velocity", "Every new note's velocity, 1 to 127", tools.velocity, changed),
              [this] { return tools.newVelocity == Options::Velocity::fixed; }),
        when (velocityRow ("notes.tool.velocityLow", "Between", "The softest a new note can be", tools.velocityLow, changed),
              [this] { return tools.newVelocity == Options::Velocity::random; }),
        when (velocityRow ("notes.tool.velocityHigh", "And", "The loudest a new note can be", tools.velocityHigh, changed),
              [this] { return tools.newVelocity == Options::Velocity::random; }),
    };

    auto cut = block (Tool::split, "split", "Split tool");
    cut.rows = {
        choiceRow ("notes.tool.cuts", "Cuts", "Which notes a click cuts: the one sounding there nearest the pointer, every note at that point (holding Shift does this too), or only the selected ones",
                   { "Nearest note", "Every note there", "Only selected" }, [this] { return (int) tools.cuts; }, [this, changed] (int i) { tools.cuts = (Options::Cuts) i; changed(); }),
        toggleRow ("notes.tool.offGrid", "Cut off the grid", "Cuts land exactly where you click; off, on the nearest grid line. Alt does the opposite for one cut",
                   [this] { return tools.offGrid; }, [this, changed] (bool on) { tools.offGrid = on; changed(); }),
        choiceRow ("notes.tool.pieces", "Cut into", "A click cuts the note in two, or chops all of it into equal pieces",
                   { "Two", "Equal pieces" }, [this] { return tools.pieces ? 1 : 0; }, [this, changed] (int i) { tools.pieces = i == 1; changed(); }),
        when (lengthRow ("notes.tool.pieceLength", "Each piece", "How long each piece is", tools.pieceLength,
                         { TimeUnit::gridSteps, TimeUnit::noteValue, TimeUnit::milliseconds }, scale, changed),
              [this] { return tools.pieces; }),
        toggleRow ("notes.tool.keepVelocity", "Keep velocity", "Every piece plays as hard as the note did; off, the pieces after the first take a velocity of their own",
                   [this] { return tools.keepVelocity; }, [this, changed] (bool on) { tools.keepVelocity = on; changed(); }),
        when (velocityRow ("notes.tool.secondVelocity", "Later pieces", "How hard the pieces after the first play", tools.secondVelocity, changed),
              [this] { return ! tools.keepVelocity; }),
    };

    auto erase = block (Tool::erase, "erase", "Erase tool");
    erase.rows = {
        choiceRow ("notes.tool.erases", "Erases", "What a drag erases: notes, what's drawn in the lanes (velocities go back to 100), or both",
                   { "Notes and lanes", "Notes only", "Lanes only" }, [this] { return (int) tools.erases; }, [this, changed] (int i) { tools.erases = (Options::Erases) i; changed(); }),
        toggleRow ("notes.tool.onePitch", "Only the pitch you start on", "A drag across the rows erases only notes on the row where it began",
                   [this] { return tools.onePitch; }, [this, changed] (bool on) { tools.onePitch = on; changed(); }),
    };

    // What's selected: its rows come with 9.15; the heading says what the adjustments act on.
    PortalBlock chosen;
    chosen.id = "selection";
    chosen.heading = [this]
    {
        const auto n = selected.size();
        return n == 0 ? juce::String ("Nothing selected (whole clip)")
                      : juce::String ((int) n) + (n == 1 ? " note selected" : " notes selected");
    };
    return { std::move (pointer), std::move (draw), std::move (cut), std::move (erase), std::move (chosen) };
}

PortalDescription NotesView::describePortal()
{
    PortalDescription d;
    d.key = "notes";
    d.element = "arrangement/notes/portal";
    d.settingsName = "Notes settings";
    d.now = describeNow();
    d.tabs = adjustments->tabs();
    d.openByDefault = { "groove", "quantize" };   // DRAFT (properties-portal.md taste item 3)
    return d;
}
} // namespace wwd
