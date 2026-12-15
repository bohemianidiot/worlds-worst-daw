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
        field.setVisible (false);
        if (onField != nullptr)
            onField (text);
    };
    field.onEscapeKey = field.onFocusLost = [this] { field.setVisible (false); };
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

std::optional<RulerRow> TimelineRuler::rowAt (int y) const
{
    for (auto row : rulerRows)
        if (const auto area = rowArea (row); ! area.isEmpty() && y >= area.getY() && y < area.getBottom())
            return row;
    return std::nullopt;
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

//==============================================================================
const char* TimelineRuler::elementAt (juce::Point<int> p) const
{
    return p.x >= left() ? "arrangement/ruler" : "arrangement/header";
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
    for (const auto& tag : tags())
    {
        if (tag.area.getRight() < (float) left() || tag.area.getX() > (float) getWidth())
            continue;
        g.setColour (t.roles.textFaint);
        g.fillRect (tag.area.getX(), tag.area.getY(), lw, tag.area.getHeight());
        g.setColour (dragged.has_value() && dragged->tempo == tag.tempo && dragged->index == tag.index ? t.roles.textPrimary : t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::small, tag.text, tag.area.withTrimmedLeft ((float) t.space.xs), juce::Justification::centredLeft);
    }
}

void TimelineRuler::resized()
{
    field.setVisible (false);
}

//==============================================================================
void TimelineRuler::mouseMove (const juce::MouseEvent& e)
{
    const auto row = rowAt (e.y);
    if (row == RulerRow::tempo)
        setTooltip (tagAt (e.getPosition()).has_value()
                        ? "Drag to move (content stays on its bars). Double-click to edit. Right-click to delete."
                        : "Tempo and time-signature changes. Right-click to add one here.");
    else
        setTooltip ({});
}

void TimelineRuler::mouseDown (const juce::MouseEvent& e)
{
    dragged.reset();
    dragBegun = false;
    const auto row = rowAt (e.y);
    if (e.mods.isPopupMenu())
    {
        if (row == RulerRow::tempo)
            return showTempoMenu (e);
        juce::PopupMenu menu;
        showRowsMenu (menu);
        return styleMenu::show (menu);
    }
    if (row == RulerRow::tempo)
        if (const auto tag = tagAt (e.getPosition()); tag.has_value() && tag->index > 0)
            dragged = tag;
}

void TimelineRuler::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragged.has_value() || e.getDistanceFromDragStart() < 3)
        return;
    if (! dragBegun)
    {
        edit.getUndoManager().beginNewTransaction();
        dragBegun = true;
    }
    const auto time = te::TimePosition::fromSeconds (std::max (0.0, view.xToTime ((float) e.x)));
    if (dragged->tempo)
        moveTempoChange (*edit.tempoSequence.getTempo (dragged->index), time);
    else
        moveSignatureChange (*edit.tempoSequence.getTimeSig (dragged->index), time);
    repaint();
}

void TimelineRuler::mouseUp (const juce::MouseEvent&)
{
    dragged.reset();
    repaint();
}

void TimelineRuler::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (rowAt (e.y) != RulerRow::tempo)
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
        menu.addItem ("Edit...", [this, tag]
        {
            if (tag->tempo)
                editTempo (edit.tempoSequence.getTempo (tag->index)->getStartTime());
            else
                editSignature (edit.tempoSequence.getTimeSig (tag->index)->getPosition().getStart());
        });
        menu.addItem (tag->tempo ? "Delete tempo change" : "Delete time-signature change", index > 0, false, [this, tag]
        {
            edit.getUndoManager().beginNewTransaction();
            if (tag->tempo)
                removeTempoChange (*edit.tempoSequence.getTempo (tag->index));
            else
                removeSignatureChange (*edit.tempoSequence.getTimeSig (tag->index));
        });
    }
    else
    {
        menu.addItem ("Add tempo change here", [this, time]
        {
            edit.getUndoManager().beginNewTransaction();
            editTempo (addTempoChange (edit, time).getStartTime());
        });
        menu.addItem ("Add time-signature change here", [this, time]
        {
            edit.getUndoManager().beginNewTransaction();
            editSignature (addSignatureChange (edit, time).getPosition().getStart());
        });
    }
    showRowsMenu (menu);
    styleMenu::show (menu);
}

void TimelineRuler::openField (juce::Rectangle<int> over, const juce::String& text, std::function<void (const juce::String&)> apply)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    onField = std::move (apply);
    field.setBounds (over.withWidth (std::max (over.getWidth(), 6 * t.size.rulerRow)));
    field.setText (text, false);
    field.selectAll();
    field.setVisible (true);
    field.grabKeyboardFocus();
}

void TimelineRuler::editTempo (te::TimePosition time)
{
    const auto row = rowArea (RulerRow::tempo);
    if (row.isEmpty())
        return;
    auto& change = tempoChangeAt (edit, time);
    const auto start = change.getStartTime();
    const auto x = juce::jmax (left(), (int) view.timeToX (start.inSeconds()));
    openField (row.withX (x).withWidth (1), bpmText (change.getBpm()), [this, start] (const juce::String& text)
    {
        const auto bpm = text.retainCharacters ("0123456789.").getDoubleValue();
        if (bpm < 20.0 || bpm > 300.0)   // the engine's range
            return;
        edit.getUndoManager().beginNewTransaction();
        setTempoAt (edit, start, bpm);
    });
}

void TimelineRuler::editSignature (te::TimePosition time)
{
    const auto start = signatureChangeAt (edit, time).getPosition().getStart();
    const auto current = signatureChangeAt (edit, time).numerator.get();
    juce::PopupMenu menu;
    for (int n = 1; n <= 16; ++n)   // x/4 only (timeline.md decision 5)
        menu.addItem (juce::String (n) + "/4", true, n == current, [this, start, n]
        {
            edit.getUndoManager().beginNewTransaction();
            setSignatureAt (edit, start, n);
        });
    styleMenu::show (menu);
}
} // namespace wwd
