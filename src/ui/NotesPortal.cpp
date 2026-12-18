#include "NotesView.h"
#include "engine/AudioEngine.h"
#include "engine/Beat.h"
#include "engine/Groove.h"
#include "engine/Song.h"
#include "engine/Timeline.h"
#include "ColourMenu.h"
#include "GrooveButton.h"
#include "PortalRows.h"
#include "theme/Material.h"
#include "theme/ThemeText.h"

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
            g.setColour (ThemeLookAndFeel::buttonInk (*this, down));
            g.strokePath (icon, juce::PathStrokeType ((float) t.line * 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const PenShape shape;
    };

    juce::OwnedArray<Button> buttons;
};

//==============================================================================
// Rows, from the values they show. `changed` is called after the value changed.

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

/** One of the tools' lengths, in `units`; always longer than nothing. */
PortalRow lengthRow (const juce::String& id, const juce::String& label, const juce::String& tip, TimeValue& value, const std::vector<TimeUnit>& units,
                     std::function<TimeScale()> scale, std::function<void()> changed)
{
    using Options = NoteToolOptions;
    std::vector<TimeTravel> travels;
    for (const auto u : units)
        travels.push_back (u == TimeUnit::milliseconds ? TimeTravel { u, 5.0, 2000.0 }
                         : u == TimeUnit::gridSteps    ? TimeTravel { u, Options::penStepsMin, Options::penStepsMax }
                                                       : TimeTravel { u, Options::penNoteMin, Options::penNoteMax });
    return timeRow (id, label, tip, [&value] { return value; }, [&value, changed = std::move (changed)] (TimeValue v) { value = v; changed(); }, std::move (travels), std::move (scale));
}

/** A clip's colour: the chosen one in a field like the other pickers', its list the theme's track colours. */
class ColourField final : public juce::TextButton
{
public:
    explicit ColourField (std::function<te::MidiClip*()> clipOf) : clip (std::move (clipOf))
    {
        setWantsKeyboardFocus (false);
        onClick = [this]
        {
            te::Clip::Ptr c = clip();
            if (c == nullptr)
                return;
            const auto choose = [c] (int index)
            {
                c->edit.getUndoManager().beginNewTransaction();
                setOwnColour (*c, index);
            };
            auto menu = colourMenu (ThemeLookAndFeel::theme (*this), ownColour (*c), choose);
            menu.addSeparator();
            menu.addItem (usual(), true, ownColour (*c) < 0, [choose] { choose (-1); });
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
        };
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().toFloat();
        paintMaterial (g, area, t.material (MaterialRole::inset, "field"), { t, this, highlighted });
        auto* c = clip();
        if (c == nullptr)
            return;
        area = area.reduced ((float) t.space.s, (float) t.space.xs);
        g.setColour (clipColour (t, t.partsOf ("arrangement/clip").clip, *c));
        g.fillRoundedRectangle (area.removeFromLeft ((float) t.space.l), t.partsOf ("arrangement/clip").clip.radius);
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::body, ownColour (*c) < 0 ? usual() : juce::String ("Its own"), area.withTrimmedLeft ((float) t.space.s), juce::Justification::centredLeft);
    }

private:
    /** What a clip with no colour of its own has, as the theme colours clips. */
    juce::String usual() const { return ThemeLookAndFeel::theme (*this).partsOf ("arrangement/clip").clip.trackColour ? "The track's" : "The theme's"; }

    std::function<te::MidiClip*()> clip;
};

/** The grids Quantize recorded notes offers besides the song's. */
constexpr const char* recordGrids[] { "1/4", "1/4t", "1/8", "1/8t", "1/16", "1/16t", "1/32", "1/32t", "1/64" };

} // namespace

PortalBlock NotesView::describePreview()
{
    // While an adjustment tab previews: Apply and Discard at the top, where the eye is (not only at the tab's bottom).
    PortalBlock b;
    b.id = "preview";
    b.heading = [] { return juce::String ("Adjustment preview"); };
    b.shown = [this] { return adjustments->isPreviewing(); };
    auto buttons = rowOf (PortalRow::Kind::buttons, "notes.preview.buttons", "Preview", "Keep or put back what the adjustment tab is showing");
    buttons.buttons = {
        { "Apply", "Keeps the preview as one undo step (Enter)", [this] { adjustments->applyNow(); }, {} },
        { "Discard", "Puts the notes back (Esc, or Ctrl+Z)", [this] { adjustments->discard(); }, {} },
    };
    b.rows = { buttons };
    return b;
}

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

    return { std::move (pointer), std::move (draw), std::move (cut), std::move (erase), describePreview(), describeSelection(), describeTimeSelection(), describeBeatRows(), describeRecording(), describeLane() };
}

namespace
{
/** A typed whole number, with a % or not ("90", "-5", "50%"); nothing for anything else. */
std::optional<int> typedNumber (juce::String text)
{
    text = text.trim().trimCharactersAtEnd ("%").trim();
    if (text.isEmpty() || ! text.containsOnly ("0123456789-") || text.substring (1).containsChar ('-') || text == "-")
        return std::nullopt;
    return text.getIntValue();
}

constexpr const char* mixed = "mixed";
} // namespace

