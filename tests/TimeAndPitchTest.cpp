#include "engine/AppSettings.h"
#include "engine/Clips.h"
#include "engine/ClipTime.h"
#include "engine/Editing.h"
#include "engine/LoopTempo.h"
#include "engine/Onsets.h"
#include "engine/Session.h"
#include "engine/Slicing.h"
#include "engine/Beat.h"
#include "engine/Song.h"
#include "engine/Tracks.h"
#include "TestEngine.h"
#include <rubberband/rubberband/RubberBandStretcher.h>

namespace
{
namespace te = tracktion;

class TimeAndPitchTest final : public juce::UnitTest
{
public:
    TimeAndPitchTest() : UnitTest ("Time and pitch (time-and-pitch.md)", "WorldsWorstDAW") {}

    static constexpr double rate = 48000.0;

    /** Upward zero crossings a second. */
    static double pitchOf (const std::vector<float>& audio, size_t from, size_t to)
    {
        int crossings = 0;
        for (auto i = from + 1; i < to; ++i)
            crossings += audio[i - 1] < 0.0f && audio[i] >= 0.0f;
        return crossings * rate / (double) (to - from);
    }

    /** Runs `source` through the stretcher as Tracktion does. `speedAt` gives the speed at each output sample. */
    static std::vector<float> stretched (const std::vector<float>& source, size_t length, double pitch, const std::function<double (size_t)>& speedAt, int options = 0)
    {
        RubberBand::RubberBandStretcher stretcher ((size_t) rate, 1, options);
        std::vector<float> made, in, block (480);
        size_t read = 0;
        stretcher.setPitchScale (pitch);
        while (made.size() < length)
        {
            const auto needed = stretcher.getSamplesRequired();
            stretcher.setTimeRatio (1.0 / speedAt (made.size()));   // after asking, as Tracktion may
            in.assign (needed, 0.0f);
            for (auto& s : in)
                s = read < source.size() ? source[read++] : 0.0f;
            const float* ins[] = { in.data() };
            float* outs[] = { block.data() };
            stretcher.process (ins, needed, false);
            const auto count = stretcher.retrieve (outs, block.size());
            made.insert (made.end(), block.begin(), block.begin() + (std::ptrdiff_t) count);
        }
        made.resize (length);
        return made;
    }

    /** `seconds` of the song's left channel from the start; the first pass loads the files (TestEngine.h). */
    static std::vector<float> play (te::Edit& edit, double seconds)
    {
        std::vector<float> made;
        for (int pass = 0; pass < 2; ++pass)
        {
            te::HostedAudioDeviceInterface::Parameters p;
            p.sampleRate = rate;
            p.blockSize = 256;
            auto player = te::test_utilities::createEnginePlayer (edit, p);
            player->process ((int) (seconds * rate));
            const auto out = player->getOutput();
            const auto* data = out.getChannel (0).data.data;
            made.assign (data, data + (size_t) (seconds * rate));
            edit.getTransport().stop (false, false);
        }
        return made;
    }

    /** Hits at `times`, each a burst that dies away by `fade` a sample. */
    static void writeHits (const juce::File& file, double seconds, const std::vector<double>& times, float fade = 0.9985f)
    {
        file.getParentDirectory().createDirectory();
        juce::AudioBuffer<float> buffer (1, juce::roundToInt (seconds * rate));
        buffer.clear();
        for (const auto time : times)
        {
            auto level = 0.8f;
            for (int i = juce::roundToInt (time * rate); i < buffer.getNumSamples() && level > 0.0005f; ++i, level *= fade)
                buffer.addSample (0, i, level * std::sin ((float) i * 0.3f));
        }
        std::unique_ptr<juce::AudioFormatWriter> writer (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (file), rate, 1, 24, {}, 0));
        writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
    }

    static std::vector<double> hitsOf (te::Engine& engine, const juce::File& file)
    {
        const std::unique_ptr<juce::AudioFormatReader> reader (te::AudioFileUtils::createReaderFor (engine, file));
        return wwd::findOnsets (*reader, std::atomic<bool> { false });
    }

