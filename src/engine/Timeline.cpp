#include "Timeline.h"
#include "TimeValue.h"
#include <array>
#include "Bounce.h"
#include "Mixer.h"
#include "SongPiece.h"
#include "Takes.h"
#include "Transport.h"

namespace wwd
{
namespace
{
const juce::Identifier mainScrollsID ("mainScrolls");
const juce::Identifier rulerRowsID ("rulerRows");   // our property on the Edit: the rows hidden, e.g. "markers tempo"
const juce::Identifier paletteColourID ("paletteColour");   // our property on a marker or section clip, as on tracks

const char* nameOf (RulerRow row)
{
    switch (row)
    {
        case RulerRow::sections: return "sections";
        case RulerRow::markers:  return "markers";
        case RulerRow::tempo:    return "tempo";
    }
    return "";
}

constexpr float step = 1.0f;   // Tracktion's curve value for a tempo that holds until the next change (no ramp)

te::BeatPosition wholeBeat (const te::Edit& edit, te::TimePosition time)
{
    return te::BeatPosition::fromBeats (std::round (edit.tempoSequence.toBeats (time).inBeats()));
}

double beatOf (const te::Edit& edit, te::TimePosition time)   { return edit.tempoSequence.toBeats (time).inBeats(); }
te::TimePosition timeOf (const te::Edit& edit, double beat)   { return edit.tempoSequence.toTime (te::BeatPosition::fromBeats (beat)); }

constexpr double near = 1.0e-6;   // beats: closer than this is the same place

/** A clip a track keeps but doesn't play (a take, or what a frozen track had), and its place in beats. Tracktion only
    knows the clips on the track, so everything here that moves those moves these too. */
struct KeptClip { juce::ValueTree state; double start, end, content; };

std::vector<KeptClip> keptClips (te::Edit& edit)
{
    std::vector<KeptClip> kept;
    const auto add = [&] (const juce::ValueTree& state)
    {
        const auto piece = takes::pieceOf (state);
        kept.push_back ({ state, beatOf (edit, piece.range.getStart()), beatOf (edit, piece.range.getEnd()), beatOf (edit, piece.range.getStart() - piece.offset) });
    };
    for (auto* track : te::getAudioTracks (edit))
    {
        for (const auto& lane : takes::lanesOf (*track))
            for (const auto& clip : lane)
                add (clip);
        for (const auto& clip : clipsUnderFreeze (*track))
            add (clip);
    }
    return kept;
}

/** Whether a clip's state is audio at its own speed: it keeps its length in seconds, where everything else keeps its beats. */
bool keepsSeconds (const juce::ValueTree& state) { return state.hasType (te::IDs::AUDIOCLIP) && ! (bool) state[te::IDs::autoTempo]; }

/** As place() below, for a clip that's only a state. */
void place (te::Edit& edit, juce::ValueTree state, const KeptClip& from, double by)
{
    auto* um = &edit.getUndoManager();
    const auto set = [&] (const juce::Identifier& id, double seconds)
    {
        if (std::abs ((double) state[id] - seconds) > 1.0e-9)
            state.setProperty (id, seconds, um);
    };
    const auto start = timeOf (edit, from.start + by);
    set (te::IDs::start, start.inSeconds());
    if (keepsSeconds (state))
        return;
    set (te::IDs::length, (timeOf (edit, from.end + by) - start).inSeconds());
    set (te::IDs::offset, (start - timeOf (edit, from.content + by)).inSeconds());
}

/** Changes the tempo, and puts the kept clips back on their beats. */
void keepingKept (te::Edit& edit, const std::function<void()>& change)
{
    const auto kept = keptClips (edit);
    change();
    applyTempoMap (edit);
    for (const auto& k : kept)
        place (edit, k.state, k, 0.0);
}

/** Runs `change` so that every clip, automation point, marker, section and the loop keep their beats. */
void keepingBars (te::Edit& edit, const std::function<void()>& change)
{
    keepingKept (edit, [&]
    {
        te::EditTimecodeRemapperSnapshot snapshot;
        snapshot.savePreChangeState (edit);
        change();
        snapshot.remapEdit (edit);
    });
}

/** The beat a change at `index` may sit on: after the one before it, before the one after it. */
te::BeatPosition between (te::BeatPosition beat, te::BeatPosition before, std::optional<te::BeatPosition> after, double gap)
{
    auto b = std::max (beat.inBeats(), before.inBeats() + gap);
    if (after.has_value())
        b = std::min (b, after->inBeats() - gap);
    return te::BeatPosition::fromBeats (b);
}
} // namespace

void applyTempoMap (te::Edit& edit)
{
    auto& tempo = edit.tempoSequence;
    tempo.toBeats (te::TimePosition());   // runs the rebuilds the tempo and signature lists have queued (toBeats does)
    tempo.updateTempoData();
}

//==============================================================================
double tempoAt (const te::Edit& edit, te::TimePosition time)
{
    return edit.tempoSequence.getBpmAt (time);
}

te::TempoSetting& tempoChangeAt (const te::Edit& edit, te::TimePosition time)
{
    return edit.tempoSequence.getTempoAt (time);
}

void setTempoAt (te::Edit& edit, te::TimePosition time, double bpm)
{
    keepingKept (edit, [&] { tempoChangeAt (edit, time).setBpm (bpm); });   // Tracktion keeps the rest on its bars here
}

te::TempoSetting& addTempoChange (te::Edit& edit, te::TimePosition time)
{
    auto& tempo = edit.tempoSequence;
    const auto beat = wholeBeat (edit, time);
    auto& current = tempo.getTempoAt (beat);
    if (current.getStartBeat() == beat)
        return current;

    current.setCurve (step);   // steps, never ramps (timeline.md decision 4), even in a song that had a ramp
    tempo.insertTempo (beat, current.getBpm(), step);   // the same tempo: nothing moves yet
    applyTempoMap (edit);
    return tempo.getTempoAt (beat);
}

void moveTempoChange (te::TempoSetting& change, te::TimePosition time)
{
    auto& edit = change.getEdit();
    auto& tempo = edit.tempoSequence;
    const auto index = tempo.indexOfTempo (&change);
    if (index <= 0)
        return;

    const auto after = index + 1 < tempo.getNumTempos() ? std::optional (tempo.getTempo (index + 1)->getStartBeat()) : std::nullopt;
    const auto beat = between (wholeBeat (edit, time), tempo.getTempo (index - 1)->getStartBeat(), after, 1.0);
    if (beat != change.getStartBeat())
        keepingBars (edit, [&] { change.setStartBeat (beat); });
}

void removeTempoChange (te::TempoSetting& change)
{
    auto& edit = change.getEdit();
    const auto index = edit.tempoSequence.indexOfTempo (&change);
    if (index <= 0)
        return;
    keepingKept (edit, [&] { edit.tempoSequence.removeTempo (index, true); });   // true: content stays on its bars
}

//==============================================================================
namespace
{
constexpr int ticksPerBeat = 960;

double barLengthAt (const te::Edit& edit, double songBeat)
{
    auto& tempo = edit.tempoSequence;
    return tempo.toBarsAndBeats (tempo.toTime (te::BeatPosition::fromBeats (std::max (0.0, songBeat)))).numerator;
}

/** "a.b.c" as three numbers, the missing ones -1; nothing when it isn't that. */
std::optional<std::array<double, 3>> threeNumbers (const juce::String& typed)
{
    const auto text = typed.trim();
    const auto parts = juce::StringArray::fromTokens (text, ".", {});
    if (text.isEmpty() || ! text.containsOnly ("0123456789.") || parts.size() > 3)
        return std::nullopt;
    std::array<double, 3> out { -1.0, -1.0, -1.0 };
    for (int i = 0; i < parts.size(); ++i)
        if (parts[i].isNotEmpty())
            out[(size_t) i] = parts[i].getDoubleValue();
    return out;
}
} // namespace

juce::String positionText (const te::Edit& edit, double songBeat)
{
    auto& tempo = edit.tempoSequence;
    // To the nearest tick first, so 4.9999 reads as the bar it is.
    const auto beat = std::round (songBeat * ticksPerBeat) / ticksPerBeat;
    const auto bb = tempo.toBarsAndBeats (tempo.toTime (te::BeatPosition::fromBeats (beat + 1.0e-7)));
    const auto ticks = juce::jlimit (0, ticksPerBeat - 1, (int) (bb.getFractionalBeats().inBeats() * ticksPerBeat + 1.0e-2));
    return juce::String (bb.bars + 1) + "." + juce::String (bb.getWholeBeats() + 1) + "." + juce::String (ticks).paddedLeft ('0', 3);
}

std::optional<double> parsePosition (const te::Edit& edit, const juce::String& typed)
{
    const auto n = threeNumbers (typed);
    if (! n || (*n)[0] < 1.0)
        return std::nullopt;
    te::tempo::BarsAndBeats bar;
    bar.bars = (int) (*n)[0] - 1;
    return edit.tempoSequence.toBeats (bar).inBeats() + std::max (0.0, (*n)[1] - 1.0) + std::max (0.0, (*n)[2]) / ticksPerBeat;
}

juce::String lengthText (const te::Edit& edit, double songBeat, double beats)
{
    const auto perBar = barLengthAt (edit, songBeat);
    const auto ticks = (juce::int64) std::llround (std::max (0.0, beats) * ticksPerBeat);
    const auto barTicks = std::max<juce::int64> (1, std::llround (perBar * ticksPerBeat));
    return juce::String (ticks / barTicks) + "." + juce::String (ticks % barTicks / ticksPerBeat) + "."
           + juce::String (ticks % barTicks % ticksPerBeat).paddedLeft ('0', 3);
}

std::optional<double> parseLength (const te::Edit& edit, double songBeat, const juce::String& typed)
{
    if (const auto note = parseNoteValue (typed))
        return note;
    const auto n = threeNumbers (typed);
    if (! n)
        return std::nullopt;
    const auto beats = std::max (0.0, (*n)[0]) * barLengthAt (edit, songBeat) + std::max (0.0, (*n)[1]) + std::max (0.0, (*n)[2]) / ticksPerBeat;
    return beats > 0.0 ? std::optional (beats) : std::nullopt;
}

te::TimeSigSetting& signatureChangeAt (const te::Edit& edit, te::TimePosition time)
{
    return edit.tempoSequence.getTimeSigAt (time);
}

void setSignatureAt (te::Edit& edit, te::TimePosition time, int numerator, int denominator)
{
    // Denominator 0 keeps the change's own bottom number (the ruler's list and the transport pass 4: decision 5). In x/4
    // nothing moves (only the bar lines); keepingBars covers the old x/8 songs, whose beat is an eighth.
    auto& change = signatureChangeAt (edit, time);
    keepingBars (edit, [&] { change.setStringTimeSig (juce::String (juce::jlimit (1, 16, numerator)) + "/" + juce::String (denominator > 0 ? denominator : change.denominator.get())); });
}

te::TimeSigSetting& addSignatureChange (te::Edit& edit, te::TimePosition time)
{
    const auto at = nearestBar (edit, time);
    te::TimeSigSetting* change = nullptr;
    keepingBars (edit, [&]
    {
        const auto before = edit.tempoSequence.getNumTimeSigs();
        change = edit.tempoSequence.insertTimeSig (at).get();   // a copy of the one in effect, made x/4 (decision 5)
        if (edit.tempoSequence.getNumTimeSigs() > before)
            change->setStringTimeSig (juce::String (change->numerator.get()) + "/4");
    });
    return *change;
}

void moveSignatureChange (te::TimeSigSetting& change, te::TimePosition time)
{
    auto& edit = change.edit;
    auto& tempo = edit.tempoSequence;
    const auto index = tempo.indexOfTimeSig (&change);
    if (index <= 0)
        return;

    // Onto a bar line of the signature before it (its own bar lines move with it), at least a bar after that change,
    // and a bar of its own before the next one.
    const auto& before = *tempo.getTimeSig (index - 1);
    const auto from = before.getStartBeat().inBeats();
    const auto perBar = (double) before.numerator.get();
    auto beat = from + std::max (1.0, std::round ((tempo.toBeats (time).inBeats() - from) / perBar)) * perBar;
    if (index + 1 < tempo.getNumTimeSigs())
        beat = std::min (beat, tempo.getTimeSig (index + 1)->getStartBeat().inBeats() - change.numerator.get());
    if (beat > from && te::BeatPosition::fromBeats (beat) != change.getStartBeat())
        keepingBars (edit, [&] { change.startBeatNumber = te::BeatPosition::fromBeats (beat); });
}

void removeSignatureChange (te::TimeSigSetting& change)
{
    auto& tempo = change.edit.tempoSequence;
    const auto index = tempo.indexOfTimeSig (&change);
    if (index > 0)   // the first is never removed
        keepingBars (change.edit, [&] { tempo.removeTimeSig (index); });
}

//==============================================================================
namespace
{
/** In the song's list: a row that's hidden, by its name, or one kept open though it's empty. */
juce::String keptName (RulerRow row) { return "+" + juce::String (nameOf (row)); }

bool isEmptyRow (te::Edit& edit, RulerRow row)
{
    switch (row)
    {
        case RulerRow::sections: return sections (edit).empty();
        case RulerRow::markers:  return markers (edit).empty();
        case RulerRow::tempo:    return edit.tempoSequence.getNumTempos() < 2 && edit.tempoSequence.getNumTimeSigs() < 2;   // the transport has the first
    }
    return false;
}
} // namespace

bool showsRow (te::Edit& edit, RulerRow row)
{
    const auto list = juce::StringArray::fromTokens (edit.state[rulerRowsID].toString(), false);
    return ! list.contains (nameOf (row)) && (list.contains (keptName (row)) || ! isEmptyRow (edit, row));
}

std::optional<RulerRow> rowOf (const te::Clip* item)
{
    if (dynamic_cast<const te::MarkerClip*> (item) != nullptr)
        return RulerRow::markers;
    if (dynamic_cast<const te::ArrangerClip*> (item) != nullptr)
        return RulerRow::sections;
    return std::nullopt;
}

void showRow (te::Edit& edit, RulerRow row, bool shown, bool evenEmpty)
{
    const auto before = edit.state[rulerRowsID];
    auto hidden = juce::StringArray::fromTokens (edit.state[rulerRowsID].toString(), false);
    hidden.removeString (nameOf (row));
    hidden.removeString (keptName (row));
    if (! shown)
        hidden.add (nameOf (row));
    else if (evenEmpty && isEmptyRow (edit, row))
        hidden.add (keptName (row));
    if (hidden.isEmpty())
        edit.state.removeProperty (rulerRowsID, nullptr);
    else
        edit.state.setProperty (rulerRowsID, hidden.joinIntoString (" "), nullptr);
    if (edit.state[rulerRowsID] != before)
        edit.markAsChanged();   // not an undo step, but saved (as the loop is)
}

bool pinsMain (const te::Edit& edit) { return ! edit.state.hasProperty (mainScrollsID); }

void setPinsMain (te::Edit& edit, bool pins)
{
    if (pins == pinsMain (edit))
        return;
    if (pins)
        edit.state.removeProperty (mainScrollsID, nullptr);
    else
        edit.state.setProperty (mainScrollsID, true, nullptr);
    edit.markAsChanged();
}

//==============================================================================
te::MarkerClip* addMarker (te::Edit& edit, te::TimePosition time)
{
    for (auto* marker : markers (edit))
        if (std::abs ((marker->getPosition().getStart() - time).inSeconds()) < 1.0e-6)
            return nullptr;
    auto& manager = edit.getMarkerManager();
    auto marker = manager.createMarker (manager.getNextUniqueID(), time, {}, te::Clip::syncBarsBeats, nullptr);
    if (marker != nullptr)
        marker->setName ({});
    return dynamic_cast<te::MarkerClip*> (marker.get());
}

std::vector<te::MarkerClip*> markers (te::Edit& edit)
{
    std::vector<te::MarkerClip*> found;
    for (auto* marker : edit.getMarkerManager().getMarkers())
        found.push_back (marker);
    return found;
}

te::MarkerClip* markerNumbered (te::Edit& edit, int number)
{
    return edit.getMarkerManager().getMarkerByID (number);
}

te::MarkerClip* nextMarker (te::Edit& edit, te::TimePosition time)
{
    return edit.getMarkerManager().getNextMarker (time);
}

te::MarkerClip* previousMarker (te::Edit& edit, te::TimePosition time)
{
    return edit.getMarkerManager().getPrevMarker (time);
}

void moveMarker (te::MarkerClip& marker, te::TimePosition time)
{
    time = te::TimePosition::fromSeconds (std::max (0.0, time.inSeconds()));
    for (auto* other : markers (marker.edit))
        if (other != &marker && std::abs ((other->getPosition().getStart() - time).inSeconds()) < 1.0e-6)
            return;
    marker.setStart (time, false, true);
}

//==============================================================================
namespace
{
/** The bar line `bars` bars after the start of the bar `time` is in. */
te::TimePosition barsAfter (const te::Edit& edit, te::TimePosition time, int bars)
{
    auto bar = edit.tempoSequence.toBarsAndBeats (time);
    bar.beats = {};
    bar.bars += bars;
    return edit.tempoSequence.toTime (bar);
}

/** Where the song has room for a section starting at `start`: up to the next section's start; none inside one. */
std::optional<te::TimePosition> roomAfter (te::Edit& edit, te::TimePosition start)
{
    std::optional<te::TimePosition> limit = te::TimePosition::fromSeconds (1.0e9);
    for (auto* section : sections (edit))
    {
        const auto range = section->getPosition().time;
        if (range.getStart() <= start && start < range.getEnd())
            return std::nullopt;
        if (range.getStart() > start)
            limit = std::min (*limit, range.getStart());
    }
    return limit;
}

te::ArrangerClip* insertSection (te::Edit& edit, te::TimeRange range, const juce::String& name)
{
    auto* track = edit.getArrangerTrack();
    if (track == nullptr || range.getLength() <= te::TimeDuration())
        return nullptr;
    return dynamic_cast<te::ArrangerClip*> (track->insertNewClip (te::TrackItem::Type::arranger, name, range, nullptr));
}

/** One stretch of the song that moves by `by` beats: [from, to). */
struct Piece { double from, to, by; };

double mapped (double beat, const std::vector<Piece>& pieces)
{
    for (const auto& p : pieces)
        if (beat >= p.from - near && beat < p.to - near)
            return beat + p.by;
    return beat;
}

juce::ValueTree copyOf (te::Edit& edit, const juce::ValueTree& clipState)
{
    auto copy = clipState.createCopy();
    te::EditItemID::remapIDs (copy, nullptr, edit);
    return copy;
}

/** Cuts the song at `beat`: clips on every track, and the ones they keep, split there, and every automation curve keeps its value just before
    and at it with a point each, so each side's shape survives being moved apart. */
void cutAt (te::Edit& edit, double beat)
{
    const auto time = timeOf (edit, beat);
    juce::Array<te::Clip*> clips;
    for (auto* track : te::getAudioTracks (edit))
        clips.addArray (track->getClips());
    splitClips (clips, time);
    for (const auto& k : keptClips (edit))
    {
        if (beat <= k.start + near || beat >= k.end - near)
            continue;
        auto* um = &edit.getUndoManager();
        auto left = k.state, right = copyOf (edit, k.state);
        const auto from = takes::pieceOf (k.state);
        left.setProperty (te::IDs::length, (time - from.range.getStart()).inSeconds(), um);
        left.removeProperty (te::IDs::fadeOut, um);
        right.setProperty (te::IDs::start, time.inSeconds(), nullptr);
        right.setProperty (te::IDs::length, (from.range.getEnd() - time).inSeconds(), nullptr);
        right.setProperty (te::IDs::offset, (from.offset + (time - from.range.getStart())).inSeconds(), nullptr);
        right.removeProperty (te::IDs::fadeIn, nullptr);
        left.getParent().addChild (right, left.getParent().indexOf (left) + 1, um);
    }

    for (auto* param : edit.getAllAutomatableParams (true))
        if (param->getCurve().getNumPoints() > 0)
            pinAt (*param, time);
}

/** A clip's place in beats: start, end and where its content starts (as Tracktion's tempo remapper keeps them). */
struct ClipBeats { te::Clip::Ptr clip; double start, end, content; };

ClipBeats beatsOf (te::Clip& clip)
{
    const auto& tempo = clip.edit.tempoSequence;
    const auto pos = clip.getPosition();
    return { &clip, tempo.toBeats (pos.getStart()).inBeats(), tempo.toBeats (pos.getEnd()).inBeats(),
             tempo.toBeats (pos.getStartOfSource()).inBeats() };
}

/** Puts a clip `by` beats from `from`: its start, end and content move by beats, so it keeps its bars under another
    tempo. Unwarped audio keeps its length and speed in seconds (decision 1), as when the tempo changes. */
void place (te::Clip& clip, const ClipBeats& from, double by)
{
    auto& edit = clip.edit;
    const auto start = timeOf (edit, from.start + by), end = timeOf (edit, from.end + by);
    auto* audio = dynamic_cast<te::AudioClipBase*> (&clip);
    if (clip.type == te::TrackItem::Type::wave && audio != nullptr && ! audio->getAutoTempo())
        clip.setStart (start, false, true);
    else
        clip.setPosition ({ { start, end }, start - timeOf (edit, from.content + by) });
}

/** Moves every clip, automation point, marker and section by the pieces (cut at their edges first). Positions are
    read before anything moves, so a clip landing where another hasn't left yet changes nothing. */
void movePieces (te::Edit& edit, const std::vector<Piece>& pieces)
{
    std::vector<ClipBeats> clips;
    const auto collect = [&] (te::ClipTrack* track)
    {
        if (track != nullptr)
            for (auto* clip : track->getClips())
                clips.push_back (beatsOf (*clip));
    };
    for (auto* track : te::getAudioTracks (edit))
        collect (track);
    collect (edit.getMarkerTrack());
    collect (edit.getArrangerTrack());
    for (const auto& c : clips)
        if (const auto by = mapped (c.start, pieces) - c.start; std::abs (by) > near)
            place (*c.clip, c, by);
    for (const auto& k : keptClips (edit))
        if (const auto by = mapped (k.start, pieces) - k.start; std::abs (by) > near)
            place (edit, k.state, k, by);

    for (auto* param : edit.getAllAutomatableParams (true))
    {
        auto& curve = param->getCurve();
        if (curve.getNumPoints() == 0)
            continue;
        std::vector<te::AutomationCurve::AutomationPoint> points;
        bool moves = false;
        for (int i = 0; i < curve.getNumPoints(); ++i)
        {
            auto point = curve.getPoint (i);
            const auto beat = beatOf (edit, point.time);
            if (const auto to = mapped (beat, pieces); std::abs (to - beat) > near)
            {
                point.time = timeOf (edit, to);
                moves = true;
            }
            points.push_back (point);
        }
        if (! moves)
            continue;
        curve.clear();
        for (const auto& point : points)
            curve.addPoint (point.time, point.value, point.curve);
    }
}

/** Copies what's on every track and Main, and the section, in [from, to) beats to start at `at`. */
te::ArrangerClip* copyPiece (te::Edit& edit, te::ArrangerClip& section, double from, double to, double at)
{
    juce::Array<te::Track*> tracks { &mainTrack (edit) };
    for (auto* track : te::getAudioTracks (edit))
        tracks.add (track);
    if (tracks.size() > 1)
    {
        SongPiece piece;
        piece.copy (tracks, { timeOf (edit, from), timeOf (edit, to) });
        piece.paste (edit, *tracks[1], timeOf (edit, at), nullptr, true);
    }
    for (const auto& k : keptClips (edit))
        if (k.start >= from - near && k.start < to - near)
        {
            auto copy = copyOf (edit, k.state);
            k.state.getParent().appendChild (copy, &edit.getUndoManager());
            place (edit, copy, k, at - from);
        }

    auto copy = te::duplicateClip (section);
    if (copy == nullptr)
        return nullptr;
    place (*copy, beatsOf (section), at - from);
    return dynamic_cast<te::ArrangerClip*> (copy.get());
}
} // namespace

const juce::StringArray sectionNames { "Intro", "Verse", "Chorus", "Verse", "Chorus", "Bridge", "Chorus", "Outro" };

juce::String nextSectionName (te::Edit& edit, bool numbered)
{
    const auto all = sections (edit);
    if (! numbered)
        return sectionNames[(int) all.size() % sectionNames.size()];
    for (int n = 1;; ++n)   // the lowest number no section has, as markers take theirs
    {
        const auto name = "Section " + juce::String (n);
        if (std::none_of (all.begin(), all.end(), [&] (auto* s) { return s->getName() == name; }))
            return name;
    }
}

int sectionColourIndex (const te::ArrangerClip& section)
{
    if (const auto own = paletteColour (section))
        return *own;
    const auto name = section.getName().trim().toLowerCase();
    // The list's names get neighbouring colours in the order a song meets them; any other name one of its own.
    const juce::StringArray known { "intro", "verse", "chorus", "bridge", "outro" };
    if (const auto index = known.indexOf (name); index >= 0)
        return index;
    return known.size() + (int) ((juce::uint32) name.hashCode() % 64u);
}

te::ArrangerClip* addSection (te::Edit& edit, te::TimePosition time, int bars, bool numbered)
{
    const auto start = barStart (edit, time);
    const auto room = roomAfter (edit, start);
    if (! room.has_value())
        return nullptr;
    return insertSection (edit, { start, std::min (barsAfter (edit, start, std::max (1, bars)), *room) }, nextSectionName (edit, numbered));
}

std::optional<te::TimeRange> sectionRange (te::Edit& edit, te::TimeRange range)
{
    const auto start = barStart (edit, range.getStart());
    auto end = barStart (edit, range.getEnd());
    if (end < range.getEnd() || end <= start)
        end = barsAfter (edit, std::max (end, start), 1);
    const auto room = roomAfter (edit, start);
    if (! room.has_value())
        return std::nullopt;
    return te::TimeRange (start, std::min (end, *room));
}

te::ArrangerClip* addSection (te::Edit& edit, te::TimeRange range, bool numbered)
{
    const auto fits = sectionRange (edit, range);
    return fits ? insertSection (edit, *fits, nextSectionName (edit, numbered)) : nullptr;
}

std::vector<te::ArrangerClip*> sections (te::Edit& edit)
{
    std::vector<te::ArrangerClip*> found;
    if (auto* track = edit.getArrangerTrack())
        for (auto* clip : track->getClips())
            if (auto* section = dynamic_cast<te::ArrangerClip*> (clip))
                found.push_back (section);
    std::sort (found.begin(), found.end(), [] (auto* a, auto* b) { return a->getPosition().getStart() < b->getPosition().getStart(); });
    return found;
}

te::ArrangerClip* sectionAt (te::Edit& edit, te::TimePosition time)
{
    for (auto* section : sections (edit))
        if (section->getPosition().time.contains (time))
            return section;
    return nullptr;
}

void resizeSection (te::ArrangerClip& section, te::TimePosition edge, bool end)
{
    auto& edit = section.edit;
    auto before = te::TimePosition(), after = te::TimePosition::fromSeconds (1.0e9);
    for (auto* other : sections (edit))
    {
        if (other == &section)
            continue;
        if (other->getPosition().getStart() < section.getPosition().getStart())
            before = std::max (before, other->getPosition().getEnd());
        else
            after = std::min (after, other->getPosition().getStart());
    }
    auto range = section.getPosition().time;
    if (end)
        range = range.withEnd (std::min (after, std::max (barsAfter (edit, range.getStart(), 1), nearestBar (edit, edge))));
    else
        range = range.withStart (std::max (before, std::min (barsAfter (edit, range.getEnd(), -1), nearestBar (edit, edge))));
    section.setPosition ({ range, te::TimeDuration() });
}

te::TimePosition sectionDropAt (te::Edit& edit, const std::vector<te::ArrangerClip*>& moving, te::TimePosition time)
{
    auto at = nearestBar (edit, time);
    for (auto* other : sections (edit))
    {
        const auto range = other->getPosition().time;
        if (std::find (moving.begin(), moving.end(), other) == moving.end() && range.getStart() < at && at < range.getEnd())   // never inside another: its nearer edge
            return at - range.getStart() <= range.getEnd() - at ? range.getStart() : range.getEnd();
    }
    return at;
}

namespace
{
/** A section's place in beats. */
struct Span { te::ArrangerClip* section; double from, to; };

/** The sections alone: each lands as far after `at` as it stood after the first one, cut at the next section that stays
    (all of them stay for a copy). Nothing happens unless every one has room. */
std::vector<te::ArrangerClip*> moveLabels (te::Edit& edit, const std::vector<Span>& moving, double at, bool copy)
{
    std::vector<te::ArrangerClip*> original;
    for (const auto& m : moving)
        original.push_back (m.section);
    std::vector<te::TimeRange> places;
    for (const auto& m : moving)
    {
        const auto from = at + m.from - moving.front().from;
        auto to = from + m.to - m.from;
        for (auto* other : sections (edit))
        {
            if (! copy && std::find (original.begin(), original.end(), other) != original.end())
                continue;
            const auto a = beatOf (edit, other->getPosition().getStart()), b = beatOf (edit, other->getPosition().getEnd());
            if (from >= a - near && from < b - near)
                return original;
            if (a > from)
                to = std::min (to, a);
        }
        places.push_back ({ timeOf (edit, from), timeOf (edit, to) });
    }
    std::vector<te::ArrangerClip*> result;
    for (size_t i = 0; i < moving.size(); ++i)
    {
        auto* section = moving[i].section;
        if (copy)
        {
            section = insertSection (edit, places[i], section->getName());
            if (section == nullptr)
                continue;
            setPaletteColour (*section, paletteColour (*moving[i].section));
        }
        else
            section->setPosition ({ places[i], te::TimeDuration() });
        result.push_back (section);
    }
    return result;
}
} // namespace

std::vector<te::ArrangerClip*> moveSections (te::Edit& edit, std::vector<te::ArrangerClip*> wanted, te::TimePosition to, bool copy, bool withMusic)
{
    if (wanted.empty())
        return wanted;
    std::sort (wanted.begin(), wanted.end(), [] (auto* x, auto* y) { return x->getPosition().getStart() < y->getPosition().getStart(); });
    std::vector<Span> moving;
    double total = 0.0;
    for (auto* section : wanted)
    {
        moving.push_back ({ section, beatOf (edit, section->getPosition().getStart()), beatOf (edit, section->getPosition().getEnd()) });
        total += moving.back().to - moving.back().from;
    }
    auto d = beatOf (edit, sectionDropAt (edit, wanted, to));
    for (const auto& m : moving)
    {
        if (copy && d > m.from + near && d < m.to - near)
            return wanted;   // into one of its own: nowhere to go
        if (! copy && d > m.from - near && d < m.to + near)
        {
            if (! withMusic)
                return wanted;   // labels have nothing to gather round: a small drag moves nothing
            d = m.from;      // inside one of them, or on its edge: the others gather where it is
            break;
        }
    }
    if (! withMusic)
        return moveLabels (edit, moving, d, copy);

    std::vector<double> cuts { d };
    for (const auto& m : moving)
        cuts.insert (cuts.end(), { m.from, m.to });

    if (! copy)
    {
        // The song in stretches between the cuts; the chosen ones are lifted out and put back at d, the rest keep their order.
        auto edges = cuts;
        edges.push_back (0.0);
        std::sort (edges.begin(), edges.end());
        edges.erase (std::unique (edges.begin(), edges.end(), [] (double x, double y) { return std::abs (x - y) < near; }), edges.end());
        std::vector<Piece> stretches;
        for (size_t i = 0; i < edges.size(); ++i)
            stretches.push_back ({ edges[i], i + 1 < edges.size() ? edges[i + 1] : 1.0e12, 0.0 });
        const auto chosen = [&] (const Piece& p)
        {
            return std::any_of (moving.begin(), moving.end(), [&] (const Span& m) { return p.from > m.from - near && p.from < m.to - near; });
        };
        std::vector<Piece> order;
        for (const auto& p : stretches)
            if (! chosen (p) && p.from < d - near)
                order.push_back (p);
        for (const auto& p : stretches)
            if (chosen (p))
                order.push_back (p);
        for (const auto& p : stretches)
            if (! chosen (p) && p.from >= d - near)
                order.push_back (p);

        std::vector<Piece> moves;
        double at = 0.0;
        for (auto p : order)
        {
            p.by = at - p.from;
            at += p.to - p.from;
            if (std::abs (p.by) > near)
                moves.push_back (p);
        }
        if (moves.empty())
            return wanted;
        for (auto cut : cuts)
            cutAt (edit, cut);
        movePieces (edit, moves);
        return wanted;
    }

    for (auto cut : cuts)
        cutAt (edit, cut);
    movePieces (edit, { { d, 1.0e12, total } });   // make room
    std::vector<te::ArrangerClip*> copies;
    auto at = d;
    for (const auto& m : moving)
    {
        const auto length = m.to - m.from;
        const auto from = m.from >= d - near ? m.from + total : m.from;
        if (auto* made = copyPiece (edit, *m.section, from, from + length, at))
            copies.push_back (made);
        at += length;
    }
    return copies;
}

namespace
{
/** Moves the tempo and signature changes from `beat` on `by` beats, everything else staying on its beats. The song's first
    ones stay. */
void moveChanges (te::Edit& edit, double beat, double by)
{
    const auto moves = [&] (const auto& change) { return change.startBeatNumber.get().inBeats() > std::max (beat - near, near); };
    auto& tempo = edit.tempoSequence;
    bool any = false;
    for (auto* change : tempo.getTempos())
        any = any || moves (*change);
    for (auto* change : tempo.getTimeSigs())
        any = any || moves (*change);
    if (! any)
        return;
    keepingBars (edit, [&]
    {
        const auto shift = [&] (const auto& changes)
        {
            std::vector<int> later;
            for (int i = 0; i < changes.size(); ++i)
                if (moves (*changes[i]))
                    later.push_back (i);
            if (by > 0.0)   // in the order that never takes one past another
                std::reverse (later.begin(), later.end());
            for (const auto i : later)
                changes[i]->startBeatNumber = changes[i]->startBeatNumber.get() + te::BeatDuration::fromBeats (by);
        };
        shift (tempo.getTempos());
        shift (tempo.getTimeSigs());
    });
}

/** Of the changes in [from, to), only the last counts for what follows: it goes to `to`, unless one is there. */
void gatherChanges (te::Edit& edit, double from, double to)
{
    auto& tempo = edit.tempoSequence;
    const auto gather = [&] (const auto& changes, const auto& remove)
    {
        std::vector<int> inside;
        bool atEnd = false;
        for (int i = 0; i < changes.size(); ++i)
        {
            const auto beat = changes[i]->startBeatNumber.get().inBeats();
            atEnd = atEnd || std::abs (beat - to) < near;
            if (beat >= from - near && beat < to - near && beat > near)
                inside.push_back (i);
        }
        if (inside.empty())
            return;
        keepingBars (edit, [&]
        {
            if (! atEnd)
            {
                changes[inside.back()]->startBeatNumber = te::BeatPosition::fromBeats (to);
                inside.pop_back();
            }
            for (auto i = inside.rbegin(); i != inside.rend(); ++i)
                remove (*i);
        });
    };
    gather (tempo.getTempos(), [&] (int i) { tempo.removeTempo (i, false); });
    gather (tempo.getTimeSigs(), [&] (int i) { tempo.removeTimeSig (i); });
}
} // namespace

void insertTime (te::Edit& edit, te::TimeRange range)
{
    const auto at = beatOf (edit, range.getStart()), length = beatOf (edit, range.getEnd()) - at;
    if (length < near)
        return;
    cutAt (edit, at);
    std::vector<std::pair<te::ArrangerClip*, te::BeatRange>> across;   // sections the new time falls inside grow by it
    for (auto* section : sections (edit))
        if (const auto beats = edit.tempoSequence.toBeats (section->getPosition().time); beats.getStart().inBeats() < at - near && beats.getEnd().inBeats() > at + near)
            across.push_back ({ section, beats });
    movePieces (edit, { { at, 1.0e12, length } });
    for (const auto& [section, beats] : across)
        section->setPosition ({ { timeOf (edit, beats.getStart().inBeats()), timeOf (edit, beats.getEnd().inBeats() + length) }, te::TimeDuration() });
    moveChanges (edit, at, length);
}

void deleteTime (te::Edit& edit, te::TimeRange range)
{
    const auto from = beatOf (edit, range.getStart()), to = beatOf (edit, range.getEnd());
    if (to - from < near)
        return;
    cutAt (edit, from);
    cutAt (edit, to);
    const auto inside = [&] (double beat) { return beat >= from - near && beat < to - near; };
    std::vector<te::Clip::Ptr> gone;
    for (auto* track : te::getAudioTracks (edit))
        for (auto* clip : track->getClips())
            if (inside (beatOf (edit, clip->getPosition().getStart())))
                gone.emplace_back (clip);
    for (auto* marker : markers (edit))
        if (inside (beatOf (edit, marker->getPosition().getStart())))
            gone.emplace_back (marker);
    for (auto* section : sections (edit))
    {
        const auto beats = edit.tempoSequence.toBeats (section->getPosition().time);
        const auto start = beats.getStart().inBeats(), end = beats.getEnd().inBeats();
        if (end < from + near || start > to - near)
            continue;
        if (start > from - near && end < to + near)
            gone.emplace_back (section);
        else if (start > from - near)   // its end is left, from `to` on
            section->setPosition ({ { timeOf (edit, to), timeOf (edit, end) }, te::TimeDuration() });
        else
            section->setPosition ({ { timeOf (edit, start), timeOf (edit, end - (std::min (end, to) - from)) }, te::TimeDuration() });
    }
    for (auto& clip : gone)
        clip->removeFromParent();
    for (const auto& k : keptClips (edit))
        if (inside (k.start))
            k.state.getParent().removeChild (k.state, &edit.getUndoManager());
    for (auto* param : edit.getAllAutomatableParams (true))
    {
        auto& curve = param->getCurve();
        for (int i = curve.getNumPoints(); --i >= 0;)
            if (inside (beatOf (edit, curve.getPointTime (i)) + near))   // the point just before `from` stays
                curve.removePoint (i);
    }
    gatherChanges (edit, from, to);
    if (from < near)   // the song starts with what held at `to`: its first tempo and metre can't be taken out
        keepingBars (edit, [&]
        {
            auto& tempo = edit.tempoSequence;
            const auto isAtEnd = [&] (const auto& change) { return std::abs (change.startBeatNumber.get().inBeats() - to) < near; };
            for (int i = tempo.getNumTempos(); --i > 0;)
                if (auto* change = tempo.getTempo (i); isAtEnd (*change))
                {
                    tempo.getTempo (0)->set (te::BeatPosition(), change->getBpm(), change->getCurve(), false);
                    tempo.removeTempo (i, false);
                }
            for (int i = tempo.getNumTimeSigs(); --i > 0;)
                if (auto* change = tempo.getTimeSig (i); isAtEnd (*change))
                {
                    auto& first = *tempo.getTimeSig (0);
                    first.numerator = change->numerator.get();
                    first.denominator = change->denominator.get();
                    first.triplets = change->triplets.get();
                    tempo.removeTimeSig (i);
                }
        });
    movePieces (edit, { { to, 1.0e12, from - to } });
    moveChanges (edit, to, from - to);
}

te::ArrangerClip* moveSection (te::ArrangerClip& section, te::TimePosition to, bool copy)
{
    const auto made = moveSections (section.edit, { &section }, to, copy);
    return made.empty() ? nullptr : made.front();
}

te::ArrangerClip* nextSection (te::Edit& edit, te::TimePosition time)
{
    for (auto* section : sections (edit))
        if (section->getPosition().getStart() > time + te::TimeDuration::fromSeconds (1.0e-4))
            return section;
    return nullptr;
}

te::ArrangerClip* previousSection (te::Edit& edit, te::TimePosition time)
{
    te::ArrangerClip* found = nullptr;
    for (auto* section : sections (edit))
        if (section->getPosition().getStart() < time - te::TimeDuration::fromSeconds (1.0e-4))
            found = section;
    return found;
}

void loopSections (const std::vector<te::ArrangerClip*>& chosen)
{
    if (chosen.empty())
        return;
    auto range = chosen.front()->getPosition().time;
    for (auto* section : chosen)
        range = range.getUnionWith (section->getPosition().time);
    setLoop (chosen.front()->edit, range);
}

std::optional<int> paletteColour (const te::Clip& clip)
{
    if (! clip.state.hasProperty (paletteColourID))
        return std::nullopt;
    return (int) clip.state[paletteColourID];
}

void setPaletteColour (te::Clip& clip, std::optional<int> index)
{
    auto* um = &clip.edit.getUndoManager();
    if (index.has_value())
        clip.state.setProperty (paletteColourID, *index, um);
    else
        clip.state.removeProperty (paletteColourID, um);
}

//==============================================================================
te::TimePosition barStart (const te::Edit& edit, te::TimePosition time)
{
    auto bar = edit.tempoSequence.toBarsAndBeats (time);
    bar.beats = {};
    return edit.tempoSequence.toTime (bar);
}

te::TimePosition nearestBar (const te::Edit& edit, te::TimePosition time)
{
    const auto start = barStart (edit, time);
    auto bar = edit.tempoSequence.toBarsAndBeats (time);
    bar.beats = {};
    bar.bars += 1;
    const auto next = edit.tempoSequence.toTime (bar);
    return time - start <= next - time ? start : next;
}
} // namespace wwd
