#include "NotesView.h"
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
te::MidiClip* NotesView::controllerClip() const
{
    return namedLanes() ? nullptr : shownClip();   // a beat clip has no controller lanes
}

//==============================================================================
// Note operations (midi-tools.md 9.4b)

int NotesView::laneValueOf (const Note& n, int kind)   { return kind == lanes::release ? n.release : n.velocity; }

int NotesView::stalkDefault (int kind)                 { return kind == lanes::release ? rangeOf (StepValue::release).defaultValue : defaultVelocity; }

void NotesView::setLaneValue (Note& n, int kind, int value)
{
    (kind == lanes::release ? n.release : n.velocity) = juce::jlimit (1, 127, value);
}

Note NotesView::playingAt (const NoteStages& s, int kind, int value)
{
    auto n = s.written;
    setLaneValue (n, kind, laneValueOf (n, kind) + value - laneValueOf (s.playing, kind));
    return n;
}

//==============================================================================
// Pitch lines (note-lines.md)

const NoteStages* NotesView::findNote (NoteId id) const
{
    const auto found = std::find_if (stages.begin(), stages.end(), [id] (auto& s) { return s.adjusted.id == id; });
    return id != 0 && found != stages.end() ? &*found : nullptr;
}

bool NotesView::hasLines() const
{
    const auto some = targets();
    return std::any_of (some.begin(), some.end(), [] (auto& n) { return ! n.line.empty(); });
}

std::shared_ptr<const NoteLane> NotesView::laneOf (NoteId id) const
{
    return std::make_shared<NoteLane> (*shownClip(), id, ! namedLanes());
}

LaneGeometry NotesView::lineGeometry (const NoteStages& s) const
{
    // A semitone is a row, so a line reaches the row of the pitch it plays; its middle is the note's own. It's where the note
    // plays, its points' beats the clip's.
    const auto r = noteBounds (s.playing);
    const auto later = s.playing.start - s.adjusted.start;
    const auto height = 2.0f * lineRange * (float) rowHeight();
    return { r.withSizeKeepingCentre (r.getWidth(), height), r.getX(), r.getRight(),
             [this, later] (double beat) { return beatToX (beat + later); }, [this, later] (float x) { return xToBeat (x) - later; } };
}

const NoteStages* NotesView::lineTarget (juce::Point<int> p, bool& onLine) const
{
    onLine = false;
    if (shownClip() == nullptr)
        return nullptr;
    const auto isOn = [&] (const NoteStages& s) { return ! s.adjusted.line.empty() && lines.elementAt (*laneOf (s.adjusted.id), lineGeometry (s), p) != nullptr; };
    onLine = true;
    if (const auto* n = findNote (lineNote); n != nullptr && isOn (*n))   // the one being worked on first
        return n;
    for (auto n = stages.rbegin(); n != stages.rend(); ++n)
        if (isOn (*n))
            return &*n;
    onLine = false;
    Drag mode = Drag::none;
    return noteAt (p, mode);
}

bool NotesView::pressLine (const juce::MouseEvent& e)
{
    auto onLine = false;
    const auto* n = lineTarget (e.getPosition(), onLine);
    if (e.mods.isPopupMenu() && ! onLine)
        return false;
    if (n == nullptr)
    {
        const auto* last = findNote (lineNote);
        if (last == nullptr || last->adjusted.line.empty())
            return false;
        if (e.getNumberOfClicks() == 2)   // off every note, there's no line to add a point to
            return true;
        lines.mouseDown (e, laneOf (lineNote), lineGeometry (*last));   // empty grid: a box over the points of the line last pressed
        return true;
    }
    if (lineNote != n->adjusted.id)
        linePoints.clear();
    lineNote = n->adjusted.id;
    if (! selected.contains (lineNote))
    {
        selected = { lineNote };
        clearSpan();
    }
    if (onLine || e.getNumberOfClicks() == 2)
    {
        lines.mouseDown (e, laneOf (lineNote), lineGeometry (*n));
    }
    else   // on the note, off its line: a drag draws a point
    {
        linePoints.clear();
        drag = Drag::line;
    }
    repaint();
    return true;
}

void NotesView::glide()
{
    const auto beats = std::max (NoteToolOptions::shortest, tools.glide.toBeats (timeScaleAt (viewStart)));
    operateNow ([this, beats] (const std::vector<Note>& some) { return glideToNext (notes, some, beats); });
}

void NotesView::addStalkItems (juce::PopupMenu& menu, int kind)
{
    juce::Component::SafePointer<NotesView> safe (this);
    const auto name = kind == lanes::velocity ? juce::String ("velocity") : juce::String ("release velocity");
    menu.addItem ("Reset " + name + " to " + juce::String (stalkDefault (kind)) + (selected.empty() ? " (every note)" : " (the selected notes)"), ! notes.empty(), false, [safe, kind]
    {
        if (safe == nullptr)
            return;
        safe->operateNow ([kind] (const std::vector<Note>& some)
        {
            auto out = some;
            for (auto& n : out)
                setLaneValue (n, kind, stalkDefault (kind));
            return out;
        });
    });
}
} // namespace wwd
