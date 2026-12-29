#include "engine/Beat.h"
#include "engine/Mixer.h"
#include "engine/Notes.h"
#include "engine/Session.h"
#include "engine/Song.h"
#include "engine/Timeline.h"
#include "engine/Transport.h"
#include "PluginCheck.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
using namespace wwd;

te::TimePosition at (double s) { return te::TimePosition::fromSeconds (s); }
te::TimeRange range (double from, double to) { return { at (from), at (to) }; }

te::WaveAudioClip* addAudio (te::AudioTrack& track, const juce::File& file, te::TimeRange r)
{
    return te::insertWaveClip (track, file.getFileNameWithoutExtension(), file, { r, {} }, te::DeleteExistingClips::no).get();
}

class TakesTest final : public juce::UnitTest
{
public:
    TakesTest() : UnitTest ("Takes: loop recording, punch, comping, adding notes", "WorldsWorstDAW") {}

    void runTest() override
    {
        test::TestEngine t;
        comping (t);
        midiPasses (t);
        addingNotes (t);
        capturing (t);
        recording (t);
    }

private:
    void comping (test::TestEngine& t)
    {
        Song song (t.engine, t.folder.getChildFile ("Songs/Comp/Comp.wwdsong"));
        auto& edit = song.getEdit();
        auto& track = *te::getAudioTracks (edit)[0];
        test::writeTone (song.getAssetsFolder().getChildFile ("one.wav"));
        test::writeTone (song.getAssetsFolder().getChildFile ("two.wav"));
        auto* one = addAudio (track, song.getAssetsFolder().getChildFile ("one.wav"), range (0, 1));
        const auto a = takes::keep (track, one->state);
        one->removeFromParent();
        auto* two = addAudio (track, song.getAssetsFolder().getChildFile ("two.wav"), range (0, 1));
        const auto b = takes::keep (track, two->state);
        two->removeFromParent();

        beginTest ("Takes over the same stretch stack in lanes; one beside them goes in the first free lane");
        expectEquals ((int) takes::lanesOf (track).size(), 2);
        expectEquals (takes::nameOf (a) + ", " + takes::nameOf (b), juce::String ("Take 1, Take 2"));
        expect (takes::fileOf (edit, takes::piecesOf (b)[0]).getFileName() == "two.wav");

        beginTest ("Using part of another take cuts it in, lined up, with a crossfade each side");
        takes::useAll (track, a);
        takes::use (track, b, range (0.4, 0.6));
        expectEquals (track.getClips().size(), 3);
        auto* middle = dynamic_cast<te::WaveAudioClip*> (track.getClips()[1]);
        expect (middle != nullptr && middle->getOriginalFile().getFileName() == "two.wav");
        const auto place = middle->getPosition();
        expectWithinAbsoluteError (place.getStart().inSeconds(), 0.395, 1e-6);
        expectWithinAbsoluteError (place.getEnd().inSeconds(), 0.605, 1e-6);
        expectWithinAbsoluteError (place.getOffset().inSeconds(), 0.395, 1e-6);   // the same moment of its recording
        expect (middle->getAutoCrossfade());

        beginTest ("A piece beside one from the same take joins it");
        takes::use (track, b, range (0.6, 0.8));
        expectEquals (track.getClips().size(), 3);
        const auto plays = takes::playing (track, b);
        expect (plays.size() == 1 && std::abs (plays[0].getLength().inSeconds() - 0.41) < 1e-6);
        expectEquals ((int) takes::playing (track, a).size(), 2);

        beginTest ("A tempo change moves a comped piece of audio with its bar, and its take still knows it's playing");
        edit.getUndoManager().beginNewTransaction();
        setTempoAt (edit, at (0), 100.0);
        expectEquals ((int) takes::playing (track, a).size(), 2);
        expectEquals ((int) takes::playing (track, b).size(), 1);
        for (auto* clip : track.getClips())
            expect (takes::holds (track, clip->state));
        undo (edit);

        beginTest ("Taking the whole of the first back leaves one clip");
        takes::useAll (track, a);
        expectEquals (track.getClips().size(), 1);

        beginTest ("Next take and Previous take go round them, from whichever plays most");
        const auto playsAll = [&] (const takes::Lane& lane, const takes::Lane& other) { return takes::playing (track, lane).size() == 1 && takes::playing (track, other).empty(); };
        takes::use (track, b, range (0.4, 0.6));
        takes::useNext (track, 1);
        expect (playsAll (b, a));
        takes::useNext (track, 1);
        expect (playsAll (a, b));
        takes::useNext (track, -1);
        expect (playsAll (b, a));
        takes::useAll (track, a);

        beginTest ("Two pieces of one recording in a lane both play");
        {
            auto& other = *addAudioTrack (edit);
            auto* whole = addAudio (other, song.getAssetsFolder().getChildFile ("one.wav"), range (0, 1));
            auto* second = other.splitClip (*whole, at (0.5));
            const auto lane = takes::keep (other, whole->state);
            takes::keep (other, second->state);
            expectEquals (lane.getNumChildren(), 2);
            whole->removeFromParent();
            second->removeFromParent();
            expectEquals (takes::useAll (other, lane).size(), 2);
            expectEquals (other.getClips().size(), 2);
            deleteTrack (other);
        }

        beginTest ("Takes are saved with the song, and a deleted one comes back with undo");
        edit.getUndoManager().beginNewTransaction();
        takes::remove (track, b);
        expectEquals ((int) takes::lanesOf (track).size(), 1);
        wwd::undo (edit);
        expectEquals ((int) takes::lanesOf (track).size(), 2);
        song.save();
        auto reopened = te::loadEditFromFile (t.engine, song.getFile());
        expectEquals ((int) takes::lanesOf (*te::getAudioTracks (*reopened)[0]).size(), 2);
    }

