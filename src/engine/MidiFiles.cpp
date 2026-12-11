#include "MidiFiles.h"
#include "Beat.h"
#include "Notes.h"
#include "Song.h"

namespace wwd
{
juce::String exportMidiFile (te::MidiClip& clip, const juce::File& file)
{
    auto& tempo = clip.edit.tempoSequence;
    const auto start = clip.getPosition().getStart();

    juce::MidiMessageSequence tempoTrack;
    tempoTrack.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60'000'000.0 / tempo.getBpmAt (start))));
    const auto& sig = tempo.getTimeSigAt (start);
    tempoTrack.addEvent (juce::MidiMessage::timeSignatureMetaEvent (sig.numerator.get(), sig.denominator.get()));

    // The notes that start inside the clip, from where it starts playing.
    ClipNotes source (clip);
    const auto range = source.range();
    const auto ticks = [] (double beats) { return (double) juce::roundToInt (beats * midiFileTicks); };
    juce::MidiMessageSequence notes;
    notes.addEvent (juce::MidiMessage::textMetaEvent (3, clip.getName()));   // track name
    for (const auto& n : source.notes())
        if (n.start >= range.getStart() && n.start < range.getEnd())
        {
            const auto from = ticks (n.start - range.getStart());
            notes.addEvent (juce::MidiMessage::noteOn (1, n.pitch, (juce::uint8) n.velocity), from);
            notes.addEvent (juce::MidiMessage::noteOff (1, n.pitch), std::max (from + 1, ticks (n.start + n.length - range.getStart())));
        }
    notes.updateMatchedPairs();

    juce::MidiFile midi;
    midi.setTicksPerQuarterNote (midiFileTicks);
    midi.addTrack (tempoTrack);
    midi.addTrack (notes);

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
        auto end = 0.0;
        for (const auto& n : notes)
            end = std::max (end, n.start + n.length);
        const auto length = std::max (1.0, std::ceil (end / barBeats)) * barBeats;   // whole bars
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
