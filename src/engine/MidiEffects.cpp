#include "MidiEffects.h"
#include "Notes.h"

namespace wwd
{
using namespace stock;

namespace
{
const juce::NormalisableRange<float> toggle { 0.0f, 1.0f, 1.0f };
juce::NormalisableRange<float> steps (int count) { return { 0.0f, (float) count - 1.0f, 1.0f }; }
juce::String whole (float v) { return juce::String (juce::roundToInt (v)); }
juce::String semis (float v) { return (v > 0 ? "+" : "") + whole (v) + " st"; }
juce::String ms (float v)    { return whole (v) + " ms"; }
std::function<juce::String (float)> names (juce::StringArray list)
{
    return [list] (float v) { return list[juce::jlimit (0, list.size() - 1, juce::roundToInt (v))]; };
}
bool on (const te::AutomatableParameter::Ptr& p) { return p->getCurrentValue() >= 0.5f; }
int stepOf (const te::AutomatableParameter::Ptr& p) { return juce::roundToInt (p->getCurrentValue()); }
float share (const te::AutomatableParameter::Ptr& p) { return p->getCurrentValue() / 100.0f; }

/** A MIDI effect switched on or off, or taken out, can't end the notes it had sounding in the instrument, so the track
    is told to stop them all. Later, once the chain has changed. */
void stopNotesOn (te::Track* track)
{
    juce::MessageManager::callAsync ([track = te::makeSafeRef (*track)]
    {
        if (auto* audio = dynamic_cast<te::AudioTrack*> (track.get()))
            audio->injectLiveMidiMessage (juce::MidiMessage::allNotesOff (1), {});
    });
}
} // namespace

//==============================================================================
void MidiEffectPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    rate = info.sampleRate;
    if (auto* track = getOwnerTrack())
        lastTrack = te::SafeSelectable<te::Track> (*track);
    position = std::make_unique<te::tempo::Sequence::Position> (te::createPosition (edit.tempoSequence));
    reset();
}

void MidiEffectPlugin::deinitialise()
{
    if (auto* track = lastTrack.get(); track != nullptr && getOwnerTrack() == nullptr)   // removed, by hand or by undo
        stopNotesOn (track);
}

void MidiEffectPlugin::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property)
{
    StockPlugin::valueTreePropertyChanged (tree, property);
    if (tree == state && property == te::IDs::enabled)
        if (auto* track = getOwnerTrack())
            stopNotesOn (track);
}

void MidiEffectPlugin::reset()
{
    silence();
    forget();
}

void MidiEffectPlugin::silence()
{
    count = owed = 0;
    sounding.fill (0);
    for (auto& made : madeBy)
        made.fill (0);
}

void MidiEffectPlugin::add (Event e)
{
    jassert (count < most);   // play() keeps room for every end
    if (count < most)
        waiting[count++] = e;
}

void MidiEffectPlugin::play (int sample, int channel, int note, float velocity, int from, int length)
{
    if (note < 0 || note > 127 || count + owed + 2 > most)   // full: a new note is dropped, never an end
        return;
    Event e { std::max (0, sample), (juce::uint8) channel, (juce::uint8) note, (juce::uint8) from, true, juce::jlimit (0.01f, 1.0f, velocity) };
    e.timed = length > 0;
    add (e);
    if (e.timed)
    {
        e.at += length;
        e.on = false;
        add (e);
    }
    else
    {
        ++madeBy[(size_t) from][(size_t) note];
        ++owed;
    }
}

void MidiEffectPlugin::stop (int sample, int channel, int from)
{
    auto& made = madeBy[(size_t) from];
    if (std::all_of (made.begin(), made.end(), [] (auto n) { return n == 0; }))
        return passEnd (sample, channel, from);
    for (int note = 0; note < 128; ++note)
        for (; made[(size_t) note] > 0; --made[(size_t) note])
        {
            // Let go before a strummed or late note has sounded: it still plays, briefly.
            int start = sample;
            for (size_t i = 0; i < count; ++i)
                if (waiting[i].on && ! waiting[i].timed && waiting[i].from == from && waiting[i].note == note)
                    start = std::max (start, waiting[i].at + (int) (rate * 0.03));
            add ({ start, (juce::uint8) channel, (juce::uint8) note, (juce::uint8) from });
            --owed;
        }
}

void MidiEffectPlugin::passEnd (int sample, int channel, int note)
{
    if (sounding[(size_t) note] == 0)
        out.addMidiMessage (juce::MidiMessage::noteOff (channel, note), sample / rate, {});
}

