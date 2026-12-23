#pragma once

#include "Automation.h"
#include "Notes.h"

namespace wwd
{
/** Pitch lines on notes (docs/systems/note-lines.md): a note's own curve of semitones, so it can glide, scoop or wobble
    while others hold still. Points are in beats from the note's start, kept on the note as Tracktion's PITCHBEND events
    with our bend. */
CurvePoints lineOf (const te::MidiNote&);
void setLine (te::MidiNote&, const CurvePoints&, juce::UndoManager*);

constexpr float lineRange = 48.0f;   // semitones either way: MPE's

/** What's left of a line `beats` into it, starting at the value it has there. */
CurvePoints lineFrom (const CurvePoints&, double beats);
/** A line for a note stretched to `k` times as long. */
CurvePoints lineStretched (CurvePoints, double k);

/** Each note's line made to slide into the next note's pitch over its last `glide` beats (at most half of it); the
    others come back unchanged. The next note is the nearest to start after it does. */
std::vector<Note> glideToNext (const std::vector<Note>& all, std::vector<Note> notes, double glide);

/** One note's line as a curve lane: times in the clip's beats, 0..1 from 48 semitones below the note to 48 above. */
class NoteLane final : public CurveLane
{
public:
    /** `named`: values say the pitch they reach (not on a beat row). */
    NoteLane (te::MidiClip& c, NoteId n, bool sayPitch = true) : clip (&c), note (n), named (sayPitch) {}
    NoteId noteId() const { return note; }

    CurvePoints points() const override;
    /** The first point of a line, unless it's at the note's start, gets one there too, so the note starts in tune. */
    int add (CurvePoint) const override;
    void remove (juce::Array<int>) const override;
    void set (int, CurvePoint) const override;
    juce::String text (float) const override;
    std::optional<float> defaultValue() const override { return 0.5f; }
    juce::String resetName() const override { return "Reset to the note's pitch"; }
    float valueAt (double) const override;
    bool isOn() const override;   // not while the note is muted
    double endTime() const override;
    juce::UndoManager& undo() const override;
    juce::String id() const override { return "note:" + juce::String (note); }

    static float toLane (float semitones) { return 0.5f + semitones / (2.0f * lineRange); }
    static float semitones (float lane)   { return (lane - 0.5f) * 2.0f * lineRange; }

private:
    te::MidiClip::Ptr clip;
    NoteId note;
    bool named;
    te::MidiNote* find() const;
};

//==============================================================================
/** Which of a track's notes play on channels of their own: none (a plugin that doesn't take per-note pitch: lines are
    silent there), the ones with lines (our instruments), or every note (a plugin switched to MPE). */
enum class NoteChannels { none, lined, all };
NoteChannels noteChannelsOf (te::Track&);
/** Whether a hosted instrument is sent per-note pitch (MPE); off until switched on. In the song. */
bool takesNoteLines (te::Plugin&);
void setTakesNoteLines (te::Plugin&, bool);
/** Whether a property of a plugin's is that choice (playback is rebuilt when it changes, undo included). */
bool isNoteLinesProperty (const juce::Identifier&);

/** A clip's playback with its notes' lines: each such note moved to a channel of its own from 2 to 16 (the one free the
    longest), its bend range said, its bend before it starts and then along its line. `noteFor`: the note a note-on
    is, and which part of it. Message thread. */
struct SoundingNote
{
    const te::MidiNote* note = nullptr;
    double into = 0.0;           // beats of the note already gone where it starts (cut by the clip's or the loop's start)
    double beatsPerUnit = 1.0;   // the sequence's times may be seconds
};
juce::MidiMessageSequence withLines (juce::MidiMessageSequence, NoteChannels, const std::function<SoundingNote (const juce::MidiMessage&)>& noteFor);
} // namespace wwd
