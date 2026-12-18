#include "NotesView.h"
#include "theme/Material.h"
#include "theme/ThemeText.h"
#include "engine/AudioEngine.h"
#include "engine/Beat.h"
#include "engine/Mixer.h"
#include "engine/Song.h"
#include "engine/Transport.h"
#include "theme/Elements.h"
#include <numeric>

namespace wwd
{
namespace
{
struct ToolInfo { NotesView::Tool tool; const char* action; };
const ToolInfo toolList[] = {
    { NotesView::Tool::pointer, "notes.pointerTool" }, { NotesView::Tool::draw, "notes.drawTool" },
    { NotesView::Tool::split, "notes.splitTool" },     { NotesView::Tool::erase, "notes.eraseTool" },
};

/** A tool's icon in a unit square (DRAFT shapes, until M14's icon pass): stroked in the button's text colour. */
juce::Path toolIcon (NotesView::Tool tool)
{
    juce::Path p;
    switch (tool)
    {
        case NotesView::Tool::pointer:   // an arrow
            p.startNewSubPath (0.25f, 0.1f); p.lineTo (0.25f, 0.85f); p.lineTo (0.45f, 0.65f); p.lineTo (0.6f, 0.95f);
            p.lineTo (0.7f, 0.9f); p.lineTo (0.55f, 0.6f); p.lineTo (0.8f, 0.6f); p.closeSubPath();
            break;
        case NotesView::Tool::draw:      // a pencil
            p.startNewSubPath (0.15f, 0.85f); p.lineTo (0.2f, 0.65f); p.lineTo (0.7f, 0.15f); p.lineTo (0.85f, 0.3f);
            p.lineTo (0.35f, 0.8f); p.closeSubPath();
            break;
        case NotesView::Tool::split:     // a razor blade (cut edge, slot) over the line it cuts along
            p.startNewSubPath (0.1f, 0.65f); p.lineTo (0.1f, 0.35f); p.lineTo (0.9f, 0.35f); p.lineTo (0.9f, 0.65f); p.closeSubPath();
            p.addRectangle (0.3f, 0.45f, 0.4f, 0.1f);
            p.startNewSubPath (0.5f, 0.05f); p.lineTo (0.5f, 0.25f);
            p.startNewSubPath (0.5f, 0.75f); p.lineTo (0.5f, 0.95f);
            break;
        case NotesView::Tool::erase:     // an eraser
            p.startNewSubPath (0.1f, 0.6f); p.lineTo (0.5f, 0.2f); p.lineTo (0.9f, 0.6f); p.lineTo (0.65f, 0.85f);
            p.lineTo (0.35f, 0.85f); p.closeSubPath();
            p.startNewSubPath (0.3f, 0.4f); p.lineTo (0.7f, 0.8f);
            break;
    }
    return p;
}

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

/** A tool's pointer (9.10 f): its icon, drawn from the theme (ink with a halo so it reads on any fill) at the
    display's scale so it stays crisp, hotspot at the tool's working point. */
juce::MouseCursor toolCursor (const Theme& t, NotesView::Tool tool, float scale)
{
    const auto logical = (float) (t.size.row + t.size.row / 4);
    const auto side = juce::roundToInt (logical * scale);
    const auto pad = (float) t.space.xs * scale;
    const auto span = (float) side - 2 * pad;
    juce::Image image (juce::Image::ARGB, side, side, true);
    {
        juce::Graphics g (image);
        auto icon = toolIcon (tool);
        icon.applyTransform (juce::AffineTransform::scale (span).translated (pad, pad));
        g.setColour (t.roles.surface);
        g.strokePath (icon, juce::PathStrokeType ((float) t.line * 3.0f * scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (t.roles.textPrimary);
        g.strokePath (icon, juce::PathStrokeType ((float) t.line * 1.5f * scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    const auto at = [&] (float x, float y) { return juce::Point<int> (juce::roundToInt (pad + span * x), juce::roundToInt (pad + span * y)); };
    const auto hot = tool == NotesView::Tool::draw ? at (0.15f, 0.85f)       // the pencil's point
                   : tool == NotesView::Tool::erase ? at (0.5f, 0.8f)       // the eraser's edge
                   : at (0.5f, 0.5f);                                       // the blade's cut
    return juce::MouseCursor (image, hot.x, hot.y, scale);
}

/** A tool's button. A tool with variants opens them on a press held 400 ms (Adobe's tool groups; DRAFT time) and shows
    a small mark in its corner that says so; one without has no mark. A right-click never opens variants. */
class ToolButton final : public juce::TextButton, private juce::Timer
{
public:
    explicit ToolButton (NotesView::Tool t) : tool (t) { setWantsKeyboardFocus (false); }

    std::function<void()> onVariants;
    /** True once, after a held press opened the menu: the click that ends it changes nothing. */
    bool takeHeld() { return std::exchange (held, false); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        held = false;
        if (e.mods.isPopupMenu())   // a right-click never switches the tool or opens variants
            return;
        if (onVariants != nullptr)
            startTimer (400);
        juce::TextButton::mouseDown (e);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        stopTimer();
        if (e.mods.isPopupMenu())
            return;
        juce::TextButton::mouseUp (e);
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto on = getToggleState();
        getLookAndFeel().drawButtonBackground (g, *this, findColour (on ? buttonOnColourId : buttonColourId), highlighted, down);
        const auto area = getLocalBounds().toFloat().reduced ((float) t.space.xs);
        const auto side = std::min (area.getWidth(), area.getHeight());
        auto icon = toolIcon (tool);
        icon.applyTransform (juce::AffineTransform::scale (side).translated (area.getCentreX() - side / 2, area.getCentreY() - side / 2));
        g.setColour (findColour (on ? textColourOnId : textColourOffId));
        g.strokePath (icon, juce::PathStrokeType ((float) t.line * 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (onVariants != nullptr)   // the variants mark: a small triangle in the bottom-right corner, in the icon's colour
        {
            const auto r = getLocalBounds().toFloat().reduced ((float) t.space.xxs);
            const auto m = (float) t.space.xs + (float) t.line;
            juce::Path mark;
            mark.addTriangle (r.getRight(), r.getBottom() - m, r.getRight(), r.getBottom(), r.getRight() - m, r.getBottom());
            g.fillPath (mark);
        }
    }

    const NotesView::Tool tool;

private:
    bool held = false;

    void timerCallback() override
    {
        stopTimer();
        if (isDown() && onVariants != nullptr)
        {
            held = true;
            onVariants();
        }
    }
};
} // namespace

/** A pen shape's button in the tool options bar: its icon, lit when it is the pen. */
class PenButton final : public juce::TextButton
{
public:
    explicit PenButton (PenShape s) : shape (s) { setWantsKeyboardFocus (false); }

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

/** The slim row across the top of the panel (midi-tools.md): a button per tool, the current one lit. */
class NotesView::ToolRow final : public juce::Component
{
public:
    ToolRow (NotesView& v) : view (v), groove ([&v] { auto* c = dynamic_cast<ClipNotes*> (v.source.get()); return c != nullptr ? &c->getClip() : nullptr; }, v.actions, v)
    {
        tagElement (*this, "arrangement/notes/tools");
        addAndMakeVisible (groove);
        groove.onOpen = [&v] { v.openOperations (NoteOperations::Section::groove); };
        groove.setTooltip ("The clip's groove: swing, or a feel taken from another clip. Drag up or down to change the amount; "
                           "click for the Groove section of the operations panel.");   // DRAFT wording
        addAndMakeVisible (panelButton);
        addAndMakeVisible (ghostButton);
        ghostButton.setWantsKeyboardFocus (false);
        ghostButton.onClick = [&v] { v.actions.run ("notes.ghosts", &v); };
        panelButton.setWantsKeyboardFocus (false);
        panelButton.onClick = [&v] { v.actions.run ("notes.operations", &v); };
        for (const auto& info : toolList)
        {
            auto* b = buttons.add (new ToolButton (info.tool));
            b->onClick = [this, b, t = info.tool] { if (! b->takeHeld()) view.setTool (t); };
            addAndMakeVisible (b);
        }
        // The current tool's options, after a divider: Draw's pen shapes and step width (9.10 a).
        for (const auto& [shape, name] : penShapes())
        {
            auto* b = penButtons.add (new PenButton (shape));
            b->onClick = [&v, id = penActionOf (shape)] { v.actions.run (id, &v); };
            addChildComponent (b);
        }
        alignLabel.setText ("Align selection to", juce::dontSendNotification);
        ThemeLookAndFeel::setTextStyle (alignLabel, TextStyle::label);
        alignLabel.setBorderSize ({});   // its text starts at its left edge, so the room after the divider is the room before it
        addChildComponent (alignLabel);
        alignBox.addItemList ({ "The grid", "The notes' own edges" }, 1);
        alignBox.setTooltip ("Where the box round several selected notes goes: out to the grid's lines, or hugging the notes' own edges "
                             "(Duplicate then follows the notes). Also in the selection's right-click.");
        alignBox.onChange = [this] { view.setAlignToNotes (alignBox.getSelectedItemIndex() == 1); };
        addChildComponent (alignBox);
        stepLabel.setText ("Step width", juce::dontSendNotification);
        ThemeLookAndFeel::setTextStyle (stepLabel, TextStyle::label);
        stepLabel.setBorderSize ({});
        addChildComponent (stepLabel);
        stepWidth.setTooltip ("How wide a step the Sine, Triangle, Square and Random pens use, from the grid's step. "
                              "The wheel while drawing changes it by steps; Alt and the wheel, freely.");
        stepWidth.onChange = [this]
        {
            if (const auto id = stepWidth.getSelectedId(); id > 0)
                view.controllers->penScale = (double) (id - 1 + ControllerLanes::penScaleMin);
        };
        for (int k = ControllerLanes::penScaleMin; k <= ControllerLanes::penScaleMax; ++k)
            stepWidth.addItem (k == 0 ? juce::String ("Grid step") : k > 0 ? juce::String (1 << k) + " grid steps" : "1/" + juce::String (1 << -k) + " step",
                               k - ControllerLanes::penScaleMin + 1);
        addChildComponent (stepWidth);
        refresh();
    }

    void refresh()
    {
        const auto drawing = view.tool == Tool::draw;
        for (auto* b : penButtons)
        {
            b->setVisible (drawing);
            b->setToggleState (view.controllers->pen == b->shape, juce::dontSendNotification);
            for (const auto& [shape, name] : penShapes())
                if (shape == b->shape)
                    b->setTooltip (juce::String (name) + ": what the Draw tool paints in the velocity and controller lanes. Shift+P cycles the shapes.");
        }
        const auto usesStep = drawing && penUsesStep (view.controllers->pen);
        stepWidth.setVisible (usesStep);
        stepLabel.setVisible (usesStep);
        const auto selecting = view.tool == Tool::pointer;
        alignLabel.setVisible (selecting);
        alignBox.setVisible (selecting);
        alignBox.setSelectedItemIndex (view.alignToNotes() ? 1 : 0, juce::dontSendNotification);
        {
            const auto scale = view.controllers->penScale;
            if (std::abs (scale - std::round (scale)) < 1.0e-6)
                stepWidth.setSelectedId ((int) std::round (scale) - ControllerLanes::penScaleMin + 1, juce::dontSendNotification);
            else   // a free width from Alt and the wheel: named, not in the list
                stepWidth.setText (juce::String (std::pow (2.0, scale), 2) + " grid steps", juce::dontSendNotification);
        }
        resized();
        for (int i = 0; i < buttons.size(); ++i)
        {
            const auto* info = findAction (toolList[i].action);
            const auto key = view.actions.shortcutOf != nullptr ? view.actions.shortcutOf (info->id) : juce::String();
            buttons[i]->setToggleState (view.tool == toolList[i].tool, juce::dontSendNotification);
            buttons[i]->setTooltip (info->name + (key.isNotEmpty() ? "  (" + key + "; hold the key to borrow)" : juce::String()) + ". " + info->description + "."
                                    + (buttons[i]->onVariants != nullptr ? " Hold for more tools." : juce::String()));
        }
        groove.refresh();
        panelButton.setToggleState (view.operationsShown, juce::dontSendNotification);
        ghostButton.setToggleState (notesSettingsOf (view.edit).ghosts, juce::dontSendNotification);
        ghostButton.setTooltip (findAction ("notes.ghosts")->description);
        const auto key = view.actions.shortcutOf != nullptr ? view.actions.shortcutOf ("notes.operations") : juce::String();
        panelButton.setTooltip (findAction ("notes.operations")->description + (key.isNotEmpty() ? "  (" + key + ")" : juce::String()));
        repaint();
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().reduced (t.space.xs, t.space.xxs);
        panelButton.setBounds (area.removeFromRight (juce::roundToInt (ThemeText::width (t, TextStyle::body, panelButton.getButtonText())) + 2 * t.space.l));
        area.removeFromRight (t.space.xxs);
        ghostButton.setBounds (area.removeFromRight (juce::roundToInt (ThemeText::width (t, TextStyle::body, ghostButton.getButtonText())) + 2 * t.space.l));
        area.removeFromRight (t.space.xxs);
        groove.setBounds (area.removeFromRight (groove.idealWidth()));
        for (auto* b : buttons)
        {
            b->setBounds (area.removeFromLeft (area.getHeight() + t.space.s));
            area.removeFromLeft (t.space.xxs);
        }
        // A divider with the same room each side, then the current tool's options (9.11 j).
        // Labels have no inset of their own (set up below), so the first control's visible edge is its left edge.
        const auto split = groupDivider (buttons.isEmpty() ? area.getX() : buttons.getLast()->getRight(), t.space.l, t.line);
        optionsStart = split.x;
        area.removeFromLeft (split.next - area.getX());
        const auto place = [&] (juce::Component& c, int width) { c.setBounds (area.removeFromLeft (width)); };
        // Each tool's options start at the divider, so a hidden tool's controls leave no gap.
        if (view.tool == Tool::draw)
        {
            for (auto* b : penButtons)
            {
                place (*b, area.getHeight() + t.space.s);
                area.removeFromLeft (t.space.xxs);
            }
            area.removeFromLeft (t.space.s);
            place (stepLabel, juce::roundToInt (ThemeText::width (t, TextStyle::label, stepLabel.getText())) + t.space.m);
            place (stepWidth, juce::roundToInt (ThemeText::width (t, TextStyle::body, "8 grid steps")) + 4 * t.space.l);
        }
        else if (view.tool == Tool::pointer)
        {
            place (alignLabel, juce::roundToInt (ThemeText::width (t, TextStyle::label, alignLabel.getText())) + t.space.m);
            place (alignBox, juce::roundToInt (ThemeText::width (t, TextStyle::body, "The notes' own edges")) + 4 * t.space.l);
        }
    }

    void lookAndFeelChanged() override
    {
        for (auto* label : { &alignLabel, &stepLabel })
            label->setColour (juce::Label::textColourId, ThemeLookAndFeel::theme (*this).roles.textMuted);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        paintHeader (g, *this, t, getLocalBounds().toFloat(), "arrangement/notes/tools", Side::bottom);
        const auto hasOptions = view.tool == Tool::draw || view.tool == Tool::pointer;
        const auto after = hasOptions ? visibleOptionsEnd() : buttons.isEmpty() ? 0 : buttons.getLast()->getRight();
        if (hasOptions && ! buttons.isEmpty())   // the divider between the tools and the tool's options
        {
            g.setColour (t.roles.divider);
            g.fillRect ((float) optionsStart, (float) t.space.xs, (float) t.line, (float) (getHeight() - 2 * t.space.xs));
        }
        // What's open, named between the tools and the Groove button.
        if (view.source != nullptr && ! buttons.isEmpty() && groove.getX() > after)
        {
            const auto free = juce::Rectangle<int>::leftTopRightBottom (after, 0, groove.getX(), getHeight()).reduced (t.space.s, 0);
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::small, view.source->name(), free.toFloat(), juce::Justification::centredRight);
        }
    }

private:
    NotesView& view;
    juce::OwnedArray<ToolButton> buttons;
    juce::OwnedArray<PenButton> penButtons;
    juce::ComboBox stepWidth;
    juce::Label alignLabel, stepLabel;
    juce::ComboBox alignBox;
    int optionsStart = 0;
    /** The right edge of the current tool's last visible option. */
    int visibleOptionsEnd() const
    {
        auto end = optionsStart;
        for (auto* c : std::initializer_list<const juce::Component*> { &stepWidth, &alignBox, penButtons.getLast() })
            if (c != nullptr && c->isVisible())
                end = std::max (end, c->getRight());
        return end;
    }
    GrooveButton groove;
    juce::TextButton panelButton { "Operations" };   // DRAFT label
    juce::TextButton ghostButton { "Other clips" };   // DRAFT label; toggles notes.ghosts
};

NotesView::NotesView (te::Edit& e, Selection& s, SongWatcher& w, Actions& a) : edit (e), selection (s), watcher (w), actions (a)
{
    const auto hasNotes = [this] { return ! span().isEmpty() || controllers->hasSelection(); };
    const auto hasSource = [this] { return source != nullptr; };
    handle ("edit.delete", [this] { deleteSelection(); }, hasNotes);
    handle ("edit.selectAll", [this] { selectAll(); }, hasSource);
    handle ("edit.copy", [this] { copy(); }, hasNotes);
    handle ("edit.cut", [this] { cut(); }, hasNotes);
    handle ("edit.paste", [this] { paste(); }, [this] { return source != nullptr && (! clipboard.empty() || ! controllerClipboard.empty() || (controllers->hasLane() && controllers->canPaste())); });
    handle ("edit.duplicate", [this] { duplicate(); }, hasNotes);
    handle ("edit.quantize", [this] { quantize(); }, hasSource);
    // Ctrl+Z during a preview is Discard (9.9 b2); otherwise the app's undo (a scope's handler replaces it, so it runs it here).
    handle ("edit.undo", [this] { if (operations->isPreviewing()) operations->discard(); else wwd::undo (edit); });
    handle ("notes.glue", [this] { glue(); }, [this] { return selected.size() > 1; });
    const auto hasAnyNotes = [this] { return source != nullptr && ! notes.empty(); };
    handle ("notes.humanize", [this] { openOperations (NoteOperations::Section::humanize); }, hasSource);
    handle ("notes.velocity", [this] { openOperations (NoteOperations::Section::velocity); }, hasSource);
    handle ("notes.legato", [this] { openOperations (NoteOperations::Section::length); }, hasSource);
    handle ("notes.operations", [this] { showOperations (! operationsShown); }, hasSource, [this] { return operationsShown; });
    handle ("notes.fixedLength", [this] { fixedLengthOperation(); }, hasAnyNotes);
    handle ("notes.removeOverlaps", [this] { removeOverlapsOperation(); }, hasAnyNotes);
    handle ("notes.quantizeEnds", [this] { quantizeEnds(); }, hasAnyNotes);
    handle ("notes.mute", [this] { muteNotes(); }, hasAnyNotes);
    // The groove is the clip's (the app's handlers take selected clips).
    const auto editedClip = [this] { auto* c = dynamic_cast<ClipNotes*> (source.get()); return c != nullptr ? &c->getClip() : nullptr; };
    handle ("notes.extractGroove", [this, editedClip] { begin(); extractGroove (*editedClip()); }, hasAnyNotes);
    handle ("notes.commitGroove", [this, editedClip] { begin(); commitGroove (*editedClip()); refresh(); },
            [editedClip] { return editedClip() != nullptr && ! grooveOf (*editedClip()).isOff(); });
    for (const auto& info : toolList)
        handle (info.action, [this, info] { chooseTool (info.tool, info.action); }, hasSource, [this, info] { return tool == info.tool; });
    // The pen's shape for lanes (the Draw button's menu, the palette, a key).
    const auto choosePen = [this] (PenShape shape)
    {
        controllers->pen = shape;
        toolRow->refresh();
        actions.onRun();   // menus' ticks
        repaint();
    };
    for (const auto& [shape, name] : penShapes())
        handle (penActionOf (shape), [choosePen, shape = shape] { choosePen (shape); }, hasSource, [this, shape = shape] { return controllers->pen == shape; });
    handle ("notes.nextPen", [this, choosePen]
    {
        const auto& all = penShapes();
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i].first == controllers->pen)
                return choosePen (all[(i + 1) % all.size()].first);
    }, hasSource);
    handle ("notes.alignToNotes", [this] { setAlignToNotes (! alignToNotes()); }, hasSource, [this] { return alignToNotes(); });
    handle ("notes.cropToClip", [this] { cropToClip(); }, hasAnyNotes);
    handle ("notes.earlyNotes", [this, editedClip]
    {
        auto* clip = editedClip();
        begin();
        setPlaysEarlyNotes (*clip, ! playsEarlyNotes (*clip));
    }, [editedClip] { return editedClip() != nullptr; }, [editedClip] { return editedClip() != nullptr && playsEarlyNotes (*editedClip()); });
    // Loop playback over the selection's span, else what the clip shows (the app's handler takes selected clips).
    handle ("clip.loopPlayback", [this]
    {
        const auto s = span();
        const auto bounds = s.isEmpty() ? source->range() : juce::Range<double> (s.start, s.end);
        auto& tempo = edit.tempoSequence;
        const auto at = [&] (double beat) { return tempo.toTime (te::BeatPosition::fromBeats (beat + source->songOffset())); };
        setLoop (edit, { at (bounds.getStart()), at (bounds.getEnd()) });
    }, hasSource);
    // Loop clips here is the clip being edited's (clips.md).
    const auto looping = [this] { auto* clip = selection.getEditedClip(); return clip != nullptr && clip->canLoop() ? clip : nullptr; };
    handle ("clip.loop", [this, looping]
    {
        auto* clip = looping();
        edit.getUndoManager().beginNewTransaction();
        setLooping (*clip, ! loops (*clip));
    }, [looping] { return looping() != nullptr; }, [looping] { return looping() != nullptr && loops (*looping()); });

    setWantsKeyboardFocus (true);
    hint.setInterceptsMouseClicks (false, false);
    hint.setJustificationType (juce::Justification::centred);
    hint.setText ("Double-click a MIDI clip to edit it here", juce::dontSendNotification);   // DRAFT
    addAndMakeVisible (hint);
    addAndMakeVisible (gridButton);
    gridButton.setWantsKeyboardFocus (false);
    gridButton.setTooltip ("Grid: what notes snap to (the arrangement's too). Hold Alt for free.");
    gridButton.onClick = [this] { gridMenu (edit).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (gridButton)); };
    ControllerLanes::Host host;
    host.toX = [this] (double beat) { return beatToX (beat); };
    host.toBeat = [this] (float x) { return xToBeat (x); };
    host.snap = [this] (double beat, const juce::ModifierKeys& mods) { return mods.isAltDown() ? beat : snap (beat); };
    host.step = [this] { return zoomStep(); };
    host.pointsSelected = [this]
    {
        selected.clear();
        clearSpan();
    };
    host.movePlayhead = [this] (double beat)
    {
        if (source != nullptr && ! edit.getTransport().isRecording())
            edit.getTransport().setPosition (edit.tempoSequence.toTime (te::BeatPosition::fromBeats (beat + source->songOffset())));
    };
    host.beatText = [this] (double beat)
    {
        auto& tempo = edit.tempoSequence;
        const auto bb = tempo.toBarsAndBeats (tempo.toTime (te::BeatPosition::fromBeats (beat + (source != nullptr ? source->songOffset() : 0.0))));
        return juce::String (bb.bars + 1) + "." + juce::String (bb.getWholeBeats() + 1);
    };
    host.toolPointer = [this] (bool draw) { return pointerFor (draw ? Tool::draw : Tool::erase); };
    host.tallest = [this] { auto* storage = appStorage(); return storage != nullptr ? storage->getLaneTallest() : 4; };
    controllers = std::make_unique<ControllerLanes> (*this, actions, *this, std::move (host));
    NoteOperations::Host panelHost;
    panelHost.targets = [this] { return targets(); };
    // A slider's preview writes the notes for real (9.11 a), so they play as heard: one undo step from the first move,
    // closed by keep, rolled back by revert.
    panelHost.begin = [this] { edit.getUndoManager().beginNewTransaction(); };
    panelHost.preview = [this] (const std::vector<Note>&, const std::vector<Note>& to)
    {
        drag = Drag::none;
        commit (to);
        refresh();
    };
    panelHost.keep = [this] { edit.getUndoManager().beginNewTransaction(); };
    panelHost.revert = [this]
    {
        edit.getUndoManager().undoCurrentTransactionOnly();
        refresh();
    };
    panelHost.gridStep = [this] { return zoomStep() > 0.0 ? zoomStep() : 0.25; };   // Off: 1/16
    panelHost.songOffset = [this] { return source != nullptr ? source->songOffset() : 0.0; };
    panelHost.clip = [this] { auto* c = dynamic_cast<ClipNotes*> (source.get()); return c != nullptr ? &c->getClip() : nullptr; };
    operations = std::make_unique<NoteOperations> (edit, actions, *this, std::move (panelHost));
    addChildComponent (*operations);
    toolRow = std::make_unique<ToolRow> (*this);
    addChildComponent (*toolRow);
    addChildComponent (laneButton);
    laneButton.setWantsKeyboardFocus (false);
    laneButton.setTooltip ("What the lane under the notes shows: how hard each note starts (Velocity), or how fast it's let go "
                           "(Release; most instruments ignore it).");   // DRAFT wording
    laneButton.onClick = [this]
    {
        juce::Component::SafePointer<NotesView> safe (this);
        const auto choose = [safe] (LaneValue v) { return [safe, v] { if (safe != nullptr) { safe->laneValue = v; safe->refresh(); } }; };
        juce::PopupMenu menu;
        menu.addItem ("Velocity", true, laneValue == LaneValue::velocity, choose (LaneValue::velocity));
        menu.addItem ("Release", true, laneValue == LaneValue::release, choose (LaneValue::release));
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (laneButton));
    };
    addChildComponent (velocityFold);
    velocityFold.onClick = [this]
    {
        velocityFolded = ! velocityFolded;
        velocityFold.folded = velocityFolded;
        resized();
        repaint();
    };
    controllers->equalHeights = [this] (int h) { setAllLaneHeights (h); };

    watcher.add (*this);
    selection.addChangeListener (this);
    showSource();
    refresh();
}

NotesView::~NotesView()
{
    selection.removeChangeListener (this);
    watcher.remove (*this);
}

//==============================================================================
// What it shows

void NotesView::showSource()
{
    // The clip being edited (clips.md): set by double-click or Edit, never by selecting. A beat clip shows its rows.
    std::unique_ptr<NoteSource> next;
    juce::String key;
    if (auto* c = selection.getEditedClip())
    {
        if (auto* midi = dynamic_cast<te::MidiClip*> (c))
        {
            next = std::make_unique<ClipNotes> (*midi);
            key = "clip " + midi->itemID.toString();
        }
    }

    if (key == shownKey)
        return;
    operations->leave();   // a preview belongs to the clip it was made on
    shownKey = key;
    source = std::move (next);
    selected.clear();
    clearSpan();
    drag = Drag::none;
    lastLength = 0.0;
    controllers->show (controllerClip());
    refresh();
    zoomToFit();
}

void NotesView::refresh()
{
    notes = source != nullptr ? source->notes() : std::vector<Note>();
    std::erase_if (selected, [this] (NoteId id)
    {
        return std::none_of (notes.begin(), notes.end(), [id] (const Note& n) { return n.id == id; });
    });
    findGhosts();
    gridButton.setButtonText (gridName (gridOf (edit)));
    hint.setVisible (source == nullptr);
    gridButton.setVisible (source != nullptr);
    toolRow->setVisible (source != nullptr);
    toolRow->refresh();
    laneButton.setVisible (source != nullptr);
    laneButton.setButtonText (juce::String (laneValue == LaneValue::velocity ? "Vel" : "Rel") + juce::String (juce::CharPointer_UTF8 (" \xe2\x96\xbe")));
    controllers->refresh();
    operations->setVisible (source != nullptr && operationsShown);
    operations->refresh (notes);
    resized();   // the lanes shown may have changed the stack's height
    repaint();
}

void NotesView::findGhosts()
{
    ghosts.clear();
    if (source == nullptr || ! notesSettingsOf (edit).ghosts)
        return;
    auto* own = dynamic_cast<ClipNotes*> (source.get());
    const auto onBeatTrack = [] (te::Track* t) { return t != nullptr && isBeatTrack (*t); };   // drum notes aren't pitches
    if (own == nullptr || onBeatTrack (own->track()))
        return;
    for (auto* track : te::getAudioTracks (edit))
        for (auto* c : track->getClips())
        {
            auto* midi = dynamic_cast<te::MidiClip*> (c);
            if (midi == nullptr || midi == &own->getClip() || onBeatTrack (track))
                continue;
            for (const auto& played : playedNotes (*midi))   // what plays, a loop's repeats included
                ghosts.push_back ({ { 0, played.start - own->songOffset(), played.end - played.start, played.pitch, played.velocity },
                                    colourIndex (*track) });
        }
}

int NotesView::rootKey() const
{
    SamplerPlugin* sampler = nullptr;
    if (auto* track = source != nullptr && ! namedLanes() ? source->track() : nullptr)
        sampler = track->pluginList.findFirstPluginOfType<SamplerPlugin>();
    return sampler != nullptr ? juce::roundToInt (sampler->rootKey->getCurrentValue()) : -1;
}

void NotesView::zoomToFit()
{
    if (source == nullptr || gridArea().isEmpty())
        return;
    const auto shown = source->range();
    const auto length = std::max (4.0, shown.getLength());
    viewStart = shown.getStart();
    pixelsPerBeat = gridArea().getWidth() / length;

    // Centre on the notes, or on C3-C5 when there are none.
    int low = 48, high = 72;
    if (! notes.empty())
    {
        low = 127;
        high = 0;
        for (const auto& n : notes)
        {
            low = std::min (low, n.pitch);
            high = std::max (high, n.pitch);
        }
    }
    scrollY = namedLanes() ? 0   // a beat clip: from its top row, as the Beat view lists them
                           : (int) pitchToY ((low + high + 1) / 2) + scrollY - gridArea().getCentreY();
    clampScroll();
    repaint();
}

//==============================================================================
// Geometry

juce::Rectangle<int> NotesView::toolbarArea() const
{
    return getLocalBounds().withHeight (ThemeLookAndFeel::theme (*this).size.notesToolbar);
}

juce::Rectangle<int> NotesView::panelArea() const
{
    if (! operationsShown)
        return {};
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto width = operationsWidth > 0 ? juce::jlimit (t.size.notesPanel / 2, std::max (t.size.notesPanel / 2, getWidth() / 2), operationsWidth)
                                           : t.size.notesPanel;
    return getLocalBounds().withTrimmedTop (toolbarArea().getHeight()).removeFromRight (width);
}

juce::Rectangle<int> NotesView::panelEdgeArea() const
{
    const auto panel = panelArea();
    if (panel.isEmpty())
        return {};
    return panel.withWidth (ThemeLookAndFeel::theme (*this).size.edgeGrab).translated (-ThemeLookAndFeel::theme (*this).size.edgeGrab, 0);
}

juce::Rectangle<int> NotesView::editArea() const
{
    return getLocalBounds().withTrimmedRight (panelArea().getWidth());
}

void NotesView::showOperations (bool show)
{
    if (! show)
        operations->leave();
    operationsShown = show;
    refresh();
}

void NotesView::openOperations (NoteOperations::Section s)
{
    operations->open (s);
    showOperations (true);
}

void NotesView::begin()
{
    operations->leave();
    edit.getUndoManager().beginNewTransaction();
}

juce::Rectangle<int> NotesView::cornerArea() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return { 0, toolbarArea().getBottom(), namedLanes() ? t.size.beatRowName : t.size.notesKeys, t.size.ruler };   // a beat clip's row names: the Beat view's width
}

juce::Rectangle<int> NotesView::rulerArea() const
{
    const auto corner = cornerArea();
    return juce::Rectangle<int>::leftTopRightBottom (corner.getRight(), corner.getY(), editArea().getRight(), corner.getBottom());
}

juce::Rectangle<float> NotesView::braceArea() const
{
    const auto loop = source != nullptr ? source->loop() : juce::Range<double>();
    if (loop.isEmpty())
        return {};
    const auto ruler = rulerArea().toFloat();
    return juce::Rectangle<float>::leftTopRightBottom (beatToX (loop.getStart()), ruler.getCentreY(), beatToX (loop.getEnd()), ruler.getBottom())
               .getIntersection (ruler);
}

NotesView::Drag NotesView::braceDragAt (juce::Point<int> p) const
{
    const auto brace = braceArea();
    const auto ruler = rulerArea().toFloat();
    if (brace.isEmpty() || (float) p.y < brace.getY() || ! ruler.contains (p.toFloat()))
        return Drag::none;
    const auto grab = (float) ThemeLookAndFeel::theme (*this).size.edgeGrab;
    const auto loop = source->loop();
    if (std::abs ((float) p.x - beatToX (loop.getEnd())) <= grab)
        return Drag::loopEnd;
    if (std::abs ((float) p.x - beatToX (loop.getStart())) <= grab)
        return Drag::loopStart;
    return brace.contains (p.toFloat()) ? Drag::loopMove : Drag::none;
}

juce::Rectangle<int> NotesView::velocityArea() const
{
    // As tall as the wheel or the lane slider set (at most a third of the panel), else the theme's (at most a quarter),
    // so a short panel still shows notes; the controller lanes under it, the lane slider at their right.
    const auto height = velocityLaneHeight();
    return editArea().withTrimmedBottom (controllersArea().getHeight()).removeFromBottom (height)
               .withTrimmedLeft (cornerArea().getWidth());
}

int NotesView::velocityLaneHeight() const
{
    // Folded: its header row alone (its + beside the chooser). Else never shorter than the header's two rows, so + shows.
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (velocityFolded)
        return controllers->minHeight();
    const auto height = velocityHeight > 0 ? std::min (velocityHeight, getHeight() / 3) : std::min (t.size.notesVelocity, getHeight() / 4);
    return std::max (height, 2 * t.size.ruler);
}

juce::Rectangle<int> NotesView::controllersArea() const
{
    const auto height = controllers->heightFor (getHeight(), velocityLaneHeight());
    return editArea().removeFromBottom (height).withTrimmedLeft (cornerArea().getWidth());
}

NotesView::Divider NotesView::dividerAt (juce::Point<int> p) const
{
    // The lanes' dividers (9.11 d): the stack's top edge scales every lane; an edge between two lanes moves space from one to the other.
    if (source == nullptr || p.x >= editArea().getRight())
        return {};
    const auto grab = ThemeLookAndFeel::theme (*this).size.edgeGrab / 2;
    const auto lane = velocityArea();
    if (std::abs (p.y - lane.getY()) <= grab && p.y >= rulerArea().getBottom())
        return { true, -1 };
    if (! controllersArea().isEmpty() && std::abs (p.y - lane.getBottom()) <= grab)
        return { true, 0 };
    if (const auto i = controllers->dividerAt (p); i >= 0)
        return { true, i + 1 };
    return {};
}

void NotesView::setAllLaneHeights (int h)
{
    velocityHeight = h;
    velocityFolded = false;
    velocityFold.folded = false;
    controllers->setAllHeights (h);
    resized();
    repaint();
}

bool NotesView::alignToNotes() const
{
    auto* storage = appStorage();
    return storage != nullptr && storage->getBoxToNotes();
}

void NotesView::setAlignToNotes (bool on)
{
    if (auto* storage = appStorage())
        storage->setBoxToNotes (on);
    toolRow->refresh();
    actions.onRun();   // menus' ticks
    repaint();
}

AppPropertyStorage* NotesView::appStorage() const
{
    return dynamic_cast<AppPropertyStorage*> (const_cast<te::PropertyStorage*> (&edit.engine.getPropertyStorage()));
}

juce::Rectangle<int> NotesView::velocityHeaderArea() const
{
    const auto lane = velocityArea();
    return { 0, lane.getY(), lane.getX(), lane.getHeight() };
}

te::MidiClip* NotesView::controllerClip() const
{
    auto* c = dynamic_cast<ClipNotes*> (source.get());
    return c != nullptr && ! namedLanes() ? &c->getClip() : nullptr;   // a beat clip has no controller lanes
}

juce::Rectangle<int> NotesView::keysArea() const
{
    return juce::Rectangle<int>::leftTopRightBottom (0, rulerArea().getBottom(), cornerArea().getRight(), velocityArea().getY());
}

juce::Rectangle<int> NotesView::gridArea() const
{
    return juce::Rectangle<int>::leftTopRightBottom (keysArea().getRight(), rulerArea().getBottom(), editArea().getRight(), velocityArea().getY());
}

int NotesView::rowHeight() const
{
    const auto& size = ThemeLookAndFeel::theme (*this).size;
    return std::max (4, juce::roundToInt ((namedLanes() ? size.beatRow : size.notesRow) * rowZoom));   // a beat clip's lanes: the Beat view's rows
}

float NotesView::beatToX (double beat) const { return (float) (gridArea().getX() + (beat - viewStart) * pixelsPerBeat); }
double NotesView::xToBeat (float x) const    { return viewStart + (x - (float) gridArea().getX()) / pixelsPerBeat; }
int NotesView::lowestPitch() const  { return source != nullptr ? source->pitches().getStart() : 0; }
int NotesView::highestPitch() const { return source != nullptr ? source->pitches().getEnd() - 1 : 127; }
bool NotesView::namedLanes() const  { return source != nullptr && source->laneName (lowestPitch()).isNotEmpty(); }
juce::String NotesView::rowName (int pitch) const { return namedLanes() ? source->laneName (pitch) : pitchName (pitch); }
float NotesView::pitchToY (int pitch) const  { return (float) (gridArea().getY() + (highestPitch() - pitch) * rowHeight() - scrollY); }
int NotesView::yToPitch (int y) const
{
    return juce::jlimit (lowestPitch(), highestPitch(), highestPitch() - (int) std::floor ((double) (y - gridArea().getY() + scrollY) / rowHeight()));
}

juce::Rectangle<float> NotesView::noteBounds (const Note& n) const
{
    const auto x = beatToX (n.start);
    return { x, pitchToY (n.pitch), std::max (2.0f, beatToX (n.start + n.length) - x), (float) rowHeight() };
}

void NotesView::clampScroll()
{
    const auto total = (highestPitch() - lowestPitch() + 1) * rowHeight();
    scrollY = juce::jlimit (0, std::max (0, total - gridArea().getHeight()), scrollY);
}

double NotesView::gridStep() const
{
    const auto free = source != nullptr && juce::ModifierKeys::getCurrentModifiersRealtime().isAltDown();
    return free ? 0.0 : zoomStep();
}

double NotesView::zoomStep() const
{
    auto& tempo = edit.tempoSequence;
    const auto at = tempo.toTime (te::BeatPosition::fromBeats (viewStart + (source != nullptr ? source->songOffset() : 0.0)));
    const auto pixelsPerSecond = pixelsPerBeat * tempo.getBeatsPerSecondAt (at);
    return gridBeats (gridOf (edit), tempo, at, pixelsPerSecond, ThemeLookAndFeel::theme (*this).size.gridStep);
}

double NotesView::snap (double beat, bool floor) const
{
    const auto step = gridStep();
    if (step <= 0.0 || source == nullptr)
        return beat;
    // The song's grid, counted from each bar's start (Grid.h), so a clip starting off the grid still snaps to it.
    const auto offset = source->songOffset();
    return snapBeat (edit.tempoSequence, beat + offset, step, floor) - offset;
}

double NotesView::minLength() const
{
    const auto step = gridStep();
    return step > 0.0 ? step : 1.0 / 16.0;   // 1/64 note with the grid off
}

//==============================================================================
// Notes

std::vector<Note> NotesView::shownNotes() const
{
    auto list = notes;
    for (const auto& p : preview)
        for (auto& n : list)
            if (n.id == p.id)
                n = p;
    std::erase_if (list, [this] (const Note& n) { return erasing.contains (n.id); });
    list.insert (list.end(), adding.begin(), adding.end());
    return list;
}

const Note* NotesView::noteAt (juce::Point<int> p, Drag& mode) const
{
    const auto edge = (float) ThemeLookAndFeel::theme (*this).size.edgeGrab;
    // The top-most (last drawn) first.
    for (auto it = notes.rbegin(); it != notes.rend(); ++it)
    {
        const auto r = noteBounds (*it);
        if (! r.contains (p.toFloat()))
            continue;
        const auto grab = std::min (edge, r.getWidth() / 3);
        mode = (float) p.x >= r.getRight() - grab ? Drag::resizeEnd
             : (float) p.x <= r.getX() + grab ? Drag::resizeStart : Drag::move;
        return &*it;
    }
    return nullptr;
}

std::vector<Note> NotesView::selectedNotes() const
{
    std::vector<Note> list;
    for (const auto& n : notes)
        if (selected.contains (n.id))
            list.push_back (n);
    return list;
}

void NotesView::commit (const std::vector<Note>& changed)
{
    if (source == nullptr || changed.empty())
        return;
    const auto ids = source->change (changed);
    for (size_t i = 0; i < ids.size(); ++i)
        if (selected.erase (changed[i].id) > 0)
            selected.insert (ids[i]);
}

void NotesView::audition (int pitch, int velocity)
{
    if (source != nullptr)
        source->audition (pitch, velocity);
    lastAuditioned = pitch;
}

void NotesView::moveSelection (double beats, int semitones)
{
    if (source == nullptr)
        return;
    const auto before = snapshot();
    const auto pinned = pin.holds (selected, shownKey);
    if (selected.empty())
    {
        // A time selection with no notes: its points move by time, as a drag moves them (up and down have nothing to move).
        if (! pinned || beats == 0.0)
            return;
        begin();
        moveTimePoints (pin.span, beats);
        pinSpan (pin.span.movedBy (beats), &before);
        refresh();
        return;
    }
    begin();
    const auto now = selectedNotes();
    const auto after = wwd::moved (now, beats, semitones, source->pitches());
    commit (after);
    if (pinned && ! now.empty())   // a pinned span goes with its notes (a time selection's points too)
    {
        const auto delta = after.front().start - now.front().start;
        moveTimePoints (pin.span, delta);
        pinSpan (pin.span.movedBy (delta), &before);
    }
    refresh();   // a second arrow before the song's next change must read these
    if (semitones != 0 && now.size() == 1)
        audition (juce::jlimit (lowestPitch(), highestPitch(), now.front().pitch + semitones), now.front().velocity);
}

void NotesView::applyEdit (const NoteEdit& e)
{
    if (source == nullptr || e.empty())
        return;
    begin();
    wwd::apply (*source, e);
    refresh();
}

void NotesView::deleteSelection()
{
    operations->leave();
    if (controllers->hasSelection())
    {
        controllers->deleteSelected();
        return;
    }
    const auto s = span();
    if (source == nullptr || s.isEmpty())
        return;
    // The selected notes; a time selection also cuts notes running into it, and takes its points.
    begin();
    wwd::apply (*source, wwd::deleteSelection (notes, selectedNotes(), s));
    if (auto* clip = controllerClip(); clip != nullptr && s.wholeTime)
        deleteControllers (*clip, { s.start, s.end });
    selected.clear();
    clearSpan();
    refresh();
}

void NotesView::selectAll()
{
    if (controllers->hasLane())   // the lane last clicked: all its points
    {
        controllers->selectAll();
        return;
    }
    for (const auto& n : notes)
        selected.insert (n.id);
    repaint();
}

void NotesView::copy()
{
    if (controllers->hasSelection())
    {
        controllers->copySelected();
        return;
    }
    const auto s = span();
    if (s.isEmpty())
        return;
    clipboard = copySpan (selectedNotes(), s);
    clipboardLength = s.length();
    controllerClipboard.clear();
    if (auto* clip = controllerClip(); clip != nullptr && s.wholeTime)
        controllerClipboard = copyControllers (*clip, { s.start, s.end });
}

void NotesView::paste()
{
    const auto points = controllers->hasLane() && controllers->canPaste();
    if (source == nullptr || (clipboard.empty() && controllerClipboard.empty() && ! points))
        return;
    const auto at = edit.tempoSequence.toBeats (edit.getTransport().getPosition()).inBeats() - source->songOffset();
    if (points)   // the copied points into the lane last clicked, at the playhead
    {
        operations->leave();
        controllers->pasteAt (std::max (0.0, snap (at)));
        return;
    }
    const auto before = snapshot();
    begin();
    selected.clear();
    const auto start = std::max (0.0, snap (at));
    for (auto n : clipboard)
    {
        n.start = std::max (0.0, n.start + start);
        selected.insert (source->add (n));
    }
    if (auto* clip = controllerClip(); clip != nullptr && ! controllerClipboard.empty())
        pasteControllers (*clip, controllerClipboard, start);
    selected.erase (0);   // a note that couldn't be added (as Duplicate does)
    // The pasted notes with the copied span, so Duplicate repeats it; a time selection's span stays one, with its points.
    if (! clipboard.empty() || ! controllerClipboard.empty())
        pinSpan ({ start, start + clipboardLength, ! controllerClipboard.empty() }, &before);
    refresh();
}

void NotesView::duplicate()
{
    operations->leave();
    if (controllers->hasSelection())
    {
        controllers->duplicateSelected();
        return;
    }
    // The span again right after itself, and the selection moves onto the copy (Live), so pressing again keeps building.
    const auto s = span();
    if (source == nullptr || s.isEmpty())
        return;
    const auto before = snapshot();
    begin();
    const auto added = wwd::apply (*source, duplicateSpan (selectedNotes(), s));
    selected = { added.begin(), added.end() };
    selected.erase (0);
    if (auto* clip = controllerClip(); clip != nullptr && s.wholeTime)
        pasteControllers (*clip, copyControllers (*clip, { s.start, s.end }), s.end);
    pinSpan (s.movedBy (s.length()), &before);
    refresh();
}

//==============================================================================
// Layout and painting

void NotesView::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    gridButton.setBounds (cornerArea().reduced (t.space.xxs));
    toolRow->setBounds (toolbarArea());
    operations->setBounds (panelArea());
    const auto lane = velocityArea();
    // The velocity lane's header: fold arrow and chooser, then + under them (beside them when folded).
    auto first = juce::Rectangle<int> (0, lane.getY(), lane.getX(), t.size.ruler).reduced (t.space.xxs);
    velocityFold.setBounds (first.removeFromLeft (first.getHeight()));
    if (velocityFolded)
        laneButton.setBounds (first.removeFromLeft (first.getWidth() * 3 / 5));
    else
        laneButton.setBounds (first);
    velocityFold.setVisible (source != nullptr);
    const auto stack = controllersArea();
    controllers->setBounds ({ 0, stack.getY(), stack.getX(), stack.getHeight() }, stack, velocityHeaderArea());
    hint.setBounds (getLocalBounds());
    if (pixelsPerBeat <= 0.0)
        zoomToFit();
    clampScroll();
}

void NotesView::lookAndFeelChanged()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    hint.setColour (juce::Label::textColourId, t.roles.textMuted);
    resized();
    repaint();
}

const char* NotesView::elementAt (juce::Point<int> p) const
{
    if (const auto* lanes = controllers->elementAt (p))
        return lanes;
    if (keysArea().contains (p))
        return "arrangement/notes/keys";
    if (velocityArea().contains (p))
        return "arrangement/notes/velocity";
    if (rulerArea().contains (p))
        return "arrangement/ruler";
    if (spanEdgeAt (p) != Drag::none)   // the selection box's outline and stretch tabs
        return "arrangement/notes/range";
    Drag mode = Drag::none;
    if (gridArea().contains (p))
        return noteAt (p, mode) != nullptr ? "arrangement/notes/note" : "arrangement/grid";
    return nullptr;
}

void NotesView::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto lw = (float) t.line;
    if (source == nullptr)
        return;

