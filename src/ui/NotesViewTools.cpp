#include "NotesView.h"
#include "NotesViewToolRow.h"
#include "DragFeel.h"
#include "GrooveShape.h"
#include "ColourMenu.h"
#include "theme/Material.h"
#include "theme/ThemeText.h"
#include "engine/AudioEngine.h"
#include "engine/Beat.h"
#include "engine/Groove.h"
#include "engine/Mixer.h"
#include "engine/Session.h"
#include "engine/Song.h"
#include "engine/Transport.h"
#include "engine/Timeline.h"
#include "theme/Elements.h"
#include <numeric>

namespace wwd
{
void NotesView::toolsChanged()
{
    tools.save (appStorage());
    portal->refresh();
    actions.onRun();   // menus' ticks
    repaint();
}

TimeScale NotesView::timeScaleAt (double beat) const
{
    auto& tempo = edit.tempoSequence;
    const auto at = tempo.toTime (te::BeatPosition::fromBeats (std::max (0.0, beat + (source != nullptr ? source->songOffset() : 0.0))));
    return { valueStep(), tempo.getBeatsPerSecondAt (at) };
}

NotePlace NotesView::notePlace() const
{
    return { edit.tempoSequence, source != nullptr ? source->songOffset() : 0.0, valueStep() };
}

double NotesView::newNoteLength (double beat) const
{
    switch (tools.newLength)
    {
        case NoteToolOptions::Length::fixed:     return std::max (NoteToolOptions::shortest, tools.fixedLength.toBeats (timeScaleAt (beat)));
        case NoteToolOptions::Length::gridStep:  return minLength();
        case NoteToolOptions::Length::lastDrawn: break;
    }
    return lastLength > 0.0 ? lastLength : minLength();
}

int NotesView::newNoteVelocity (int index) const
{
    switch (tools.newVelocity)
    {
        case NoteToolOptions::Velocity::lastUsed: return lastVelocity;
        case NoteToolOptions::Velocity::random:
        {
            const auto low = std::min (tools.velocityLow, tools.velocityHigh), high = std::max (tools.velocityLow, tools.velocityHigh);
            juce::Random random (penSeed);
            for (int i = 0; i < index; ++i)
                random.nextInt();
            return random.nextInt ({ low, high + 1 });
        }
        case NoteToolOptions::Velocity::fixed: break;
    }
    return tools.velocity;
}

LaneStack::Press NotesView::lanePress() const
{
    return tool == Tool::draw ? LaneStack::Press::draw : tool == Tool::erase ? LaneStack::Press::erase : LaneStack::Press::edit;
}

juce::MouseCursor NotesView::pointerFor (Tool t) const
{
    const auto& theme = ThemeLookAndFeel::theme (*this);
    const auto scale = (float) juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds())->scale;
    if (cursorTool != t || cursorInk != theme.roles.textPrimary || cursorHalo != theme.roles.surface || cursorScale != scale)
    {
        const auto drawn = toolPointer (theme, t, scale);
        cursor = juce::MouseCursor (drawn.image, drawn.hotspot);
        cursorTool = t;
        cursorInk = theme.roles.textPrimary;
        cursorHalo = theme.roles.surface;
        cursorScale = scale;
    }
    return cursor;
}

//==============================================================================
// Tools and ranges

void NotesView::setTool (Tool t)
{
    tool = t;
    if (tool != Tool::line)
        clearLine();
    toolRow->refresh();
    portal->refresh();   // Now shows this tool's options
    actions.onRun();     // menus' ticks
    juce::Desktop::getInstance().getMainMouseSource().triggerFakeMove();   // its pointer at once, before the mouse moves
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
} // namespace wwd
