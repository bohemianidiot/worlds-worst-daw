#include "TimelineRuler.h"
#include "theme/Material.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
const char* labelOf (RulerRow row)
{
    switch (row)
    {
        case RulerRow::sections: return "Sections";
        case RulerRow::markers:  return "Markers";
        case RulerRow::tempo:    return "Tempo";
    }
    return "";
}

const char* toggleOf (RulerRow row)
{
    switch (row)
    {
        case RulerRow::sections: return "view.rulerSections";
        case RulerRow::markers:  return "view.rulerMarkers";
        case RulerRow::tempo:    return "view.rulerTempo";
    }
    return "";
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
    field.onEscapeKey = field.onFocusLost = [this]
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
    const auto add = [&] (bool isTempo, int index, te::TimePosition start, const juce::String& text, float after)
    {
        const auto x = std::max (view.timeToX (start.inSeconds()), after);
        const auto width = ThemeText::width (t, TextStyle::small, text) + 2.0f * pad;
        found.push_back ({ isTempo, index, { x, (float) row.getY(), width, (float) row.getHeight() }, text });
        return x + width;
    };

    // Tempos and signatures in time order; one at the same beat as a tempo sits just after its tag.
    for (int i = 0; i < tempo.getNumTempos(); ++i)
        add (true, i, tempo.getTempo (i)->getStartTime(), (i == 0 ? juce::String (juce::CharPointer_UTF8 ("\xe2\x99\xa9 ")) : juce::String())
                                                            + bpmText (tempo.getTempo (i)->getBpm()), 0.0f);
    for (int i = 0; i < tempo.getNumTimeSigs(); ++i)
    {
        auto* sig = tempo.getTimeSig (i);
        float after = 0.0f;
        for (const auto& tag : found)
            if (tag.tempo && std::abs (tempo.getTempo (tag.index)->getStartBeat().inBeats() - sig->getStartBeat().inBeats()) < 1.0e-6)
                after = tag.area.getRight();
        add (false, i, sig->getPosition().getStart(), sig->getStringTimeSig(), after);
    }
    return found;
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
const char* TimelineRuler::elementAt (juce::Point<int> p) const
{
    if (p.x < left())
        return "arrangement/header";
    return markerAt (p) != nullptr ? "arrangement/marker" : "arrangement/ruler";
}

void TimelineRuler::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto lw = (float) t.line;

    paintHeader (g, *this, t, getLocalBounds().withWidth (left()).toFloat(), "arrangement/header", Side::right);
    for (auto row : rulerRows)
    {
        const auto area = rowArea (row);
        if (area.isEmpty())
            continue;
        paintRuler (g, *this, t, area.toFloat(), "arrangement/ruler");
        paintDivider (g, *this, t, area.withX (0).withWidth (getWidth()).toFloat(), Side::bottom);
        g.setColour (t.roles.textFaint);
        ThemeText::draw (g, t, TextStyle::small, labelOf (row), area.withX (t.space.m).withWidth (left() - 2 * t.space.m).toFloat(),
                         juce::Justification::centredLeft);
    }

    // The Tempo row: a tick and a tag at every tempo and signature change.
    g.reduceClipRegion (getLocalBounds().withTrimmedLeft (left()));
    const auto ticks = t.partsOf ("arrangement/ruler").ruler.ticks;
    for (const auto& tag : tags())
    {
        if (tag.area.getRight() < (float) left() || tag.area.getX() > (float) getWidth())
            continue;
        g.setColour (t.roles.textFaint);
        if (ticks)
            g.fillRect (tag.area.getX(), tag.area.getY(), lw, tag.area.getHeight());
        g.setColour (dragged.has_value() && dragged->tempo == tag.tempo && dragged->index == tag.index ? t.roles.textPrimary : t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::small, tag.text, tag.area.withTrimmedLeft ((float) t.space.xs), juce::Justification::centredLeft);
    }

    // The Markers row: a flag in the marker's colour (the accent by default) with its number and name.
    const auto& part = t.partsOf ("arrangement/marker").clip;
    for (const auto& flag : flags())
    {
        if (flag.area.getRight() < (float) left() || flag.area.getX() > (float) getWidth())
            continue;
        const auto index = paletteColour (*flag.marker);
        const auto colour = index.has_value() ? t.trackColour (*index) : t.roles.accent;
        paintGlow (g, flag.area, part.radius, colour, part.glow);
        g.setColour (colour.withAlpha (part.fill));
        g.fillRoundedRectangle (flag.area, part.radius);
        g.setColour (colour);
        g.fillRect (flag.area.getX(), flag.area.getY(), lw, flag.area.getHeight());   // the marker's spot
        if (part.outline > 0.0f)
            g.drawRoundedRectangle (flag.area.reduced (part.outline / 2), part.radius, part.outline);
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::small, flag.text, flag.area.withTrimmedLeft ((float) t.space.xs), juce::Justification::centredLeft);
        if (flag.marker == selection.getTimelineItem())
            paintSelection (g, t, flag.area, part.radius, "arrangement/marker");
    }
}

