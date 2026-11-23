#pragma once

#include "engine/PluginScanner.h"

namespace wwd
{
/** Settings → Plugins: the scan status with Rescan (Cancel while scanning), the plugins found (name, maker,
    format), and the failed files, each with Retry. */
class PluginsSection final : public juce::Component,
                             private juce::ChangeListener,
                             private juce::ListBoxModel
{
public:
    explicit PluginsSection (PluginScanner&);
    ~PluginsSection() override;

    /** Changes when failed files come or go; onHeightChanged says so. */
    int getIdealHeight() const;
    std::function<void()> onHeightChanged;

    void resized() override;
    void lookAndFeelChanged() override;

private:
    static constexpr int listRows = 8;

    PluginScanner& scanner;
    juce::Label status, failedCaption;
    juce::TextButton rescan;
    juce::ListBox list { {}, this };
    juce::Array<juce::PluginDescription> plugins;
    juce::StringArray shownFailed;
    std::vector<std::unique_ptr<juce::Label>> failedNames;
    std::vector<std::unique_ptr<juce::TextButton>> retryButtons;

    void refresh();
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    int getNumRows() override { return plugins.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginsSection)
};
} // namespace wwd
