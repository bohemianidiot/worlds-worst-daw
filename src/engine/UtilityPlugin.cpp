#include "UtilityPlugin.h"

namespace wwd
{
using namespace stock;

const char* UtilityPlugin::xmlTypeName = "utility";

UtilityPlugin::UtilityPlugin (te::PluginCreationInfo info) : StockPlugin (info)
{
    gain = addFloat ("gain", "Gain", { -60.0f, 24.0f }, 0.0f, db, "Turns the sound up or down.");
    pan = addFloat ("pan", "Pan", { -100.0f, 100.0f }, 0.0f, [] (float v)
    {
        const auto amount = juce::roundToInt (std::abs (v));
        return amount == 0 ? juce::String ("C") : juce::String (amount) + (v < 0.0f ? "L" : "R");
    }, "Moves the sound left or right.");
    width = addFloat ("width", "Width", { 0.0f, 200.0f }, 100.0f, percent, "How wide it is: 0% is mono, 200% is wider than it came.");
    invertL = addFloat ("invertL", "Invert L", toggle, 0.0f, onOff, "Flips the left side, for two microphones that cancel each other.");
    invertR = addFloat ("invertR", "Invert R", toggle, 0.0f, onOff, "Flips the right side, for two microphones that cancel each other.");
}

UtilityPlugin::~UtilityPlugin() { notifyListenersOfDeletion(); }

void UtilityPlugin::setTargets()
{
    // Constant-power pan, unity in the centre (DRAFT): hard left is +3 dB on L and silence on R.
    const auto angle = (pan->getCurrentValue() / 100.0f + 1.0f) * juce::MathConstants<float>::pi / 4.0f;
    const auto level = juce::Decibels::decibelsToGain (gain->getCurrentValue(), -60.0f) * juce::MathConstants<float>::sqrt2;
    leftGain.setTargetValue (level * std::cos (angle) * (invertL->getCurrentValue() >= 0.5f ? -1.0f : 1.0f));
    rightGain.setTargetValue (level * std::sin (angle) * (invertR->getCurrentValue() >= 0.5f ? -1.0f : 1.0f));
    widthAmount.setTargetValue (width->getCurrentValue() / 100.0f);
}

void UtilityPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    for (auto* smoothed : { &leftGain, &rightGain, &widthAmount })
        smoothed->reset (info.sampleRate, smoothingSeconds);
    setTargets();
    for (auto* smoothed : { &leftGain, &rightGain, &widthAmount })
        smoothed->setCurrentAndTargetValue (smoothed->getTargetValue());
}

void UtilityPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    // Tracktion always hands a plugin at least two channels.
    if (fc.destBuffer == nullptr || fc.destBuffer->getNumChannels() < 2)
        return;

    SCOPED_REALTIME_CHECK
    StockPlugin::cleanInput (fc);
    auto* left = fc.destBuffer->getWritePointer (0, fc.bufferStartSample);
    auto* right = fc.destBuffer->getWritePointer (1, fc.bufferStartSample);
    setTargets();

    for (int i = 0; i < fc.bufferNumSamples; ++i)
    {
        const auto mid = (left[i] + right[i]) * 0.5f, side = (left[i] - right[i]) * 0.5f * widthAmount.getNextValue();
        left[i] = (mid + side) * leftGain.getNextValue();
        right[i] = (mid - side) * rightGain.getNextValue();
    }
    levelOut.write (left, right, fc.bufferNumSamples);
}
} // namespace wwd
