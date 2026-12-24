#include "KeysPage.h"
#include "StyleMenu.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
const char* const hint = "Click a cell, then press a key or move a control on your MIDI keyboard. Right-click for more.";

/** The keys' and MIDI columns, from the right. */
struct Columns
{
    Columns (juce::Rectangle<int> area, const Theme& t)
    {
        midi = area.removeFromRight (t.size.button * 2);
        area.removeFromRight (t.space.s);
        keys = area.removeFromRight (t.size.button * 2);
        area.removeFromRight (t.space.m);
        name = area;
    }
    juce::Rectangle<int> name, keys, midi;
};
} // namespace

/** One action or control: its name, and a button for its keys and for its MIDI source. */
class KeysPage::RowComponent final : public juce::Component,
                                     public juce::SettableTooltipClient
{
public:
    explicit RowComponent (KeysPage& p) : page (p)
    {
        for (auto* b : { &keys, &midi })
        {
            b->setWantsKeyboardFocus (false);
            b->addMouseListener (this, false);
            addAndMakeVisible (b);
        }
        midi.setTooltip ("Click, then press a button or move a knob on your MIDI keyboard. Right-click to take it off.");
        keys.setTooltip ("Click, then press the key you want. Right-click for a second key, or its default back.");
        keys.onClick = [this] { page.waitForKey (row.id, false); };
        midi.onClick = [this]
        {
            if (page.midi.learning() == row.id)
                page.stopWaiting();
            else
                page.waitForMidi (row);
        };
    }

    void show (const Row& r)
    {
        row = r;
        setTooltip (row.description);
        keys.setVisible (! row.isControl);
        juce::StringArray texts;
        for (const auto& key : page.shortcuts.keysOf (row.id))
            texts.add (key.getTextDescriptionWithIcons());
        const auto waiting = page.waitingFor == row.id;
        keys.setButtonText (waiting ? "Press a key" : texts.isEmpty() ? "+" : texts.joinIntoString (", "));
        keys.setToggleState (waiting, juce::dontSendNotification);
        const auto learning = page.midi.learning() == row.id;
        const auto source = page.midi.sourceOf (row.id);
        midi.setButtonText (learning ? "Move it" : source.has_value() ? source->describe() : "+");
        midi.setToggleState (learning, juce::dontSendNotification);
        repaint();
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const Columns c (getLocalBounds().reduced (t.space.s, 0), t);
        keys.setBounds (c.keys.reduced (0, t.space.xxs));
        midi.setBounds (c.midi.reduced (0, t.space.xxs));
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::list, row.name, Columns (getLocalBounds().reduced (t.space.s, 0), t).name.toFloat(), juce::Justification::centredLeft);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            page.showMenu (row, e.eventComponent == &midi || row.isControl);
    }

private:
    KeysPage& page;
    Row row;
    /** A right-click is the row's menu, never a click. */
    struct Cell final : juce::TextButton
    {
        void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) TextButton::mouseDown (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) TextButton::mouseUp (e); }
    };
    Cell keys, midi;
};

KeysPage::KeysPage (Shortcuts& s, MidiMap& m, AppPropertyStorage& store) : shortcuts (s), midi (m), storage (store)
{
    setWantsKeyboardFocus (true);   // the key being set comes here
    list.setWantsKeyboardFocus (false);
    list.setRowSelectedOnMouseDown (false);
    search.onTextChange = [this] { rebuild(); };
    waits.setTooltip ("On: a knob takes hold only once it passes where the control stands, so nothing jumps. Off: the control goes straight to the knob.");
    waits.setToggleState (midi.waits, juce::dontSendNotification);
    waits.onClick = [this] { midi.waits = waits.getToggleState(); storage.setKnobsWait (midi.waits); };
    resetAll.setTooltip ("Puts every action's keys back as they came. MIDI buttons stay.");
    resetAll.onClick = [this]
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::NoIcon, "Reset keys", "Put every action's keys back as they came? The keys you set go.",
                                            "Reset", "Cancel", this, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer (this)] (int ok)
                                            {
                                                if (ok == 1 && safe != nullptr)
                                                    safe->shortcuts.resetAll();
                                            }));
    };
    keysTitle.setText ("Keys", juce::dontSendNotification);
    midiTitle.setText ("MIDI", juce::dontSendNotification);
    for (auto* label : { &status, &keysTitle, &midiTitle })
        ThemeLookAndFeel::setTextStyle (*label, TextStyle::label);
    for (auto* c : std::initializer_list<juce::Component*> { &search, &waits, &resetAll, &status, &keysTitle, &midiTitle, &list })
        addAndMakeVisible (c);
    shortcuts.addChangeListener (this);
    midi.addChangeListener (this);
    say (hint);
    rebuild();
}