    void tempoTests()
    {
        wwd::test::TestEngine t;
        beginTest ("A loop's length offers its tempo: 1, 2, 4 and 8 bars, 70 to 180 BPM, by the hits found in it");
        for (const auto bars : { 1, 2, 4, 8 })
            for (auto bpm = 70.0; bpm <= 180.0; bpm += 5.5)
            {
                const auto beat = 60.0 / bpm;
                std::vector<double> times;   // kick, snare and offbeat hats, one of them a sixteenth late
                for (int b = 0; b < bars * 4; ++b)
                {
                    times.push_back (b * beat);
                    times.push_back ((b + (b % 4 == 3 ? 0.75 : 0.5)) * beat);
                }
                const auto file = t.folder.getChildFile ("loop.wav");
                file.deleteFile();
                const auto seconds = bars * 4 * beat;
                writeHits (file, seconds, times, 0.997f);
                const auto length = std::round (seconds * rate) / rate;   // as a file has it
                const auto hits = hitsOf (t.engine, file);
                const auto name = juce::String (bars) + " bars at " + juce::String (bpm);
                const auto near = wwd::offerTempos (length, hits, 4, bpm);
                expect (! near.empty() && near[0].bars == bars && std::abs (near[0].bpm - bpm) < 0.01, name);
                const auto far = wwd::offerTempos (length, hits, 4, 120.0);
                expect (far.size() <= 2 && std::any_of (far.begin(), far.end(), [&] (auto& o) { return o.bars == bars && std::abs (o.bpm - bpm) < 0.01; }), name + " in a song at 120");
            }

        beginTest ("A one-shot, a held note, loose hits and a loop with silence after it get no offer");
        const auto none = [&] (const juce::String& what, double seconds, const std::vector<double>& times, float fade)
        {
            const auto file = t.folder.getChildFile (what + ".wav");
            writeHits (file, seconds, times, fade);
            for (const auto song : { 80.0, 120.0, 170.0 })
                expect (wwd::offerTempos (seconds, hitsOf (t.engine, file), 4, song).empty(), what);
        };
        none ("kick", 0.4, { 0.0 }, 0.9985f);
        none ("cymbal", 2.0, { 0.0 }, 0.99995f);   // as long as a bar at 120
        none ("clap", 2.0, { 0.0, 0.012, 0.025, 0.09 }, 0.999f);
        none ("held", 4.0, { 0.0 }, 1.0f);
        none ("loose", 8.0, { 0.0, 0.61, 1.33, 1.71, 2.57, 3.29, 3.83, 4.91, 5.43, 6.71, 7.17 }, 0.998f);
        none ("untrimmed", 9.3, { 0.0, 0.5, 1.0, 1.5, 2.0, 2.5, 3.0, 3.5, 4.0, 4.5, 5.0, 5.5, 6.0, 6.5, 7.0, 7.5 }, 0.998f);
        expect (wwd::offerTempos (0.0, {}, 4, 120.0).empty());
        expectEquals (wwd::offerTempos (6.0, { 0.0, 0.5, 1.0, 1.5, 2.0, 3.0, 4.0, 5.0 }, 3, 120.0)[0].bars, 4, "in three");

        beginTest ("Taps: the tempo from the fourth, of the sound itself, and a pause starts again");
        wwd::TapTempo taps;
        for (int i = 0; i < 3; ++i)
            expect (! taps.tap (10.0 + i * 0.5).has_value());
        expectWithinAbsoluteError (taps.tap (11.5).value_or (0.0), 120.0, 0.001);
        expectWithinAbsoluteError (taps.tap (11.75, 2.0).value_or (0.0), 120.0, 0.001, "twice as fast by now, tapped twice as fast");
        expectEquals (taps.count (12.0), 5);
        expectEquals (taps.count (14.0), 0);
        expect (! taps.tap (14.0).has_value());
        expectWithinAbsoluteError (wwd::settleTapped (90.4, 4 * 4 * 60.0 / 92.0, 4), 92.0, 0.0001, "what makes it whole bars");
        expectEquals (wwd::settleTapped (100.4, 4 * 4 * 60.0 / 92.0, 4), 100.0);
    }

