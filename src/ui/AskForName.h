#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace wwd
{
/** Asks for a name, then runs `then` with it (not on Cancel). `yes` is the word on its button, `over` what it opens over. */
inline void askForName (const juce::String& title, const juce::String& suggestion, std::function<void (juce::String)> then,
                        const juce::String& yes = "OK", const juce::String& message = {}, juce::Component* over = nullptr)
{
    auto* w = new juce::AlertWindow (title, message, juce::MessageBoxIconType::NoIcon, over);
    w->addTextEditor ("name", suggestion);
    w->addButton (yes, 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, then] (int result)
    {
        if (result == 1)
            then (w->getTextEditorContents ("name"));
    }), true);
}
} // namespace wwd
