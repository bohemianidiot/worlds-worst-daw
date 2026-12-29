#include "TimelineRuler.h"
#include "DragFeel.h"
#include "theme/Material.h"
#include "theme/RenderCaches.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
struct RowNames { const char* label; const char* toggle; };   // as shown, and the action that shows or hides it

RowNames namesOf (RulerRow row)
{
    switch (row)
    {
        case RulerRow::sections: return { "Sections", "view.rulerSections" };
        case RulerRow::markers:  return { "Markers", "view.rulerMarkers" };
        case RulerRow::tempo:    return { "Tempo", "view.rulerTempo" };
    }
    return { "", "" };
}

juce::String bpmText (double bpm)
{
    return juce::String (bpm, std::abs (bpm - std::round (bpm)) < 0.005 ? 0 : 2);
}
} // namespace

TimelineRuler::TimelineRuler (te::Edit& e, Selection& s, SongWatcher& w, Actions& a, ActionScope& arr, View v)
    : edit (e), selection (s), watcher (w), actions (a), arrangement (arr), view (std::move (v))
{
    addChildComponent (field);
    field.setWantsKeyboardFocus (true);
    field.onReturnKey = [this]
    {
        const auto text = field.getText();
        auto apply = std::exchange (onField, nullptr);
        onFieldCancel = nullptr;
        field.setVisible (false);
        if (apply != nullptr)
            apply (text);
    };
    field.onFocusLost = [this]
    {
        if (fieldCommitsOnClickAway)   // a name, as track names do
            field.onReturnKey();
        else
            field.onEscapeKey();
    };
    field.onEscapeKey = [this]
    {
        auto cancel = std::exchange (onFieldCancel, nullptr);
        onField = nullptr;
        field.setVisible (false);
        if (cancel != nullptr)
            cancel();
    };
    watcher.add (*this);
    selection.addChangeListener (this);
}

TimelineRuler::~TimelineRuler()
{
    selection.removeChangeListener (this);
    watcher.remove (*this);
}

int TimelineRuler::left() const
{
    return ThemeLookAndFeel::theme (*this).size.trackHeader;
}

int TimelineRuler::preferredHeight() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    int height = 0;
    for (auto row : rulerRows)
        if (showsRow (edit, row))
            height += t.size.rulerRow;
    return height;
}

juce::Rectangle<int> TimelineRuler::rowArea (RulerRow row) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    int y = 0;
    for (auto r : rulerRows)
    {
        if (! showsRow (edit, r))
            continue;
        if (r == row)
            return { left(), y, getWidth() - left(), t.size.rulerRow };
        y += t.size.rulerRow;
    }
    return {};
}

std::optional<RulerRow> TimelineRuler::rowAt (juce::Point<int> p) const
{
    for (auto row : rulerRows)
        if (rowArea (row).contains (p))
            return row;
    return std::nullopt;   // the corner, where the rows are named
}

//==============================================================================
std::vector<TimelineRuler::Tag> TimelineRuler::tags() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto row = rowArea (RulerRow::tempo);
    std::vector<Tag> found;
    if (row.isEmpty())
        return found;

    auto& tempo = edit.tempoSequence;
    const auto pad = (float) t.space.xs;
    const auto add = [&] (bool isTempo, int index, te::TimePosition start, const juce::String& text, std::optional<float> after)
    {
        const auto x = after.value_or (view.timeToX (start.inSeconds()));
        const auto width = ThemeText::width (t, TextStyle::small, text) + 2.0f * pad;
        found.push_back ({ isTempo, index, { x, (float) row.getY(), width, (float) row.getHeight() }, text, after.has_value() });
    };

    // A signature at the same beat as a tempo continues its tag; each half is still edited and dragged alone.
    for (int i = 0; i < tempo.getNumTempos(); ++i)
        add (true, i, tempo.getTempo (i)->getStartTime(), (i == 0 ? juce::String (juce::CharPointer_UTF8 ("\xe2\x99\xa9 ")) : juce::String())
                                                            + bpmText (tempo.getTempo (i)->getBpm()), std::nullopt);
    for (int i = 0; i < tempo.getNumTimeSigs(); ++i)
    {
        auto* sig = tempo.getTimeSig (i);
        std::optional<float> after;
        for (const auto& tag : found)
            if (tag.tempo && std::abs (tempo.getTempo (tag.index)->getStartBeat().inBeats() - sig->getStartBeat().inBeats()) < 1.0e-6)
                after = tag.area.getRight();
        add (false, i, sig->getPosition().getStart(), sig->getStringTimeSig(), after);
    }
    return found;
}

double TimelineRuler::beatOfTag (const Tag& tag) const
{
    return (tag.tempo ? edit.tempoSequence.getTempo (tag.index)->getStartBeat() : edit.tempoSequence.getTimeSig (tag.index)->getStartBeat()).inBeats();
}