    const auto grid = gridArea();
    const auto ruler = rulerArea();
    const auto keys = keysArea();
    const auto lane = velocityArea();
    const auto offset = source->songOffset();
    auto& tempo = edit.tempoSequence;

    // Rows: the lane, black keys shaded, a stronger line under every B (between octaves).
    g.setColour (t.roles.trackLane);
    g.fillRect (grid);
    controllers->paintWells (g);   // under the grid lines, which run down through every lane
    const auto bottom = (float) getHeight();   // the bottom of the lanes under the notes
    const auto rowH = rowHeight();
    const auto settings = notesSettingsOf (edit);
    const auto lanes = namedLanes();
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (grid);
        for (int pitch = yToPitch (grid.getBottom()); pitch <= yToPitch (grid.getY()); ++pitch)
        {
            const auto y = pitchToY (pitch);
            const auto row = juce::Rectangle<float> ((float) grid.getX(), y, (float) grid.getWidth(), (float) rowH);
            if (lanes ? (highestPitch() - pitch) % 2 == 1 : isBlackKey (pitch))   // a beat clip's lanes: every other one shaded
            {
                g.setColour (t.roles.notesRowBlack);
                g.fillRect (row);
            }
            if (! lanes && inScale (pitch, settings.scaleRoot, settings.scale))   // the song's scale, its root stronger (8.2)
            {
                g.setColour ((pitch - settings.scaleRoot) % 12 == 0 ? t.roles.notesRowRoot : t.roles.notesRowScale);
                g.fillRect (row);
            }
            g.setColour (! lanes && pitch % 12 == 0 ? t.roles.gridBar : t.roles.grid);
            g.fillRect ((float) grid.getX(), y + (float) rowH - lw, (float) grid.getWidth(), lw);
        }
    }

    // Grid lines and bar lines, counted in the song's beats; bar numbers in the ruler.
    paintRuler (g, *this, t, ruler.toFloat(), "arrangement/ruler");
    const auto gridLines = t.partsOf ("arrangement/grid").gridLines;
    const auto fromBeat = viewStart, toBeat = xToBeat ((float) editArea().getRight());
    if (const auto step = gridStep(); gridLines >= 2 && step > 0.0 && step * pixelsPerBeat >= t.size.gridStep)
    {
        g.setColour (t.roles.grid);   // counted from each bar's start, as snapping is
        for (auto b : gridLinesInBars (tempo, fromBeat + offset, toBeat + offset, step))
            g.fillRect (beatToX (b - offset), (float) grid.getY(), lw, bottom - (float) grid.getY());
    }
    {
        const auto barOf = [&] (double beat) { return tempo.toBarsAndBeats (tempo.toTime (te::BeatPosition::fromBeats (beat + offset))).bars; };
        const auto beatOfBar = [&] (int bar)
        {
            te::tempo::BarsAndBeats bb;
            bb.bars = bar;
            return tempo.toBeats (tempo.toTime (bb)).inBeats() - offset;
        };
        int every = 1;
        while (every * (beatOfBar (barOf (fromBeat) + 1) - beatOfBar (barOf (fromBeat))) * pixelsPerBeat < t.size.rulerStep)
            every *= 2;
        for (int bar = barOf (fromBeat); beatOfBar (bar) < toBeat; ++bar)
        {
            const auto x = beatToX (beatOfBar (bar));
            if (gridLines >= 1)
            {
                g.setColour (t.roles.gridBar);
                g.fillRect (x, (float) grid.getY(), lw, bottom - (float) grid.getY());
            }
            if (bar % every == 0 && x >= (float) ruler.getX())
            {
                g.setColour (t.roles.textMuted);
                ThemeText::draw (g, t, TextStyle::readout, juce::String (bar + 1),
                                 juce::Rectangle<float> (x + (float) t.space.xs, (float) ruler.getY(), (float) t.size.rulerStep, (float) ruler.getHeight()),
                                 juce::Justification::centredLeft);
            }
        }
    }

    // The clip's loop brace: the ruler's loop band, in its lower half (the upper half moves the playhead).
    if (const auto brace = braceArea(); ! brace.isEmpty())
    {
        g.setColour (t.roles.rulerLoop);
        g.fillRect (brace);
    }

    // Notes: the track's colour (or the theme's MIDI clip colour), solid as they're loud; the selected outlined.
    const auto& part = t.partsOf ("arrangement/notes/note").clip;
    auto* track = source->track();
    const auto trackColour = track != nullptr ? t.trackColour (colourIndex (*track)) : t.roles.clipMidiFill;
    const auto noteColour = part.trackColour ? trackColour : t.roles.clipMidiFill;
    const auto shown = shownNotes();
    const auto strength = [] (int velocity) { return juce::jmap ((float) velocity, 1.0f, 127.0f, 0.35f, 1.0f); };   // DRAFT
    const auto isSelected = [this] (const Note& n) { return selected.contains (n.id); };
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (grid);
        // Other clips' notes first, faint (the ghost element's fill), behind these.
        const auto& ghostPart = t.partsOf ("arrangement/notes/ghost").clip;
        for (const auto& ghost : ghosts)
        {
            const auto r = noteBounds (ghost.note).reduced (0.0f, lw);
            if (! r.intersects (grid.toFloat()))
                continue;
            const auto colour = ghostPart.trackColour ? t.trackColour (ghost.colourIndex) : t.roles.clipMidiFill;
            paintGlow (g, r, ghostPart.radius, colour, ghostPart.glow);
            g.setColour (colour.withMultipliedAlpha (ghostPart.fill));
            g.fillRoundedRectangle (r, ghostPart.radius);
            if (ghostPart.outline > 0.0f)
            {
                g.setColour (colour);
                g.drawRoundedRectangle (r.reduced (ghostPart.outline / 2), ghostPart.radius, ghostPart.outline);
            }
        }
        // A loop's repeats after it, out to the clip's end, as faint as ghosts (clips.md): what plays, not editable.
        if (const auto loop = source->loop(); ! loop.isEmpty())
        {
            const auto end = source->range().getEnd();
            g.setColour (noteColour.withMultipliedAlpha (ghostPart.fill));
            for (const auto& n : shown)
                if (loop.contains (n.start))
                    for (auto k = 1; n.start + k * loop.getLength() < end; ++k)
                    {
                        auto copy = n;
                        copy.start += k * loop.getLength();
                        copy.length = std::min (copy.length, end - copy.start);
                        const auto r = noteBounds (copy).reduced (0.0f, lw);
                        if (r.getX() > (float) grid.getRight())
                            break;
                        g.fillRoundedRectangle (r, ghostPart.radius);
                    }
        }
        for (const auto& n : shown)
        {
            const auto r = noteBounds (n).reduced (0.0f, lw);
            if (! r.intersects (grid.toFloat()))
                continue;
            // A muted note: hollow, its outline only (at least a line wide, so it shows in a theme with no outline).
            if (n.muted)
            {
                const auto outline = std::max (part.outline, lw);
                g.setColour (noteColour);
                g.drawRoundedRectangle (r.reduced (outline / 2), part.radius, outline);
                if (isSelected (n))
                    paintSelection (g, t, r, part.radius, "arrangement/notes/note");
                continue;
            }
            paintGlow (g, r, part.radius, noteColour, part.glow);
            g.setColour (noteColour.withMultipliedAlpha (strength (n.velocity)));
            g.fillRoundedRectangle (r, part.radius);
            if (part.outline > 0.0f)
            {
                g.setColour (noteColour);
                g.drawRoundedRectangle (r.reduced (part.outline / 2), part.radius, part.outline);
            }
            if (isSelected (n))
                paintSelection (g, t, r, part.radius, "arrangement/notes/note");
        }
    }

    // The controller lanes' curves and points, under the dimming, the selection's span and the playhead as the notes are.
    controllers->paintCurves (g);

    // Outside the clip (or, when it loops, outside the loop: the repeats are drawn faint): dimmed, notes there included.
    // The ruler is dimmed outside the clip itself, so its start and end show where they drag.
    const auto dimOutside = [&] (juce::Range<double> inside, float top, float to)
    {
        const auto x0 = juce::jlimit ((float) grid.getX(), (float) grid.getRight(), beatToX (inside.getStart()));
        const auto x1 = juce::jlimit ((float) grid.getX(), (float) grid.getRight(), beatToX (inside.getEnd()));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom ((float) grid.getX(), top, x0, to));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x1, top, (float) grid.getRight(), to));
    };
    const auto played = source->loop().isEmpty() ? source->range() : source->loop();
    g.setColour (t.roles.notesOutside);
    dimOutside (played, (float) grid.getY(), bottom);
    dimOutside (source->range(), (float) ruler.getY(), (float) ruler.getBottom());

    // The selection's span: a box with stretch handles round several notes, or a time selection's zone.
    if (const auto zone = spanZone(); ! zone.isEmpty())
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (grid.getUnion (lane).getUnion (ruler).getUnion (controllersArea()));
        paintSpan (g, t, zone, ruler.toFloat(), span().wholeTime);
    }

    // Split's hover line: where a click would cut (Shift: every note at that point).
    if (splitHover.on)
    {
        g.setColour (t.partsOf ("arrangement/notes/range").selection.colour.value_or (t.roles.accent));
        g.fillRect (beatToX (splitHover.beat), splitHover.top, lw, splitHover.bottom - splitHover.top);
    }

    // The selection box.
    if (drag == Drag::box && ! box.isEmpty())
    {
        g.setColour (t.roles.selectionBox);
        g.fillRect (box);
        g.setColour (t.roles.accent);
        g.drawRect (box.toFloat(), lw);
    }

    // The keyboard strip: white and black keys, each C named; or, for a beat clip, its rows' names.
    paintHeader (g, *this, t, keys.toFloat(), "arrangement/notes/keys", Side::right);
    if (lanes)
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (keys);
        for (int pitch = yToPitch (keys.getBottom()); pitch <= yToPitch (keys.getY()); ++pitch)
        {
            const auto row = juce::Rectangle<float> ((float) keys.getX(), pitchToY (pitch), (float) keys.getWidth() - lw, (float) rowH);
            g.setColour (t.roles.divider);
            g.fillRect (row.getX(), row.getBottom() - lw, row.getWidth(), lw);
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::small, source->laneName (pitch), row.reduced ((float) t.space.s, 0.0f), juce::Justification::centredLeft);
        }
    }
    else
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (keys);
        const auto inner = keys.toFloat().withTrimmedRight (lw);
        const auto root = rootKey();
        const auto lit = litPitch();
        for (int pitch = yToPitch (keys.getBottom()); pitch <= yToPitch (keys.getY()); ++pitch)
        {
            const auto y = pitchToY (pitch);
            const auto row = juce::Rectangle<float> (inner.getX(), y, inner.getWidth(), (float) rowH);
            // A black key lies over the white ones, 60% of the strip wide (DRAFT); lines only where two white keys meet.
            g.setColour (t.roles.notesKey);
            g.fillRect (row);
            if (isBlackKey (pitch))
            {
                g.setColour (t.roles.notesKeyBlack);
                g.fillRect (row.withWidth (inner.getWidth() * 0.6f));
            }
            else if (! isBlackKey (pitch + 1))
            {
                g.setColour (t.roles.divider);
                g.fillRect (row.getX(), row.getY(), row.getWidth(), lw);
            }
            if (pitch == lit)   // the pitch being drawn, clicked or dragged: the key takes the accent
            {
                g.setColour (t.roles.accent);
                g.fillRect (isBlackKey (pitch) ? row.withWidth (inner.getWidth() * 0.6f) : row);
            }
            if (pitch == root)   // the Sampler's Root key: a strip of `notes.root` at the key's end
            {
                g.setColour (t.roles.notesRoot);
                g.fillRect (row.withLeft (row.getRight() - (float) t.space.xs));
            }
            if (pitch % 12 == 0 && rowH >= 8)
            {
                g.setColour (textOn (t.roles.textMuted, t.roles.notesKey));
                ThemeText::draw (g, t, TextStyle::small, pitchName (pitch), row.reduced ((float) t.space.xs, 0.0f), juce::Justification::centredRight);
            }
        }
    }
    paintHeader (g, *this, t, cornerArea().toFloat(), "arrangement/header", Side::right);

    // Velocity (or release): a stalk per note, as tall as its value. Its header under the keys holds the chooser.
    paintHeader (g, *this, t, juce::Rectangle<int> (0, lane.getY(), lane.getX(), lane.getHeight()).toFloat(), "arrangement/header", Side::right);
    paintRuler (g, *this, t, lane.toFloat(), "arrangement/notes/velocity");
    paintDivider (g, *this, t, lane.toFloat(), Side::top);
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (lane);
        const auto inner = lane.toFloat().reduced (0.0f, (float) t.space.xs);
        const auto dot = (float) t.space.xs + lw;
        const auto selectionColour = t.partsOf ("arrangement/notes/note").selection.colour.value_or (t.roles.accent);
        for (const auto& n : shown)
        {
            const auto x = beatToX (n.start);
            if (x < (float) lane.getX() - dot || x > (float) lane.getRight() + dot)
                continue;
            const auto top = inner.getBottom() - inner.getHeight() * (float) laneValueOf (n) / 127.0f;
            g.setColour (isSelected (n) ? selectionColour : noteColour);
            if (n.muted)   // hollow, as its note is
            {
                g.fillRect (x + lw / 2, top, lw, inner.getBottom() - top);
                g.drawEllipse (x + lw - dot + lw / 2, top - dot + lw / 2, 2 * dot - lw, 2 * dot - lw, lw);
                continue;
            }
            g.fillRect (x, top, lw * 2, inner.getBottom() - top);
            g.fillEllipse (x + lw - dot, top - dot, 2 * dot, 2 * dot);
        }
    }

    // The value being dragged, by the anchor's stalk.
    if (drag == Drag::velocity)
        for (const auto& n : preview)
            if (n.id == anchor.id)
            {
                g.setColour (t.roles.textPrimary);
                ThemeText::draw (g, t, TextStyle::readout, juce::String (laneValueOf (n)),
                                 juce::Rectangle<float> (beatToX (n.start) + (float) t.space.s, (float) lane.getY(), (float) t.size.rulerStep, (float) t.size.row),
                                 juce::Justification::centredLeft);
            }

    // A Draw drag in the velocity lane: the pen's step, by the mouse (as in the controller lanes).
    if (drag == Drag::velocityDraw && controllers->pen != PenShape::free && controllers->pen != PenShape::line)
    {
        const auto at = getMouseXYRelative();
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::readout, controllers->penName (zoomStep()),
                         juce::Rectangle<float> ((float) at.x + (float) t.space.m, (float) at.y - (float) t.size.row, (float) t.size.rulerStep * 3, (float) t.size.row),
                         juce::Justification::centredLeft);
    }

    // The playhead.
    if (playheadX >= (float) grid.getX())
    {
        const auto& ph = t.partsOf ("arrangement/playhead").playhead;
        g.setColour (t.roles.playhead);
        g.fillRect (playheadX, (float) ruler.getY(), ph.width, bottom - (float) ruler.getY());
        // Its handle in the ruler: a small flag to grab it by.
        const auto half = (float) t.space.s, mid = playheadX + ph.width / 2;
        juce::Path flag;
        flag.addTriangle (mid - half, (float) ruler.getY(), mid + half, (float) ruler.getY(), mid, (float) ruler.getY() + (float) t.space.m);
        g.fillPath (flag);
    }
}

