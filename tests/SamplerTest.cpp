#include "engine/Automation.h"
#include "engine/Beat.h"
#include "engine/Sampler.h"
#include "engine/Song.h"
#include "engine/WholeFile.h"
#include "ui/DeviceFace.h"
#include "ui/theme/ThemeLookAndFeel.h"
#include "ui/theme/ThemeManager.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
constexpr double rate = 48000.0;
constexpr int block = 512;

/** A mono 48 kHz WAV: `fill (i)` for each sample. */
void writeWav (const juce::File& file, int length, std::function<float (int)> fill)
{
    file.getParentDirectory().createDirectory();
    juce::AudioBuffer<float> buffer (1, length);
    for (int i = 0; i < length; ++i)
        buffer.setSample (0, i, fill (i));
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (file), rate, 1, 32, {}, 0));
    writer->writeFromAudioSampleBuffer (buffer, 0, length);
}

float noise (int i) { return 0.5f * (float) std::sin (i * 0.37) * (float) std::cos (i * 0.051); }   // deterministic, varied
float dc (int)      { return 0.5f; }

struct Event { int at; juce::MidiMessage message; };

/** Runs `length` samples through the Sampler in 512-sample blocks, with each event at its sample. */
juce::AudioBuffer<float> render (te::Plugin& plugin, int length, const std::vector<Event>& events)
{
    plugin.initialise ({ {}, rate, block });
    juce::AudioBuffer<float> buffer (2, length);
    buffer.clear();
    te::MidiMessageArray midi;
    for (int start = 0; start < length; start += block)
    {
        const auto n = std::min (block, length - start);
        midi.clear();
        for (const auto& e : events)
            if (e.at >= start && e.at < start + n)
                midi.addMidiMessage (e.message, (e.at - start) / rate, {});
        plugin.applyToBuffer ({ &buffer, juce::AudioChannelSet::stereo(), start, n, &midi, 0.0, {}, true, false, false, false });
    }
    return buffer;
}

int lastSound (const juce::AudioBuffer<float>& buffer)
{
    for (int i = buffer.getNumSamples(); --i >= 0;)
        if (std::abs (buffer.getSample (0, i)) > 1.0e-6f)
            return i;
    return -1;
}

juce::MidiMessage on (int note, int velocity = 127) { return juce::MidiMessage::noteOn (1, note, (juce::uint8) velocity); }
juce::MidiMessage off (int note)                    { return juce::MidiMessage::noteOff (1, note); }

