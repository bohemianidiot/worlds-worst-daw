#pragma once

#include "Theme.h"

namespace wwd
{
/** How much a computer that can't keep up draws (graphics.md "Keeping up"), each step leaving out what the ones before it do too. */
enum class EffectsStep
{
    full,
    still,        // the background stands still
    plainGlass,   // glass is a tint, without blur
    flat          // no shadows, glow, scanlines, pixels or bloom
};

/** The theme as drawn at a step. Only what's drawn: the theme itself, and what the Look panel shows of it, stay as they are. */
void leaveOut (ResolvedTheme&, EffectsStep);
/** Whether a step draws anything less of this theme than the one before it. */
bool leavesOutAny (const ResolvedTheme&, EffectsStep);

/** Which step to draw at, from how long drawing takes. Told the time and what was measured, so a test can make both up. */
class KeepingUp
{
public:
    struct Measured
    {
        double now = 0.0;       // ms, any clock
        double drawing = 0.0;   // ms spent drawing since the last time
        int frames = 0;         // in how many frames
        bool playing = false;
        float audioLoad = 0.0f; // how much of each buffer's time the song takes, 0 to 1
        int dropouts = 0;       // so far
    };
    enum class Why { none, slowFrames, busyDrawing, dropout, audioLoad };

    /** Looks at what's been drawn since the last call (twice a second or so). `useful` says whether a step would draw any less.
        True if the step changed. */
    bool look (const Measured&, const std::function<bool (EffectsStep)>& useful);
    /** Another theme is on: it's tried at full. */
    void startAgain();

    EffectsStep step() const { return at; }
    Why why() const { return reason; }

private:
    struct Look { double now, drawing; int frames; bool playing; };
    std::vector<Look> recent;               // the last three seconds
    std::array<int, 4> left {};             // how often each step had to be left
    EffectsStep at = EffectsStep::full;
    Why reason = Why::none;
    double startedAt = -1.0;                // when this theme was first drawn: making its pictures isn't slowness
    double calmSince = -1.0;                // since when everything's been under half the limits
    int dropouts = -1;

    bool down (EffectsStep to, Why, const std::function<bool (EffectsStep)>& useful);
};

/** What the windows' frames took since the last take(): each window adds its own (ThemedWindow). Message thread. */
namespace frameTimes
{
    void add (double ms);
    std::pair<double, int> take();   // their sum, and how many
}
} // namespace wwd