    void midiPasses (test::TestEngine& t)
    {
        beginTest ("A MIDI recording round a loop is cut into passes, each note in the pass it starts in");
        auto edit = te::createEmptyEdit (t.engine, {});
        auto* track = addMidiTrack (*edit, {});
        // 120 BPM, the loop beats 4 to 8 (2 to 4 s); three passes recorded as one long clip.
        auto* clip = track->insertMIDIClip ("r", range (2.0, 7.0), nullptr).get();
        auto& notes = clip->getSequence();
        const auto note = [&] (int pitch, double beat, double length)
        {
            notes.addNote (pitch, te::BeatPosition::fromBeats (beat), te::BeatDuration::fromBeats (length), 100, 0, nullptr);
        };
        note (60, 0.0, 1.0);
        note (61, 3.5, 1.0);   // over the loop's end: cut there
        note (62, 5.0, 1.0);   // pass 2, beat 1
        note (63, 8.5, 0.5);   // pass 3
        const auto passes = takes::splitIntoPasses (*clip, range (2.0, 4.0));
        expectEquals ((int) passes.size(), 3);
        const auto notesIn = [] (const juce::ValueTree& s)
        {
            juce::StringArray found;
            for (const auto& e : s.getChildWithName (te::IDs::SEQUENCE))
                if (e.hasType (te::IDs::NOTE))
                    found.add (e[te::IDs::p].toString() + "@" + juce::String ((double) e[te::IDs::b], 2) + "+" + juce::String ((double) e[te::IDs::l], 2));
            return found.joinIntoString (" ");
        };
        expectEquals (notesIn (passes[0]), juce::String ("60@0.00+1.00 61@3.50+0.50"));
        expectEquals (notesIn (passes[1]), juce::String ("62@1.00+1.00"));
        expectEquals (notesIn (passes[2]), juce::String ("63@0.50+0.50"));
        for (const auto& p : passes)
            expectWithinAbsoluteError ((double) p[te::IDs::start], 2.0, 1e-6);
        expectWithinAbsoluteError ((double) passes[2][te::IDs::length], 1.0, 1e-6);
    }

    void addingNotes (test::TestEngine& t)
    {
        beginTest ("Adding: notes go into the clip that's there, a looping one's pattern, or a new clip");
        auto edit = te::createEmptyEdit (t.engine, {});
        auto* track = addMidiTrack (*edit, {});
        auto* clip = addClip (*track, range (0.0, 4.0));
        setLooping (*clip, true);
        setLoopBeats (*clip, { 0.0, 4.0 });
        Recorder recorder (*edit);
        const auto play = [&] (int pitch, double from, double to)
        {
            recorder.add (*track, juce::MidiMessage::noteOn (1, pitch, (juce::uint8) 90), at (from));
            recorder.add (*track, juce::MidiMessage::noteOff (1, pitch), at (to));
        };
        play (60, 2.5, 3.0);   // song beat 5: beat 1 of the pattern
        play (60, 0.5, 1.0);   // the same place again: replaces it
        auto notes = ClipNotes (*clip).notes();
        expectEquals ((int) notes.size(), 1);
        expectWithinAbsoluteError (notes[0].start, 1.0, 1e-6);
        expectWithinAbsoluteError (notes[0].length, 1.0, 1e-6);

        play (64, 4.5, 5.0);   // after it: a new clip, a bar long
        expectEquals (track->getClips().size(), 2);
        play (65, 6.5, 7.0);   // and that grows
        expectEquals (track->getClips().size(), 2);
        expectWithinAbsoluteError (track->getClips()[1]->getPosition().getEnd().inSeconds(), 8.0, 1e-6);

        addClip (*track, range (13.0, 14.0));
        play (67, 12.5, 12.8);   // in the gap before a clip: neither is cut
        expectEquals (track->getClips().size(), 4);
        for (auto* c : track->getClips())
            if (c->getPosition().getStart() > at (12.5))
                expectWithinAbsoluteError (c->getPosition().getLength().inSeconds(), 1.0, 1e-6);

        recorder.add (*track, juce::MidiMessage::controllerEvent (1, 1, 64), at (4.0));   // only a controller
        expectEquals (dynamic_cast<te::MidiClip*> (track->getClips()[1])->getSequence().getNumControllerEvents(), 1);
    }

