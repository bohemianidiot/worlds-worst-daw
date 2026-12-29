#include "engine/Export.h"
#include "engine/Timeline.h"
#include "engine/Mixer.h"
#include "engine/Song.h"
#include "TestEngine.h"

void pumpMessages (int milliseconds);   // tests/platform

namespace
{
namespace te = tracktion;

te::ClipPosition at (double start, double length)
{
    return { te::TimeRange (te::TimePosition::fromSeconds (start), te::TimeDuration::fromSeconds (length)) };
}

/** A written WAV's length in seconds and its peak, or {-1, 0} if it can't be read. */
std::pair<double, float> readBack (const juce::File& file)
{
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (file.createInputStream().release(), true));
    if (reader == nullptr)
        return { -1.0, 0.0f };
    juce::AudioBuffer<float> buffer ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&buffer, 0, (int) reader->lengthInSamples, 0, true, true);
    return { (double) reader->lengthInSamples / reader->sampleRate, buffer.getMagnitude (0, buffer.getNumSamples()) };
}

class ExportTest final : public juce::UnitTest
{
public:
    ExportTest() : UnitTest ("Export: mix, loop, stems", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        const auto tone = t.folder.getChildFile ("tone.wav");
        wwd::test::writeTone (tone);
        const auto out = t.folder.getChildFile ("exports");

        auto edit = te::createEmptyEdit (t.engine, {});
        wwd::applySongDefaults (*edit);
        auto* vox = wwd::addAudioTrack (*edit);
        vox->setName ("Vox");
        auto* bass = wwd::addAudioTrack (*edit);
        bass->setName ("Bass");
        te::insertWaveClip (*vox, "a", tone, at (0.0, 1.0), te::DeleteExistingClips::no);
        auto* bus = wwd::addBus (*edit);
        wwd::setOutput (*vox, bus);

        const auto render = [&] (wwd::ExportRange range, bool stems)
        {
            const auto renders = wwd::exportRenders (*edit, out, "Song", range, stems, 24, 48000.0);
            std::atomic<float> progress { 0.0f };
            std::atomic<bool> cancel { false };
            const te::Edit::ScopedRenderStatus status (*edit, true);
            wwd::RenderBatch batch (renders);
            expectEquals (batch.run (progress, cancel), juce::String());
            expectEquals (progress.load(), 1.0f);
            return renders;
        };

        beginTest ("The song range ends where the last clip ends");
        expectWithinAbsoluteError (wwd::songRange (*edit).getEnd().inSeconds(), 1.0, 1e-9);

        beginTest ("A mix of the song: the clips, with the tail cut at silence");
        {
            const auto renders = render (wwd::ExportRange::song, false);
            expectEquals ((int) renders.size(), 1);
            expectEquals (renders[0].destFile.getFileName(), juce::String ("Song.wav"));
            const auto [length, peak] = readBack (renders[0].destFile);
            expectGreaterOrEqual (length, 1.0);
            expectLessThan (length, 5.0);
            expectGreaterThan (peak, 0.1f);
        }

        beginTest ("16 bits are dithered, 24 aren't; the file is at the rate asked for");
        {
            for (const auto sampleRate : { 44100.0, 96000.0 })
            {
                const auto p = wwd::exportRenders (*edit, out.getChildFile ("rates"), "Song", wwd::ExportRange::song, false, 16, sampleRate);
                expect (p[0].ditheringEnabled);
                std::atomic<float> progress { 0.0f };
                std::atomic<bool> cancel { false };
                const te::Edit::ScopedRenderStatus status (*edit, true);
                wwd::RenderBatch batch (p);
                expectEquals (batch.run (progress, cancel), juce::String());
                juce::WavAudioFormat wav;
                std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (p[0].destFile.createInputStream().release(), true));
                expect (reader != nullptr && reader->bitsPerSample == 16);
                if (reader != nullptr)
                    expectEquals (reader->sampleRate, sampleRate);
                expectGreaterOrEqual (readBack (p[0].destFile).first, 0.999);
            }
            expect (! wwd::exportRenders (*edit, out, "Song", wwd::ExportRange::song, false, 24, 48000.0)[0].ditheringEnabled);
        }

        beginTest ("A second export of the same name doesn't overwrite the first");
        expectEquals (render (wwd::ExportRange::song, false)[0].destFile.getFileName(), juce::String ("Song 2.wav"));

        beginTest ("A loop export is exactly the loop long");
        {
            edit->getTransport().setLoopRange ({ te::TimePosition::fromSeconds (0.25), te::TimePosition::fromSeconds (0.75) });
            const auto [length, peak] = readBack (render (wwd::ExportRange::loop, false)[0].destFile);
            expectWithinAbsoluteError (length, 0.5, 0.01);
            expectGreaterThan (peak, 0.1f);
        }

