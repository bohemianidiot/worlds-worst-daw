#include "PluginsSection.h"
#include "theme/ThemeText.h"
#include "engine/Devices.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
PluginsSection::PluginsSection (PluginScanner& s) : scanner (s)
{
    rescan.onClick = [this]
    {
        if (scanner.isScanning())
            scanner.cancel();
        else
            scanner.scan (true);
    };

    ThemeLookAndFeel::setTextStyle (failedCaption, TextStyle::label);
    failedCaption.setText ("Failed (skipped until retried)", juce::dontSendNotification);
    for (auto* c : std::initializer_list<juce::Component*> { &status, &rescan, &list, &failedCaption })
        addAndMakeVisible (c);

    scanner.addChangeListener (this);
    scanner.getList().addChangeListener (this);
    refresh();
    lookAndFeelChanged();
}

PluginsSection::~PluginsSection()
{
    scanner.removeChangeListener (this);
    scanner.getList().removeChangeListener (this);
}

int PluginsSection::getIdealHeight() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto failed = (int) failedNames.size();
    return t.size.row + t.space.s + listRows * t.size.row + (failed > 0 ? t.space.s + (failed + 1) * t.size.row : 0);
}

void PluginsSection::refresh()
{
    const auto scanStatus = scanner.getStatus();
    plugins = availablePlugins (scanner.getEngine());
    status.setText (scanStatus.isNotEmpty() ? scanStatus : juce::String (plugins.size()) + " plugins (VST3)",
                    juce::dontSendNotification);
    rescan.setButtonText (scanner.isScanning() ? "Cancel" : "Rescan");
    for (auto& retry : retryButtons)
        retry->setEnabled (! scanner.isScanning());   // the blocklist is the scan's to change while it runs
    list.updateContent();
    list.repaint();

    const auto failed = scanner.getList().getBlacklistedFiles();
    if (failed != shownFailed)
    {
        shownFailed = failed;
        failedNames.clear();
        retryButtons.clear();
        for (const auto& file : failed)
        {
            auto& name = *failedNames.emplace_back (std::make_unique<juce::Label> (file, juce::File (file).getFileName()));
            name.setTooltip (file);
            auto& retry = *retryButtons.emplace_back (std::make_unique<juce::TextButton> ("Retry"));
            retry.onClick = [this, file] { scanner.retry (file); };
            addAndMakeVisible (name);
            addAndMakeVisible (retry);
        }
        failedCaption.setVisible (! failed.isEmpty());
        for (auto& retry : retryButtons)
            retry->setEnabled (! scanner.isScanning());
        lookAndFeelChanged();
        if (onHeightChanged != nullptr)
            onHeightChanged();
    }
}

void PluginsSection::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refresh();
}

void PluginsSection::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool)
{
    if (! juce::isPositiveAndBelow (row, plugins.size()))
        return;

    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto& d = plugins.getReference (row);
    auto area = juce::Rectangle<int> (width, height).reduced (t.space.s, 0);
    g.setColour (t.roles.textPrimary);
    ThemeText::draw (g, t, TextStyle::list, d.name, area.removeFromLeft (area.getWidth() / 2).toFloat(), juce::Justification::centredLeft);
    g.setColour (t.roles.textMuted);
    ThemeText::draw (g, t, TextStyle::list, d.pluginFormatName, area.removeFromRight (t.size.button).toFloat(), juce::Justification::centredRight);
    ThemeText::draw (g, t, TextStyle::list, d.manufacturerName, area.toFloat(), juce::Justification::centredLeft);
}

void PluginsSection::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds();
    auto top = area.removeFromTop (t.size.row);
    rescan.setBounds (top.removeFromRight (t.size.button));
    status.setBounds (top);
    area.removeFromTop (t.space.s);
    list.setBounds (area.removeFromTop (listRows * t.size.row));
    list.setRowHeight (t.size.row);

    area.removeFromTop (t.space.s);
    failedCaption.setBounds (area.removeFromTop (t.size.row));
    for (size_t i = 0; i < failedNames.size(); ++i)
    {
        auto row = area.removeFromTop (t.size.row);
        retryButtons[i]->setBounds (row.removeFromRight (t.size.button));
        failedNames[i]->setBounds (row);
    }
}

void PluginsSection::lookAndFeelChanged()
{
    const auto& r = ThemeLookAndFeel::theme (*this).roles;
    status.setColour (juce::Label::textColourId, r.textMuted);
    failedCaption.setColour (juce::Label::textColourId, r.textMuted);
    for (auto& name : failedNames)
        name->setColour (juce::Label::textColourId, r.stateWarning);
    resized();
}
} // namespace wwd
