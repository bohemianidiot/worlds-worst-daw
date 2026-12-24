#pragma once

#include "TestEngine.h"

namespace wwd::test
{
/** A hosted plugin made of nothing but settings, so tests can see what is asked of one: two controls, "a" and "b",
    each 0..1, and a setting only its own window would change (`hidden`), all three in its state. */
class FakePlugin final : public juce::AudioPluginInstance
{
public:
    /** Makes an engine know it and load it as it would a scanned plugin. */
    static void addTo (te::Engine& engine)
    {
        auto& manager = engine.getPluginManager();
        manager.createPluginInstance = [] (const juce::PluginDescription&, double, int, juce::String&) { return std::make_unique<FakePlugin>(); };
        manager.knownPluginList.addType (description());
    }
    static juce::PluginDescription description()
    {
        juce::PluginDescription d;
        d.name = "Fake";
        d.pluginFormatName = "VST3";
        d.manufacturerName = "Nobody";
        d.fileOrIdentifier = "Fake.vst3";
        d.uniqueId = d.deprecatedUid = 0x46616b65;
        d.numInputChannels = d.numOutputChannels = 2;
        return d;
    }
    static FakePlugin& in (te::Plugin& plugin) { return dynamic_cast<FakePlugin&> (*dynamic_cast<te::ExternalPlugin&> (plugin).getAudioPluginInstance()); }

    inline static int timesAsked = 0;   // for its state, all of them together
    float hidden = 0.0f;

    FakePlugin() : AudioPluginInstance (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo()).withOutput ("Out", juce::AudioChannelSet::stereo()))
    {
        addHostedParameter (std::make_unique<Control> ("a"));
        addHostedParameter (std::make_unique<Control> ("b"));
    }

    void getStateInformation (juce::MemoryBlock& block) override
    {
        ++timesAsked;
        juce::MemoryOutputStream out (block, false);
        out.writeFloat (hidden);
        for (auto* p : getParameters())
            out.writeFloat (p->getValue());
    }
    void setStateInformation (const void* data, int size) override
    {
        juce::MemoryInputStream in (data, (size_t) size, false);
        hidden = in.readFloat();
        for (auto* p : getParameters())
            p->setValue (in.readFloat());
    }

    void fillInPluginDescription (juce::PluginDescription& d) const override { d = description(); }
    const juce::String getName() const override             { return "Fake"; }
    void prepareToPlay (double, int) override               {}
    void releaseResources() override                        {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    double getTailLengthSeconds() const override            { return 0.0; }
    bool acceptsMidi() const override                       { return false; }
    bool producesMidi() const override                      { return false; }
    juce::AudioProcessorEditor* createEditor() override     { return nullptr; }
    bool hasEditor() const override                         { return false; }
    int getNumPrograms() override                           { return 1; }
    int getCurrentProgram() override                        { return 0; }
    void setCurrentProgram (int) override                   {}
    const juce::String getProgramName (int) override        { return {}; }
    void changeProgramName (int, const juce::String&) override {}

private:
    struct Control final : public HostedParameter
    {
        explicit Control (juce::String n) : name (std::move (n)) {}
        juce::String getParameterID() const override                { return name; }
        float getValue() const override                             { return value; }
        void setValue (float v) override                            { value = v; }
        float getDefaultValue() const override                      { return 0.0f; }
        juce::String getName (int) const override                   { return name; }
        juce::String getLabel() const override                      { return {}; }
        float getValueForText (const juce::String& t) const override { return t.getFloatValue(); }
        juce::String name;
        std::atomic<float> value { 0.0f };
    };
};
} // namespace wwd::test