class SamplerTest final : public juce::UnitTest
{
public:
    SamplerTest() : UnitTest ("Sampler: voices, envelope, samples in the song", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        const auto songFile = t.folder.getChildFile ("Songs/Beat/Beat.wwdsong");
        const auto sources = t.folder.getChildFile ("Sources");
        writeWav (sources.getChildFile ("noise.wav"), 4800, noise);
        writeWav (sources.getChildFile ("dc.wav"), 48000, dc);

        wwd::Song song (t.engine, songFile);
        auto& edit = song.getEdit();
        const auto sampler = [&] (const char* file)
        {
            auto plugin = edit.getPluginCache().createNewPlugin (wwd::SamplerPlugin::xmlTypeName, {});
            auto& s = dynamic_cast<wwd::SamplerPlugin&> (*plugin);
            expectEquals (wwd::loadSample (s, sources.getChildFile (file)), juce::String());
            wwd::test::waitForLoad (s);
            expect (s.getStatus() == wwd::SamplerPlugin::Status::ready);
            return plugin;
        };

        beginTest ("A note at the Root key plays the sample back sample for sample");
        {
            auto plugin = sampler ("noise.wav");
            auto& s = dynamic_cast<wwd::SamplerPlugin&> (*plugin);
            s.velocity->setParameter (0.0f, juce::dontSendNotification);
            const auto out = render (s, 6000, { { 0, on (60, 30) } });
            float worst = 0.0f;
            for (int i = 0; i < 4800; ++i)
                worst = std::max ({ worst, std::abs (out.getSample (0, i) - noise (i)), std::abs (out.getSample (1, i) - noise (i)) });
            expectLessThan (worst, 1.0e-5f);
            expectEquals (lastSound (out), 4799);
        }

        beginTest ("12 semitones up lasts half as long");
        {
            auto plugin = sampler ("noise.wav");
            const auto out = render (*plugin, 6000, { { 0, on (72) } });
            expectWithinAbsoluteError (lastSound (out), 2399, 2);
        }

        beginTest ("The fade on its picture is Attack, as long as it lasts there, whatever Tune makes of the sample");
        {
            wwd::ThemeLookAndFeel lookAndFeel;
            lookAndFeel.apply (wwd::ThemeManager::graphite());
            juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
            auto plugin = sampler ("dc.wav");   // a second long
            auto& s = dynamic_cast<wwd::SamplerPlugin&> (*plugin);
            auto face = wwd::DeviceFace::forPlugin (s);
            face->setSize (400, 200);
            const auto dragFade = [&] (float fromX, float toX, float y = 32.0f)   // near the top, under Start's dot; across half the picture
            {
                const auto mouse = [&] (float x)
                {
                    const auto now = juce::Time::getCurrentTime();
                    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), { x, y }, juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                             face.get(), face.get(), now, { fromX, y }, now, 1, true);
                };
                juce::Component& c = *face;
                c.mouseDown (mouse (fromX));
                c.mouseDrag (mouse (toX));
                c.mouseUp (mouse (toX));
                return s.attack->getCurrentValue();
            };
            expectWithinAbsoluteError (dragFade (10.0f, 200.0f), 0.5f / 0.875f, 0.03f);
            s.attack->setParameter (0.0f, juce::sendNotification);
            s.tune->setParameter (12.0f, juce::sendNotification);
            expectWithinAbsoluteError (s.getSecondsTuned(), 0.5, 0.001);
            expectWithinAbsoluteError (dragFade (10.0f, 200.0f), 0.25f / 0.875f, 0.03f);
            s.attack->setParameter (2.0f, juce::sendNotification);   // longer than the sound: its dot waits under End's
            expectEquals (dragFade (390.0f, 200.0f, 12.0f), 2.0f, "End's dot is still End's");
            expectLessThan (s.end->getCurrentValue(), 60.0f);
            s.end->setParameter (100.0f, juce::sendNotification);
            s.attack->setParameter (0.0f, juce::sendNotification);
            s.reverse->setParameter (1.0f, juce::sendNotification);
            expectWithinAbsoluteError (dragFade (390.0f, 200.0f), 0.25f / 0.875f, 0.03f, "backwards it starts at End");
            expectEquals (s.start->getCurrentValue(), 0.0f);
            expectEquals (s.end->getCurrentValue(), 100.0f);
            face.reset();
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        }

        beginTest ("A beat row answers only its note, plays it at a C4's pitch, and takes a Pitch sent just before it");
        {
            auto plugin = sampler ("noise.wav");
            auto& s = dynamic_cast<wwd::SamplerPlugin&> (*plugin);
            s.setRowNote (36);
            expectEquals (lastSound (render (s, 6000, { { 0, on (37) } })), -1);
            expectEquals (lastSound (render (s, 6000, { { 0, on (36) } })), 4799);
            const auto up = juce::MidiMessage::aftertouchChange (1, 36, wwd::SamplerPlugin::pitchCentre + 12);
            expectWithinAbsoluteError (lastSound (render (s, 6000, { { 0, up }, { 0, on (36) } })), 2399, 2);
            expectEquals (lastSound (render (s, 6000, { { 0, on (36) }, { 0, up } })), 4799, "a pad's pressure after its hit doesn't retune it");
            expectEquals (lastSound (render (s, 6000, { { 0, up }, { 100, on (36) } })), 4899, "a Pitch on another sample is ignored");
            s.setRowNote (-1);
            expectWithinAbsoluteError (lastSound (render (s, 6000, { { 0, on (72) } })), 2399, 2);
        }

        beginTest ("Velocity 64 at Velocity 100% is -12 dB");
        {
            auto plugin = sampler ("dc.wav");
            auto& s = dynamic_cast<wwd::SamplerPlugin&> (*plugin);
            s.velocity->setParameter (100.0f, juce::dontSendNotification);
            const auto out = render (s, 1000, { { 0, on (60, 64) } });
            expectWithinAbsoluteError (juce::Decibels::gainToDecibels (out.getSample (0, 500) / 0.5f), -12.0f, 0.5f);
        }

        beginTest ("Attack 10 ms reaches full level after 480 samples at 48 kHz");
        {
            auto plugin = sampler ("dc.wav");
            auto& s = dynamic_cast<wwd::SamplerPlugin&> (*plugin);
            s.attack->setParameter (0.01f, juce::dontSendNotification);
            const auto out = render (s, 1000, { { 0, on (60) } });
            expectWithinAbsoluteError (out.getSample (0, 240), 0.25f, 0.002f);
            expectLessThan (out.getSample (0, 478), 0.5f);
            expectWithinAbsoluteError (out.getSample (0, 482), 0.5f, 0.001f);
        }

        beginTest ("As played releases at note-off; Whole sample ignores it");
        {
            auto plugin = sampler ("dc.wav");
            auto& s = dynamic_cast<wwd::SamplerPlugin&> (*plugin);
            const std::vector<Event> events { { 0, on (60) }, { 2400, off (60) } };

            auto whole = render (s, 6000, events);
            expectWithinAbsoluteError (whole.getSample (0, 5000), 0.5f, 1.0e-4f);

            s.noteLength->setParameter (1.0f, juce::dontSendNotification);   // As played, Release 20 ms
            auto played = render (s, 6000, events);
            expectWithinAbsoluteError (played.getSample (0, 2399), 0.5f, 1.0e-4f);
            expectWithinAbsoluteError (played.getSample (0, 2400 + 480), 0.25f, 0.01f);
            expectWithinAbsoluteError (lastSound (played), 2400 + 960, 1, "silent once the 960-sample release ends");
        }

        beginTest ("End stops it with a short fade; Reverse starts from the end; Loop goes on until the key is let go");
        {
            auto plugin = sampler ("dc.wav");
            auto& s = dynamic_cast<wwd::SamplerPlugin&> (*plugin);
            s.end->setParameter (10.0f, juce::dontSendNotification);   // 4800 samples
            expectWithinAbsoluteError (lastSound (render (s, 12000, { { 0, on (60) } })), 4800, 3);

            s.loop->setParameter (1.0f, juce::dontSendNotification);
            s.loopStart->setParameter (5.0f, juce::dontSendNotification);
            const auto looped = render (s, 24000, { { 0, on (60) }, { 20000, off (60) } });
            for (int i = 100; i < 19900; i += 37)
                expectWithinAbsoluteError (looped.getSample (0, i), 0.5f, 0.001f);   // no dip where it goes round
            expect (lastSound (looped) < 21000);

            // Loop turned on under a whole sample that's sounding, its key still down, then up.
            s.loop->setParameter (0.0f, juce::dontSendNotification);
            s.noteLength->setParameter (0.0f, juce::dontSendNotification);
            render (s, 2048, { { 0, on (60) } });
            s.loop->setParameter (1.0f, juce::dontSendNotification);
            const auto turnedOn = [&] (const std::vector<Event>& events)
            {
                juce::AudioBuffer<float> buffer (2, 24000);
                buffer.clear();
                te::MidiMessageArray midi;
                for (int start = 0; start < 24000; start += block)
                {
                    midi.clear();
                    for (const auto& e : events)
                        if (e.at >= start && e.at < start + block)
                            midi.addMidiMessage (e.message, (e.at - start) / rate, {});
                    s.applyToBuffer ({ &buffer, juce::AudioChannelSet::stereo(), start, std::min (block, 24000 - start), &midi, 0.0, {}, true, false, false, false });
                }
                return lastSound (buffer);
            };
            const auto ends = turnedOn ({ { 12000, off (60) } });
            expect (ends > 11900 && ends < 13000, juce::String (ends));

            auto other = sampler ("noise.wav");
            auto& n = dynamic_cast<wwd::SamplerPlugin&> (*other);
            n.reverse->setParameter (1.0f, juce::dontSendNotification);
            const auto back = render (n, 4800, { { 0, on (60) } });
            for (int i = 0; i < 4800; i += 111)
                expectWithinAbsoluteError (back.getSample (0, i), noise (4799 - i), 0.001f);
        }

        beginTest ("Choke: a hit on another row of the same group stops this one, and only then");
        {
            auto* track = wwd::addBeatTrack (edit);
            auto *closed = wwd::rowFor (*track, 36), *open = wwd::rowFor (*track, 37);
            wwd::loadSample (*open, sources.getChildFile ("dc.wav"));
            wwd::test::waitForLoad (*open);
            expect (lastSound (render (*open, 9000, { { 0, on (37) }, { 2400, on (36) } })) > 8000);
            wwd::setValue (*open->choke, 1.0f);
            wwd::setValue (*closed->choke, 1.0f);
            const auto end = lastSound (render (*open, 9000, { { 0, on (37) }, { 2400, on (36) } }));
            expect (end > 2400 && end < 2700, juce::String (end));
        }

        beginTest ("A row being automated leaves the rows after it in time");
        {
            auto beat = te::createEmptyEdit (t.engine, {});
            beat->editFileRetriever = [songFile] { return songFile; };
            auto* track = wwd::addBeatTrack (*beat);
            auto *first = wwd::rowFor (*track, 36), *second = wwd::rowFor (*track, 37);
            wwd::loadSample (*second, sources.getChildFile ("dc.wav"));
            wwd::test::waitForLoad (*second);
            auto clip = track->insertMIDIClip ("beat", { te::TimePosition(), te::TimePosition::fromSeconds (1.0) }, nullptr);
            clip->getSequence().addNote (37, te::BeatPosition::fromBeats (0.41), te::BeatDuration::fromBeats (0.1), 127, 0, nullptr);
            const auto hit = [&]
            {
                const auto out = wwd::test::renderSecond (*beat);
                int i = 0;
                while (i < out.getNumSamples() - 1 && std::abs (out.getSample (0, i)) < 1.0e-3f)
                    ++i;
                return i;
            };
            const auto plain = hit();
            wwd::addPoint (*first->volume, te::TimePosition(), 0.2f);
            wwd::addPoint (*first->volume, te::TimePosition::fromSeconds (1.0), 0.8f);
            first->volume->updateStream();
            expect (plain > 4000 && plain < 47000, juce::String (plain));
            expectEquals (hit(), plain);
        }

        beginTest ("Importing copies into assets/samples, reuses an identical file, and numbers a different one");
        {
            const auto folder = song.getAssetsFolder().getChildFile ("samples");
            const auto first = wwd::importSample (edit, sources.getChildFile ("noise.wav"));
            expectEquals (first.path, juce::String ("assets/samples/noise.wav"));
            expect (folder.getChildFile ("noise.wav").hasIdenticalContentTo (sources.getChildFile ("noise.wav")));
            expectEquals (wwd::importSample (edit, sources.getChildFile ("noise.wav")).path, first.path);

            const auto other = sources.getChildFile ("Other/noise.wav");
            writeWav (other, 100, dc);
            expectEquals (wwd::importSample (edit, other).path, juce::String ("assets/samples/noise 2.wav"));
            expectEquals (folder.getNumberOfChildFiles (juce::File::findFiles), 3, "noise, noise 2 and dc from the tests above");
            expect (wwd::importSample (edit, songFile).error.isNotEmpty(), "a file that isn't audio is refused");
            expectEquals (wwd::portableName ("Kick: hard?"), juce::String ("Kick_ hard_"));   // names a Mac allows and Windows can't have
            expectEquals (wwd::portableName ("Ends in dots. ."), juce::String ("Ends in dots"));
            expectEquals (wwd::portableName ("con"), juce::String ("_con"));
            expectEquals (wwd::portableName ("COM1.take"), juce::String ("_COM1.take"));
            expectEquals (wwd::portableName ("Song #2, final"), juce::String ("Song #2, final"));
        }

        beginTest ("A missing sample: the song opens, the Sampler is silent and says so, and saving keeps it all");
        {
            const auto missingSong = t.folder.getChildFile ("Songs/Missing/Missing.wwdsong");
            {
                wwd::Song s (t.engine, missingSong);
                auto* track = wwd::addMidiTrack (s.getEdit(), s.getEdit().getPluginCache().createNewPlugin (wwd::SamplerPlugin::xmlTypeName, {}));
                auto& smp = *track->pluginList.getPluginsOfType<wwd::SamplerPlugin>().getFirst();
                expectEquals (wwd::loadSample (smp, sources.getChildFile ("dc.wav")), juce::String());
                smp.volume->setParameter (-6.0f, juce::sendNotificationSync);
                expect (s.save());
            }
            missingSong.getSiblingFile ("assets").getChildFile ("samples/dc.wav").deleteFile();

            for (int pass = 0; pass < 2; ++pass)
            {
                wwd::Song s (t.engine, missingSong);
                expect (s.getLoadError().isEmpty());
                auto plugins = te::getAudioTracks (s.getEdit()).getLast()->pluginList.getPluginsOfType<wwd::SamplerPlugin>();
                expectEquals (plugins.size(), 1);
                auto& smp = *plugins.getFirst();
                wwd::test::waitForLoad (smp);
                expect (smp.getStatus() == wwd::SamplerPlugin::Status::missing);
                expectEquals (smp.getReadout().text, juce::String ("Missing: dc.wav"));
                expect (smp.getReadout().warning);
                expectEquals (smp.getSamplePath(), juce::String ("assets/samples/dc.wav"));
                expectWithinAbsoluteError (smp.volume->getCurrentValue(), -6.0f, 1.0e-4f);
                expectEquals (lastSound (render (smp, 2000, { { 0, on (60) } })), -1);
                s.getEdit().markAsChanged();
                expect (s.save());
            }
        }
    }
};

static SamplerTest samplerTest;
} // namespace
