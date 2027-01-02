#include "ModulationRail.h"
#include "Panel.h"
#include "SongSlider.h"
#include "engine/Automation.h"
#include "engine/Mixer.h"
#include "engine/NoteDrives.h"
#include "theme/Elements.h"
#include "theme/Material.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
const juce::String closeMark (juce::CharPointer_UTF8 ("\xc3\x97"));

juce::Colour colourOf (const Theme& t, const ModSource& s) { return t.trackColour (s.colour()); }

//==============================================================================
/** An LFO's wave at a point of its cycle, 0..1 as Tracktion plays it; nothing for the two random ones. */
std::optional<float> waveAt (int wave, float phase)
{
    const auto stairs = [&] (int n) { return std::floor (phase * (float) n) / (float) (n - 1); };
    switch (wave)
    {
        case 0:  return (std::sin (phase * juce::MathConstants<float>::twoPi) + 1.0f) / 2.0f;
        case 1:  return phase < 0.5f ? 2.0f * phase : 2.0f - 2.0f * phase;
        case 2:  return phase;
        case 3:  return 1.0f - phase;
        case 4:  return phase < 0.5f ? 1.0f : 0.0f;
        case 5:  return stairs (4);
        case 6:  return 1.0f - stairs (4);
        case 7:  return stairs (8);
        case 8:  return 1.0f - stairs (8);
        default: return std::nullopt;
    }
}

/** One cycle of an LFO's wave with a dot where it is; for anything else, the level over the last few seconds. */
class LevelFace final : public DeviceFace
{
public:
    explicit LevelFace (const ModSource& s) : source (s) {}

private:
    ModSource source;
    std::array<float, 128> levels {};   // about four seconds at the face's 30 a second
    size_t next = 0;
    double ticks = 0.0;

    te::LFOModifier* waveLfo() const
    {
        auto* lfo = dynamic_cast<te::LFOModifier*> (source.modifier.get());
        return lfo != nullptr && waveAt (juce::roundToInt (lfo->waveParam->getCurrentValue()), 0.0f).has_value() ? lfo : nullptr;
    }

    double state() override
    {
        const auto now = source.level();
        if (auto* lfo = waveLfo())
            return (double) now + 10.0 * lfo->getCurrentPhase() + 100.0 * lfo->waveParam->getCurrentValue() + (source.goesBothWays() ? 1.0e4 : 0.0);
        const auto still = std::all_of (levels.begin(), levels.end(), [now] (float l) { return l == now; });
        levels[next] = now;
        next = (next + 1) % levels.size();
        return still ? ticks : ++ticks;   // a flat line needn't be drawn again
    }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto low = source.goesBothWays() ? -1.0f : 0.0f;
        a = a.reduced (0.0f, (float) t.space.xs);   // the wave's ends and the dot stay whole
        const auto y = [&] (float level) { return a.getBottom() - a.getHeight() * (juce::jlimit (low, 1.0f, level) - low) / (1.0f - low); };
        g.setColour (faint);
        g.fillRect (a.getX(), y (0.0f) - (float) t.line, a.getWidth(), (float) t.line);
        auto* lfo = waveLfo();
        const auto waveLevel = [&] (float phase) { return low + (1.0f - low) * *waveAt (juce::roundToInt (lfo->waveParam->getCurrentValue()), phase); };
        ScreenLine line;
        for (size_t i = 0; i < levels.size(); ++i)
        {
            const auto along = (float) i / (float) levels.size();
            const juce::Point<float> p (a.getX() + a.getWidth() * (float) i / (float) (levels.size() - 1),
                                        y (lfo != nullptr ? waveLevel (along) : levels[(next + i) % levels.size()]));
            line.add (p);
        }
        g.setColour (ink);
        g.strokePath (line.get(), juce::PathStrokeType ((float) t.size.knobArc * 2.0f / 3.0f, juce::PathStrokeType::curved));
        if (lfo != nullptr)
        {
            const auto phase = lfo->getCurrentPhase();
            g.fillEllipse (juce::Rectangle<float> ((float) t.space.s, (float) t.space.s).withCentre ({ a.getX() + a.getWidth() * phase, y (waveLevel (phase)) }));
        }
    }
};

