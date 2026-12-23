#include "MidiFiles.h"
#include "Clips.h"
#include "Beat.h"
#include "Notes.h"
#include "NoteLines.h"
#include "Song.h"

namespace wwd
{
namespace
{
/** A note as a file track holds it: start and end in beats from the clip's start, channel, pitch, velocities. */
struct FileNote { double from, to; int channel, pitch, velocity, release; };
constexpr int drumChannel = 10;   // General MIDI's drum channel
} // namespace

juce::String exportMidiFile (te::MidiClip& clip, const juce::File& file)
{
    auto& tempo = clip.edit.tempoSequence;
    const auto start = clip.getPosition().getStart();

    juce::MidiMessageSequence tempoTrack;
    tempoTrack.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60'000'000.0 / tempo.getBpmAt (start))));
    const auto& sig = tempo.getTimeSigAt (start);
    tempoTrack.addEvent (juce::MidiMessage::timeSignatureMetaEvent (sig.numerator.get(), sig.denominator.get()));

    juce::MidiFile midi;
    midi.setTicksPerQuarterNote (midiFileTicks);
    midi.addTrack (tempoTrack);

    // Every track ends where the clip does (an end-of-track event), so an import gets the clip's own length back.
    const auto ticks = [] (double beats) { return (double) juce::roundToInt (beats * midiFileTicks); };
    const auto startBeat = tempo.toBeats (start).inBeats();
    const auto length = tempo.toBeats (clip.getPosition().getEnd()).inBeats() - startBeat;
    const auto addTrack = [&] (const juce::String& name, const std::vector<FileNote>& notes, const std::vector<juce::MidiMessage>& controllers)
    {
        juce::MidiMessageSequence sequence;
        sequence.addEvent (juce::MidiMessage::textMetaEvent (3, name));   // track name
        for (const auto& m : controllers)
            sequence.addEvent (m, ticks (m.getTimeStamp()));
        for (const auto& [from, to, channel, pitch, velocity, release] : notes)
        {
            sequence.addEvent (juce::MidiMessage::noteOn (channel, pitch, (juce::uint8) velocity), ticks (from));
            sequence.addEvent (juce::MidiMessage::noteOff (channel, pitch, (juce::uint8) release), std::max (ticks (from) + 1, ticks (to)));
        }
        sequence.updateMatchedPairs();
        sequence.addEvent (juce::MidiMessage::endOfTrack(), std::max (ticks (length), sequence.getEndTime()));
        midi.addTrack (sequence);
    };

    // What the clip plays: its playback sequence (a loop's repeats, the groove, this clip's chance roll, mute, release
    // velocity and controller ramps, as playback has them), from where it starts, cut at its end. A beat clip's notes
    // go on the drum channel; a row's Pitch can't travel (the note says which row it is). A melodic note with a pitch line
    // has a channel of its own, bends and all, as MPE does.
    auto* track = clip.getTrack();
    const auto channel = track != nullptr && isBeatTrack (*track) ? drumChannel : 1;
    auto played = playbackSequence (clip.getSequenceLooped(), clip, te::MidiList::TimeBase::beats, false,
                                    channel == drumChannel ? NoteChannels::none : NoteChannels::lined);
    played.updateMatchedPairs();
    std::vector<FileNote> notes;
    std::vector<juce::MidiMessage> controllers;   // pitch bend, CCs and channel pressure, on the file's channel
    for (auto* e : played)
    {
        const auto& m = e->message;
        if ((m.isController() || m.isPitchWheel() || m.isChannelPressure()) && m.getTimeStamp() > -1.0e-9 && m.getTimeStamp() < length - 1.0e-9)
        {
            auto onChannel = m;
            onChannel.setChannel (m.getChannel() > 1 ? m.getChannel() : channel);
            controllers.push_back (onChannel);
            continue;
        }
        if (! m.isNoteOn() || e->noteOffObject == nullptr || m.getTimeStamp() < -1.0e-9 || m.getTimeStamp() >= length - 1.0e-9)
            continue;
        notes.push_back ({ m.getTimeStamp(), std::min (length, e->noteOffObject->message.getTimeStamp()), m.getChannel() > 1 ? m.getChannel() : channel, m.getNoteNumber(),
                           (int) m.getVelocity(), (int) e->noteOffObject->message.getVelocity() });
    }
    addTrack (clip.getName(), notes, controllers);

    // Through a temporary file, so a failed write leaves an old file of that name as it was.
    juce::TemporaryFile temp (file);
    {
        juce::FileOutputStream out (temp.getFile());
        if (! out.openedOk() || ! midi.writeTo (out, 1))
            return "Couldn't write " + file.getFileName();
    }
    if (! temp.overwriteTargetFileWithTemporary())
        return "Couldn't write " + file.getFileName();
    return {};
}