    /** Notes played with Rec off, on the computer keyboard's input. */
    void capturing (test::TestEngine& t)
    {
        beginTest ("Capture on a beat track adds what was played to its pattern; a frozen track gets nothing");
        {
            te::HostedAudioDeviceInterface::Parameters params;
            params.useMidiDevices = false;   // not this machine's own
            const te::test_utilities::EnginePlayer player (t.engine, params);
            auto& dm = t.engine.getDeviceManager();
            expect (dm.createVirtualMidiDevice (computerKeyboardName).wasOk());
            pumpMessages (200);   // Tracktion lists it a moment later
            std::shared_ptr<te::MidiInputDevice> keys;
            for (auto& device : dm.getMidiInDevices())
                if (device->getName() == computerKeyboardName)
                    keys = device;
            expect (keys != nullptr);
            keys->setEnabled (true);
            pumpMessages (200);   // Tracktion lists it a moment later
            Song song (t.engine, t.folder.getChildFile ("Songs/Capture/Capture.wwdsong"));
            auto& edit = song.getEdit();
            auto* beat = wwd::addBeatTrack (edit);
            edit.getTransport().ensureContextAllocated();
            wwd::setTrackInput (*beat, 1);
            wwd::setArmed (*beat, true);
            expect (wwd::isArmed (*beat));
            auto* pattern = addClip (*beat, range (0.0, 2.0));
            expect (pattern != nullptr);
            const auto notes = pattern->getSequence().getNumNotes(), clips = beat->getClips().size();
            edit.getTransport().setPosition (pattern->getPosition().getStart());
            const auto note = wwd::rowsOf (*beat)[0]->getRowNote();
            const auto press = [&]
            {
                const auto now = juce::Time::getMillisecondCounterHiRes() * 0.001;
                keys->handleIncomingMidiMessage (juce::MidiMessage::noteOn (10, note, (juce::uint8) 100).withTimeStamp (now - 0.2), {});
                keys->handleIncomingMidiMessage (juce::MidiMessage::noteOff (10, note).withTimeStamp (now - 0.1), {});
            };
            press();
            const auto made = song.getRecorder().capture();
            expect (made.size() == 1 && made[0] == pattern);
            expectEquals (beat->getClips().size(), clips);
            expectEquals (pattern->getSequence().getNumNotes(), notes + 1);
            expect (takes::lanesOf (*beat).empty(), "no take lanes on a pattern");

            ClipNotes in (*pattern);
            expect (! in.notes().empty() && in.notes().front().start < 0.01, "at the playhead");

            wwd::setArmed (*beat, false);   // as freezing does, and it can't be armed again until it's brought back
            press();
            expect (song.getRecorder().capture().isEmpty());
            wwd::deleteTrack (*beat);

            auto* midi = wwd::addMidiTrack (edit, {});   // on the same input, armed
            edit.getTransport().setPosition (at (1.0));
            press();
            const auto captured = song.getRecorder().capture();
            expectEquals (captured.size(), 1);
            expect (captured.size() == 1 && captured[0]->getTrack() == midi);
            expectWithinAbsoluteError (captured.isEmpty() ? -1.0 : captured[0]->getPosition().getStart().inSeconds(), 1.0, 0.001);
        }
    }

    /** The app's own path, with audio coming in: Rec, some seconds played, Stop. */
    /** What a track plays at a time: the level its audio clip there has in its file, or -1 where there's no clip. */
    static float levelAt (te::AudioTrack& track, double seconds)
    {
        auto level = -1.0f;
        for (auto* clip : track.getClips())
            if (auto* audio = dynamic_cast<te::WaveAudioClip*> (clip); audio != nullptr && clip->getEditTimeRange().contains (at (seconds)))
            {
                std::unique_ptr<juce::AudioFormatReader> reader (te::AudioFileUtils::createReaderFor (track.edit.engine, audio->getCurrentSourceFile()));
                juce::AudioBuffer<float> one (1, 1);
                one.clear();
                if (reader != nullptr)
                    reader->read (&one, 0, 1, (juce::int64) ((at (seconds) - clip->getPosition().getStartOfSource()).inSeconds() * reader->sampleRate), true, false);
                level = std::max (level, one.getSample (0, 0));
            }
        return level;
    }