/** A bar per step: drag across them to draw the pattern; the one playing is lit. One undo step per drag. */
class StepsFace final : public DeviceFace
{
public:
    explicit StepsFace (te::StepModifier& m) : steps (&m) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }

private:
    juce::ReferenceCountedObjectPtr<te::StepModifier> steps;

    int count() const { return juce::jlimit (1, 64, juce::roundToInt (steps->numStepsParam->getCurrentValue())); }

    double state() override
    {
        double s = steps->getCurrentStep() + 1;
        for (int i = 0; i < count(); ++i)
            s = s * 1.618 + steps->getStep (i);
        return s + count();
    }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto width = a.getWidth() / (float) count();
        for (int i = 0; i < count(); ++i)
        {
            const auto cell = juce::Rectangle<float> (a.getX() + width * (float) i, a.getY(), width, a.getHeight()).withTrimmedRight ((float) t.line);
            g.setColour (faint.withMultipliedAlpha (0.5f));
            g.fillRect (cell);
            g.setColour (i == steps->getCurrentStep() ? ink : ink.withMultipliedAlpha (0.6f));
            g.fillRect (cell.withTop (cell.getBottom() - std::max ((float) t.line, cell.getHeight() * steps->getStep (i))));
        }
    }

    void draw (const juce::MouseEvent& e)
    {
        const auto a = screenArea();
        const auto step = juce::jlimit (0, count() - 1, (int) ((e.position.x - a.getX()) / a.getWidth() * (float) count()));
        steps->setStep (step, juce::jlimit (0.0f, 1.0f, (a.getBottom() - e.position.y) / a.getHeight()));
        repaint();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        steps->edit.getUndoManager().beginNewTransaction();
        draw (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) draw (e); }
};
} // namespace

juce::PopupMenu newSourceMenu (te::Track& track, std::function<void (const ModSource&)> made, bool forNotes)
{
    const auto addTypes = [&track, made, forNotes] (juce::PopupMenu& menu, te::Track& on)
    {
        for (const auto& type : sourceTypes())
        {
            if (! canHaveSource (on, type.kind) || (&on != &track && type.kind == SourceKind::follower))   // Main's hears the mix, and keeps to Main
                continue;
            juce::PopupMenu::Item item (type.name);
            item.shortcutKeyDescription = type.describe;
            if (forNotes && type.kind == SourceKind::follower)
            {
                item.isEnabled = false;
                item.shortcutKeyDescription = notForNotes;
            }
            item.action = [t = te::Track::Ptr (&track), owner = te::Track::Ptr (&on), kind = type.kind, made]
            {
                t->edit.getUndoManager().beginNewTransaction();
                const auto source = addSource (*owner, kind);
                setShownSource (*t, source.id());
                if (made != nullptr)
                    made (source);
            };
            menu.addItem (std::move (item));
        }
    };
    juce::PopupMenu menu;
    addTypes (menu, track);
    if (! track.isMasterTrack())
    {
        juce::PopupMenu wholeSong;
        addTypes (wholeSong, mainTrack (track.edit));
        menu.addSeparator();
        menu.addSubMenu ("For the whole song", wholeSong);
    }
    return menu;
}

