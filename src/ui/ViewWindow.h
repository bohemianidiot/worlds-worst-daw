#pragma once

#include "engine/AudioEngine.h"
#include "Panel.h"
#include "theme/ThemedWindow.h"

namespace wwd
{
/** A view's panel in a window of its own (docs/systems/windows.md, 7.6). It shows a panel it doesn't own (the song's
    session owns every view and its panel) and hands it back when it closes. Its place and size are kept in the app's settings under `key`. */
class ViewWindow final : public ThemedWindow
{
public:
    ViewWindow (const juce::String& title, const juce::String& key, Panel&, AppPropertyStorage&,
                juce::KeyListener* shortcuts);
    ~ViewWindow() override;   // saves its place and size; the panel is left without a parent

    /** The close button: put the view back. Called once; the window is deleted by whoever holds it. */
    std::function<void()> onClose;
    void closeButtonPressed() override;

private:
    juce::String key;
    AppPropertyStorage& storage;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ViewWindow)
};
} // namespace wwd
