#include "engine/Song.h"
#include "TestEngine.h"

// Roadmap 11.20 (docs/systems/portability.md). A song written on one OS opens identically on the other. CI runs this on
// both OSes; "the other OS's song" is a fixture written the way that OS writes it (tests/data/windows-song.wwdsong,
// mac-song.wwdsong), so each job proves it opens the other's files.
namespace
{
namespace te = tracktion;

constexpr const char* songName = "Portable";
const juce::String stateBlob = "AAECAwQFBgc=";   // what a plugin saved: must come back byte for byte, found or missing

juce::PluginDescription plugin (const juce::String& path)
{
    auto d = wwd::test::missingInstrument();
    d.fileOrIdentifier = path;
    return d;
}

class PortabilityTest final : public juce::UnitTest
{
public:
    PortabilityTest() : UnitTest ("Portability: songs move between Windows and macOS", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        const bool onMac = juce::SystemStats::getOperatingSystemType() == juce::SystemStats::MacOSX;
        const juce::String installed = onMac ? "/Library/Audio/Plug-Ins/VST3/Gone Synth.vst3"
                                             : "C:/Program Files/Common Files/VST3/Gone Synth.vst3";
        const auto folder = t.folder.getChildFile ("Songs").getChildFile (songName);
        const auto file = folder.getChildFile (juce::String (songName) + wwd::Song::extension);
        double rms = 0.0, peak = 0.0;

        beginTest ("Save, Save a copy and autosave name no folder, drive, user or backslash");
        {
            wwd::Song song (t.engine, file);
            auto& edit = song.getEdit();
            const auto tone = song.getAssetsFolder().getChildFile ("tone.wav");
            wwd::test::writeTone (tone);
            auto tracks = te::getAudioTracks (edit);
            edit.tempoSequence.getTempo (0)->setBpm (97.0);
            expect (te::insertWaveClip (*tracks[0], "tone", tone,
                                        te::ClipPosition { te::TimeRange (te::TimePosition::fromSeconds (2.0),
                                                                          te::TimeDuration::fromSeconds (0.75)) },
                                        te::DeleteExistingClips::no) != nullptr);

            auto* volume = tracks[0]->getVolumePlugin();
            volume->volParam->getCurve().addPoint (te::TimePosition::fromSeconds (0.0), 0.5f, 0.0f);
            volume->volParam->getCurve().addPoint (te::TimePosition::fromSeconds (3.0), 0.9f, 0.0f);

            const auto imported = wwd::importSample (edit, tone);
            auto sampler = edit.getPluginCache().createNewPlugin (wwd::SamplerPlugin::xmlTypeName, {});
            dynamic_cast<wwd::SamplerPlugin&> (*sampler).setSample (imported.path, "tone");
            tracks[1]->pluginList.insertPlugin (sampler, 0, nullptr);

            auto instrument = wwd::createHosted (edit, plugin (installed));
            instrument->state.setProperty (te::IDs::state, stateBlob, nullptr);
            expect (wwd::addMidiTrack (edit, instrument) != nullptr);

            expect (song.save());
            expectPortable (file.loadFileAsString(), t.folder);

            edit.markAsChanged();
            song.autosave();
            expectPortable (file.getSiblingFile (file.getFileName() + ".autosave").loadFileAsString(), t.folder);

            const auto copy = t.folder.getChildFile ("Copy").getChildFile ("Copy.wwdsong");
            expect (song.saveAs (copy) && copy.existsAsFile());
            expectPortable (copy.loadFileAsString(), t.folder);

            const auto reading = wwd::test::renderSecond (edit);
            rms = reading.getRMSLevel (0, 0, 48000);
            peak = reading.getMagnitude (0, 0, 48000);
            expect (peak > 0.01, "the test song makes sound");
        }

        beginTest ("It opens identically after the folder moves");
        {
            const auto moved = t.folder.getChildFile ("Elsewhere").getChildFile ("Renamed Folder");
            expect (folder.copyDirectoryTo (moved));
            openAndCheck (t.engine, moved.getChildFile (file.getFileName()), installed);
            const auto reading = renderOf (t.engine, moved.getChildFile (file.getFileName()));
            expectWithinAbsoluteError ((double) reading.getRMSLevel (0, 0, 48000), rms, 1e-4);
            expectWithinAbsoluteError ((double) reading.getMagnitude (0, 0, 48000), peak, 1e-4);
        }

        beginTest ("A plugin this machine doesn't have keeps its name and settings, and saves back portable");
        {
            engineWithout (t.engine);
            const auto moved = t.folder.getChildFile ("Elsewhere").getChildFile ("Renamed Folder").getChildFile (file.getFileName());
            {
                wwd::Song song (t.engine, moved);
                auto* external = dynamic_cast<te::ExternalPlugin*> (wwd::deviceChain (*te::getAudioTracks (song.getEdit()).getLast()).getFirst());
                expect (external != nullptr && external->desc.name == "Gone Synth");
                expect (external != nullptr && external->state[te::IDs::state].toString() == stateBlob);
                song.getEdit().markAsChanged();
                expect (song.save());
            }
            expectPortable (moved.loadFileAsString(), t.folder);
            expect (moved.loadFileAsString().contains (stateBlob), "the settings are still in the file");
        }

        for (const auto* fixture : { "windows-song.wwdsong", "mac-song.wwdsong" })
        {
            beginTest (juce::String ("The song as the other OS wrote it opens and saves portable: ") + fixture);
            const auto dir = t.folder.getChildFile (fixture + juce::String (".d"));
            const auto song = dir.getChildFile ("Song.wwdsong");
            wwd::test::writeTone (dir.getChildFile ("assets/tone.wav"));
            wwd::test::writeTone (dir.getChildFile ("assets/samples/tone.wav"));
            expect (juce::File (WWD_TEST_DATA).getChildFile (fixture).copyFileTo (song));
            openAndCheck (t.engine, song, installed, true);
        }
    }

private:
    void expectPortable (const juce::String& text, const juce::File& testFolder)
    {
        expect (! text.containsChar ('\\'), "a backslash is Windows-only");
        expect (! text.containsIgnoreCase (testFolder.getFullPathName()), "an absolute path is machine-specific");
        expect (! text.containsIgnoreCase ("modifiedBy"), "the login name of whoever saved it is machine-specific");
        for (auto drive = 'A'; drive <= 'Z'; ++drive)
            expect (! text.contains (juce::String::charToString (drive) + ":/"), "a drive letter is Windows-only");
        expect (! text.contains ("/Library/") && ! text.contains ("/Users/"), "a Mac folder is machine-specific");
        expect (! text.contains ("Program Files"), "a plugin's install folder is machine-specific");
        expect (text.contains ("filename=\"Gone Synth.vst3\""), "a plugin is saved by its bundle name");
    }