        beginTest ("A section exports exactly its length, named after it; the list names each, numbering a name used twice");
        {
            // 120 BPM: a bar is 2 s. Sections over bar 1 and bar 2, both called Chorus.
            auto* first = wwd::addSection (*edit, te::TimeRange (te::TimePosition(), te::TimePosition::fromSeconds (1.0)));
            auto* second = wwd::addSection (*edit, te::TimeRange (te::TimePosition::fromSeconds (2.0), te::TimePosition::fromSeconds (6.0)));
            first->setName ("Chorus");
            second->setName ("Chorus");
            const auto list = wwd::sectionRanges (*edit);
            expectEquals ((int) list.size(), 2);
            expectEquals (list[0].first, juce::String ("Section: Chorus (bars 1)"));
            expectEquals (list[1].first, juce::String (juce::CharPointer_UTF8 ("Section: Chorus 2 (bars 2\xe2\x80\x93" "3)")));
            const auto renders = render (list[0].second, false);
            expectEquals (renders[0].destFile.getFileName(), juce::String ("Song - Chorus.wav"));
            const auto [length, peak] = readBack (renders[0].destFile);
            expectWithinAbsoluteError (length, 2.0, 0.01);
            expectGreaterThan (peak, 0.1f);
            second->removeFromParent();
            expect (! list[1].second.timeIn (*edit).has_value(), "a section that's gone has no range");
            first->removeFromParent();
        }

        beginTest ("Stems: one per track to Main and per bus, numbered in track order; a track routed into a bus is in the bus's stem");
        {
            const auto renders = render (wwd::ExportRange::song, true);
            juce::StringArray names;
            for (const auto& r : renders)
                names.add (r.destFile.getFileName());
            expectEquals (names.joinIntoString (", "), juce::String ("01 Track 1.wav, 03 Bass.wav, 04 Bus 1.wav"));
            expectEquals (renders[0].destFile.getParentDirectory().getFileName(), juce::String ("Song stems"));
            expectLessThan (readBack (renders[1].destFile).second, 0.001f);      // Bass: no clips
            expectGreaterThan (readBack (renders[2].destFile).second, 0.1f);    // the bus, with Vox in it
        }

        beginTest ("What a send feeds a bus is in the bus's stem, without its source's own output, and the song is as it was");
        {
            auto sends = te::createEmptyEdit (t.engine, {});
            wwd::applySongDefaults (*sends);
            auto* keys = te::getAudioTracks (*sends)[0];
            te::insertWaveClip (*keys, "k", tone, at (0.0, 1.0), te::DeleteExistingClips::no);
            auto* reverb = wwd::addBus (*sends);
            wwd::addSend (*keys, *reverb);
            const auto renders = wwd::exportRenders (*sends, out.getChildFile ("sends"), "Sends", wwd::ExportRange::song, true, 24, 48000.0);
            std::atomic<float> progress { 0.0f };
            std::atomic<bool> cancel { false };
            {
                const te::Edit::ScopedRenderStatus status (*sends, true);
                wwd::RenderBatch batch (renders);
                expectEquals (batch.run (progress, cancel), juce::String());
            }
            expectEquals ((int) renders.size(), 2);
            expectGreaterThan (readBack (renders[0].destFile).second, 0.1f);   // Keys, dry
            const auto wet = readBack (renders[1].destFile).second;
            expectGreaterThan (wet, 0.1f);   // what the send feeds it...
            expectWithinAbsoluteError (wet, readBack (renders[0].destFile).second, 0.05f);   // ...and Keys only once
            expectEquals (te::getAudioTracks (*sends).size(), 2);
            expect (wwd::outputOf (*keys) == nullptr);
        }

        beginTest ("A cancelled export leaves no files behind");
        {
            const auto renders = wwd::exportRenders (*edit, out.getChildFile ("cancelled"), "Song", wwd::ExportRange::song, true, 24, 48000.0);
            std::atomic<float> progress { 0.0f };
            std::atomic<bool> cancel { true };
            {
                const te::Edit::ScopedRenderStatus status (*edit, true);
                wwd::RenderBatch batch (renders);
                expectEquals (batch.run (progress, cancel), juce::String ("Export cancelled."));
            }
            for (const auto& r : renders)
                expect (! r.destFile.exists(), r.destFile.getFileName());
        }

        beginTest ("Cancel comes back while the render waits for the window's thread, and leaves no files or folder");
        {
            const auto folder = out.getChildFile ("cancelled by hand");
            wwd::Exporter exporter;
            exporter.start (wwd::exportRenders (*edit, folder, "Song", wwd::ExportRange::song, false, 24, 48000.0), [this] (const juce::String&) { expect (false, "a cancelled export has no result"); });
            juce::Thread::sleep (200);   // to where it asks for this thread, which is here
            expect (exporter.isRunning());
            exporter.cancel();
            expect (! exporter.isRunning());
            expect (! folder.exists());

            // Part way through writing, which needs this thread's messages to begin.
            exporter.start (wwd::exportRenders (*edit, folder, "Song", wwd::ExportRange::song, false, 24, 48000.0), [this] (const juce::String&) { expect (false, "a cancelled export has no result"); });
            for (int i = 0; i < 1000 && exporter.getProgress() <= 0.0f; ++i)
                pumpMessages (5);
            expect (exporter.isRunning() && exporter.getProgress() > 0.0f);
            exporter.cancel();
            expect (! folder.exists());

            // And left alone, it finishes, with this thread free again.
            juce::String result = "none";
            exporter.start (wwd::exportRenders (*edit, folder, "Song", wwd::ExportRange::song, false, 24, 48000.0), [&result] (const juce::String& error) { result = error; });
            for (int i = 0; i < 4000 && exporter.isRunning(); ++i)
                pumpMessages (5);
            expectEquals (result, juce::String());
            expectEquals (folder.getNumberOfChildFiles (juce::File::findFiles), 1);
        }
    }
};

const ExportTest exportTest;
} // namespace