std::optional<TimelineRuler::Tag> TimelineRuler::tagAt (juce::Point<int> p) const
{
    for (const auto& tag : tags())
        if (tag.area.contains (p.toFloat()))
            return tag;
    return std::nullopt;
}

std::vector<TimelineRuler::Flag> TimelineRuler::flags() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto row = rowArea (RulerRow::markers);
    std::vector<Flag> found;
    if (row.isEmpty())
        return found;
    for (auto* marker : markers (edit))
    {
        auto text = juce::String (marker->getMarkerID());
        if (marker->getName().isNotEmpty())
            text << " " << marker->getName();
        const auto x = view.timeToX (marker->getPosition().getStart().inSeconds());
        const auto width = ThemeText::width (t, TextStyle::small, text) + 2.0f * (float) t.space.xs;
        found.push_back ({ marker, juce::Rectangle<float> (x, (float) row.getY(), width, (float) row.getHeight()).reduced (0.0f, (float) t.space.xxs), text });
    }
    return found;
}

te::MarkerClip* TimelineRuler::markerAt (juce::Point<int> p) const
{
    te::MarkerClip* found = nullptr;   // the last drawn is on top
    for (const auto& flag : flags())
        if (flag.area.contains (p.toFloat()))
            found = flag.marker;
    return found;
}

//==============================================================================
juce::Rectangle<float> TimelineRuler::blockOf (const te::ArrangerClip& section) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto row = rowArea (RulerRow::sections).toFloat();
    const auto x1 = view.timeToX (section.getPosition().getStart().inSeconds());
    const auto x2 = view.timeToX (section.getPosition().getEnd().inSeconds());
    return juce::Rectangle<float> (x1, row.getY(), x2 - x1, row.getHeight()).reduced (0.0f, (float) t.space.xxs);
}

std::pair<te::ArrangerClip*, TimelineRuler::SectionPart> TimelineRuler::sectionAt (juce::Point<int> p) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (rowAt (p) != RulerRow::sections)
        return { nullptr, SectionPart::body };
    const auto x = (float) p.x, reach = (float) t.size.edgeGrab;
    const auto all = sections (edit);
    // An edge is grabbed from its own side first, so where two sections touch, each side reaches its own section's edge.
    for (auto* section : all)
    {
        const auto block = blockOf (*section);
        if (x >= block.getX() && x - block.getX() <= reach && block.getWidth() > 3 * reach)
            return { section, SectionPart::start };
        if (x <= block.getRight() && block.getRight() - x <= reach)
            return { section, SectionPart::end };
    }
    for (auto* section : all)
    {
        const auto block = blockOf (*section);
        if (x >= block.getX() - reach && x < block.getX())
            return { section, SectionPart::start };
        if (x > block.getRight() && x <= block.getRight() + reach)
            return { section, SectionPart::end };
        if (x >= block.getX() && x <= block.getRight())
        {
            const auto nameRight = block.getX() + 2.0f * (float) t.space.xs + ThemeText::width (t, TextStyle::small, section->getName());
            return { section, x < nameRight ? SectionPart::name : SectionPart::body };
        }
    }
    return { nullptr, SectionPart::body };
}

te::TimePosition TimelineRuler::timeAt (int x) const
{
    return te::TimePosition::fromSeconds (std::max (0.0, view.xToTime ((float) x)));
}

//==============================================================================
const char* TimelineRuler::elementAt (juce::Point<int> p) const
{
    if (p.x < left())
        return "arrangement/header";
    if (markerAt (p) != nullptr)
        return "arrangement/marker";
    if (tagAt (p).has_value())
        return "arrangement/tempo";
    return sectionAt (p).first != nullptr ? "arrangement/section" : "arrangement/ruler";
}

