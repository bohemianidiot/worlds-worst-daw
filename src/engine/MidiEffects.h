#pragma once

#include "Effects.h"

namespace wwd
{
/** A device that changes the notes on their way to the instrument (docs/systems/stock-devices.md). It sits before the
    instrument in the chain. What a held key turned into is remembered, so letting go always stops the right notes,
    whatever has been turned since. */
class MidiEffectPlugin : public StockPlugin
{
public:
    explicit MidiEffectPlugin (te::PluginCreationInfo info) : StockPlugin (info) {}
    bool takesMidiInput() override { return true; }
    void initialise (const te::PluginInitialisationInfo&) final;
    void reset() final;
    void applyToBuffer (const te::PluginRenderContext&) final;
    void deinitialise() final;

protected:
    /** A key went down or up at `sample` of this block. */
    virtual void keyDown (int sample, int channel, int note, float velocity) = 0;
    virtual void keyUp (int sample, int channel, int note) = 0;
    /** After the block's keys: a device with a clock plays its steps here. */
    virtual void run (int /*samples*/) {}
    virtual void forget() {}   // every key up

    /** Plays a note `sample` samples from the block's start (past its end: later) for key `from`; it stops when that key
        is let go, or after `length` samples if it's given one. */
    void play (int sample, int channel, int note, float velocity, int from, int length = 0);
    /** Stops what key `from` started. A key this device never saw go down (it was added while the key was held) has its
        end passed on. */
    void stop (int sample, int channel, int from);
    void passEnd (int sample, int channel, int note);

    double rate = 48000.0, beat = 0.0;
    std::atomic<double> bpm { 120.0 };   // also read for a tail's length, off the audio thread
    bool playing = false;
    juce::Random random;

private:
    struct Event { int at = 0; juce::uint8 channel = 1, note = 0, from = 0; bool on = false; float velocity = 0.0f; bool timed = false; };
    static constexpr size_t most = 512;
    std::array<Event, most> waiting;   // notes on and off still to come, unsorted
    size_t count = 0;
    struct Held { juce::uint8 channel = 1, note = 0, from = 0; };
    std::array<Held, most> held;   // the notes held keys turned into; the end of each always has room in `waiting`
    size_t numHeld = 0;
    std::array<std::array<juce::uint8, 128>, 16> sounding {};   // [channel - 1][note]: how many are on
    std::unique_ptr<te::tempo::Sequence::Position> position;
    te::MidiMessageArray out;

    te::SafeSelectable<te::Track> lastTrack;

    void add (Event);
    void flush (int samples);
    void silence();   // stops everything sounding, held keys kept
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
};

/** Arpeggiator: plays held keys one at a time, in time with the song (or its own clock while stopped). */
class ArpPlugin final : public MidiEffectPlugin
{
public:
    explicit ArpPlugin (te::PluginCreationInfo);
    ~ArpPlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdArp";
    static const char* getPluginName() { return "Arpeggiator"; }
    juce::String getName() const override { return getPluginName(); }
    juce::String getPluginType() override { return xmlTypeName; }

    te::AutomatableParameter::Ptr style, step, gate, octaves, swing, hold, accent, chance;
    enum Style { up, down, upDown, asPlayed, anyOrder, together };

    // What it plays, for its picture too.
    /** Which of `total` notes, low to high, a style that goes in order plays at step `index` of its pattern. */
    static int placeOf (int style, int index, int total);
    /** How loud a step is (0..1), and how late, as a part of a step. */
    float levelAt (juce::int64 step) const;
    double lateAt (juce::int64 step) const;

private:
    struct Key { int note = 0; float velocity = 0.0f; };
    std::array<Key, 32> keys;   // in the order they were played
    int numKeys = 0, numDown = 0, index = 0, channel = 1;
    double clock = 0.0;
    bool waitingForFirst = false;

    void keyDown (int, int, int, float) override;
    void keyUp (int, int, int) override;
    void run (int) override;
    void forget() override { numKeys = numDown = index = 0; waitingForFirst = false; }
    void fire (int sample, juce::int64 stepNumber, double samplesPerStep);
};

/** Chord: each key plays up to four more notes, together or strummed. */
class ChordPlugin final : public MidiEffectPlugin
{
public:
    explicit ChordPlugin (te::PluginCreationInfo);
    ~ChordPlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdChord";
    static const char* getPluginName() { return "Chord"; }
    juce::String getName() const override { return getPluginName(); }
    juce::String getPluginType() override { return xmlTypeName; }

    te::AutomatableParameter::Ptr chord, inversion, strum, softer;
    std::array<te::AutomatableParameter::Ptr, 4> added;

    /** What a key plays, as steps from it, low to high, Inversion included. */
    struct Notes { std::array<int, 5> steps {}; size_t count = 0; };
    Notes notes() const;

private:
    void keyDown (int, int, int, float) override;
    void keyUp (int sample, int channel, int note) override { stop (sample, channel, note); }
};

/** Scale: moves notes onto a scale, or leaves out the ones that aren't in it. */
class ScalePlugin final : public MidiEffectPlugin
{
public:
    explicit ScalePlugin (te::PluginCreationInfo);
    ~ScalePlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdScale";
    static const char* getPluginName() { return "Scale"; }
    juce::String getName() const override { return getPluginName(); }
    juce::String getPluginType() override { return xmlTypeName; }

    te::AutomatableParameter::Ptr root, scale, others, transpose;

private:
    void keyDown (int, int, int, float) override;
    void keyUp (int sample, int channel, int note) override { stop (sample, channel, note); }
};

/** Randomiser: chance, velocity, pitch and lateness, a little different every time. */
class RandomiserPlugin final : public MidiEffectPlugin
{
public:
    explicit RandomiserPlugin (te::PluginCreationInfo);
    ~RandomiserPlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdRandomiser";
    static const char* getPluginName() { return "Randomiser"; }
    juce::String getName() const override { return getPluginName(); }
    juce::String getPluginType() override { return xmlTypeName; }

    te::AutomatableParameter::Ptr chance, velocity, pitchChance, pitchRange, pitchStep, late;

private:
    void keyDown (int, int, int, float) override;
    void keyUp (int sample, int channel, int note) override { stop (sample, channel, note); }
};

/** Note echo: repeats each note, quieter each time, moving in pitch if you like. */
class NoteEchoPlugin final : public MidiEffectPlugin
{
public:
    explicit NoteEchoPlugin (te::PluginCreationInfo);
    ~NoteEchoPlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdNoteEcho";
    static const char* getPluginName() { return "Note echo"; }
    juce::String getName() const override { return getPluginName(); }
    juce::String getPluginType() override { return xmlTypeName; }

    te::AutomatableParameter::Ptr repeats, sync, time, note, fade, pitch, gate;
    double gapSeconds() const;
    double getTailLength() const override { return gapSeconds() * (repeats->getCurrentValue() + 1.0); }

private:
    void keyDown (int, int, int, float) override;
    void keyUp (int sample, int channel, int key) override { stop (sample, channel, key); }
};

struct MidiEffectKind { const char* type; const char* name; };
const std::vector<MidiEffectKind>& midiEffectKinds();
void registerMidiEffects (te::PluginManager&);
bool isMidiEffect (te::Plugin&);
} // namespace wwd
