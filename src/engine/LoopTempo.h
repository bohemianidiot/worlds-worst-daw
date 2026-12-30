#pragma once

#include <optional>
#include <vector>

namespace wwd
{
/** A loop's tempo from its length, or tapped (docs/systems/time-and-pitch.md "Finding its tempo"). Sums only: they change nothing. */

struct TempoOffer
{
    int bars = 0;
    double bpm = 0.0;
};

/** What a sound `seconds` long may be: 1, 2, 4, 8 or 16 bars at 70 to 180 BPM, the nearest to the song's tempo first (two at most,
    as half and double can both fit). Empty unless its hits (seconds from its start) keep time at it: a one-shot, a held note and
    loose playing get none. */
std::vector<TempoOffer> offerTempos (double seconds, const std::vector<double>& hits, int beatsPerBar, double songTempo);

/** A tapped tempo, made exactly what gives the sound whole bars if it's within 3% of that; else the nearest whole number. */
double settleTapped (double bpm, double seconds, int beatsPerBar);

/** Taps on a beat. Two seconds without one starts again. */
class TapTempo
{
public:
    static constexpr int enough = 4;   // DRAFT

    /** One tap, at `now` in seconds. From the fourth, the beats a minute. `speed` is how fast the sound tapped to plays, so what
        comes back is the sound's own tempo even if its speed changes between taps. */
    std::optional<double> tap (double now, double speed = 1.0);
    /** How many so far, or 0 once they've stopped. */
    int count (double now) const;

    bool changedSong = false;   // whether this run's last tempo made an undo step (setTapped, Transport.h)

private:
    double last = 0.0, elapsed = 0.0;
    int taps = 0;
};
} // namespace wwd
