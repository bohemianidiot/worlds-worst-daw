#pragma once

#include "engine/AudioEngine.h"
#include "theme/ThemedWindow.h"

namespace wwd
{
/** A view in a window of its own (docs/systems/windows.md, 7.6). It shows a view it doesn't own (the song's session
    owns every view) and hands it back when it closes. Its place and size are kept in the app's settings under `key`. */
class ViewWindow final : public ThemedWindow
{
public:
    ViewWindow (const juce::String& title, const juce::String& key, juce::Component& view, AppPropertyStorage&,
                juce::KeyListener* shortcuts);
    ~ViewWindow() override;   // saves its place and size; the view is left without a parent

    /** The close button: put the view back. Called once; the window is deleted by whoever holds it. */
    std::function<void()> onClose;
    void closeButtonPressed() override;

private:
    juce::String key;
    AppPropertyStorage& storage;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ViewWindow)
};
} // namespace wwd