    /** Roadmap 10, "Punch over existing audio leaves a hole": from anywhere, playing or not, Loop on or off, only what was
        recorded replaces what was there. */
    void punchingOverAudio (Song& song, Transport& transport, te::test_utilities::EnginePlayer& player, te::AudioTrack& track)
    {
        beginTest ("Punch over audio, from before, inside and past the range, playing or not, with Loop on or off: no hole, and Undo brings it back");
        auto& edit = song.getEdit();
        const auto roll = [&player] (double seconds, float level)
        {
            juce::AudioBuffer<float> input (2, (int) (seconds * 48000.0));
            for (int c = 0; c < 2; ++c)
                juce::FloatVectorOperations::fill (input.getWritePointer (c), level, input.getNumSamples());
            player.process (input);
        };
        const auto clear = [&]
        {
            te::deleteRegionOfTracks (edit, range (55.0, 80.0), false, te::CloseGap::no, nullptr);
            for (const auto& lane : takes::lanesOf (track))
                takes::remove (track, lane);
        };
        for (const auto looping : { false, true })
            for (const auto playing : { false, true })
                for (const auto from : { 60.5, 64.0, 65.0, 69.0 })
                {
                    const auto what = juce::String (looping ? "loop, " : "") + (playing ? "playing, " : "") + "from " + juce::String (from);
                    edit.getTransport().looping = false;
                    song.getRecorder().setPunch (false);
                    clear();
                    transport.jumpTo (at (60.0));
                    roll (0.1, 0.0f);
                    transport.toggleRecord();
                    roll (10.0, 0.5f);
                    transport.stop();
                    expectWithinAbsoluteError (levelAt (track, 65.0), 0.5f, 0.01f, what);

                    edit.getTransport().setLoopRange (range (64.0, 67.0));
                    edit.getTransport().looping = looping;
                    song.getRecorder().setPunch (true);
                    transport.jumpTo (at (from));
                    roll (0.1, 0.0f);
                    if (playing)
                    {
                        transport.play();
                        roll (looping ? 4.0 : 0.5, 0.0f);   // more than once round
                    }
                    const auto pressed = edit.getTransport().getCurrentPlaybackContext()->getPosition().inSeconds();
                    transport.toggleRecord();
                    roll (9.0, 0.25f);
                    transport.stop();
                    expect (edit.getTransport().looping.get() == looping, what);
                    for (auto seconds = 60.05; seconds < 69.9; seconds += 0.1)
                    {
                        const auto recorded = seconds > (pressed > 66.9 ? 64.0 : std::max (64.0, pressed)) + 0.05 && seconds < 67.0;
                        if (std::abs (seconds - 64.0) > 0.06 && std::abs (seconds - 67.0) > 0.06 && std::abs (seconds - pressed) > 0.1)
                            expectWithinAbsoluteError (levelAt (track, seconds), recorded ? 0.25f : 0.5f, 0.01f, what + " at " + juce::String (seconds));
                    }
                    wwd::undo (edit);
                    expectWithinAbsoluteError (levelAt (track, 65.5), 0.5f, 0.01f, what + ", undone");
                }

        beginTest ("Punch stopped before the range, or just inside it, takes only what it recorded");
        transport.jumpTo (at (62.0));
        roll (0.1, 0.0f);
        edit.getTransport().looping = false;
        const auto clipsBefore = track.getClips().size();
        transport.toggleRecord();
        roll (1.0, 0.25f);
        transport.stop();
        expectEquals (track.getClips().size(), clipsBefore);
        transport.jumpTo (at (64.0));
        roll (0.1, 0.0f);
        transport.toggleRecord();
        roll (0.2, 0.25f);
        transport.stop();
        expectWithinAbsoluteError (levelAt (track, 64.1), 0.25f, 0.01f);
        expectWithinAbsoluteError (levelAt (track, 64.3), 0.5f, 0.01f);
        song.getRecorder().setPunch (false);
        clear();
    }