//==============================================================================
class ModulationRail::Chip final : public juce::Component,
                                   public juce::SettableTooltipClient
{
public:
    Chip (ModulationRail& r, const ModSource& s) : source (s), rail (r)
    {
        tagElement (*this, "devices/source");
        setTooltip (juce::String ("Right-click and choose Map to..., then click a knob, to move it with this") + (s.reachesSong() ? ", on any track" : "")
                    + ". Click to show or hide its settings; right-click for more.");
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }

    const ModSource source;

    void refresh()
    {
        const auto now = source.level();
        auto* t = rail.track.get();
        const auto nowPicked = rail.picked == source.id();
        const bool nowShown = t != nullptr && shownSource (*t) == source;
        if (const auto text = source.name(); now != level || nowShown != shown || nowPicked != picked || text != name)
        {
            picked = nowPicked;
            level = now;
            shown = nowShown;
            name = text;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        PaintContext ctx { t, this };
        const auto colour = colourOf (t, source);
        if (picked || shown)
            ctx.outline = picked ? t.roles.accent : colour;
        const auto& m = t.material (MaterialRole::raised, "devices/source");
        const auto bounds = getLocalBounds().toFloat();
        paintMaterial (g, bounds, m, ctx);

        auto area = bounds.reduced ((float) t.space.s, (float) t.space.xs);
        // Its level along the bottom, from the middle for one that goes both ways.
        const auto bar = area.removeFromBottom ((float) t.size.knobArc);
        g.setColour (colour.withMultipliedAlpha (0.25f));
        g.fillRect (bar);
        const auto both = source.goesBothWays();
        const auto from = both ? bar.getCentreX() : bar.getX();
        const auto to = from + (both ? bar.getWidth() / 2.0f : bar.getWidth()) * juce::jlimit (-1.0f, 1.0f, level);
        g.setColour (colour);
        g.fillRect (bar.withX (std::min (from, to)).withWidth (std::abs (to - from)));
        g.setColour (textColour (t, m, t.roles.textPrimary));
        ThemeText::draw (g, t, TextStyle::small, name, area, juce::Justification::centredLeft);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        rail.onPick (source);
        if (e.mods.isPopupMenu())
            rail.onMenu (source);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || ! e.mouseWasDraggedSinceMouseDown())
            return;
        if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this); container != nullptr && ! container->isDragAndDropActive())
            container->startDragging (Knob::sourceDrag (source), this);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu() && ! e.mouseWasDraggedSinceMouseDown())
            if (auto* t = rail.track.get())
                setShownSource (*t, shownSource (*t) == source ? juce::String() : source.id());
    }

private:
    ModulationRail& rail;
    float level = 0.0f;
    bool shown = false, picked = false;
    juce::String name;
};

ModulationRail::ModulationRail()
{
    viewport.setViewedComponent (&list, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
    wholeSong.setText ("Whole song", juce::dontSendNotification);
    wholeSong.setTooltip ("These live on Main and can move things on every track");
    ThemeLookAndFeel::setTextStyle (wholeSong, TextStyle::small);
    list.addChildComponent (wholeSong);
    add.setWantsKeyboardFocus (false);
    add.setTooltip ("Add something that moves knobs for you: an LFO, a pattern, a macro...");
    add.onClick = [this]
    {
        if (track != nullptr)
            newSourceMenu (*track, onPick).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (add));
    };
    addAndMakeVisible (add);
    lookAndFeelChanged();
}

ModulationRail::~ModulationRail() = default;

bool ModulationRail::refresh (te::Track* newTrack)
{
    track = newTrack;
    const auto sources = track != nullptr ? sourcesFor (*track) : std::vector<ModSource>();
    const auto same = std::equal (chips.begin(), chips.end(), sources.begin(), sources.end(), [] (auto& c, auto& s) { return c->source == s; });
    if (! same)
    {
        chips.clear();
        for (const auto& source : sources)
            list.addAndMakeVisible (*chips.emplace_back (std::make_unique<Chip> (*this, source)));
        resized();
    }
    for (auto& chip : chips)
        chip->refresh();
    return ! same;
}

int ModulationRail::widthNeeded() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return t.size.field;
}