PortalBlock NotesView::describeSelection()
{
    // What's selected (properties-portal.md "Now, in the Notes panel"): typed values for the selected notes. A field
    // reads "mixed" when they differ; a number sets each note, a leading + or - moves each by that much.
    PortalBlock b;
    b.id = "selection";
    b.heading = [this]
    {
        const auto n = selected.size();
        return n == 0 ? juce::String ("Nothing selected (whole clip)")
                      : juce::String ((int) n) + (n == 1 ? " note selected" : " notes selected");
    };
    const auto any = [this] { return ! selected.empty(); };
    const auto offset = [this] { return source != nullptr ? source->songOffset() : 0.0; };
    const auto sharedBeats = [this] (bool starts) -> std::optional<double>
    {
        const auto list = selectedNotes();
        if (list.empty())
            return std::nullopt;
        const auto of = [starts] (const Note& n) { return starts ? n.start : n.length; };
        for (const auto& n : list)
            if (std::abs (of (n) - of (list.front())) > 1.0e-9)
                return std::nullopt;
        return of (list.front());
    };
    const auto firstStart = [this]
    {
        const auto list = selectedNotes();
        return list.empty() ? 0.0 : list.front().start;
    };

    // A whole-number value (pitch, velocity, release, chance), shown by `show`, typed by `read` (a number, or a note name).
    const auto numberField = [this] (const juce::String& id, const juce::String& label, const juce::String& tip, NoteValue v,
                                     std::function<juce::String (int)> show, std::function<std::optional<int> (const juce::String&)> read)
    {
        return fieldRow (id, label, tip + ". Type a value to set every selected note to it, or +5 or -5 to move each by that much",
                         [this, v, show] { const auto s = shared (selectedNotes(), v); return s ? show (*s) : selected.empty() ? juce::String() : juce::String (mixed); },
                         [this, v, read] (const juce::String& typed)
                         {
                             const auto change = typedChange (typed);
                             const auto amount = change.relative ? typedNumber (change.text) : read (change.text);
                             if (! amount || source == nullptr || selected.empty())
                                 return;
                             begin();
                             const auto now = selectedNotes();
                             const auto after = withValue (now, v, *amount, change.relative, source->pitches());
                             commit (after);
                             if (v == NoteValue::release || v == NoteValue::chance)
                                 edit.restartPlayback();   // these live on the note's state, not in what Tracktion plays from: restart so it's heard
                             refresh();
                             if (v == NoteValue::pitch && now.size() == 1 && tools.hearMoves)
                                 audition (after.front().pitch, after.front().velocity);
                         });
    };
    const auto plain = [] (int v) { return juce::String (v); };
    const auto number = [] (const juce::String& t) { return typedNumber (t); };

    auto pitch = numberField ("notes.note.pitch", "Pitch", "The selected notes' pitch, a name like F#3 or a number", NoteValue::pitch,
                              [] (int p) { return pitchName (p); }, [] (const juce::String& t) { return parsePitch (t); });
    auto row = choiceRow ("notes.note.row", "Row", "The beat row the selected notes sit on", {},
                          [this] { const auto s = shared (selectedNotes(), NoteValue::pitch); return s && *s >= lowestPitch() && *s <= highestPitch() ? *s - lowestPitch() : -1; },
                          [this] (int i)
                          {
                              if (source == nullptr || selected.empty())
                                  return;
                              begin();
                              commit (withValue (selectedNotes(), NoteValue::pitch, lowestPitch() + i, false, source->pitches()));
                              refresh();
                          });
    row.unset = mixed;
    row.options = [this]
    {
        juce::StringArray names;
        for (int p = lowestPitch(); p <= highestPitch(); ++p)
            names.add (rowName (p));
        return names;
    };

    auto start = fieldRow ("notes.note.start", "Start", "Where the selected notes start, in bars.beats.ticks from the song's start. Type a place to put every note there, or +1/16 or -0.1 to move each by that much",
                           [this, sharedBeats, offset] { const auto s = sharedBeats (true); return s ? positionText (edit, offset() + *s) : selected.empty() ? juce::String() : juce::String (mixed); },
                           [this, offset, firstStart] (const juce::String& typed)
                           {
                               if (source == nullptr || selected.empty())
                                   return;
                               const auto change = typedChange (typed);
                               std::optional<double> beats;
                               if (change.relative)
                               {
                                   const auto minus = change.text.startsWithChar ('-');
                                   beats = parseLength (edit, offset() + firstStart(), minus ? change.text.substring (1) : change.text);
                                   if (beats && minus)
                                       beats = -*beats;
                               }
                               else if (const auto place = parsePosition (edit, change.text))
                                   beats = *place - offset();
                               if (! beats)
                                   return;
                               begin();
                               commit (withStart (selectedNotes(), *beats, change.relative));
                               refresh();
                           });
    auto length = fieldRow ("notes.note.length", "Length", "How long the selected notes are, in bars.beats.ticks or a note value like 1/16. Type a length to set every note to it, or +1/16 or -1/16 to change each by that much",
                            [this, sharedBeats, offset, firstStart] { const auto s = sharedBeats (false); return s ? lengthText (edit, offset() + firstStart(), *s) : selected.empty() ? juce::String() : juce::String (mixed); },
                            [this, offset, firstStart] (const juce::String& typed)
                            {
                                if (source == nullptr || selected.empty())
                                    return;
                                const auto change = typedChange (typed);
                                const auto minus = change.relative && change.text.startsWithChar ('-');
                                auto beats = parseLength (edit, offset() + firstStart(), minus ? change.text.substring (1) : change.text);
                                if (! beats)
                                    return;
                                begin();
                                commit (withLength (selectedNotes(), minus ? -*beats : *beats, change.relative, minLength()));
                                refresh();
                            });
    auto velocity = numberField ("notes.note.velocity", "Velocity", "How hard the selected notes play, 1 to 127", NoteValue::velocity, plain, number);
    auto release = numberField ("notes.note.release", "Release", "The note-off's velocity, 1 to 127 (64 is MIDI's \"none\")", NoteValue::release, plain, number);
    auto chance = numberField ("notes.note.chance", "Chance", "How often the selected notes sound, 0 to 100%", NoteValue::chance, [] (int c) { return juce::String (c) + "%"; }, number);
    auto muted = toggleRow ("notes.note.muted", "Muted", "The selected notes stay but are silent; drawn hollow",
                            [this] { const auto list = selectedNotes(); return ! list.empty() && std::all_of (list.begin(), list.end(), [] (const Note& n) { return n.muted; }); },
                            [this] (bool on)
                            {
                                if (source == nullptr || selected.empty())
                                    return;
                                begin();
                                auto list = selectedNotes();
                                for (auto& n : list)
                                    n.muted = on;
                                commit (list);
                                refresh();
                            });
    auto buttons = rowOf (PortalRow::Kind::buttons, "notes.note.select", "Select", "Picks other notes by what the selection is");
    buttons.buttons = {
        { "Same pitch", "Also selects every note on the selected notes' pitches", [this] { actions.run ("notes.selectSamePitch", this); }, {} },
        { "Invert", "Selects the notes that aren't, and lets go of those that are", [this] { actions.run ("notes.invertSelection", this); }, {} },
    };
    b.rows = { when (pitch, [this, any] { return any() && ! namedLanes(); }, 0), when (row, [this, any] { return any() && namedLanes(); }, 0),
               when (start, any, 0), when (length, any, 0), when (velocity, any, 0), when (release, any, 0),
               when (chance, [this, any] { return any() && namedLanes(); }, 0), when (muted, any, 0), buttons };
    return b;
}

