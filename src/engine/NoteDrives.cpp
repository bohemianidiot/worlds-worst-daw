#include "NoteDrives.h"
#include "Beat.h"
#include "NoteLayers.h"
#include "Session.h"

namespace wwd
{
namespace
{
const juce::Identifier grooveDrivesID ("WWDGROOVEDRIVES"), driveID ("DRIVE"), byID ("by"), ownTimeID ("wwdOwnTime");
// `source` is what Tracktion and SongParts renumber when a track is copied; `amount` is ours.
const juce::Identifier amountID ("amount");

using Unit = TimeUnit;
NoteAmount number (const char* kind, const char* name, const char* label, double min, double max, bool whole = false)
{
    return { kind, name, label, { { Unit::noteValue, min, max } }, whole };
}
} // namespace

const std::vector<NoteAmount>& noteAmounts()
{
    // Travels are DRAFT; the tabs take theirs from here (NoteAdjustmentTabs.cpp).
    static const std::vector<NoteAmount> list {
        number ("quantize", "starts", "Quantize: Starts", 0.0, 100.0),
        number ("quantize", "ends", "Quantize: Ends", 0.0, 100.0),
        number ("quantize", "swing", "Quantize: Swing", 0.0, 100.0),
        { "humanize", "timing", "Humanize: Timing", { { Unit::noteValue, 0.0, 0.5 }, { Unit::milliseconds, 0.0, 100.0 } }, false },
        number ("humanize", "velocity", "Humanize: Velocity", 0.0, 64.0, true),
        { "humanize", "length", "Humanize: Length", { { Unit::percentOfNote, 0.0, 100.0 }, { Unit::noteValue, 0.0, 0.5 }, { Unit::milliseconds, 0.0, 200.0 } }, false },
        number ("velocity", "add", "Velocity: Add", -127.0, 127.0, true),
        number ("velocity", "uniformity", "Velocity: Uniformity", -100.0, 100.0, true),
        number ("velocity", "all", "Velocity: Set all to", 1.0, 127.0, true),
        number ("velocity", "from", "Velocity: Ramp from", 1.0, 127.0, true),
        number ("velocity", "to", "Velocity: Ramp to", 1.0, 127.0, true),
        number ("velocity", "fromBy", "Velocity: Ramp from", -127.0, 127.0, true),
        number ("velocity", "toBy", "Velocity: Ramp to", -127.0, 127.0, true),
        number ("velocity", "accentBy", "Velocity: Accent by", -64.0, 64.0, true),
        number ("velocity", "lowest", "Velocity: Softest", 1.0, 127.0, true),
        number ("velocity", "highest", "Velocity: Loudest", 1.0, 127.0, true),
        number ("length", "legato", "Length: Legato", 0.0, 100.0),
        { "length", "gap", "Length: Gap or overlap", { { Unit::noteValue, -0.25, 0.25 }, { Unit::milliseconds, -100.0, 100.0 } }, false },
        number ("length", "scale", "Length: Scale", 10.0, 400.0),
        number ("length", "ends", "Length: Ends to the grid", 0.0, 100.0),
        number ("transpose", "steps", "Transpose: Move by", -48.0, 48.0, true),
        number ("transpose", "octaves", "Transpose: Octaves", -4.0, 4.0, true),
        number ("groove", "amount", "Groove: Amount", 0.0, 100.0),
        number ("groove", "velocity", "Groove: Velocity", -100.0, 100.0),
        { "groove", "random", "Groove: Random", { { Unit::noteValue, 0.0, 0.125 }, { Unit::milliseconds, 0.0, 60.0 } }, false },
    };
    return list;
}

const NoteAmount* noteAmount (const juce::String& kind, const juce::String& name)
{
    for (const auto& a : noteAmounts())
        if (a.kind == kind && a.name == name)
            return &a;
    return nullptr;
}

double driven (const NoteAmount& a, double setting, TimeUnit unit, double share)
{
    const auto its = std::find_if (a.travels.begin(), a.travels.end(), [unit] (auto& t) { return t.unit == unit; });
    const auto& travel = a.travels.size() == 1 || its == a.travels.end() ? a.travels.front() : *its;
    const auto to = juce::jlimit (std::min (travel.min, setting), std::max (travel.max, setting), setting + share * (travel.max - travel.min));
    return a.whole ? std::round (to) : to;
}

//======================================================================================================================
std::vector<NoteDrive> drivesIn (const juce::ValueTree& tree)
{
    std::vector<NoteDrive> drives;
    for (const auto& child : tree)
        if (child.hasType (driveID))
            drives.push_back ({ child[te::IDs::source].toString(), child[amountID].toString(), child[byID] });
    return drives;
}

void writeDrives (juce::ValueTree tree, const std::vector<NoteDrive>& drives, juce::UndoManager* undo)
{
    if (drivesIn (tree) == drives)
        return;
    std::vector<juce::ValueTree> old;
    for (const auto& child : tree)
        if (child.hasType (driveID))
            old.push_back (child);
    for (size_t i = 0; i < std::max (old.size(), drives.size()); ++i)
    {
        if (i >= drives.size())
        {
            tree.removeChild (old[i], undo);
            continue;
        }
        juce::ValueTree child = i < old.size() ? old[i] : juce::ValueTree (driveID);
        auto* um = i < old.size() ? undo : nullptr;
        child.setProperty (te::IDs::source, drives[i].source, um);
        child.setProperty (amountID, drives[i].amount, um);
        child.setProperty (byID, drives[i].by, um);
        if (i >= old.size())
            tree.appendChild (child, undo);
    }
}

bool isDriveTree (const juce::ValueTree& tree)  { return tree.hasType (driveID); }
bool isDrivenTree (const juce::ValueTree& tree) { return isDriveTree (tree) || tree.getChildWithName (driveID).isValid(); }

std::vector<NoteDrive> grooveDrivesOf (const te::MidiClip& clip) { return drivesIn (clip.state.getChildWithName (grooveDrivesID)); }

void setGrooveDrives (te::MidiClip& clip, const std::vector<NoteDrive>& drives)
{
    auto* undo = &clip.edit.getUndoManager();
    if (drives.empty())
        clip.state.removeChild (clip.state.getChildWithName (grooveDrivesID), undo);
    else
        writeDrives (clip.state.getOrCreateChildWithName (grooveDrivesID, undo), drives, undo);
}

bool hasDrives (const te::MidiClip& clip)
{
    if (! grooveDrivesOf (clip).empty())
        return true;
    const auto layers = layersOf (clip);
    return std::any_of (layers.begin(), layers.end(), [] (auto& l) { return ! l.drives.empty(); });
}

namespace
{
/** Every drive saved in a track: in its clips and cells, and in the clips it keeps but doesn't play (takes, what's under a
    freeze, a clip's other variations). */
void addDrives (const juce::ValueTree& state, std::vector<juce::ValueTree>& drives)
{
    if (isDriveTree (state))
        drives.push_back (state);
    for (const auto& child : state)
        addDrives (child, drives);
}

std::vector<juce::ValueTree> drivesBy (te::Edit& edit, const juce::String& source, const te::Track* unless = nullptr)
{
    std::vector<juce::ValueTree> drives;
    for (auto* track : te::getAudioTracks (edit))
        if (track != unless)
            addDrives (track->state, drives);
    std::erase_if (drives, [&source] (auto& d) { return d[te::IDs::source].toString() != source; });
    return drives;
}

/** Calls `visit` with the drives of each adjustment, and of the groove (layer 0), in every clip that can play. */
void forEachDriven (te::Edit& edit, const std::function<void (te::MidiClip&, int layer, const std::vector<NoteDrive>&)>& visit)
{
    for (auto* track : te::getAudioTracks (edit))
        for (auto* clip : midiClipsOf (*track))
        {
            for (const auto& layer : layersOf (*clip))
                visit (*clip, layer.id, layer.drives);
            visit (*clip, 0, grooveDrivesOf (*clip));
        }
}
} // namespace

std::vector<DrivenAmount> notesDrivenBy (te::Edit& edit, const juce::String& source)
{
    std::vector<DrivenAmount> found;
    forEachDriven (edit, [&] (te::MidiClip& clip, int layer, const std::vector<NoteDrive>& drives)
    {
        for (const auto& d : drives)
            if (d.source == source)
                found.push_back ({ &clip, layer, d });
    });
    return found;
}

juce::String nameOf (const DrivenAmount& driven)
{
    juce::String kind ("groove");
    if (driven.layer != 0)
        for (const auto& l : layersOf (*driven.clip))
            if (l.id == driven.layer)
                kind = l.kind;
    const auto* amount = noteAmount (kind, driven.drive.amount);
    return amount != nullptr ? juce::String (amount->label) : juce::String();
}

bool canDrive (const ModSource& source, te::MidiClip& clip)
{
    return source && source.kind() != SourceKind::follower && (source.reachesSong() || source.track() == clip.getTrack());
}

std::vector<NoteDrive> drivesOn (const te::MidiClip& clip, int layer)
{
    if (layer == 0)
        return grooveDrivesOf (clip);
    for (const auto& l : layersOf (clip))
        if (l.id == layer)
            return l.drives;
    return {};
}

void setDrive (std::vector<NoteDrive>& drives, const juce::String& source, const juce::String& amount, std::optional<float> by)
{
    const auto its = std::find_if (drives.begin(), drives.end(), [&] (auto& d) { return d.source == source && d.amount == amount; });
    if (its == drives.end())
    {
        if (by)
            drives.push_back ({ source, amount, *by });
    }
    else if (by)
        its->by = *by;
    else
        drives.erase (its);
}

void setDrive (te::MidiClip& clip, int layer, const juce::String& source, const juce::String& amount, std::optional<float> by)
{
    if (layer == 0)
    {
        auto drives = grooveDrivesOf (clip);
        setDrive (drives, source, amount, by);
        return setGrooveDrives (clip, drives);
    }
    for (auto l : layersOf (clip))
        if (l.id == layer)
        {
            setDrive (l.drives, source, amount, by);
            changeLayer (clip, l);
        }
}

void letGoOfNotes (te::Edit& edit, const juce::String& source, const te::Track* unless)
{
    auto* undo = &edit.getUndoManager();
    for (const auto& drive : drivesBy (edit, source, unless))
    {
        auto from = drive.getParent();
        from.removeChild (drive, undo);
        if (from.hasType (grooveDrivesID) && from.getNumChildren() == 0)
            from.getParent().removeChild (from, undo);
    }
}

void passNotes (te::Edit& edit, const juce::String& from, const juce::String& to)
{
    for (auto& drive : drivesBy (edit, from))
        drive.setProperty (te::IDs::source, to, &edit.getUndoManager());
}

bool drivesNotesOffTrack (te::Edit& edit, const juce::String& source, const te::Track& track) { return ! drivesBy (edit, source, &track).empty(); }

std::set<juce::String> drivingSources (const juce::ValueTree& state)
{
    std::set<juce::String> sources;
    if (isDriveTree (state))
        sources.insert (state[te::IDs::source].toString());
    for (const auto& child : state)
        sources.merge (drivingSources (child));
    return sources;
}

void dropDrives (juce::ValueTree state, const std::function<bool (const juce::String&)>& comes)
{
    for (int i = state.getNumChildren(); --i >= 0;)
        if (auto child = state.getChild (i); ! isDriveTree (child))
            dropDrives (child, comes);
        else if (comes == nullptr || ! comes (child[te::IDs::source].toString()))
            state.removeChild (i, nullptr);
}

void dropLostDrives (juce::ValueTree state, te::Edit& edit)
{
    dropDrives (state, [&edit] (const juce::String& source) { return (bool) findSource (edit, source); });
}

//======================================================================================================================
bool keepsOwnTime (te::MidiClip& clip) { return isCell (clip) || clip.state[ownTimeID]; }

bool isOwnTimeProperty (const juce::Identifier& id) { return id == ownTimeID; }

void setKeepsOwnTime (te::MidiClip& clip, bool own)
{
    if (own)
        clip.state.setProperty (ownTimeID, true, &clip.edit.getUndoManager());
    else
        clip.state.removeProperty (ownTimeID, &clip.edit.getUndoManager());
}

ClipMoments::ClipMoments (te::MidiClip& clip)
    : edit (clip.edit), own (keepsOwnTime (clip)),
      offset (! own ? contentOffsetBeats (clip) : clip.isLooping() ? -clip.getLoopStartBeats().inBeats() : 0.0),
      loop (clip.isLooping() && ! own ? clip.getLoopLengthBeats().inBeats() : 0.0)
{
}

NoteMoment ClipMoments::at (double beat, int pass, int key, int velocity) const
{
    const auto in = te::BeatPosition::fromBeats (std::max (0.0, beat + offset + pass * loop));
    return { edit.tempoSequence.toTime (in).inSeconds(), ! own, key, velocity };
}

void DriveReader::read (const std::vector<Note>& notes, const juce::String& kind, const std::vector<NoteDrive>& drives,
                        const std::function<TimeValue (const juce::String&)>& setting, const std::function<void (size_t, const juce::String&, double)>& set)
{
    std::set<juce::String> names;
    for (const auto& d : drives)
        if (noteAmount (kind, d.amount) != nullptr)
            names.insert (d.amount);
    if (names.empty())
        return;
    std::vector<size_t> order (notes.size());
    for (size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    std::stable_sort (order.begin(), order.end(), [&] (size_t a, size_t b) { return notes[a].start < notes[b].start; });
    auto together = 0.0;   // where the chord a note is in starts
    for (size_t k = 0; k < order.size(); ++k)
    {
        const auto& n = notes[order[k]];
        if (k == 0 || n.start - together > chordTogether)
            together = n.start;
        const auto at = moments.at (together, pass, n.pitch, n.velocity);
        for (const auto& name : names)
        {
            auto share = 0.0;
            for (const auto& d : drives)
                if (d.amount == name)
                    share += (double) reading.levelAt (d.source, at) * d.by;
            const auto was = setting (name);
            set (order[k], name, driven (*noteAmount (kind, name), was.amount, was.unit, share));
        }
    }
}

std::vector<GrooveSettings> drivenGroove (te::MidiClip& clip, const std::vector<Note>& notes, DriveReader& reader)
{
    const auto drives = grooveDrivesOf (clip);
    const auto groove = grooveOf (clip);
    if (drives.empty() || groove.isOff())
        return {};
    std::vector<GrooveSettings> each (notes.size(), groove);
    reader.read (notes, "groove", drives,
                 [&groove] (const juce::String& name) { return name == "random" ? groove.random : TimeValue { name == "amount" ? groove.amount : groove.velocity }; },
                 [&each] (size_t i, const juce::String& name, double to)
                 {
                     if (name == "random")       each[i].random.amount = to;
                     else if (name == "amount")  each[i].amount = (float) to;
                     else                        each[i].velocity = (float) to;
                 });
    return each;
}

//======================================================================================================================
DrivenCopy::DrivenCopy (te::MidiClip& c, const te::MidiList& copied)
    : clip (c), drives (hasDrives (c)), looped (c.isLooping() && &copied != &c.getSequence()),
      loopStart (c.isLooping() ? c.getLoopStartBeats().inBeats() : 0.0), loop (looped ? c.getLoopLengthBeats().inBeats() : 0.0)
{
}

int DrivenCopy::passOf (double beat) const { return loop > 0.0 ? (int) std::floor (beat / loop + 1.0e-9) : 0; }

DriveReader& DrivenCopy::reader (int pass)
{
    auto& r = readers[pass];
    if (r == nullptr)
        r = std::make_unique<DriveReader> (clip, pass);
    return *r;
}

Note DrivenCopy::note (const te::MidiNote& copy)
{
    auto n = noteOf (copy);
    const auto record = layerRecordOf (copy);
    if (! drives || record.isEmpty())
        return n;
    // A clip in its own time is the same every pass.
    const auto pass = keepsOwnTime (clip) ? 0 : passOf (n.start);
    auto known = passes.find (pass);
    if (known == passes.end())
    {
        Changes changes;
        for (const auto& [held, now] : drivenNotes (clip, reader (pass)))
            changes[layerRecordOf (*held)] = { noteOf (*held), now };
        known = passes.emplace (pass, std::move (changes)).first;
    }
    if (const auto change = known->second.find (record); change != known->second.end())
    {
        const auto& [was, now] = change->second;
        n.pitch = now.pitch;
        n.velocity = now.velocity;
        n.length = now.length;
        if (! looped)
            n.start = was.start < loopStart ? now.start : std::max (loopStart, now.start);   // a cell's never leaves its loop's start
        else
        {
            // Tracktion's copy is cut at the loop's two ends: one cut at its start goes on starting there, and none sounds past its end.
            const auto passEnd = (passOf (n.start) + 1) * loop;
            if (was.start < loopStart - 1.0e-9)
                n.length -= loopStart - now.start;
            else
                n.start = std::max (0.0, n.start + now.start - was.start);
            if (n.start < passEnd)
                n.length = std::min (n.length, passEnd - n.start);
            n.length = std::max (1.0 / 64.0, n.length);
        }
    }
    return n;
}

std::vector<GrooveSettings> DrivenCopy::groove (const std::vector<Note>& moved)
{
    if (! drives || grooveDrivesOf (clip).empty() || grooveOf (clip).isOff())
        return {};
    // Pass by pass, each note counted in the clip's content.
    std::vector<GrooveSettings> all (moved.size());
    std::map<int, std::pair<std::vector<size_t>, std::vector<Note>>> byPass;
    for (size_t i = 0; i < moved.size(); ++i)
    {
        auto n = moved[i];
        const auto pass = passOf (n.start);
        if (looped)
            n.start += loopStart - pass * loop;
        auto& [its, notes] = byPass[pass];
        its.push_back (i);
        notes.push_back (n);
    }
    for (const auto& [pass, some] : byPass)
    {
        const auto each = drivenGroove (clip, some.second, reader (pass));
        for (size_t i = 0; i < each.size(); ++i)
            all[some.first[i]] = each[i];
    }
    return all;
}

//======================================================================================================================
DriveWatcher::DriveWatcher (te::Edit& e) : edit (e), state (e.state) { state.addListener (this); }
DriveWatcher::~DriveWatcher()                                        { state.removeListener (this); }

void DriveWatcher::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& id)
{
    if ((id == te::IDs::source && isDriveTree (tree)) || isOwnTimeProperty (id))
        sources.reset();
}

void DriveWatcher::valueTreeChildAdded (juce::ValueTree&, juce::ValueTree& child)
{
    if (! drivingSources (child).empty())
        sources.reset();
}

void DriveWatcher::valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree& child, int)
{
    if (! drivingSources (child).empty())
        sources.reset();
}

