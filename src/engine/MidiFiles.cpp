#include "MidiFiles.h"
#include "Beat.h"
#include "Notes.h"
#include "Song.h"

namespace wwd
{
namespace
{
/** A note as a file track holds it: start and end in beats from the clip's start, channel, pitch, velocity. */
struct FileNote { double from, to; int channel, pitch, velocity; };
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
    const auto addTrack = [&] (const juce::String& name, const std::vector<FileNote>& notes)
    {
        juce::MidiMessageSequence sequence;
        sequence.addEvent (juce::MidiMessage::textMetaEvent (3, name));   // track name
        for (const auto& [from, to, channel, pitch, velocity] : notes)
        {
            sequence.addEvent (juce::MidiMessage::noteOn (channel, pitch, (juce::uint8) velocity), ticks (from));
            sequence.addEvent (juce::MidiMessage::noteOff (channel, pitch), std::max (ticks (from) + 1, ticks (to)));
        }
        sequence.updateMatchedPairs();
        sequence.addEvent (juce::MidiMessage::endOfTrack(), std::max (ticks (length), sequence.getEndTime()));
        midi.addTrack (sequence);
    };

    if (isPatternClip (clip))
    {
        // A pattern clip: what it plays (swing and this clip's chance roll included) as one drum track: each row on its
        // own note (rowNote), on the drum channel. A step's Pitch can't travel: the row's note is what says which row it is.
        auto* track = clip.getTrack();
        const auto rows = rowsOf (*track).size();
        const auto range = clip.getEditTimeRange();
        std::vector<FileNote> notes;
        std::map<int, std::pair<double, int>> held;   // row: start, velocity
        for (const auto& n : buildSchedule (*track))
        {
            // Note-ons inside the clip; a note-off after its end is cut at the end (swing can push one past it).
            const auto row = n.channel - 1;
            if (row < 0 || row >= rows || n.time < range.getStart().inSeconds() || (n.on && n.time >= range.getEnd().inSeconds()))
                continue;
            const auto beat = std::min (length, tempo.toBeats (te::TimePosition::fromSeconds (n.time)).inBeats() - startBeat);
            if (n.on)
                held[row] = { beat, n.velocity };
            else if (held.contains (row))
            {
                notes.push_back ({ held[row].first, beat, drumChannel, rowNote (row), held[row].second });
                held.erase (row);
            }
        }
        addTrack (clip.getName(), notes);
    }
    else
    {
        // The notes that start inside the clip, from where it starts playing.
        ClipNotes source (clip);
        const auto range = source.range();
        std::vector<FileNote> notes;
        for (const auto& n : source.notes())
            if (n.start >= range.getStart() && n.start < range.getEnd())
                notes.push_back ({ n.start - range.getStart(), n.start + n.length - range.getStart(), 1, n.pitch, n.velocity });
        addTrack (clip.getName(), notes);
    }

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

    const auto tracks = format == 2 ? std::min (1, midi.getNumTracks()) : midi.getNumTracks();
    for (int i = 0; i < tracks; ++i)
    {
        auto sequence = *midi.getTrack (i);
        sequence.updateMatchedPairs();
        std::vector<Note> notes;
        juce::String trackName;
        for (auto* e : sequence)
        {
            const auto& m = e->message;
            if (m.isTrackNameEvent() && trackName.isEmpty())
                trackName = m.getTextFromTextMetaEvent();
            if (m.isNoteOn() && e->noteOffObject != nullptr)
                notes.push_back ({ 0, m.getTimeStamp() / ppq, (e->noteOffObject->message.getTimeStamp() - m.getTimeStamp()) / ppq,
                                   m.getNoteNumber(), juce::jlimit (1, 127, (int) m.getVelocity()) });
        }
        if (notes.empty())
            continue;

        // The first part on `first`, the rest on new tracks right below the last one used.
        auto* track = result.clips.isEmpty() && first != nullptr && playsMidi (*first) && ! isBeatTrack (*first) ? first : nullptr;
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
        const auto trackEnd = sequence.getEndTime() / ppq;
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
    if (result.clips.isEmpty())
        result.problem = file.getFileName() + " has no notes";
    return result;
}
} // namespace wwd