PortalBlock NotesView::describeTimeSelection()
{
    // A span dragged in the ruler (midi-tools.md 9.6): its place and length typed, stretched to a length, and its three actions.
    PortalBlock b;
    b.id = "timeSelection";
    const auto pinned = [this] { return source != nullptr && pin.holds (selected, shownKey) && pin.span.wholeTime; };
    b.shown = pinned;
    const auto offset = [this] { return source != nullptr ? source->songOffset() : 0.0; };
    const auto barOf = [this, offset] (double beat)
    {
        auto& tempo = edit.tempoSequence;
        return tempo.toBarsAndBeats (tempo.toTime (te::BeatPosition::fromBeats (std::max (0.0, beat + offset())))).bars + 1;
    };
    b.heading = [this, barOf]
    {
        const auto s = span();
        const auto first = barOf (s.start), last = barOf (std::max (s.start, s.end - 1.0e-6));
        return first == last ? "Time selection, bar " + juce::String (first)
                             : "Time selection, bars " + juce::String (first) + juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93")) + juce::String (last);
    };
    // Typing a place or length picks the notes it now catches (as dragging the ruler does).
    const auto reselect = [this] (double from, double to)
    {
        if (to - from < minLength())
            to = from + minLength();
        selectTime ({ std::max (0.0, from), to, true });
        refresh();
    };
    auto start = fieldRow ("notes.span.start", "Start", "Where the time selection starts, in bars.beats.ticks",
                           [this, offset] { return positionText (edit, offset() + span().start); },
                           [this, offset, reselect] (const juce::String& typed)
                           {
                               if (const auto place = parsePosition (edit, typed))
                                   reselect (*place - offset(), std::max (span().end, *place - offset() + minLength()));
                           });
    auto end = fieldRow ("notes.span.end", "End", "Where the time selection ends, in bars.beats.ticks",
                         [this, offset] { return positionText (edit, offset() + span().end); },
                         [this, offset, reselect] (const juce::String& typed)
                         {
                             if (const auto place = parsePosition (edit, typed); place && *place - offset() > span().start)
                                 reselect (span().start, *place - offset());
                         });
    auto length = fieldRow ("notes.span.length", "Length", "How long the time selection is, in bars.beats.ticks or a note value like 1/4; its start stays",
                            [this, offset] { return lengthText (edit, offset() + span().start, span().length()); },
                            [this, offset, reselect] (const juce::String& typed)
                            {
                                if (const auto beats = parseLength (edit, offset() + span().start, typed))
                                    reselect (span().start, span().start + *beats);
                            });
    auto around = choiceRow ("notes.span.around", "Stretch around", "Which part of the time selection stays put when Stretch to changes its length", { "Its start", "Its middle", "Its end" },
                             [this] { return stretchAround; }, [this] (int i) { stretchAround = i; });
    auto stretch = fieldRow ("notes.span.stretch", "Stretch to", "Scales the notes (and the lanes' points) in time to a new length: a length like 2 (bars) or 1/2, or a percentage like 150%, around the part chosen above",
                             [this, offset] { return lengthText (edit, offset() + span().start, span().length()); },
                             [this, offset] (const juce::String& typed)
                             {
                                 const auto from = span();
                                 std::optional<double> beats;
                                 if (typed.trim().endsWithChar ('%'))
                                 {
                                     if (const auto percent = typedNumber (typed); percent && *percent > 0)
                                         beats = from.length() * *percent / 100.0;
                                 }
                                 else
                                     beats = parseLength (edit, offset() + from.start, typed);
                                 if (! beats || source == nullptr || *beats < minLength())
                                     return;
                                 auto to = from;
                                 const auto place = stretchAround == 0 ? from.start : stretchAround == 2 ? from.end - *beats : from.start + (from.length() - *beats) / 2.0;
                                 to.start = std::max (0.0, place);
                                 to.end = to.start + *beats;
                                 if (to == from)
                                     return;
                                 const auto before = snapshot();
                                 begin();
                                 commit (stretchSpan (selectedNotes(), from, to).changed);
                                 if (auto* clip = controllerClip())
                                     stretchControllers (*clip, { from.start, from.end }, { to.start, to.end });
                                 pinSpan (to, &before);
                                 refresh();
                             });
    auto buttons = rowOf (PortalRow::Kind::buttons, "notes.span.actions", "Actions", "What to do with the time selection");
    buttons.buttons = {
        { "Duplicate", "Copies it right after itself", [this] { actions.run ("edit.duplicate", this); }, {} },
        { "Loop it", "Plays just this stretch over and over", [this] { actions.run ("clip.loopPlayback", this); }, {} },
        { "Delete", "Takes its notes and points away", [this] { actions.run ("edit.delete", this); }, {} },
    };
    b.rows = { start, end, length, around, stretch, buttons };
    return b;
}