void TimelineRuler::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto lw = (float) t.line;

    for (auto row : rulerRows)
    {
        const auto area = rowArea (row);
        if (area.isEmpty())
            continue;
        paintRuler (g, *this, t, area.toFloat(), "arrangement/ruler");
        paintDivider (g, *this, t, area.toFloat(), Side::bottom);
        g.setColour (t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::small, namesOf (row).label, area.withX (t.space.m).withWidth (left() - 2 * t.space.m).toFloat(),
                         juce::Justification::centredLeft);
    }
    g.reduceClipRegion (getLocalBounds().withTrimmedLeft (left()));
    const auto visible = [this] (juce::Rectangle<float> r) { return r.getRight() >= (float) left() && r.getX() <= (float) getWidth(); };
    // What a block's or flag's name is read against, as clip names are: its translucent fill over the lane over the
    // panel over the window (a near-clear layer is never read as solid).
    const auto under = over (t.roles.trackLane, shownOver (panelMaterial (t), Backdrop::behind (*this, getLocalBounds().getCentre().toFloat(), t)));
    const auto nameOn = [&] (juce::Colour fill) { return textOn (t.roles.clipName, over (fill, under)); };

    // The Sections row: a block over each section's bars in its colour, its name at the start.
    if (! rowArea (RulerRow::sections).isEmpty())
    {
        const auto& part = t.partsOf ("arrangement/section").clip;
        for (auto* section : sections (edit))
        {
            const auto block = blockOf (*section);
            if (! visible (block))
                continue;
            const auto colour = t.trackColour (sectionColourIndex (*section));
            paintGlow (g, block, part.radius, colour, part.glow);
            g.setColour (colour.withAlpha (part.fill));
            g.fillRoundedRectangle (block, part.radius);
            g.setColour (colour);
            if (part.outline > 0.0f)
                g.drawRoundedRectangle (block.reduced (part.outline / 2), part.radius, part.outline);
            // The clip-name role, kept readable on the block as clip names are on clips.
            g.setColour (nameOn (colour.withAlpha (part.fill)));
            g.saveState();
            g.reduceClipRegion (block.toNearestInt());
            ThemeText::draw (g, t, TextStyle::small, section->getName(), block.withTrimmedLeft ((float) t.space.xs), juce::Justification::centredLeft);
            g.restoreState();
            if (selection.isSelected (*section))
                paintSelection (g, t, block, part.radius, "arrangement/section");
        }
        // While a section is dragged or drawn: where it will land, in the selection's style.
        const auto row = rowArea (RulerRow::sections).toFloat().reduced (0.0f, (float) t.space.xxs);
        if (dropAt.has_value())
        {
            const auto x = view.timeToX (dropAt->inSeconds());
            paintSelection (g, t, row.withX (x - lw).withWidth (2.0f * lw), 0.0f, "arrangement/section");
            if (copying)   // the copies, where they'll go in
            {
                auto at = x;
                for (auto* section : movingSections())
                {
                    const auto width = blockOf (*section).getWidth();
                    paintSelection (g, t, row.withX (at).withWidth (width), part.radius, "arrangement/section");
                    at += width;
                }
            }
        }
        if (drawn.has_value())
        {
            const auto x1 = view.timeToX (drawn->getStart().inSeconds()), x2 = view.timeToX (drawn->getEnd().inSeconds());
            paintSelection (g, t, row.withX (x1).withWidth (x2 - x1), part.radius, "arrangement/section");
        }
    }

    // The Tempo row: a tick and a tag at every tempo and signature change.
    const auto ticks = t.partsOf ("arrangement/ruler").ruler.ticks;
    for (const auto& tag : tags())
    {
        if (! visible (tag.area))
            continue;
        g.setColour (t.roles.textFaint);
        if (ticks && ! tag.joined)
            g.fillRect (tag.area.getX(), tag.area.getY(), lw, tag.area.getHeight());
        g.setColour (dragged.has_value() && dragged->tempo == tag.tempo && dragged->index == tag.index ? t.roles.textPrimary : t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::small, tag.text, tag.area.withTrimmedLeft ((float) t.space.xs), juce::Justification::centredLeft);
        if (const auto chosen = selection.getTempoMark(); chosen && chosen->tempo == tag.tempo && std::abs (chosen->beat - beatOfTag (tag)) < 1.0e-6)
            paintSelection (g, t, tag.area.reduced (0.0f, (float) t.space.xxs), t.partsOf ("arrangement/tempo").clip.radius, "arrangement/tempo");
    }

    // The Markers row: a flag in the marker's colour (the accent by default) with its number and name.
    const auto& part = t.partsOf ("arrangement/marker").clip;
    for (const auto& flag : flags())
    {
        if (! visible (flag.area))
            continue;
        const auto index = paletteColour (*flag.marker);
        const auto colour = index.has_value() ? t.trackColour (*index) : t.roles.accent;
        paintGlow (g, flag.area, part.radius, colour, part.glow);
        g.setColour (colour.withAlpha (part.fill));
        g.fillRoundedRectangle (flag.area, part.radius);
        g.setColour (colour);
        {
            // The marker's spot, inside the flag's rounded corners.
            juce::Graphics::ScopedSaveState keep (g);
            clipToShape (g, flag.area, part.radius);
            g.fillRect (flag.area.getX(), flag.area.getY(), lw, flag.area.getHeight());
        }
        if (part.outline > 0.0f)
            g.drawRoundedRectangle (flag.area.reduced (part.outline / 2), part.radius, part.outline);
        g.setColour (nameOn (colour.withAlpha (part.fill)));
        ThemeText::draw (g, t, TextStyle::small, flag.text, flag.area.withTrimmedLeft ((float) t.space.xs), juce::Justification::centredLeft);
        if (flag.marker == selection.getTimelineItem())
            paintSelection (g, t, flag.area, part.radius, "arrangement/marker");
    }
}