void TimelineRuler::resized()
{
    field.setVisible (false);
}

//==============================================================================
void TimelineRuler::mouseMove (const juce::MouseEvent& e)
{
    const auto row = rowAt (e.getPosition());
    if (row == RulerRow::tempo)
        setTooltip (tagAt (e.getPosition()).has_value()
                        ? "Drag to move (content stays on its bars). Double-click to edit. Right-click to delete."
                        : "Tempo and time-signature changes. Right-click to add one here.");
    else if (row == RulerRow::markers)
        setTooltip (markerAt (e.getPosition()) != nullptr
                        ? "Click to go there. Drag to move. Double-click to rename. Right-click for colour and delete."
                        : "Markers: M adds one at the playhead, keys 1-9 go to them. Right-click to add one here.");
    else
        setTooltip ({});
}

void TimelineRuler::mouseDown (const juce::MouseEvent& e)
{
    dragged.reset();
    draggedItem = nullptr;
    dragBegun = false;
    const auto row = rowAt (e.getPosition());
    if (e.mods.isPopupMenu())
    {
        if (row == RulerRow::tempo)
            return showTempoMenu (e);
        if (row == RulerRow::markers)
            return showMarkerMenu (e);
        juce::PopupMenu menu;
        showRowsMenu (menu);
        return styleMenu::show (menu);
    }
    if (row == RulerRow::tempo)
        if (const auto tag = tagAt (e.getPosition()); tag.has_value() && tag->index > 0)
            dragged = tag;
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
}

void TimelineRuler::mouseDrag (const juce::MouseEvent& e)
{
    if ((! dragged.has_value() && draggedItem == nullptr) || e.getDistanceFromDragStart() < ThemeLookAndFeel::theme (*this).space.xs)
        return;
    if (! dragBegun)
    {
        edit.getUndoManager().beginNewTransaction();
        dragBegun = true;
    }
    const auto time = te::TimePosition::fromSeconds (std::max (0.0, view.xToTime ((float) e.x)));
    if (auto* marker = dynamic_cast<te::MarkerClip*> (draggedItem.get()))
        moveMarker (*marker, view.snapped (te::TimePosition::fromSeconds (std::max (0.0, time.inSeconds() - dragOffset))));
    else if (auto* change = dragged->tempo ? edit.tempoSequence.getTempo (dragged->index) : nullptr)   // null: undone meanwhile
        moveTempoChange (*change, time);
    else if (auto* sig = dragged->tempo ? nullptr : edit.tempoSequence.getTimeSig (dragged->index))
        moveSignatureChange (*sig, time);
    repaint();
}

void TimelineRuler::mouseUp (const juce::MouseEvent& e)
{
    if (draggedItem != nullptr && ! dragBegun && e.getNumberOfClicks() == 1 && onJump != nullptr)
        onJump (draggedItem->getPosition().getStart());
    dragged.reset();
    draggedItem = nullptr;
    repaint();
}

void TimelineRuler::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (rowAt (e.getPosition()) == RulerRow::markers)
        if (auto* marker = markerAt (e.getPosition()))
            return rename (*marker);
    if (rowAt (e.getPosition()) != RulerRow::tempo)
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
void TimelineRuler::showRowsMenu (juce::PopupMenu& menu)
{
    menu.addSeparator();
    for (auto row : rulerRows)
        actions.addTo (menu, toggleOf (row), &arrangement);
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
        menu.addItem ("Edit...", [this, start, isTempo] { isTempo ? editTempo (start) : editSignature (start); });
        menu.addItem (isTempo ? "Delete tempo change" : "Delete time-signature change", index > 0, false, [this, start, isTempo]
        {
            edit.getUndoManager().beginNewTransaction();
            if (isTempo)
                removeTempoChange (tempoChangeAt (edit, start));
            else
                removeSignatureChange (signatureChangeAt (edit, start));
        });
    }
    else
    {
        menu.addItem ("Add tempo change here", [this, time] { addTempo (time); });
        menu.addItem ("Add time-signature change here", [this, time] { addSignature (time); });
    }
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
        menu.addItem ("Delete marker", [this, marker]
        {
            edit.getUndoManager().beginNewTransaction();
            marker->removeFromParent();
        });
    }
    else
    {
        const auto time = view.snapped (te::TimePosition::fromSeconds (std::max (0.0, view.xToTime ((float) e.x))));
        menu.addItem ("Add marker here", [this, time]
        {
            edit.getUndoManager().beginNewTransaction();
            selection.selectTimelineItem (addMarker (edit, time));
        });
    }
    showRowsMenu (menu);
    styleMenu::show (menu);
}