PortalBlock NotesView::describeBeatRows()
{
    // A beat clip's rows, which both the Beat view and this panel draw.
    PortalBlock b;
    b.id = "beatRows";
    b.heading = [] { return juce::String ("Beat clip"); };
    b.shown = [this] { return source != nullptr && namedLanes(); };
    const auto usual = [this] { return (double) ThemeLookAndFeel::theme (*this).size.beatRow; };
    auto height = rowOf (PortalRow::Kind::slider, "notes.beat.rowHeight", "Row height", "How tall each row is here (Alt+wheel does this too)");
    height.min = 8.0;
    height.max = 120.0;
    height.neutral = usual();
    height.lowest = 4.0;
    height.highest = 400.0;
    height.text = [] (double v) { return juce::String (juce::roundToInt (v)) + " px"; };
    height.get = [this] { return (double) rowHeight(); };
    height.set = [this, usual] (double v)
    {
        rowZoom = juce::jlimit (0.5, 4.0, v / usual());
        resized();
        repaint();
    };
    b.rows = { height };
    return b;
}

PortalBlock NotesView::describeRecording()
{
    // While recording into the clip: the song's Quantize recorded notes, here where the eye is.
    PortalBlock b;
    b.id = "recording";
    b.heading = [] { return juce::String ("Recording"); };
    b.shown = [this] { return source != nullptr && edit.getTransport().isRecording(); };
    b.rows = recordRows ("notes.now");
    return b;
}

