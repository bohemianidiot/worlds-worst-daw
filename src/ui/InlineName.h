#pragma once

#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** A text field over something in a view, to rename it: Enter or a click elsewhere keeps the name, Esc doesn't. */
class InlineName final
{
public:
    void open (juce::Component& view, juce::Rectangle<int> over, const juce::String& now, std::function<void (const juce::String&)> done)
    {
        const auto& t = ThemeLookAndFeel::theme (view);
        editor = std::make_unique<juce::TextEditor>();
        editor->setText (now, false);
        editor->selectAll();
        editor->setBounds (over.reduced (t.space.xxs).withHeight (t.size.row));
        view.addAndMakeVisible (*editor);
        const auto finish = [this, done = std::move (done)] (bool keep)
        {
            if (editor == nullptr)
                return;
            const auto name = editor->getText().trim();
            // Later: this runs inside the editor's own callback.
            juce::MessageManager::callAsync ([old = std::shared_ptr<juce::TextEditor> (editor.release())] {});
            if (keep)
                done (name);
        };
        editor->onReturnKey = editor->onFocusLost = [finish] { finish (true); };
        editor->onEscapeKey = [finish] { finish (false); };
        editor->grabKeyboardFocus();
    }

private:
    std::unique_ptr<juce::TextEditor> editor;
};
} // namespace wwd