    void reverseTests()
    {
        wwd::test::TestEngine t;
        const auto seconds = [] (double s) { return te::TimePosition::fromSeconds (s); };
        const auto file = t.folder.getChildFile ("hits.wav");
        writeHits (file, 2.0, { 0.1, 0.5, 1.3 });
        wwd::Song song (t.engine, t.folder.getChildFile ("Back").getChildFile ("Back.wwdsong"));
        auto& edit = song.getEdit();
        edit.tempoSequence.getTempo (0)->setBpm (120.0);
        edit.clickTrackEnabled = false;
        auto* track = wwd::addAudioTrack (edit);
        expect (wwd::dropAudioClips (edit, track, seconds (0.0), { file }).isEmpty());
        auto* clip = dynamic_cast<te::WaveAudioClip*> (track->getClips()[0]);
        clip->setFadeIn ({});
        clip->setFadeOut ({});
        const auto backwards = [this] (const std::vector<float>& before, const std::vector<float>& after, double from, double to, const juce::String& what)
        {
            const auto a = (size_t) (from * rate), b = (size_t) (to * rate);
            constexpr size_t late = 2;   // Tracktion plays a file through its resampler, two samples late either way round
            auto worst = 0.0f;
            for (size_t i = 64; i < b - a - 64; ++i)
                worst = std::max (worst, std::abs (before[a + i + late] - after[b - 1 - i + late]));
            expect (worst < 1.0e-6f, what + ": " + juce::String (worst));
        };
        const auto flip = [&] { edit.getUndoManager().beginNewTransaction(); return wwd::setReversed ({ clip }, ! wwd::isReversed (*clip)); };

        beginTest ("Reversed, a trimmed clip is what it played, backwards; again is the file it was; one undo step");
        clip->setPosition ({ { seconds (0.25), seconds (1.75) }, te::TimeDuration::fromSeconds (0.3) });
        const auto forwards = play (edit, 2.0);
        const auto original = clip->getOriginalFile();
        expect (flip().isEmpty() && wwd::isReversed (*clip) && clip->getOriginalFile() != original);
        expectWithinAbsoluteError (clip->getPosition().getOffset().inSeconds(), 0.2, 0.0001);
        backwards (forwards, play (edit, 2.0), 0.25, 1.75, "trimmed");
        const auto turned = clip->getOriginalFile();
        wwd::undo (edit);
        expect (! wwd::isReversed (*clip) && clip->getOriginalFile() == original);
        expect (play (edit, 2.0) == forwards, "undone");
        wwd::redo (edit);
        expect (wwd::isReversed (*clip) && clip->getOriginalFile() == turned);
        expect (flip().isEmpty() && clip->getOriginalFile() == original);
        expect (play (edit, 2.0) == forwards, "turned back");
        expect (flip().isEmpty() && clip->getOriginalFile() == turned, "no third file");

        beginTest ("Without the other file it's written again, sample for sample");
        original.deleteFile();
        expect (flip().isEmpty() && ! wwd::isReversed (*clip) && clip->getOriginalFile().existsAsFile());
        expect (play (edit, 2.0) == forwards, "the same samples");

        beginTest ("A loop that ends part of the way round, backwards");
        wwd::setLooping (*clip, false);
        clip->setPosition ({ { seconds (0.0), seconds (1.7) }, te::TimeDuration::fromSeconds (0.11) });
        clip->setLoopRange ({ seconds (0.4), seconds (1.0) });
        const auto round = play (edit, 2.0);
        expect (flip().isEmpty());
        expectWithinAbsoluteError (clip->getLoopStart().inSeconds(), 1.0, 0.0001);
        const auto roundBack = play (edit, 2.0);
        // Each round starts on the sample nearest its place, so compare where it's quiet or loud, not sample for sample.
        const auto loudness = [] (const std::vector<float>& audio, double at) { auto peak = 0.0f; for (auto i = (size_t) (at * rate); i < (size_t) ((at + 0.02) * rate); ++i) peak = std::max (peak, std::abs (audio[i])); return peak; };
        for (auto at = 0.0; at < 1.68; at += 0.02)
            expectWithinAbsoluteError (loudness (round, at), loudness (roundBack, 1.68 - at), 0.08f, juce::String (at));
        wwd::undo (edit);
        clip->setLoopRange ({});

        beginTest ("Following the tempo, its markers stay on their moments of the sound, and keep them with Follow tempo off");
        clip->setPosition ({ { seconds (0.0), seconds (2.0) }, {} });
        wwd::setSoundTempo (*clip, 60.0);
        wwd::setFollowsTempo (*clip, true);
        const auto pinned = wwd::addWarpMark (*clip, 0.5);
        wwd::moveWarpMark (*clip, pinned, 0.8);
        wwd::addWarpMark (*clip, 1.3);
        const auto marks = wwd::warpMarks (*clip);
        const auto length = clip->getPosition().getLength();
        expect (flip().isEmpty());
        const auto mirrored = wwd::warpMarks (*clip);
        expectEquals ((int) mirrored.size(), 2);
        expect (wwd::hasWarpMarks (*clip));
        for (size_t i = 0; i < 2; ++i)
        {
            expectWithinAbsoluteError (mirrored[i].sound, 2.0 - marks[1 - i].sound, 1.0e-9);
            expectWithinAbsoluteError (mirrored[i].at, 2.0 - marks[1 - i].at, 1.0e-9);
        }
        expectWithinAbsoluteError (clip->getPosition().getLength().inSeconds(), length.inSeconds(), 1.0e-6);
        expectWithinAbsoluteError (wwd::soundTempo (*clip), 60.0, 0.001);
        wwd::setFollowsTempo (*clip, false);
        expect (wwd::hasWarpMarks (*clip) && flip().isEmpty());
        wwd::setFollowsTempo (*clip, true);
        const auto again = wwd::warpMarks (*clip);
        expect (again.size() == 2 && std::abs (again[0].at - marks[0].at) < 1.0e-9 && std::abs (again[1].sound - marks[1].sound) < 1.0e-9, "mirrored while off too");

        beginTest ("Halves of a clip share the file, and a cell reverses in time");
        wwd::clearWarpMarks (*clip);
        auto halves = wwd::splitClips ({ clip }, seconds (0.5));
        halves.addIfNotAlreadyThere (clip);
        juce::Array<te::AudioClipBase*> both;
        for (auto* half : track->getClips())
            both.add (dynamic_cast<te::AudioClipBase*> (half));
        expectEquals (both.size(), 2);
        expect (wwd::setReversed (both, true).isEmpty() && both[0]->getOriginalFile() == both[1]->getOriginalFile());
        const auto cells = wwd::moveIntoCells ({ track->getClips()[0] }, 0);
        expectEquals (cells.size(), 1);
        auto* cell = dynamic_cast<te::AudioClipBase*> (cells[0]);
        const auto beats = cell->getLengthInBeats();
        expect (wwd::isReversed (*cell) && wwd::setReversed ({ cell }, false).isEmpty() && ! wwd::isReversed (*cell));
        expectWithinAbsoluteError (cell->getLengthInBeats().inBeats(), beats.inBeats(), 1.0e-6);

        beginTest ("Saved and opened again, it's still reversed and turns back");
        auto* left = dynamic_cast<te::AudioClipBase*> (track->getClips()[0]);
        expect (wwd::isReversed (*left) && song.save());
        wwd::Song reopened (t.engine, song.getFile());
        auto* read = dynamic_cast<te::AudioClipBase*> (te::findClipForID (reopened.getEdit(), left->itemID));
        expect (read != nullptr && wwd::isReversed (*read) && wwd::otherWayRound (*read) == wwd::otherWayRound (*left));
        expect (read != nullptr && ! wwd::otherWayRound (*read).getFullPathName().isEmpty() && wwd::setReversed ({ read }, false).isEmpty() && ! wwd::isReversed (*read));
    }

