#include "PluginWindow.h"

namespace wwd
{
std::unique_ptr<juce::Component> AppUIBehaviour::createPluginWindow (te::PluginWindowState& state)
{
    auto* windowState = dynamic_cast<te::Plugin::WindowState*> (&state);
    auto* plugin = windowState != nullptr ? dynamic_cast<te::ExternalPlugin*> (&windowState->plugin) : nullptr;
    if (plugin == nullptr || plugin->getAudioPluginInstance() == nullptr)
        return {};   // stock devices have no window of their own; a missing plugin has nothing to show

    auto window = std::make_unique<PluginWindow> (*plugin);
    window->setVisible (true);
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

    for (auto* param : plugin.getAutomatableParameters())
    {
        param->addListener (this);
        watched.add (param);
    }
}

PluginWindow::~PluginWindow()
{
    for (auto* param : watched)
        param->removeListener (this);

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

void PluginWindow::parameterChangeGestureBegin (te::AutomatableParameter& param)
{
    // Plugins usually report gestures on the message thread, but not all do: change the song there.
    juce::MessageManager::callAsync ([window = SafePointer<PluginWindow> (this), p = te::AutomatableParameter::Ptr (&param)]
    {
        if (window == nullptr || isPinned (*p))
            return;

        p->getEdit().getUndoManager().beginNewTransaction();
        setPinned (*p, true);
    });
}
} // namespace wwd