    static void engineWithout (te::Engine& engine) { engine.getPluginManager().knownPluginList.clear(); }

    static juce::AudioBuffer<float> renderOf (te::Engine& engine, const juce::File& songFile)
    {
        wwd::Song song (engine, songFile);
        return wwd::test::renderSecond (song.getEdit());
    }

    /** Opens `songFile` on a machine whose copy of the plugin is at `installed`: the song finds its audio, sample,
        automation and the plugin (by name, whatever path or ID the saving OS wrote), and saves portable. */
    void openAndCheck (te::Engine& engine, const juce::File& songFile, const juce::String& installed, bool saveToo = false)
    {
        engine.getPluginManager().knownPluginList.clear();
        engine.getPluginManager().knownPluginList.addType (plugin (installed));

        wwd::Song song (engine, songFile);
        auto& edit = song.getEdit();
        expectEquals (song.getLoadError(), juce::String());
        expectWithinAbsoluteError (edit.tempoSequence.getTempo (0)->getBpm(), 97.0, 1e-9);

        const auto tracks = te::getAudioTracks (edit);
        auto* clip = dynamic_cast<te::WaveAudioClip*> (tracks[0]->getClips()[0]);
        expect (clip != nullptr);
        if (clip == nullptr)
            return;

        expectWithinAbsoluteError (clip->getPosition().getStart().inSeconds(), 2.0, 1e-6);
        expectWithinAbsoluteError (clip->getPosition().getLength().inSeconds(), 0.75, 1e-6);
        expect (clip->getCurrentSourceFile() == songFile.getSiblingFile ("assets").getChildFile ("tone.wav"));
        expect (clip->getCurrentSourceFile().existsAsFile(), "the clip finds its audio");
        expectEquals (tracks[0]->getVolumePlugin()->volParam->getCurve().getNumPoints(), 2);

        auto* sampler = tracks[1]->pluginList.getPluginsOfType<wwd::SamplerPlugin>().getFirst();
        expect (sampler != nullptr && sampler->getSamplePath() == "assets/samples/tone.wav");

        auto* external = dynamic_cast<te::ExternalPlugin*> (wwd::deviceChain (*tracks.getLast()).getFirst());
        expect (external != nullptr);
        if (external != nullptr)
        {
            expectEquals (external->desc.fileOrIdentifier, installed, "the plugin is found where this machine keeps it");
            expectEquals (external->state[te::IDs::state].toString(), stateBlob, "its settings survive");
        }

        if (saveToo)
        {
            edit.markAsChanged();
            expect (song.save());
            expectPortable (songFile.loadFileAsString(), songFile.getParentDirectory());
        }
    }
};

static PortabilityTest portabilityTest;
} // namespace
