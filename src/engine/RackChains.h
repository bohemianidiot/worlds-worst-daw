#pragma once

#include "MixDevices.h"
#include "Racks.h"

namespace wwd
{
/** Chains side by side in a rack (docs/systems/racks.md): each is a rack inside the rack that hears what came into it, and
    what comes out of them is added up. The devices still stand in one row on the track. Between them stand parts of
    ours (role rack, never cards): a split before the first chain, a strip after each and a join after the last. */

/** What the parts of one rack share as the sound passes them. Made on the message thread; used by one at a time, as they
    stand one after another in the track's chain. */
struct ChainSum
{
    juce::AudioBuffer<float> dry, all, soloed;   // what came in, held back so far; the chains so far; the soloed ones
    int samples = 0;          // of the block the split has opened (0: none, so the sound passes the others untouched)
    double at = 0.0;          // where in the song, in seconds, the last of them heard it from
    bool anySolo = false;
};

class RackPartPlugin final : public StockPlugin
{
public:
    enum class Part { split, strip, join };

    explicit RackPartPlugin (te::PluginCreationInfo);
    ~RackPartPlugin() override;

    static const char* xmlTypeName;
    static te::Plugin::Ptr create (te::Edit&, Part, const juce::String& rack);
    Part getPart() const { return part; }

    juce::String getName() const override              { return "Rack chain"; }
    juce::String getPluginType() override              { return xmlTypeName; }
    void initialise (const te::PluginInitialisationInfo&) override;
    void deinitialise() override                       { sum.reset(); }
    void applyToBuffer (const te::PluginRenderContext&) override;
    void reset() override;

    te::AutomatableParameter::Ptr on, solo, level, pan;   // a strip's: off/on, off/on, dB, -100..100

    /** The longest delay in one chain the others wait for. */
    static constexpr double maxDelay = 1.0;

private:
    Part part = Part::split;
    std::shared_ptr<ChainSum> sum;
    double rate = 44100.0;

    // A strip's: what holds back the incoming sound and the sums while its chain delays (six channels in a ring).
    juce::AudioBuffer<float> held;
    int heldAt = 0, filled = 0, delay = 0;
    juce::SmoothedValue<float> left, right, soloGain;   // soloGain: a join's too, from all of them to the soloed

    void setTargets();
    void split (const te::PluginRenderContext&);
    void strip (const te::PluginRenderContext&);
    void join (const te::PluginRenderContext&);
    void holdBack (int samples);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RackPartPlugin)
};

/** The track's devices and rack parts, in the order the sound passes them. */
juce::Array<te::Plugin*> chainParts (te::Track&);
/** A rack's, those of racks inside it too. */
juce::Array<te::Plugin*> partsIn (te::Track&, const Rack&);

bool isChain (const Rack&);
/** The chains side by side in a rack, in order; none for a plain one. */
std::vector<Rack> chainsOf (te::Track&, const Rack&);
/** A chain's own strip: its switch, solo, level and pan. */
RackPartPlugin* stripOf (te::Track&, const Rack& chain);

/** Another chain in a rack (or beside this chain); the first time, what the rack holds becomes Chain 1. Not with an
    instrument or a MIDI effect in it, nor on a frozen track, whose devices are off. */
bool canAddChain (te::Track&, const Rack&);
Rack addChain (te::Track&, const Rack&);
/** To another place (from 0) among its rack's chains. */
void moveChain (te::Track&, const Rack&, int to);
/** Whether these may go into that rack: chains take effects only. */
bool canHold (te::Track&, const juce::String& rack, const juce::Array<te::Plugin*>&);
/** The first device after a rack, or nullptr. */
te::Plugin* deviceAfter (te::Track&, const Rack&);

/** Makes, places and clears the parts so they fit the racks. Racks.cpp calls it after each change to them. */
void settleChains (te::Track&);
/** A rack with a device on in it plays its chains side by side: turns on the parts of those that were off. */
void wakeChains (te::Track&);
/** Puts plugins of one track in this order, without touching what stands between. */
void orderPlugins (te::Track&, const juce::Array<te::Plugin*>&);
} // namespace wwd