bool isMidiFile (const juce::File& file)
{
    return file.hasFileExtension ("mid;midi");
}

MidiImport importMidiFile (te::Edit& edit, te::AudioTrack* first, const juce::File& file, te::TimePosition at)
{
    MidiImport result;
    juce::FileInputStream in (file);
    juce::MidiFile midi;
    int format = 1;
    if (! in.openedOk() || ! midi.readFrom (in, true, &format) || midi.getTimeFormat() <= 0)
    {
        result.problem = file.getFileName() + " isn't a MIDI file this can read";
        return result;
    }
    const auto ppq = (double) midi.getTimeFormat();
    auto& tempo = edit.tempoSequence;
    const auto startBeat = tempo.toBeats (at).inBeats();
    const auto& sig = tempo.getTimeSigAt (at);
    const auto barBeats = sig.numerator.get() * 4.0 / sig.denominator.get();

    // Each file track with notes is a part; onto a beat track, the whole file is one part (one drum clip).
    struct Part { std::vector<Note> notes; juce::String name; double end = 0.0; };
    std::vector<Part> parts;
    const auto ontoBeats = first != nullptr && isBeatTrack (*first);
    const auto tracks = format == 2 ? std::min (1, midi.getNumTracks()) : midi.getNumTracks();
    for (int i = 0; i < tracks; ++i)
    {
        auto sequence = *midi.getTrack (i);
        sequence.updateMatchedPairs();
        Part part;
        for (auto* e : sequence)
        {
            const auto& m = e->message;
            if (m.isTrackNameEvent() && part.name.isEmpty())
                part.name = m.getTextFromTextMetaEvent();
            if (m.isNoteOn() && e->noteOffObject != nullptr)
            {
                // A note-off of 0 (or a note-on of 0, as many files end notes) carries no release velocity: 64.
                const auto& off = e->noteOffObject->message;
                const auto release = off.isNoteOff (false) && off.getVelocity() > 0 ? (int) off.getVelocity() : 64;
                part.notes.push_back ({ 0, m.getTimeStamp() / ppq, (off.getTimeStamp() - m.getTimeStamp()) / ppq,
                                        m.getNoteNumber(), juce::jlimit (1, 127, (int) m.getVelocity()), release });
            }
        }
        part.end = sequence.getEndTime() / ppq;
        if (part.notes.empty())
            continue;
        if (ontoBeats && ! parts.empty())
        {
            parts.front().notes.insert (parts.front().notes.end(), part.notes.begin(), part.notes.end());
            parts.front().end = std::max (parts.front().end, part.end);
            continue;
        }
        parts.push_back (ontoBeats ? Part { part.notes, {}, part.end } : part);
    }

    for (const auto& [notes, trackName, trackEnd] : parts)
    {
        // The first part on `first`, the rest on new tracks right below the last one used.
        auto* track = result.clips.isEmpty() && first != nullptr && takesNewClips (*first) ? first : nullptr;
        if (track == nullptr)
        {
            track = addMidiTrack (edit, nullptr);
            if (auto* above = result.clips.isEmpty() ? first : result.clips.getLast()->getTrack(); above != nullptr)
                edit.moveTrack (track, te::TrackInsertPoint (*above, false));
        }
        // The clip's length: where the track ends, when that's after its last note (a length chosen on purpose, as ours
        // export it); else the notes rounded up to whole bars.
        auto end = 0.0;
        for (const auto& n : notes)
            end = std::max (end, n.start + n.length);
        const auto length = trackEnd > end + 1e-9 ? trackEnd : std::max (1.0, std::ceil (end / barBeats)) * barBeats;
        const auto range = te::TimeRange (at, tempo.toTime (te::BeatPosition::fromBeats (startBeat + length)));
        const auto name = file.getFileNameWithoutExtension() + (trackName.isNotEmpty() ? " - " + trackName : juce::String());
        auto clip = track->insertMIDIClip (name, range, nullptr);
        if (clip == nullptr)
            continue;
        ClipNotes source (*clip);
        for (const auto& n : notes)
            source.add (n);
        result.clips.add (clip.get());
    }
    if (ontoBeats && ! result.clips.isEmpty())
        addRowsForNotes (*first);   // nothing dropped is silent by surprise
    if (result.clips.isEmpty())
        result.problem = file.getFileName() + " has no notes";
    return result;
}
} // namespace wwd