KeysPage::~KeysPage()
{
    setWaitingFor ({});
    shortcuts.removeChangeListener (this);
    midi.removeChangeListener (this);
}

juce::String KeysPage::nameOf (const juce::String& id)
{
    if (const auto* action = findAction (id))
        return action->name;
    for (const auto& control : controlTargets())
        if (control.id == id)
            return control.name;
    return id;
}

void KeysPage::say (const juce::String& text) { status.setText (text, juce::dontSendNotification); }

void KeysPage::rebuild()
{
    rows.clear();
    const auto text = search.getText().trim();
    juce::String category;
    const auto add = [&] (const juce::String& group, Row row, const juce::String& keys)
    {
        if (text.isNotEmpty() && ! (group + " " + row.name).containsIgnoreCase (text) && ! keys.containsIgnoreCase (text))
            return;
        if (group != category)
            rows.push_back ({ group, {}, {}, {}, false });
        category = group;
        rows.push_back (std::move (row));
    };
    // By category, each once, though the list comes back to some.
    juce::StringArray categories;
    for (const auto& a : allActions())
        categories.addIfNotAlreadyThere (a.category);
    for (const auto& group : categories)
        for (const auto& a : allActions())
            if (a.category == group)
            {
                juce::String keys;
                for (const auto& key : shortcuts.keysOf (a.id))
                    keys << key.getTextDescription() << " " << key.getTextDescription().removeCharacters (" ") << " ";
                add (group, { {}, a.id, a.name, a.description, false }, keys);
            }
    for (const auto& c : controlTargets())
        add ("Knobs and faders", { {}, c.id, c.name, c.description, true }, {});
    list.updateContent();
    list.repaint();
}

void KeysPage::setWaitingFor (const juce::String& id)
{
    waitingFor = id;
    midi.buttonsRest = id.isNotEmpty();
}

void KeysPage::waitForKey (const juce::String& id, bool asWell)
{
    midi.stopLearning();
    setWaitingFor (id);
    beside = asWell;
    grabKeyboardFocus();
    say ("Press the key for " + nameOf (id) + ". Esc leaves it as it is.");
    list.updateContent();
}

void KeysPage::waitForMidi (const Row& row)
{
    if (! midi.hasInputs())
        return say ("No MIDI keyboard found. Plug it in and turn it on.");
    setWaitingFor ({});
    grabKeyboardFocus();   // so a click elsewhere, or closing Settings, stops the wait
    midi.learn (row.id);
    say (row.isControl ? "Move a knob or fader for " + row.name + ". Esc leaves it as it is."
                       : "Press a button or a key on your MIDI keyboard for " + row.name + ". Esc leaves it as it is.");
}

void KeysPage::stopWaiting()
{
    if (waitingFor.isEmpty() && midi.learning().isEmpty())
        return;
    setWaitingFor ({});
    midi.stopLearning();
    say (hint);
    list.updateContent();
}