void ModulationRail::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds();
    // Alone it's just the button; otherwise it sits under the chips.
    const auto chipHeight = t.size.row + t.space.xs;
    const auto songs = std::find_if (chips.begin(), chips.end(), [this] (auto& c) { return c->source.track() != track.get(); });
    wholeSong.setVisible (songs != chips.end());
    const auto wanted = (int) chips.size() * (chipHeight + t.space.xs) + (wholeSong.isVisible() ? t.size.row : 0);
    viewport.setBounds (area.removeFromTop (std::min (wanted, std::max (0, area.getHeight() - t.size.row))));
    add.setBounds (area.removeFromTop (t.size.row));
    list.setSize (viewport.getWidth() - (wanted > viewport.getHeight() ? viewport.getScrollBarThickness() : 0), wanted);
    int y = 0;
    for (auto& chip : chips)
    {
        if (wholeSong.isVisible() && chip == *songs)
        {
            wholeSong.setBounds (0, y, list.getWidth(), t.size.row);
            y += t.size.row;
        }
        chip->setBounds (0, y, list.getWidth(), chipHeight);
        y += chipHeight + t.space.xs;
    }
}

void ModulationRail::lookAndFeelChanged()
{
    wholeSong.setColour (juce::Label::textColourId, ThemeLookAndFeel::theme (*this).roles.textMuted);
}

//==============================================================================
/** Something a source moves: a control, or a clip's note amount. `key` tells it from the others. */
struct SourceCard::Moves
{
    juce::String key, name;
    std::function<float()> amount;
    std::function<void (float)> set;
    std::function<void()> stop;
};

std::vector<SourceCard::Moves> SourceCard::allItMoves() const
{
    const juce::String dot (juce::CharPointer_UTF8 (" \xc2\xb7 "));
    std::vector<Moves> all;
    for (auto* p : targetsOf (source))
    {
        te::AutomatableParameter::Ptr param (p);
        auto* on = p->getTrack();
        all.push_back ({ juce::String::toHexString ((juce::pointer_sized_int) p), (on != nullptr && source.reachesSong() ? displayName (*on) + dot : juce::String()) + laneName (*p),
                         [param, s = source]
                         {
                             for (const auto& m : modulationsOf (*param))
                                 if (m.source == s)
                                     return m.amount();
                             return 0.0f;
                         },
                         [param, s = source] (float to)
                         {
                             for (const auto& m : modulationsOf (*param))
                                 if (m.source == s)
                                     setAmount (m, to);
                         },
                         [param, s = source] { stopModulating (s, *param); } });
    }
    for (const auto& driven : notesDrivenBy (source.edit(), source.id()))
        if (const auto amount = nameOf (driven); amount.isNotEmpty())
        {
            const auto change = [clip = driven.clip, layer = driven.layer, d = driven.drive] (std::optional<float> by) { setDrive (*clip, layer, d.source, d.amount, by); };
            all.push_back ({ driven.clip->itemID.toString() + "/" + juce::String (driven.layer) + "/" + driven.drive.amount, driven.clip->getName() + dot + amount,
                             [clip = driven.clip, layer = driven.layer, was = driven.drive]
                             {
                                 for (const auto& d : drivesOn (*clip, layer))
                                     if (d.source == was.source && d.amount == was.amount)
                                         return d.by;
                                 return 0.0f;
                             },
                             change, [change] { change (std::nullopt); } });
        }
    return all;
}

