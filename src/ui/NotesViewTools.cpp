#include "NotesView.h"
#include "NotesToolStrip.h"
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
    return toolSet.get() == Tool::draw ? LaneStack::Press::draw : toolSet.get() == Tool::erase ? LaneStack::Press::erase : LaneStack::Press::edit;
}

} // namespace wwd
