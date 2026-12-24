#pragma once

#include "engine/Groove.h"
#include "Actions.h"
#include "Portal.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace wwd
{
/** A clip's Groove control (midi-tools.md "Groove"), in the Notes panel's tool row and the Beat view's header: it reads
    `Swing 16 · 55%`; a drag up or right raises the amount (one undo step); a click opens the list: none, the built-in
    templates, the song's grooves, the amounts card, Groove from this clip and Commit groove. */
class GrooveButton final : public juce::TextButton
{
public:
    /** `clipOf` gives the clip it shows now (nullptr: none, and the button is off). Groove from this clip and Commit
        groove are the actions as `scope` runs them (its handlers act on that clip). */
    GrooveButton (std::function<te::MidiClip*()> clipOf, Actions&, ActionScope& scope);

    /** Reads the clip again (call when the song changes). */
    void refresh();
    /** Wide enough for the longest label it usually shows (`Swing 16 · 100%`). */
    int idealWidth() const;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void clicked() override;
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

    /** Set: a chevron at the right says it opens a list (the operations panel's picker, which read as a section header). */
    bool dropDown = false;
    /** Whether the list offers the Amounts card (not where the amounts are already showing). */
    bool listsAmounts = true;
    /** Set: the list's Amounts does this instead of opening the card (Properties: the Groove adjustment). */
    std::function<void()> onAmounts;

private:
    std::function<te::MidiClip*()> clipOf;
    Actions& actions;
    ActionScope& scope;
    GrooveSettings dragFrom;
    bool dragging = false;

    void showMenu();
    void showAmounts();
    void rename (const juce::String& name);
};

/** A clip's groove in Properties. `onAmounts`: as the button's. */
PortalRow grooveRow (const juce::String& id, std::function<te::MidiClip*()> clipOf, Actions&, ActionScope&, std::function<void()> onAmounts = {});
} // namespace wwd