void MidiEffectPlugin::flush (int samples)
{
    // In time order, ends before starts on the same sample, so a repeated note is struck again. Few events: a scan
    // for the earliest beats keeping them sorted.
    for (;;)
    {
        size_t best = count;
        for (size_t i = 0; i < count; ++i)
            if (waiting[i].at < samples && (best == count || std::pair (waiting[i].at, waiting[i].on) < std::pair (waiting[best].at, waiting[best].on)))
                best = i;
        if (best == count)
            break;
        const auto e = waiting[best];
        for (size_t i = best + 1; i < count; ++i)   // keeps the order they were added in
            waiting[i - 1] = waiting[i];
        --count;

        auto& playingNow = sounding[e.note];
        if (e.on)
        {
            ++playingNow;
            out.addMidiMessage (juce::MidiMessage::noteOn (e.channel, e.note, e.velocity), e.at / rate, {});
        }
        else if (playingNow > 0 && --playingNow == 0)
        {
            out.addMidiMessage (juce::MidiMessage::noteOff (e.channel, e.note), e.at / rate, {});
        }
    }
    for (size_t i = 0; i < count; ++i)
        waiting[i].at -= samples;
}

void MidiEffectPlugin::switched (bool on)
{
    StockPlugin::switched (on);
    // The notes it was holding will never be let go, so the instruments after it start over.
    if (auto* track = getOwnerTrack(); track != nullptr && ! on)
        for (auto* plugin : track->pluginList)
            if (auto* stock = dynamic_cast<StockPlugin*> (plugin); stock != nullptr && stock->isSynth())
                stock->startOver();
}

void MidiEffectPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    if (fc.bufferForMidiMessages == nullptr)
        return;

    begin();
    position->set (fc.editTime.getStart());
    bpm = position->getTempo();
    beat = position->getBeats().inBeats();
    playing = fc.isPlaying;

    auto& midi = *fc.bufferForMidiMessages;
    out.clear();
    if (midi.isAllNotesOff)
        silence();   // the playhead jumped (a loop came round): keys still held go on; clips end their own notes
    for (const auto& m : midi)
    {
        const auto at = juce::jlimit (0, std::max (0, fc.bufferNumSamples - 1), juce::roundToInt (m.getTimeStamp() * rate));
        if (m.isNoteOn())
            keyDown (at, m.getChannel(), m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff())
            keyUp (at, m.getChannel(), m.getNoteNumber());
        else
        {
            if (m.isAllNotesOff() || m.isAllSoundOff())
                reset();
            out.add (m);
        }
    }
    run (fc.bufferNumSamples);
    flush (fc.bufferNumSamples);

    const auto stopped = midi.isAllNotesOff;
    midi.clear();
    midi.isAllNotesOff = stopped;
    for (const auto& m : out)
        midi.add (m);
    midi.sortByTimestamp();
}

//==============================================================================
ArpPlugin::ArpPlugin (te::PluginCreationInfo info) : MidiEffectPlugin (info)
{
    style = addFloat ("style", "Style", steps (6), 0.0f, names ({ "Up", "Down", "Up-down", "As played", "Random", "Chord" }), "The order the held keys play in.");
    step = addFloat ("step", "Step", rhythm::range(), (float) rhythm::sixteenth, rhythm::name, "The length of one step.");
    gate = addFloat ("gate", "Gate", { 5.0f, 200.0f }, 60.0f, percent, "How much of each step the note is held for. Past 100% notes overlap.");
    octaves = addFloat ("octaves", "Octaves", { 1.0f, 4.0f, 1.0f }, 1.0f, whole, "Repeats the pattern this many octaves up.");
    swing = addFloat ("swing", "Swing", { 0.0f, 75.0f }, 0.0f, percent, "Makes every second step late.");
    accent = addFloat ("accent", "Accent", { 0.0f, 100.0f }, 0.0f, percent, "Plays steps off the beat softer.");
    chance = addFloat ("chance", "Chance", { 0.0f, 100.0f }, 100.0f, percent, "How often a step plays.");
    hold = addFloat ("hold", "Hold", toggle, 0.0f, onOff, "Keeps going after you let go, until you play something new.");
}

