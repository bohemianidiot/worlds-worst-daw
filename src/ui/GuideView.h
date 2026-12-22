#pragma once

#include "Actions.h"
#include "engine/Guide.h"
#include "theme/ThemeLookAndFeel.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace wwd
{
class AppPropertyStorage;

/** The in-app guide (docs/systems/help.md): foldable sections from resources/help/guide.md, under their two groups,
    scrolling. Which sections are open is remembered. */
class GuideView final : public juce::Component
{
public:
    GuideView (const Actions&, AppPropertyStorage&);
    ~GuideView() override;

    void resized() override;
    void lookAndFeelChanged() override { resized(); }
    void visibilityChanged() override { resized(); }   // shortcuts may have changed

private:
    class Column;
    juce::Viewport viewport;
    std::unique_ptr<Column> column;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GuideView)
};
} // namespace wwd
