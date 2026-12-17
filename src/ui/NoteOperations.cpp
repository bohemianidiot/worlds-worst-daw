#include "NoteOperations.h"
#include "engine/Groove.h"
#include "theme/Elements.h"
#include "theme/Material.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
const juce::String plusMinus = juce::String::fromUTF8 ("\xc2\xb1");

juce::String signedText (double v) { return (v > 0.0 ? "+" : "") + juce::String (juce::roundToInt (v)); }
juce::String percent (double v)    { return juce::String (juce::roundToInt (v)) + "%"; }

/** "Gap 1/64", "Overlap 3/128", "None": 1/128ths reduced. */
juce::String gapText (double v)
{
    auto n = std::abs (juce::roundToInt (v)), d = 128;
    if (n == 0)
        return "None";
    while (n % 2 == 0 && d > 1)
        n /= 2, d /= 2;
    return juce::String (v < 0.0 ? "Gap " : "Overlap ") + juce::String (n) + "/" + juce::String (d);
}

} // namespace

class NoteOperations::Body final : public juce::Component
{
public:
    explicit Body (NoteOperations& o) : owner (o) { setInterceptsMouseClicks (false, true); }
    void paint (juce::Graphics& g) override { owner.paintLabels (g); }

private:
    NoteOperations& owner;
};

