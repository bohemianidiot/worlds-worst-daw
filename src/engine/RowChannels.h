#pragma once

#include "MixDevices.h"
#include "Mixer.h"

namespace wwd
{
class SamplerPlugin;

/** A beat row's own channel (docs/systems/beat.md "A row's own channel"): a bus that takes only that row's sound out of
    the beat track, so it has its own fader, effects, sends and automation. Rows in a chain add to one stream, so rows with
    channels stand first, each followed by a send to its bus and a cut that empties the stream for the next. Edits join the
    caller's undo step. */

/** The row's channel, or nullptr. */
te::AudioTrack* rowChannel (SamplerPlugin&);
/** Gives the row one, under the beat track, named and coloured after it, playing where the beat track does. */
te::AudioTrack* addRowChannel (SamplerPlugin&);
/** The row goes back into the beat track; its channel goes, unless something else plays into it. */
void removeRowChannel (SamplerPlugin&);

/** Whether a send is a row's way to its channel, not one the user made. */
bool isRowSend (te::Plugin&);
bool hasRowChannels (te::Track&);
/** The track's sends but those. */
juce::Array<te::AuxSendPlugin*> ownSendsOf (te::Track&);
/** The beat tracks' user mutes silence their rows' channels too. */
bool isRowChannelOfMuted (te::Track& bus);
/** Solo, for a beat track that isn't let through itself (`heard`: what is): if one of its rows' channels is, it has to keep
    running to feed it. Closes a gate on what the track plays itself, and says so. */
/** After a bus a row was sent to went: what's left of its channel goes, and the row back among those without. */
void tidyRowChannels (te::Track&);
/** The beat track plays into `to` now: its rows' channels that played where it did go along. */
void routeRowChannels (te::AudioTrack&, te::AudioTrack* from, te::AudioTrack* to);
bool feedsHeardRow (te::Track&, const juce::Array<te::Track*>& heard);

/** Around any change to the order of a track's plugins: puts rows with channels back in front, each with its send and cut
    behind it, and drops those of a row that has gone. */
class KeepRowChannels
{
public:
    explicit KeepRowChannels (te::Track&);
    ~KeepRowChannels();

private:
    struct Routed { te::Plugin::Ptr row, send, cut; };
    te::Track& track;
    std::vector<Routed> routed;
};

/** Empties the stream: after a row's send, or (the gate, one after the devices of a track whose rows have channels) while
    only its rows' channels are heard. After a send it's so later rows' sends don't carry it and nor does the beat track; it's let through
    when there's no send in front to have taken it (its bus was deleted, or the track came from another song). */
class RowCutPlugin final : public StockPlugin
{
public:
    explicit RowCutPlugin (te::PluginCreationInfo info) : StockPlugin (info) {}
    ~RowCutPlugin() override { notifyListenersOfDeletion(); }

    bool isGate() const;
    void setClosed (bool closed) { cuts = closed; }   // the gate's

    static const char* xmlTypeName;
    static const char* getPluginName() { return "Row channel"; }
    juce::String getName() const override { return getPluginName(); }
    juce::String getPluginType() override { return xmlTypeName; }
    void initialise (const te::PluginInitialisationInfo&) override { check(); }
    void initialiseWithoutStopping (const te::PluginInitialisationInfo&) override { check(); }
    void applyToBuffer (const te::PluginRenderContext&) override;

private:
    std::atomic<bool> cuts { false };
    void check();
};
} // namespace wwd