void TimelineRuler::resized()
{
    field.setVisible (false);
}

juce::String TimelineRuler::keyFor (const juce::String& id) const
{
    const auto key = actions.shortcutOf != nullptr ? actions.shortcutOf (id) : juce::String();
    return key.isEmpty() ? juce::String() : key + " ";
}

//==============================================================================
void TimelineRuler::mouseMove (const juce::MouseEvent& e)
{
    const auto row = rowAt (e.getPosition());
    const auto [section, sectionPart] = sectionAt (e.getPosition());
    setMouseCursor (section != nullptr && (sectionPart == SectionPart::start || sectionPart == SectionPart::end) ? juce::MouseCursor::LeftRightResizeCursor
                    : markerAt (e.getPosition()) != nullptr || tagAt (e.getPosition()).has_value() ? juce::MouseCursor::PointingHandCursor
                                                                                                   : juce::MouseCursor::NormalCursor);
    if (row == RulerRow::tempo)
        setTooltip (tagAt (e.getPosition()).has_value()
                        ? "Drag to move (content stays on its bars). Double-click to edit. Right-click to delete."
                        : "Tempo and time-signature changes. Right-click to add one here.");
    else if (row == RulerRow::markers)
        setTooltip (markerAt (e.getPosition()) != nullptr
                        ? "Click to go there. Drag to move. Double-click to rename. Right-click for colour and delete."
                        : "Markers: " + keyFor ("marker.add") + "adds one at the playhead, " + keyFor ("marker.goTo1")
                              + "goes to marker 1, and so on. Right-click to add one here.");
    else if (row == RulerRow::sections)
        setTooltip (section != nullptr
                        ? "Drag to move it" + juce::String (view.movesMusic() ? " with its music" : " (the label only)")
                              + "; Alt-drag to copy. " + commandKey() + "- or Shift-click selects more. Drag an edge to resize. Double-click to loop it, or its name to rename."
                        : "Song sections: drag across bars to make one, or right-click to add one here.");
    else
        setTooltip ({});
}

void TimelineRuler::mouseDown (const juce::MouseEvent& e)
{
    dragged.reset();
    draggedItem = nullptr;
    dragBegun = false;
    sectionDrag = SectionDrag::none;
    drawn.reset();
    dropAt.reset();
    dropOnRelease = narrowOnRelease = copying = false;
    const auto row = rowAt (e.getPosition());
    if (e.mods.isPopupMenu())
    {
        if (row == RulerRow::tempo)
            return showTempoMenu (e);
        if (row == RulerRow::markers)
            return showMarkerMenu (e);
        if (row == RulerRow::sections)
            return showSectionMenu (e);
        juce::PopupMenu menu;
        showRowsMenu (menu);
        return styleMenu::show (menu);
    }
    if (row == RulerRow::tempo)
    {
        if (const auto tag = tagAt (e.getPosition()))
            selection.selectTempoMark ({ tag->tempo, beatOfTag (*tag) });
        else
            selection.selectTimelineItem (nullptr);
    }
    if (row == RulerRow::tempo && ! recording())
        if (const auto tag = tagAt (e.getPosition()); tag.has_value() && tag->index > 0)
        {
            dragged = tag;
            const auto start = tag->tempo ? edit.tempoSequence.getTempo (tag->index)->getStartTime()
                                          : edit.tempoSequence.getTimeSig (tag->index)->getPosition().getStart();
            dragOffset = view.xToTime ((float) e.x) - start.inSeconds();
        }
    if (row == RulerRow::markers)
    {
        auto* marker = markerAt (e.getPosition());
        selection.selectTimelineItem (marker);
        if (marker != nullptr)
        {
            draggedItem = marker;
            dragOffset = view.xToTime ((float) e.x) - marker->getPosition().getStart().inSeconds();
        }
    }
    if (row == RulerRow::sections)
    {
        const auto [section, part] = sectionAt (e.getPosition());
        const auto edge = part == SectionPart::start || part == SectionPart::end;
        if (section == nullptr || edge)
            selection.selectTimelineItem (section);
        else if (addsToSelection (e.mods))
        {
            if (selection.isSelected (*section))
                dropOnRelease = true;
            else
                selection.toggleSection (*section);
        }
        else if (selection.isSelected (*section))
            narrowOnRelease = true;
        else
            selection.selectTimelineItem (section);
        draggedItem = section;
        drawFrom = timeAt (e.x);
        sectionDrag = section == nullptr ? SectionDrag::draw
                    : part == SectionPart::start ? SectionDrag::start
                    : part == SectionPart::end ? SectionDrag::end
                    : recording() ? SectionDrag::none   // a move cuts and shifts the clips being recorded
                    : SectionDrag::move;
    }
}

