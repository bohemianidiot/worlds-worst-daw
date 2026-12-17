#pragma once

#include "AudioEngine.h"
#include "StockDsp.h"

namespace wwd
{
/** Loudness on the Main strip (ITU-R BS.1770-4 / EBU R128) plus RMS: a hidden plugin at the very end of the master
    chain. The audio thread K-weights the signal and posts one mean-square value per 100 ms block into a lock-free
    FIFO; the message thread (update()) keeps the history and does the windows and the gating. */
class LoudnessMeterPlugin final : public te::Plugin
{
public:
    explicit LoudnessMeterPlugin (te::PluginCreationInfo);
    ~LoudnessMeterPlugin() override;

    static const char* xmlTypeName;
    juce::String getName() const override              { return "Loudness"; }
    juce::String getPluginType() override              { return xmlTypeName; }
    juce::String getSelectableDescription() override   { return getName(); }
    int getNumOutputChannelsGivenInputs (int) override { return 2; }
    bool canBeDisabled() override                      { return false; }

    void initialise (const te::PluginInitialisationInfo&) override;
    void deinitialise() override {}
    void applyToBuffer (const te::PluginRenderContext&) override;

    struct Readings
    {
        static constexpr float none = -100.0f;   // not enough signal yet, or silence
        float momentary = none, shortTerm = none, integrated = none, rms = none;   // LUFS, LUFS, LUFS, dBFS
    };

    /** Message thread (SongWatcher's display tick, the one caller): takes the blocks measured since the last call and returns
        the current readings. A second writer (an offline render of this same plugin) would need its own instance. */
    Readings update();
    Readings getReadings() const { return readings; }

    /** Message thread: starts integrated loudness (and the windows) afresh. */
    void resetReadings();

private:
    struct Block
    {
        float weighted = 0.0f, plain = 0.0f;   // mean squares over 100 ms: K-weighted (summed over L+R), unweighted (averaged)
        juce::uint32 generation = 0;           // which Reset it was measured after
    };

    // Audio thread.
    dsp::Biquad shelf, highPass;
    int blockLength = 4800, inBlock = 0;
    double weightedSum = 0.0, plainSum = 0.0;
    juce::uint32 measuring = 0;   // the generation the partial block belongs to
    juce::AbstractFifo fifo { 1024 };
    std::array<Block, 1024> fifoData;

    std::atomic<juce::uint32> generation { 0 };   // bumped by resetReadings; older blocks are dropped

    // Message thread.
    std::vector<Block> recent;           // the last 30 blocks (3 s)
    std::vector<float> gatingBlocks;     // every 400 ms window's K-weighted mean square, for integrated loudness
    Readings readings;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoudnessMeterPlugin)
};
} // namespace wwd
