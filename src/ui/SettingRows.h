#pragma once

#include "engine/Settings.h"
#include "theme/Elements.h"

namespace wwd
{
/** The card a group of settings sits on (`settings/section`), round its content; and how far its content keeps clear
    of the card's corners, outline and bevel (the panel rule). */
void paintSettingsCard (juce::Graphics&, juce::Component&, juce::Rectangle<int> content);
int settingsCardPadding (const Theme&);

/** App settings as rows (docs/systems/settings.md "The page"): name, control and a line on what each does, built from
    their declarations. A changed one has a bar at its left edge (`settings/changed`) and Reset, also on its right-click. */
class SettingRows final : public juce::Component
{
public:
    SettingRows (AppPropertyStorage&, std::vector<const SettingInfo*>);
    ~SettingRows() override;

    int heightFor (int width) const;
    void resized() override;

private:
    class Row;
    std::vector<std::unique_ptr<Row>> rows;
    SettingsWatcher watcher;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingRows)
};
} // namespace wwd
