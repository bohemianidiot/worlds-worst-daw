#include "PluginWindow.h"
#include "platform/Platform.h"

namespace wwd
{
std::unique_ptr<juce::Component> AppUIBehaviour::createPluginWindow (te::PluginWindowState& state)
{
    auto* windowState = dynamic_cast<te::Plugin::WindowState*> (&state);
    auto* plugin = windowState != nullptr ? dynamic_cast<te::ExternalPlugin*> (&windowState->plugin) : nullptr;
    if (plugin == nullptr || plugin->getAudioPluginInstance() == nullptr)
        return {};   // stock devices have no window of their own; a missing plugin has nothing to show

    auto window = std::make_unique<PluginWindow> (*plugin);
    if (keys != nullptr)
        window->addKeyListener (keys);
    window->setVisible (true);
    if (auto* main = mainWindow != nullptr ? mainWindow() : nullptr; main != nullptr && main->getPeer() != nullptr && window->getPeer() != nullptr)
        platform::keepAbove (*window->getPeer(), *main->getPeer());
    window->toFront (true);
    return window;
}

//==============================================================================
PluginWindow::PluginWindow (te::ExternalPlugin& p) : ThemedWindow (p.getName(), closeButton), plugin (p)
{
    editor.reset (plugin.getAudioPluginInstance()->createEditorIfNeeded());
    if (editor == nullptr)
        editor = std::make_unique<juce::GenericAudioProcessorEditor> (*plugin.getAudioPluginInstance());

    setContentNonOwned (editor.get(), true);   // the window follows the editor's size
    setResizable (editor->isResizable(), false);
    setTopLeftPosition (plugin.windowState->choosePositionForPluginWindow());
}

PluginWindow::~PluginWindow()
{
    plugin.edit.flushPluginStateIfNeeded (plugin);
    clearContentComponent();
    editor.reset();
}

void PluginWindow::closeButtonPressed()
{
    plugin.windowState->closeWindowExplicitly();   // deletes this
}

void PluginWindow::moved()
{
    plugin.windowState->lastWindowBounds = getBounds();
}
} // namespace wwd
