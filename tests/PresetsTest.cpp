#include "TestEngine.h"
#include "engine/Beat.h"
#include "engine/Browser.h"
#include "engine/DrumSounds.h"
#include "engine/Presets.h"
#include "engine/Song.h"

namespace te = tracktion;

namespace
{
class PresetsTest final : public juce::UnitTest
{
public:
    PresetsTest() : UnitTest ("Presets and drum kits", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        const auto song = t.folder.getChildFile ("Song").getChildFile ("Song.tracktionedit");
        song.getParentDirectory().createDirectory();
        auto edit = te::createEmptyEdit (t.engine, song);
        const wwd::PresetFolders folders (t.engine);
        const auto create = [&] (const juce::String& type) { return edit->getPluginCache().createNewPlugin (type, {}); };

        beginTest ("Every stock preset names real controls, in range, and every device but a few has one");
        {
            wwd::writeStockSounds (folders.stock);
            // An install with an older app's sounds gets the new ones.
            const auto one = folders.stock.getChildFile ("Presets/Wavetable").findChildFiles (juce::File::findFiles, false)[0];
            one.deleteFile();
            folders.stock.getChildFile ("version.txt").replaceWithText ("1");
            wwd::writeStockSounds (folders.stock);
            expect (one.existsAsFile());
            for (const auto& device : wwd::stockDevices())
            {
                auto plugin = create (device.type);
                for (const auto& file : folders.stockFor (*plugin))
                {
                    const auto values = juce::JSON::parse (file)["devices"][0]["values"];
                    for (const auto& value : values.getDynamicObject()->getProperties())
                    {
                        auto param = plugin->getAutomatableParameterByID (value.name.toString());
                        expect (param != nullptr, file.getFileName() + ": " + value.name.toString());
                        if (param != nullptr)
                            expect (param->getValueRange().contains ((float) value.value) || juce::approximatelyEqual (param->getValueRange().getEnd(), (float) value.value),
                                    file.getFileName() + ": " + value.name.toString());
                    }
                    expectEquals (wwd::applyPreset (*plugin, file), juce::String());
                }
            }
            expect (folders.stockFor (*create ("wwdSynth")).size() >= 16);
        }

        beginTest ("Every instrument preset is heard, and one note never clips");
        {
            for (const auto* type : { "wwdSynth", "wwdWavetable", "wwdKeys" })
            {
                auto plugin = create (type);
                for (const auto& file : folders.stockFor (*plugin))
                {
                    wwd::applyPreset (*plugin, file);
                    plugin->initialise ({ te::TimePosition(), 48000.0, 512 });
                    float peak = 0.0f;
                    for (int block = 0; block < 200; ++block)
                    {
                        juce::AudioBuffer<float> audio (2, 512);
                        audio.clear();
                        te::MidiMessageArray midi;
                        if (block == 0)
                            midi.addMidiMessage (juce::MidiMessage::noteOn (1, 48, 1.0f), 0.0, {});
                        const auto from = te::TimePosition::fromSamples (block * 512, 48000.0);
                        plugin->applyToBuffer ({ &audio, juce::AudioChannelSet::stereo(), 0, 512, &midi, 0.0,
                                                 { from, te::TimePosition::fromSamples ((block + 1) * 512, 48000.0) }, true, false, false, false });
                        peak = std::max (peak, audio.getMagnitude (0, 512));
                    }
                    expect (peak > 0.03f && peak < 1.0f, file.getFileNameWithoutExtension() + " peaks at " + juce::String (peak, 3));
                }
            }
        }

        beginTest ("Save, change, put back: the values return, and undo returns the change");
        {
            auto* track = te::getAudioTracks (*edit)[0];
            auto* delay = wwd::insertDevice (*track, create ("wwdDelay"));
            const auto feedback = delay->getAutomatableParameterByID ("feedback");
            wwd::setValue (*feedback, 77.0f);
            juce::String problem;
            const auto file = wwd::saveDevicePreset (*delay, "Mine / odd: name", problem);
            expect (problem.isEmpty() && file.existsAsFile(), problem);
            expect (wwd::saveDevicePreset (*delay, "Mine / odd: name", problem) != file);   // a second never replaces the first
            expectEquals (folders.mineFor (*delay).size(), 2);

            edit->getUndoManager().beginNewTransaction();
            wwd::setValue (*feedback, 10.0f);
            edit->getUndoManager().beginNewTransaction();
            expectEquals (wwd::applyPreset (*delay, file), juce::String());
            expectWithinAbsoluteError (feedback->getCurrentValue(), 77.0f, 0.01f);
            wwd::undo (*edit);
            expectWithinAbsoluteError (feedback->getCurrentValue(), 10.0f, 0.01f);
            expect (wwd::applyPreset (*create ("wwdReverb"), file).isNotEmpty());   // another device's
        }

        beginTest ("A chain: saved from one track, dropped on another, in order");
        {
            auto* from = wwd::addMidiTrack (*edit, create ("wwdSynth"));
            wwd::insertDevice (*from, create ("wwdChorus"));
            wwd::insertDevice (*from, create ("wwdArp"));
            juce::String problem;
            const auto file = wwd::savePreset (wwd::deviceChain (*from), folders.mine.getChildFile ("Chains"), "Chain", problem);
            auto* to = wwd::addMidiTrack (*edit, create ("wwdKeys"));
            expect (wwd::takesPreset (*to, file) && ! wwd::takesPreset (*te::getAudioTracks (*edit)[0], file));
            expectEquals (wwd::dropPreset (*to, file), juce::String());
            juce::StringArray names;
            for (auto* plugin : wwd::deviceChain (*to))
                names.add (plugin->getName());
            expectEquals (names.joinIntoString (" "), juce::String ("Arpeggiator Synth Chorus"));
        }

        beginTest ("Kits: a new track from one, then another kit under the same rows keeps their level");
        {
            const auto kit = [&] (const char* name) { return folders.stock.getChildFile ("Drum kits").getChildFile (juce::String (name) + wwd::presetExtension); };
            juce::String problem;
            auto* track = wwd::addTrackFromPreset (*edit, kit ("Deep"), problem);
            expect (track != nullptr && problem.isEmpty(), problem);
            expectEquals (wwd::rowsOf (*track).size(), 10);
            auto* kick = wwd::rowFor (*track, 36);
            expectEquals (kick->getSampleName(), juce::String ("Kick"));
            const auto before = kick->getSamplePath();
            wwd::setValue (*kick->volume, -5.0f);
            expectEquals (wwd::dropPreset (*track, kit ("Punch")), juce::String());
            expect (kick->getSamplePath() != before && wwd::rowFor (*track, 49) != nullptr);
            expectWithinAbsoluteError (kick->volume->getCurrentValue(), -5.0f, 0.01f);

            const auto mine = wwd::savePreset (wwd::deviceChain (*track), folders.mine.getChildFile ("Drum kits"), "Kit", problem);
            const auto one = wwd::saveDevicePreset (*kick, "One", problem);
            expect (! wwd::readPreset (one).isKit && wwd::presetFits (*kick, one));   // a row saved by itself is a Sampler preset
            const auto devices = wwd::deviceChain (*track).size();
            wwd::insertDevice (*track, create ("wwdReverb"));
            const auto wet = wwd::savePreset (wwd::deviceChain (*track), folders.mine.getChildFile ("Drum kits"), "Wet", problem);
            wwd::dropPreset (*track, wet);
            expectEquals (wwd::deviceChain (*track).size(), devices + 1);
            expectEquals (wwd::deviceChain (*wwd::addTrackFromPreset (*edit, wet, problem)).size(), devices + 1);

            wwd::songFolder (*edit).getChildFile (kick->getSamplePath()).deleteFile();
            const auto broken = wwd::saveDevicePreset (*kick, "Broken", problem);
            expect (broken == juce::File() && problem.isNotEmpty() && ! one.getSiblingFile ("Broken.wwdpreset").exists());
            problem = {};
            expect (wwd::readPreset (mine).isKit && mine.getSiblingFile ("Samples").getNumberOfChildFiles (juce::File::findFiles) >= 10);
        }

        beginTest ("Drums: every hit is heard at its level, ends quietly, and is the same every time");
        {
            for (const auto& kit : wwd::drums::kits())
                for (const auto& hit : kit.hits)
                {
                    const auto a = wwd::drums::render (hit);
                    const auto n = a.getNumSamples();
                    expectWithinAbsoluteError (a.getMagnitude (0, n), hit.peak, 0.01f);
                    expect (a.getMagnitude (n - 100, 100) < 0.02f, juce::String (kit.name) + " " + hit.name);
                    expect (std::equal (a.getReadPointer (0), a.getReadPointer (0) + n, wwd::drums::render (hit).getReadPointer (0)));
                }
        }

        beginTest ("The browser: the built-in places stay first and aren't saved; presets are listed and found");
        {
            const juce::Array<juce::File> builtIn { folders.stock, folders.mine };
            const auto own = t.folder.getChildFile ("Own");
            {
                wwd::Places places (*t.storage, builtIn);
                places.add (own);
                places.move (2, -1);
                places.remove (0);
                expect (places.getFolders() == juce::Array<juce::File> { folders.stock, folders.mine, own });
                expect (places.first() == own);
            }
            expect (wwd::Places (*t.storage).getFolders() == juce::Array<juce::File> { own });
            const auto index = std::make_shared<const wwd::PlaceIndex> (wwd::indexPlace (folders.stock));
            expect (wwd::search ({ index }, "warm pad").total == 1);
        }
    }
};

const PresetsTest presetsTest;
} // namespace