void NotesView::updatePlayhead()
{
    float x = -1.0f;
    if (source != nullptr)
    {
        const auto beat = edit.tempoSequence.toBeats (edit.getTransport().getPosition()).inBeats() - source->songOffset();
        x = beatToX (beat);
        if (x < (float) gridArea().getX() || x > (float) editArea().getRight())
            x = -1.0f;
    }
    if (std::abs (x - playheadX) >= 0.5f)
    {
        playheadX = x;
        repaint();
    }
}

//==============================================================================
// Mouse and keys

void NotesView::mouseExit (const juce::MouseEvent&)
{
    controllers->mouseExit();
    updateSplitHover();
}

std::vector<Note> NotesView::splitTargets (juce::Point<int> p, double beat, bool all) const
{
    const auto crosses = [beat] (const Note& n) { return n.start + 1.0e-6 < beat && beat < n.start + n.length - 1.0e-6; };
    std::vector<Note> out;
    // The razor needs no aim: the note sounding at `beat` whose row is nearest the pointer's (9.11 f, playtest 3).
    const auto* nearest = all ? nullptr : soundingNearest (notes, beat, yToPitch (p.y));
    for (const auto& n : all ? notes : nearest == nullptr ? std::vector<Note>() : selected.contains (nearest->id) ? selectedNotes() : std::vector<Note> { *nearest })
        if (crosses (n))
            out.push_back (n);
    return out;
}