    void countingIn (Song& song, Transport& transport, te::test_utilities::EnginePlayer& player, te::AudioTrack& track)
    {
        auto& edit = song.getEdit();
        // Plays each level up to a time, in time that runs on as a loop goes round.
        const auto rec = [&] (double from, std::initializer_list<std::pair<double, float>> played)
        {
            transport.jumpTo (at (from));
            {
                // The device keeps asking for sound as Rec is pressed: Tracktion waits for a block to know where it is.
                // In small blocks, slower than real time, so a busy computer can't run through the count-in meanwhile.
                std::atomic<bool> pressed { false };
                std::thread device ([&] { while (! pressed) { player.process (16); std::this_thread::sleep_for (std::chrono::milliseconds (1)); } });
                transport.toggleRecord();
                pressed = true;
                device.join();
            }
            player.process (512);
            for (const auto& [until, level] : played)
            {
                const auto now = edit.getTransport().getCurrentPlaybackContext()->getUnloopedPosition().inSeconds();
                expect (until > now, "still to come");
                juce::AudioBuffer<float> input (2, std::max (1, juce::roundToInt ((until - now) * 48000.0)));
                for (int c = 0; c < 2; ++c)
                    juce::FloatVectorOperations::fill (input.getWritePointer (c), level, input.getNumSamples());
                player.process (input);
            }
        };
        edit.setCountInMode (te::Edit::CountIn::oneBar);
        edit.getTransport().looping = false;

        beginTest ("A count-in doesn't move the take: with nothing played in it, it starts at the playhead");
        rec (40.0, { { 40.0, 0.001f }, { 41.0, 0.5f } });
        transport.stop();
        expectWithinAbsoluteError (track.getClips().getLast()->getPosition().getStart().inSeconds(), 40.0, 0.01);
        expectWithinAbsoluteError (levelAt (track, 40.5), 0.5f, 0.01f);

        beginTest ("A pickup played in the count-in is kept, in time, up to what's there already");
        rec (45.0, { { 44.5, 0.0f }, { 45.0, 0.25f }, { 46.0, 0.5f } });
        transport.stop();
        expectWithinAbsoluteError (track.getClips().getLast()->getPosition().getStart().inSeconds(), 44.45, 0.03);
        expectWithinAbsoluteError (levelAt (track, 44.7), 0.25f, 0.01f);
        expectWithinAbsoluteError (levelAt (track, 45.5), 0.5f, 0.01f);
        rec (46.0, { { 46.0, 0.1f }, { 47.0, 0.75f } });
        transport.stop();
        expectWithinAbsoluteError (levelAt (track, 44.7), 0.25f, 0.01f);
        expectWithinAbsoluteError (levelAt (track, 45.9), 0.5f, 0.01f, "the last take plays up to this one");
        expectWithinAbsoluteError (levelAt (track, 46.5), 0.75f, 0.01f);

        beginTest ("Stopped in the count-in, nothing is recorded, round a loop or not");
        for (const auto looping : { false, true })
        {
            edit.getTransport().setLoopRange (range (50.0, 53.0));
            edit.getTransport().looping = looping;
            const auto clipsBefore = track.getClips().size();
            rec (50.0, { { 49.0, 0.5f } });
            transport.stop();
            expectEquals (track.getClips().size(), clipsBefore);
        }

        beginTest ("Round a loop, Rec counts in to the loop's start wherever the playhead is; the pickup plays before the last whole pass");
        setLoop (edit, range (50.0, 53.0));
        rec (0.0, { { 49.5, 0.0f }, { 50.0, 0.1f }, { 53.0, 0.25f }, { 56.0, 0.5f }, { 57.0, 0.75f } });
        transport.stop();
        expectWithinAbsoluteError (levelAt (track, 49.4), -1.0f, 0.01f);
        expectWithinAbsoluteError (levelAt (track, 49.7), 0.1f, 0.01f);
        expectWithinAbsoluteError (levelAt (track, 50.5), 0.5f, 0.01f);
        expectWithinAbsoluteError (levelAt (track, 52.5), 0.5f, 0.01f);
        expectEquals ((int) takes::lanesOf (track).size(), 3);
        wwd::undo (edit);
        expectWithinAbsoluteError (levelAt (track, 50.5), -1.0f, 0.01f, "one undo step");

        beginTest ("Rec round a loop always counts in, whenever the sound card asks for sound");
        int skipped = 0;
        for (int i = 0; i < 10; ++i)
        {
            transport.jumpTo (at (51.0));   // still on its way as Rec is pressed
            std::atomic<bool> pressed { false };
            std::thread device ([&]   // as often as it can, so a block falls between any two steps; but less than the count-in in all
            {
                for (int samples = 0; ! pressed; samples += 16)
                    if (samples < 90000)
                        player.process (16);
                    else
                        std::this_thread::sleep_for (std::chrono::milliseconds (1));
            });
            transport.toggleRecord();
            pressed = true;
            device.join();
            player.process (512);
            skipped += edit.getTransport().getCurrentPlaybackContext()->getUnloopedPosition() >= at (50.0) ? 1 : 0;
            transport.stop();
        }
        expectEquals (skipped, 0);

        beginTest ("Stopped by the engine, a loop with a count-in still has its passes in time");
        rec (50.0, { { 50.0, 0.0f }, { 53.0, 0.25f }, { 56.0, 0.5f } });
        edit.getTransport().stop (false, true);
        for (const auto seconds : { 50.2, 51.5, 52.8 })
            expectWithinAbsoluteError (levelAt (track, seconds), 0.5f, 0.01f, juce::String (seconds));
        expectWithinAbsoluteError (levelAt (track, 49.0), -1.0f, 0.01f);
        wwd::undo (edit);
        toggleLoop (edit);
        edit.setCountInMode (te::Edit::CountIn::none);

        beginTest ("Notes in a count-in: a pickup starts the clip on its beat; one only just early counts from the start; none, and it starts at the take");
        for (const auto pickup : { true, false })
        {
            auto song2 = te::createEmptyEdit (edit.engine, {});
            auto* clip = addMidiTrack (*song2, {})->insertMIDIClip ("r", range (2.0, 7.0), nullptr).get();   // the take starts at 4 s
            auto& notes = clip->getSequence();
            const auto note = [&] (int pitch, double beat, double length) { notes.addNote (pitch, te::BeatPosition::fromBeats (beat), te::BeatDuration::fromBeats (length), 100, 0, nullptr); };
            if (pickup)
                note (60, 2.5, 0.5);
            note (61, 3.9, 1.0);
            note (62, 5.0, 1.0);
            for (const auto& [beat, value] : { std::pair { 0.5, 100 << 7 }, std::pair { 1.0, 127 << 7 } })   // the pedal, held into the take
                notes.addControllerEvent (te::BeatPosition::fromBeats (beat), 64, value, nullptr);
            takes::trimCountIn (*clip, at (4.0));
            expectWithinAbsoluteError (clip->getPosition().getStart().inSeconds(), pickup ? 3.0 : 4.0, 1.0e-6);
            expectWithinAbsoluteError (clip->getPosition().getEnd().inSeconds(), 7.0, 1.0e-6);
            expectWithinAbsoluteError (notes.getNote (pickup ? 1 : 0)->getEditTimeRange (*clip).getStart().inSeconds(), pickup ? 3.95 : 4.0, 1.0e-6);
            expectWithinAbsoluteError (notes.getNote (pickup ? 2 : 1)->getEditTimeRange (*clip).getStart().inSeconds(), 4.5, 1.0e-6);
            expectEquals (notes.getNumControllerEvents(), 1);
            expect (notes.getControllerEvent (0)->getBeatPosition() == te::BeatPosition() && notes.getControllerEvent (0)->getControllerValue() == 127 << 7);
        }
    }