void TimelineRuler::mouseDrag (const juce::MouseEvent& e)
{
    const bool anything = dragged.has_value() || draggedItem != nullptr || sectionDrag == SectionDrag::draw;
    if (! anything || e.getDistanceFromDragStart() < ThemeLookAndFeel::theme (*this).space.xs)
        return;
    const auto time = timeAt (e.x);

    // A move and a draw only show where they'll land; the song changes on release.
    if (sectionDrag == SectionDrag::move)
    {
        // A section edge within reach pulls the drop to it; else the nearest bar, never inside another section.
        auto* moved = dynamic_cast<te::ArrangerClip*> (draggedItem.get());
        if (moved == nullptr || moved->getParent() == nullptr)
            return;
        copying = copiesDrag (e.mods);
        setMouseCursor (copying ? juce::MouseCursor::CopyingCursor : juce::MouseCursor::DraggingHandCursor);
        dropAt = sectionDropAt (edit, movingSections(), time);
        const auto reach = (float) ThemeLookAndFeel::theme (*this).size.edgeGrab;
        for (auto* section : sections (edit))
            for (auto edge : { section->getPosition().getStart(), section->getPosition().getEnd() })
                if (std::abs (view.timeToX (edge.inSeconds()) - (float) e.x) <= reach)
                    dropAt = edge;
        return repaint();
    }
    if (sectionDrag == SectionDrag::draw)
    {
        // Whole bars: from the bar the drag began in through the bar the mouse is in.
        const auto from = std::min (drawFrom, time), to = std::max (drawFrom, time);
        auto last = edit.tempoSequence.toBarsAndBeats (to);
        last.beats = {};
        last.bars += 1;
        drawn = sectionRange (edit, { barStart (edit, from), edit.tempoSequence.toTime (last) });   // as it'll be: cut at the next one
        return repaint();
    }

    if (! dragBegun)
    {
        edit.getUndoManager().beginNewTransaction();
        dragBegun = true;
    }
    if (auto* section = dynamic_cast<te::ArrangerClip*> (draggedItem.get()))
    {
        if (section->getParent() != nullptr)   // not undone meanwhile
            resizeSection (*section, time, sectionDrag == SectionDrag::end);
    }
    else if (auto* marker = dynamic_cast<te::MarkerClip*> (draggedItem.get()))
    {
        if (marker->getParent() != nullptr)
            moveMarker (*marker, view.snapped (te::TimePosition::fromSeconds (std::max (0.0, time.inSeconds() - dragOffset))));
    }
    else if (dragged.has_value())
    {
        // By where it was grabbed, as a marker: a joined signature's text sits well right of its bar.
        const auto to = te::TimePosition::fromSeconds (std::max (0.0, time.inSeconds() - dragOffset));
        auto* change = dragged->tempo ? edit.tempoSequence.getTempo (dragged->index) : nullptr;
        auto* sig = dragged->tempo ? nullptr : edit.tempoSequence.getTimeSig (dragged->index);
        if (recording() || (change == nullptr && sig == nullptr))   // begun, or undone, meanwhile
            return dragged.reset();
        if (change != nullptr)
            moveTempoChange (*change, to);
        else
            moveSignatureChange (*sig, to);
        selection.selectTempoMark ({ dragged->tempo, beatOfTag (*dragged) });
    }
    repaint();
}

std::vector<te::ArrangerClip*> TimelineRuler::movingSections() const
{
    auto* pressed = dynamic_cast<te::ArrangerClip*> (draggedItem.get());
    if (pressed == nullptr || pressed->getParent() == nullptr)   // undone meanwhile
        return {};
    return selection.isSelected (*pressed) ? selection.getSections() : std::vector<te::ArrangerClip*> { pressed };
}

void TimelineRuler::mouseUp (const juce::MouseEvent& e)
{
    const auto clicked = e.getDistanceFromDragStart() < ThemeLookAndFeel::theme (*this).space.xs;
    if (auto* section = dynamic_cast<te::ArrangerClip*> (draggedItem.get()); section != nullptr && clicked && section->getParent() != nullptr)
    {
        if (dropOnRelease)
            selection.toggleSection (*section);
        else if (narrowOnRelease)
            selection.selectTimelineItem (section);
    }
    if (sectionDrag == SectionDrag::move && dropAt.has_value() && ! recording())
    {
        if (const auto moving = movingSections(); ! moving.empty())
        {
            edit.getUndoManager().beginNewTransaction();
            selection.selectSections (moveSections (edit, moving, *dropAt, copiesDrag (e.mods), view.movesMusic()));
        }
    }
    else if (sectionDrag == SectionDrag::draw && drawn.has_value())
    {
        addSectionAt ({}, *drawn);
    }
    else if (dynamic_cast<te::MarkerClip*> (draggedItem.get()) != nullptr && ! dragBegun && e.getNumberOfClicks() == 1 && onJump != nullptr)
    {
        onJump (draggedItem->getPosition().getStart());
    }
    dragged.reset();
    draggedItem = nullptr;
    sectionDrag = SectionDrag::none;
    drawn.reset();
    dropAt.reset();
    copying = false;
    setMouseCursor (juce::MouseCursor::NormalCursor);
    repaint();
}