PortalBlock NotesView::describeLane()
{
    // The lane last clicked, by its header or in it; with points selected, theirs too. Its options are the clip's.
    PortalBlock b;
    b.id = "lane";
    b.shown = [this] { return laneStack->selectedKind().has_value(); };
    const auto kind = [this] { return laneStack->selectedKind().value_or (lanes::velocity); };
    const auto points = [this] { return laneStack->points().size(); };
    b.heading = [kind, points]
    {
        const auto n = points();
        return laneKindName (kind()) + " lane" + (n == 0 ? juce::String() : n == 1 ? juce::String (", 1 point") : ", " + juce::String (n) + " points");
    };
    const auto isBend = [kind] { return kind() == lanes::pitchBend; };
    const auto isCurve = [this] { return laneStack->selectedCurve() != nullptr; };
    const auto isController = [isBend, isCurve] { return isCurve() && ! isBend(); };
    const auto hasPoints = [isCurve, points] { return isCurve() && points() > 0; };
    const auto oneStep = [this] (PortalRow row) { row.dragStarted = [this] { begin(); }; return row; };   // a drag or a typed value: one undo step

    // What it shows: the usual kinds, its own when it's another CC, and the rest behind a menu.
    const auto kindsHere = [this, kind]
    {
        std::vector<int> kinds;
        for (auto k : mainLaneKinds())
            if (! namedLanes() || isStalkLane (k))
                kinds.push_back (k);
        if (std::find (kinds.begin(), kinds.end(), kind()) == kinds.end())
            kinds.push_back (kind());
        return kinds;
    };
    auto shows = choiceRow ("notes.lane.shows", "Shows", "What this lane shows. Another lane showing it already swaps with this one", {},
                            [kindsHere, kind]
                            {
                                const auto kinds = kindsHere();
                                return (int) (std::find (kinds.begin(), kinds.end(), kind()) - kinds.begin());
                            },
                            [this, kindsHere, kind] (int i)
                            {
                                const auto kinds = kindsHere();
                                if (juce::isPositiveAndBelow (i, (int) kinds.size()))
                                    laneStack->changeKind (kind(), kinds[(size_t) i]);
                                else
                                    laneStack->showKindMenu (*portal, kind());
                            });
    shows.options = [this, kindsHere]
    {
        juce::StringArray names;
        for (auto k : kindsHere())
            names.add (laneKindName (k));
        if (! namedLanes())
            names.add ("Other controller...");
        return names;
    };
    auto height = rowOf (PortalRow::Kind::slider, "notes.lane.height", "Height", "How tall this lane is, in this and every clip, until you close the app");
    height.min = 20.0;
    height.max = 400.0;
    height.neutral = 64.0;
    height.lowest = 1.0;
    height.highest = 2000.0;   // held to the shortest and tallest a lane can be
    height.text = [] (double v) { return juce::String (juce::roundToInt (v)) + " px"; };
    height.get = [this, kind] { return (double) laneStack->heightOfKind (kind()); };
    height.set = [this, kind] (double v) { laneStack->setHeightOfKind (kind(), juce::roundToInt (v)); };

    auto range = rowOf (PortalRow::Kind::slider, "notes.lane.bendRange", "Bend range", "What the top and bottom of the lane mean, in semitones. Set it to the synth's own range so they agree; saved with this clip");
    range.min = 1.0;
    range.max = 48.0;
    range.neutral = 2.0;
    range.text = [] (double v) { return juce::String (juce::CharPointer_UTF8 ("\xc2\xb1")) + juce::String (juce::roundToInt (v)) + " st"; };
    range.parse = [] (const juce::String& typed) { return std::optional<double> (typed.retainCharacters ("0123456789.").getDoubleValue()); };
    range.get = [this] { auto* c = shownClip(); return c != nullptr ? (double) bendRange (*c) : 2.0; };
    range.set = [this] (double v) { if (auto* c = shownClip()) { setBendRange (*c, juce::roundToInt (v)); repaint(); } };
    auto snapCentre = percentRow ("notes.lane.centre", "Snap to centre within", "A bend drawn or dragged this close to the centre line lands on it (Alt: free). 0 is off; saved for you", 25.0, 3.0,
                                  [this] { return (double) viewOptions.bendSnap; }, [this] (double v) { viewOptions.bendSnap = juce::roundToInt (v); viewChanged(); });

    const auto options = [this, kind] { auto* c = shownClip(); return c != nullptr ? laneOptions (*c, kind()) : LaneOptions(); };
    const auto change = [this, kind, options] (std::function<void (LaneOptions&)> edit)
    {
        auto* c = shownClip();
        if (c == nullptr)
            return;
        auto o = options();
        edit (o);
        begin();
        setLaneOptions (*c, kind(), o);
        repaint();
    };
    auto resets = toggleRow ("notes.lane.reset", "Reset at the clip's end", "The controller goes back to its resting value just before the clip ends, so nothing after it is left bent or held; saved with this clip",
                             [options] { return options().resetAtEnd; }, [change] (bool on) { change ([on] (LaneOptions& o) { o.resetAtEnd = on; }); });
    auto values = choiceRow ("notes.lane.values", "Value shown as", "How this lane's values read: as MIDI sends them, as a percentage, or On and Off for a switch such as a pedal; saved with this clip", { "0-127", "%", "On / Off" },
                             [options] { return (int) options().values; }, [change] (int i) { change ([i] (LaneOptions& o) { o.values = (LaneOptions::Values) i; }); });
    auto lines = choiceRow ("notes.lane.lines", "New lines are", "What a point you add or draw does until the next one: run to it in a straight line, or hold its value and step; saved with this clip", { "Straight", "Stepped" },
                            [options] { return options().newLinesStep ? 1 : 0; }, [change] (int i) { change ([i] (LaneOptions& o) { o.newLinesStep = i == 1; }); });

    // The selected points. A value set here goes to each of them.
    const auto eachPoint = [this] (const std::function<void (CurvePoint&)>& edit)
    {
        const auto lane = laneStack->selectedCurve();
        if (lane == nullptr)
            return;
        const auto all = lane->points();
        for (auto i : laneStack->points())
            if (juce::isPositiveAndBelow (i, (int) all.size()))
            {
                auto p = all[(size_t) i];
                edit (p);
                lane->set (i, p);
            }
        repaint();
    };
    const auto first = [this]
    {
        const auto lane = laneStack->selectedCurve();
        const auto all = lane != nullptr ? lane->points() : CurvePoints();
        const auto i = laneStack->points().isEmpty() ? -1 : laneStack->points()[0];
        return juce::isPositiveAndBelow (i, (int) all.size()) ? all[(size_t) i] : CurvePoint();
    };
    auto value = rowOf (PortalRow::Kind::slider, "notes.lane.value", "Value", "The selected points' value, typed as it reads; several selected all go to it");
    value.step = 0.0;
    value.text = [this] (double v) { const auto lane = laneStack->selectedCurve(); return lane != nullptr ? lane->text ((float) v) : juce::String(); };
    value.parse = [this] (const juce::String& typed) -> std::optional<double>
    {
        const auto lane = laneStack->selectedCurve();
        const auto v = lane != nullptr ? lane->parse (typed) : std::nullopt;
        return v.has_value() ? std::optional<double> (*v) : std::nullopt;
    };
    value.get = [first] { return (double) first().value; };
    value.set = [eachPoint] (double v) { eachPoint ([v] (CurvePoint& p) { p.value = (float) v; }); };
    auto bend = percentRow ("notes.lane.bend", "Bend", "How the line after each selected point bends: up above 0, down below it", 100.0, 0.0,
                            [first] { return first().step ? 0.0 : 100.0 * first().curve / maxCurve; },
                            [eachPoint] (double v) { eachPoint ([v] (CurvePoint& p) { p.curve = (float) (v / 100.0) * maxCurve; p.step = false; }); });
    bend.min = -100.0;
    auto shape = choiceRow ("notes.lane.shape", "Shape", "The line after each selected point: straight, bent, an S (a new point at its middle), or holding until the next point", { "Straight", "Bend", "S-curve", "Step" },
                            [first] { return first().step ? 3 : std::abs (first().curve) > 0.0f ? 1 : 0; },
                            [this] (int i)
                            {
                                const auto lane = laneStack->selectedCurve();
                                if (lane == nullptr)
                                    return;
                                begin();
                                auto chosen = laneStack->points();
                                chosen.sort();
                                for (int n = chosen.size(); --n >= 0;)   // from the last: an S adds a point after its own
                                    setShape (*lane, chosen[n], (Shape) i);
                                if ((Shape) i == Shape::sCurve && chosen.size() > 1)
                                    laneStack->selectLane (lane->kind());   // the new points renumbered the others
                                repaint();
                            });

    b.rows = { shows, height, when (oneStep (range), isBend, 0), when (snapCentre, isBend, 0), when (resets, isCurve, 0), when (values, isController, 0), when (lines, isCurve, 0),
               when (oneStep (value), hasPoints, 0), when (oneStep (bend), hasPoints, 0), when (shape, hasPoints, 0) };
    return b;
}