void NotesView::updateSplitHover()
{
    SplitHover now;
    const auto p = getMouseXYRelative();
    if (tool == Tool::split && source != nullptr && drag == Drag::none && isMouseOver() && gridArea().contains (p))
    {
        const auto all = juce::ModifierKeys::getCurrentModifiersRealtime().isShiftDown();
        const auto beat = std::max (0.0, snap (xToBeat ((float) p.x)));
        if (const auto cut = splitTargets (p, beat, all); ! cut.empty())
        {
            now.on = true;
            now.beat = beat;
            now.top = (float) gridArea().getY();
            now.bottom = (float) gridArea().getBottom();
            if (! all)   // the line runs over the notes it would cut, a little past them
            {
                now.top = now.bottom = noteBounds (cut.front()).getY();
                for (const auto& n : cut)
                {
                    now.top = std::min (now.top, noteBounds (n).getY());
                    now.bottom = std::max (now.bottom, noteBounds (n).getBottom());
                }
                now.top -= (float) ThemeLookAndFeel::theme (*this).space.xs;
                now.bottom += (float) ThemeLookAndFeel::theme (*this).space.xs;
            }
        }
    }
    if (! (now == splitHover))
    {
        splitHover = now;
        repaint (gridArea());
    }
}

juce::MouseCursor NotesView::pointerFor (Tool t) const
{
    const auto& theme = ThemeLookAndFeel::theme (*this);
    const auto scale = (float) juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds())->scale;
    if (cursorTool != t || cursorInk != theme.roles.textPrimary || cursorHalo != theme.roles.surface || cursorScale != scale)
    {
        cursor = toolCursor (theme, t, scale);
        cursorTool = t;
        cursorInk = theme.roles.textPrimary;
        cursorHalo = theme.roles.surface;
        cursorScale = scale;
    }
    return cursor;
}

