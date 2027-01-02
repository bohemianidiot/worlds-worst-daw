#pragma once

#include <tracktion_engine/tracktion_engine.h>

namespace wwd
{
namespace te = tracktion;

/** One undo step for all the wheel does in one visit to a control. A wheel or a touchpad sends many small moves, each a
    change of its own, and Ctrl+Z should go back to where it was before any of them. The step carries on until the mouse
    leaves (end) or something else starts a step, an undo included. */
class WheelTurn
{
public:
    /** Before each move: begins the step, or carries on with the one there is. */
    void next (te::Edit& edit)
    {
        auto& undo = edit.getUndoManager();
        if (held != nullptr && undo.getCurrentTransactionName() == name)
            return;
        held = std::make_unique<te::Edit::UndoTransactionInhibitor> (edit);   // or a pause starts another
        undo.beginNewTransaction (name);
    }
    void end() { held = nullptr; }

private:
    const juce::String name { "Turn the wheel" };
    std::unique_ptr<te::Edit::UndoTransactionInhibitor> held;
};

/** A slider that changes the song. With `editOf` set, its turns of the wheel are undo steps by WheelTurn: whoever
    begins a step on a drag or a change begins none while wheeling(). */
class SongSlider : public juce::Slider
{
public:
    using juce::Slider::Slider;

    std::function<te::Edit*()> editOf;
    bool wheeling() const { return turning; }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (auto* edit = editOf != nullptr && isEnabled() && ! e.mods.isAnyMouseButtonDown() ? editOf() : nullptr)
        {
            turn.next (*edit);
            turning = true;
        }
        juce::Slider::mouseWheelMove (e, wheel);
        turning = false;
    }
    void mouseExit (const juce::MouseEvent& e) override
    {
        turn.end();
        juce::Slider::mouseExit (e);
    }

private:
    WheelTurn turn;
    bool turning = false;
};
} // namespace wwd