void TimelineRuler::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto row = rowAt (e.getPosition());
    if (row == RulerRow::markers)
        if (auto* marker = markerAt (e.getPosition()))
            return rename (*marker);
    if (row == RulerRow::sections)
    {
        // On its name: rename it; anywhere else on it: loop it.
        if (const auto [section, part] = sectionAt (e.getPosition()); section != nullptr)
            return part == SectionPart::name ? rename (*section) : loopSections ({ section });
    }
    if (row != RulerRow::tempo)
        return;
    if (const auto tag = tagAt (e.getPosition()))
    {
        if (tag->tempo)
            editTempo (edit.tempoSequence.getTempo (tag->index)->getStartTime());
        else
            editSignature (edit.tempoSequence.getTimeSig (tag->index)->getPosition().getStart());
    }
}

//==============================================================================
bool TimelineRuler::addSectionAt (std::optional<te::TimePosition> time, std::optional<te::TimeRange> range)
{
    const auto [bars, numbered] = view.newSection();
    edit.getUndoManager().beginNewTransaction();
    auto* section = range ? addSection (edit, *range, numbered) : addSection (edit, *time, bars, numbered);
    if (section == nullptr)
        return false;
    selection.selectTimelineItem (section);
    if (numbered)
    {
        reveal (RulerRow::sections);
        rename (*section);
    }
    return true;
}

void TimelineRuler::reveal (RulerRow row)
{
    showRow (edit, row, true);
    if (auto* parent = getParentComponent())   // its row now, not at the next look at the song: a field opens in it
        parent->resized();
}

void TimelineRuler::setRowShown (RulerRow row, bool shown)
{
    showRow (edit, row, shown, true);
    if (! shown && (rowOf (selection.getTimelineItem()) == row || (row == RulerRow::tempo && selection.getTempoMark())))
        selection.selectTimelineItem (nullptr);   // nothing selected that can't be seen
}

void TimelineRuler::deleteChange (bool tempo, double beat)
{
    const auto at = edit.tempoSequence.toTime (te::BeatPosition::fromBeats (beat));
    if (recording() || beat < 1.0e-6)   // the first can't go
        return;
    edit.getUndoManager().beginNewTransaction();
    if (tempo)
        removeTempoChange (tempoChangeAt (edit, at));
    else
        removeSignatureChange (signatureChangeAt (edit, at));
}

void TimelineRuler::editChange (bool tempo, double beat)
{
    const auto at = edit.tempoSequence.toTime (te::BeatPosition::fromBeats (beat));
    tempo ? editTempo (at) : editSignature (at);
}

void TimelineRuler::addHere (juce::PopupMenu& menu, const juce::String& name, const char* action, std::function<void()> run)
{
    juce::PopupMenu::Item item (name);
    item.setAction (std::move (run));
    item.shortcutKeyDescription = actions.shortcutOf != nullptr ? actions.shortcutOf (action) : juce::String();   // what does it at the playhead
    menu.addItem (std::move (item));
}

void TimelineRuler::showRowsMenu (juce::PopupMenu& menu)
{
    menu.addSeparator();
    for (auto row : rulerRows)
        actions.addTo (menu, namesOf (row).toggle, &arrangement);
}

void TimelineRuler::addMarkerItem (juce::PopupMenu& menu, te::TimePosition time)
{
    addHere (menu, "Add marker here", "marker.add", [this, at = view.snapped (time)]
    {
        edit.getUndoManager().beginNewTransaction();
        selection.selectTimelineItem (addMarker (edit, at));
        reveal (RulerRow::markers);
    });
}

void TimelineRuler::addTempoItems (juce::PopupMenu& menu, te::TimePosition time)
{
    addHere (menu, "Add tempo change here", "tempo.addChange", [this, time] { addTempo (time); });
    addHere (menu, "Add time-signature change here", "tempo.addSignatureChange", [this, time] { addSignature (time); });
}

void TimelineRuler::addSectionItem (juce::PopupMenu& menu, te::TimePosition time)
{
    addHere (menu, "Add section here", "section.add", [this, time] { addSectionAt (time); });
}

void TimelineRuler::addRowItems (juce::PopupMenu& menu, te::TimePosition time)
{
    addSectionItem (menu, time);
    addMarkerItem (menu, time);
    if (! recording())
        addTempoItems (menu, time);
    showRowsMenu (menu);
}