void NotesView::mouseMove (const juce::MouseEvent& e)
{
    updateSplitHover();
    Drag mode = Drag::none;
    if (panelEdgeArea().contains (e.getPosition()))
    {
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setTooltip ("Drag to make the operations panel wider or narrower.");
        return;
    }
    if (dividerAt (e.getPosition()).hit)
    {
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        setTooltip ("Drag to make the lane taller or shorter.");
        return;
    }
    if (source != nullptr && controllers->area().contains (e.getPosition()) && spanEdgeAt (e.getPosition()) == Drag::none)
    {
        setTooltip (controllers->mouseMove (e, tool == Tool::draw ? ControllerLanes::Press::draw
                                                : tool == Tool::erase ? ControllerLanes::Press::erase : ControllerLanes::Press::edit));
        return;
    }
    controllers->mouseExit();
    if (playheadAt (e.getPosition()))
    {
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setTooltip ("The playhead's handle: drag it along the ruler, it snaps to the grid, the clip's start and bar 1 (Alt for free). A click in the ruler moves it too.");
        return;
    }
    if (spanEdgeAt (e.getPosition()) != Drag::none)
    {
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setTooltip ("Drag to stretch the selected notes in time; the other side holds still. Snaps to the grid; hold Alt for free.");
        return;
    }
    if (gridArea().contains (e.getPosition()) && tool != Tool::pointer && ! (tool == Tool::draw && noteAt (e.getPosition(), mode) != nullptr))
    {
        // Each tool's own pointer, drawn from the theme (9.10 f).
        setMouseCursor (pointerFor (tool));
        for (const auto& info : toolList)
            if (info.tool == tool)
                setTooltip (findAction (info.action)->description + (tool == Tool::draw ? " (drag to set its length)" : "")
                            + ". Esc goes back to the Pointer.");
        return;
    }
    if (const auto* n = gridArea().contains (e.getPosition()) ? noteAt (e.getPosition(), mode) : nullptr)
    {
        setMouseCursor (mode == Drag::move ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::LeftRightResizeCursor);
        setTooltip (rowName (n->pitch) + "  velocity " + juce::String (n->velocity) + (n->muted ? "  (muted)" : "")
                    + ". Drag to move, drag an end to resize; Delete removes the selected.");
        return;
    }
    if (const auto edge = clipEdgeAt (e.getPosition()); edge != Drag::none)
    {
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setTooltip (juce::String ("The clip's ") + (edge == Drag::clipStart ? "start" : "end")
                    + ": drag to trim or extend it, as in the arrangement (its notes stay put). Notes outside it don't play; Crop to clip deletes them.");
        return;
    }
    if (const auto brace = braceDragAt (e.getPosition()); brace != Drag::none)
    {
        setMouseCursor (brace == Drag::loopMove ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::LeftRightResizeCursor);
        setTooltip ("The clip's loop: it repeats to the clip's end. Drag it to move it, drag an end to change it.");
        return;
    }
    setMouseCursor (juce::MouseCursor::NormalCursor);
    if (gridArea().contains (e.getPosition()))
        setTooltip (rowName (yToPitch (e.y)) + ". Double-click to draw a note; drag to select (Ctrl adds); right-click for tools, quantize, scale and the grid.");
    else if (keysArea().contains (e.getPosition()))
        setTooltip (rowName (yToPitch (e.y)) + ". Click to hear it.");
    else if (velocityArea().contains (e.getPosition()))
    {
        if (tool == Tool::draw || tool == Tool::erase)
            setMouseCursor (pointerFor (tool));
        setTooltip (juce::String (laneValue == LaneValue::velocity ? "Velocity" : "Release velocity")
                    + ": drag a note's stalk up or down, or drag across to draw a line. Right-click to reset it.");
    }
    else if (velocityHeaderArea().contains (e.getPosition()))
        setTooltip ("Alt+wheel here makes this lane taller or shorter; Shift+Alt+wheel sets them all alike. The arrow folds it.");
    else if (rulerArea().contains (e.getPosition()))
        setTooltip ("Click to move the playhead; drag to select bars, with notes played a little early (its edges stretch, Ctrl+D repeats it).");
    else
        setTooltip ({});
}