/** One thing the source moves: what, how much either way, and an x to let go. */
class SourceCard::Target final : public juce::Component
{
public:
    Target (const ModSource& s, Moves m) : source (s), moves (std::move (m))
    {
        name.setText (moves.name, juce::dontSendNotification);
        name.setMinimumHorizontalScale (1.0f);
        name.setInterceptsMouseClicks (false, false);
        ThemeLookAndFeel::setTextStyle (name, TextStyle::small);
        ThemeLookAndFeel::setTextStyle (value, TextStyle::readout);
        value.setJustificationType (juce::Justification::centredRight);
        value.setInterceptsMouseClicks (false, false);
        amount.setSliderStyle (juce::Slider::LinearHorizontal);
        amount.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        amount.setRange (-1.0, 1.0, 0.01);
        amount.getProperties().set ("arcOrigin", 0.5);
        amount.setDoubleClickReturnValue (true, (double) firstAmount);
        amount.setWantsKeyboardFocus (false);
        amount.setTooltip ("How far it moves this; left of the middle, the other way");
        amount.editOf = [this] { return &source.edit(); };
        amount.onDragStart = [this]
        {
            if (! amount.wheeling())
                source.edit().getUndoManager().beginNewTransaction();
        };
        amount.onValueChange = [this]
        {
            if (! amount.isMouseButtonDown() && ! amount.wheeling())
                source.edit().getUndoManager().beginNewTransaction();
            moves.set ((float) amount.getValue());
        };
        remove.setTooltip ("Stop moving this");
        remove.setWantsKeyboardFocus (false);
        remove.onClick = [this]
        {
            source.edit().getUndoManager().beginNewTransaction();
            moves.stop();   // the card drops this row on its next poll
        };
        for (auto* c : std::initializer_list<juce::Component*> { &name, &value, &amount, &remove })
            addAndMakeVisible (c);
        lookAndFeelChanged();
        refresh();
    }

    bool shows (const Moves& m) const { return m.key == moves.key && m.name == moves.name; }

    /** Double-click the number to type it. */
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! value.getBounds().contains (e.getPosition()))
            return;
        typed.open (*this, value.getBounds(), value.getText(), [this] (const juce::String& text)
        {
            if (const auto to = parseAmount (text))
                amount.setValue (*to, juce::sendNotificationSync);
        });
    }

    void refresh()
    {
        const auto by = moves.amount();
        if (! amount.isMouseButtonDown())
            amount.setValue (by, juce::dontSendNotification);
        value.setText (percentText (by), juce::dontSendNotification);
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds();
        remove.setBounds (area.removeFromRight (t.size.toggle).withSizeKeepingCentre (t.size.toggle, t.size.toggle));
        value.setBounds (area.removeFromRight (t.size.button * 3 / 4));
        amount.setBounds (area.removeFromRight (t.size.button * 4 / 3));
        name.setBounds (area);
    }

    void lookAndFeelChanged() override
    {
        const auto& r = ThemeLookAndFeel::theme (*this).roles;
        name.setColour (juce::Label::textColourId, r.textPrimary);
        value.setColour (juce::Label::textColourId, r.textMuted);
    }

private:
    ModSource source;
    const Moves moves;
    juce::Label name, value;
    SongSlider amount;
    juce::TextButton remove { closeMark };
    InlineName typed;
};

SourceCard::SourceCard (const ModSource& s) : source (s)
{
    tagElement (*this, "devices/card");
    ThemeLookAndFeel::setTextStyle (name, TextStyle::label);
    name.setInterceptsMouseClicks (false, false);
    hint.setInterceptsMouseClicks (false, false);
    hint.setJustificationType (juce::Justification::topLeft);
    remove.setTooltip ("Remove, and let go of everything it moves");
    remove.setWantsKeyboardFocus (false);
    remove.onClick = [this]
    {
        source.edit().getUndoManager().beginNewTransaction();
        removeSource (source);   // the panel drops this card on its next poll
    };
    if (auto* steps = dynamic_cast<te::StepModifier*> (source.modifier.get()))
        face = std::make_unique<StepsFace> (*steps);
    else
        face = std::make_unique<LevelFace> (source);
    viewport.setViewedComponent (&list, false);
    viewport.setScrollBarsShown (true, false);
    for (auto* c : std::initializer_list<juce::Component*> { &name, &remove, face.get(), &viewport, &hint })
        addAndMakeVisible (c);
    for (const auto& control : source.controls())
        addAndMakeVisible (*knobs.emplace_back (std::make_unique<Knob> (*control.param, control.name)));
    refresh();
    lookAndFeelChanged();
}

