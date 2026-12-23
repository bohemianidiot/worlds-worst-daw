#include "engine/Clips.h"
#include "engine/Wavetable.h"
#include "engine/MidiFiles.h"
#include "engine/NoteLines.h"
#include "engine/Song.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
constexpr double rate = 48000.0;

class NoteLinesTest final : public juce::UnitTest
{
public:
    NoteLinesTest() : UnitTest ("Pitch lines on notes (note-lines.md)", "WorldsWorstDAW") {}

    /** The pitch a device sounds between two times, in semitones from middle C, by its rising zero crossings. */
    static double pitchOf (const juce::AudioBuffer<float>& b, double from, double to)
    {
        double first = -1.0, last = -1.0;
        int count = 0;
        const auto* x = b.getReadPointer (0);
        for (int i = (int) (from * rate); i < (int) (to * rate); ++i)
            if (x[i] <= 0.0f && x[i + 1] > 0.0f)
            {
                last = i - x[i] / (x[i + 1] - x[i]);
                if (first < 0.0)
                    first = last;
                else
                    ++count;
            }
        return count == 0 ? -999.0 : 12.0 * std::log2 (rate * count / (last - first) / 261.6256);
    }

    static juce::AudioBuffer<float> run (te::Plugin& plugin, const juce::MidiMessageSequence& events, double secondsPerBeat, double seconds)
    {
        juce::AudioBuffer<float> buffer (2, (int) (seconds * rate));
        buffer.clear();
        constexpr int block = 480;
        plugin.initialise ({ {}, rate, block });
        for (int start = 0; start < buffer.getNumSamples(); start += block)
        {
            te::MidiMessageArray midi;
            for (auto* e : events)
                if (const auto at = e->message.getTimeStamp() * secondsPerBeat - start / rate; at >= 0.0 && at < block / rate)
                    midi.addMidiMessage (e->message, at, {});
            plugin.applyToBuffer ({ &buffer, juce::AudioChannelSet::stereo(), start, block, &midi, 0.0,
                                    { te::TimePosition::fromSeconds (start / rate), te::TimePosition::fromSeconds ((start + block) / rate) }, true, false, false, false });
        }
        return buffer;
    }

