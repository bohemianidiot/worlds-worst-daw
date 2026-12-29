#include "engine/AppSettings.h"
#include "engine/Song.h"
#include "engine/Beat.h"
#include "engine/Bounce.h"
#include "engine/Session.h"
#include "engine/Takes.h"
#include "engine/Timeline.h"
#include "engine/Transport.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
using wwd::test::TestEngine;

te::TimePosition at (double seconds) { return te::TimePosition::fromSeconds (seconds); }

std::unique_ptr<te::Edit> newSong (te::Engine& engine)
{
    auto edit = te::createEmptyEdit (engine, {});
    wwd::applySongDefaults (*edit);   // 120 BPM, 4/4: a beat is 0.5 s, a bar 2 s
    return edit;
}

// Start of each click: the first non-silent sample after at least 2000 silent ones; and its peak.
struct Onset { int sample; float peak; };
std::vector<Onset> onsetsOf (const juce::AudioBuffer<float>& buffer)
{
    std::vector<Onset> onsets;
    int lastLoud = -2000;
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        if (std::abs (buffer.getSample (0, i)) < 1.0e-4f)
            continue;
        if (i - lastLoud >= 2000)
            onsets.push_back ({ i, buffer.getMagnitude (0, i, std::min (2000, buffer.getNumSamples() - i)) });
        lastLoud = i;
    }
    return onsets;
}

juce::AudioBuffer<float> renderClick (te::Edit& edit, int numSamples)
{
    te::HostedAudioDeviceInterface::Parameters params;
    params.sampleRate = 48000.0;
    params.blockSize = 256;
    auto player = te::test_utilities::createEnginePlayer (edit, params);
    player->process (numSamples);
    auto output = player->getOutput();
    juce::AudioBuffer<float> copy (1, numSamples);
    copy.copyFrom (0, 0, output.getChannel (0).data.data, numSamples);
    edit.getTransport().stop (false, false);
    return copy;
}

class TimelineTest final : public juce::UnitTest
{
public:
    TimelineTest() : UnitTest ("Timeline: tempo and time-signature changes, markers, sections", "WorldsWorstDAW") {}

