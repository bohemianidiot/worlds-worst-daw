#include "NoteLayers.h"
#include "NoteLines.h"
#include "Session.h"
#include <locale>
#include <sstream>

namespace wwd
{
const GridList quantizeGrids { "bar", "1/2", "1/4", "1/4t", "1/8", "1/8t", "1/16", "1/16t", "1/32", "1/32t", "1/64" };
const GridList accentGrids { "1 per beat", "1/8", "1/16" };

namespace
{
// On the clip: a child holding the layers (nothing in it is called "id": Tracktion gives those new values in a copied clip). On each note in one: which, what it was under them, what they last made it, and its roll's key.
const juce::Identifier layersID ("WWDLAYERS"), layerID ("LAYER"), idID ("number"), kindID ("kind"), valuesID ("values"), seedID ("seed"), gridStepID ("gridStep"),
    offID ("off"), grooveNameID ("groove"), grooveAmountID ("grooveAmount"), grooveVelocityID ("grooveVelocity"), grooveRandomID ("grooveRandom"), grooveBaseID ("grooveBase");
const juce::Identifier noteLayersID ("wwdLayerIds"), wasID ("wwdWas"), nowID ("wwdNow"), keyID ("wwdKey");

constexpr double same = 1.0e-9;               // beats: what saving and opening a song may round off
constexpr double shortestNote = 1.0 / 64.0;   // beats, a 1/256

juce::UndoManager* undoOf (te::MidiClip& clip) { return &clip.edit.getUndoManager(); }

/** Numbers as text that reads back exactly, in any locale. */
juce::String exactly (std::initializer_list<double> numbers)
{
    std::ostringstream s;
    s.imbue (std::locale::classic());
    s.precision (17);
    for (const auto n : numbers)
        s << (s.tellp() > 0 ? " " : "") << n;
    return s.str();
}

juce::String valuesText (const LayerValues& values)
{
    juce::StringArray parts;
    for (const auto& [name, v] : values)
        parts.add (name + "=" + exactly ({ v }));
    return parts.joinIntoString (" ");
}

LayerValues valuesFrom (const juce::String& text)
{
    LayerValues values;
    for (const auto& part : juce::StringArray::fromTokens (text, " ", ""))
        if (part.containsChar ('='))
            values[part.upToFirstOccurrenceOf ("=", false, false)] = part.fromFirstOccurrenceOf ("=", false, false).getDoubleValue();
    return values;
}

/** The parts of a note the layers work on: its start, length, pitch and velocity. */
juce::String recordOf (const Note& n) { return exactly ({ n.start, n.length, (double) n.pitch, (double) n.velocity }); }

bool readRecord (const juce::var& saved, Note& n)
{
    std::istringstream s (saved.toString().toStdString());
    s.imbue (std::locale::classic());
    return ! (s >> n.start >> n.length >> n.pitch >> n.velocity).fail();
}

/** A clip's layers and the notes in them, read once, changed, and written back. */
class Work
{
public:
    explicit Work (te::MidiClip& c) : clip (c), undo (undoOf (c)), layers (layersOf (c))
    {
        for (auto* note : clip.getSequence().getNotes())
            if (note->state.hasProperty (noteLayersID))
                hold (*note);
    }

    struct Held
    {
        te::MidiNote* note;
        std::vector<int> ids;
        Note was;
        int key;

        bool in (int layer) const { return std::find (ids.begin(), ids.end(), layer) != ids.end(); }
    };

    te::MidiClip& clip;
    juce::UndoManager* undo;
    std::vector<NoteLayer> layers;
    std::vector<Held> held;

    NoteLayer* find (int id)
    {
        const auto it = std::find_if (layers.begin(), layers.end(), [id] (auto& l) { return l.id == id; });
        return it != layers.end() ? &*it : nullptr;
    }

