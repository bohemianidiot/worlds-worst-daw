#pragma once

#include "engine/Mixer.h"
#include "theme/ThemedWindow.h"

namespace wwd
{
/** View ▸ Routing: every track (rows) against Main and each bus (columns), see docs/systems/mixer.md. A filled dot
    is the track's output: click a cell to move it there. A ring is a send: right-click a bus cell to add one (0 dB,
    post) or remove it. SC marks a track keying a device on that column's track. A dash marks a cell that would make
    a loop. */
class RoutingWindow final : public ThemedWindow
{
public:
    explicit RoutingWindow (te::Edit&);
    ~RoutingWindow() override;

    void closeButtonPressed() override { setVisible (false); }

private:
    class Matrix;
    std::unique_ptr<Matrix> matrix;

    juce::Point<int> minimumContentSize() const override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RoutingWindow)
};
} // namespace wwd