void NotesView::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    operations->leave();   // anything done here keeps the operations panel's preview
    drag = Drag::none;
    preview.clear();
    adding.clear();
    erasing.clear();
    box = {};
    movedBeats = 0.0;
    dragFrom = e.getPosition();
    const auto p = e.getPosition();
    if (! e.mods.isPopupMenu() && panelEdgeArea().contains (p))
    {
        drag = Drag::panelEdge;
        return;
    }
    if (const auto d = e.mods.isPopupMenu() ? Divider() : dividerAt (p); d.hit)
    {
        drag = Drag::divider;
        divider = d;
        laneStarts = { velocityArea().getHeight() };
        for (int i = 0; i < controllers->count(); ++i)
            laneStarts.push_back (controllers->laneHeight (i));
        return;
    }
    if (e.mods.isPopupMenu() && rulerArea().contains (p))
    {
        styleMenu::show (gridMenu (edit));
        return;
    }
    if (source == nullptr)
        return;
    if (e.mods.isPopupMenu() && (velocityArea().contains (p) || velocityHeaderArea().contains (p)))
        return showLaneMenu();
    if (e.mods.isPopupMenu() && ! gridArea().contains (p) && ! controllers->area().contains (p))
        return;
    if (keysArea().contains (p))
    {
        drag = Drag::keys;
        audition (yToPitch (e.y));
        return;
    }
    if (! e.mods.isPopupMenu() && playheadAt (p))
    {
        drag = Drag::playhead;
        dragPlayheadTo (xToBeat ((float) p.x), e.mods.isAltDown());
        return;
    }
    if (const auto brace = braceDragAt (p); brace != Drag::none)
    {
        begin();   // the whole drag is one undo step
        drag = brace;
        loopFrom = source->loop();
        return;
    }
    if (const auto edge = clipEdgeAt (p); edge != Drag::none && spanEdgeAt (p) == Drag::none)
    {
        begin();   // the whole drag is one undo step
        drag = edge;
        clipFrom = source->range();
        return;
    }
    if (const auto edge = e.mods.isPopupMenu() ? Drag::none : spanEdgeAt (p); edge != Drag::none)
    {
        // A stretch handle scales the selected notes in time, holding the other side.
        drag = edge;
        stretchPinned = pin.holds (selected, shownKey);
        pinFrom = snapshot();
        dragNotes = selectedNotes();
        return;
    }

    Drag mode = Drag::none;
    const auto* hit = gridArea().contains (p) ? noteAt (p, mode) : nullptr;
    const auto inTime = span().wholeTime && spanZone().contains (p.toFloat());
    if (span().wholeTime && ! inTime && ! (e.mods.isPopupMenu() && hit == nullptr))   // a press outside a time selection clears it
    {
        selected.clear();
        clearSpan();
    }

    if (controllers->area().contains (p))   // a controller lane: the tool decides (curve gestures, Draw's pen, Erase)
    {
        selected.clear();   // points are one selection, notes another
        clearSpan();
        controllers->mouseDown (e, tool == Tool::draw ? ControllerLanes::Press::draw
                                 : tool == Tool::erase ? ControllerLanes::Press::erase : ControllerLanes::Press::edit);
        repaint();
        return;
    }
    controllers->clearSelection();   // anywhere else: points are one selection, notes another
    if (rulerArea().contains (p))
    {
        drag = Drag::ruler;   // a click moves the playhead; a drag makes a time selection
        return;
    }
    if (velocityArea().contains (p))
    {
        if (tool == Tool::draw)   // the pen's shape sets the stalks it crosses
        {
            const auto inner = velocityArea().toFloat();
            const auto beat = std::max (0.0, xToBeat ((float) e.x));
            dragNotes = notes;
            penSeed = juce::Time::currentTimeMillis();
            velocityPath = { { e.mods.isAltDown() ? beat : snap (beat), juce::jlimit (0.0f, 1.0f, (inner.getBottom() - (float) e.y) / inner.getHeight()), 0.0f, false } };
            drag = Drag::velocityDraw;
            return;
        }
        if (tool == Tool::erase)
        {
            dragNotes = notes;
            drag = Drag::velocityErase;
            return;
        }
        // The stalk nearest the mouse, if one is close: drag it (and the selection, if it's selected).
        const Note* nearest = nullptr;
        for (const auto& n : notes)
            if (std::abs (beatToX (n.start) - (float) e.x) <= (float) ThemeLookAndFeel::theme (*this).size.edgeGrab
                && (nearest == nullptr || std::abs (beatToX (n.start) - (float) e.x) < std::abs (beatToX (nearest->start) - (float) e.x)))
                nearest = &n;
        if (nearest != nullptr)
        {
            // A press on a stalk selects its note, as a box-drag does (Ctrl adds or takes it off); a selected one drags with the selection.
            anchor = *nearest;
            if (e.mods.isCommandDown())
            {
                if (! selected.erase (nearest->id))
                    selected.insert (nearest->id);
            }
            else if (! selected.contains (nearest->id))
            {
                selected = { nearest->id };
            }
            if (! selected.contains (nearest->id))   // Ctrl took it off: nothing to drag
            {
                repaint();
                return;
            }
            dragNotes = selectedNotes();
            drag = Drag::velocity;
            repaint();
        }
        else
        {
            dragNotes = notes;
            drag = Drag::velocityLine;
        }
        return;
    }
    if (! gridArea().contains (p))
        return;

    if (e.mods.isPopupMenu())
    {
        // Right-click: the panel menu, about the note under the mouse (it joins nothing: it becomes the selection).
        if (hit != nullptr && ! selected.contains (hit->id))
            selected = { hit->id };
        repaint();
        showMenu();
        return;
    }

    switch (tool)
    {
        case Tool::split:
            drag = Drag::split;
            splitBeat = std::max (0.0, snap (xToBeat ((float) e.x)));
            return;
        case Tool::erase:
            drag = Drag::erase;
            if (hit != nullptr)
                erasing.insert (hit->id);
            repaint();
            return;
        case Tool::draw:
            if (hit != nullptr && ! e.mods.isCommandDown())
                break;   // over a note the Pencil still grabs it (Pro Tools)
            if (hit == nullptr)
            {
                if (e.mods.isCommandDown())
                {
                    drag = Drag::paint;   // a run, one note per grid step (FL's Paint)
                    mouseDrag (e);
                }
                else
                {
                    drawNote (e);
                }
                return;
            }
            break;
        case Tool::pointer:
            break;
    }

    if (e.getNumberOfClicks() == 2 && hit == nullptr && tool == Tool::pointer)
    {
        drawNote (e);   // ghosts included: they're behind the grid, not in its way (playtest 2026-12-11)
        return;
    }

    if (e.mods.isCommandDown() && hit != nullptr)
    {
        if (! selected.erase (hit->id))
            selected.insert (hit->id);
        repaint();
        return;
    }

    if (hit == nullptr)
    {
        if (inTime)
        {
            // Inside a time selection: drag its notes, and the span (and its points) go with them.
            anchor = { 0, span().start, 0.0, yToPitch (e.y), newVelocity };
            pinFrom = snapshot();
            dragNotes = selectedNotes();
            drag = Drag::move;
            return;
        }
        // Empty grid: a drag boxes notes (Ctrl adds to the selection); a click without a drag selects none.
        drag = Drag::box;
        boxKeeps = e.mods.isCommandDown() ? selected : std::set<NoteId>();
        selected = boxKeeps;
        repaint();
        return;
    }

    anchor = *hit;
    if (! selected.contains (hit->id))   // a note outside the selection becomes it
        selected = { hit->id };
    dragNotes = selectedNotes();
    pinFrom = snapshot();
    drag = mode;
    if (mode == Drag::move)
        audition (hit->pitch, hit->velocity);
    repaint();
}

void NotesView::drawNote (const juce::MouseEvent& e)
{
    // Draw a note there, as long as the last one; keep dragging to stretch it.
    const auto length = lastLength > 0.0 ? lastLength : minLength();
    Note n { 0, std::max (0.0, snap (xToBeat ((float) e.x), true)), length, yToPitch (e.y), newVelocity };
    if (! source->pitches().contains (n.pitch))
        return;
    begin();
    n.id = source->add (n);
    refresh();   // the new note is in `notes` before the drag stretches it
    selected = { n.id };
    anchor = n;
    dragNotes = { n };
    drawnLength = n.length;
    drag = Drag::draw;
    audition (n.pitch, n.velocity);
}

void NotesView::mouseDrag (const juce::MouseEvent& e)
{
    if (source == nullptr || controllers->mouseDrag (e))
        return;
    const auto dx = xToBeat ((float) e.x) - xToBeat ((float) dragFrom.x);

    switch (drag)
    {
        case Drag::divider:
        {
            const auto low = controllers->minHeight(), high = controllers->maxHeight();
            const auto dy = e.y - dragFrom.y;
            auto heights = laneStarts;
            if (divider.above < 0)   // the top edge: up is taller; every lane scales alike
            {
                const auto total = std::accumulate (laneStarts.begin(), laneStarts.end(), 0);
                const auto scale = std::max (0.0, (double) (total - dy) / (double) std::max (1, total));
                for (auto& h : heights)
                    h = juce::jlimit (low, high, juce::roundToInt ((double) h * scale));
            }
            else   // between two lanes: what one gains the other loses, down to the smallest a lane can be
            {
                const auto upper = (size_t) divider.above, lower = upper + 1;
                const auto from = std::max (low - laneStarts[upper], laneStarts[lower] - high);
                const auto to = std::min (high - laneStarts[upper], laneStarts[lower] - low);
                const auto moved = from <= to ? juce::jlimit (from, to, dy) : 0;   // no room either way: nothing moves
                heights[upper] = laneStarts[upper] + moved;
                heights[lower] = laneStarts[lower] - moved;
            }
            for (size_t i = 0; i < heights.size(); ++i)
            {
                if (heights[i] == laneStarts[i])
                    continue;
                if (i == 0)
                {
                    velocityFolded = false;
                    velocityFold.folded = false;
                    velocityHeight = heights[0];
                }
                else
                    controllers->setLaneHeight ((int) i - 1, heights[i]);
            }
            resized();
            repaint();
            return;
        }
        case Drag::panelEdge:   // the panel's width follows the mouse; its left edge is under it
            operationsWidth = getWidth() - e.x;
            resized();
            repaint();
            return;
        case Drag::keys:
            if (const auto pitch = yToPitch (e.y); pitch != lastAuditioned)
                audition (pitch);
            return;

        case Drag::playhead:
            dragPlayheadTo (xToBeat ((float) e.x), e.mods.isAltDown());
            return;

        case Drag::ruler:
            if (e.getDistanceFromDragStart() > clickSlop)   // a time selection: every row, and the lanes' points
            {
                const auto a = std::max (0.0, snap (xToBeat ((float) dragFrom.x))), b = std::max (0.0, snap (xToBeat ((float) e.x)));
                selectTime ({ std::min (a, b), std::max (a, b), true });
            }
            return;

        case Drag::loopMove:
        case Drag::loopStart:
        case Drag::loopEnd:
        {
            // Snapped, at least a grid step (or a 64th) long.
            const auto shortest = minLength();
            auto loop = loopFrom;
            if (drag == Drag::loopMove)
                loop = loop.movedToStartAt (std::max (0.0, snap (loopFrom.getStart() + dx)));
            else if (drag == Drag::loopStart)
                loop = loop.withStart (juce::jlimit (0.0, loopFrom.getEnd() - shortest, snap (loopFrom.getStart() + dx)));
            else
                loop = loop.withEnd (std::max (loopFrom.getStart() + shortest, snap (loopFrom.getEnd() + dx)));
            if (loop != source->loop())
                source->setLoop (loop);
            return;
        }

        case Drag::clipStart:
        case Drag::clipEnd:
        {
            // The clip's start or end, as the arrangement trims it: its notes stay where they are in the song.
            auto* edited = dynamic_cast<ClipNotes*> (source.get());
            if (edited == nullptr)
                return;
            auto& clip = edited->getClip();
            const auto offset = source->songOffset();
            const auto at = [&] (double beat) { return edit.tempoSequence.toTime (te::BeatPosition::fromBeats (beat + offset)); };
            if (drag == Drag::clipEnd)
                clip.setEnd (at (std::max (clipFrom.getStart() + minLength(), snap (clipFrom.getEnd() + dx))), true);
            else
                clip.setStart (at (juce::jlimit (-offset, clipFrom.getEnd() - minLength(), snap (clipFrom.getStart() + dx))), true, false);
            return;
        }

        case Drag::move:
        {
            auto beats = snap (anchor.start + dx) - anchor.start;
            auto semitones = yToPitch (e.y) - yToPitch (dragFrom.y);
            if (e.mods.isShiftDown())   // locks whichever way the drag has gone less (automation points' rule)
            {
                if (std::abs (e.x - dragFrom.x) >= std::abs (e.y - dragFrom.y))
                    semitones = 0;
                else
                    beats = 0.0;
            }
            preview = wwd::moved (dragNotes, beats, semitones, source->pitches());
            if (preview.empty())   // a time selection with no notes: it moves alone
            {
                movedBeats = std::max (beats, -pinFrom.span.start);
                break;
            }
            movedBeats = preview.front().start - dragNotes.front().start;
            if (const auto pitch = anchor.pitch + preview.front().pitch - dragNotes.front().pitch; anchor.id != 0 && pitch != lastAuditioned)
                audition (pitch, anchor.velocity);
            break;
        }

        case Drag::paint:
        {
            const auto from = std::max (0.0, snap (xToBeat ((float) dragFrom.x), true));
            const auto step = gridStep() > 0.0 ? gridStep() : minLength();
            adding = wwd::paint (from, std::max (from, xToBeat ((float) e.x)), step, lastLength > 0.0 ? lastLength : step, yToPitch (dragFrom.y), newVelocity);
            if (adding.front().pitch != lastAuditioned)
                audition (adding.front().pitch);
            break;
        }

        case Drag::split:   // one way to cut: a click (9.11 f, playtest 3)
            break;

        case Drag::erase:
        {
            Drag mode = Drag::none;
            if (const auto* n = noteAt (e.getPosition(), mode))
                erasing.insert (n->id);
            break;
        }

        case Drag::spanStart:
        case Drag::spanEnd:
        {
            // Stretch: the selected notes scale in time, holding the other side (Logic's time handles).
            const auto from = pinFrom.span;
            auto to = from;
            if (drag == Drag::spanEnd)
                to.end = std::max (to.start + minLength(), snap (from.end + dx));
            else
                to.start = juce::jlimit (0.0, to.end - minLength(), snap (from.start + dx));
            pin = { to, selected, shownKey };
            preview = stretchSpan (dragNotes, from, to).changed;
            break;
        }

        case Drag::draw:
            // A note being drawn: once the mouse moves, its end follows it, longer or shorter (the wheel steps it too).
            if (std::abs (e.getDistanceFromDragStartX()) > clickSlop)
                drawnLength = std::max (minLength(), snap (xToBeat ((float) e.x)) - anchor.start);
            preview = dragNotes;
            for (auto& n : preview)
                n.length = drawnLength;
            break;

        case Drag::resizeEnd:
        {
            const auto minLen = minLength();
            const auto end = snap (anchor.start + anchor.length + dx);
            const auto delta = std::max (end, anchor.start + minLen) - (anchor.start + anchor.length);
            preview = dragNotes;
            for (auto& n : preview)
                n.length = std::max (minLen, n.length + delta);
            break;
        }

        case Drag::resizeStart:
        {
            const auto minLen = minLength();
            const auto delta = std::min (snap (anchor.start + dx), anchor.start + anchor.length - minLen) - anchor.start;
            preview = dragNotes;
            for (auto& n : preview)
            {
                const auto end = n.start + n.length;
                n.start = std::clamp (n.start + delta, 0.0, end - minLen);
                n.length = end - n.start;
            }
            break;
        }

        case Drag::box:
        {
            box = juce::Rectangle<int> (dragFrom, e.getPosition()).getIntersection (gridArea());
            selected = boxKeeps;
            for (const auto& n : notes)
                if (noteBounds (n).intersects (box.toFloat()))
                    selected.insert (n.id);
            break;
        }

        case Drag::velocity:
        {
            const auto inner = velocityArea().toFloat();
            const auto fine = e.mods.isCommandDown() ? fineDrag : 1.0f;
            const auto delta = juce::roundToInt ((float) (dragFrom.y - e.y) * fine * 127.0f / inner.getHeight());
            preview = dragNotes;
            for (auto& n : preview)
                setLaneValue (n, laneValueOf (n) + delta);
            break;
        }

        case Drag::velocityDraw:
        {
            // The pen's points from the press to here (the shapes end on the grid); each note they span takes their
            // value at its start.
            const auto inner = velocityArea().toFloat();
            velocityPath.push_back ({ std::max (0.0, xToBeat ((float) e.x)), juce::jlimit (0.0f, 1.0f, (inner.getBottom() - (float) e.y) / inner.getHeight()), 0.0f, false });
            auto path = velocityPath;
            if (controllers->pen != PenShape::free && ! e.mods.isAltDown())
                path.back().time = std::max (0.0, snap (path.back().time));
            const auto drawn = penPoints (controllers->pen, path, controllers->penStep (zoomStep()), penSeed);
            preview.clear();
            if (drawn.empty())
                break;
            for (auto n : dragNotes)
                if (n.start >= drawn.front().time - 1.0e-9 && n.start <= drawn.back().time + 1.0e-9)
                {
                    setLaneValue (n, juce::jlimit (1, 127, juce::roundToInt (wwd::valueAt (drawn, n.start) * 127.0f)));
                    preview.push_back (n);
                }
            break;
        }

        case Drag::velocityErase:   // Erase: stalks under the drag go back to the default velocity
        case Drag::velocityLine:
        {
            // Every note whose stalk the line crosses takes the line's value there.
            const auto inner = velocityArea().toFloat();
            const auto valueAt = [&] (float y) { return juce::jlimit (1, 127, juce::roundToInt ((inner.getBottom() - y) / inner.getHeight() * 127.0f)); };
            const auto x1 = (float) std::min (dragFrom.x, e.x), x2 = (float) std::max (dragFrom.x, e.x);
            preview.clear();
            for (auto n : dragNotes)
            {
                const auto x = beatToX (n.start);
                if (x < x1 || x > x2)
                    continue;
                const auto t = x2 > x1 ? (x - (float) dragFrom.x) / (float) (e.x - dragFrom.x) : 0.0f;
                setLaneValue (n, drag == Drag::velocityErase ? laneDefault() : valueAt ((float) dragFrom.y + t * (float) (e.y - dragFrom.y)));
                preview.push_back (n);
            }
            break;
        }

        case Drag::none:
            return;
    }
    repaint();
}