/** A section's header: a full-width button with a chevron that points right when folded and down when open. */
class NoteOperations::Header final : public juce::TextButton
{
public:
    using TextButton::TextButton;
    bool openNow = false;

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        TextButton::paintButton (g, highlighted, down);
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto a = (float) t.space.xs;
        const auto c = juce::Point<float> ((float) getWidth() - (float) t.space.m - a, (float) getHeight() / 2.0f);
        juce::Path chevron;
        if (openNow)
        {
            chevron.startNewSubPath (c.x - a, c.y - a / 2);
            chevron.lineTo (c.x, c.y + a / 2);
            chevron.lineTo (c.x + a, c.y - a / 2);
        }
        else
        {
            chevron.startNewSubPath (c.x - a / 2, c.y - a);
            chevron.lineTo (c.x + a / 2, c.y);
            chevron.lineTo (c.x - a / 2, c.y + a);
        }
        g.setColour (t.roles.textFaint);
        g.strokePath (chevron, juce::PathStrokeType ((float) t.line * 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
};

NoteOperations::NoteOperations (te::Edit& e, Actions& a, ActionScope& s, Host h)
    : edit (e), actions (a), scope (s), host (std::move (h)), templateButton (host.clip, a, s), body (std::make_unique<Body> (*this))
{
    tagElement (*this, "arrangement/notes/operations");
    addAndMakeVisible (*body);
    const auto toGrid = [this] (std::vector<Note> some, double amount, bool ends)
    {
        if (amount <= 0.0)
            return some;
        return ends ? quantizedEnds (some, edit.tempoSequence, host.gridStep(), host.songOffset(), amount)
                    : quantized (some, edit.tempoSequence, host.gridStep(), host.songOffset(), amount);
    };
    // Ranges and neutral values (midi-tools.md 9.7; DRAFT). Neutral is "no change".
    parts = {
        { "Groove",
          { { "Amount", 0.0, 100.0, 0.1, 0.0, percent },   // fine steps: a drag on the Groove button sets any amount
            { "Velocity", -100.0, 100.0, 0.1, 0.0, percent },
            { "Random", 0.0, 10.0, 0.5, 0.0, [] (double v) { return v <= 0.0 ? juce::String ("Off") : plusMinus + juce::String (v, 1) + "%"; } } },
          nullptr, {} },
        { "Quantize",
          { { "Starts", 0.0, 100.0, 1.0, 0.0, percent }, { "Ends", 0.0, 100.0, 1.0, 0.0, percent } },
          [toGrid] (const std::vector<Note>& some, const std::vector<double>& v) { return toGrid (toGrid (some, v[0] / 100.0, false), v[1] / 100.0, true); },
          {} },
        { "Humanize",
          { { "Timing", 0.0, 200.0, 1.0, 0.0, [] (double v) { return plusMinus + juce::String (juce::roundToInt (v)) + "% of a 1/16"; } },
            { "Velocity", 0.0, 64.0, 1.0, 0.0, [] (double v) { return plusMinus + juce::String (juce::roundToInt (v)); } } },
          [this] (const std::vector<Note>& some, const std::vector<double>& v) { return humanized (some, v[0] / 100.0, juce::roundToInt (v[1]), seed); },
          {} },
        { "Velocity",
          { { "Add", -127.0, 127.0, 1.0, 0.0, signedText }, { "Uniformity", -100.0, 100.0, 1.0, 0.0, percent } },
          [] (const std::vector<Note>& some, const std::vector<double>& v) { return velocityScaled (some, juce::roundToInt (v[0]), juce::roundToInt (v[1])); },
          {} },
        { "Length",
          { { "Legato", 0.0, 100.0, 1.0, 0.0, percent }, { "Gap or overlap", -8.0, 8.0, 1.0, 0.0, gapText } },
          [] (const std::vector<Note>& some, const std::vector<double>& v)
          {
              if (v[0] <= 0.0 && v[1] == 0.0)
                  return some;
              return legato (some, v[1] / 128.0 * 4.0, v[0] > 0.0 ? v[0] / 100.0 : 1.0);   // the gap alone: fully legato with it
          },
          { "notes.fixedLength", "notes.removeOverlaps" } },
    };

    for (int i = 0; i < (int) parts.size(); ++i)
    {
        auto* header = headers.add (new Header (parts[(size_t) i].name));
        header->setWantsKeyboardFocus (false);
        header->setClickingTogglesState (false);
        header->onClick = [this, i] { if (expanded && shown == (Section) i) close(); else open ((Section) i); };   // the open one folds
        body->addAndMakeVisible (header);
    }
    for (auto* b : { &apply, &discardButton })
    {
        b->setWantsKeyboardFocus (false);
        addAndMakeVisible (b);
    }
    apply.onClick = [this]
    {
        if (shown == Section::groove)
            actions.run ("notes.commitGroove", &scope);
        else
            applyNow();
    };
    discardButton.onClick = [this]
    {
        if (shown == Section::groove)
            actions.run ("notes.extractGroove", &scope);
        else
            discard();
    };
    templateButton.listsAmounts = false;
    templateButton.dropDown = true;
    body->addChildComponent (templateButton);
    build();
}

NoteOperations::~NoteOperations() = default;

void NoteOperations::open (Section s)
{
    leave();
    shown = s;
    expanded = true;
    revealOpen = true;   // the open section's header at the top, as far as the panel allows
    build();
}

void NoteOperations::close()
{
    leave();
    expanded = false;
    build();
}

void NoteOperations::setAmount (int index, double value)
{
    if (auto* s = sliders[index])
        s->setValue (value, juce::sendNotificationSync);
}

double NoteOperations::amount (int index) const
{
    auto* s = sliders[index];
    return s != nullptr ? s->getValue() : 0.0;
}

std::vector<double> NoteOperations::values() const
{
    std::vector<double> v;
    for (auto* s : sliders)
        v.push_back (s->getValue());
    return v;
}

void NoteOperations::build()
{
    sliders.clear();
    extras.clear();
    for (int i = 0; i < headers.size(); ++i)
    {
        headers[i]->setToggleState (expanded && i == (int) shown, juce::dontSendNotification);
        headers[i]->openNow = expanded && i == (int) shown;
        headers[i]->repaint();
    }
    for (const auto& a : part().amounts)
    {
        if (! expanded)
            break;
        auto* s = sliders.add (new juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox));
        s->setRange (a.min, a.max, a.step);
        s->setValue (a.neutral, juce::dontSendNotification);
        s->setDoubleClickReturnValue (true, a.neutral);
        s->setWantsKeyboardFocus (false);
        s->setScrollWheelEnabled (false);   // the wheel scrolls the panel
        s->onDragStart = [this] { if (shown == Section::groove) edit.getUndoManager().beginNewTransaction(); };
        s->onValueChange = [this] { moved(); repaint(); };
        body->addAndMakeVisible (s);
    }
    for (const auto* id : part().buttons)
    {
        if (! expanded)
            break;
        auto* b = extras.add (new juce::TextButton (findAction (id)->name.trimCharactersAtEnd (".")));
        b->setWantsKeyboardFocus (false);
        b->setTooltip (findAction (id)->description);
        b->onClick = [this, id] { leave(); actions.run (id, &scope); };
        body->addAndMakeVisible (b);
    }
    const auto groove = shown == Section::groove;
    templateButton.setVisible (groove && expanded);
    apply.setVisible (expanded);
    discardButton.setVisible (expanded);
    apply.setButtonText (groove ? "Commit" : "Apply");
    discardButton.setButtonText (groove ? "From this clip" : "Discard");
    apply.setTooltip (groove ? findAction ("notes.commitGroove")->description : juce::String ("Keep the change as one undo step (Enter)"));
    discardButton.setTooltip (groove ? findAction ("notes.extractGroove")->description : juce::String ("Put the notes back (Esc)"));
    refresh ({});
    resized();
    repaint();
}

void NoteOperations::moved()
{
    if (shown == Section::groove)
    {
        auto* clip = host.clip();
        if (clip == nullptr || grooveOf (*clip).isOff())
            return;
        auto g = grooveOf (*clip);
        const auto v = values();
        g.amount = (float) v[0];
        g.velocity = (float) v[1];
        g.random = (float) v[2];
        if (! (g == grooveOf (*clip)))
            wwd::setGroove (*clip, g);
        templateButton.refresh();
        return;
    }
    if (! previewing)
    {
        base = host.targets();
        if (base.empty())
            return;
        previewing = true;
        seed = juce::Random::getSystemRandom().nextInt64();   // each preview rolls fresh randomness
    }
    host.preview (base, part().op (base, values()));
    apply.setEnabled (true);
    discardButton.setEnabled (true);
}

void NoteOperations::applyNow()
{
    if (! previewing)
        return;
    const auto result = part().op (base, values());
    previewing = false;   // before keep: its undo step settles nothing
    host.keep (result);
    neutral();
}

void NoteOperations::leave()
{
    if (previewing && shown != Section::groove)   // leaving is "never mind" (9.9 b2); Enter or Apply keeps it
        discard();
}

void NoteOperations::discard()
{
    if (! previewing)
        return;
    previewing = false;
    host.clearPreview();
    neutral();
}

void NoteOperations::neutral()
{
    base.clear();
    for (int i = 0; i < sliders.size(); ++i)
        sliders[i]->setValue (part().amounts[(size_t) i].neutral, juce::dontSendNotification);
    apply.setEnabled (false);
    discardButton.setEnabled (false);
    repaint();
}

void NoteOperations::refresh (const std::vector<Note>& notesNow)
{
    if (shown == Section::groove)
    {
        auto* clip = host.clip();
        const auto g = clip != nullptr ? grooveOf (*clip) : GrooveSettings();
        templateButton.refresh();
        if (! sliders.isEmpty())
        {
            sliders[0]->setValue (g.amount, juce::dontSendNotification);
            sliders[1]->setValue (g.velocity, juce::dontSendNotification);
            sliders[2]->setValue (g.random, juce::dontSendNotification);
        }
        for (auto* s : sliders)
            s->setEnabled (! g.isOff());
        apply.setEnabled (! g.isOff());
        discardButton.setEnabled (clip != nullptr && clip->getSequence().getNumNotes() > 0);
        repaint();
        return;
    }
    // A preview's notes changed from outside (a recording, an undo, another clip): it's dropped.
    const auto unchanged = std::all_of (base.begin(), base.end(), [&] (const Note& b)
    {
        return std::find (notesNow.begin(), notesNow.end(), b) != notesNow.end();
    });
    if (previewing && ! unchanged)
    {
        previewing = false;
        host.clearPreview();
    }
    if (! previewing)
        neutral();
}

juce::Rectangle<int> NoteOperations::labelOf (const juce::Slider& s) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return s.getBounds().withHeight (t.size.ruler).translated (0, -t.size.ruler);
}