    void put (const std::set<NoteId>& notes, int layer)
    {
        for (auto* note : clip.getSequence().getNotes())
            if (notes.contains (idOf (*note)))
            {
                const auto it = std::find_if (held.begin(), held.end(), [note] (auto& h) { return h.note == note; });
                (it != held.end() ? *it : hold (*note)).ids.push_back (layer);
            }
    }

    /** What the notes become through those of the layers that are on and in `some` (none: all of them), as sources move their
        amounts when `driven` is there. */
    std::vector<Note> run (const std::set<int>* some = nullptr, DriveReader* driven = nullptr) const
    {
        std::vector<Note> out;
        for (const auto& h : held)
            out.push_back (h.was);
        const auto settings = notesSettingsOf (clip.edit);
        for (const auto& layer : layers)
        {
            if (! layer.on || (some != nullptr && ! some->contains (layer.id)))
                continue;
            std::vector<Note> its;
            std::vector<int> keys;
            for (size_t i = 0; i < held.size(); ++i)
                if (held[i].in (layer.id))
                {
                    its.push_back (out[i]);
                    keys.push_back (held[i].key);
                }
            std::vector<LayerValues> moved;
            if (driven != nullptr && ! layer.drives.empty())
            {
                moved.resize (its.size());
                driven->read (its, layer.kind, layer.drives,
                              [&layer] (const juce::String& name) { return timeOf (layer.values, name); },
                              [&moved] (size_t i, const juce::String& name, double to) { moved[i][name] = to; });
            }
            const auto made = adjusted (layer, its, { clip.edit.tempoSequence, contentOffsetBeats (clip), layer.gridStep }, { settings.scaleRoot, settings.scale }, keys, moved);
            size_t next = 0;
            for (size_t i = 0; i < held.size(); ++i)
                if (held[i].in (layer.id))
                    out[i] = made[next++];
        }
        return out;
    }

    /** A note as it can be in a clip. */
    static Note playable (Note n, const Held& h)
    {
        n.start = std::max (0.0, n.start);
        n.length = std::max (std::min (shortestNote, h.was.length), n.length);
        n.pitch = juce::jlimit (0, 127, n.pitch);
        n.velocity = juce::jlimit (1, 127, n.velocity);
        return n;
    }

    /** Writes the notes and the layers. */
    void finish()
    {
        // A layer with no notes left has nothing to do; a note no layer is on is as it was.
        const auto isEmpty = [this] (const NoteLayer& l) { return std::none_of (held.begin(), held.end(), [&l] (auto& h) { return h.in (l.id); }); };
        for (auto& l : layers)
            if (isEmpty (l))
                giveGrooveBack (l);
        std::erase_if (layers, isEmpty);
        for (auto& h : held)
            std::erase_if (h.ids, [this] (int id) { return find (id) == nullptr; });
        const auto made = run();
        for (size_t i = 0; i < held.size(); ++i)
        {
            auto& note = *held[i].note;
            const auto n = playable (made[i], held[i]);
            note.setStartAndLength (te::BeatPosition::fromBeats (n.start), te::BeatDuration::fromBeats (n.length), undo);
            note.setNoteNumber (n.pitch, undo);
            note.setVelocity (n.velocity, undo);
            if (held[i].ids.empty())
            {
                for (const auto& id : { noteLayersID, wasID, nowID, keyID })
                    note.state.removeProperty (id, undo);
                continue;
            }
            juce::StringArray ids;
            for (const auto id : held[i].ids)
                ids.add (juce::String (id));
            note.state.setProperty (noteLayersID, ids.joinIntoString (" "), undo);
            note.state.setProperty (wasID, recordOf (held[i].was), undo);
            note.state.setProperty (nowID, recordOf (noteOf (note)), undo);
            note.state.setProperty (keyID, held[i].key, undo);
        }
        writeLayers();
    }