    void clipTests()
    {
        beginTest ("A file's name gives its tempo");
        for (const auto& [name, tempo] : { std::pair { "Break 92.5 BPM", 92.5 }, { "120bpm_kick", 120.0 }, { "loop_bpm-140", 140.0 }, { "A_174_bpm", 174.0 },
                                           { "808 kick", 0.0 }, { "take 12", 0.0 }, { "5bpm", 0.0 }, { "1995bpm", 0.0 }, { "bpmx 120", 0.0 } })
            expectEquals (wwd::tempoInName (name), tempo, name);

        wwd::test::TestEngine t;
        const auto seconds = [] (double s) { return te::TimePosition::fromSeconds (s); };
        const auto tone = t.folder.getChildFile ("tone.wav"), loop = t.folder.getChildFile ("loop 60bpm.wav");
        wwd::test::writeTone (tone);   // 1 s
        wwd::test::writeTone (loop);
        const auto pitch = 0.05 * rate / juce::MathConstants<double>::twoPi;
        wwd::Song song (t.engine, t.folder.getChildFile ("Time").getChildFile ("Time.wwdsong"));
        auto& edit = song.getEdit();
        edit.tempoSequence.getTempo (0)->setBpm (120.0);
        edit.clickTrackEnabled = false;
        auto* track = wwd::addAudioTrack (edit);
        const auto length = [] (te::Clip& clip) { return clip.getPosition().getLength().inSeconds(); };

        beginTest ("Following the tempo changes a clip's length, not its pitch; off puts it back sample for sample");
        {
            expect (wwd::dropAudioClips (edit, track, seconds (0.0), { tone }).isEmpty());
            auto* clip = dynamic_cast<te::AudioClipBase*> (track->getClips()[0]);
            const auto untouched = play (edit, 2.5);
            expect (! wwd::followsTempo (*clip) && wwd::soundTempo (*clip) == 0.0);

            wwd::setFollowsTempo (*clip, true);   // taken as at the song's tempo
            expectWithinAbsoluteError (wwd::soundTempo (*clip), 120.0, 0.001);
            expectWithinAbsoluteError (length (*clip), 1.0, 0.0001);
            wwd::setSoundTempo (*clip, 240.0);
            expectWithinAbsoluteError (length (*clip), 2.0, 0.0001);
            const auto slow = play (edit, 2.5);
            expectWithinAbsoluteError (pitchOf (slow, 9600, 86400), pitch, 3.0);
            expect (std::abs (slow[110000]) < 0.001f);

            edit.tempoSequence.getTempo (0)->setBpm (240.0);   // the song catches up with it
            expectWithinAbsoluteError (length (*clip), 1.0, 0.001);
            edit.tempoSequence.getTempo (0)->setBpm (120.0);

            wwd::setFollowsTempo (*clip, false);
            expectWithinAbsoluteError (length (*clip), 1.0, 0.0001);
            expect (clip->canUseProxy());
            const auto again = play (edit, 2.5);
            auto worst = 0.0f;
            for (size_t i = 0; i < again.size(); ++i)
                worst = std::max (worst, std::abs (again[i] - untouched[i]));
            expectEquals (worst, 0.0f);
        }

        beginTest ("Transpose changes the pitch, not the length; splitting a stretched clip carries on where it was");
        {
            auto* clip = dynamic_cast<te::AudioClipBase*> (track->getClips()[0]);
            wwd::setTranspose (*clip, 7.5);
            expectWithinAbsoluteError (length (*clip), 1.0, 0.0001);
            const auto up = play (edit, 1.5);
            expectWithinAbsoluteError (pitchOf (up, 9600, 43200), pitch * std::pow (2.0, 7.5 / 12.0), 4.0);
            wwd::setTranspose (*clip, 0.0);
            expect (clip->canUseProxy());

            wwd::setSoundTempo (*clip, 240.0);
            wwd::setFollowsTempo (*clip, true);
            const auto halves = wwd::splitClips ({ clip }, seconds (0.8));
            expect (halves.size() == 1);
            auto* right = dynamic_cast<te::AudioClipBase*> (halves.getFirst());
            const auto pieces = wwd::filePieces (*right, { te::TimePosition() + right->getPosition().getOffset(), right->getPosition().getLength() });
            expectEquals ((int) pieces.size(), 1);
            expectWithinAbsoluteError (pieces[0].file.getStart().inSeconds(), 0.4, 0.001);
            expectWithinAbsoluteError (pieces[0].file.getEnd().inSeconds(), 1.0, 0.001);
            for (te::Clip::Ptr c : juce::Array<te::Clip*> (track->getClips()))
                c->removeFromParent();
            expect (track->getClips().isEmpty());
        }

        beginTest ("Stretch by an edge: twice as long at half the speed and the same pitch, from either end, a loop with it, as far as its tempo goes");
        {
            auto clip = te::insertWaveClip (*track, "tone", tone, { te::TimeRange (seconds (1.0), seconds (1.5)), te::TimeDuration::fromSeconds (0.25) }, te::DeleteExistingClips::no);
            edit.getUndoManager().beginNewTransaction();
            for (const auto to : { 1.7, 2.6, 2.0 })   // as a drag gets there
                wwd::stretchSound (*clip, true, seconds (to));
            expect (wwd::followsTempo (*clip));
            expectWithinAbsoluteError (wwd::playSpeed (*clip), 0.5, 1e-6);
            expect (clip->getEditTimeRange() == te::TimeRange (seconds (1.0), seconds (2.0)));
            const auto played = wwd::playedPlaces (*clip);
            expectWithinAbsoluteError (played.getStart(), 0.25, 1e-4);
            expectWithinAbsoluteError (played.getEnd(), 0.75, 1e-4, "the same half second of it");
            expectWithinAbsoluteError (pitchOf (play (edit, 2.5), 52800, 91200), pitch, 3.0);
            wwd::undo (edit);
            expect (! wwd::followsTempo (*clip) && clip->getEditTimeRange() == te::TimeRange (seconds (1.0), seconds (1.5)), "one step");

            wwd::stretchSound (*clip, false, seconds (0.5));
            expectWithinAbsoluteError (clip->getPosition().getStart().inSeconds(), 0.5, 1e-6);
            expectWithinAbsoluteError (clip->getPosition().getEnd().inSeconds(), 1.5, 1e-6);
            expectWithinAbsoluteError (wwd::playedPlaces (*clip).getStart(), 0.25, 1e-4);
            wwd::stretchSound (*clip, true, seconds (60.0));
            expectWithinAbsoluteError (wwd::soundTempo (*clip), wwd::soundTempos.getEnd(), 1e-6);
            expectWithinAbsoluteError (length (*clip), 0.5 * wwd::soundTempos.getEnd() / 120.0, 1e-4);
            wwd::undo (edit);

            wwd::setLooping (*clip, true);
            wwd::stretchSound (*clip, true, seconds (3.0));   // four times
            expectWithinAbsoluteError (wwd::playSpeed (*clip), 0.3, 1e-6, "as far as its tempo goes");
            expectWithinAbsoluteError (clip->getLoopLength().inSeconds(), 0.5 / 0.3, 1e-4);
            clip->removeFromParent();
        }

        beginTest ("The rate to offer is the first sound's that the interface has and isn't at");
        {
            const juce::Array<double> has { 44100.0, 48000.0 };   // the tone is 48 kHz
            expectEquals (wwd::rateToOffer (t.engine, { tone }, has, 44100.0), 48000.0);
            expectEquals (wwd::rateToOffer (t.engine, { tone }, has, 48000.0), 0.0);
            expectEquals (wwd::rateToOffer (t.engine, { tone }, { 44100.0 }, 44100.0), 0.0);
        }

        beginTest ("A loop slower than the song takes the room it needs when dropped");
        {
            edit.tempoSequence.getTempo (0)->setBpm (30.0);
            expect (wwd::dropAudioClips (edit, track, seconds (1.2), { tone }).isEmpty());
            expect (wwd::dropAudioClips (edit, track, seconds (0.0), { loop }).isEmpty());
            expectWithinAbsoluteError (length (*track->getClips()[1]), 2.0, 0.0001);   // the later one in
            expectWithinAbsoluteError (track->getClips()[0]->getPosition().getStart().inSeconds(), 2.0, 0.0001);
            while (! track->getClips().isEmpty())
                track->getClips()[0]->removeFromParent();
            edit.tempoSequence.getTempo (0)->setBpm (120.0);
        }

        beginTest ("With the setting off, a loop comes in as it was made, its tempo known");
        {
            t.storage->set (wwd::settings::soundsFollow, false);
            expect (wwd::dropAudioClips (edit, track, seconds (0.0), { loop }).isEmpty());
            auto* clip = dynamic_cast<te::AudioClipBase*> (track->getClips()[0]);
            expect (clip != nullptr && ! wwd::followsTempo (*clip));
            expectWithinAbsoluteError (length (*clip), 1.0, 0.0001);
            wwd::setFollowsTempo (*clip, true);
            expectWithinAbsoluteError (length (*clip), 0.5, 0.0001, "a 60 bpm second in a song at 120");
            clip->removeFromParent();
            t.storage->reset (wwd::settings::soundsFollow);
        }

        beginTest ("A loop that says its tempo comes in following, stops at the next clip, undoes and reloads");
        {
            expect (wwd::dropAudioClips (edit, track, seconds (0.0), { loop, tone }).isEmpty());
            auto* clip = dynamic_cast<te::AudioClipBase*> (track->getClips()[0]);
            expect (wwd::followsTempo (*clip) && ! wwd::followsTempo (*track->getClips()[1]));
            expectWithinAbsoluteError (length (*clip), 0.5, 0.0001);   // a beat of 60 is a beat of 120
            expectWithinAbsoluteError (track->getClips()[1]->getPosition().getStart().inSeconds(), 0.5, 0.0001);
            edit.getUndoManager().beginNewTransaction();
            wwd::setFollowsTempo (*clip, false);
            expectWithinAbsoluteError (length (*clip), 0.5, 0.0001);   // no further than the next one
            wwd::setFollowsTempo (*clip, true);
            expectWithinAbsoluteError (length (*clip), 0.5, 0.0001);   // and all of its sound is still there
            for (const auto [bpm, lasts] : { std::pair { 120.0, 0.5 }, { 60.0, 0.5 }, { 30.0, 0.25 }, { 120.0, 0.5 }, { 30.0, 0.25 } })
            {
                wwd::setSoundTempo (*clip, bpm);
                expectWithinAbsoluteError (length (*clip), lasts, 0.0001);
            }
            wwd::undo (edit);
            clip = dynamic_cast<te::AudioClipBase*> (track->getClips()[0]);
            expect (wwd::followsTempo (*clip) && ! clip->canUseProxy());
            wwd::setPercussive (*clip, true);
            wwd::setTranspose (*clip, -3.0);
            expect (song.save());
            wwd::Song again (t.engine, song.getFile());
            auto* loaded = dynamic_cast<te::AudioClipBase*> (te::getAudioTracks (again.getEdit()).getLast()->getClips()[0]);
            expect (loaded != nullptr && wwd::followsTempo (*loaded) && wwd::isPercussive (*loaded) && ! loaded->canUseProxy());
            expectWithinAbsoluteError (wwd::soundTempo (*loaded), 60.0, 0.001);
            expectEquals (wwd::transposeOf (*loaded), -3.0);
        }

        beginTest ("A cell follows the tempo: a known one at once, any other from the tempo it was put in at");
        {
            auto* known = dynamic_cast<te::AudioClipBase*> (wwd::copyToCell (*track->getClips()[0], *track, 0));
            auto* other = dynamic_cast<te::AudioClipBase*> (wwd::copyToCell (*track->getClips()[1], *track, 1));
            expect (known != nullptr && other != nullptr && wwd::loops (*known) && wwd::loops (*other));
            expectWithinAbsoluteError (known->getLoopLengthBeats().inBeats(), 1.0, 0.001);
            expectWithinAbsoluteError (other->getLoopLengthBeats().inBeats(), 2.0, 0.001);
            expectWithinAbsoluteError (wwd::soundTempo (*other), 120.0, 0.001);
            auto* back = dynamic_cast<te::AudioClipBase*> (wwd::copyToTimeline (*known, *track, seconds (4.0)));
            expect (back != nullptr && wwd::followsTempo (*back) && ! back->canUseProxy());
            expectWithinAbsoluteError (length (*back), 0.5, 0.001);
        }

        // Three hits, 0.1, 0.4 and 0.7 s in: short bursts dying away over a quiet hum.
        const auto hits = t.folder.getChildFile ("hits.wav");
        {
            juce::AudioBuffer<float> buffer (1, 48000);
            for (int i = 0; i < 48000; ++i)
                buffer.setSample (0, i, 0.01f * std::sin ((float) i * 0.01f));
            for (const auto at : { 4800, 19200, 33600 })
                for (int i = 0; i < 4800; ++i)
                    buffer.addSample (0, at + i, 0.8f * std::exp ((float) -i / 600.0f) * std::sin ((float) i * 0.2f));
            std::unique_ptr<juce::AudioFormatWriter> writer (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (hits), 48000.0, 1, 24, {}, 0));
            writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
        }

