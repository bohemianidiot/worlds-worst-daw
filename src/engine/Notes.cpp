#include "Notes.h"
#include "Beat.h"
#include "Grid.h"
#include "NoteLayers.h"
#include "NoteLines.h"

namespace wwd
{
NoteId idOf (const te::MidiNote& n) { return (NoteId) reinterpret_cast<std::intptr_t> (&n); }

Note noteOf (const te::MidiNote& n)
{
    return { idOf (n), n.getStartBeat().inBeats(), n.getLengthBeats().inBeats(), n.getNoteNumber(), n.getVelocity(),
             getValue (n, StepValue::release), n.isMute(), getValue (n, StepValue::chance), lineOf (n) };
}

ClipNotes::ClipNotes (te::MidiClip& c) : clip (&c) {}

te::MidiNote* ClipNotes::find (NoteId id) const
{
    for (auto* n : clip->getSequence().getNotes())
        if (idOf (*n) == id)
            return n;
    return nullptr;
}

std::vector<Note> ClipNotes::notes() const
{
    std::vector<Note> list;
    for (auto* n : clip->getSequence().getNotes())
        list.push_back (noteOf (*n));
    return list;
}

NoteId ClipNotes::add (Note note)
{
    auto* n = clip->getSequence().addNote (note.pitch, te::BeatPosition::fromBeats (note.start), te::BeatDuration::fromBeats (note.length),
                                          note.velocity, 0, &clip->edit.getUndoManager());
    if (n == nullptr)
        return 0;
    setValue (*n, StepValue::release, note.release, &clip->edit.getUndoManager());
    setValue (*n, StepValue::chance, note.chance, &clip->edit.getUndoManager());
    setLine (*n, note.line, &clip->edit.getUndoManager());
    if (note.muted)
        n->setMute (true, &clip->edit.getUndoManager());
    return idOf (*n);
}

std::vector<NoteId> ClipNotes::change (const std::vector<Note>& changes)
{
    auto* undo = &clip->edit.getUndoManager();
    std::vector<NoteId> ids;
    for (const auto& c : changes)
    {
        ids.push_back (c.id);
        if (auto* n = find (c.id))
        {
            n->setStartAndLength (te::BeatPosition::fromBeats (c.start), te::BeatDuration::fromBeats (c.length), undo);
            n->setNoteNumber (c.pitch, undo);
            n->setVelocity (c.velocity, undo);
            setValue (*n, StepValue::release, c.release, undo);
            setValue (*n, StepValue::chance, c.chance, undo);
            setLine (*n, c.line, undo);
            n->setMute (c.muted, undo);
        }
    }
    updateNotes (*clip);
    return ids;
}

void ClipNotes::remove (const std::vector<NoteId>& ids)
{
    for (auto id : ids)
        if (auto* n = find (id))
            clip->getSequence().removeNote (*n, &clip->edit.getUndoManager());
    updateNotes (*clip);
}

juce::Range<double> ClipNotes::range() const             { return extentBeats (*clip); }
juce::Range<double> ClipNotes::loop() const              { return loopBeats (*clip); }
void ClipNotes::setLoop (juce::Range<double> beats)      { setLoopBeats (*clip, beats); }
double ClipNotes::songOffset() const                     { return contentOffsetBeats (*clip); }

juce::Range<int> ClipNotes::pitches() const
{
    auto* t = track();
    if (t == nullptr || ! isBeatTrack (*t))
        return NoteSource::pitches();
    auto low = 128, high = -1;
    for (auto* row : rowsOf (*t))
        low = std::min (low, row->getRowNote()), high = std::max (high, row->getRowNote());
    for (auto* n : clip->getSequence().getNotes())
        low = std::min (low, n->getNoteNumber()), high = std::max (high, n->getNoteNumber());
    return high < 0 ? juce::Range<int> (firstRowNote, firstRowNote + 1) : juce::Range<int> (low, high + 1);
}

juce::String ClipNotes::laneName (int pitch) const
{
    auto* t = track();
    if (t == nullptr || ! isBeatTrack (*t))
        return {};
    auto* row = rowFor (*t, pitch);
    return row != nullptr ? rowName (*row) : pitchName (pitch);
}

te::AudioTrack* ClipNotes::track() const
{
    return dynamic_cast<te::AudioTrack*> (clip->getTrack());
}

void ClipNotes::audition (int pitch, int velocity)
{
    // Tracktion's guide notes: it lets go after 100 ms itself, on the track's own timer.
    if (auto* t = track())
        t->playGuideNote (pitch, te::MidiChannel (1), juce::jlimit (1, 127, velocity), true, true, true);
}

//==============================================================================
//==============================================================================
std::vector<Note> moved (const std::vector<Note>& notes, double beats, int semitones, juce::Range<int> pitches)
{
    // The group moves as one: never so far that one of them would leave the pitches or start before 0.
    for (const auto& n : notes)
    {
        beats = std::max (beats, -n.start);
        semitones = juce::jlimit (pitches.getStart() - n.pitch, pitches.getEnd() - 1 - n.pitch, semitones);
    }
    auto out = notes;
    for (auto& n : out)
    {
        n.start += beats;
        n.pitch += semitones;
    }
    return out;
}

std::vector<Note> withVelocityDelta (const std::vector<Note>& notes, int delta)
{
    auto out = notes;
    for (auto& n : out)
        n.velocity = juce::jlimit (1, 127, n.velocity + delta);
    return out;
}

//==============================================================================
namespace
{
constexpr double eps = 1.0e-9;
double endOf (const Note& n) { return n.start + n.length; }
} // namespace

std::vector<NoteId> apply (NoteSource& source, const NoteEdit& edit)
{
    if (! edit.changed.empty())   // first: they were worked out from the notes as they are now
        source.change (edit.changed);
    if (! edit.removed.empty())
        source.remove (edit.removed);
    std::vector<NoteId> ids;
    for (const auto& n : edit.added)
        ids.push_back (source.add (n));
    return ids;
}

const Note* soundingNearest (const std::vector<Note>& notes, double beat, int pitch)
{
    const Note* best = nullptr;
    for (const auto& n : notes)
        if (n.start + 1.0e-6 < beat && beat < n.start + n.length - 1.0e-6 && (best == nullptr || std::abs (n.pitch - pitch) < std::abs (best->pitch - pitch)))
            best = &n;
    return best;
}

NoteEdit split (const std::vector<Note>& notes, double beat)
{
    NoteEdit out;
    for (const auto& n : notes)
    {
        if (beat <= n.start + eps || beat >= endOf (n) - eps)
            continue;
        auto first = n, second = n;
        first.length = beat - n.start;
        second.id = 0;
        second.start = beat;
        second.length = endOf (n) - beat;
        second.line = lineFrom (n.line, beat - n.start);
        out.changed.push_back (first);
        out.added.push_back (second);
    }
    return out;
}

NoteEdit chop (const std::vector<Note>& notes, double length)
{
    NoteEdit out;
    for (const auto& n : notes)
    {
        const auto step = std::max (length, n.length / maxPieces);
        if (step <= eps || step >= n.length - eps)
            continue;
        auto first = n;
        first.length = step;
        out.changed.push_back (first);
        for (auto k = 1; k * step < n.length - eps; ++k)
        {
            auto piece = n;
            piece.id = 0;
            piece.start = n.start + k * step;
            piece.length = std::min (step, endOf (n) - piece.start);
            piece.line = lineFrom (n.line, k * step);
            out.added.push_back (piece);
        }
    }
    return out;
}

NoteEdit cropTo (const std::vector<Note>& notes, juce::Range<double> shown)
{
    NoteEdit out;
    for (const auto& n : notes)
    {
        // Only notes wholly outside go; one running into the start is cut to begin there (9.9 c2), whatever the early-notes option says.
        if (endOf (n) <= shown.getStart() + eps || n.start >= shown.getEnd() - eps)
        {
            out.removed.push_back (n.id);
            continue;
        }
        if (n.start >= shown.getStart() - eps && endOf (n) <= shown.getEnd() + eps)
            continue;
        auto cut = n;
        cut.start = std::max (n.start, shown.getStart());
        cut.length = std::min (endOf (n), shown.getEnd()) - cut.start;
        cut.line = lineFrom (n.line, cut.start - n.start);
        out.changed.push_back (cut);
    }
    return out;
}

NoteEdit glue (const std::vector<Note>& notes)
{
    auto sorted = notes;
    std::sort (sorted.begin(), sorted.end(), [] (auto& a, auto& b) { return a.pitch != b.pitch ? a.pitch < b.pitch : a.start < b.start; });
    NoteEdit out;
    for (size_t i = 0; i < sorted.size();)
    {
        auto joined = sorted[i];
        auto end = endOf (joined);
        size_t j = i + 1;
        for (; j < sorted.size() && sorted[j].pitch == joined.pitch && sorted[j].start <= end + eps; ++j)
        {
            if (! joined.line.empty() || ! sorted[j].line.empty())   // each note's line where the note was
            {
                const auto at = sorted[j].start - joined.start;
                std::erase_if (joined.line, [at] (auto& p) { return p.time >= at - eps; });
                joined.line.push_back ({ at, joined.line.empty() ? 0.0f : valueAt (sorted[j - 1].line, sorted[j].start - sorted[j - 1].start), 0.0f, false });
                if (sorted[j].line.empty() || sorted[j].line.front().time > eps)
                    joined.line.push_back ({ at, sorted[j].line.empty() ? 0.0f : sorted[j].line.front().value, 0.0f, false });
                for (const auto& p : sorted[j].line)
                    joined.line.push_back ({ at + p.time, p.value, p.curve, p.step });
            }
            end = std::max (end, endOf (sorted[j]));
            out.removed.push_back (sorted[j].id);
        }
        if (j > i + 1)
        {
            joined.length = end - joined.start;
            out.changed.push_back (joined);
        }
        i = j;
    }
    return out;
}

std::vector<Note> paint (double from, double to, double step, double length, int pitch, int velocity)
{
    std::vector<Note> out;
    if (step <= 0.0)
        return out;
    const auto len = std::min (length > 0.0 ? length : step, step);
    for (auto b = from; out.empty() || b < to - eps; b += step)
        out.push_back ({ 0, b, len, pitch, velocity });
    return out;
}

std::vector<Note> caught (const std::vector<Note>& notes, const NoteSpan& span, double early)
{
    std::vector<Note> out;
    for (const auto& n : notes)
        if (n.start >= span.start - early - eps && n.start < span.end - early - eps)
            out.push_back (n);
    return out;
}

NoteEdit deleteSelection (const std::vector<Note>& all, const std::vector<Note>& selected, const NoteSpan& span)
{
    NoteEdit out;
    for (const auto& n : selected)
        out.removed.push_back (n.id);
    if (span.wholeTime)
        for (auto n : all)
            if (std::none_of (selected.begin(), selected.end(), [&] (const Note& s) { return s.id == n.id; })
                && n.start < span.start && endOf (n) > span.start + eps)
            {
                n.length = span.start - n.start;
                out.changed.push_back (n);
            }
    return out;
}

std::vector<Note> copySpan (const std::vector<Note>& selected, const NoteSpan& span)
{
    std::vector<Note> out;
    for (auto n : selected)
    {
        n.id = 0;
        n.length = std::max (1.0 / 64.0, std::min (endOf (n), span.end) - n.start);
        n.start -= span.start;
        out.push_back (n);
    }
    return out;
}

NoteEdit duplicateSpan (const std::vector<Note>& selected, const NoteSpan& span)
{
    NoteEdit out;
    out.added = copySpan (selected, span);
    for (auto& n : out.added)
        n.start += span.end;
    return out;
}

NoteEdit stretchSpan (const std::vector<Note>& selected, const NoteSpan& from, const NoteSpan& to)
{
    NoteEdit out;
    if (from.isEmpty() || to.isEmpty())
        return out;
    const auto k = to.length() / from.length();
    for (auto n : selected)
    {
        n.start = std::max (0.0, to.start + (n.start - from.start) * k);
        n.length *= k;
        n.line = lineStretched (n.line, k);
        out.changed.push_back (n);
    }
    return out;
}

//==============================================================================
std::vector<Note> fixedLength (const std::vector<Note>& notes, double length)
{
    auto out = notes;
    for (auto& n : out)
        n.length = length;
    return out;
}

std::vector<Note> removeOverlaps (const std::vector<Note>& notes, bool anyPitch)
{
    auto out = notes;
    const auto after = anyPitch ? 1.0 / 32.0 : eps;   // a chord played a little loose stays one
    for (auto& n : out)
        for (const auto& other : notes)
            if ((anyPitch || other.pitch == n.pitch) && other.start > n.start + after && other.start < endOf (n) - eps)
                n.length = other.start - n.start;
    return out;
}

std::vector<Note> muteToggled (const std::vector<Note>& notes)
{
    const auto mute = std::any_of (notes.begin(), notes.end(), [] (auto& n) { return ! n.muted; });
    auto out = notes;
    for (auto& n : out)
        n.muted = mute;
    return out;
}

TypedChange typedChange (const juce::String& typed)
{
    auto t = typed.trim();
    if (t.startsWithChar ('+'))
        return { true, t.substring (1).trim() };
    if (t.startsWithChar ('-'))   // nothing here is negative, so a minus always means "by this much less"
        return { true, t };
    return { false, t };
}

int valueOf (const Note& n, NoteValue v)
{
    switch (v)
    {
        case NoteValue::pitch:    return n.pitch;
        case NoteValue::velocity: return n.velocity;
        case NoteValue::release:  return n.release;
        case NoteValue::chance:   return n.chance;
    }
    return 0;
}

std::optional<int> shared (const std::vector<Note>& notes, NoteValue v)
{
    if (notes.empty())
        return std::nullopt;
    const auto first = valueOf (notes.front(), v);
    for (const auto& n : notes)
        if (valueOf (n, v) != first)
            return std::nullopt;
    return first;
}

std::vector<Note> withValue (std::vector<Note> notes, NoteValue v, int amount, bool relative, juce::Range<int> pitches)
{
    if (relative && v == NoteValue::pitch)
        return moved (notes, 0.0, amount, pitches);
    for (auto& n : notes)
    {
        const auto now = valueOf (n, v);
        const auto to = relative ? now + amount : amount;
        switch (v)
        {
            case NoteValue::pitch:    n.pitch = juce::jlimit (pitches.getStart(), std::max (pitches.getStart(), pitches.getEnd() - 1), to); break;
            case NoteValue::velocity: n.velocity = juce::jlimit (1, 127, to); break;
            case NoteValue::release:  n.release = juce::jlimit (1, 127, to); break;
            case NoteValue::chance:   n.chance = juce::jlimit (0, 100, to); break;
        }
    }
    return notes;
}

std::vector<Note> withStart (std::vector<Note> notes, double beats)
{
    for (auto& n : notes)
        n.start = std::max (0.0, beats);
    return notes;
}

std::vector<Note> withLength (std::vector<Note> notes, double beats, bool relative, double least)
{
    for (auto& n : notes)
        n.length = std::max (least, relative ? n.length + beats : beats);
    return notes;
}

std::set<NoteId> samePitch (const std::vector<Note>& all, const std::set<NoteId>& selected)
{
    std::set<int> pitches;
    for (const auto& n : all)
        if (selected.contains (n.id))
            pitches.insert (n.pitch);
    std::set<NoteId> out;
    for (const auto& n : all)
        if (pitches.contains (n.pitch))
            out.insert (n.id);
    return out;
}

std::set<NoteId> inverted (const std::vector<Note>& all, const std::set<NoteId>& selected)
{
    std::set<NoteId> out;
    for (const auto& n : all)
        if (! selected.contains (n.id))
            out.insert (n.id);
    return out;
}

juce::String pitchName (int pitch)
{
    return juce::MidiMessage::getMidiNoteName (pitch, true, true, 4);   // as the Sampler's Root key
}

std::optional<int> parsePitch (const juce::String& typed)
{
    const auto t = typed.trim().toLowerCase();
    auto pitch = t.getIntValue();
    if (const auto name = juce::String ("c d ef g a b").indexOfChar (t[0]); name >= 0)
    {
        const auto rest = t.substring (1).trimCharactersAtStart ("#b");
        if (! rest.containsAnyOf ("0123456789"))
            return std::nullopt;
        pitch = 12 * (rest.getIntValue() + 1) + name + (t[1] == '#' ? 1 : t[1] == 'b' ? -1 : 0);
    }
    else if (! t.containsOnly ("0123456789") || t.isEmpty())
        return std::nullopt;
    return juce::isPositiveAndBelow (pitch, 128) ? std::optional<int> (pitch) : std::nullopt;
}

bool isBlackKey (int pitch)
{
    const auto k = ((pitch % 12) + 12) % 12;
    return k == 1 || k == 3 || k == 6 || k == 8 || k == 10;
}

//==============================================================================
const std::vector<Scale>& scales()
{
    const auto of = [] (std::initializer_list<int> steps)
    {
        std::array<bool, 12> in {};
        for (auto s : steps)
            in[(size_t) s] = true;
        return in;
    };
    static const std::vector<Scale> list {
        { "Major", of ({ 0, 2, 4, 5, 7, 9, 11 }) },          { "Minor", of ({ 0, 2, 3, 5, 7, 8, 10 }) },
        { "Harmonic minor", of ({ 0, 2, 3, 5, 7, 8, 11 }) }, { "Dorian", of ({ 0, 2, 3, 5, 7, 9, 10 }), true },
        { "Mixolydian", of ({ 0, 2, 4, 5, 7, 9, 10 }), true }, { "Major pentatonic", of ({ 0, 2, 4, 7, 9 }) },
        { "Minor pentatonic", of ({ 0, 3, 5, 7, 10 }) },     { "Blues", of ({ 0, 3, 5, 6, 7, 10 }) },
        // Added in 9.16: the other modes of the major scale, then the melodic minor and the modes of it and the harmonic minor.
        { "Phrygian", of ({ 0, 1, 3, 5, 7, 8, 10 }), true },  { "Lydian", of ({ 0, 2, 4, 6, 7, 9, 11 }), true },
        { "Aeolian", of ({ 0, 2, 3, 5, 7, 8, 10 }), true },   { "Locrian", of ({ 0, 1, 3, 5, 6, 8, 10 }), true },
        { "Melodic minor", of ({ 0, 2, 3, 5, 7, 9, 11 }) },
        { "Dorian b2", of ({ 0, 1, 3, 5, 7, 9, 10 }), true }, { "Lydian augmented", of ({ 0, 2, 4, 6, 8, 9, 11 }), true },
        { "Lydian dominant", of ({ 0, 2, 4, 6, 7, 9, 10 }), true }, { "Mixolydian b6", of ({ 0, 2, 4, 5, 7, 8, 10 }), true },
        { "Locrian natural 2", of ({ 0, 2, 3, 5, 6, 8, 10 }), true }, { "Altered", of ({ 0, 1, 3, 4, 6, 8, 10 }), true },
        { "Locrian natural 6", of ({ 0, 1, 3, 5, 6, 9, 10 }), true }, { "Ionian augmented", of ({ 0, 2, 4, 5, 8, 9, 11 }), true },
        { "Dorian #4", of ({ 0, 2, 3, 6, 7, 9, 10 }), true }, { "Phrygian dominant", of ({ 0, 1, 4, 5, 7, 8, 10 }), true },
        { "Lydian #2", of ({ 0, 3, 4, 6, 7, 9, 11 }), true }, { "Ultralocrian", of ({ 0, 1, 3, 4, 6, 8, 9 }), true },
    };
    return list;
}

bool inScale (int pitch, int root, int scale)
{
    if (! juce::isPositiveAndBelow (scale, (int) scales().size()))
        return false;
    return scales()[(size_t) scale].in[(size_t) (((pitch - root) % 12 + 12) % 12)];
}

namespace
{
const juce::Identifier quantizeAmountID ("quantizeAmount"), quantizeInputID ("quantizeInput"), scaleRootID ("scaleRoot"),
                       scaleID ("scale"), highlightScaleID ("scaleHighlight"), foldToScaleID ("scaleFold"), drawInScaleID ("scaleDraw"),
                       noteNamesID ("noteNames"), recordAmountID ("recordQuantizeAmount"), recordGridID ("recordQuantizeGrid"),
                       otherClipsFromID ("otherClipsFrom");
} // namespace

NotesSettings notesSettingsOf (const te::Edit& edit)
{
    const auto& state = edit.state;
    NotesSettings s;
    s.quantizeAmount = juce::jlimit (0.0, 1.0, (double) state.getProperty (quantizeAmountID, s.quantizeAmount));
    s.quantizeInput = state.getProperty (quantizeInputID, s.quantizeInput);
    s.scaleRoot = juce::jlimit (0, 11, (int) state.getProperty (scaleRootID, s.scaleRoot));
    const auto name = state[scaleID].toString();   // saved by name, so the list can grow
    for (size_t i = 0; i < scales().size(); ++i)
        if (name == scales()[i].name)
            s.scale = (int) i;
    s.highlightScale = state.getProperty (highlightScaleID, s.highlightScale);
    s.foldToScale = state.getProperty (foldToScaleID, s.foldToScale);
    s.drawInScale = state.getProperty (drawInScaleID, s.drawInScale);
    s.noteNames = state.getProperty (noteNamesID, s.noteNames);
    s.recordAmount = juce::jlimit (0.0, 1.0, (double) state.getProperty (recordAmountID, s.quantizeAmount));   // an older song has one amount
    s.recordGrid = parseGrid (state[recordGridID].toString());
    for (const auto& id : juce::StringArray::fromTokens (state[otherClipsFromID].toString(), " ", {}))
        if (const auto track = te::EditItemID::fromString (id); track.isValid())
            s.otherClipsFrom.push_back (track);
    return s;
}

void setNotesSettings (te::Edit& edit, const NotesSettings& s)
{
    auto& state = edit.state;
    state.setProperty (quantizeAmountID, s.quantizeAmount, nullptr);
    state.setProperty (quantizeInputID, s.quantizeInput, nullptr);
    state.setProperty (scaleRootID, s.scaleRoot, nullptr);
    state.setProperty (scaleID, juce::isPositiveAndBelow (s.scale, (int) scales().size()) ? scales()[(size_t) s.scale].name : "", nullptr);
    state.setProperty (highlightScaleID, s.highlightScale, nullptr);
    state.setProperty (foldToScaleID, s.foldToScale, nullptr);
    state.setProperty (drawInScaleID, s.drawInScale, nullptr);
    state.setProperty (noteNamesID, s.noteNames, nullptr);
    state.setProperty (recordAmountID, s.recordAmount, nullptr);
    state.setProperty (recordGridID, s.recordGrid ? gridName (*s.recordGrid).toLowerCase() : juce::String(), nullptr);
    juce::StringArray from;
    for (const auto& id : s.otherClipsFrom)
        from.add (id.toString());
    state.setProperty (otherClipsFromID, from.joinIntoString (" "), nullptr);
}

int fitToScale (int pitch, int root, int scale, int towards)
{
    if (! juce::isPositiveAndBelow (scale, (int) scales().size()))
        return pitch;
    for (int away = 0; away < 12; ++away)
        for (const auto way : { -1, 1 })
            if (const auto p = pitch + way * away; way != -towards && juce::isPositiveAndBelow (p, 128) && inScale (p, root, scale))
                return p;
    return pitch;
}

juce::String recordQuantisationType (double gridBeats)
{
    // Tracktion's types are fractions of a beat, finest first after "(none)".
    const auto types = te::QuantisationType::getAvailableQuantiseTypes (false);
    juce::String best = types[0];
    for (int i = 1; i < types.size(); ++i)
    {
        const auto fraction = types[i].upToFirstOccurrenceOf (" ", false, false);
        const auto beats = fraction.containsChar ('/')
            ? fraction.upToFirstOccurrenceOf ("/", false, false).getDoubleValue() / fraction.fromFirstOccurrenceOf ("/", false, false).getDoubleValue()
            : fraction.getDoubleValue();
        if (const auto times = gridBeats / beats; times > 0.5 && std::abs (times - std::round (times)) < 1e-6)
            best = types[i];
    }
    return best;
}

double quantizeBeats (const te::Edit& edit, te::TimePosition time)
{
    auto grid = gridOf (edit);
    if (grid.value == Grid::Value::autoZoom)
        return 0.25;
    grid.snap = true;
    return gridBeats (grid, edit.tempoSequence, time, 0.0, 0);
}

double recordQuantizeBeats (const te::Edit& edit, te::TimePosition time)
{
    const auto own = notesSettingsOf (edit).recordGrid;
    return own ? gridBeats (*own, edit.tempoSequence, time, 0.0, 0) : quantizeBeats (edit, time);
}

void applyInputQuantize (te::Edit& edit, te::TimePosition recordFrom)
{
    const auto settings = notesSettingsOf (edit);
    const auto type = settings.quantizeInput ? recordQuantisationType (recordQuantizeBeats (edit, recordFrom)) : juce::String ("(none)");
    for (auto& device : edit.engine.getDeviceManager().getMidiInDevices())
    {
        device->quantisation.setType (type);
        device->quantisation.setProportion ((float) settings.recordAmount);
        device->quantisation.setIsQuantisingNoteOffs (false);   // lengths kept, as the panel's Quantize
    }
}
} // namespace wwd
