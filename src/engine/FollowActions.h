#pragma once

#include "Session.h"

namespace wwd
{
/** What a cell does once it has played for a while (docs/systems/session.md "Then"): kept on the clip, so it copies along. */
enum class FollowAction { none, next, previous, random, again, stop };
inline constexpr const char* followNames[] { "Play on", "Next", "Previous", "Random", "Again", "Stop" };
FollowAction followAction (te::Clip&);
void setFollowAction (te::Clip&, FollowAction);

/** How long it plays first: times through, or bars. An index into this list; what's saved is the name. */
struct FollowAfter { int rounds, bars; const char* name; };
inline constexpr FollowAfter followAfters[] {
    { 1, 0, "Once through" }, { 2, 0, "2 times" }, { 3, 0, "3 times" }, { 4, 0, "4 times" }, { 8, 0, "8 times" },
    { 0, 1, "1 bar" }, { 0, 2, "2 bars" }, { 0, 4, "4 bars" }, { 0, 8, "8 bars" }, { 0, 16, "16 bars" }
};
int followAfter (te::Clip&);
void setFollowAfter (te::Clip&, int);
/** How likely it is each time, 1-100. */
int followChance (te::Clip&);
void setFollowChance (te::Clip&, int percent);
/** "Next after 2 bars, 50%". */
juce::String describeFollow (te::Clip&);

/** Sees to it while the song plays. Each is decided and queued a little before it's due, at its exact place on the beat
    count, so it's as tight as a pressed launch and nothing is added to the audio thread. One per Song. Message thread. */
class CellFollower final : private juce::Timer
{
public:
    explicit CellFollower (te::Edit&);
    /** Queues what's nearly due. The timer calls it often. */
    void look();
    juce::Random random;   // tests seed it

private:
    te::Edit& edit;
    struct Decided { double began = 0.0; int time = 0; };
    std::map<te::EditItemID, Decided> decided;   // each cell's last, so the chance is taken once
    void timerCallback() override { look(); }
    void follow (te::AudioTrack&, te::Clip&, double count);
};
} // namespace wwd