        beginTest ("Hits are found where they start; a steady tone has only its start");
        {
            const auto onsetsOf = [] (const juce::File& file)
            {
                std::unique_ptr<juce::AudioFormatReader> reader (juce::WavAudioFormat().createReaderFor (file.createInputStream().release(), true));
                return wwd::findOnsets (*reader, false);
            };
            const auto found = onsetsOf (hits);
            expectEquals ((int) found.size(), 3);
            for (size_t i = 0; i < std::min<size_t> (3, found.size()); ++i)
                expectWithinAbsoluteError (found[i], 0.1 + 0.3 * (double) i, 0.002);
            expectEquals ((int) onsetsOf (tone).size(), 1);
        }

        beginTest ("Slicing puts each piece on a row and plays the same rhythm at any tempo");
        {
            const auto file = t.folder.getChildFile ("Slices.wav");
            juce::AudioBuffer<float> clicks (1, (int) (2.0 * rate));   // four hits over two seconds: 120 BPM
            clicks.clear();
            for (int i = 0; i < 4; ++i)
                for (int s = 0; s < 480; ++s)
                    clicks.setSample (0, (int) (i * 0.5 * rate) + s, (i + 1) * 0.2f);
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (new juce::FileOutputStream (file), rate, 1, 32, {}, 0))->writeFromAudioSampleBuffer (clicks, 0, clicks.getNumSamples());
            auto clip = wwd::addAudioTrack (edit)->insertWaveClip ("Clicks", file, { { seconds (1.0), seconds (3.0) }, {} }, false);
            const auto cuts = wwd::cutsEvery (*clip, 1.0);
            expectEquals ((int) cuts.size(), 3);
            for (size_t i = 0; i < cuts.size(); ++i)
                expectWithinAbsoluteError (cuts[i], 0.5 * (double) (i + 1), 1.0e-6);
            juce::String problem;
            edit.getUndoManager().beginNewTransaction();
            auto* sliced = wwd::sliceToBeat (*clip, cuts, problem);
            expect (sliced != nullptr && problem.isEmpty(), problem);
            const auto rows = wwd::rowsOf (*sliced);
            expectEquals (rows.size(), 4);
            auto* beat = dynamic_cast<te::MidiClip*> (sliced->getClips().getFirst());
            const auto notes = beat->getSequence().getNotes();
            expectEquals (notes.size(), 4);
            for (int i = 0; i < 4; ++i)
            {
                expectWithinAbsoluteError (rows[i]->start->getCurrentValue(), 25.0f * (float) i, 1.0e-3f);
                expectWithinAbsoluteError (rows[i]->end->getCurrentValue(), 25.0f * (float) (i + 1), 1.0e-3f);
                expectEquals (notes[i]->getNoteNumber(), rows[i]->getRowNote());
                expectWithinAbsoluteError (notes[i]->getStartBeat().inBeats(), (double) i, 1.0e-6);
            }
            // The pieces are the song's: a copy read from its state plays the same ones.
            edit.flushState();
            auto again = te::loadEditFromState (t.engine, edit.state.createCopy(), {});
            for (auto* other : te::getAudioTracks (*again))
                if (other->itemID == sliced->itemID)
                    for (int i = 0; i < 4; ++i)
                    {
                        expectWithinAbsoluteError (wwd::rowsOf (*other)[i]->start->getCurrentValue(), 25.0f * (float) i, 1.0e-3f, "saved");
                        expectWithinAbsoluteError (wwd::rowsOf (*other)[i]->noteLength->getCurrentValue(), 1.0f, 1.0e-3f, "saved");
                    }
            {
                juce::String none;
                expect (wwd::sliceToBeat (*clip, {}, none) == nullptr && none.isNotEmpty(), "nowhere to cut: says so and makes nothing");
            }
            expect (clip->isMuted());
            expect (beat->getEditTimeRange() == clip->getEditTimeRange());