std::vector<PortalRow> NotesView::recordRows (const juce::String& prefix)
{
    // Quantize recorded notes: in Notes settings, and again in Now while recording (the same values, on purpose).
    const auto song = [this] { return notesSettingsOf (edit); };
    const auto setSong = [this] (std::function<void (NotesSettings&)> change)
    {
        auto s = notesSettingsOf (edit);
        change (s);
        setNotesSettings (edit, s);
        refresh();
    };
    juce::StringArray recordNames;
    for (const auto* name : recordGrids)
        recordNames.add (juce::String (name).toUpperCase());
    auto recordGrid = choiceRow (prefix + ".recordGrid", "Grid", "The grid recorded notes land on: the song's, or one of its own. Recording can't follow a typed grid like 1/5: those notes stay as played, and Q puts them on it after",
                                 {}, [song]
                                 {
                                     const auto own = song().recordGrid;
                                     for (int i = 0; own && i < (int) std::size (recordGrids); ++i)
                                         if (gridName (*own).equalsIgnoreCase (recordGrids[i]))
                                             return i + 1;
                                     return 0;
                                 },
                                 [setSong] (int i) { setSong ([i] (NotesSettings& s) { s.recordGrid = i > 0 ? parseGrid (recordGrids[i - 1]) : std::nullopt; }); });
    recordGrid.options = [this, recordNames]
    {
        auto list = recordNames;
        const auto lands = recordQuantisationType (quantizeBeats (edit, edit.getTransport().getPosition())) != "(none)";
        list.insert (0, lands ? "The song's" : "The song's (can't: " + gridName (gridOf (edit)) + ")");
        return list;
    };
    const auto recording = [song] { return song().quantizeInput; };
    return {
        toggleRow (prefix + ".recordQuantize", "Quantize recorded notes", "Notes you record land on the grid",
                   [song] { return song().quantizeInput; }, [setSong] (bool on) { setSong ([on] (NotesSettings& s) { s.quantizeInput = on; }); }),
        when (recordGrid, recording),
        when (percentRow (prefix + ".recordStrength", "Strength", "How far recorded notes move toward the grid", 100.0, 100.0,
                          [song] { return song().recordAmount * 100.0; }, [setSong] (double v) { setSong ([v] (NotesSettings& s) { s.recordAmount = v / 100.0; }); }), recording),
    };
}

