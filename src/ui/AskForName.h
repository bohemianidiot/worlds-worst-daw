#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace wwd
{
/** Asks for a name, then runs `then` with it (not on Cancel). */
inline void askForName (const juce::String& title, const juce::String& suggestion, std::function<void (juce::String)> then)
{
    auto* w = new juce::AlertWindow (title, {}, juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", suggestion);
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, then] (int result)
    {
        if (result == 1)
            then (w->getTextEditorContents ("name"));
    }), true);
}
} // namespace wwd