void ArpPlugin::keyDown (int sample, int ch, int note, float velocity)
{
    juce::ignoreUnused (sample);
    if (down == 0)   // a new phrase: Hold's old keys go
    {
        waitingForFirst = numKeys == 0;
        numKeys = 0;
        if (waitingForFirst)
            index = 0;
    }
    ++down;
    channel = ch;
    if (numKeys < (int) keys.size())
        keys[(size_t) numKeys++] = { note, velocity };
}

void ArpPlugin::keyUp (int sample, int ch, int note)
{
    down = std::max (0, down - 1);
    if (on (hold))
        return;
    for (int i = 0; i < numKeys; ++i)
        if (keys[(size_t) i].note == note)
        {
            for (int j = i + 1; j < numKeys; ++j)
                keys[(size_t) j - 1] = keys[(size_t) j];
            --numKeys;
            return;
        }
    passEnd (sample, ch, note);
}

void ArpPlugin::fire (int sample, juce::int64 number, double samplesPerStep)
{
    if (random.nextFloat() > share (chance))
        return;
    const auto length = std::max (1, (int) (samplesPerStep * share (gate)));
    const auto level = number % 4 == 0 ? 1.0f : 1.0f - 0.6f * share (accent);
    const auto which = stepOf (style), range = stepOf (octaves);

    std::array<Key, 32> order = keys;
    if (which != 3)   // by pitch, unless as played
        std::sort (order.begin(), order.begin() + numKeys, [] (auto& a, auto& b) { return a.note < b.note; });
    if (which == 5)
    {
        const auto octave = index++ % range;
        for (int i = 0; i < numKeys; ++i)
            play (sample, channel, order[(size_t) i].note + 12 * octave, order[(size_t) i].velocity * level, order[(size_t) i].note, length);
        return;
    }

    const auto total = numKeys * range;
    int at = index % total;
    if (which == 1)
        at = total - 1 - at;
    else if (which == 2 && total > 1)
    {
        at = index % (2 * total - 2);
        at = at < total ? at : 2 * total - 2 - at;
    }
    else if (which == 4)
        at = random.nextInt (total);
    ++index;
    const auto& key = order[(size_t) (at % numKeys)];
    play (sample, channel, key.note + 12 * (at / numKeys), key.velocity * level, key.note, length);
}

void ArpPlugin::run (int samples)
{
    if (down == 0 && ! on (hold))
        numKeys = 0;
    const auto beats = rhythm::at (step->getCurrentValue()).beats;
    const auto perSample = bpm / 60.0 / rate;
    const auto samplesPerStep = beats / perSample;
    if (numKeys == 0)
        return;

    if (playing)
    {
        clock = beat;
    }
    else if (waitingForFirst)
    {
        clock = 0.0;
    }

    // Steps whose start falls in this block. A phrase begun just after a step (played by hand) starts at once.
    const auto end = clock + samples * perSample;
    const auto late = share (swing) * 0.66 * beats;
    const auto startOf = [&] (juce::int64 n) { return (double) n * beats + (n & 1 ? late : 0.0); };
    auto n = (juce::int64) std::floor (clock / beats);
    if (waitingForFirst && startOf (n) < clock && clock - startOf (n) < beats * 0.35)
        fire (0, n, samplesPerStep);
    waitingForFirst = false;
    const auto half = perSample * 0.5;   // both ends to the nearest sample, so a step between two blocks plays in one
    for (; startOf (n) < end - half; ++n)
        if (startOf (n) >= clock - half)
            fire (juce::jlimit (0, samples - 1, (int) ((startOf (n) - clock) / perSample)), n, samplesPerStep);
    clock = end;
}

//==============================================================================
namespace
{
struct ChordShape { const char* name; std::array<int, 4> notes; };   // 0: no note
const ChordShape chordShapes[] {
    { "Your own", {} }, { "Octave", { 12 } }, { "Fifth", { 7, 12 } }, { "Major", { 4, 7 } }, { "Minor", { 3, 7 } }, { "Sus 2", { 2, 7 } },
    { "Sus 4", { 5, 7 } }, { "Diminished", { 3, 6 } }, { "Augmented", { 4, 8 } }, { "Major 7", { 4, 7, 11 } }, { "Minor 7", { 3, 7, 10 } },
    { "Dominant 7", { 4, 7, 10 } }, { "Major 9", { 4, 7, 11, 14 } }, { "Minor 9", { 3, 7, 10, 14 } }, { "Add 9", { 4, 7, 14 } }, { "Sixth", { 4, 7, 9 } } };
} // namespace

