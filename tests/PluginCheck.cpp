#include "PluginCheck.h"
#include "engine/Song.h"
#include "TestEngine.h"
#include <iostream>

namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool returnIfNoPendingMessages); }   // as JUCE's own modules declare it: its public loop can't be left and entered again

namespace
{
namespace te = tracktion;

void pump (int milliseconds)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) milliseconds;
    while (juce::Time::getMillisecondCounter() < end)
        if (! juce::detail::dispatchNextMessageOnSystemQueue (true))
            juce::Thread::sleep (1);
}

/** What's wrong with it, or nothing. */
juce::String check (te::Engine& engine, const juce::PluginDescription& description)
{
    auto edit = te::createEmptyEdit (engine, {});
    auto* track = wwd::addMidiTrack (*edit, nullptr);
    auto plugin = wwd::createHosted (*edit, description);
    auto* hosted = dynamic_cast<te::ExternalPlugin*> (plugin.get());
    if (hosted == nullptr)
        return "couldn't be made";
    if (description.isInstrument)
        wwd::setInstrument (*track, plugin);
    else
        wwd::insertDevice (*track, plugin);
    for (int i = 0; i < 100 && hosted->isInitialisingAsync(); ++i)
        pump (50);
    if (auto* instance = hosted->getAudioPluginInstance(); instance == nullptr)
        return "didn't load: " + hosted->getLoadError();

    // A second of it, with a note.
    if (auto clip = track->insertMIDIClip ("Note", { te::TimePosition(), te::TimePosition::fromSeconds (1.0) }, nullptr))
        clip->getSequence().addNote (60, te::BeatPosition(), te::BeatDuration::fromBeats (1.0), 100, 0, nullptr);
    const auto sound = wwd::test::renderSecond (*edit);
    for (int i = 0; i < sound.getNumSamples(); ++i)
        if (! std::isfinite (sound.getSample (0, i)))
            return "plays broken numbers";

    // A few controls moved, saved, and read by a new one.
    auto& processor = *hosted->getAudioPluginInstance();
    juce::MemoryBlock before, after;
    processor.getStateInformation (before);
    juce::Array<juce::AudioProcessorParameter*> moved;
    for (auto* p : processor.getParameters())
        if (moved.size() < 5 && p->isAutomatable() && ! p->isDiscrete() && ! p->isMetaParameter())
        {
            p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.25f : 0.75f);
            moved.add (p);
        }
    pump (300);
    wwd::test::renderSecond (*edit);   // a VST3 takes a moved control in as it plays; in the app it always is
    pump (100);
    plugin->flushPluginStateToValueTree();
    auto copy = plugin->state.createCopy();
    te::EditItemID::remapIDs (copy, nullptr, *edit);
    auto again = edit->getPluginCache().createNewPlugin (copy);
    auto* second = dynamic_cast<te::ExternalPlugin*> (again.get());
    if (second == nullptr)
        return "didn't open from saved settings";
    wwd::insertDevice (*track, again);
    for (int i = 0; i < 100 && second->isInitialisingAsync(); ++i)
        pump (50);
    if (second->getAudioPluginInstance() == nullptr)
        return "didn't open from saved settings: " + second->getLoadError();
    pump (300);
    wwd::test::renderSecond (*edit);   // and some read their settings back only once they play
    pump (300);
    juce::StringArray lost;
    for (auto* p : moved)
        if (auto* q = second->getAudioPluginInstance()->getParameters()[p->getParameterIndex()]; std::abs (q->getValue() - p->getValue()) > 0.02f)
            lost.add (p->getName (30) + " " + p->getText (p->getValue(), 20) + " came back " + q->getText (q->getValue(), 20));

    if (! lost.isEmpty())   // ours or its own? The same settings read by the plugin alone, and whether it saved the move at all
    {
        processor.getStateInformation (after);
        juce::String error;
        auto alone = engine.getPluginManager().pluginFormatManager.createPluginInstance (description, 48000.0, 512, error);
        int kept = 0;
        if (alone != nullptr)
        {
            alone->prepareToPlay (48000.0, 512);
            alone->setStateInformation (after.getData(), (int) after.getSize());
            juce::AudioBuffer<float> buffer (std::max (2, std::max (alone->getTotalNumInputChannels(), alone->getTotalNumOutputChannels())), 512);
            juce::MidiBuffer midi;
            for (int i = 0; i < 50; ++i)
            {
                buffer.clear();
                alone->processBlock (buffer, midi);
            }
            pump (300);
            for (auto* p : moved)
                kept += std::abs (alone->getParameters()[p->getParameterIndex()]->getValue() - p->getValue()) <= 0.02f ? 1 : 0;
        }
        lost.add ("[alone it keeps " + juce::String (kept) + " of " + juce::String (moved.size())
                  + (before == after ? "; its saved settings don't change when the controls do]" : "]"));
    }

    if (! processor.hasEditor())
        return lost.isEmpty() ? juce::String() : "settings changed: " + lost.joinIntoString (", ");
    const std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditorIfNeeded());
    if (editor == nullptr || editor->getWidth() < 10 || editor->getHeight() < 10)
        return "its editor didn't open";
    pump (300);
    return lost.isEmpty() ? juce::String() : "settings changed: " + lost.joinIntoString (", ");
}
} // namespace

int checkPluginFile (const juce::File& file)
{
    wwd::test::TestEngine t;
    juce::OwnedArray<juce::PluginDescription> found;
    auto& formats = t.engine.getPluginManager().pluginFormatManager;
    for (auto* format : formats.getFormats())
        if (format->fileMightContainThisPluginType (file.getFullPathName()))
            format->findAllTypesForFile (found, file.getFullPathName());
    if (found.isEmpty())
    {
        std::cout << "BAD: " << file.getFileName() << ": nothing in it could be read" << std::endl;
        return 1;
    }
    for (auto* description : found)
        t.engine.getPluginManager().knownPluginList.addType (*description);   // as a scan leaves it: Tracktion looks a plugin up there
    int bad = 0;
    for (auto* description : found)
    {
        const auto problem = check (t.engine, *description);
        std::cout << (problem.isEmpty() ? "OK: " : "BAD: ") << description->name << " (" << description->manufacturerName << ")"
                  << (problem.isEmpty() ? juce::String() : ": " + problem) << std::endl;
        bad += problem.isEmpty() ? 0 : 1;
    }
    return bad > 0 ? 1 : 0;
}