bool KeysPage::keyPressed (const juce::KeyPress& key)
{
    if (waitingFor.isEmpty())
    {
        if (midi.learning().isEmpty() || key != juce::KeyPress::escapeKey)
            return false;
        stopWaiting();
        return true;
    }
    if (! Shortcuts::canUse (key))
    {
        stopWaiting();
        return true;
    }
    const auto id = waitingFor;
    setWaitingFor ({});
    const auto loser = shortcuts.assign (id, key, beside);
    const auto text = key.getTextDescriptionWithIcons();
    say (loser.isEmpty() ? text + " now runs " + nameOf (id) + "."
                         : text + " now runs " + nameOf (id) + ". It was " + nameOf (loser) + "'s" + (shortcuts.keysOf (loser).isEmpty() ? ", which has no key now." : "."));
    return true;
}

void KeysPage::showMenu (const Row& row, bool forMidi)
{
    juce::PopupMenu menu;
    if (forMidi)
    {
        const auto source = midi.sourceOf (row.id);
        menu.addItem ("Learn", [this, row] { waitForMidi (row); });
        menu.addItem (source.has_value() ? "Take off " + source->describe() : "Take it off", source.has_value(), false, [this, id = row.id] { midi.remove (id); });
    }
    else
    {
        const auto keys = shortcuts.keysOf (row.id);
        menu.addItem ("Add another key", [this, id = row.id] { waitForKey (id, true); });
        for (const auto& key : keys)
            menu.addItem ("Take off " + key.getTextDescriptionWithIcons(), [this, id = row.id, key] { shortcuts.removeKey (id, key); });
        menu.addSeparator();
        menu.addItem ("Its default back", shortcuts.isChanged (row.id), false, [this, id = row.id] { shortcuts.reset (id); });
    }
    styleMenu::show (std::move (menu));
}

void KeysPage::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool)
{
    if (! juce::isPositiveAndBelow (row, (int) rows.size()) || rows[(size_t) row].heading.isEmpty())
        return;
    const auto& t = ThemeLookAndFeel::theme (*this);
    g.setColour (t.roles.textMuted);
    ThemeText::draw (g, t, TextStyle::label, rows[(size_t) row].heading, juce::Rectangle<int> (width, height).reduced (t.space.s, 0).toFloat(), juce::Justification::centredLeft);
}

juce::Component* KeysPage::refreshComponentForRow (int row, bool, juce::Component* existing)
{
    if (! juce::isPositiveAndBelow (row, (int) rows.size()) || rows[(size_t) row].heading.isNotEmpty())
    {
        delete existing;
        return nullptr;
    }
    auto* component = existing != nullptr ? static_cast<RowComponent*> (existing) : new RowComponent (*this);
    component->show (rows[(size_t) row]);
    return component;
}

void KeysPage::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &midi && midi.learning().isEmpty() && waitingFor.isEmpty())
        say (midi.takenFrom().isNotEmpty() ? "It was " + nameOf (midi.takenFrom()) + "'s, which has none now." : juce::String (hint));
    rebuild();
}

void KeysPage::lookAndFeelChanged()
{
    const auto muted = ThemeLookAndFeel::theme (*this).roles.textMuted;
    for (auto* label : { &status, &keysTitle, &midiTitle })
        label->setColour (juce::Label::textColourId, muted);
    search.setTextToShowWhenEmpty ("Search by name or key", muted);
    resized();
}

void KeysPage::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds().reduced (t.space.xl, t.space.m);
    auto top = area.removeFromTop (t.size.row);
    resetAll.setBounds (top.removeFromRight (t.size.button * 2));
    top.removeFromRight (t.space.m);
    waits.setBounds (top.removeFromRight (std::min (top.getWidth() * 3 / 5, t.size.field * 3)));
    top.removeFromRight (t.space.m);
    search.setBounds (top);
    status.setBounds (area.removeFromTop (t.size.row));
    const Columns c (area.removeFromTop (t.size.row).withTrimmedRight (list.getViewport()->getScrollBarThickness()).reduced (t.space.s, 0), t);
    keysTitle.setBounds (c.keys);
    midiTitle.setBounds (c.midi);
    list.setRowHeight (t.size.row);
    list.setBounds (area);
}
} // namespace wwd