ChordPlugin::ChordPlugin (te::PluginCreationInfo info) : MidiEffectPlugin (info)
{
    juce::StringArray list;
    for (const auto& shape : chordShapes)
        list.add (shape.name);
    chord = addFloat ("chord", "Chord", steps (list.size()), 3.0f, names (list), "The chord each key plays. \"Your own\" uses the four notes beside it.");
    for (int i = 0; i < 4; ++i)
        added[(size_t) i] = addFloat ("note" + juce::String (i + 2), "Note " + juce::String (i + 2), { -24.0f, 24.0f, 1.0f }, i == 0 ? 7.0f : 0.0f,
                                      [] (float v) { return juce::roundToInt (v) == 0 ? juce::String ("Off") : semis (v); }, "Another note this far from the key (when Chord is \"Your own\").");
    inversion = addFloat ("inversion", "Inversion", { 0.0f, 3.0f, 1.0f }, 0.0f, whole, "Moves this many of the lowest notes up an octave.");
    strum = addFloat ("strum", "Strum", { -120.0f, 120.0f }, 0.0f, ms, "Spreads the notes out in time, low to high (below zero, high to low).");
    softer = addFloat ("softer", "Added level", { 0.0f, 100.0f }, 90.0f, percent, "How loud the added notes are against the key you play.");
}

void ChordPlugin::keyDown (int sample, int channel, int note, float velocity)
{
    std::array<int, 5> notes { note };
    size_t total = 1;
    const auto& shape = chordShapes[(size_t) juce::jlimit (0, (int) std::size (chordShapes) - 1, stepOf (chord))];
    for (size_t i = 0; i < 4; ++i)
        if (const auto up = stepOf (chord) == 0 ? stepOf (added[i]) : shape.notes[i]; up != 0)
            notes[total++] = note + up;
    std::sort (notes.begin(), notes.begin() + total);
    for (int i = 0; i < std::min (stepOf (inversion), (int) total - 1); ++i)
        notes[(size_t) i] += 12;
    std::sort (notes.begin(), notes.begin() + total);

    const auto spread = strum->getCurrentValue() * 0.001 * rate / std::max<size_t> (1, total - 1);
    for (size_t i = 0; i < total; ++i)
    {
        const auto wait = spread >= 0.0 ? spread * (double) i : -spread * (double) (total - 1 - i);
        play (sample + (int) wait, channel, notes[i], velocity * (notes[i] == note ? 1.0f : share (softer)), note);
    }
}

//==============================================================================
ScalePlugin::ScalePlugin (te::PluginCreationInfo info) : MidiEffectPlugin (info)
{
    juce::StringArray list;
    for (const auto& s : scales())
        list.add (s.name);
    root = addFloat ("root", "Key", steps (12), 0.0f, [] (float v) { return juce::MidiMessage::getMidiNoteName (juce::roundToInt (v), true, false, 4); }, "The scale's home note.");
    scale = addFloat ("scale", "Scale", steps (list.size()), 0.0f, names (list), "The notes that are allowed.");
    others = addFloat ("others", "Other notes", toggle, 0.0f, [] (float v) { return v >= 0.5f ? "Leave out" : "Move"; }, "What happens to notes outside the scale: moved to the nearest one that's in it, or left out.");
    transpose = addFloat ("transpose", "Transpose", { -24.0f, 24.0f, 1.0f }, 0.0f, semis, "Moves everything up or down, before the scale.");
}

void ScalePlugin::keyDown (int sample, int channel, int note, float velocity)
{
    const auto moved = note + stepOf (transpose);
    if (moved < 0 || moved > 127 || (on (others) && ! inScale (moved, stepOf (root), stepOf (scale))))
        return;
    play (sample, channel, fitToScale (moved, stepOf (root), stepOf (scale)), velocity, note);
}

//==============================================================================
RandomiserPlugin::RandomiserPlugin (te::PluginCreationInfo info) : MidiEffectPlugin (info)
{
    chance = addFloat ("chance", "Chance", { 0.0f, 100.0f }, 100.0f, percent, "How often a note plays at all.");
    velocity = addFloat ("velocity", "Velocity", { 0.0f, 100.0f }, 20.0f, percent, "How much louder or softer notes may come out.");
    pitchChance = addFloat ("pitchChance", "Pitch chance", { 0.0f, 100.0f }, 0.0f, percent, "How often a note moves in pitch.");
    pitchRange = addFloat ("pitchRange", "Pitch range", { 1.0f, 24.0f, 1.0f }, 12.0f, [] (float v) { return juce::String (juce::CharPointer_UTF8 ("\xc2\xb1")) + whole (v) + " st"; }, "How far it may move, up or down.");
    pitchStep = addFloat ("pitchStep", "Pitch step", { 1.0f, 12.0f, 1.0f }, 12.0f, semis, "Moves come in steps of this size: 12 keeps to octaves. Put a Scale after it to stay in key.");
    late = addFloat ("late", "Late", { 0.0f, 100.0f }, 0.0f, ms, "How late notes may be.");
}