void NoteOperations::resized()
{
    // Apply and Discard (Commit and From this clip in Groove) at the bottom, always in reach; the sections above them.
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds().reduced (t.space.s);
    auto buttons = expanded ? area.removeFromBottom (t.size.ruler + t.space.xs) : juce::Rectangle<int>();
    apply.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2).withTrimmedRight (t.space.xxs));
    discardButton.setBounds (buttons.withTrimmedLeft (t.space.xxs));
    if (expanded)
        area.removeFromBottom (t.space.xs);
    body->setBounds (area);
    const auto tall = layOut();
    // A section just opened, or the panel changed height: the open section in view, its header first.
    if (std::exchange (revealOpen, false) || std::exchange (shownHeight, area.getHeight()) != area.getHeight())
        scroll = juce::jlimit (std::min (openTop, openEnd - area.getHeight()), openTop, scroll);
    scroll = juce::jlimit (0, std::max (0, tall - area.getHeight()), scroll);
    layOut();
}

int NoteOperations::layOut()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = body->getLocalBounds().withHeight (100000).translated (0, -scroll);
    const auto top = area.getY();
    const auto row = t.size.ruler + t.space.xs;
    for (int i = 0; i < headers.size(); ++i)
    {
        headers[i]->setBounds (area.removeFromTop (row));
        area.removeFromTop (t.space.xxs);
        if (i != (int) shown || ! expanded)
            continue;
        openTop = headers[i]->getY() + scroll;
        area.removeFromTop (t.space.xs);
        if (templateButton.isVisible())
            templateButton.setBounds (area.removeFromTop (row).reduced (0, t.space.xxs));
        for (auto* s : sliders)
        {
            area.removeFromTop (t.size.ruler);   // its name and value, painted
            s->setBounds (area.removeFromTop (row));
        }
        area.removeFromTop (t.space.xs);
        for (auto* b : extras)
            b->setBounds (area.removeFromTop (row).reduced (0, t.space.xxs));
        openEnd = area.getY() + scroll;
        area.removeFromTop (t.space.s);
    }
    body->repaint();
    return area.getY() - top;
}

void NoteOperations::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    scroll -= juce::roundToInt (wheel.deltaY * 10.0f * (float) ThemeLookAndFeel::theme (*this).size.ruler);
    resized();
}

void NoteOperations::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    paintMaterial (g, getLocalBounds().toFloat(), t.material (MaterialRole::card, "arrangement/notes/operations"), { t, this });
}

void NoteOperations::paintLabels (juce::Graphics& g) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    for (int i = 0; i < sliders.size(); ++i)
    {
        const auto& a = part().amounts[(size_t) i];
        const auto label = labelOf (*sliders[i]).toFloat();
        g.setColour (sliders[i]->isEnabled() ? t.roles.textPrimary : t.roles.textDisabled);
        ThemeText::draw (g, t, TextStyle::small, a.name, label, juce::Justification::centredLeft);
        g.setColour (t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::small, a.text (sliders[i]->getValue()), label, juce::Justification::centredRight);
    }
}
} // namespace wwd