    void recording (test::TestEngine& t)
    {
        Song song (t.engine, t.folder.getChildFile ("Songs/Rec/Rec.wwdsong"));
        auto& edit = song.getEdit();
        te::HostedAudioDeviceInterface::Parameters params;
        params.sampleRate = 48000.0;
        params.blockSize = 256;
        te::test_utilities::EnginePlayer player (t.engine, params);
        for (auto* device : t.engine.getDeviceManager().getWaveInputDevices())
            device->setFilenameMask ("%projectdir%/assets/%track%");
        edit.getTransport().ensureContextAllocated();
        auto& track = *te::getAudioTracks (edit)[0];
        setTrackInput (track, 1);
        setArmed (track, true);
        Transport transport (edit, *t.storage, song.getRecorder());

        const auto record = [&] (double from, double seconds, float level)
        {
            edit.getTransport().setPosition (at (from));
            transport.toggleRecord();
            juce::AudioBuffer<float> input (2, (int) (seconds * 48000.0));
            for (int i = 0; i < input.getNumSamples(); ++i)
                for (int c = 0; c < 2; ++c)
                    input.setSample (c, i, level);
            player.process (input);
            transport.stop();
        };

        beginTest ("Rec with nothing there makes a clip and no takes");
        expect (isArmed (track), "the input is armed");
        record (0.0, 1.0, 0.5f);
        expectEquals (track.getClips().size(), 1);
        expectEquals ((int) takes::lanesOf (track).size(), 0);
        if (track.getClips().isEmpty())
            return;

        beginTest ("Rec over it keeps both as takes and plays the new one");
        record (0.0, 1.0, 0.25f);
        expectEquals ((int) takes::lanesOf (track).size(), 2);
        expectEquals (track.getClips().size(), 1);
        expectEquals ((int) takes::playing (track, takes::lanesOf (track)[1]).size(), 1);

        beginTest ("With the takes deleted, Rec over what plays still keeps it");
        for (const auto& lane : takes::lanesOf (track))
            takes::remove (track, lane);
        record (0.0, 1.0, 0.5f);
        expectEquals ((int) takes::lanesOf (track).size(), 2);

        beginTest ("Rec round a loop makes a take per pass; the last whole one plays, and Loop stays on");
        setLoop (edit, range (4.0, 6.5));
        record (4.0, 6.0, 0.5f);   // two whole passes and a second
        auto lanes = takes::lanesOf (track);
        expectEquals ((int) lanes.size(), 3);
        expect (edit.getTransport().looping.get());
        double pass = 0.0;
        for (const auto& lane : lanes)
            for (const auto& piece : takes::piecesOf (lane))
                if (piece.range.getStart() >= at (3.9))
                {
                    expectWithinAbsoluteError (piece.range.getStart().inSeconds(), 4.0, 0.01);
                    expectWithinAbsoluteError (piece.offset.inSeconds(), 2.5 * pass, 0.02);
                    pass += 1.0;
                }
        expectEquals (pass, 3.0);
        expectEquals (track.getClips().size(), 2);
        expectWithinAbsoluteError (track.getClips()[1]->getPosition().getOffset().inSeconds(), 2.5, 0.02);

        beginTest ("A loop under 2 s records too");
        setLoop (edit, range (10.0, 11.0));
        record (10.0, 2.2, 0.5f);
        int shortPasses = 0;
        for (const auto& lane : takes::lanesOf (track))
            for (const auto& piece : takes::piecesOf (lane))
                shortPasses += piece.range.getStart() >= at (9.9) ? 1 : 0;
        expect (shortPasses >= 2, juce::String (shortPasses));

        beginTest ("Punch records only the range, from a playhead before it");
        toggleLoop (edit);
        edit.getTransport().setLoopRange (range (21.0, 22.0));
        song.getRecorder().setPunch (true);
        const auto clipsBefore = track.getClips().size();
        record (20.0, 3.0, 0.5f);
        expectEquals (track.getClips().size(), clipsBefore + 1);
        expectWithinAbsoluteError (track.getClips().getLast()->getPosition().getStart().inSeconds(), 21.0, 0.01);
        expectWithinAbsoluteError (track.getClips().getLast()->getPosition().getEnd().inSeconds(), 22.0, 0.01);
        song.getRecorder().setPunch (false);

        punchingOverAudio (song, transport, player, track);

        countingIn (song, transport, player, track);

        beginTest ("Rec during a jam: the track goes back to its arrangement, and the take stays there when the jam is written");
        {
            test::writeTone (song.getAssetsFolder().getChildFile ("cell.wav"));
            auto* one = addAudio (track, song.getAssetsFolder().getChildFile ("cell.wav"), range (60.0, 61.0));
            expect (one != nullptr);
            auto* cell = copyToCell (*one, track, 0);
            expect (cell != nullptr);
            one->removeFromParent();
            const auto clips = track.getClips().size();
            JamRecorder jam (edit);
            edit.getTransport().ensureContextAllocated (true);   // the cell is new: its player has to be built
            edit.getTransport().setPosition (at (50.0));
            edit.getTransport().play (false);
            juce::AudioBuffer<float> quiet (2, 48000);
            quiet.clear();
            player.process (quiet);
            jam.start (false);
            edit.getLaunchQuantisation().type = te::LaunchQType::none;   // no timer runs here to hand the track over at a bar
            launchCell (*cell);
            for (int i = 0; i < 3; ++i)
                player.process (quiet);
            jam.look();
            expect (playsCells (track));
            transport.toggleRecord();
            expect (! playsCells (track), "back to the arrangement");
            jam.look();   // as the panel does every frame
            launchCell (*cell);
            expect (! playsCells (track), "cells wait until the recording stops");
            juce::AudioBuffer<float> input (2, 2 * 48000);
            for (int i = 0; i < input.getNumSamples(); ++i)
                for (int c = 0; c < 2; ++c)
                    input.setSample (c, i, 0.5f);
            player.process (input);
            jam.look();
            transport.stop();
            edit.getUndoManager().beginNewTransaction();
            const auto made = jam.finish();
            expect (! made.isEmpty(), "what the cell played before Rec");
            bool take = false;
            for (auto* clip : track.getClips())
                take = take || (! made.contains (clip) && clip->getPosition().getStart() >= at (52.0) && clip->getPosition().getStart() < at (55.0));
            expect (take, "the take is still there");
            expectGreaterThan (track.getClips().size(), clips + 1);
            edit.getLaunchQuantisation().type = te::LaunchQType::bar;
        }

        beginTest ("A jam turned off mid-take is written once the take has ended: each is one undo step");
        {
            auto* one = addAudio (track, song.getAssetsFolder().getChildFile ("cell.wav"), range (60.0, 61.0));
            auto* cell = copyToCell (*one, track, 1);
            one->removeFromParent();
            JamRecorder jam (edit);
            juce::ValueTree kept;
            jam.onKeep = [&kept] (const juce::ValueTree& state) { kept = state; };
            edit.getTransport().ensureContextAllocated (true);
            edit.getTransport().setPosition (at (200.0));
            edit.getTransport().play (false);
            juce::AudioBuffer<float> quiet (2, 48000);
            quiet.clear();
            player.process (quiet);
            jam.start (false);
            edit.getLaunchQuantisation().type = te::LaunchQType::none;
            launchCell (*cell);
            for (int i = 0; i < 3; ++i)
                player.process (quiet);
            transport.toggleRecord();
            player.process (quiet);
            const auto before = track.getClips().size();
            expect (jam.finish().isEmpty() && jam.isOwed() && ! jam.isRecording());
            expectEquals (track.getClips().size(), before, "nothing changes under the take");
            const auto owed = kept;
            expect (owed.isValid(), "on disk while it waits, so a crash before the take ends can't lose it");
            player.process (quiet);
            transport.stop();
            const auto withTake = track.getClips().size();
            expectEquals (withTake, before + 1);
            const auto made = jam.finish().size();
            expect (made > 0 && ! jam.isOwed());
            expect (! kept.isValid(), "in the song now");
            const auto written = track.getClips().size();
            wwd::undo (edit);
            expectEquals (track.getClips().size(), withTake, "the jam goes, the take stays");
            expectEquals (JamRecorder::recover (edit, juce::ValueTree::fromXml (owed.toXmlString())).size(), made, "brought back from disk, it's the same");
            expectEquals (track.getClips().size(), written);
            wwd::undo (edit);
            wwd::undo (edit);
            expectEquals (track.getClips().size(), before, "then the take, whole");
            edit.getLaunchQuantisation().type = te::LaunchQType::bar;
        }

        beginTest ("Stopped by the engine (a device unplugged): the passes are still takes");
        setLoop (edit, range (30.0, 32.5));
        edit.getTransport().setPosition (at (30.0));
        transport.toggleRecord();
        juce::AudioBuffer<float> input (2, 6 * 48000);
        input.clear();
        player.process (input);
        expectEquals (edit.engine.getDeviceManager().getMidiDeviceScanIntervalSeconds(), 0, "a MIDI device plugged in now would end the take");
        const auto count = te::getAudioTracks (edit).size();
        wwd::deleteTrack (track);
        wwd::undo (edit);
        expectEquals (te::getAudioTracks (edit).size(), count);
        expect (edit.getTransport().isRecording());
        edit.getTransport().stop (false, true);
        expectGreaterThan (edit.engine.getDeviceManager().getMidiDeviceScanIntervalSeconds(), 0);
        int kept = 0;
        for (const auto& lane : takes::lanesOf (track))
            for (const auto& piece : takes::piecesOf (lane))
                if (piece.range.getStart() >= at (29.9))
                {
                    ++kept;
                    expect (takes::fileOf (edit, piece).existsAsFile());
                }
        expectEquals (kept, 3);
        expect (edit.getTransport().looping.get());

        beginTest ("Another device starting mid-take (the interface unplugged, or its buffer size changed) keeps what was recorded");
        {
            const wwd::TakesOutliveDevice keeper (t.engine);
            edit.getTransport().looping = false;
            edit.getTransport().setPosition (at (400.0));
            transport.toggleRecord();
            juce::AudioBuffer<float> more (2, 2 * 48000);
            more.clear();
            player.process (more);
            expect (edit.getTransport().isRecording());
            t.engine.getDeviceManager().getHostedAudioDeviceInterface().prepareToPlay (48000.0, 128);
            t.engine.getDeviceManager().dispatchPendingUpdates();
            expect (! edit.getTransport().isRecording());
            te::Clip* made = nullptr;
            for (auto* clip : track.getClips())
                if (clip->getPosition().getStart() >= at (399.9))
                    made = clip;
            expect (made != nullptr && made->getPosition().getLength().inSeconds() > 1.9);
            expect (made != nullptr && made->getSourceFileReference().getFile().existsAsFile());
        }
    }
};

TakesTest takesTest;
} // namespace