    /** Quantize with *Groove on top* off keeps the clip's groove while it's off, and gives it back. Only when the layer itself
        changes: a groove picked after that plays. */
    void settleGroove (NoteLayer& l)
    {
        if (! takesGrooveOff (l))
            return giveGrooveBack (l);
        if (const auto g = grooveOf (clip); ! l.groove && ! g.isOff())
        {
            l.groove = g;
            setGroove (clip, {});
        }
    }
    void giveGrooveBack (NoteLayer& l)
    {
        if (! l.groove)
            return;
        const auto groove = *std::exchange (l.groove, std::nullopt);
        for (auto& other : layers)   // another still takes it off: it keeps it now
            if (other.id != l.id && ! other.groove && takesGrooveOff (other))
            {
                other.groove = groove;
                return;
            }
        if (grooveOf (clip).isOff())
            setGroove (clip, groove);
    }

private:
    static bool takesGrooveOff (const NoteLayer& l) { return l.on && l.kind == "quantize" && quantizeFrom (l.values).takesGrooveOff(); }

    Held& hold (te::MidiNote& note)
    {
        Held h { &note, {}, noteOf (note), (int) note.state.getProperty (keyID, juce::Random::getSystemRandom().nextInt (std::numeric_limits<int>::max())) };
        for (const auto& id : juce::StringArray::fromTokens (note.state[noteLayersID].toString(), " ", ""))
            h.ids.push_back (id.getIntValue());
        // Whatever moved the note since the layers wrote it moves it under them.
        auto was = h.was, last = h.was;
        if (readRecord (note.state[wasID], was) && readRecord (note.state[nowID], last))
        {
            const auto by = [] (double now, double then) { return std::abs (now - then) > same ? now - then : 0.0; };
            was.start = std::max (0.0, was.start + by (h.was.start, last.start));
            was.length = std::max (std::min (shortestNote, was.length), was.length + by (h.was.length, last.length));
            was.pitch += h.was.pitch - last.pitch;
            was.velocity += h.was.velocity - last.velocity;
            h.was = was;
        }
        held.push_back (std::move (h));
        return held.back();
    }

