#include "UtilityPlugin.h"

namespace wwd
{
namespace
{
constexpr double smoothingSeconds = 0.02;   // DRAFT: long enough not to click, short enough to feel immediate

juce::String onOff (float v) { return v >= 0.5f ? "On" : "Off"; }
float fromOnOff (const juce::String& s) { return s.equalsIgnoreCase ("on") ? 1.0f : 0.0f; }
} // namespace

const char* UtilityPlugin::xmlTypeName = "utility";

UtilityPlugin::UtilityPlugin (te::PluginCreationInfo info) : te::Plugin (info)
{
    auto* um = getUndoManager();
    gainValue.referTo (state, "gain", um, 0.0f);
    panValue.referTo (state, "pan", um, 0.0f);
    widthValue.referTo (state, "width", um, 100.0f);
    invertLValue.referTo (state, "invertL", um, 0.0f);
    invertRValue.referTo (state, "invertR", um, 0.0f);

    gain = addParam ("gain", "Gain", { -60.0f, 24.0f },
                     [] (float v) { return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; },
                     [] (const juce::String& s) { return s.getFloatValue(); });
    pan = addParam ("pan", "Pan", { -100.0f, 100.0f },
                    [] (float v)
                    {
                        const auto amount = juce::roundToInt (std::abs (v));
                        return amount == 0 ? juce::String ("C") : juce::String (amount) + (v < 0.0f ? "L" : "R");
                    },
                    [] (const juce::String& s) { return s.getFloatValue() * (s.containsIgnoreCase ("l") ? -1.0f : 1.0f); });
    width = addParam ("width", "Width", { 0.0f, 200.0f },
                      [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; },
                      [] (const juce::String& s) { return s.getFloatValue(); });
    invertL = addParam ("invertL", "Invert L", { 0.0f, 1.0f, 1.0f }, onOff, fromOnOff);
    invertR = addParam ("invertR", "Invert R", { 0.0f, 1.0f, 1.0f }, onOff, fromOnOff);

    gain->attachToCurrentValue (gainValue);
    pan->attachToCurrentValue (panValue);
    width->attachToCurrentValue (widthValue);
    invertL->attachToCurrentValue (invertLValue);
    invertR->attachToCurrentValue (invertRValue);
}

UtilityPlugin::~UtilityPlugin()
{
    notifyListenersOfDeletion();
    for (auto* p : { gain.get(), pan.get(), width.get(), invertL.get(), invertR.get() })
        p->detachFromCurrentValue();
}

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
    auto* left = fc.destBuffer->getWritePointer (0, fc.bufferStartSample);
    auto* right = fc.destBuffer->getWritePointer (1, fc.bufferStartSample);
    setTargets();

    for (int i = 0; i < fc.bufferNumSamples; ++i)
    {
        const auto mid = (left[i] + right[i]) * 0.5f, side = (left[i] - right[i]) * 0.5f * widthAmount.getNextValue();
        left[i] = (mid + side) * leftGain.getNextValue();
        right[i] = (mid - side) * rightGain.getNextValue();
    }
}
} // namespace wwd
