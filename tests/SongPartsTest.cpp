#include "engine/Automation.h"
#include "engine/Beat.h"
#include "engine/Bounce.h"
#include "engine/Notes.h"
#include "engine/Presets.h"
#include "engine/Racks.h"
#include "engine/SongParts.h"
#include "engine/Tracks.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;

class SongPartsTest final : public juce::UnitTest
{
public:
    SongPartsTest() : UnitTest ("Parts of another song (song-parts.md)", "WorldsWorstDAW") {}

    void runTest() override
    {
        using Kind = wwd::SongPart::Kind;
        wwd::test::TestEngine t;
        const auto seconds = [] (double s) { return te::TimePosition::fromSeconds (s); };
        const auto stock = [] (te::Edit& edit, const juce::String& name) -> te::Plugin::Ptr
        {
            for (const auto& device : wwd::stockDevices())
                if (name == device.name)
                    return wwd::createStock (edit, device.type);
            return nullptr;
        };

        // The other song, at 120: a drum track with a sound and a guitar in a group, keys sent to a reverb bus and
        // ducked by the drums, with a rack, a macro and automation.
        const auto fileA = t.folder.getChildFile ("A").getChildFile ("A.wwdsong");
        const auto tone = t.folder.getChildFile ("tone.wav");
        wwd::test::writeTone (tone);
        {
            wwd::Song a (t.engine, fileA);
            auto& edit = a.getEdit();
            for (auto* track : te::getAudioTracks (edit))
                wwd::deleteTracks (edit, { track });
            auto* drums = wwd::addBeatTrack (edit);
            drums->setName ("Drums");
            expect (wwd::dropSamples (*drums, { tone }, wwd::rowsOf (*drums)[0]).isEmpty());
            auto* guitar = wwd::addAudioTrack (edit);
            guitar->setName ("Guitar");
            expect (wwd::dropAudioClips (edit, guitar, seconds (2.0), { tone }).isEmpty());
            auto* keys = wwd::addMidiTrack (edit, stock (edit, "Synth"));
            keys->setName ("Keys");
            auto* filter = wwd::insertDevice (*keys, stock (edit, "Filter"));
            const auto rack = wwd::makeRack (*keys, { filter });
            wwd::modulate (wwd::addMacro (*keys, rack), *filter->getAutomatableParameters()[0], 0.5f);
            auto* clip = wwd::addClip (*keys, { seconds (1.0), seconds (3.0) });   // beats 2 to 6
            clip->setName ("Riff");
            wwd::ClipNotes (*clip).add ({ 0, 1.0, 1.0, 64, 100 });
            auto* volume = wwd::faderOf (*keys)->volParam.get();
            wwd::ParameterLane (*volume).add ({ 1.0, 0.25f, 0.0f, false });
            wwd::ParameterLane (*volume).add ({ 2.0, 0.75f, 0.0f, false });
            wwd::showLane (*volume);
            auto* reverb = wwd::addBus (edit);
            reverb->setName ("Reverb");
            wwd::addSend (*keys, *reverb);
            auto* comp = wwd::insertDevice (*keys, stock (edit, "Compressor"));
            wwd::setSidechain (*comp, drums);
            wwd::toggleSolo (*keys);
            wwd::groupTracks (edit, { drums, guitar })->setName ("Band");
            expect (a.save());
        }

        const auto listed = wwd::listSong (t.engine, wwd::readSong (t.engine, fileA), fileA);
        const auto partOf = [&] (const juce::String& name)
        {
            for (const auto& track : listed.tracks)
                if (track.part.name == name)
                    return track;
            return wwd::SongListing::Track();
        };

        beginTest ("The listing: tracks with their devices and clips; a file that isn't a song is no list");
        {
            juce::StringArray names;
            for (const auto& track : listed.tracks)
                names.add (track.part.name);
            expectEquals (names.joinIntoString (" "), juce::String ("Band Drums Guitar Keys Reverb"));
            const auto keys = partOf ("Keys");
            juce::StringArray devices;
            for (const auto& d : keys.devices)
                devices.add (d.name);
            expectEquals (devices.joinIntoString (" "), juce::String ("Keys Synth Filter Compressor"));   // the whole chain first
            expect (keys.devices[0].kind == Kind::chain);
            expectEquals ((int) keys.clips.size(), 1);
            expect (keys.clips[0].isMidi && keys.clips[0].name == "Riff");
            expectWithinAbsoluteError (keys.clips[0].beats, 4.0, 1.0e-6);
            expect (partOf ("Guitar").clips[0].audio.existsAsFile());
            const auto back = wwd::SongPart::fromDrag (keys.clips[0].toDrag());
            expect (back.has_value() && back->item == keys.clips[0].item && back->song == fileA && back->isMidi);
            expect (! wwd::SongPart::fromDrag (juce::Array<juce::var> { "a path" }).has_value());
            const auto junk = t.folder.getChildFile ("junk.wwdsong");
            junk.replaceWithText ("not a song");
            expect (wwd::listSong (t.engine, wwd::readSong (t.engine, junk), junk).tracks.empty());
        }

        wwd::Song b (t.engine, t.folder.getChildFile ("B").getChildFile ("B.wwdsong"));   // at 60: a beat is twice as long
        auto& edit = b.getEdit();
        edit.tempoSequence.getTempo (0)->setBpm (60.0);
        const auto before = te::getAudioTracks (edit).size();
        juce::String problem;

        beginTest ("A track alone: its bars, sounds, rack, macro and automation come; what it pointed at stays behind");
        {
            edit.getUndoManager().beginNewTransaction();
            const auto made = wwd::bringTracks (edit, partOf ("Keys").part, problem);
            expectEquals (problem, juce::String());
            expectEquals (made.size(), 1);
            expectEquals (te::getAudioTracks (edit).size(), before + 1);
            auto& keys = *made[0];
            expect (wwd::kindOf (keys) == wwd::TrackKind::midi && ! wwd::isSoloed (keys));
            expect (wwd::outputOf (keys) == nullptr && wwd::sendsOf (keys).isEmpty());
            const auto chain = wwd::deviceChain (keys);
            expectEquals (chain.size(), 3);
            expect (wwd::sidechainOf (*chain[2]) == nullptr);
            expectEquals ((int) wwd::racksOf (keys).size(), 1);
            if (chain.size() != 3 || wwd::racksOf (keys).empty())
                return;
            expect (wwd::rackOf (*chain[1]) == wwd::racksOf (keys)[0]);
            const auto moved = wwd::modulationsOf (*chain[1]->getAutomatableParameters()[0]);
            expectEquals ((int) moved.size(), 1);
            expect (! moved.empty() && wwd::rackOf (moved[0].source) == wwd::racksOf (keys)[0].id());
            const auto time = keys.getClips()[0]->getEditTimeRange();
            expectWithinAbsoluteError (time.getStart().inSeconds(), 2.0, 1.0e-6);   // still beat 2
            expectWithinAbsoluteError (time.getEnd().inSeconds(), 6.0, 1.0e-6);
            auto* volume = wwd::faderOf (keys)->volParam.get();
            expectWithinAbsoluteError (volume->getCurve().getPointTime (1).inSeconds(), 4.0, 1.0e-6);
            expect (wwd::shownLanes (keys).contains (volume));
            wwd::undo (edit);
            expectEquals (te::getAudioTracks (edit).size(), before);
        }

        beginTest ("A group brings its tracks, and the whole song its routes, all pointing at the new tracks");
        {
            edit.getUndoManager().beginNewTransaction();
            auto* own = wwd::addBus (edit);   // has the number the other song's bus had
            const auto made = wwd::bringTracks (edit, partOf ("Band").part, problem);
            expectEquals (made.size(), 3);
            expect (wwd::isGroup (*made[0]) && wwd::groupOf (*made[1]) == made[0] && wwd::outputOf (*made[2]) == made[0]);
            auto* sampler = wwd::rowsOf (*made[1])[0];
            expect (wwd::songFolder (edit).getChildFile (sampler->getSamplePath()).existsAsFile());
            auto* audio = dynamic_cast<te::AudioClipBase*> (made[2]->getClips()[0]);
            expect (audio != nullptr && audio->getSourceFileReference().getFile().isAChildOf (wwd::songFolder (edit)));
            expectWithinAbsoluteError (audio->getPosition().getStart().inSeconds(), 4.0, 1.0e-6);
            expectWithinAbsoluteError (audio->getPosition().getLength().inSeconds(), 1.0, 1.0e-3);   // audio keeps its speed

            auto whole = partOf ("Band").part;
            whole.kind = Kind::song;
            const auto all = wwd::bringTracks (edit, whole, problem);
            expectEquals (all.size(), 5);
            expectEquals (problem, juce::String());
            const auto sends = wwd::sendsOf (*all[3]);
            expect (sends.size() == 1 && wwd::busOf (*sends[0]) == all[4] && all[4] != own);
            expect (wwd::sidechainOf (*wwd::deviceChain (*all[3])[2]) == all[1]);
            std::set<juce::String> ids;
            int count = 0;
            for (auto* track : te::getAudioTracks (edit))
            {
                ids.insert (track->itemID.toString());
                for (auto* plugin : track->pluginList)
                    ids.insert (plugin->itemID.toString()), ++count;
                ++count;
            }
            expectEquals ((int) ids.size(), count);
            expect (b.save());
            wwd::Song again (t.engine, b.getFile());
            const auto tracks = te::getAudioTracks (again.getEdit());
            expect (wwd::outputOf (*tracks[tracks.size() - 3]) == tracks[tracks.size() - 5]);   // the last one brought's guitar, into its group
        }

        beginTest ("A clip onto a track keeps its beats; onto none, it brings its devices; it doesn't go where it doesn't fit");
        {
            const auto riff = partOf ("Keys").clips[0];
            auto* midi = wwd::addMidiTrack (edit, {});
            auto* clip = dynamic_cast<te::MidiClip*> (wwd::bringClip (edit, riff, midi, seconds (3.0), problem));
            expect (clip != nullptr);
            expectWithinAbsoluteError (clip->getPosition().getStart().inSeconds(), 3.0, 1.0e-6);
            expectWithinAbsoluteError (clip->getPosition().getLength().inSeconds(), 4.0, 1.0e-6);
            expectWithinAbsoluteError (wwd::ClipNotes (*clip).notes()[0].start, 1.0, 1.0e-6);

            const auto count = te::getAudioTracks (edit).size();
            auto* alone = wwd::bringClip (edit, riff, nullptr, seconds (8.0), problem);
            expect (alone != nullptr);
            expectEquals (te::getAudioTracks (edit).size(), count + 1);
            expectWithinAbsoluteError (alone->getPosition().getStart().inSeconds(), 8.0, 1.0e-6);
            expectWithinAbsoluteError (alone->getPosition().getLength().inSeconds(), 4.0, 1.0e-6);
            auto* track = alone->getTrack();
            expectEquals (wwd::deviceChain (*track).size(), 3);
            expectEquals (wwd::faderOf (*track)->volParam->getCurve().getNumPoints(), 0);   // other bars' automation

            expectEquals (problem, juce::String());
            expect (wwd::bringClip (edit, partOf ("Guitar").clips[0], midi, seconds (0.0), problem) == nullptr);
            expect (problem.isNotEmpty());
            problem.clear();
        }

        beginTest ("Devices come as presets: one, a chain with its rack, a drum track's as a kit");
        {
            const auto folder = t.folder.getChildFile ("parts");
            const auto keys = partOf ("Keys");
            const auto one = wwd::presetOf (t.engine, keys.devices[2], folder, problem);
            expect (wwd::readPreset (one).types == juce::StringArray (wwd::deviceChain (*wwd::addMidiTrack (edit, stock (edit, "Filter")))[0]->getPluginType()));
            const auto chain = wwd::presetOf (t.engine, keys.devices[0], folder, problem);
            auto* made = wwd::addTrackFromPreset (edit, chain, problem);
            expect (made != nullptr && wwd::deviceChain (*made).size() == 3 && wwd::racksOf (*made).size() == 1);
            auto kit = partOf ("Drums").devices[0];
            kit.kind = Kind::chain;
            const auto kitFile = wwd::presetOf (t.engine, kit, folder, problem);
            expect (wwd::readPreset (kitFile).isKit);
            expect (! wwd::readPreset (wwd::presetOf (t.engine, partOf ("Drums").devices.back(), folder, problem)).isKit);
            expectEquals (problem, juce::String());
        }

        beginTest ("The other song's file is never written, and a part gone since it was listed says so");
        {
            const auto was = fileA.loadFileAsString();
            auto gone = partOf ("Keys").part;
            gone.track = te::EditItemID::fromRawID (999999);
            expect (wwd::bringTracks (edit, gone, problem).isEmpty() && problem.contains ("isn't in A any more"));
            expectEquals (fileA.loadFileAsString(), was);
            expect (! fileA.getSiblingFile ("A.wwdsong.autosave").existsAsFile());
        }

        beginTest ("A sound that's gone is missing here too, never this song's by the same name; a plugin's control isn't renamed");
        {
            problem.clear();
            const auto fileC = t.folder.getChildFile ("C").getChildFile ("C.wwdsong");
            juce::String path, deviceID, itemLikeControl;
            {
                wwd::Song c (t.engine, fileC);
                auto& other = c.getEdit();
                auto* track = wwd::addAudioTrack (other);
                track->setName ("Voice");
                expect (wwd::dropAudioClips (other, track, seconds (0.0), { tone }).isEmpty());
                path = track->getClips()[0]->state[te::IDs::source].toString();
                auto* drums = wwd::addBeatTrack (other);
                drums->setName ("Beat");
                expect (wwd::dropSamples (*drums, { tone }, wwd::rowsOf (*drums)[0]).isEmpty());
                // A lane for a plugin's control whose name is a number one of the song's items has, and one of a device not on the track.
                deviceID = wwd::faderOf (*track)->itemID.toString();
                itemLikeControl = track->itemID.toString();
                track->state.setProperty ("wwdLanes", deviceID + ":" + itemLikeControl + "|999999:volume", nullptr);
                expect (c.save());
            }
            const auto gone = fileC.getSiblingFile (path);
            expect (gone.existsAsFile() && gone.deleteFile());
            const auto decoy = b.getFile().getSiblingFile (path);
            decoy.getParentDirectory().createDirectory();
            wwd::test::writeTone (decoy);

            const auto listing = wwd::listSong (t.engine, wwd::readSong (t.engine, fileC), fileC);
            for (const auto& track : listing.tracks)
            {
                if (track.part.name == "Voice")
                {
                    const auto made = wwd::bringTracks (edit, track.part, problem);
                    expect (made.size() == 1 && problem.isNotEmpty());
                    auto* audio = dynamic_cast<te::AudioClipBase*> (made[0]->getClips()[0]);
                    expect (audio != nullptr && ! audio->getSourceFileReference().getFile().existsAsFile());
                    expectEquals (made[0]->state["wwdLanes"].toString(), wwd::faderOf (*made[0])->itemID.toString() + ":" + itemLikeControl);
                }
                if (track.part.name == "Beat")
                {
                    problem.clear();
                    auto kit = track.part;
                    kit.kind = Kind::chain;
                    const auto preset = wwd::presetOf (t.engine, kit, t.folder.getChildFile ("missing"), problem);
                    expect (wwd::readPreset (preset).isKit && problem.isNotEmpty());   // the rest of the kit, and what's missing
                }
            }
        }
    }
};

SongPartsTest songPartsTest;
} // namespace