    void writeLayers()
    {
        if (layers.empty())
        {
            clip.state.removeChild (clip.state.getChildWithName (layersID), undo);
            return;
        }
        auto tree = clip.state.getOrCreateChildWithName (layersID, undo);
        for (int i = tree.getNumChildren(); --i >= 0;)
            if (find (tree.getChild (i)[idID]) == nullptr)
                tree.removeChild (i, undo);
        for (size_t i = 0; i < layers.size(); ++i)
        {
            const auto& l = layers[i];
            auto child = tree.getChildWithProperty (idID, l.id);
            if (! child.isValid())
            {
                child = juce::ValueTree (layerID, { { idID, l.id } });
                tree.addChild (child, (int) i, undo);
            }
            else if (tree.indexOf (child) != (int) i)
                tree.moveChild (tree.indexOf (child), (int) i, undo);
            const auto set = [&] (const juce::Identifier& id, const juce::var& value, bool present = true)
            {
                if (present)
                    child.setProperty (id, value, undo);
                else
                    child.removeProperty (id, undo);
            };
            const auto g = l.groove.value_or (GrooveSettings());
            set (kindID, l.kind);
            set (valuesID, valuesText (l.values));
            set (seedID, juce::String (l.seed));
            set (gridStepID, l.gridStep);
            set (offID, true, ! l.on);
            set (grooveNameID, g.name, l.groove.has_value());
            set (grooveAmountID, g.amount, l.groove.has_value());
            set (grooveVelocityID, g.velocity, l.groove.has_value());
            set (grooveRandomID, g.random.toString(), l.groove.has_value());
            set (grooveBaseID, g.base, l.groove.has_value());
            writeDrives (child, l.drives, undo);
        }
    }
};
} // namespace

//==============================================================================
std::vector<NoteLayer> layersOf (const te::MidiClip& clip)
{
    std::vector<NoteLayer> layers;
    for (const auto& child : clip.state.getChildWithName (layersID))
    {
        NoteLayer l;
        l.id = child[idID];
        l.kind = child[kindID].toString();
        l.values = valuesFrom (child[valuesID].toString());
        l.seed = child[seedID].toString().getLargeIntValue();
        l.gridStep = child.getProperty (gridStepID, 0.25);
        l.on = ! (bool) child[offID];
        if (child.hasProperty (grooveNameID))
            l.groove = GrooveSettings { child[grooveNameID].toString(), child[grooveAmountID], child[grooveVelocityID],
                                        TimeValue::fromString (child[grooveRandomID].toString()).value_or (TimeValue { 0.0 }), child[grooveBaseID] };
        l.drives = drivesIn (child);
        layers.push_back (std::move (l));
    }
    return layers;
}

std::set<NoteId> notesIn (te::MidiClip& clip, int layer)
{
    std::set<NoteId> notes;
    for (auto* note : clip.getSequence().getNotes())
        if (juce::StringArray::fromTokens (note->state[noteLayersID].toString(), " ", "").contains (juce::String (layer)))
            notes.insert (idOf (*note));
    return notes;
}

int addLayer (te::MidiClip& clip, NoteLayer layer, const std::set<NoteId>& notes)
{
    Work work (clip);
    layer.id = 1;
    for (const auto& l : work.layers)
        layer.id = std::max (layer.id, l.id + 1);
    work.settleGroove (layer);
    work.layers.push_back (layer);
    work.put (notes, layer.id);
    work.finish();
    return layer.id;
}

void changeLayer (te::MidiClip& clip, const NoteLayer& to)
{
    Work work (clip);
    if (auto* l = work.find (to.id))
    {
        *l = to;
        work.settleGroove (*l);
        work.finish();
    }
}

void removeLayer (te::MidiClip& clip, int layer)
{
    Work work (clip);
    if (auto* l = work.find (layer))
    {
        work.giveGrooveBack (*l);
        std::erase_if (work.layers, [layer] (auto& other) { return other.id == layer; });
        work.finish();
    }
}

void moveLayer (te::MidiClip& clip, int layer, int before)
{
    Work work (clip);
    const auto* l = work.find (layer);
    if (l == nullptr || layer == before)
        return;
    const auto moving = *l;
    std::erase_if (work.layers, [layer] (auto& other) { return other.id == layer; });
    work.layers.insert (std::find_if (work.layers.begin(), work.layers.end(), [before] (auto& other) { return other.id == before; }), moving);
    work.finish();
}

void setLayerNotes (te::MidiClip& clip, int layer, const std::set<NoteId>& notes)
{
    Work work (clip);
    if (work.find (layer) == nullptr || notes.empty())
        return;
    for (auto& h : work.held)
        std::erase (h.ids, layer);
    work.put (notes, layer);
    work.finish();
}

std::set<int> standsOn (te::MidiClip& clip, int layer)
{
    const auto layers = layersOf (clip);
    std::set<int> out;
    std::set<NoteId> notes;
    for (auto l = layers.rbegin(); l != layers.rend(); ++l)
    {
        const auto its = notesIn (clip, l->id);
        if (l->id == layer || std::any_of (its.begin(), its.end(), [&notes] (NoteId n) { return notes.contains (n); }))
        {
            out.insert (l->id);
            notes.insert (its.begin(), its.end());
        }
    }
    return out;
}

/** A source can move a note over an end of the loop, where it sounds on the loop's other side: written down, it goes there.
    `held`: as the clip has it, undriven. */
static Note roundLoop (te::MidiClip& clip, Note n, const Note& held)
{
    if (! clip.isLooping())
        return n;
    const auto from = clip.getLoopStartBeats().inBeats(), length = clip.getLoopLengthBeats().inBeats();
    const auto isIn = [&] (double beat) { return beat >= from - 1.0e-6 && beat < from + length - 1.0e-6; };
    const auto at = std::max (0.0, n.start);
    if (length > 0.0 && isIn (held.start) && ! isIn (at))
        n.start = at - std::floor ((at - from) / length + 1.0e-6) * length;
    return n;
}

void makePermanent (te::MidiClip& clip, int layer, int pass)
{
    const auto going = standsOn (clip, layer);
    Work work (clip);
    DriveReader driven (clip, pass);
    const auto made = work.run (&going, &driven);
    for (size_t i = 0; i < made.size(); ++i)
        work.held[i].was = roundLoop (clip, made[i], noteOf (*work.held[i].note));
    std::erase_if (work.layers, [&going] (auto& l) { return going.contains (l.id); });   // a groove one took off stays off
    work.finish();
}

void makeAllPermanent (te::MidiClip& clip, int pass)
{
    if (! clip.state.getChildWithName (layersID).isValid())
        return;
    DriveReader reader (clip, pass);
    for (const auto& [note, moved] : drivenNotes (clip, reader))
    {
        const auto n = roundLoop (clip, moved, noteOf (*note));
        auto& held = const_cast<te::MidiNote&> (*note);
        held.setStartAndLength (te::BeatPosition::fromBeats (n.start), te::BeatDuration::fromBeats (n.length), undoOf (clip));
        held.setNoteNumber (n.pitch, undoOf (clip));
        held.setVelocity (n.velocity, undoOf (clip));
    }
    for (auto* note : clip.getSequence().getNotes())
        for (const auto& id : { noteLayersID, wasID, nowID, keyID })
            note->state.removeProperty (id, undoOf (clip));
    clip.state.removeChild (clip.state.getChildWithName (layersID), undoOf (clip));
}

void updateNotes (te::MidiClip& clip)
{
    if (clip.state.getChildWithName (layersID).isValid())
        Work (clip).finish();
}

void spreadContent (te::MidiClip& clip, double k, double later)
{
    auto* undo = undoOf (clip);
    const auto spread = [k, later] (Note n)
    {
        n.start = std::max (0.0, n.start * k + later);
        n.length *= k;
        return n;
    };
    for (auto* note : clip.getSequence().getNotes())
    {
        const auto n = spread (noteOf (*note));
        note->setStartAndLength (te::BeatPosition::fromBeats (n.start), te::BeatDuration::fromBeats (n.length), undo);
        if (! n.line.empty())
            setLine (*note, lineStretched (n.line, k), undo);
        for (const auto& id : { wasID, nowID })
            if (auto kept = n; note->state.hasProperty (id) && readRecord (note->state[id], kept))
                note->state.setProperty (id, recordOf (spread (kept)), undo);
    }
    const auto at = [k, later] (te::BeatPosition beat) { return te::BeatPosition::fromBeats (std::max (0.0, beat.inBeats() * k + later)); };
    for (auto* event : clip.getSequence().getControllerEvents())
        event->setBeatPosition (at (event->getBeatPosition()), undo);
    for (auto* event : clip.getSequence().getSysexEvents())
        event->setBeatPosition (at (event->getBeatPosition()), undo);
}

juce::String layerRecordOf (const te::MidiNote& note)
{
    return note.state.hasProperty (noteLayersID) ? note.state[keyID].toString() + "|" + note.state[wasID].toString() + "|" + note.state[nowID].toString() : juce::String();
}

std::map<const te::MidiNote*, Note> drivenNotes (te::MidiClip& clip, DriveReader& reader)
{
    std::map<const te::MidiNote*, Note> out;
    const Work work (clip);
    if (std::none_of (work.layers.begin(), work.layers.end(), [] (auto& l) { return l.on && ! l.drives.empty(); }))
        return out;
    const auto made = work.run (nullptr, &reader);
    for (size_t i = 0; i < made.size(); ++i)
        if (const auto n = Work::playable (made[i], work.held[i]), held = noteOf (*work.held[i].note); ! (n == held))
            out[work.held[i].note] = n;
    return out;
}

std::vector<NoteStages> stagesOf (te::MidiClip& clip, int pass, const std::vector<Note>& changed, const std::vector<Note>& added)
{
    std::vector<NoteStages> out;
    std::map<NoteId, size_t> at;
    for (auto* note : clip.getSequence().getNotes())
    {
        const auto n = noteOf (*note);
        at[n.id] = out.size();
        out.push_back ({ n, n, n });
    }
    Work work (clip);
    std::map<NoteId, Work::Held*> held;
    for (auto& h : work.held)
    {
        held[idOf (*h.note)] = &h;
        out[at[idOf (*h.note)]].written = h.was;
    }
    for (const auto& c : changed)
        if (const auto i = at.find (c.id); i != at.end())
        {
            out[i->second] = { c, c, c };
            if (const auto h = held.find (c.id); h != held.end())
                h->second->was = c;
        }

    DriveReader reader (clip, pass);
    const auto adjusted = work.run();
    const auto moved = std::any_of (work.layers.begin(), work.layers.end(), [] (auto& l) { return l.on && ! l.drives.empty(); }) ? work.run (nullptr, &reader) : adjusted;
    for (size_t i = 0; i < work.held.size(); ++i)
    {
        auto& stages = out[at[idOf (*work.held[i].note)]];
        stages.layered = true;
        stages.adjusted = Work::playable (adjusted[i], work.held[i]);
        stages.playing = Work::playable (moved[i], work.held[i]);
    }
    for (const auto& n : added)
        out.push_back ({ n, n, n });

    // As playback has it (playbackSequence): a loop's notes are counted from its start, pass after pass, and none starts before the first.
    const auto loop = loopBeats (clip);
    const auto first = loop.getStart() - pass * loop.getLength();
    const auto inLoop = [&loop] (const Note& n) { return ! loop.isEmpty() && n.start >= loop.getStart() - 1.0e-9 && n.start < loop.getEnd() - 1.0e-9; };
    for (auto& s : out)
        if (inLoop (s.adjusted))
            s.playing.start = std::max (first, s.playing.start);
    if (GroovePlay groove (clip); ! grooveOf (clip).isOff())
    {
        std::vector<Note> playing;
        for (const auto& s : out)
            playing.push_back (s.playing);
        const auto each = drivenGroove (clip, playing, reader);
        for (size_t i = 0; i < out.size(); ++i)
        {
            if (! each.empty())
                groove.setAmounts (each[i]);
            auto& n = out[i].playing;
            const auto from = inLoop (out[i].adjusted) ? first : 0.0, beat = n.start - from;
            n.velocity = groove.velocity (beat, n.pitch, n.velocity);
            if (const auto start = groove.start (beat, n.pitch); start != beat)
                n.start = start + from;
        }
    }
    return out;
}

void rewrite (te::MidiClip& clip, const std::vector<Note>& written)
{
    ClipNotes source (clip);
    auto changes = written;
    std::map<NoteId, te::MidiNote*> held;
    for (auto* note : clip.getSequence().getNotes())
        if (note->state.hasProperty (noteLayersID))
            held[idOf (*note)] = note;
    for (auto& c : changes)
        if (const auto h = held.find (c.id); h != held.end())
        {
            const auto now = noteOf (*h->second);
            h->second->state.setProperty (wasID, recordOf (c), undoOf (clip));
            h->second->state.setProperty (nowID, recordOf (now), undoOf (clip));   // nothing else has moved it
            c.start = now.start;
            c.length = now.length;
            c.pitch = now.pitch;
            c.velocity = now.velocity;
        }
    source.change (changes);
}

int passesOf (te::MidiClip& clip)
{
    const auto loop = loopBeats (clip);
    return loop.isEmpty() ? 1 : std::max (1, (int) std::ceil ((extentBeats (clip).getEnd() - loop.getStart()) / loop.getLength() - 1.0e-9));
}

bool passesDiffer (te::MidiClip& clip)
{
    if (isCell (clip) || passesOf (clip) < 2)   // a cell plays one pass over and over
        return false;
    if (hasDrives (clip) && ! keepsOwnTime (clip))
        return true;
    const GroovePlay groove (clip);
    if (! groove.isActive())
        return false;
    const auto rounds = loopBeats (clip).getLength() / groove.cycleBeats();
    return grooveOf (clip).random.amount > 0.0 || ! grooveDrivesOf (clip).empty() || std::abs (rounds - std::round (rounds)) > 1.0e-6;
}

//==============================================================================
double valueOf (const LayerValues& values, const juce::String& name, double otherwise)
{
    const auto it = values.find (name);
    return it != values.end() ? it->second : otherwise;
}

TimeValue timeOf (const LayerValues& values, const juce::String& name)
{
    return { valueOf (values, name), (TimeUnit) juce::jlimit (0, 3, juce::roundToInt (valueOf (values, name + ".unit"))) };
}

namespace
{
int whole (const LayerValues& v, const juce::String& name, int otherwise = 0) { return juce::roundToInt (valueOf (v, name, otherwise)); }
bool on (const LayerValues& v, const juce::String& name, bool otherwise = false) { return valueOf (v, name, otherwise ? 1.0 : 0.0) > 0.5; }
template <typename Enum>
Enum choice (const LayerValues& v, const juce::String& name, int last) { return (Enum) juce::jlimit (0, last, whole (v, name)); }

std::optional<juce::Range<int>> withinOf (const LayerValues& v)
{
    if (! on (v, "keepWithin"))
        return std::nullopt;
    return juce::Range<int>::between (whole (v, "lowest", 36), whole (v, "highest", 84));
}

Ways waysOf (const LayerValues& v, const juce::String& name)
{
    const auto less = on (v, name + ".less", true), more = on (v, name + ".more", true);
    return less == more ? Ways::both : less ? Ways::less : Ways::more;
}
} // namespace

std::optional<Grid> gridChosen (const LayerValues& values, const juce::String& name, const GridList& list)
{
    const auto i = whole (values, name);
    if (i <= 0)
        return std::nullopt;
    if (i <= (int) list.size())
        return parseGrid (list[(size_t) i - 1]);
    Grid g;
    g.value = Grid::Value::custom;
    g.custom = { choice<Grid::Division::Per> (values, name + ".division.unit", 2), valueOf (values, name + ".division", 0.8) };
    return g;
}

QuantizeOptions quantizeFrom (const LayerValues& v)
{
    QuantizeOptions o;
    o.starts = valueOf (v, "starts") / 100.0;
    o.ends = valueOf (v, "ends") / 100.0;
    o.grid = gridChosen (v, "grid", quantizeGrids);
    o.tuplet = juce::jlimit (1, 64, whole (v, "tuplet", 1));
    o.keepLengths = on (v, "keepLengths", true);
    o.swing = valueOf (v, "swing") / 100.0;
    o.catchRange = timeOf (v, "catch");
    o.leaveAlone = timeOf (v, "leave");
    o.grooveOnTop = on (v, "grooveOnTop", true);
    return o;
}

HumanizeOptions humanizeFrom (const LayerValues& v)
{
    HumanizeOptions o;
    o.timing = timeOf (v, "timing");
    o.velocity = whole (v, "velocity");
    o.length = timeOf (v, "length");
    o.timingWays = waysOf (v, "timing");
    o.velocityWays = waysOf (v, "velocity");
    o.lengthWays = waysOf (v, "length");
    o.natural = on (v, "spread");
    o.keepChords = on (v, "chords", true);
    o.leaveOnBeat = on (v, "leaveOnBeat");
    return o;
}

VelocityOptions velocityFrom (const LayerValues& v)
{
    VelocityOptions o;
    o.add = whole (v, "add");
    o.uniformity = whole (v, "uniformity");
    if (on (v, "setAll"))
        o.setAll = whole (v, "all", 100);
    o.ramp = choice<VelocityOptions::Ramp> (v, "ramp", 2);
    const auto byAmounts = o.ramp == VelocityOptions::Ramp::amounts;
    o.from = byAmounts ? whole (v, "fromBy") : whole (v, "from", 40);
    o.to = byAmounts ? whole (v, "toBy", 30) : whole (v, "to", 100);
    o.curve = choice<VelocityOptions::Curve> (v, "curve", 3);
    o.accentEvery = gridChosen (v, "accent", accentGrids);
    o.accentBy = whole (v, "accentBy", 20);
    o.lowest = whole (v, "lowest", 1);
    o.highest = whole (v, "highest", 127);
    return o;
}

LengthOptions lengthFrom (const LayerValues& v)
{
    LengthOptions o;
    if (on (v, "setAll"))
        o.setAll = timeOf (v, "all");
    o.scale = valueOf (v, "scale", 100.0) / 100.0;
    o.legato = valueOf (v, "legato") / 100.0;
    o.gap = timeOf (v, "gap");
    o.shortest = timeOf (v, "shortest");
    o.longest = timeOf (v, "longest");
    o.overlaps = choice<LengthOptions::Overlaps> (v, "overlaps", 2);
    o.endsToGrid = valueOf (v, "ends") / 100.0;
    return o;
}

TransposeOptions transposeFrom (const LayerValues& v, ScaleChoice song)
{
    TransposeOptions o;
    o.steps = whole (v, "steps");
    o.octaves = whole (v, "octaves");
    o.scaleSteps = on (v, "countIn");
    const auto which = whole (v, "scale");
    o.scale = which == 0 ? song : which == 1 ? ScaleChoice { whole (v, "root"), whole (v, "kind") } : ScaleChoice();
    o.outside = choice<TransposeOptions::Outside> (v, "outside", 3);
    o.within = withinOf (v);
    return o;
}

ReverseOptions reverseFrom (const LayerValues& v)
{
    ReverseOptions o;
    o.what = choice<ReverseOptions::What> (v, "what", 3);
    o.within = choice<ReverseOptions::Within> (v, "within", 3);
    o.each = timeOf (v, "each");
    o.keepStarts = on (v, "keepStarts", true);
    return o;
}

MirrorOptions mirrorFrom (const LayerValues& v, ScaleChoice song)
{
    MirrorOptions o;
    o.around = choice<MirrorOptions::Around> (v, "around", 4);
    o.note = whole (v, "note", 60);
    o.scaleSteps = on (v, "countIn");
    o.scale = song;
    o.velocity = on (v, "velocity");
    o.within = withinOf (v);
    return o;
}

std::vector<Note> adjusted (const NoteLayer& l, const std::vector<Note>& notes, const NotePlace& place, ScaleChoice song, const std::vector<int>& keys,
                            const std::vector<LayerValues>& moved)
{
    const auto& v = l.values;
    // An adjustment's options: one set for all the notes, or each note's own when sources move them.
    const auto each = [&] (auto from)
    {
        using Options = decltype (from (v));
        if (moved.empty())
            return Each<Options> (from (v));
        std::vector<Options> all;
        auto its = v;
        for (const auto& some : moved)
        {
            for (const auto& [name, value] : some)
                its[name] = value;
            all.push_back (from (its));
        }
        return Each<Options> (std::move (all));
    };
    if (l.kind == "quantize")   return quantized (notes, place, each (quantizeFrom));
    if (l.kind == "humanize")   return humanized (notes, place, each (humanizeFrom), l.seed, keys);
    if (l.kind == "velocity")   return withVelocities (notes, place, each (velocityFrom));
    if (l.kind == "length")     return withLengths (notes, place, each (lengthFrom));
    if (l.kind == "transpose")  return transposed (notes, each ([song] (const LayerValues& its) { return transposeFrom (its, song); }));
    if (l.kind == "reverse")    return on (v, "on") ? reversed (notes, place, reverseFrom (v)) : notes;
    if (l.kind == "mirror")     return on (v, "on") ? mirrored (notes, mirrorFrom (v, song)) : notes;
    return notes;   // a newer version's: it does nothing here
}
} // namespace wwd
