#pragma once

namespace wwd
{
/** Ctrl while dragging a value (lane points, velocity stalks, Properties' numbers): a tenth of the move. */
constexpr float fineDrag = 0.1f;
/** How far a press moves, in pixels, before it's a drag and not a click (parts, lane headers, Properties' titles and numbers). */
constexpr int dragSlop = 4;
} // namespace wwd