std::vector<PortalBlock> NotesView::describeSettings()
{
    const auto group = [] (const juce::String& id, const juce::String& name, const juce::String& saved, std::vector<PortalRow> rows)
    {
        PortalBlock b;
        b.id = id;
        b.heading = [name] { return name; };
        for (auto& row : rows)
            row.tip += ". " + saved;
        b.rows = std::move (rows);
        return b;
    };

    // This clip. Every change is one undo step. (The panel asks for values with no clip open too.)
    const auto onClip = [this] (std::function<void (te::MidiClip&)> change)
    {
        if (auto* clip = shownClip())
        {
            begin();
            change (*clip);
        }
    };
    const auto isLooping = [this] { auto* clip = shownClip(); return clip != nullptr && loops (*clip); };
    const auto timeOf = [this] (double songBeat) { return edit.tempoSequence.toTime (te::BeatPosition::fromBeats (songBeat)); };
    auto loop = toggleRow ("notes.clip.loop", "Loop", "The clip repeats its loop to its end", isLooping,
                           [onClip] (bool on) { onClip ([on] (te::MidiClip& c) { setLooping (c, on); }); });
    loop.enabled = [this] { auto* clip = shownClip(); return clip != nullptr && clip->canLoop(); };
    auto colour = rowOf (PortalRow::Kind::custom, "notes.clip.colour", "Colour", "The clip's colour here and in the arrangement: its track's (or the theme's clip colour, in a theme that colours clips alike), or one of its own");
    colour.make = [this] { return std::make_unique<ColourField> ([this] { return shownClip(); }); };
    colour.update = [] (juce::Component& c) { c.repaint(); };
    colour.beside = true;
    auto groove = rowOf (PortalRow::Kind::custom, "notes.clip.groove", "Groove", "The clip's groove: swing, or a feel taken from another clip. Drag it up or down for how much plays");
    groove.make = [this]
    {
        auto b = std::make_unique<GrooveButton> ([this] { return shownClip(); }, actions, *this);
        b->dropDown = true;
        b->onAmounts = [this] { openAdjustment ("groove"); };
        return b;
    };
    groove.update = [] (juce::Component& c) { static_cast<GrooveButton&> (c).refresh(); };
    groove.beside = true;
    auto crop = rowOf (PortalRow::Kind::buttons, "notes.clip.crop", "Crop to clip", "Deletes the notes outside what the clip plays and cuts those across its edges");
    crop.buttons = { { "Crop to clip", crop.tip, [this] { cropToClip(); }, [this] { return source != nullptr && ! notes.empty(); } } };
    auto clip = group ("clip", "This clip", "Saved with this clip", {
        fieldRow ("notes.clip.name", "Name", "The clip's name", [this] { auto* c = shownClip(); return c != nullptr ? c->getName() : juce::String(); },
                  [onClip] (const juce::String& name) { onClip ([name] (te::MidiClip& c) { c.setName (name.trim()); }); }),
        colour,
        loop,
        when (fieldRow ("notes.clip.loopLength", "Loop length", "How long the loop is, in bars.beats.ticks: 2 is two bars, 0.3 three beats, 1/4 a note value",
                        [this] { return source != nullptr ? lengthText (edit, source->songOffset() + source->loop().getStart(), source->loop().getLength()) : juce::String(); },
                        [this, onClip] (const juce::String& typed)
                        {
                            const auto now = source != nullptr ? source->loop() : juce::Range<double>();
                            if (const auto beats = parseLength (edit, source != nullptr ? source->songOffset() + now.getStart() : 0.0, typed))
                                onClip ([now, b = *beats] (te::MidiClip& c) { setLoopBeats (c, now.withLength (b)); });
                        }), isLooping),
        fieldRow ("notes.clip.start", "Clip start", "Where the clip starts in the song, in bars.beats.ticks; its notes stay where they are",
                  [this] { auto* c = shownClip(); return c != nullptr ? positionText (edit, c->getStartBeat().inBeats()) : juce::String(); },
                  [this, onClip, timeOf] (const juce::String& typed)
                  {
                      if (const auto beat = parsePosition (edit, typed))
                          onClip ([at = timeOf (*beat)] (te::MidiClip& c) { if (at < c.getPosition().getEnd()) c.setStart (at, true, false); });
                  }),
        fieldRow ("notes.clip.end", "Clip end", "Where the clip ends in the song, in bars.beats.ticks",
                  [this] { auto* c = shownClip(); return c != nullptr ? positionText (edit, c->getEndBeat().inBeats()) : juce::String(); },
                  [this, onClip, timeOf] (const juce::String& typed)
                  {
                      if (const auto beat = parsePosition (edit, typed))
                          onClip ([at = timeOf (*beat)] (te::MidiClip& c) { if (at > c.getPosition().getStart()) c.setEnd (at, true); });
                  }),
        toggleRow ("notes.clip.early", "Play early notes", "A note that starts before the clip's start but runs into it plays from the start; off, only notes starting inside play",
                   [this] { auto* c = shownClip(); return c != nullptr && playsEarlyNotes (*c); },
                   [onClip] (bool on) { onClip ([on] (te::MidiClip& c) { setPlaysEarlyNotes (c, on); }); }),
        groove,
        crop,
    });

    // This song: not undoable, like the grid (they're how you work).
    const auto song = [this] { return notesSettingsOf (edit); };
    const auto setSong = [this] (std::function<void (NotesSettings&)> change)
    {
        auto s = notesSettingsOf (edit);
        change (s);
        setNotesSettings (edit, s);
        refresh();
    };
    const auto setGridTo = [this] (std::function<void (Grid&)> change)
    {
        auto g = gridOf (edit);
        change (g);
        setGrid (edit, g);
        refresh();
    };
    const auto hasScale = [song] { return song().scale >= 0; };
    const auto isCustom = [this] { return gridOf (edit).value == Grid::Value::custom; };
    const auto songToggle = [song, setSong] (const juce::String& id, const juce::String& label, const juce::String& tip, bool NotesSettings::* value)
    {
        return toggleRow (id, label, tip, [song, value] { return song().*value; }, [setSong, value] (bool on) { setSong ([value, on] (NotesSettings& s) { s.*value = on; }); });
    };
    juce::StringArray gridNames, scaleNames { "Off" }, rootNames;
    for (int v = 0; v < (int) Grid::Value::custom; ++v)
        gridNames.add (gridName ({ (Grid::Value) v }));
    gridNames.add ("Custom");
    for (const auto& s : scales())
        scaleNames.add (s.name);
    for (int key = 0; key < 12; ++key)
        rootNames.add (juce::MidiMessage::getMidiNoteName (key, true, false, 4));
    std::vector<PortalRow> songRows {
        choiceRow ("notes.song.grid", "Grid", "What notes and clips snap to, here and in the arrangement. Auto follows the zoom; Custom takes any division you type",
                   gridNames, [this] { return (int) gridOf (edit).value; }, [setGridTo] (int i) { setGridTo ([i] (Grid& g) { g.value = (Grid::Value) i; }); }),
        when (fieldRow ("notes.song.gridCustom", "Division", "Any division: a note value like 1/5 or 1/7 (five or seven to a bar of 4/4), 3 per beat, 5 per bar",
                        [this] { auto g = gridOf (edit); g.snap = true; return gridName (g); },
                        [setGridTo] (const juce::String& typed)
                        {
                            if (auto g = parseGrid (typed))
                                setGridTo ([&g] (Grid& now) { g->snap = now.snap; now = *g; });
                        }), isCustom),
        when (choiceRow ("notes.song.gridFeel", "Feel", "Straight steps, triplets (three in the time of two) or dotted ones (half as long again)", { "Straight", "Triplets", "Dotted" },
                         [this] { return (int) gridOf (edit).feel; }, [setGridTo] (int i) { setGridTo ([i] (Grid& g) { g.feel = (Grid::Feel) i; }); }),
              [isCustom] { return ! isCustom(); }),
        toggleRow ("notes.song.snap", "Snap", "Notes and clips land on the grid; off, anywhere (Alt frees a single drag)",
                   [this] { return gridOf (edit).snap; }, [setGridTo] (bool on) { setGridTo ([on] (Grid& g) { g.snap = on; }); }),
        choiceRow ("notes.song.scale", "Scale", "The song's scale, for the rows here and the options under it", scaleNames,
                   [song] { return song().scale + 1; }, [setSong] (int i) { setSong ([i] (NotesSettings& s) { s.scale = i - 1; }); }),
        when (choiceRow ("notes.song.scaleRoot", "Root", "The scale's first note", rootNames,
                         [song] { return song().scaleRoot; }, [setSong] (int i) { setSong ([i] (NotesSettings& s) { s.scaleRoot = i; }); }), hasScale),
        when (songToggle ("notes.song.scaleRows", "Highlight its rows", "The scale's rows are lit, its root's stronger", &NotesSettings::highlightScale), hasScale),
        when (songToggle ("notes.song.scaleFold", "Fold to the scale", "Only the scale's rows show, and any other row holding a note", &NotesSettings::foldToScale), hasScale),
        when (songToggle ("notes.song.scaleDraw", "Draw in the scale", "Each note you draw, or move up or down, lands on the scale's nearest note (so a chord's shape can change)", &NotesSettings::drawInScale), hasScale),
        songToggle ("notes.song.noteNames", "Note names on notes", "Each note shows its name, where there's room", &NotesSettings::noteNames),
    };
    for (auto& row : recordRows ("notes.song"))   // Quantize recorded notes, with its grid and strength
        songRows.push_back (std::move (row));
    songRows.push_back (percentRow ("notes.song.quantizeStrength", "Quantize strength for Q", "How far the Q key moves notes toward the grid", 100.0, 100.0,
                                    [song] { return song().quantizeAmount * 100.0; }, [setSong] (double v) { setSong ([v] (NotesSettings& s) { s.quantizeAmount = v / 100.0; }); }));
    auto thisSong = group ("song", "This song", "Saved with this song", std::move (songRows));

    // View: how any clip shows here.
    using View = NoteViewOptions;
    const auto changed = [this] { viewChanged(); };
    const auto viewToggle = [this, changed] (const juce::String& id, const juce::String& label, const juce::String& tip, bool View::* value)
    {
        return toggleRow (id, label, tip, [this, value] { return viewOptions.*value; }, [this, changed, value] (bool on) { viewOptions.*value = on; changed(); });
    };
    const auto others = [this] { return viewOptions.otherClips; };
    auto tracks = rowOf (PortalRow::Kind::buttons, "notes.view.otherTracks", "Tracks", "The tracks whose clips show (the tracks are saved with this song)");
    tracks.buttons = { { "Choose tracks...", tracks.tip, {}, {} } };
    tracks.buttons[0].click = [this] { showTrackMenu (*portal); };
    auto tallest = rowOf (PortalRow::Kind::slider, "notes.view.tallestLane", "Tallest lane", "How tall a lane under the notes can be made, as a multiple of its usual height");
    tallest.min = 2.0;
    tallest.max = 8.0;
    tallest.neutral = 4.0;
    tallest.text = [] (double v) { return juce::String (juce::roundToInt (v)) + juce::String (juce::CharPointer_UTF8 ("\xc3\x97")); };
    tallest.get = [this] { auto* storage = appStorage(); return storage != nullptr ? (double) storage->getLaneTallest() : 4.0; };
    tallest.set = [this] (double v)
    {
        if (auto* storage = appStorage())
            storage->setLaneTallest (juce::roundToInt (v));
        resized();
        repaint();
    };
    auto view = group ("view", "View", "Saved for you, the same in every song", {
        viewToggle ("notes.view.otherClips", "Other clips' notes", "Other MIDI clips' notes, faint behind these, where they play in the song", &View::otherClips),
        when (percentRow ("notes.view.otherStrength", "Strength", "How strongly they show; double-click for the theme's own", View::strongest, 0.0,
                          [this]
                          {
                              return viewOptions.otherClipsStrength > 0 ? (double) viewOptions.otherClipsStrength
                                                                       : 100.0 * ThemeLookAndFeel::theme (*this).partsOf ("arrangement/notes/ghost").clip.fill;
                          },
                          [this, changed] (double v) { viewOptions.otherClipsStrength = juce::roundToInt (v); changed(); }), others),
        when (choiceRow ("notes.view.otherFrom", "From", "Whose clips show: every MIDI track's, only this track's other clips, or tracks you pick", { "Every track", "This track", "Tracks I pick" },
                         [this] { return (int) viewOptions.from; }, [this, changed] (int i) { viewOptions.from = (View::From) i; changed(); }), others),
        when (tracks, [this] { return viewOptions.otherClips && viewOptions.from == View::From::picked; }),
        choiceRow ("notes.view.follow", "Follow the playhead", "While the song plays through this clip: the view stays put, turns a page when the playhead leaves it, or moves with it. Scrolling or zooming by hand stops it until the next Play",
                   { "Off", "Page", "Smooth" }, [this] { return (int) viewOptions.follow; }, [this, changed] (int i) { viewOptions.follow = (View::Follow) i; followHeld = false; changed(); }),
        viewToggle ("notes.view.velocityStrength", "Velocity as note strength", "Soft notes are drawn fainter than loud ones", &View::velocityAsStrength),
        viewToggle ("notes.view.hearKeys", "Hear keys when clicked", "A click on the keyboard at the left plays that note", &View::hearKeys),
        viewToggle ("notes.view.velocityLane", "Open the velocity lane", "A clip opens with the velocity lane showing, at the top of its lanes, until you choose its lanes yourself", &View::velocityLane),
        viewToggle ("notes.view.dataLanes", "Open lanes holding data", "A clip with pitch bend, mod wheel or other controller data opens with those lanes showing, until you choose its lanes yourself", &View::dataLanes),
        tallest,
    });
    return { std::move (clip), std::move (thisSong), std::move (view) };
}

