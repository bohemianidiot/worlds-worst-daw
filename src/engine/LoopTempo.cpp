#include "LoopTempo.h"
#include <algorithm>
#include <cmath>

namespace wwd
{
namespace
{
constexpr int barCounts[] { 1, 2, 4, 8, 16 };

double tempoOf (int bars, int beatsPerBar, double seconds) { return bars * beatsPerBar * 60.0 / seconds; }

/** Whether hits fall on this many lines a beat: three in four of them (DRAFT). */
bool keepsTime (const std::vector<double>& hits, double line)
{
    const auto near = std::min (0.025, line * 0.25);
    const auto on = std::count_if (hits.begin(), hits.end(), [&] (double hit) { return std::abs (hit - std::round (hit / line) * line) <= near; });
    return on * 4 >= (long long) hits.size() * 3;
}
} // namespace

std::vector<TempoOffer> offerTempos (double seconds, const std::vector<double>& hits, int beatsPerBar, double songTempo)
{
    if (seconds <= 0.0 || beatsPerBar <= 0 || songTempo <= 0.0)
        return {};
    constexpr auto atStart = 0.05;   // the first hit is on the line at any tempo, so it says nothing
    std::vector<double> later;
    for (const auto hit : hits)
        if (hit > atStart && hit < seconds)
            later.push_back (hit);
    if (later.size() < 3)   // DRAFT
        return {};

    std::vector<TempoOffer> offers;
    for (const auto bars : barCounts)
    {
        const auto bpm = tempoOf (bars, beatsPerBar, seconds);
        constexpr auto spare = 0.01;   // a file is a whole number of samples, so a loop at 70 can come out just under
        if (bpm >= 70.0 - spare && bpm <= 180.0 + spare && (keepsTime (later, 15.0 / bpm) || keepsTime (later, 10.0 / bpm)))
            offers.push_back ({ bars, bpm });
    }
    const auto away = [songTempo] (const TempoOffer& offer) { return std::abs (std::log (offer.bpm / songTempo)); };
    std::sort (offers.begin(), offers.end(), [&] (auto& a, auto& b) { return away (a) < away (b); });
    return offers;
}

double settleTapped (double bpm, double seconds, int beatsPerBar)
{
    if (seconds > 0.0 && beatsPerBar > 0)
        for (const auto bars : barCounts)
            if (const auto fits = tempoOf (bars, beatsPerBar, seconds); std::abs (fits / bpm - 1.0) <= 0.03)   // DRAFT
                return fits;
    return std::round (bpm);
}

std::optional<double> TapTempo::tap (double now, double speed)
{
    if (count (now) == 0)
    {
        taps = 0;
        elapsed = 0.0;
    }
    else
        elapsed += (now - last) * speed;
    last = now;
    return ++taps >= enough && elapsed > 0.0 ? std::optional (60.0 * (taps - 1) / elapsed) : std::nullopt;
}

int TapTempo::count (double now) const { return now >= last && now - last <= 2.0 ? taps : 0; }
} // namespace wwd