void TimelineRuler::showTempoMenu (const juce::MouseEvent& e)
{
    juce::PopupMenu menu;
    const auto time = te::TimePosition::fromSeconds (std::max (0.0, view.xToTime ((float) e.x)));
    if (const auto tag = tagAt (e.getPosition()))
    {
        const auto index = tag->index;
        // Looked up again when picked: an undo while the menu was open may have removed it.
        const auto start = tag->tempo ? edit.tempoSequence.getTempo (index)->getStartTime()
                                      : edit.tempoSequence.getTimeSig (index)->getPosition().getStart();
        const auto isTempo = tag->tempo;
        selection.selectTempoMark ({ isTempo, beatOfTag (*tag) });
        const auto stillThere = [this, start, isTempo]
        {
            return isTempo ? tempoChangeAt (edit, start).getStartTime() == start
                           : signatureChangeAt (edit, start).getPosition().getStart() == start;
        };
        menu.addItem ("Edit...", [this, start, isTempo, stillThere]
        {
            if (stillThere())
                isTempo ? editTempo (start) : editSignature (start);
        });
        menu.addItem (isTempo ? "Delete tempo change" : "Delete time-signature change", index > 0, false, [this, start, isTempo, stillThere]
        {
            if (stillThere())
                deleteChange (isTempo, edit.tempoSequence.toBeats (start).inBeats());
        });
    }
    else
        addTempoItems (menu, time);
    showRowsMenu (menu);
    styleMenu::show (menu);
}

void TimelineRuler::showMarkerMenu (const juce::MouseEvent& e)
{
    juce::PopupMenu menu;
    if (te::MarkerClip::Ptr marker = markerAt (e.getPosition()))
    {
        selection.selectTimelineItem (marker.get());
        actions.addTo (menu, "timeline.rename", &arrangement);
        showColourMenu (*marker, menu);
        actions.addTo (menu, "edit.delete", &arrangement, "Delete marker");
    }
    else
        addMarkerItem (menu, timeAt (e.x));
    showRowsMenu (menu);
    styleMenu::show (menu);
}

void TimelineRuler::showSectionMenu (const juce::MouseEvent& e)
{
    juce::PopupMenu menu;
    if (te::ArrangerClip::Ptr section = sectionAt (e.getPosition()).first)
    {
        if (! selection.isSelected (*section))
            selection.selectTimelineItem (section.get());
        else   // still all of them, this one now the one Rename opens on
        {
            auto all = selection.getSections();
            std::stable_partition (all.begin(), all.end(), [&section] (auto* each) { return each != section.get(); });
            selection.selectSections (all);
        }
        std::vector<te::ArrangerClip::Ptr> chosen;   // names and colours go to every selected one
        for (auto* each : selection.getSections())
            chosen.emplace_back (each);
        juce::PopupMenu names;   // the list's names, then your own
        juce::StringArray listed;
        for (const auto& name : sectionNames)
            listed.addIfNotAlreadyThere (name);
        for (const auto& name : listed)
            names.addItem (name, true, section->getName() == name, [this, chosen, name]
            {
                edit.getUndoManager().beginNewTransaction();
                for (const auto& each : chosen)
                    each->setName (name);
            });
        names.addSeparator();
        actions.addTo (names, "timeline.rename", &arrangement, "Your own...");
        menu.addSubMenu ("Rename", names);
        showColourMenu (*section, menu);
        menu.addSeparator();
        actions.addTo (menu, "section.loop", &arrangement);
        actions.addTo (menu, "edit.duplicate", &arrangement);
        actions.addTo (menu, "edit.delete", &arrangement, chosen.size() > 1 ? "Delete sections (keeps the music)" : "Delete section (keeps the music)");
        actions.addTo (menu, "section.movesMusic", &arrangement);
    }
    else
        addSectionItem (menu, timeAt (e.x));
    showRowsMenu (menu);
    styleMenu::show (menu);
}

void TimelineRuler::showColourMenu (te::Clip& item, juce::PopupMenu& menu)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto current = paletteColour (item);
    std::vector<te::Clip::Ptr> targets { &item };   // a section's colour goes to every selected section
    if (dynamic_cast<te::ArrangerClip*> (&item) != nullptr)
        for (auto* section : selection.getSections())
            if (section != &item)
                targets.emplace_back (section);
    const auto paintAll = [this, targets] (std::optional<int> index)
    {
        edit.getUndoManager().beginNewTransaction();
        for (const auto& each : targets)
            setPaletteColour (*each, index);
    };
    juce::PopupMenu colours;
    colours.addItem ("Default", true, ! current.has_value(), [paintAll] { paintAll (std::nullopt); });
    for (int i = 0; i < (int) t.trackPalette.size(); ++i)
    {
        juce::PopupMenu::Item entry ("Colour " + juce::String (i + 1));
        entry.setColour (t.trackPalette[(size_t) i]).setTicked (current.has_value() && t.wrapTrackColour (*current) == i)
            .setAction ([paintAll, i] { paintAll (i); });
        colours.addItem (std::move (entry));
    }
    menu.addSubMenu ("Colour", colours);
}

