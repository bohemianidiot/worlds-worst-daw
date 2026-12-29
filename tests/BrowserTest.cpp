#include "engine/AppSettings.h"
#include "engine/Browser.h"
#include "TestEngine.h"
#include "engine/Preview.h"

#if JUCE_WINDOWS
 #define NOMINMAX
 #include <windows.h>
#else
 #include <sys/stat.h>
 #include <unistd.h>
#endif

namespace
{
/** Sets or clears the OS's hidden flag, which is what the browser skips. */
void setHidden (const juce::File& file, bool hidden)
{
   #if JUCE_WINDOWS
    SetFileAttributesW (file.getFullPathName().toWideCharPointer(), hidden ? FILE_ATTRIBUTE_HIDDEN : FILE_ATTRIBUTE_NORMAL);
   #else
    chflags (file.getFullPathName().toRawUTF8(), hidden ? UF_HIDDEN : 0);
   #endif
}

juce::File tempFolder()
{
    auto folder = wwd::test::scratchFolder ("browser");
    folder.createDirectory();
    return folder;
}

juce::StringArray names (const std::vector<wwd::BrowserEntry>& entries)
{
    juce::StringArray result;
    for (const auto& e : entries)
        result.add (e.file.getFileName() + (e.isFolder ? "/" : ""));
    return result;
}

/** A preview sound: `length` samples of `value` at `rate`. */
std::unique_ptr<wwd::PreviewSound> constantSound (int length, double rate, float value = 1.0f)
{
    auto sound = std::make_unique<wwd::PreviewSound>();
    sound->data.rate = rate;
    sound->data.audio.setSize (2, length);
    for (int ch = 0; ch < 2; ++ch)
        juce::FloatVectorOperations::fill (sound->data.audio.getWritePointer (ch), value, length);
    return sound;
}

/** Renders `length` samples in 256-sample blocks, calling `between (start)` before each block. */
juce::AudioBuffer<float> render (wwd::Preview& preview, int length, std::function<void (int)> between = {})
{
    juce::AudioBuffer<float> out (2, length);
    out.clear();
    for (int start = 0; start < length; start += 256)
    {
        if (between != nullptr)
            between (start);
        preview.render (out.getWritePointer (0, start), out.getWritePointer (1, start), std::min (256, length - start));
    }
    return out;
}

int lastSound (const juce::AudioBuffer<float>& buffer)
{
    for (int i = buffer.getNumSamples(); --i >= 0;)
        if (std::abs (buffer.getSample (0, i)) > 1.0e-6f)
            return i;
    return -1;
}

class BrowserTest final : public juce::UnitTest
{
public:
    BrowserTest() : UnitTest ("Browser: places, listing, preview", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("Listing: folders then sounds, A-Z, skipping other files and hidden ones");
        {
            const auto folder = tempFolder();
            for (auto* file : { "b kick.wav", "A snare.WAV", "pad.flac", "notes.txt", "hidden.wav", "loop.ogg", "tone.aiff", "song.mp3" })
                folder.getChildFile (file).replaceWithText ("x");
            folder.getChildFile ("Kits").createDirectory();
            folder.getChildFile ("808 Kit").createDirectory();
            folder.getChildFile ("Secret").createDirectory();
            setHidden (folder.getChildFile ("hidden.wav"), true);
            setHidden (folder.getChildFile ("Secret"), true);

            expectEquals (names (wwd::listFolder (folder)).joinIntoString ("|"),
                          juce::String ("808 Kit/|Kits/|A snare.WAV|b kick.wav|loop.ogg|pad.flac|song.mp3|tone.aiff"));
            expect (wwd::listFolder (folder.getChildFile ("Gone")).empty());

            juce::AudioFormatManager formats;   // every listed kind can be read (MP3 needs JUCE_USE_MP3AUDIOFORMAT)
            formats.registerBasicFormats();
            for (auto* extension : { ".wav", ".aiff", ".flac", ".ogg", ".mp3" })
                expect (formats.findFormatForFileExtension (extension) != nullptr, extension);

            folder.getChildFile ("Tune").createDirectory();   // a song's folder is the song
            folder.getChildFile ("Tune").getChildFile ("Tune.wwdsong").replaceWithText ("x");
            folder.getChildFile ("Tune").getChildFile ("Tune.wwdsong.autosave").replaceWithText ("x");
            expect (names (wwd::listFolder (folder)).contains ("Tune.wwdsong") && ! names (wwd::listFolder (folder)).contains ("Tune/"));
            expectEquals (names (wwd::listFolder (folder.getChildFile ("Tune"))).joinIntoString ("|"), juce::String ("Tune.wwdsong"));

            setHidden (folder.getChildFile ("hidden.wav"), false);
            setHidden (folder.getChildFile ("Secret"), false);
            folder.deleteRecursively();
        }

        beginTest ("Index: counts every sound in a place; a missing place is empty; it stops at the cap");
        {
            const auto place = tempFolder();
            for (auto* path : { "808 Kit/Kick Hard.wav", "808 Kit/Snare.wav", "Other/Kick.wav", "Big Kick.wav", "Deep/Er/Pad.flac",
                                "Other/readme.txt", "Secret/Hidden.wav" })
            {
                place.getChildFile (path).getParentDirectory().createDirectory();
                place.getChildFile (path).replaceWithText ("x");
            }
            setHidden (place.getChildFile ("Secret"), true);

            std::atomic<int> counted { 0 };
            const auto index = std::make_shared<const wwd::PlaceIndex> (wwd::indexPlace (place, &counted));
            expectEquals ((int) index->sounds.size(), 5);
            expectEquals (counted.load(), 5);
            expect (! index->capped);
            expect (wwd::indexPlace (place.getChildFile ("Gone")).sounds.empty());
            const auto capped = wwd::indexPlace (place, nullptr, 3);
            expect (capped.capped && capped.sounds.size() == 3);

            beginTest ("Search: every word, in the name or a folder, any order, ignoring case; names starting with a word first");
            const std::vector<std::shared_ptr<const wwd::PlaceIndex>> all { index };
            const auto kick808 = wwd::search (all, "kick 808");
            expectEquals (kick808.total, 1);
            expect (kick808.shown[0].file == place.getChildFile ("808 Kit/Kick Hard.wav"));
            expectEquals (kick808.shown[0].folder, juce::String ("808 Kit"));
            expect (kick808.shown[0].place == place);

            juce::StringArray order;
            for (const auto& r : wwd::search (all, "KICK").shown)
                order.add (r.file.getFileName());
            expectEquals (order.joinIntoString ("|"), juce::String ("Kick Hard.wav|Kick.wav|Big Kick.wav"));

            const auto limited = wwd::search (all, "kick", 2);
            expect (limited.shown.size() == 2 && limited.total == 3);
            expectEquals (wwd::search (all, "  ").total, 0);
            expectEquals (wwd::search (all, "deep pad").shown[0].folder, juce::String ("Deep/Er"));
            expectEquals (wwd::search (all, "big").shown[0].folder, juce::String());   // at the top of the place

            setHidden (place.getChildFile ("Secret"), false);
            place.deleteRecursively();
        }

        beginTest ("Places round-trip through the preferences");
        {
            const auto prefs = tempFolder();
            const auto a = prefs.getChildFile ("Samples/Drums"), b = prefs.getChildFile ("Splice"), c = prefs.getChildFile ("Gone");
            {
                wwd::AppPropertyStorage storage (prefs);
                wwd::Places places (storage);
                expect (places.getFolders().isEmpty());
                places.add (a);
                places.add (b);
                places.add (c);
                places.add (a);   // already there: stays first
                places.move (2, -1);
                places.remove (0);
                expect (places.getFolders() == juce::Array<juce::File> { c, b });
                expect (storage.getBrowserShown (true) && ! storage.getBrowserShown (false));
                expectEquals (storage.get (wwd::settings::previewGain), -6.0f);
                storage.flushSettingsToDisk();
            }
            wwd::AppPropertyStorage storage (prefs);
            expect (wwd::Places (storage).getFolders() == juce::Array<juce::File> { c, b });
            prefs.deleteRecursively();
        }

        beginTest ("Favourites round-trip through the preferences; This song finds every sound under assets");
        {
            const auto prefs = tempFolder();
            const auto assets = prefs.getChildFile ("assets");
            const auto loop = assets.getChildFile ("samples/b loop.wav"), take = assets.getChildFile ("a take.wav");
            for (const auto& f : { loop, take, assets.getChildFile ("notes.txt"), assets.getChildFile ("samples/kit.mid") })
                expect (f.create().wasOk());
            {
                wwd::AppPropertyStorage storage (prefs);
                wwd::Places places (storage);
                places.setFavourite (loop, true);
                places.setFavourite (take, true);
                places.setFavourite (prefs.getChildFile ("gone.wav"), true);
                places.setFavourite (take, false);
                storage.flushSettingsToDisk();
            }
            wwd::AppPropertyStorage storage (prefs);
            wwd::Places places (storage);
            expect (places.isFavourite (loop) && ! places.isFavourite (take));
            expectEquals (places.getFavourites().size(), 2);
            const auto kept = wwd::keptFiles (places.getFavourites());
            expect (kept.size() == 1 && kept[0].file == loop, "one whose file is gone isn't listed, and stays kept");

            const auto sounds = wwd::soundsIn (assets);
            expect (sounds.size() == 2 && sounds[0].file == take && sounds[1].file == loop);
            prefs.deleteRecursively();
        }

        beginTest ("Preview: 44.1 kHz into a 48 kHz device, at the set gain, ramped in");
        {
            wwd::Preview preview (nullptr);
            preview.setGainDb (-6.0f);
            preview.prepare (48000.0);
            preview.setSound (constantSound (4410, 44100.0));   // 0.1 s
            preview.playFrom (0.0);
            const auto out = render (preview, 6000);

            expect (std::abs (lastSound (out) - 4800) <= 2, "length " + juce::String (lastSound (out)));
            const auto gain = juce::Decibels::decibelsToGain (-6.0f);
            expect (out.getSample (0, 0) < 0.01f);
            expectWithinAbsoluteError (out.getSample (0, 120), 0.5f * gain, 0.01f);   // halfway through the 5 ms fade in
            expectWithinAbsoluteError (out.getSample (0, 240), gain, 1.0e-4f);
            expectWithinAbsoluteError (out.getSample (1, 3000), gain, 1.0e-4f);
            for (int i = 1; i <= 240; ++i)
                expect (out.getSample (0, i) >= out.getSample (0, i - 1));
            expectEquals (preview.getPosition(), -1.0);
        }

        beginTest ("Preview: stopping fades out over 5 ms; playing again restarts after a fade");
        {
            wwd::Preview preview (nullptr);
            preview.setGainDb (0.0f);
            preview.prepare (48000.0);
            preview.setSound (constantSound (48000, 48000.0));
            preview.playFrom (0.0);
            const auto out = render (preview, 2048, [&] (int start) { if (start == 1024) preview.stop(); });

            expectWithinAbsoluteError (out.getSample (0, 1023), 1.0f, 1.0e-4f);
            expectWithinAbsoluteError (out.getSample (0, 1024 + 120), 0.5f, 0.01f);
            expectEquals (lastSound (out), 1024 + 239);
            for (int i = 1025; i < 1024 + 240; ++i)
                expect (out.getSample (0, i) <= out.getSample (0, i - 1));

            preview.playFrom (0.0);
            const auto again = render (preview, 1024, [&] (int start) { if (start == 512) preview.playFrom (0.0); });
            expectWithinAbsoluteError (again.getSample (0, 511), 1.0f, 1.0e-4f);
            expect (again.getSample (0, 512 + 239) < 0.01f);   // the cut reaches silence before the restart
            expectWithinAbsoluteError (again.getSample (0, 1023), 1.0f, 1.0e-4f);
        }

        beginTest ("Preview: a new sound waits for the old one's fade, and stops on request");
        {
            wwd::Preview preview (nullptr);
            preview.setGainDb (0.0f);
            preview.prepare (48000.0);
            preview.setSound (constantSound (48000, 48000.0, 1.0f));
            preview.playFrom (0.0);
            render (preview, 512);

            preview.setSound (constantSound (48000, 48000.0, -1.0f));   // swapped in while the first still plays
            preview.playFrom (0.0);
            const auto out = render (preview, 1024);
            expectWithinAbsoluteError (out.getSample (0, 120), 0.5f, 0.01f);    // the first fading out
            expect (std::abs (out.getSample (0, 240)) < 0.01f);
            expectWithinAbsoluteError (out.getSample (0, 600), -1.0f, 1.0e-4f); // then the second, faded in

            const auto stopping = render (preview, 256, [&] (int) { preview.stop(); });
            expect (lastSound (stopping) < 240);
            expectEquals (lastSound (render (preview, 256)), -1);
        }

        beginTest ("Preview: the end of the sound fades out over 5 ms");
        {
            wwd::Preview preview (nullptr);
            preview.setGainDb (0.0f);
            preview.prepare (48000.0);
            preview.setSound (constantSound (1000, 48000.0));
            preview.playFrom (0.0);
            const auto out = render (preview, 2048);
            expectWithinAbsoluteError (out.getSample (0, 700), 1.0f, 1.0e-4f);
            expectWithinAbsoluteError (out.getSample (0, 880), 0.5f, 0.01f);
            expect (out.getSample (0, 999) < 0.01f);
            expectEquals (lastSound (out), 999);
        }

        beginTest ("Preview: waits for its beat to the sample, cutting what plays at once; stopping while it waits cancels it");
        {
            wwd::Preview preview (nullptr);
            preview.setGainDb (0.0f);
            preview.prepare (48000.0);
            preview.setSound (constantSound (48000, 48000.0));
            preview.playFrom (0.0);
            render (preview, 512);
            const auto from = 7.0;   // the stream time of the next block
            const auto timed = [&] (int length)
            {
                juce::AudioBuffer<float> out (2, length);
                out.clear();
                for (int start = 0; start < length; start += 256)
                    preview.render (out.getWritePointer (0, start), out.getWritePointer (1, start), std::min (256, length - start), from + start / 48000.0);
                return out;
            };
            preview.playAt (0.0, from + 1000 / 48000.0);
            const auto out = timed (2048);
            expect (std::abs (out.getSample (0, 241)) < 1.0e-6f && std::abs (out.getSample (0, 999)) < 1.0e-6f, "silent until the beat");
            int first = 300;
            while (first < 2048 && out.getSample (0, first) == 0.0f)
                ++first;
            expect (std::abs (first - 1001) <= 1, "starts at " + juce::String (first));
            preview.playAt (0.0, from + 1.0);
            timed (512);
            preview.stop();
            expectEquals (lastSound (timed (48128)), -1);
        }

        beginTest ("Preview: stretched, it lasts as long as it should, at its own pitch, and tells its place in the file");
        {
            auto sound = constantSound (44100, 44100.0);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 44100; ++i)
                    sound->data.audio.setSample (ch, i, 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 441.0 * i / 44100.0));
            wwd::stretchPreview (*sound, 2.0);
            expectEquals (sound->data.audio.getNumSamples(), 22050);
            int crossings = 0;
            for (int i = 5001; i < 15001; ++i)
                crossings += sound->data.audio.getSample (0, i - 1) < 0.0f && sound->data.audio.getSample (0, i) >= 0.0f ? 1 : 0;
            expectWithinAbsoluteError (crossings, 100, 2);
            wwd::Preview preview (nullptr);
            preview.prepare (44100.0);
            preview.setSound (std::move (sound));
            preview.playFrom (0.5);
            render (preview, 4410);
            expectWithinAbsoluteError (preview.getPosition(), 0.7, 0.001);
        }
    }
};

static BrowserTest browserTest;
} // namespace