bool DriveWatcher::changed()
{
    const auto isNew = ! sources.has_value();   // a drive that came or went is heard already (BeatPropertyWatcher)
    if (isNew)
    {
        sources.emplace();
        ownTime = false;
        forEachDriven (edit, [this] (te::MidiClip& clip, int, const std::vector<NoteDrive>& drives)
        {
            for (const auto& d : drives)
                sources->insert (d.source);
            ownTime = ownTime || (! drives.empty() && keepsOwnTime (clip));
        });
    }
    auto now = sources->empty() ? std::vector<double>() : look();
    return std::exchange (last, now) != now && ! isNew;
}

std::vector<double> DriveWatcher::look() const
{
    std::vector<double> all;
    const auto put = [&all] (auto... values) { (all.push_back ((double) values), ...); };
    std::set<juce::String> seen;
    std::function<void (const ModSource&)> add;
    const auto addControl = [&] (te::AutomatableParameter& param)
    {
        auto& curve = param.getCurve();
        const auto hasLane = curve.getNumPoints() > 0 && ! curve.bypass.get();
        put (curve.getNumPoints(), hasLane, ! hasLane || ownTime ? param.getCurrentExplicitValue() : 0.0f);   // where it's set counts only without a lane, or in a clip's own time
        for (int i = 0; i < curve.getNumPoints(); ++i)
            put (curve.getPointTime (i).inSeconds(), curve.getPointValue (i), curve.getPointCurve (i));
        for (const auto& m : modulationsOf (param))
        {
            put (m.source.id().hashCode(), m.amount());
            add (m.source);
        }
    };
    add = [&] (const ModSource& source)
    {
        if (! source || ! seen.insert (source.id()).second)
            return;
        if (source.macro != nullptr)
            return addControl (*source.macro);
        for (auto* param : source.modifier->getAutomatableParameters())
            addControl (*param);
        if (auto* steps = dynamic_cast<te::StepModifier*> (source.modifier.get()))
            for (int i = 0; i < juce::roundToInt (steps->numStepsParam->valueRange.end); ++i)
                put (steps->getStep (i));
        for (const auto& node : source.modifier->state.getChildWithName (te::IDs::NODES))   // Keys' own curve
            put (node[te::IDs::midi], node[te::IDs::value]);
    };
    for (const auto& id : *sources)
        add (findSource (edit, id));
    for (auto* tempo : edit.tempoSequence.getTempos())
        put (tempo->startBeatNumber.get().inBeats(), tempo->bpm.get(), tempo->getCurve());
    for (auto* metre : edit.tempoSequence.getTimeSigs())
        put (metre->startBeatNumber.get().inBeats(), metre->numerator.get(), metre->denominator.get());
    return all;
}
} // namespace wwd