void NotesView::mouseUp (const juce::MouseEvent& e)
{
    if (controllers->mouseUp (e))
    {
        repaint();
        return;
    }
    if (source != nullptr)
    {
        const auto clicked = e.getDistanceFromDragStart() <= clickSlop;
        if ((drag == Drag::ruler || drag == Drag::clipStart || drag == Drag::clipEnd) && clicked)
            dragPlayheadTo (xToBeat ((float) dragFrom.x), e.mods.isAltDown());   // a click in the ruler moves the playhead; one on the grid never does
        else if (drag == Drag::paint && ! adding.empty())
        {
            begin();
            selected.clear();
            for (const auto& n : adding)
                selected.insert (source->add (n));
        }
        else if (drag == Drag::erase && ! erasing.empty())
        {
            begin();
            source->remove ({ erasing.begin(), erasing.end() });
        }
        else if (drag == Drag::spanStart || drag == Drag::spanEnd)
        {
            // Stretch: the notes, and a time selection's points, scale in time as one undo step with the span.
            const auto to = pin.span, from = pinFrom.span;
            pin = stretchPinned ? pinFrom : SpanPin {};   // as it was: a derived span stays derived
            if (! (to == from))
            {
                begin();
                if (! preview.empty())
                    commit (preview);
                if (auto* clip = controllerClip(); clip != nullptr && to.wholeTime)
                    stretchControllers (*clip, { from.start, from.end }, { to.start, to.end });
                pinSpan (to, &pinFrom);
            }
        }
        else if (drag == Drag::move && dragNotes.empty() && movedBeats != 0.0 && pin.holds (selected, shownKey))
        {
            // A time selection with no notes, moved: its points go with it.
            begin();
            moveTimePoints (pin.span, movedBeats);
            pinSpan (pin.span.movedBy (movedBeats), &pinFrom);
        }
        else if ((drag == Drag::clipStart || drag == Drag::clipEnd) && ! clicked)
        {
            // A trim that reaches a neighbour cuts it back, as the arrangement's trims do (same undo step).
            if (auto* edited = dynamic_cast<ClipNotes*> (source.get()))
                overwriteUnder (edited->getClip());
        }
        else if (drag == Drag::split)
        {
            // A click cuts the note nearest the pointer's row that sounds there (and, if it's selected, every selected
            // note under that time); Shift cuts every note at that point (9.11 f). A drag cuts nothing.
            if (clicked)
                applyEdit (split (splitTargets (dragFrom, splitBeat, e.mods.isShiftDown()), splitBeat));
        }
        else if (! preview.empty() && preview != dragNotes)
        {
            if (drag != Drag::draw)   // a drawn note's stretch joins the step that drew it
                begin();
            const auto pinned = drag == Drag::move && pin.holds (selected, shownKey);
            commit (preview);
            if (drag == Drag::draw || drag == Drag::resizeEnd || drag == Drag::resizeStart)
                for (const auto& n : preview)
                    if (n.id == anchor.id)
                        lastLength = n.length;
            if (pinned)   // a pinned span goes with its notes (a time selection's points too)
            {
                moveTimePoints (pin.span, movedBeats);
                pinSpan (pin.span.movedBy (movedBeats), &pinFrom);
            }
        }
        else if (drag == Drag::draw)
        {
            lastLength = anchor.length;
        }
        else if (drag == Drag::move && preview.empty() && anchor.id != 0)   // a click on one of several selected: it alone
        {
            selected = { anchor.id };
        }
    }
    drag = Drag::none;
    preview.clear();
    adding.clear();
    erasing.clear();
    box = {};
    refresh();
}

void NotesView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (source == nullptr)
        return;
    const auto delta = wheel.deltaY != 0.0f ? wheel.deltaY : wheel.deltaX;
    // While drawing in a lane, the wheel shapes the pen's step (a drawn note's length follows the mouse only).
    if (drag == Drag::velocityDraw || controllers->isDrawing())
    {
        controllers->wheelPen (delta, e.mods.isAltDown());
        toolRow->refresh();
        if (drag == Drag::velocityDraw)
            mouseDrag (e.withNewPosition (e.getPosition()));
        return;
    }
    // Over a lane's header while something is dragged: nothing (a lane resizing under a drag would move what's dragged).
    const auto stack = controllersArea();
    const auto overHeaders = velocityHeaderArea().contains (e.getPosition())
                          || juce::Rectangle<int> (0, stack.getY(), stack.getX(), stack.getHeight()).contains (e.getPosition());
    if (overHeaders && (drag != Drag::none || controllers->isDragging()))
        return;
    // Shift+Alt over any lane's header: every lane to one height (Premiere's Shift+wheel, with Alt as note rows' Alt+wheel).
    if (overHeaders && e.mods.isShiftDown() && e.mods.isAltDown())
    {
        setAllLaneHeights (controllers->commonHeight() + controllers->heightStep (delta));
        return;
    }
    // Alt over the velocity lane's header: that lane taller or shorter (a controller lane's header: the same, in the stack).
    if (velocityHeaderArea().contains (e.getPosition()) && e.mods.isAltDown())
    {
        velocityFolded = false;
        velocityFold.folded = false;
        velocityHeight = juce::jlimit (controllers->minHeight(), controllers->maxHeight(),
                                       velocityArea().getHeight() + controllers->heightStep (delta));
        resized();
        repaint();
        return;
    }
    if (controllers->mouseWheelMove (e, wheel))
        return;
    if ((e.mods.isCommandDown() && e.mods.isShiftDown()) || e.mods.isAltDown())
    {
        // Row height around the pitch under the mouse (Ctrl+Shift or Alt).
        const auto pitch = yToPitch (e.y);
        const auto before = pitchToY (pitch);
        rowZoom = juce::jlimit (0.5, 4.0, rowZoom * std::pow (1.5, delta));
        scrollY += (int) (pitchToY (pitch) - before);
    }
    else if (e.mods.isCommandDown())
    {
        // Time around the mouse.
        const auto beat = xToBeat ((float) e.x);
        pixelsPerBeat = juce::jlimit (4.0, 2000.0, pixelsPerBeat * std::pow (1.5, delta));
        viewStart = beat - (e.x - gridArea().getX()) / pixelsPerBeat;
    }
    else if (e.mods.isShiftDown() || wheel.deltaX != 0.0f)
    {
        viewStart = std::max (source->range().getStart() - 4.0, viewStart - delta * 200.0 / pixelsPerBeat);
    }
    else
    {
        scrollY -= juce::roundToInt (delta * 10.0f * (float) rowHeight());
    }
    clampScroll();
    repaint();
}

bool NotesView::keyPressed (const juce::KeyPress& key)
{
    if (operations->isPreviewing() && (key == juce::KeyPress::escapeKey || key == juce::KeyPress::returnKey))
    {
        // The operations panel's preview: Esc puts the notes back, Enter keeps them.
        if (key == juce::KeyPress::escapeKey)
            operations->discard();
        else
            operations->leave();
        return true;
    }
    if (key == juce::KeyPress::escapeKey && source != nullptr)
    {
        // Esc: clears the selection, else goes back to the Pointer.
        borrow = {};
        if (! span().isEmpty())
        {
            clearSpan();
            selected.clear();
            repaint();
            return true;
        }
        if (tool != Tool::pointer)
        {
            setTool (Tool::pointer);
            return true;
        }
        return false;
    }
    if (source == nullptr || selected.empty())
        return false;
    const auto octave = key.getModifiers().isShiftDown() ? 12 : 1;
    const auto step = std::max (gridStep(), minLength());
    if (key.getKeyCode() == juce::KeyPress::upKey)    { moveSelection (0.0, octave); return true; }
    if (key.getKeyCode() == juce::KeyPress::downKey)  { moveSelection (0.0, -octave); return true; }
    if (key.getKeyCode() == juce::KeyPress::rightKey) { moveSelection (step, 0); return true; }
    if (key.getKeyCode() == juce::KeyPress::leftKey)  { moveSelection (-step, 0); return true; }
    return false;
}

void NotesView::showMenu()
{
    juce::PopupMenu menu;
    addPanelMenu (menu);
    styleMenu::show (std::move (menu));
}

