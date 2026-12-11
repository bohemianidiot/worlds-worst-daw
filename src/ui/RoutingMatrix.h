#pragma once

#include "engine/Mixer.h"
#include "SongWatcher.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** View ▸ Routing, a panel that opens floating (docking.md): every track (rows) against Main and each bus (columns),
    see docs/systems/mixer.md. A filled dot is the track's output: click a cell to move it there. A ring is a send:
    right-click a bus cell to add one (0 dB, post) or remove it. SC marks a track keying a device on that column's
    track. A dash marks a cell that would make a loop. */
class RoutingMatrix final : public juce::Component
{
public:
    RoutingMatrix (te::Edit&, SongWatcher&);
    ~RoutingMatrix() override;

    /** The size that shows every row and column. */
    juce::Point<int> sizeNeeded() const;

    void resized() override;

private:
    class Grid;
    std::unique_ptr<Grid> grid;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RoutingMatrix)
};
} // namespace wwd