    void runTest() override
    {
        wwd::test::TestEngine t;
        wwd::Song song (t.engine, t.folder.getChildFile ("L").getChildFile ("L.wwdsong"));
        auto& edit = song.getEdit();
        auto* track = wwd::addMidiTrack (edit, {});
        wwd::insertDevice (*track, wwd::createStock (edit, wwd::SynthPlugin::xmlTypeName));
        te::MidiClip::Ptr clip = wwd::addClip (*track, { te::TimePosition(), te::TimePosition::fromSeconds (4.0) });   // 8 beats
        wwd::ClipNotes source (*clip);
        const auto playing = [&] (std::optional<wwd::NoteChannels> channels = {})
        {
            return wwd::playbackSequence (clip->getSequence(), *clip, te::MidiList::TimeBase::beatsRaw, false, channels);
        };

        beginTest ("A line is kept by add and change, undone in one step, and saved");
        {
            edit.getUndoManager().beginNewTransaction();
            source.add ({ 0, 0.0, 4.0, 60, 100 });
            const auto plain = source.notes()[0];
            edit.getUndoManager().beginNewTransaction();
            auto bent = plain;
            bent.line = { { 1.0, 0.0f, 0.4f, false }, { 2.0, 7.0f, 0.0f, false } };
            source.change ({ bent });
            expect (source.notes()[0] == bent);
            bent.velocity = 90;
            source.change ({ bent });
            expect (source.notes()[0].line == bent.line);
            wwd::undo (edit);
            expect (source.notes()[0] == plain);
            wwd::redo (edit);
            expect (song.save());
            wwd::Song again (t.engine, t.folder.getChildFile ("L").getChildFile ("L.wwdsong"));
            auto* saved = dynamic_cast<te::MidiClip*> (te::getAudioTracks (again.getEdit()).getLast()->getClips()[0]);
            expect (saved != nullptr && wwd::ClipNotes (*saved).notes()[0].line == bent.line);
        }

        beginTest ("Points: the first off the note's pitch starts it in tune; moving, naming and deleting them");
        {
            source.remove ({ source.notes()[0].id });
            const auto id = source.add ({ 0, 2.0, 2.0, 60, 100 });
            const wwd::NoteLane lane (*clip, id);
            expectEquals (lane.add ({ 3.0, wwd::NoteLane::toLane (4.0f), 0.0f, false }), 1);
            const auto line = source.notes()[0].line;
            expect (line.size() == 2 && line[0].time == 0.0 && line[0].value == 0.0f && line[1].time == 1.0);
            expectWithinAbsoluteError (line[1].value, 4.0f, 1.0e-4f);
            expectEquals (lane.text (wwd::NoteLane::toLane (4.0f)), juce::String ("+4 st (E4)"));
            expectWithinAbsoluteError (wwd::NoteLane::semitones (lane.valueAt (2.5)), 2.0f, 1.0e-3f);
            lane.set (1, { 99.0, wwd::NoteLane::toLane (-3.0f), 0.0f, false });   // kept to the note
            expectWithinAbsoluteError (source.notes()[0].line[1].time, 2.0, 1.0e-9);
            lane.remove ({ 0, 1 });
            expect (source.notes()[0].line.empty());
            source.remove ({ source.notes()[0].id });
        }

        beginTest ("Several points moved past each other's places stay themselves; none is moved or pasted past the note's end");
        {
            const auto id = source.add ({ 0, 1.0, 4.0, 60, 100, 64, false, 100, { { 0.0, 1.0f, 0.0f, false }, { 0.25, 2.0f, 0.0f, false }, { 3.5, 3.0f, 0.0f, false } } });
            const wwd::NoteLane lane (*clip, id);
            const auto from = lane.points();
            const auto times = [&] { juce::String text; for (const auto& n : source.notes()) for (const auto& p : n.id == id ? n.line : wwd::CurvePoints()) text << p.time << "=" << juce::roundToInt (p.value) << " "; return text.trim(); };
            wwd::movePoints (lane, from, { 0, 1 }, 1.0, 0.0f);
            expectEquals (times(), juce::String ("1=1 1.25=2 3.5=3"));
            wwd::movePoints (lane, from, { 0, 1 }, 0.5, 0.0f);   // back a little, in the same drag
            expectEquals (times(), juce::String ("0.5=1 0.75=2 3.5=3"));
            wwd::movePoints (lane, from, { 0, 1, 2 }, 9.0, 0.0f);
            expectEquals (times(), juce::String ("0.5=1 0.75=2 4=3"));
            wwd::movePoints (lane, from, { 0, 1, 2 }, 0.0, 0.0f);
            const auto copied = wwd::copyPoints (lane, { 0, 1 });
            expect (wwd::pastePoints (lane, copied, 5.0).isEmpty());   // only its first would fit, on the end
            expectEquals (wwd::pastePoints (lane, copied, 4.9).size(), 1);
            expectEquals (times(), juce::String ("0=1 0.25=2 3.5=3 3.9=1"));
            source.remove ({ id });
        }

        beginTest ("Split, chop, glue, crop and stretch take the line with them");
        {
            const wwd::Note n { 5, 0.0, 4.0, 60, 100, 64, false, 100, { { 0.0, 0.0f, 0.0f, false }, { 4.0, 8.0f, 0.0f, false } } };
            const auto cut = wwd::split ({ n }, 1.0);
            expectWithinAbsoluteError (wwd::valueAt (cut.added[0].line, 0.0), 2.0f, 1.0e-4f);
            expectWithinAbsoluteError (wwd::valueAt (cut.added[0].line, 3.0), 8.0f, 1.0e-4f);
            auto second = cut.added[0];
            second.id = 6;
            const auto joined = wwd::glue ({ cut.changed[0], second }).changed[0];
            for (auto b = 0.0; b <= 4.0; b += 0.25)
                expectWithinAbsoluteError (wwd::valueAt (joined.line, b), (float) b * 2.0f, 1.0e-3f);
            expectWithinAbsoluteError (wwd::valueAt (wwd::chop ({ n }, 1.0).added[2].line, 0.5), 7.0f, 1.0e-4f);
            expectWithinAbsoluteError (wwd::valueAt (wwd::cropTo ({ n }, { 2.0, 8.0 }).changed[0].line, 0.0), 4.0f, 1.0e-4f);
            const auto longer = wwd::stretchSpan ({ n }, { 0.0, 4.0 }, { 0.0, 8.0 }).changed[0];
            expectWithinAbsoluteError (wwd::valueAt (longer.line, 4.0), 4.0f, 1.0e-4f);
        }

        beginTest ("Glide into the next note: from its own pitch to the next one's, over the end of the note");
        {
            const std::vector<wwd::Note> all { { 1, 0.0, 1.0, 60, 100 }, { 2, 1.0, 1.0, 67, 100 }, { 3, 2.0, 1.0, 64, 100 } };
            const auto made = wwd::glideToNext (all, { all[0], all[2] }, 0.25);
            expect (made[0].line == wwd::CurvePoints { { 0.75, 0.0f, 0.0f, false }, { 1.0, 7.0f, 0.0f, false } });
            expect (made[1].line.empty());   // nothing after it
        }

        beginTest ("Playback: a note with a line has its own channel, bent before it starts; the others stay on theirs");
        {
            source.add ({ 0, 0.0, 2.0, 60, 100, 30, false, 100, { { 0.0, -1.0f, 0.0f, false }, { 1.0, 12.0f, 0.0f, false } } });
            source.add ({ 0, 0.0, 2.0, 64, 100 });
            const auto sequence = playing();
            int bentChannel = 0, plainChannel = 0, offChannel = 0, release = 0;
            bool bentFirst = false;
            auto high = 0;
            for (auto* e : sequence)
            {
                const auto& m = e->message;
                if (m.isPitchWheel() && bentChannel == 0)
                    bentFirst = std::abs (m.getPitchWheelValue() - (8192 - 8192 / 48)) <= 1;
                if (m.isPitchWheel())
                    high = std::max (high, m.getPitchWheelValue());
                if (m.isNoteOn())
                    (m.getNoteNumber() == 60 ? bentChannel : plainChannel) = m.getChannel();
                if (m.isNoteOff() && m.getNoteNumber() == 60)
                    offChannel = m.getChannel(), release = m.getVelocity();
            }
            expect (bentFirst);
            expect (bentChannel >= 2 && offChannel == bentChannel);
            expectEquals (plainChannel, 1);
            expectEquals (release, 30);
            expectEquals (high, 8192 + 2048);

            const auto count = [] (const juce::MidiMessageSequence& s, auto&& is) { return (int) std::count_if (s.begin(), s.end(), [&] (auto* e) { return is (e->message); }); };
            expectEquals (count (playing (wwd::NoteChannels::none), [] (auto& m) { return m.isPitchWheel() || m.getChannel() > 1; }), 0);
            expectEquals (count (playing (wwd::NoteChannels::all), [] (auto& m) { return m.isNoteOn() && m.getChannel() > 1; }), 2);
        }

        beginTest ("A note cut by the clip's edges, or by a loop's start, plays its line where it is: cut, not squeezed");
        {
            std::vector<wwd::NoteId> before;
            for (const auto& n : source.notes())
                before.push_back (n.id);
            source.add ({ 0, 1.0, 4.0, 50, 100, 64, false, 100, { { 0.0, 0.0f, 0.0f, false }, { 4.0, 24.0f, 0.0f, false } } });   // 6 st a beat
            const auto wheelAt = [&] (const te::MidiList& list, te::MidiList::TimeBase base, double time)
            {
                auto value = 8192;
                int channel = 0;
                for (auto* e : wwd::playbackSequence (list, *clip, base, false))
                    if (e->message.isNoteOn() && e->message.getNoteNumber() == 50 && channel == 0)
                        channel = e->message.getChannel();
                for (auto* e : wwd::playbackSequence (list, *clip, base, false))
                    if (e->message.isPitchWheel() && e->message.getChannel() == channel && e->message.getTimeStamp() <= time + 1.0e-6)
                        value = e->message.getPitchWheelValue();
                return (value - 8192) / 8192.0f * 48.0f;
            };
            const auto was = clip->getPosition();
            clip->setStart (te::TimePosition::fromSeconds (1.0), true, false);   // trimmed to beat 2, a beat into the note
            clip->setEnd (te::TimePosition::fromSeconds (2.0), true);            // and to beat 4
            expectWithinAbsoluteError (wheelAt (clip->getSequence(), te::MidiList::TimeBase::beats, 0.0), 6.0f, 0.1f);
            expectWithinAbsoluteError (wheelAt (clip->getSequence(), te::MidiList::TimeBase::beats, 1.0), 12.0f, 0.1f);
            expectWithinAbsoluteError (wheelAt (clip->getSequence(), te::MidiList::TimeBase::seconds, 0.0), 6.0f, 0.1f);
            expectWithinAbsoluteError (wheelAt (clip->getSequence(), te::MidiList::TimeBase::seconds, 0.5), 12.0f, 0.1f);
            clip->setPosition (was);
            wwd::setLooping (*clip, true);
            wwd::setLoopBeats (*clip, { 2.0, 4.0 });
            expectWithinAbsoluteError (wheelAt (clip->getSequenceLooped(), te::MidiList::TimeBase::beatsRaw, 0.0), 6.0f, 0.1f);
            wwd::setLooping (*clip, false);
            clip->setPosition (was);
            for (const auto& n : source.notes())
                if (std::find (before.begin(), before.end(), n.id) == before.end())
                    source.remove ({ n.id });
        }

        beginTest ("A looped clip's repeats have the lines, and a changed line is heard at once");
        {
            wwd::setLooping (*clip, true);
            wwd::setLoopBeats (*clip, { 0.0, 2.0 });
            const auto highest = [&]
            {
                auto high = 0;
                for (auto* e : wwd::playbackSequence (clip->getSequenceLooped(), *clip, te::MidiList::TimeBase::beatsRaw, false))
                    if (e->message.isPitchWheel() && e->message.getTimeStamp() > 2.1)
                        high = std::max (high, e->message.getPitchWheelValue());
                return high;
            };
            const auto reach = [&] (float semitones)
            {
                for (const auto& n : source.notes())
                    if (n.pitch == 60)
                        wwd::NoteLane (*clip, n.id).set (1, { n.start + 1.0, wwd::NoteLane::toLane (semitones), 0.0f, false });
            };
            expectEquals (highest(), 8192 + 2048);
            reach (24.0f);
            expectEquals (highest(), 8192 + 4096);
            reach (12.0f);
            wwd::setLooping (*clip, false);
        }

        beginTest ("Our instruments follow it: up an octave and back is heard on that note only, and channel 1's wheel bends all");
        for (const auto* type : { wwd::SynthPlugin::xmlTypeName, wwd::WavetablePlugin::xmlTypeName, wwd::KeysPlugin::xmlTypeName })
        {
            auto plugin = wwd::createStock (edit, type);
            if (auto* synth = dynamic_cast<wwd::SynthPlugin*> (plugin.get()))
            {
                for (auto& [p, v] : std::initializer_list<std::pair<te::AutomatableParameter::Ptr, float>> { { synth->wave1, 0.0f }, { synth->level2, 0.0f }, { synth->sub, 0.0f }, { synth->noise, 0.0f }, { synth->unison, 1.0f } })
                    p->setParameter (v, juce::dontSendNotification);
            }
            else if (auto* table = dynamic_cast<wwd::WavetablePlugin*> (plugin.get()))
            {
                table->oscillators[0].place->setParameter (0.0f, juce::dontSendNotification);   // a sine
                for (auto& link : table->links)
                    link.from->setParameter (0.0f, juce::dontSendNotification);
            }
            else if (auto* keys = dynamic_cast<wwd::KeysPlugin*> (plugin.get()))
            {
                keys->kind->setParameter ((float) wwd::KeysPlugin::mallets, juce::dontSendNotification);
                keys->hammer->setParameter (0.0f, juce::dontSendNotification);
                keys->tone->setParameter (-100.0f, juce::dontSendNotification);
            }
            for (const auto& n : source.notes())
                if (n.pitch == 64)
                    source.remove ({ n.id });
            const auto line = run (*plugin, playing(), 0.5, 1.0);
            const juce::String what (type);
            expectWithinAbsoluteError (pitchOf (line, 0.6, 0.95), 12.0, 0.1, what + ": where the line ends");
            expectWithinAbsoluteError (pitchOf (line, 0.24, 0.26), 5.5, 0.6, what + ": half way up");

            juce::MidiMessageSequence held;
            held.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0.0);
            held.addEvent (juce::MidiMessage::pitchWheel (5, 16383), 0.2);
            expectWithinAbsoluteError (pitchOf (run (*plugin, held, 1.0, 1.0), 0.5, 0.95), 0.0, 0.1, what + ": another channel's wheel");
            held.addEvent (juce::MidiMessage::pitchWheel (1, 16383), 0.3);
            expectWithinAbsoluteError (pitchOf (run (*plugin, held, 1.0, 1.0), 0.5, 0.95), 2.0, 0.1, what + ": its own");
        }

        beginTest ("Sixteen lines at once, sharing channels, never leave a note on");
        {
            for (const auto& n : source.notes())
                source.remove ({ n.id });
            for (int i = 0; i < 20; ++i)
                source.add ({ 0, i * 0.05, 3.0, 40 + i, 100, 64, false, 100, { { 0.0, 1.0f, 0.0f, false } } });
            std::map<std::pair<int, int>, int> down;
            for (auto* e : playing())
                if (e->message.isNoteOnOrOff())
                    down[{ e->message.getChannel(), e->message.getNoteNumber() }] += e->message.isNoteOn() ? 1 : -1;
            expectEquals ((int) down.size(), 20);
            expect (std::all_of (down.begin(), down.end(), [] (auto& d) { return d.second == 0; }));
        }
    }
};

NoteLinesTest noteLinesTest;
} // namespace