    void runTest() override
    {
        TestEngine t;

        beginTest ("The click follows a tempo change: 120 BPM, then 90 from bar 3");
        {
            auto edit = newSong (t.engine);
            auto& change = wwd::addTempoChange (*edit, at (4.0));   // bar 3
            expectEquals (change.getStartBeat().inBeats(), 8.0);
            wwd::setTempoAt (*edit, at (4.0), 90.0);
            expectWithinAbsoluteError (wwd::tempoAt (*edit, at (3.9)), 120.0, 1e-9);
            expectWithinAbsoluteError (wwd::tempoAt (*edit, at (4.1)), 90.0, 1e-9);

            std::vector<int> expected;
            for (int beat = 0; beat < 8; ++beat) expected.push_back (beat * 24000);
            for (int beat = 0; beat < 8; ++beat) expected.push_back (192000 + beat * 32000);
            checkClicks (renderClick (*edit, 192000 + 8 * 32000), expected, 4);
        }

        beginTest ("The click follows a time-signature change: 4/4, then 3/4 from bar 2");
        {
            auto edit = newSong (t.engine);
            wwd::addSignatureChange (*edit, at (2.0));
            wwd::setSignatureAt (*edit, at (2.0), 3);
            std::vector<int> expected;
            for (int beat = 0; beat < 13; ++beat) expected.push_back (beat * 24000);
            const auto onsets = checkClicks (renderClick (*edit, 13 * 24000), expected, 0);
            // Accents on each bar's first beat: beats 0, 4, 7 and 10.
            for (size_t beat = 0; beat < onsets.size(); ++beat)
            {
                const bool first = beat == 0 || beat == 4 || beat == 7 || beat == 10;
                expect (first ? onsets[beat].peak > onsets[1].peak : onsets[beat].peak < onsets[0].peak,
                        "beat " + juce::String ((int) beat) + (first ? " should" : " shouldn't") + " be accented");
            }
            const auto bar = edit->tempoSequence.toBarsAndBeats (at (3.5));
            expectEquals (bar.bars, 2);   // bar 3 (counting from 0) starts at 3.5 s
            expectWithinAbsoluteError (bar.beats.inBeats(), 0.0, 1e-9);
        }

        beginTest ("Clips, automation, markers, sections and the loop stay on their bars as the tempo changes");
        {
            auto edit = newSong (t.engine);
            const auto toneFile = t.folder.getChildFile ("tone.wav");
            wwd::test::writeTone (toneFile);
            auto* track = wwd::addAudioTrack (*edit);
            auto audio = track->insertWaveClip ("Tone", toneFile, { { at (8.0), at (9.0) }, {} }, false);
            auto midi = track->insertMIDIClip ({ at (12.0), at (14.0) }, nullptr);
            auto& curve = track->getVolumePlugin()->volParam->getCurve();
            curve.addPoint (at (8.0), 0.5f, 0.0f);
            auto marker = edit->getMarkerManager().createMarker (1, at (8.0), {}, nullptr);
            auto section = edit->getArrangerTrack()->insertNewClip (te::TrackItem::Type::arranger, { at (8.0), at (10.0) }, nullptr);
            edit->getTransport().setLoopRange ({ at (8.0), at (10.0) });

            // Bar 5 (beat 16) is at `seconds`; the MIDI clip covers bars 7-8 (beats 24-28).
            const auto checkBar5 = [&] (double seconds, const juce::String& when)
            {
                const auto bar5 = at (seconds);
                const auto& tempo = edit->tempoSequence;
                expectWithinAbsoluteError (tempo.toBeats (audio->getPosition().getStart()).inBeats(), 16.0, 1e-6, when + ": audio clip start");
                expectWithinAbsoluteError (audio->getPosition().getLength().inSeconds(), 1.0, 1e-6, when + ": audio keeps its length in seconds");
                expectWithinAbsoluteError (tempo.toBeats (midi->getPosition().getStart()).inBeats(), 24.0, 1e-6, when + ": MIDI start");
                expectWithinAbsoluteError (tempo.toBeats (midi->getPosition().getEnd()).inBeats(), 28.0, 1e-6, when + ": MIDI end");
                expectWithinAbsoluteError (curve.getPointTime (0).inSeconds(), seconds, 1e-6, when + ": automation point");
                expectWithinAbsoluteError (marker->getPosition().getStart().inSeconds(), seconds, 1e-6, when + ": marker");
                expectWithinAbsoluteError (section->getPosition().getStart().inSeconds(), seconds, 1e-6, when + ": section");
                expectWithinAbsoluteError (edit->getTransport().getLoopRange().getStart().inSeconds(), bar5.inSeconds(), 1e-6, when + ": loop");
            };

            wwd::setTempoAt (*edit, at (0.0), 60.0);
            checkBar5 (16.0, "song tempo 60");
            wwd::addTempoChange (*edit, at (8.0));        // bar 3 at 60 BPM
            wwd::setTempoAt (*edit, at (8.0), 120.0);
            checkBar5 (12.0, "120 from bar 3");
            wwd::moveTempoChange (wwd::tempoChangeAt (*edit, at (9.0)), at (4.0));   // to bar 2
            checkBar5 (10.0, "change moved to bar 2");
            wwd::removeTempoChange (wwd::tempoChangeAt (*edit, at (5.0)));
            checkBar5 (16.0, "change removed");
            expectEquals (edit->tempoSequence.getNumTempos(), 1);
        }

        beginTest ("The first tempo and signature can't be moved or removed; changes stay steps");
        {
            auto edit = newSong (t.engine);
            wwd::removeTempoChange (*edit->tempoSequence.getTempo (0));
            wwd::removeSignatureChange (*edit->tempoSequence.getTimeSig (0));
            expectEquals (edit->tempoSequence.getNumTempos(), 1);
            expectEquals (edit->tempoSequence.getNumTimeSigs(), 1);
            wwd::addTempoChange (*edit, at (4.0));
            wwd::setTempoAt (*edit, at (4.0), 60.0);
            expectWithinAbsoluteError (wwd::tempoAt (*edit, at (3.99)), 120.0, 1e-9, "no ramp into the change");
            expect (&wwd::addTempoChange (*edit, at (4.1)) == edit->tempoSequence.getTempo (1), "adding where one is returns it");
        }

        beginTest ("Tempo and signature changes save and reopen");
        {
            const auto file = t.folder.getChildFile ("Tempo").getChildFile ("Tempo.wwdsong");
            {
                wwd::Song song (t.engine, file);
                auto& edit = song.getEdit();
                wwd::addTempoChange (edit, at (4.0));
                wwd::setTempoAt (edit, at (4.0), 140.0);
                wwd::addSignatureChange (edit, at (6.0));
                wwd::setSignatureAt (edit, at (6.0), 3);
                auto* verse = wwd::addMarker (edit, at (2.0));
                verse->setName ("Verse");
                wwd::setPaletteColour (*verse, 3);
                wwd::addMarker (edit, at (1.0));
                auto* chorus = wwd::addSection (edit, te::TimeRange (at (4.0), at (7.0)));   // beats 8-15: bar 3, and bar 4 in 3/4
                chorus->setName ("Chorus");
                wwd::addSection (edit, at (0.0))->setName ("Intro");   // bars 1-2, cut at the chorus
                wwd::setPaletteColour (*chorus, 5);
                wwd::showRow (edit, wwd::RulerRow::sections, false);
                expect (song.save());
                wwd::showRow (edit, wwd::RulerRow::sections, false);   // the same again: nothing to save...
                expect (! song.hasUnsavedChanges(), "hiding a hidden row changes nothing");
                wwd::showRow (edit, wwd::RulerRow::tempo, false);      // ...but hiding a row is
                expect (song.hasUnsavedChanges(), "hiding a row marks the song changed");
                wwd::showRow (edit, wwd::RulerRow::tempo, true);
                expect (song.save());
                expect (wwd::pinsMain (edit), "Main's row stays in sight unless turned off");
                wwd::setPinsMain (edit, false);
                expect (song.hasUnsavedChanges());
                expect (song.save());
            }
            wwd::Song reopened (t.engine, file);
            const auto& tempo = reopened.getEdit().tempoSequence;
            expectEquals (tempo.getNumTempos(), 2);
            expectEquals (tempo.getTempo (1)->getStartBeat().inBeats(), 8.0);
            expectWithinAbsoluteError (tempo.getTempo (1)->getBpm(), 140.0, 1e-9);
            expectEquals (tempo.getNumTimeSigs(), 2);
            expectEquals (tempo.getTimeSig (1)->numerator.get(), 3);
            expectEquals (tempo.getTimeSig (1)->getStartBeat().inBeats(), 12.0);

            auto& song = reopened.getEdit();
            const auto marks = wwd::markers (song);
            expectEquals ((int) marks.size(), 2);
            expectEquals (marks[0]->getMarkerID(), 2);
            expectEquals (marks[0]->getName(), juce::String());
            expectEquals (marks[1]->getMarkerID(), 1);
            expectEquals (marks[1]->getName(), juce::String ("Verse"));
            expect (wwd::paletteColour (*marks[1]) == std::optional<int> (3));
            expect (! wwd::paletteColour (*marks[0]).has_value());
            const auto parts = wwd::sections (song);
            expectEquals ((int) parts.size(), 2);
            expectEquals (parts[0]->getName(), juce::String ("Intro"));
            expectEquals (parts[1]->getName(), juce::String ("Chorus"));
            expect (wwd::paletteColour (*parts[1]) == std::optional<int> (5));
            expect (! wwd::paletteColour (*parts[0]).has_value());
            expectWithinAbsoluteError (parts[0]->getPosition().getStart().inSeconds(), 0.0, 1e-6);
            expectWithinAbsoluteError (song.tempoSequence.toBeats (parts[1]->getPosition().getStart()).inBeats(), 8.0, 1e-6);
            expectWithinAbsoluteError (song.tempoSequence.toBeats (parts[1]->getPosition().getEnd()).inBeats(), 15.0, 1e-6,
                                       "bar 3 (4/4) and bar 4 (3/4 from beat 12)");
            expect (! wwd::showsRow (song, wwd::RulerRow::sections));
            expect (! wwd::pinsMain (song), "Main scrolling with the tracks is kept");
            expect (wwd::showsRow (song, wwd::RulerRow::markers) && wwd::showsRow (song, wwd::RulerRow::tempo));
        }

        beginTest ("A song from before 9.3 in 6/8: new and edited signatures are x/4");
        {
            auto edit = newSong (t.engine);
            edit->tempoSequence.getTimeSig (0)->setStringTimeSig ("6/8");
            wwd::applyTempoMap (*edit);
            auto& added = wwd::addSignatureChange (*edit, at (12.0));
            expectEquals (added.denominator.get(), 4);
            expectEquals (added.numerator.get(), 6);
            expectEquals (edit->tempoSequence.getTimeSig (0)->denominator.get(), 8, "the old one keeps its 8");
            wwd::setSignatureAt (*edit, at (0.0), 3, 4);
            expectEquals (edit->tempoSequence.getTimeSig (0)->getStringTimeSig(), juce::String ("3/4"));
            expect (&wwd::addSignatureChange (*edit, added.getPosition().getStart()) == &added, "one already there is returned as it is");
        }

        beginTest ("Places and lengths as bars, beats and ticks, read back from typing");
        {
            auto song = te::createEmptyEdit (t.engine, {});
            wwd::applySongDefaults (*song);
            expectEquals (wwd::positionText (*song, 0.0), juce::String ("1.1.000"));
            expectEquals (wwd::positionText (*song, 18.5), juce::String ("5.3.480"));
            expectWithinAbsoluteError (wwd::parsePosition (*song, "5.3.480").value_or (-1.0), 18.5, 1.0e-6);
            expectWithinAbsoluteError (wwd::parsePosition (*song, "5").value_or (-1.0), 16.0, 1.0e-6);
            expect (! wwd::parsePosition (*song, "x").has_value() && ! wwd::parsePosition (*song, "").has_value());
            expectEquals (wwd::lengthText (*song, 0.0, 8.0), juce::String ("2.0.000"));
            expectWithinAbsoluteError (wwd::parseLength (*song, 0.0, "0.2").value_or (-1.0), 2.0, 1.0e-6);
            expectWithinAbsoluteError (wwd::parseLength (*song, 0.0, "1.2.240").value_or (-1.0), 6.25, 1.0e-6);
            expectWithinAbsoluteError (wwd::parseLength (*song, 0.0, "1/4").value_or (-1.0), 1.0, 1.0e-6);
            expect (! wwd::parseLength (*song, 0.0, "x").has_value() && ! wwd::parseLength (*song, 0.0, "0").has_value());
        }

        beginTest ("Markers: the lowest free number, one per spot, next and previous");
        {
            auto edit = newSong (t.engine);
            auto* one = wwd::addMarker (*edit, at (2.0));
            auto* two = wwd::addMarker (*edit, at (6.0));
            auto* three = wwd::addMarker (*edit, at (4.0));
            expectEquals (one->getMarkerID(), 1);
            expectEquals (two->getMarkerID(), 2);
            expectEquals (three->getMarkerID(), 3);
            expect (one->getName().isEmpty());
            expect (wwd::addMarker (*edit, at (4.0)) == nullptr, "one already sits there");
            expect (wwd::markerNumbered (*edit, 2) == two);
            expect (wwd::nextMarker (*edit, at (2.0)) == three);
            expect (wwd::previousMarker (*edit, at (4.0)) == one);
            expect (wwd::previousMarker (*edit, at (2.0)) == nullptr);
            expect (wwd::nextMarker (*edit, at (6.0)) == nullptr);
            expect (wwd::markers (*edit) == std::vector<te::MarkerClip*> { one, three, two });

            edit->getUndoManager().beginNewTransaction();
            two->removeFromParent();
            expectEquals (wwd::addMarker (*edit, at (8.0))->getMarkerID(), 2, "a freed number is taken again");
            edit->getUndoManager().beginNewTransaction();
            wwd::moveMarker (*one, at (10.0));
            expectWithinAbsoluteError (one->getPosition().getStart().inSeconds(), 10.0, 1e-9);
            wwd::undo (*edit);
            expectWithinAbsoluteError (one->getPosition().getStart().inSeconds(), 2.0, 1e-9, "a move is one undo step");
        }

        beginTest ("Sections: a bar, 8 bars, cut at the next; names from the list; never overlapping");
        {
            auto edit = newSong (t.engine);
            auto* first = wwd::addSection (*edit, at (3.0));        // in bar 2 (2-4 s)
            expectWithinAbsoluteError (first->getPosition().getStart().inSeconds(), 2.0, 1e-9);
            expectWithinAbsoluteError (first->getPosition().getEnd().inSeconds(), 18.0, 1e-9, "8 bars");
            expectEquals (first->getName(), juce::String ("Intro"));
            expect (wwd::addSection (*edit, at (10.0)) == nullptr, "inside one");
            auto* before = wwd::addSection (*edit, at (0.5));
            expectWithinAbsoluteError (before->getPosition().getEnd().inSeconds(), 2.0, 1e-9, "cut at the next one");
            expectEquals (before->getName(), juce::String ("Verse"));
            auto* drawn = wwd::addSection (*edit, te::TimeRange (at (18.5), at (21.0)));   // bars 10-11
            expectWithinAbsoluteError (drawn->getPosition().getStart().inSeconds(), 18.0, 1e-9);
            expectWithinAbsoluteError (drawn->getPosition().getEnd().inSeconds(), 22.0, 1e-9);
            expectEquals (drawn->getName(), juce::String ("Chorus"));
            expect (wwd::sections (*edit) == std::vector<te::ArrangerClip*> { before, first, drawn });
            expect (wwd::sectionAt (*edit, at (5.0)) == first);

            wwd::resizeSection (*first, at (20.9), true);    // the end runs into the next one: stops there
            expectWithinAbsoluteError (first->getPosition().getEnd().inSeconds(), 18.0, 1e-9);
            wwd::resizeSection (*first, at (6.9), false);    // the start to the nearest bar line
            expectWithinAbsoluteError (first->getPosition().getStart().inSeconds(), 6.0, 1e-9);
            wwd::resizeSection (*first, at (30.0), false);   // never shorter than a bar
            expectWithinAbsoluteError (first->getPosition().getStart().inSeconds(), 16.0, 1e-9);

            drawn->setName ("Verse");
            expectEquals (wwd::sectionColourIndex (*drawn), wwd::sectionColourIndex (*before), "the same name, the same colour");
            expect (wwd::sectionColourIndex (*first) != wwd::sectionColourIndex (*before));
            wwd::setPaletteColour (*drawn, 7);
            expectEquals (wwd::sectionColourIndex (*drawn), 7);
        }

        beginTest ("Moving a section reorders the song: its clips, points and markers go with it; one undo puts it back");
        {
            // Three 2-bar sections at 0, 4 and 8 s. A clip in each, one across the A|B edge, a marker in B, and a
            // volume ramp from 0 to 8 s.
            auto edit = newSong (t.engine);
            auto* track = wwd::addAudioTrack (*edit);
            auto* a = wwd::addSection (*edit, te::TimeRange (at (0.0), at (3.9)));
            auto* b = wwd::addSection (*edit, te::TimeRange (at (4.0), at (7.9)));
            auto* c = wwd::addSection (*edit, te::TimeRange (at (8.0), at (11.9)));
            auto inA = track->insertMIDIClip ({ at (1.0), at (2.0) }, nullptr);
            auto inB = track->insertMIDIClip ({ at (5.0), at (6.0) }, nullptr);
            auto across = track->insertMIDIClip ({ at (3.0), at (5.0) }, nullptr);
            auto* marker = wwd::addMarker (*edit, at (6.0));
            auto& curve = track->getVolumePlugin()->volParam->getCurve();
            curve.addPoint (at (0.0), 0.0f, 0.0f);
            curve.addPoint (at (8.0), 0.8f, 0.0f);
            const auto clipsAt = [&]
            {
                std::vector<double> starts;
                for (auto* clip : track->getClips())
                    starts.push_back (std::round (clip->getPosition().getStart().inSeconds() * 1000.0) / 1000.0);
                std::sort (starts.begin(), starts.end());
                return starts;
            };

            edit->getUndoManager().beginNewTransaction();
            expect (wwd::moveSection (*a, at (8.1), false) == a);   // after B
            expectWithinAbsoluteError (a->getPosition().getStart().inSeconds(), 4.0, 1e-6);
            expectWithinAbsoluteError (b->getPosition().getStart().inSeconds(), 0.0, 1e-6);
            expectWithinAbsoluteError (c->getPosition().getStart().inSeconds(), 8.0, 1e-6, "after the move: untouched");
            expectWithinAbsoluteError (inA->getPosition().getStart().inSeconds(), 5.0, 1e-6);
            expectWithinAbsoluteError (inB->getPosition().getStart().inSeconds(), 1.0, 1e-6);
            expect (clipsAt() == std::vector<double> { 0.0, 1.0, 5.0, 7.0 }, "the clip across the edge is cut, each part with its section");
            expectWithinAbsoluteError (marker->getPosition().getStart().inSeconds(), 2.0, 1e-6);
            expectWithinAbsoluteError (curve.getValueAt (at (4.0)), 0.0f, 1e-3f, "A's start value went with it");
            expectWithinAbsoluteError (curve.getValueAt (at (6.0)), 0.2f, 1e-3f, "A's ramp, whole");
            expectWithinAbsoluteError (curve.getValueAt (at (0.0)), 0.4f, 1e-3f, "B's start value");
            expectWithinAbsoluteError (curve.getValueAt (at (9.0)), 0.8f, 1e-3f, "after: unchanged");

            wwd::undo (*edit);
            expectWithinAbsoluteError (a->getPosition().getStart().inSeconds(), 0.0, 1e-6);
            expectWithinAbsoluteError (marker->getPosition().getStart().inSeconds(), 6.0, 1e-6);
            expect (clipsAt() == std::vector<double> { 1.0, 3.0, 5.0 }, "one undo: the cut is gone too");
            expectWithinAbsoluteError (curve.getValueAt (at (2.0)), 0.2f, 1e-3f);

            edit->getUndoManager().beginNewTransaction();
            wwd::moveSection (*c, at (0.0), false);   // to the front
            expectWithinAbsoluteError (c->getPosition().getStart().inSeconds(), 0.0, 1e-6);
            expectWithinAbsoluteError (a->getPosition().getStart().inSeconds(), 4.0, 1e-6);
            expectWithinAbsoluteError (b->getPosition().getStart().inSeconds(), 8.0, 1e-6);
            expectWithinAbsoluteError (inB->getPosition().getStart().inSeconds(), 9.0, 1e-6);
            wwd::undo (*edit);

            edit->getUndoManager().beginNewTransaction();
            auto* copy = wwd::moveSection (*b, b->getPosition().getEnd(), true);   // Duplicate: right after it
            expect (copy != nullptr && copy != b);
            expectWithinAbsoluteError (copy->getPosition().getStart().inSeconds(), 8.0, 1e-6);
            expectEquals (copy->getName(), b->getName());
            expectWithinAbsoluteError (c->getPosition().getStart().inSeconds(), 12.0, 1e-6, "what's after moves later");
            expect (clipsAt() == std::vector<double> { 1.0, 3.0, 4.0, 5.0, 8.0, 9.0 }, "B's clips copied in");
            expectWithinAbsoluteError (curve.getValueAt (at (10.0)), curve.getValueAt (at (6.0)), 1e-3f, "and its automation");
            expect (wwd::markers (*edit).size() == 1, "markers aren't copied");
            wwd::undo (*edit);
            expectEquals ((int) wwd::sections (*edit).size(), 3);
            expect (clipsAt() == std::vector<double> { 1.0, 3.0, 5.0 });

            expect (wwd::moveSection (*b, at (5.0), false) == b, "onto itself: nothing moves");
            expectWithinAbsoluteError (b->getPosition().getStart().inSeconds(), 4.0, 1e-6);
        }

        beginTest ("The ruler's rows: an empty one is folded until it has something, or is opened by hand; a hidden one stays hidden");
        {
            auto edit = newSong (t.engine);
            const auto shown = [&edit]
            {
                juce::String text;
                for (auto row : wwd::rulerRows)
                    text += wwd::showsRow (*edit, row) ? "1" : "0";
                return text;
            };
            expectEquals (shown(), juce::String ("000"), "a new song");
            wwd::addMarker (*edit, at (1.0));
            wwd::addTempoChange (*edit, at (4.0)).setBpm (90.0);
            expectEquals (shown(), juce::String ("011"));
            wwd::showRow (*edit, wwd::RulerRow::sections, true);
            expectEquals (shown(), juce::String ("011"), "not hidden, but empty");
            wwd::showRow (*edit, wwd::RulerRow::sections, true, true);
            expectEquals (shown(), juce::String ("111"), "opened by hand");
            wwd::showRow (*edit, wwd::RulerRow::sections, false);
            wwd::addSection (*edit, at (0.0), 2);
            expectEquals (shown(), juce::String ("011"), "hidden");
            wwd::showRow (*edit, wwd::RulerRow::sections, true);
            wwd::removeTempoChange (wwd::tempoChangeAt (*edit, at (4.0)));
            expectEquals (shown(), juce::String ("110"));
        }

        beginTest ("Takes and a frozen track's clips follow the tempo, and move, split and copy with sections");
        {
            // At 120 BPM: a 2-bar section at 0 s and one at 4 s. A MIDI clip across the edge, kept as a take; the same under a freeze.
            auto edit = newSong (t.engine);
            auto* a = wwd::addSection (*edit, te::TimeRange (at (0.0), at (3.9)));
            wwd::addSection (*edit, te::TimeRange (at (4.0), at (7.9)));
            auto* track = wwd::addAudioTrack (*edit);
            auto* frozen = wwd::addAudioTrack (*edit);
            auto clip = track->insertMIDIClip ({ at (3.0), at (5.0) }, nullptr);
            const auto lane = wwd::takes::keep (*track, clip->state);
            frozen->insertMIDIClip ({ at (3.0), at (5.0) }, nullptr);
            const auto file = t.folder.getChildFile ("frozen.wav");
            wwd::test::writeTone (file);
            wwd::freeze (*frozen, file, at (3.0));
            using Places = std::vector<std::pair<double, double>>;
            const auto placesOf = [] (const std::vector<juce::ValueTree>& states)
            {
                Places places;   // start and length
                for (const auto& s : states)
                    places.push_back ({ std::round ((double) s[te::IDs::start] * 1000.0) / 1000.0, std::round ((double) s[te::IDs::length] * 1000.0) / 1000.0 });
                std::sort (places.begin(), places.end());
                return places;
            };
            const auto expectBoth = [&] (const Places& wanted, const juce::String& what)
            {
                std::vector<juce::ValueTree> kept;
                for (const auto& piece : wwd::takes::piecesOf (lane))
                    kept.push_back (piece.state);
                expect (placesOf (kept) == wanted, "takes: " + what);
                expect (placesOf (wwd::clipsUnderFreeze (*frozen)) == wanted, "frozen: " + what);
            };

            edit->getUndoManager().beginNewTransaction();
            wwd::setTempoAt (*edit, at (0.0), 60.0);
            expectBoth ({ { 6.0, 4.0 } }, "half the tempo");
            wwd::undo (*edit);
            expectBoth ({ { 3.0, 2.0 } }, "undone");

            edit->getUndoManager().beginNewTransaction();
            wwd::moveSection (*a, at (8.1), false);
            expectBoth ({ { 0.0, 1.0 }, { 7.0, 1.0 } }, "cut at the edge, each part with its section");
            wwd::takes::useAll (*track, lane);
            expectEquals ((int) wwd::takes::playing (*track, lane).size(), 2, "and the parts still line up with what plays");
            wwd::undo (*edit);
            expectBoth ({ { 3.0, 2.0 } }, "undone");

            edit->getUndoManager().beginNewTransaction();
            wwd::moveSection (*a, at (4.0), true);
            expectBoth ({ { 3.0, 1.0 }, { 7.0, 1.0 }, { 8.0, 1.0 } }, "copied with a copied section");
            wwd::unfreeze (*frozen);
            expectEquals (frozen->getClips().size(), 3);
            std::set<te::EditItemID> ids;
            for (auto* c : frozen->getClips())
                ids.insert (c->itemID);
            expectEquals ((int) ids.size(), 3, "each its own clip");

            // Notes and a beat, frozen: a copied section has their clips and lanes, and the beat's rows are still its own.
            for (const auto beat : { false, true })
            {
                auto song = newSong (t.engine);
                auto* verse = wwd::addSection (*song, te::TimeRange (at (0.0), at (3.9)));
                auto* player = beat ? wwd::addBeatTrack (*song) : wwd::addMidiTrack (*song, nullptr);
                const auto rows = wwd::rowsOf (*player).size();
                player->insertMIDIClip ({ at (1.0), at (3.0) }, nullptr);
                player->getVolumePlugin()->volParam->getCurve().addPoint (at (1.0), 0.2f, 0.0f);
                player->getVolumePlugin()->volParam->getCurve().addPoint (at (3.0), 0.7f, 0.0f);
                wwd::freeze (*player, file, at (0.0));
                song->getUndoManager().beginNewTransaction();
                wwd::moveSection (*verse, at (4.0), true);
                expectEquals ((int) wwd::clipsUnderFreeze (*player).size(), 2, player->getName());
                expectWithinAbsoluteError (player->getVolumePlugin()->volParam->getCurve().getValueAt (at (6.0)), player->getVolumePlugin()->volParam->getCurve().getValueAt (at (2.0)), 1.0e-3f, player->getName());
                wwd::unfreeze (*player);
                expect (player->getClips().size() == 2 && wwd::rowsOf (*player).size() == rows, player->getName());
            }
        }

        beginTest ("A section moved across a tempo change keeps its bars, and its clips their bars and notes");
        {
            // 120 BPM, then 60 from bar 3 (beat 8, 4 s). A: bars 1-2 (beats 0-8), B: bars 3-4 (beats 8-16, 4-12 s).
            auto edit = newSong (t.engine);
            wwd::setTempoAt (*edit, wwd::addTempoChange (*edit, at (4.0)).getStartTime(), 60.0);
            auto* track = wwd::addAudioTrack (*edit);
            const auto beat = [&] (double b) { return edit->tempoSequence.toTime (te::BeatPosition::fromBeats (b)); };
            const auto beatOf = [&] (te::TimePosition p) { return edit->tempoSequence.toBeats (p).inBeats(); };
            auto* a = wwd::addSection (*edit, te::TimeRange (beat (0), beat (7.9)));
            auto* b = wwd::addSection (*edit, te::TimeRange (beat (8), beat (15.9)));
            auto inA = track->insertMIDIClip ({ beat (2), beat (6) }, nullptr);
            inA->getSequence().addNote (60, te::BeatPosition::fromBeats (1.0), te::BeatDuration::fromBeats (1.0), 100, 0, nullptr);   // song beat 3
            auto across = track->insertMIDIClip ({ beat (6), beat (10) }, nullptr);
            across->getSequence().addNote (62, te::BeatPosition::fromBeats (3.0), te::BeatDuration::fromBeats (0.5), 100, 0, nullptr);   // song beat 9
            const auto noteBeats = [&]
            {
                std::vector<double> found;   // each note's song beat, if its clip plays it
                for (auto* clip : track->getClips())
                    if (auto* midi = dynamic_cast<te::MidiClip*> (clip))
                        for (auto* note : midi->getSequence().getNotes())
                            if (const auto at = midi->getContentStartBeat().inBeats() + note->getStartBeat().inBeats();
                                at >= beatOf (clip->getPosition().getStart()) - 1e-6 && at < beatOf (clip->getPosition().getEnd()) - 1e-6)
                                found.push_back (std::round (at * 1000.0) / 1000.0);
                std::sort (found.begin(), found.end());
                return found;
            };
            expect (noteBeats() == std::vector<double> { 3.0, 9.0 });

            edit->getUndoManager().beginNewTransaction();
            wwd::moveSection (*a, beat (16), false);   // after B: A is beats 8-16, B beats 0-8
            expectWithinAbsoluteError (beatOf (a->getPosition().getStart()), 8.0, 1e-6);
            expectWithinAbsoluteError (beatOf (a->getPosition().getEnd()), 16.0, 1e-6, "A keeps its bars under 60 BPM");
            expectWithinAbsoluteError (beatOf (b->getPosition().getEnd()), 8.0, 1e-6, "B keeps its bars under 120 BPM");
            expectWithinAbsoluteError (beatOf (inA->getPosition().getStart()), 10.0, 1e-6);
            expectWithinAbsoluteError (beatOf (inA->getPosition().getEnd()), 14.0, 1e-6, "a MIDI clip keeps its length in beats");
            expect (noteBeats() == std::vector<double> { 1.0, 11.0 }, "every note on its new beat, split clip too");
            expectEquals (edit->tempoSequence.getNumTempos(), 2, "the tempo change stays put");
            expectWithinAbsoluteError (edit->tempoSequence.getTempo (1)->getStartBeat().inBeats(), 8.0, 1e-9);
        }

        beginTest ("A section dropped inside another goes in at its nearer edge: sections never overlap");
        {
            auto edit = newSong (t.engine);
            auto* a = wwd::addSection (*edit, te::TimeRange (at (0.0), at (3.9)));   // 0-4 s
            auto* b = wwd::addSection (*edit, te::TimeRange (at (4.0), at (11.9)));  // 4-12 s
            expectWithinAbsoluteError (wwd::sectionDropAt (*edit, { a }, at (6.0)).inSeconds(), 4.0, 1e-9);
            expectWithinAbsoluteError (wwd::sectionDropAt (*edit, { a }, at (10.0)).inSeconds(), 12.0, 1e-9);
            wwd::moveSection (*a, at (6.0), false);   // B's start: nothing to move past
            wwd::moveSection (*a, at (10.0), true);    // a copy at B's end
            const auto all = wwd::sections (*edit);
            for (size_t i = 1; i < all.size(); ++i)
                expect (all[i - 1]->getPosition().getEnd() <= all[i]->getPosition().getStart() + te::TimeDuration::fromSeconds (1e-6), "no overlap");
            expectEquals ((int) all.size(), 3);
            expectWithinAbsoluteError (all[2]->getPosition().getStart().inSeconds(), 12.0, 1e-6);
            juce::ignoreUnused (b);
        }

        beginTest ("Several sections move together as one undo step, with their clips, automation, takes and a cell untouched");
        {
            // Four 2-bar sections (0, 4, 8, 12 s), a clip in each, a ramp over the whole, a take across A|B, a cell.
            auto edit = newSong (t.engine);
            auto* track = wwd::addAudioTrack (*edit);
            std::vector<te::ArrangerClip*> s;
            std::vector<te::MidiClip::Ptr> clips;
            for (int i = 0; i < 4; ++i)
            {
                s.push_back (wwd::addSection (*edit, te::TimeRange (at (4.0 * i), at (4.0 * i + 3.9))));
                s.back()->setName (juce::String::charToString ((juce::juce_wchar) ('A' + i)));
                clips.push_back (track->insertMIDIClip ({ at (4.0 * i + 1.0), at (4.0 * i + 2.0) }, nullptr));
            }
            auto takenClip = track->insertMIDIClip ({ at (3.0), at (5.0) }, nullptr);
            const auto lane = wwd::takes::keep (*track, takenClip->state);
            takenClip->removeFromParent();
            te::Clip::Ptr cell = wwd::addCell (*wwd::addMidiTrack (*edit, {}), 0);
            expect (cell != nullptr);
            const auto cellLength = cell->getLengthInBeats().inBeats();
            auto& curve = track->getVolumePlugin()->volParam->getCurve();
            curve.addPoint (at (0.0), 0.0f, 0.0f);
            curve.addPoint (at (16.0), 0.8f, 0.0f);

            const auto order = [&]
            {
                juce::String names;
                for (auto* section : wwd::sections (*edit))
                    names << section->getName();
                return names;
            };
            const auto starts = [&]
            {
                std::vector<double> found;
                for (const auto& clip : clips)
                    found.push_back (std::round (clip->getPosition().getStart().inSeconds() * 1000.0) / 1000.0);
                return found;
            };
            const auto lastTake = [&]
            {
                double length = 0.0, from = 1.0e9;
                for (const auto& piece : wwd::takes::piecesOf (lane))
                {
                    length += piece.range.getLength().inSeconds();
                    from = std::min (from, piece.range.getStart().inSeconds());
                }
                return std::pair (std::round (from * 1000.0) / 1000.0, std::round (length * 1000.0) / 1000.0);
            };

            edit->getUndoManager().beginNewTransaction();
            auto moved = wwd::moveSections (*edit, { s[2], s[0] }, at (16.1), false);   // A and C to the end
            expectEquals (order(), juce::String ("BDAC"), "they go together, in the song's order");
            expectEquals ((int) moved.size(), 2);
            expect (starts() == std::vector<double> { 9.0, 1.0, 13.0, 5.0 }, "each clip with its section");
            expectWithinAbsoluteError (lastTake().second, 2.0, 1e-3, "the take, cut at the edge, keeps all of itself");
            expectWithinAbsoluteError (curve.getValueAt (at (8.0 + 1.0)), 0.05f, 1e-3f, "A's automation went with it");
            expectWithinAbsoluteError (cell->getLengthInBeats().inBeats(), cellLength, 1e-9, "a cell isn't on the timeline");
            wwd::undo (*edit);
            expectEquals (order(), juce::String ("ABCD"), "one undo puts all back");
            expect (starts() == std::vector<double> { 1.0, 5.0, 9.0, 13.0 });
            expectWithinAbsoluteError (lastTake().first, 3.0, 1e-3);

            edit->getUndoManager().beginNewTransaction();
            const auto copies = wwd::moveSections (*edit, { s[0], s[2] }, at (16.0), true);
            expectEquals (order(), juce::String ("ABCDAC"));
            expectEquals ((int) copies.size(), 2);
            expectEquals ((int) track->getClips().size(), 6 + 0);
            wwd::undo (*edit);
            expectEquals (order(), juce::String ("ABCD"));

            edit->getUndoManager().beginNewTransaction();
            wwd::moveSections (*edit, { s[0], s[1] }, at (16.0), false, false);   // labels only
            expectEquals (order(), juce::String ("CDAB"));
            expect (starts() == std::vector<double> { 1.0, 5.0, 9.0, 13.0 }, "the music stays put");
            wwd::undo (*edit);
            wwd::moveSections (*edit, { s[0], s[1] }, at (5.0), false, false);
            expect (s[0]->getPosition().getStart() == at (0.0), "labels dropped within themselves stay put");
            expect (wwd::moveSections (*edit, { s[0] }, at (5.0), false, false).front() == s[0]);
            expectEquals (order(), juce::String ("ABCD"), "no room: nothing happens");
        }

        beginTest ("Loop these sections, and step between them");
        {
            auto edit = newSong (t.engine);
            auto* a = wwd::addSection (*edit, te::TimeRange (at (4.0), at (7.9)));
            auto* b = wwd::addSection (*edit, te::TimeRange (at (12.0), at (15.9)));
            wwd::loopSections ({ a, b });
            expect (edit->getTransport().getLoopRange() == te::TimeRange (at (4.0), at (16.0)));
            expect (wwd::nextSection (*edit, at (0.0)) == a && wwd::nextSection (*edit, at (4.0)) == b);
            expect (wwd::previousSection (*edit, at (13.0)) == b && wwd::previousSection (*edit, at (12.0)) == a);
            expect (wwd::previousSection (*edit, at (4.0)) == nullptr && wwd::nextSection (*edit, at (12.0)) == nullptr);
        }

        beginTest ("Loop this section");
        {
            auto edit = newSong (t.engine);
            auto* section = wwd::addSection (*edit, at (4.0));
            wwd::loopSections ({ section });
            expect (edit->getTransport().looping.get());
            expect (edit->getTransport().getLoopRange() == section->getPosition().time);
        }

        beginTest ("Jumping to a marker while playing keeps playing; Stop returns there");
        {
            auto edit = newSong (t.engine);
            auto* marker = wwd::addMarker (*edit, at (6.0));
            t.storage->set (wwd::settings::stopBehaviour, wwd::StopBehaviour::returnToPlayStart);
            wwd::Recorder recorder (*edit);
        wwd::Transport transport (*edit, *t.storage, recorder);
            te::HostedAudioDeviceInterface::Parameters params;
            params.sampleRate = 48000.0;
            params.blockSize = 256;
            auto player = te::test_utilities::createEnginePlayer (*edit, params);
            transport.play();
            player->process (4096);
            transport.jumpTo (marker->getPosition().getStart());
            expect (transport.isPlaying());
            player->process (4096);
            expect (edit->getTransport().getPosition().inSeconds() >= 6.0);
            transport.stop();
            expectWithinAbsoluteError (edit->getTransport().getPosition().inSeconds(), 6.0, 0.001);
        }

        beginTest ("Undo puts a tempo change back, content and all");
        {
            auto edit = newSong (t.engine);
            auto* track = wwd::addAudioTrack (*edit);
            auto midi = track->insertMIDIClip ({ at (8.0), at (10.0) }, nullptr);
            edit->getUndoManager().beginNewTransaction();
            wwd::setTempoAt (*edit, at (0.0), 60.0);
            expectWithinAbsoluteError (midi->getPosition().getStart().inSeconds(), 16.0, 1e-6);
            wwd::undo (*edit);
            expectWithinAbsoluteError (wwd::tempoAt (*edit, at (0.0)), 120.0, 1e-9);
            expectWithinAbsoluteError (midi->getPosition().getStart().inSeconds(), 8.0, 1e-6);
        }

        beginTest ("Adding, moving and removing a change are one undo step each");
        {
            auto edit = newSong (t.engine);
            auto* track = wwd::addAudioTrack (*edit);
            auto midi = track->insertMIDIClip ({ at (8.0), at (10.0) }, nullptr);   // bar 5
            auto& um = edit->getUndoManager();
            um.beginNewTransaction();
            wwd::setTempoAt (*edit, wwd::addTempoChange (*edit, at (4.0)).getStartTime(), 60.0);   // bar 3: one step
            expectWithinAbsoluteError (midi->getPosition().getStart().inSeconds(), 12.0, 1e-6);
            um.beginNewTransaction();
            wwd::moveTempoChange (*edit->tempoSequence.getTempo (1), at (2.0));    // to bar 2
            expectWithinAbsoluteError (midi->getPosition().getStart().inSeconds(), 14.0, 1e-6);
            um.beginNewTransaction();
            wwd::removeTempoChange (*edit->tempoSequence.getTempo (1));
            expectWithinAbsoluteError (midi->getPosition().getStart().inSeconds(), 8.0, 1e-6);
            for (const auto expected : { 14.0, 12.0, 8.0 })
            {
                wwd::undo (*edit);
                expectWithinAbsoluteError (midi->getPosition().getStart().inSeconds(), expected, 1e-6, "after undo");
            }
            expectEquals (edit->tempoSequence.getNumTempos(), 1);
        }

        beginTest ("A signature change moves onto the bar lines of the one before it");
        {
            auto edit = newSong (t.engine);
            wwd::addSignatureChange (*edit, at (4.0));       // bar 3 (beat 8)
            wwd::setSignatureAt (*edit, at (4.0), 3);
            auto& change = *edit->tempoSequence.getTimeSig (1);
            wwd::moveSignatureChange (change, at (5.6));      // beat 11.2: nearest 4/4 bar line is beat 12
            expectEquals (change.getStartBeat().inBeats(), 12.0);
            wwd::moveSignatureChange (change, at (0.1));      // never onto or before the change before it
            expectEquals (change.getStartBeat().inBeats(), 4.0);
        }
    }

private:
    std::vector<Onset> checkClicks (const juce::AudioBuffer<float>& output, const std::vector<int>& expected, int beatsPerBar)
    {
        const auto onsets = onsetsOf (output);
        expectEquals ((int) onsets.size(), (int) expected.size(), "number of clicks");
        for (size_t i = 0; i < std::min (onsets.size(), expected.size()); ++i)
        {
            expect (std::abs (onsets[i].sample - expected[i]) <= 1,
                    "click " + juce::String ((int) i) + " at " + juce::String (onsets[i].sample) + ", expected " + juce::String (expected[i]));
            if (beatsPerBar > 0)
                expect ((i % (size_t) beatsPerBar == 0) == (onsets[i].peak > onsets[1].peak), "accent on click " + juce::String ((int) i));
        }
        return onsets;
    }
};

static TimelineTest timelineTest;
} // namespace
