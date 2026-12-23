#include "NoteLines.h"
#include "Beat.h"
#include "Mixer.h"
#include "Song.h"

namespace wwd
{
namespace
{
const juce::Identifier bendID ("wwdCurve"), lineID ("wwdLine"), takesLinesID ("wwdNoteLines");
constexpr double sendEvery = 1.0 / 64.0;    // beats: how often a moving bend is sent
constexpr double repeatEvery = 1.0 / 32.0;  // and one that isn't moving, so playing from the middle of a note finds it
constexpr double rangeEvery = 1.0 / 8.0;    // and the bend range

int wheelOf (float semitones)
{
    return juce::jlimit (0, 16383, 8192 + juce::roundToInt (semitones / lineRange * 8192.0f));
}
} // namespace

CurvePoints lineOf (const te::MidiNote& note)
{
    CurvePoints points;
    for (const auto& p : note.state)
        if (p.hasType (te::IDs::PITCHBEND))
            points.push_back ({ p[te::IDs::b], p[te::IDs::v], p[bendID], false });
    std::stable_sort (points.begin(), points.end(), [] (auto& a, auto& b) { return a.time < b.time; });
    return points;
}

void setLine (te::MidiNote& note, const CurvePoints& points, juce::UndoManager* um)
{
    if (points == lineOf (note))
        return;
    auto state = note.state;
    int next = 0;
    const auto nextPoint = [&]
    {
        while (next < state.getNumChildren() && ! state.getChild (next).hasType (te::IDs::PITCHBEND))
            ++next;
        return next;
    };
    for (const auto& p : points)   // the points it has are set, so a drag doesn't rebuild them
    {
        auto child = state.getChild (nextPoint());
        if (! child.isValid())
        {
            child = juce::ValueTree (te::IDs::PITCHBEND);
            state.appendChild (child, um);
        }
        child.setProperty (te::IDs::b, p.time, um);
        child.setProperty (te::IDs::v, p.value, um);
        if (p.curve != 0.0f)
            child.setProperty (bendID, p.curve, um);
        else
            child.removeProperty (bendID, um);
        ++next;
    }
    while (nextPoint() < state.getNumChildren())
        state.removeChild (next, um);

    // Tracktion rebuilds a clip's playback and its loop when a note changes, not a note's points: the note says its line did.
    juce::String text;
    for (const auto& p : points)
        text << p.time << " " << p.value << " " << p.curve << " ";
    if (text.isEmpty())
        state.removeProperty (lineID, um);
    else
        state.setProperty (lineID, juce::String::toHexString (text.hashCode64()), um);
}

CurvePoints lineFrom (const CurvePoints& line, double beats)
{
    if (line.empty() || beats <= 0.0)
        return line;
    CurvePoints out { { 0.0, valueAt (line, beats), 0.0f, false } };
    for (const auto& p : line)
        if (p.time > beats + 1.0e-9)
            out.push_back ({ p.time - beats, p.value, p.curve, p.step });
    if (std::all_of (out.begin(), out.end(), [] (auto& p) { return p.value == 0.0f; }))
        return {};
    return out;
}

CurvePoints lineStretched (CurvePoints line, double k)
{
    for (auto& p : line)
        p.time *= k;
    return line;
}

std::vector<Note> glideToNext (const std::vector<Note>& all, std::vector<Note> notes, double glide)
{
    for (auto& n : notes)
    {
        const Note* next = nullptr;
        for (const auto& other : all)
            if (other.start > n.start + 1.0e-6 && ! other.muted
                && (next == nullptr || other.start < next->start - 1.0e-6
                    || (other.start < next->start + 1.0e-6 && std::abs (other.pitch - n.pitch) < std::abs (next->pitch - n.pitch))))
                next = &other;
        if (next == nullptr || next->pitch == n.pitch)
            continue;
        const auto from = n.length - std::min (glide, n.length / 2.0);
        CurvePoints line;
        for (const auto& p : n.line)
            if (p.time < from - 1.0e-9)
                line.push_back (p);
        line.push_back ({ from, valueAt (n.line, from), 0.0f, false });
        line.push_back ({ n.length, juce::jlimit (-lineRange, lineRange, (float) (next->pitch - n.pitch)), 0.0f, false });
        n.line = std::move (line);
    }
    return notes;
}

//==============================================================================
te::MidiNote* NoteLane::find() const
{
    for (auto* n : clip->getSequence().getNotes())
        if (idOf (*n) == note)
            return n;
    return nullptr;
}

CurvePoints NoteLane::points() const
{
    auto* n = find();
    if (n == nullptr)
        return {};
    auto points = lineOf (*n);
    for (auto& p : points)
    {
        p.time += n->getStartBeat().inBeats();
        p.value = toLane (p.value);
    }
    return points;
}

int NoteLane::add (CurvePoint p) const
{
    auto* n = find();
    if (n == nullptr)
        return -1;
    auto line = lineOf (*n);
    const CurvePoint made { juce::jlimit (0.0, n->getLengthBeats().inBeats(), p.time - n->getStartBeat().inBeats()), semitones (p.value), p.curve, false };
    if (line.empty() && made.time > 0.0)
        line.push_back ({});
    const auto at = std::upper_bound (line.begin(), line.end(), made.time, [] (double t, const CurvePoint& q) { return t < q.time; });
    const auto index = (int) (at - line.begin());
    line.insert (at, made);
    setLine (*n, line, &undo());
    return index;
}

void NoteLane::remove (juce::Array<int> indices) const
{
    auto* n = find();
    if (n == nullptr)
        return;
    const auto line = lineOf (*n);
    CurvePoints left;
    for (int i = 0; i < (int) line.size(); ++i)
        if (! indices.contains (i))
            left.push_back (line[(size_t) i]);
    setLine (*n, left, &undo());
}

void NoteLane::set (int index, CurvePoint p) const
{
    auto* n = find();
    if (n == nullptr)
        return;
    auto line = lineOf (*n);
    if (! juce::isPositiveAndBelow (index, (int) line.size()))
        return;
    line[(size_t) index] = { juce::jlimit (0.0, std::max (line[(size_t) index].time, n->getLengthBeats().inBeats()), p.time - n->getStartBeat().inBeats()),
                             semitones (p.value), p.curve, false };
    setLine (*n, line, &undo());
}

juce::String NoteLane::text (float value) const
{
    const auto by = semitones (value);
    auto* n = find();
    const auto nearest = juce::roundToInt (by);
    const auto name = named && n != nullptr && std::abs (by - (float) nearest) < 0.005f && juce::isPositiveAndBelow (n->getNoteNumber() + nearest, 128)
                          ? " (" + pitchName (n->getNoteNumber() + nearest) + ")" : juce::String();
    return (by > 0.004f ? "+" : "") + (std::abs (by - (float) nearest) < 0.005f ? juce::String (nearest) : juce::String (by, 2)) + " st" + name;
}

float NoteLane::valueAt (double time) const
{
    const auto p = points();
    return p.empty() ? 0.5f : wwd::valueAt (p, time);
}

bool NoteLane::isOn() const
{
    auto* n = find();
    return n == nullptr || ! n->isMute();
}

double NoteLane::endTime() const
{
    auto* n = find();
    return n != nullptr ? n->getEndBeat().inBeats() : 0.0;
}

juce::UndoManager& NoteLane::undo() const { return clip->edit.getUndoManager(); }

//==============================================================================
bool takesNoteLines (te::Plugin& plugin)
{
    return dynamic_cast<te::ExternalPlugin*> (&plugin) == nullptr || (bool) plugin.state[takesLinesID];
}

void setTakesNoteLines (te::Plugin& plugin, bool on)
{
    auto* um = &plugin.edit.getUndoManager();
    if (on)
        plugin.state.setProperty (takesLinesID, true, um);
    else
        plugin.state.removeProperty (takesLinesID, um);
}

bool isNoteLinesProperty (const juce::Identifier& id) { return id == takesLinesID; }

NoteChannels noteChannelsOf (te::Track& track)
{
    auto found = NoteChannels::none;
    for (auto* plugin : track.pluginList)
        if (isInstrument (*plugin) && takesNoteLines (*plugin))
        {
            if (dynamic_cast<te::ExternalPlugin*> (plugin) != nullptr)
                return NoteChannels::all;
            found = NoteChannels::lined;
        }
    return found;
}

juce::MidiMessageSequence withLines (juce::MidiMessageSequence sequence, NoteChannels channels, const std::function<SoundingNote (const juce::MidiMessage&)>& noteFor)
{
    if (channels == NoteChannels::none)
        return sequence;

    sequence.updateMatchedPairs();
    std::array<double, 17> busyUntil;
    busyUntil.fill (std::numeric_limits<double>::lowest());
    std::vector<juce::MidiMessage> out;
    std::map<const juce::MidiMessageSequence::MidiEventHolder*, int> ends;   // the note-offs that move with their notes
    bool any = false;
    const auto send = [&out] (juce::MidiMessage m, double time) { out.push_back (m.withTimeStamp (time)); };
    const auto sendRange = [&] (int channel, double time)
    {
        send (juce::MidiMessage::controllerEvent (channel, 101, 0), time);
        send (juce::MidiMessage::controllerEvent (channel, 100, 0), time);
        send (juce::MidiMessage::controllerEvent (channel, 6, (int) lineRange), time);
    };
    for (auto* e : sequence)
    {
        const auto& m = e->message;
        if (const auto end = ends.find (e); end != ends.end())
        {
            auto moved = m;
            moved.setChannel (end->second);
            out.push_back (moved);
            continue;
        }
        const auto sounding = m.isNoteOn() && e->noteOffObject != nullptr ? noteFor (m) : SoundingNote();
        const auto line = sounding.note != nullptr ? lineOf (*sounding.note) : CurvePoints();
        if (sounding.note == nullptr || (line.empty() && channels == NoteChannels::lined))
        {
            out.push_back (m);
            continue;
        }

        any = true;
        const auto from = m.getTimeStamp(), to = e->noteOffObject->message.getTimeStamp();
        const auto channel = (int) (std::min_element (busyUntil.begin() + 2, busyUntil.end()) - busyUntil.begin());
        busyUntil[(size_t) channel] = to;
        ends[e->noteOffObject] = channel;
        sendRange (channel, from);
        auto last = wheelOf (valueAt (line, sounding.into));
        send (juce::MidiMessage::pitchWheel (channel, last), from);
        auto on = m;
        on.setChannel (channel);
        out.push_back (on);
        // A straight note (every note has a channel) says its centred wheel again too: playing may start in the middle of it.
        const auto repeat = juce::roundToInt ((line.empty() ? rangeEvery : repeatEvery) / sendEvery);
        const auto count = (int) std::ceil ((to - from) * sounding.beatsPerUnit / sendEvery - 1.0e-9);
        for (int i = 1; i < count; ++i)
        {
            const auto time = from + i * sendEvery / sounding.beatsPerUnit;
            const auto now = wheelOf (valueAt (line, sounding.into + i * sendEvery));
            if (i % juce::roundToInt (rangeEvery / sendEvery) == 0)
                sendRange (channel, time);
            if (now != last || i % repeat == 0)
                send (juce::MidiMessage::pitchWheel (channel, now), time);
            last = now;
        }
    }
    if (! any)
        return sequence;
    std::stable_sort (out.begin(), out.end(), [] (auto& a, auto& b) { return a.getTimeStamp() < b.getTimeStamp(); });
    juce::MidiMessageSequence made;
    for (const auto& m : out)
        made.addEvent (m);
    made.updateMatchedPairs();
    return made;
}
} // namespace wwd