void NotesView::showTrackMenu (juce::Component& near)
{
    juce::PopupMenu menu;
    const auto picked = notesSettingsOf (edit).otherClipsFrom;
    juce::Component::SafePointer<NotesView> safe (this);
    for (auto* track : te::getAudioTracks (edit))
        if (playsMidi (*track) && ! isBeatTrack (*track))
            menu.addItem (track->getName(), true, std::find (picked.begin(), picked.end(), track->itemID) != picked.end(), [safe, id = track->itemID]
            {
                if (safe == nullptr)
                    return;
                auto s = notesSettingsOf (safe->edit);
                std::erase_if (s.otherClipsFrom, [&safe] (te::EditItemID t) { return te::findTrackForID (safe->edit, t) == nullptr; });   // deleted since
                if (std::erase (s.otherClipsFrom, id) == 0)
                    s.otherClipsFrom.push_back (id);
                setNotesSettings (safe->edit, s);
                safe->refresh();
            });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (near).withMousePosition());
}

PortalDescription NotesView::describePortal()
{
    PortalDescription d;
    d.key = "notes";
    d.element = "arrangement/notes/portal";
    d.settingsName = "Notes settings";
    d.now = describeNow();
    d.settings = describeSettings();
    d.tabs = adjustments->tabs();
    d.openByDefault = { "groove", "quantize" };   // DRAFT (properties-portal.md taste item 3)
    return d;
}
} // namespace wwd