void NotesView::addPanelMenu (juce::PopupMenu& menu)
{
    // The settings here are the song's (saved with it, not undoable), so the menu closes before the song can: `e`.
    auto* e = &edit;
    const auto now = notesSettingsOf (edit);
    const auto keyName = [] (int key) { return juce::MidiMessage::getMidiNoteName (key, true, false, 4); };
    const auto set = [e] (auto change) { return [e, change] { auto s = notesSettingsOf (*e); change (s); setNotesSettings (*e, s); }; };

    // Actions first; the grid, the amount and the scale are values (actions.md).
    juce::PopupMenu tools;
    for (const auto& info : toolList)
        actions.addTo (tools, info.action, this);
    juce::PopupMenu pens;
    for (const auto& [shape, name] : penShapes())
        actions.addTo (pens, penActionOf (shape), this);
    pens.addSeparator();
    actions.addTo (pens, "notes.nextPen", this);
    tools.addSeparator();
    tools.addSubMenu ("Pen shape", pens);
    menu.addSubMenu ("Tool", tools);
    juce::PopupMenu ops;
    actions.addTo (ops, "notes.operations", this);
    ops.addSeparator();
    for (const auto* id : { "notes.humanize", "notes.velocity", "notes.legato", "notes.fixedLength", "notes.removeOverlaps",
                            "notes.quantizeEnds", "notes.mute", "notes.glue" })
        actions.addTo (ops, id, this);
    ops.addSeparator();
    actions.addTo (ops, "notes.extractGroove", this);
    actions.addTo (ops, "notes.commitGroove", this);
    ops.addSeparator();
    actions.addTo (ops, "notes.cropToClip", this);
    actions.addTo (ops, "notes.earlyNotes", this);
    menu.addSubMenu ("Notes", ops);
    menu.addSeparator();
    actions.addTo (menu, "edit.delete", this);
    actions.addTo (menu, "notes.alignToNotes", this);
    if (auto* clip = selection.getEditedClip(); clip != nullptr && clip->canLoop())
        actions.addTo (menu, "clip.loop", this);
    menu.addSeparator();
    menu.addSubMenu ("Grid", gridMenu (edit));
    menu.addSeparator();
    actions.addTo (menu, "edit.quantize", this);
    juce::PopupMenu amount;
    for (auto percent : { 100, 75, 50, 25 })
        amount.addItem (juce::String (percent) + "%", true, juce::roundToInt (now.quantizeAmount * 100) == percent,
                        set ([percent] (NotesSettings& s) { s.quantizeAmount = percent / 100.0; }));
    menu.addSubMenu ("Quantize amount", amount);
    actions.addTo (menu, "notes.quantizeInput", this);
    menu.addSeparator();
    juce::PopupMenu scale;
    scale.addItem ("No scale", true, now.scale < 0, set ([] (NotesSettings& s) { s.scale = -1; }));
    juce::PopupMenu root;
    for (int k = 0; k < 12; ++k)
        root.addItem (keyName (k), true, now.scaleRoot == k, set ([k] (NotesSettings& s) { s.scaleRoot = k; }));
    scale.addSubMenu ("Root: " + keyName (now.scaleRoot), root);
    scale.addSeparator();
    for (int i = 0; i < (int) scales().size(); ++i)
        scale.addItem (scales()[(size_t) i].name, true, now.scale == i, set ([i] (NotesSettings& s) { s.scale = i; }));
    menu.addSubMenu (now.scale < 0 ? juce::String ("Scale") : "Scale: " + keyName (now.scaleRoot) + " " + scales()[(size_t) now.scale].name, scale);
    actions.addTo (menu, "notes.ghosts", this);
}

void NotesView::quantize()
{
    if (source == nullptr)
        return;
    const auto step = zoomStep() > 0.0 ? zoomStep() : 0.25;   // Off: 1/16
    const auto some = selected.empty() ? notes : selectedNotes();
    begin();
    commit (quantized (some, edit.tempoSequence, step, source->songOffset(), notesSettingsOf (edit).quantizeAmount));
    refresh();
}

void NotesView::glue()
{
    applyEdit (wwd::glue (selectedNotes()));
}

//==============================================================================
// Note operations (midi-tools.md 9.4b)

int NotesView::laneValueOf (const Note& n) const   { return laneValue == LaneValue::velocity ? n.velocity : n.release; }
int NotesView::laneDefault() const                 { return laneValue == LaneValue::velocity ? newVelocity : rangeOf (StepValue::release).defaultValue; }

void NotesView::setLaneValue (Note& n, int value) const
{
    (laneValue == LaneValue::velocity ? n.velocity : n.release) = juce::jlimit (1, 127, value);
}

std::vector<Note> NotesView::targets() const
{
    return selected.empty() ? notes : selectedNotes();
}

void NotesView::operateNow (const std::function<std::vector<Note> (const std::vector<Note>&)>& op)
{
    if (source == nullptr || notes.empty())
        return;
    begin();
    commit (op (targets()));
    refresh();
}

void NotesView::fixedLengthOperation()
{
    const auto step = zoomStep() > 0.0 ? zoomStep() : 0.25;   // Off: 1/16
    operateNow ([step] (const std::vector<Note>& some) { return fixedLength (some, step); });
}

void NotesView::removeOverlapsOperation()
{
    operateNow ([] (const std::vector<Note>& some) { return removeOverlaps (some); });
}

void NotesView::quantizeEnds()
{
    const auto step = zoomStep() > 0.0 ? zoomStep() : 0.25;
    const auto offset = source != nullptr ? source->songOffset() : 0.0;
    const auto amount = notesSettingsOf (edit).quantizeAmount;
    operateNow ([this, step, offset, amount] (const std::vector<Note>& some) { return quantizedEnds (some, edit.tempoSequence, step, offset, amount); });
}

void NotesView::muteNotes()
{
    operateNow ([] (const std::vector<Note>& some) { return muteToggled (some); });
}

//==============================================================================
// Tools and ranges

void NotesView::setTool (Tool t)
{
    operations->leave();   // anything done here keeps the operations panel's preview
    tool = t;
    toolRow->refresh();
    actions.onRun();   // menus' ticks
    repaint();
}

bool NotesView::isActionKeyDown (const juce::String& id) const
{
    if (actions.keysOf == nullptr)
        return false;
    const auto mods = juce::ModifierKeys::getCurrentModifiersRealtime().withoutMouseButtons();
    for (const auto& k : actions.keysOf (id))
        if (juce::KeyPress::isKeyCurrentlyDown (k.getKeyCode()) && k.getModifiers().withoutMouseButtons() == mods)
            return true;
    return false;
}

void NotesView::chooseTool (Tool t, const juce::String& id)
{
    // Run by its key: remember the tool before, in case the key is held (key repeats change nothing). From a menu,
    // a button or the palette nothing is held, and the tool simply changes.
    const auto held = isActionKeyDown (id);
    if (held && borrow.id == id)
        return;
    const auto before = borrow.id.isNotEmpty() ? borrow.before : tool;   // a second key while one is held: back to the first's
    borrow = held ? Borrow { id, before, juce::Time::getMillisecondCounter() } : Borrow {};
    setTool (t);
}

bool NotesView::keyStateChanged (bool)
{
    if (borrow.id.isNotEmpty() && ! isActionKeyDown (borrow.id))
    {
        if (juce::Time::getMillisecondCounter() - borrow.since >= holdMs)
            setTool (borrow.before);   // a borrow: let go, back to the tool before
        borrow = {};
    }
    return false;
}

void NotesView::selectTime (NoteSpan s)
{
    selected.clear();
    controllers->clearSelection();
    for (const auto& n : caught (notes, s))
        selected.insert (n.id);
    pinSpan (s);
}

NoteSpan NotesView::span() const
{
    if (pin.holds (selected, shownKey))
        return drag == Drag::move ? pin.span.movedBy (movedBeats) : pin.span;
    // The selected notes, as drawn now, out to the grid: the line at or before the first start, at or after the last end.
    auto from = std::numeric_limits<double>::max(), to = std::numeric_limits<double>::lowest();
    for (const auto& n : shownNotes())
        if (selected.contains (n.id))
        {
            from = std::min (from, n.start);
            to = std::max (to, n.start + n.length);
        }
    if (from > to)
        return {};
    // The zoom's grid, whatever the keys (Alt frees a drag, not the box); the Select tool's Align option can have the notes' own edges (9.11 e).
    const auto step = zoomStep();
    if (step <= 0.0 || alignToNotes())
        return { from, to, false };
    const auto offset = source->songOffset();
    const auto line = [&] (double beat) { return snapBeat (edit.tempoSequence, beat + offset, step, true) - offset; };
    return { line (from), line (to + step - 1.0e-9), false };
}

void NotesView::pinSpan (NoteSpan s, const SpanPin* before)
{
    const SpanPin after { s, selected, shownKey };
    if (before == nullptr)
    {
        restorePin (after);
        return;
    }
    juce::Component::SafePointer<NotesView> safe (this);
    edit.getUndoManager().perform (new SpanStep ([safe] (const SpanPin& p) { if (safe != nullptr) safe->restorePin (p); }, *before, after));
}

void NotesView::restorePin (const SpanPin& p)
{
    if (p.key != shownKey)   // the panel shows another clip now
        return;
    pin = p;
    selected = p.ids;
    repaint();
}

void NotesView::moveTimePoints (const NoteSpan& from, double beats)
{
    if (auto* clip = controllerClip(); clip != nullptr && from.wholeTime)
        moveControllers (*clip, { from.start, from.end }, beats);
}

juce::Rectangle<float> NotesView::spanZone() const
{
    const auto s = span();
    if (s.isEmpty() || ! (selected.size() > 1 || (s.wholeTime && pin.holds (selected, shownKey))))   // one note: no box
        return {};
    const auto grid = gridArea().toFloat();
    if (s.wholeTime)   // every row, and the lanes under them
        return juce::Rectangle<float>::leftTopRightBottom (beatToX (s.start), grid.getY(), beatToX (s.end), (float) getHeight());
    int low = 127, high = 0;
    for (const auto& n : shownNotes())
        if (selected.contains (n.id))
        {
            low = std::min (low, n.pitch);
            high = std::max (high, n.pitch);
        }
    if (low > high)
        return {};
    return juce::Rectangle<float>::leftTopRightBottom (beatToX (s.start), pitchToY (high), beatToX (s.end), pitchToY (low) + (float) rowHeight());
}

NotesView::Drag NotesView::spanEdgeAt (juce::Point<int> p) const
{
    const auto zone = spanZone();
    if (zone.isEmpty())
        return Drag::none;
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto y = (float) p.y;
    const auto inRuler = rulerArea().toFloat().contains (p.toFloat()) && (braceArea().isEmpty() || y < braceArea().getY());   // the brace keeps its own
    const auto inZone = span().wholeTime && y >= zone.getY() && y <= zone.getBottom() && (float) p.x >= (float) gridArea().getX();
    if (inRuler || inZone)
    {
        const auto grab = (float) t.size.edgeGrab;
        if (std::abs ((float) p.x - zone.getRight()) <= grab)
            return Drag::spanEnd;
        if (std::abs ((float) p.x - zone.getX()) <= grab)
            return Drag::spanStart;
        return Drag::none;
    }
    if (span().wholeTime)
        return Drag::none;
    const auto handles = spanHandles (t, zone);
    return handles[1].contains (p.toFloat()) ? Drag::spanEnd : handles[0].contains (p.toFloat()) ? Drag::spanStart : Drag::none;
}
int NotesView::litPitch() const
{
    switch (drag)
    {
        case Drag::draw: case Drag::move: case Drag::resizeEnd: case Drag::resizeStart:
            for (const auto& n : preview)   // where the note is being dragged to
                if (n.id == anchor.id)
                    return n.pitch;
            return anchor.pitch;
        case Drag::keys: case Drag::paint:
            return lastAuditioned;
        default:
            return -1;
    }
}

bool NotesView::playheadAt (juce::Point<int> p) const
{
    if (source == nullptr || playheadX < 0.0f)
        return false;
    const auto grab = (float) ThemeLookAndFeel::theme (*this).size.edgeGrab;
    if (std::abs ((float) p.x - playheadX) > grab)
        return false;
    return rulerArea().contains (p) && clipEdgeAt (p) == Drag::none;   // only the ruler's handle drags it (playtest 3); the clip's own edges keep the ruler's upper half where they sit
}

void NotesView::dragPlayheadTo (double beat, bool free)
{
    if (source == nullptr || edit.getTransport().isRecording())
        return;
    auto at = std::max (0.0, free ? beat : snap (beat));
    // Magnets: the clip's start and bar 1 pull the playhead in when it is close, so getting there needs no aim.
    const auto pull = (double) ThemeLookAndFeel::theme (*this).size.edgeGrab / std::max (1.0f, beatToX (1.0) - beatToX (0.0));
    for (const auto target : { source->range().getStart(), -source->songOffset() })
        if (std::abs (at - target) <= pull)
            at = target;
    edit.getTransport().setPosition (edit.tempoSequence.toTime (te::BeatPosition::fromBeats (std::max (0.0, at + source->songOffset()))));
}

NotesView::Drag NotesView::clipEdgeAt (juce::Point<int> p) const
{
    auto* edited = dynamic_cast<ClipNotes*> (source.get());
    const auto ruler = rulerArea().toFloat();
    const auto brace = braceArea();
    // The ruler's upper half (above the brace when one shows): its lower half keeps time selections from the clip's start.
    const auto top = ruler.withHeight (brace.isEmpty() ? ruler.getHeight() / 2.0f : std::min (ruler.getHeight() / 2.0f, brace.getY() - ruler.getY()));
    if (edited == nullptr || ! top.contains (p.toFloat()))
        return Drag::none;
    const auto grab = (float) ThemeLookAndFeel::theme (*this).size.edgeGrab;
    const auto shown = source->range();
    if (std::abs ((float) p.x - beatToX (shown.getEnd())) <= grab)
        return Drag::clipEnd;
    if (std::abs ((float) p.x - beatToX (shown.getStart())) <= grab && ! loops (edited->getClip()))   // a loop's start is the brace's
        return Drag::clipStart;
    return Drag::none;
}

void NotesView::showLaneMenu()
{
    // The velocity lane's right-click, in the lanes' order: what it shows, its own items, then the panel's (the grid).
    juce::Component::SafePointer<NotesView> safe (this);
    const auto choose = [safe] (LaneValue v) { return [safe, v] { if (safe != nullptr) { safe->laneValue = v; safe->refresh(); } }; };
    juce::PopupMenu menu;
    menu.addItem ("Velocity", true, laneValue == LaneValue::velocity, choose (LaneValue::velocity));
    menu.addItem ("Release", true, laneValue == LaneValue::release, choose (LaneValue::release));
    menu.addSeparator();
    const auto name = laneValue == LaneValue::velocity ? juce::String ("velocity") : juce::String ("release velocity");
    menu.addItem ("Reset " + name + " to " + juce::String (laneDefault()) + (selected.empty() ? "" : " (the selected notes)"), ! notes.empty(), false, [safe]
    {
        if (safe == nullptr)
            return;
        safe->operateNow ([safe] (const std::vector<Note>& some)
        {
            auto out = some;
            for (auto& n : out)
                safe->setLaneValue (n, safe->laneDefault());
            return out;
        });
    });
    menu.addSeparator();
    menu.addItem ("Equal heights", [safe] { if (safe != nullptr) safe->setAllLaneHeights (safe->velocityArea().getHeight()); });
    menu.addSeparator();
    menu.addSubMenu ("Grid", gridMenu (edit));
    styleMenu::show (std::move (menu));
}

void NotesView::cropToClip()
{
    if (source == nullptr)
        return;
    const auto played = source->loop().isEmpty() ? source->range() : source->loop();
    applyEdit (cropTo (notes, played));
}
} // namespace wwd