void TimelineRuler::showColourMenu (te::Clip& item, juce::PopupMenu& menu)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto current = paletteColour (item);
    const te::Clip::Ptr ptr (&item);
    juce::PopupMenu colours;
    colours.addItem ("Default", true, ! current.has_value(), [this, ptr]
    {
        edit.getUndoManager().beginNewTransaction();
        setPaletteColour (*ptr, std::nullopt);
    });
    for (int i = 0; i < (int) t.trackPalette.size(); ++i)
    {
        juce::PopupMenu::Item entry ("Colour " + juce::String (i + 1));
        entry.setColour (t.trackPalette[(size_t) i]).setTicked (current.has_value() && t.wrapTrackColour (*current) == i)
            .setAction ([this, ptr, i]
            {
                edit.getUndoManager().beginNewTransaction();
                setPaletteColour (*ptr, i);
            });
        colours.addItem (std::move (entry));
    }
    menu.addSubMenu ("Colour", colours);
}

void TimelineRuler::rename (te::Clip& item)
{
    const auto row = rowArea (dynamic_cast<te::MarkerClip*> (&item) != nullptr ? RulerRow::markers : RulerRow::sections);
    if (row.isEmpty())
        return;
    const auto x = juce::jmax (left(), (int) view.timeToX (item.getPosition().getStart().inSeconds()));
    openField (row.withX (x).withWidth (1), item.getName(), [this, ptr = te::Clip::Ptr (&item)] (const juce::String& text)
    {
        edit.getUndoManager().beginNewTransaction();
        ptr->setName (text.trim());
    });
}

void TimelineRuler::openField (juce::Rectangle<int> over, const juce::String& text, std::function<void (const juce::String&)> apply,
                               std::function<void()> cancel)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    onField = std::move (apply);
    onFieldCancel = std::move (cancel);
    field.setBounds (over.withWidth (std::max (over.getWidth(), 6 * t.size.rulerRow)));
    field.setText (text, false);
    field.selectAll();
    field.setVisible (true);
    field.grabKeyboardFocus();
}

void TimelineRuler::addTempo (te::TimePosition time)
{
    edit.getUndoManager().beginNewTransaction();
    const auto before = edit.tempoSequence.getNumTempos();
    const auto start = addTempoChange (edit, time).getStartTime();
    editTempo (start, edit.tempoSequence.getNumTempos() > before);   // one already there is edited, never removed
}

void TimelineRuler::addSignature (te::TimePosition time)
{
    edit.getUndoManager().beginNewTransaction();
    const auto before = edit.tempoSequence.getNumTimeSigs();
    const auto start = addSignatureChange (edit, time).getPosition().getStart();
    editSignature (start, edit.tempoSequence.getNumTimeSigs() > before);
}

void TimelineRuler::editTempo (te::TimePosition time, bool added)
{
    // An added change and its value are one undo step; cancelling takes the change away again.
    const auto start = tempoChangeAt (edit, time).getStartTime();
    const auto cancel = [this, start, added]
    {
        if (auto& change = tempoChangeAt (edit, start); added && change.getStartTime() == start)
            removeTempoChange (change);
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
    }, cancel);
}

void TimelineRuler::editSignature (te::TimePosition time, bool added)
{
    const auto& change = signatureChangeAt (edit, time);
    const auto start = change.getPosition().getStart();
    const auto current = change.denominator.get() == 4 ? change.numerator.get() : 0;
    juce::PopupMenu menu;
    for (int n = 1; n <= 16; ++n)   // x/4 only (timeline.md decision 5)
        menu.addItem (n, juce::String (n) + "/4", true, n == current);
    menu.showMenuAsync (juce::PopupMenu::Options(), [this, start, added, safe = SafePointer<TimelineRuler> (this)] (int n)
    {
        if (safe == nullptr)
            return;
        if (n == 0)   // dismissed
        {
            if (auto& c = signatureChangeAt (edit, start); added && c.getPosition().getStart() == start)
                removeSignatureChange (c);
            return;
        }
        if (! added)
            edit.getUndoManager().beginNewTransaction();
        setSignatureAt (edit, start, n, 4);
    });
}
} // namespace wwd