void RandomiserPlugin::keyDown (int sample, int channel, int note, float hit)
{
    if (random.nextFloat() >= share (chance))
        return;
    auto pitch = note;
    if (random.nextFloat() < share (pitchChance))
    {
        const auto moves = stepOf (pitchRange) / std::max (1, stepOf (pitchStep));
        if (moves > 0)
            pitch += (random.nextBool() ? 1 : -1) * (1 + random.nextInt (moves)) * stepOf (pitchStep);
        if (pitch < 0 || pitch > 127)
            pitch = note;
    }
    const auto louder = (random.nextFloat() * 2.0f - 1.0f) * share (velocity) * 0.5f;
    play (sample + (int) (random.nextFloat() * late->getCurrentValue() * 0.001 * rate), channel, pitch, hit + louder, note);
}

//==============================================================================
NoteEchoPlugin::NoteEchoPlugin (te::PluginCreationInfo info) : MidiEffectPlugin (info)
{
    repeats = addFloat ("repeats", "Repeats", { 1.0f, 12.0f, 1.0f }, 3.0f, whole, "How many times each note comes back.");
    sync = addFloat ("sync", "Timing", toggle, 1.0f, [] (float v) { return v >= 0.5f ? "Song" : "Free"; }, "Song: repeats follow the tempo, set by Note. Free: they're set by Time.");
    note = addFloat ("note", "Note", rhythm::range(), (float) rhythm::eighth, rhythm::name, "The time between repeats as a note length (when Timing is Song).");
    time = addFloat ("time", "Time", { 10.0f, 2000.0f }, 250.0f, ms, "The time between repeats (when Timing is Free).");
    fade = addFloat ("fade", "Fade", { 0.0f, 100.0f }, 30.0f, percent, "How much softer each repeat is than the last.");
    pitch = addFloat ("pitch", "Pitch", { -24.0f, 24.0f, 1.0f }, 0.0f, semis, "Moves each repeat this far from the last.");
    gate = addFloat ("gate", "Gate", { 5.0f, 100.0f }, 50.0f, percent, "How much of the gap each repeat is held for.");
    either (sync, note, time);
}

void NoteEchoPlugin::keyDown (int sample, int channel, int key, float velocity)
{
    play (sample, channel, key, velocity, key);
    const auto gap = (on (sync) ? rhythm::at (note->getCurrentValue()).beats * 60.0 / bpm : time->getCurrentValue() / 1000.0) * rate;
    auto level = velocity;
    for (int i = 1; i <= stepOf (repeats); ++i)
        play (sample + (int) (gap * i), channel, key + i * stepOf (pitch), level *= 1.0f - share (fade), key, std::max (1, (int) (gap * share (gate))));
}

//==============================================================================
const std::vector<MidiEffectKind>& midiEffectKinds()
{
    static const std::vector<MidiEffectKind> all {
        { ArpPlugin::xmlTypeName, ArpPlugin::getPluginName() }, { ChordPlugin::xmlTypeName, ChordPlugin::getPluginName() },
        { ScalePlugin::xmlTypeName, ScalePlugin::getPluginName() }, { RandomiserPlugin::xmlTypeName, RandomiserPlugin::getPluginName() },
        { NoteEchoPlugin::xmlTypeName, NoteEchoPlugin::getPluginName() } };
    return all;
}

void registerMidiEffects (te::PluginManager& plugins)
{
    plugins.createBuiltInType<ArpPlugin>();
    plugins.createBuiltInType<ChordPlugin>();
    plugins.createBuiltInType<ScalePlugin>();
    plugins.createBuiltInType<RandomiserPlugin>();
    plugins.createBuiltInType<NoteEchoPlugin>();
}

bool isMidiEffect (te::Plugin& plugin) { return dynamic_cast<MidiEffectPlugin*> (&plugin) != nullptr; }
} // namespace wwd
