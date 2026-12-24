#pragma once

#include "Shortcuts.h"
#include "engine/AppSettings.h"
#include "engine/MidiMap.h"

namespace wwd
{
/** Settings' third page (docs/systems/actions.md "The shortcut editor"): every action with its keys and its MIDI button,
    and the controls a knob or fader can move. Click a cell, then press the key or move the knob; right-click for more. */
class KeysPage final : public juce::Component,
                       private juce::ListBoxModel,
                       private juce::ChangeListener
{
public:
    KeysPage (Shortcuts&, MidiMap&, AppPropertyStorage&);
    ~KeysPage() override;

    void resized() override;
    void lookAndFeelChanged() override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusLost (FocusChangeType) override { stopWaiting(); }   // a click elsewhere, or Settings closed

private:
    class RowComponent;
    struct Row { juce::String heading, id, name, description; bool isControl = false; };

    Shortcuts& shortcuts;
    MidiMap& midi;
    AppPropertyStorage& storage;
    std::vector<Row> rows;
    juce::String waitingFor;    // the action a key is awaited for
    void setWaitingFor (const juce::String&);
    bool beside = false;        // as one more key
    juce::TextEditor search;
    juce::Label status, keysTitle, midiTitle;
    juce::ToggleButton waits { settings::knobsWait.name };
    juce::TextButton resetAll { "Reset keys" };
    juce::ListBox list { {}, this };

    void rebuild();
    void waitForKey (const juce::String& id, bool asWell);
    void waitForMidi (const Row&);
    void stopWaiting();
    void showMenu (const Row&, bool forMidi);
    void say (const juce::String&);
    static juce::String nameOf (const juce::String& id);

    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool) override;
    juce::Component* refreshComponentForRow (int row, bool, juce::Component*) override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeysPage)
};
} // namespace wwd