SourceCard::~SourceCard() = default;

std::vector<Knob*> SourceCard::getKnobs() const
{
    std::vector<Knob*> all;
    for (auto& knob : knobs)
        all.push_back (knob.get());
    return all;
}

bool SourceCard::refresh()
{
    const auto look = polls++ % 15 == 0;
    const auto now = look ? allItMoves() : std::vector<Moves>();
    const auto same = ! look || std::equal (targets.begin(), targets.end(), now.begin(), now.end(), [] (auto& row, auto& m) { return row->shows (m); });
    if (! same)
    {
        targets.clear();
        for (const auto& moves : now)
            list.addAndMakeVisible (*targets.emplace_back (std::make_unique<Target> (source, moves)));
    }
    if (const auto text = source.name(); text != name.getText())
    {
        name.setText (text, juce::dontSendNotification);
        hint.setText ("Moves nothing yet. Right-click " + text + ", choose Map to... and click a knob, a fader or an amount in the Notes panel's Properties. Or right-click a knob, a fader or a note amount and choose Modulate.", juce::dontSendNotification);
    }
    hint.setVisible (targets.empty());
    for (auto& row : targets)
        row->refresh();
    for (auto& knob : knobs)
        knob->refresh();
    if (! same)
        resized();
    return ! same;
}

int SourceCard::inset() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return containerInset (t, t.material (MaterialRole::card, "devices/card"));
}

int SourceCard::cellHeight() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return t.size.knob + 2 * (t.size.row - t.space.s);
}

int SourceCard::rowsIn (int height) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return std::max (1, (height - 2 * inset() - t.size.row - t.space.xs) / cellHeight());
}

int SourceCard::faceWidth() const      { return 3 * ThemeLookAndFeel::theme (*this).size.knobCell; }
int SourceCard::targetsWidth() const   { return ThemeLookAndFeel::theme (*this).size.portal; }

int SourceCard::widthNeeded (int height) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto rows = rowsIn (height);
    return 2 * inset() + faceWidth() + t.space.m + ((int) knobs.size() + rows - 1) / rows * t.size.knobCell + t.space.m + targetsWidth();
}

void SourceCard::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    PaintContext ctx { t, this };
    ctx.outline = colourOf (t, source);
    paintMaterial (g, getLocalBounds().toFloat(), t.material (MaterialRole::card, "devices/card"), ctx);
}

void SourceCard::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds().reduced (inset());
    auto header = area.removeFromTop (t.size.row);
    remove.setBounds (header.removeFromRight (t.size.toggle));
    name.setBounds (header);
    area.removeFromTop (t.space.xs);
    face->setBounds (area.removeFromLeft (faceWidth()));
    area.removeFromLeft (t.space.m);
    const auto rows = rowsIn (getHeight());
    for (int i = 0; i < (int) knobs.size(); ++i)
        knobs[(size_t) i]->setBounds (area.getX() + i / rows * t.size.knobCell, area.getY() + i % rows * cellHeight(), t.size.knobCell, cellHeight());
    const auto right = area.removeFromRight (targetsWidth());
    hint.setBounds (right);
    viewport.setBounds (right);
    const auto wanted = (int) targets.size() * t.size.row;
    list.setSize (right.getWidth() - (wanted > right.getHeight() ? viewport.getScrollBarThickness() : 0), wanted);
    for (int i = 0; i < (int) targets.size(); ++i)
        targets[(size_t) i]->setBounds (0, i * t.size.row, list.getWidth(), t.size.row);
}

void SourceCard::lookAndFeelChanged()
{
    const auto& r = ThemeLookAndFeel::theme (*this).roles;
    name.setColour (juce::Label::textColourId, r.textPrimary);
    hint.setColour (juce::Label::textColourId, r.textMuted);
    resized();
}
} // namespace wwd