            // Beats and places in the sound are each other's inverse, at another tempo too.
            wwd::setFollowsTempo (*clip, true);
            wwd::setSoundTempo (*clip, 60.0);
            for (const auto beat2 : { 0.0, 1.5, 4.0 })
                expectWithinAbsoluteError (wwd::placeOfBeat (*clip, wwd::beatOfPlace (*clip, beat2)), beat2, 1.0e-6);
            wwd::undo (edit);
            expect (! te::getAudioTracks (edit).contains (sliced), "one undo takes the beat track away");
            clip->getTrack()->edit.deleteTrack (clip->getTrack());
        }

        beginTest ("A marker pins a hit to a beat: heard there, drawn there, undone and split with its clip");
        {
            for (te::Clip::Ptr c : juce::Array<te::Clip*> (track->getClips()))
                c->removeFromParent();
            expect (wwd::dropAudioClips (edit, track, seconds (0.0), { hits }).isEmpty());
            auto* clip = dynamic_cast<te::AudioClipBase*> (track->getClips()[0]);
            const auto heardAt = [&] (double from)
            {
                const auto out = play (edit, 1.2);
                for (auto i = (size_t) (from * rate); i < out.size(); ++i)
                    if (std::abs (out[i]) > 0.1f)
                        return (double) i / rate;
                return 0.0;
            };
            expectWithinAbsoluteError (heardAt (0.25), 0.4, 0.002);

            edit.getUndoManager().beginNewTransaction();
            const auto mark = wwd::addWarpMark (*clip, 0.4);
            expectEquals (mark, 0);
            expect (wwd::followsTempo (*clip) && wwd::addWarpMark (*clip, 0.405) == 0 && wwd::warpMarks (*clip).size() == 1);
            expectWithinAbsoluteError (heardAt (0.25), 0.4, 0.005);   // nothing moves until it's moved
            edit.getUndoManager().beginNewTransaction();
            wwd::moveWarpMark (*clip, mark, 0.5);
            expectWithinAbsoluteError (heardAt (0.25), 0.5, 0.006);
            const auto pieces = wwd::filePieces (*clip, { seconds (0.0), seconds (1.0) });
            expectEquals ((int) pieces.size(), 2);
            expectWithinAbsoluteError (pieces[0].content.getEnd().inSeconds(), 0.5, 0.0001);
            expectWithinAbsoluteError (pieces[0].file.getEnd().inSeconds(), 0.4, 0.0001);

            wwd::moveWarpMark (*clip, mark, 5.0);   // no further than a squeeze of 4 to what's after it
            expectWithinAbsoluteError (wwd::warpMarks (*clip)[0].at, 0.85, 0.0001);
            wwd::undo (edit);
            expectWithinAbsoluteError (wwd::warpMarks (*clip)[0].at, 0.4, 0.0001);
            wwd::undo (edit);
            expect (wwd::warpMarks (*clip).empty() && ! wwd::followsTempo (*clip) && ! clip->getWarpTime());
            wwd::moveWarpMark (*clip, wwd::addWarpMark (*clip, 0.7), 0.75);   // after an undo Tracktion still hears them
            expectWithinAbsoluteError (heardAt (0.6), 0.75, 0.006);

            const auto halves = wwd::splitClips ({ clip }, seconds (0.6));
            expect (halves.size() == 1 && wwd::warpMarks (*dynamic_cast<te::AudioClipBase*> (halves.getFirst())).size() == 1);
            expectWithinAbsoluteError (heardAt (0.62), 0.75, 0.006);
            wwd::setFollowsTempo (*clip, false);
            expect (! clip->getWarpTime() && clip->canUseProxy() && wwd::warpMarks (*clip).empty());
            wwd::setFollowsTempo (*clip, true);
            expectEquals ((int) wwd::warpMarks (*clip).size(), 1);
            wwd::clearWarpMarks (*clip);
            expect (! clip->getWarpTime());
        }
    }

    void runTest() override
    {
        tempoTests();
        reverseTests();
        std::vector<float> tone (240000), clicks (240000, 0.0f);
        for (size_t i = 0; i < tone.size(); ++i)
            tone[i] = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 440.0 * (double) i / rate);
        for (size_t i = 24000; i < clicks.size(); i += 24000)   // a click every half second
            for (size_t n = 0; n < 48; ++n)
                clicks[i + n] = 0.8f * (1.0f - (float) n / 48.0f);
        const auto steady = [] (double speed) { return [speed] (size_t) { return speed; }; };

        beginTest ("At its own speed and pitch, sound passes through untouched");
        {
            expect (stretched (tone, 96000, 1.0, steady (1.0)) == std::vector<float> (tone.begin(), tone.begin() + 96000));
        }

        beginTest ("Speed keeps the pitch, pitch keeps the speed, and it starts at once at full strength");
        for (const auto [speed, pitch] : { std::pair { 0.5, 1.0 }, { 0.8, 1.0 }, { 1.25, 1.0 }, { 1.6, 1.0 }, { 2.5, 1.0 }, { 1.0, 1.5 }, { 1.0, 0.75 }, { 1.3, 1.2 } })
        {
            const auto name = juce::String (speed) + "x, pitch " + juce::String (pitch);
            const auto out = stretched (tone, 72000, pitch, steady (speed));
            expectWithinAbsoluteError (pitchOf (out, 9600, 57600), 440.0 * pitch, 4.0, name);
            const auto loudest = [&out] (size_t from, size_t to) { return *std::max_element (out.begin() + (std::ptrdiff_t) from, out.begin() + (std::ptrdiff_t) to); };
            expectWithinAbsoluteError (loudest (0, 960), 0.5f, 0.15f, name + ", start");
            expectWithinAbsoluteError (loudest (24000, 48000), 0.5f, 0.1f, name + ", later");
        }

        beginTest ("Clicks land where the speed puts them, from the start and after the speed changes");
        for (const auto options : { 0, (int) RubberBand::RubberBandStretcher::PercussiveOptions })
        {
            const auto check = [this] (const std::vector<float>& out, double expected, const juce::String& name)
            {
                const auto from = (size_t) std::max (0.0, expected - 4800.0), to = std::min (out.size(), (size_t) expected + 4800);
                const auto peak = std::max_element (out.begin() + (std::ptrdiff_t) from, out.begin() + (std::ptrdiff_t) to, [] (float a, float b) { return std::abs (a) < std::abs (b); });
                expectWithinAbsoluteError ((double) (peak - out.begin()), expected, 240.0, name);   // 5 ms
            };
            for (const auto speed : { 0.5, 0.8, 1.25, 1.6, 2.0 })
            {
                const auto out = stretched (clicks, 96000, 1.0, steady (speed), options);
                for (int k = 1; k * 24000 / speed < 90000.0; ++k)
                    check (out, k * 24000 / speed, juce::String (speed) + "x, click " + juce::String (k));
            }
            // Own speed for the first second (untouched), then 1.25, then its own again.
            const auto out = stretched (clicks, 144000, 1.0, [] (size_t at) { return at < 48000 || at >= 96000 ? 1.0 : 1.25; }, options);
            check (out, 24000.0, "before");
            check (out, 48128.0 + (72000.0 - 48128.0) / 1.25, "faster");
            check (out, 48128.0 + (96000.0 - 48128.0) / 1.25, "faster still");
            check (out, 96000.0 + (120000.0 - (48128.0 + (96000.0 - 48128.0) * 1.25)), "its own again");
        }

        clipTests();
    }
};

static TimeAndPitchTest timeAndPitchTest;
} // namespace