void TimelineRuler::rename (te::Clip& item)
{
    const auto row = rowArea (rowOf (&item).value_or (RulerRow::sections));
    if (row.isEmpty())
        return;
    const auto x = juce::jmax (left(), (int) view.timeToX (item.getPosition().getStart().inSeconds()));
    openField (row.withX (x).withWidth (1), item.getName(), [this, ptr = te::Clip::Ptr (&item)] (const juce::String& text)
    {
        if (text.trim().isEmpty())   // keeps its name
            return;
        edit.getUndoManager().beginNewTransaction();
        ptr->setName (text.trim());
    }, nullptr, TextStyle::small, true);
}

void TimelineRuler::openField (juce::Rectangle<int> over, const juce::String& text, std::function<void (const juce::String&)> apply,
                               std::function<void()> cancel, TextStyle style, bool commitOnClickAway)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    onField = std::move (apply);
    onFieldCancel = std::move (cancel);
    fieldCommitsOnClickAway = commitOnClickAway;
    // As wide as a field, and always inside the row, even for something scrolled out of view.
    const auto width = std::max (over.getWidth(), t.size.field);
    field.setBounds (over.withWidth (width).withX (juce::jlimit (left(), std::max (left(), getWidth() - width), over.getX())));
    field.applyFontToAllText (t.font (style));
    field.setText (text, false);
    field.selectAll();
    field.setVisible (true);
    field.grabKeyboardFocus();
}

void TimelineRuler::undoAdd()
{
    // The add is the open undo step: taking it back leaves no empty step behind.
    edit.getUndoManager().undoCurrentTransactionOnly();
    applyTempoMap (edit);
}

void TimelineRuler::addTempo (te::TimePosition time)
{
    if (recording())
        return;
    edit.getUndoManager().beginNewTransaction();
    const auto before = edit.tempoSequence.getNumTempos();
    const auto start = addTempoChange (edit, time).getStartTime();
    reveal (RulerRow::tempo);
    editTempo (start, edit.tempoSequence.getNumTempos() > before);   // one already there is edited, never removed
}

void TimelineRuler::addSignature (te::TimePosition time)
{
    if (recording())
        return;
    edit.getUndoManager().beginNewTransaction();
    const auto before = edit.tempoSequence.getNumTimeSigs();
    const auto start = addSignatureChange (edit, time).getPosition().getStart();
    reveal (RulerRow::tempo);
    editSignature (start, edit.tempoSequence.getNumTimeSigs() > before);
}

void TimelineRuler::editTempo (te::TimePosition time, bool added)
{
    if (recording())
        return;
    // An added change and its value are one undo step; cancelling takes the change away again.
    const auto start = tempoChangeAt (edit, time).getStartTime();
    const auto cancel = [this, added]
    {
        if (added)
            undoAdd();
    };
    const auto row = rowArea (RulerRow::tempo);
    if (row.isEmpty())
        return cancel();
    const auto x = juce::jmax (left(), (int) view.timeToX (start.inSeconds()));
    openField (row.withX (x).withWidth (1), bpmText (tempoChangeAt (edit, start).getBpm()), [this, start, added, cancel] (const juce::String& text)
    {
        const auto typed = text.replaceCharacter (',', '.').retainCharacters ("0123456789.").getDoubleValue();
        if (typed <= 0.0)
            return cancel();
        if (! added)
            edit.getUndoManager().beginNewTransaction();
        setTempoAt (edit, start, std::round (juce::jlimit (20.0, 300.0, typed) * 100.0) / 100.0);   // the engine's range, two decimals
    }, cancel, TextStyle::readout, false);
}

void TimelineRuler::editSignature (te::TimePosition time, bool added)
{
    if (recording())
        return;
    const auto& change = signatureChangeAt (edit, time);
    const auto start = change.getPosition().getStart();
    const auto current = change.numerator.get(), bottom = change.denominator.get();
    juce::PopupMenu menu;
    // New changes are x/4 (timeline.md decision 5); an old song's x/8 keeps its bottom number, as the transport's field does.
    for (int n = 1; n <= 16; ++n)
        menu.addItem (n, juce::String (n) + "/" + juce::String (bottom), true, n == current);
    const auto tag = rowArea (RulerRow::tempo).withX (juce::jlimit (left(), getWidth() - 1, (int) view.timeToX (start.inSeconds()))).withWidth (1);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (tag)), [this, start, added, bottom, safe = SafePointer<TimelineRuler> (this)] (int n)
    {
        if (safe == nullptr)
            return;
        if (n == 0)   // dismissed
        {
            if (added)
                undoAdd();
            return;
        }
        if (! added)
            edit.getUndoManager().beginNewTransaction();
        setSignatureAt (edit, start, n, bottom);
    });
}
} // namespace wwd
