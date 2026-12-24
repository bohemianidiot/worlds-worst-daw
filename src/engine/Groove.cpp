#include "Groove.h"
#include "Beat.h"
#include "Clips.h"
#include "NoteDrives.h"
#include "NoteLayers.h"

namespace wwd
{
namespace
{
// Our properties on a MIDICLIP, and the song's GROOVES (midi-tools.md "Saving").
const juce::Identifier grooveID ("groove"), amountID ("grooveAmount"), velocityID ("grooveVelocity"), randomID ("grooveRandomTime"),
    baseID ("grooveBase"), oldRandomID ("grooveRandom"),   // before 9.13: a percentage of a 1/16
    oldSwingID ("swing"), groovesID ("GROOVES"), grooveTreeID ("GROOVE"), nameID ("name"), stepsPerBeatID ("stepsPerBeat"),
    lateID ("late"), velocitiesID ("velocity");

constexpr double tolerance = 1.0e-6;      // beats
constexpr double sixteenth = 0.25;        // beats
constexpr TimeScale slowest { 1.0, 1.0 }; // what Random's limit is judged at: a beat, or a second

/** A swing template: every off step late by a third of a step (100%: the triplet), as 9.0b's swing was. */
Groove swing (const char* name, int stepsPerBeat)
{
    Groove g { name, stepsPerBeat, {}, {} };
    for (int k = 0; k < g.steps(); ++k)
    {
        g.late.push_back (k % 2 != 0 ? 1.0 / stepsPerBeat / 3.0 : 0.0);
        g.velocity.push_back (0.0);
    }
    return g;
}

juce::String listOf (const std::vector<double>& values)
{
    juce::StringArray s;
    for (auto v : values)
        s.add (juce::String (v, 9));
    return s.joinIntoString (" ");
}

std::vector<double> valuesOf (const juce::String& text, int count)
{
    auto tokens = juce::StringArray::fromTokens (text, " ", {});
    std::vector<double> values ((size_t) count, 0.0);
    for (int i = 0; i < std::min (count, tokens.size()); ++i)
        values[(size_t) i] = tokens[i].getDoubleValue();
    return values;
}

juce::ValueTree groovesOf (const te::Edit& edit) { return edit.state.getChildWithName (groovesID); }

juce::ValueTree grooveTree (const te::Edit& edit, const juce::String& name)
{
    return groovesOf (edit).getChildWithProperty (nameID, name);
}

template <typename Fn>
void forEachClip (te::Edit& edit, Fn&& fn)
{
    for (auto* track : te::getAudioTracks (edit))
        for (auto* clip : track->getClips())
            fn (*clip);
}

Groove grooveFrom (const juce::ValueTree& tree)
{
    Groove g;
    g.name = tree[nameID].toString();
    g.stepsPerBeat = juce::jlimit (1, 4, (int) tree.getProperty (stepsPerBeatID, 4));
    g.late = valuesOf (tree[lateID].toString(), g.steps());
    g.velocity = valuesOf (tree[velocitiesID].toString(), g.steps());
    return g;
}

void write (juce::ValueTree& tree, const Groove& g, juce::UndoManager* um)
{
    tree.setProperty (nameID, g.name, um);
    tree.setProperty (stepsPerBeatID, g.stepsPerBeat, um);
    tree.setProperty (lateID, listOf (g.late), um);
    tree.setProperty (velocitiesID, listOf (g.velocity), um);
}

bool isBuiltIn (const juce::String& name)
{
    const auto& list = builtInGrooves();
    return std::any_of (list.begin(), list.end(), [&] (auto& g) { return g.name == name; });
}

juce::File savedFolder (te::Engine& engine) { return engine.getPropertyStorage().getAppPrefsFolder().getChildFile ("Grooves"); }
juce::File savedFile (te::Engine& engine, const juce::String& name)
{
    return savedFolder (engine).getChildFile (juce::File::createLegalFileName (name) + ".groove");
}

/** -1..1, the same for the same seed, note and beat (chance's roll). */
double roll (juce::int64 seed, double beat, int pitch)
{
    return (chanceRoll (seed, beat, pitch) - 49.5) / 49.5;
}
} // namespace

GrooveSettings grooveOf (const te::Clip& clip)
{
    const auto& s = clip.state;
    GrooveSettings g;
    g.name = s[grooveID].toString();
    if (! g.isOff() && ! findGroove (clip.edit, g.name))   // a clip pasted from another song names a groove this one lacks
        return {};
    g.amount = juce::jlimit (0.0f, 100.0f, (float) s.getProperty (amountID, 0.0f));
    g.velocity = juce::jlimit (-100.0f, 100.0f, (float) s.getProperty (velocityID, 0.0f));
    if (const auto random = TimeValue::fromString (s[randomID].toString()))
        g.random = *random;
    else
        g.random = { juce::jlimit (0.0, 10.0, (double) s.getProperty (oldRandomID, 0.0)) / 100.0 * sixteenth };
    g.base = (int) s.getProperty (baseID, 0);
    if (std::find (grooveBases.begin(), grooveBases.end(), g.base) == grooveBases.end())
        g.base = 0;
    return g;
}

void setGroove (te::Clip& clip, const GrooveSettings& g)
{
    auto* um = &clip.edit.getUndoManager();
    auto& s = clip.state;
    if (g.isOff())
    {
        for (const auto* id : { &grooveID, &amountID, &velocityID, &randomID, &oldRandomID, &baseID })
            s.removeProperty (*id, um);
    }
    else
    {
        s.setProperty (grooveID, g.name, um);
        s.setProperty (amountID, juce::jlimit (0.0f, 100.0f, g.amount), um);
        s.setProperty (velocityID, juce::jlimit (-100.0f, 100.0f, g.velocity), um);
        const auto most = TimeValue { 1.0 }.in (g.random.unit, slowest).amount;
        s.setProperty (randomID, TimeValue { juce::jlimit (0.0, most, g.random.amount), g.random.unit }.toString(), um);
        s.removeProperty (oldRandomID, um);
        s.setProperty (baseID, g.base, um);
    }
    clip.changed();   // the arrangement redraws; BeatPropertyWatcher restarts playback
}

juce::String grooveLabel (const GrooveSettings& g)
{
    if (g.isOff())
        return "No groove";
    // "Swing 16ths" reads "Swing 16" on the button (DRAFT), so the amount fits.
    const auto name = g.name.endsWith ("ths") && g.name.startsWith ("Swing ") ? g.name.dropLastCharacters (3) : g.name;
    return name + juce::String::fromUTF8 (" \xc2\xb7 ") + juce::String (juce::roundToInt (g.amount)) + "%";
}

bool isGrooveProperty (const juce::Identifier& id)
{
    return id == grooveID || id == amountID || id == velocityID || id == randomID || id == oldRandomID || id == baseID;
}

bool isGrooveTree (const juce::ValueTree& tree) { return tree.hasType (grooveTreeID); }

const std::vector<Groove>& builtInGrooves()
{
    static const std::vector<Groove> list { swing ("Swing 8ths", 2), swing ("Swing 16ths", 4) };
    return list;
}

std::vector<Groove> songGrooves (const te::Edit& edit)
{
    std::vector<Groove> list;
    for (auto tree : groovesOf (edit))
        list.push_back (grooveFrom (tree));
    return list;
}

std::optional<Groove> findGroove (const te::Edit& edit, const juce::String& name)
{
    for (const auto& g : builtInGrooves())
        if (g.name == name)
            return g;
    for (const auto& g : songGrooves (edit))
        if (g.name == name)
            return g;
    return std::nullopt;
}

juce::String addGroove (te::Edit& edit, Groove g)
{
    auto name = g.name.isNotEmpty() ? g.name : juce::String ("Groove");
    for (int n = 2; findGroove (edit, name).has_value(); ++n)
        name = (g.name.isNotEmpty() ? g.name : juce::String ("Groove")) + " " + juce::String (n);

    auto* um = &edit.getUndoManager();
    auto list = groovesOf (edit);
    if (! list.isValid())
    {
        list = juce::ValueTree (groovesID);
        edit.state.appendChild (list, um);
    }
    juce::ValueTree tree (grooveTreeID);
    g.name = name;
    write (tree, g, nullptr);
    list.appendChild (tree, um);
    return name;
}

void shapeGroove (te::Clip& clip, const std::function<void (Groove&)>& change)
{
    auto settings = grooveOf (clip);
    auto groove = findGroove (clip.edit, settings.name);
    if (! groove.has_value())
        return;
    if (isBuiltIn (settings.name))
    {
        for (auto& late : groove->late)
            late *= settings.amount / 100.0;
        for (auto& velocity : groove->velocity)
            velocity *= settings.velocity / 100.0;
        // A name no kept groove has either: keeping this one mustn't replace one shaped in another song.
        const auto kept = savedGrooves (clip.edit.engine);
        const juce::String base ("My groove");   // DRAFT
        groove->name = base;
        for (int n = 2; std::any_of (kept.begin(), kept.end(), [&] (auto& k) { return k.name == groove->name; }); ++n)
            groove->name = base + " " + juce::String (n);
        settings.name = addGroove (clip.edit, *groove);
        settings.amount = settings.velocity = 100.0f;
        setGroove (clip, settings);
        groove = findGroove (clip.edit, settings.name);
    }
    change (*groove);
    auto tree = grooveTree (clip.edit, settings.name);
    write (tree, *groove, &clip.edit.getUndoManager());
    forEachClip (clip.edit, [&] (te::Clip& c)
    {
        if (c.state[grooveID] == settings.name)
            c.changed();
    });
}

void setSwing (Groove& g, double ratio)
{
    const auto late = (2.0 * juce::jlimit (0.5, 0.75, ratio) - 1.0) / g.stepsPerBeat;
    for (size_t k = 0; k < g.late.size(); ++k)
        g.late[k] = k % 2 != 0 ? late : 0.0;
}

std::optional<double> swingOf (const Groove& g)
{
    if (g.late.size() < 2)
        return std::nullopt;
    for (size_t k = 0; k < g.late.size(); ++k)
        if (std::abs (g.late[k] - (k % 2 != 0 ? g.late[1] : 0.0)) > 1.0e-4)
            return std::nullopt;
    const auto ratio = (1.0 + g.late[1] * g.stepsPerBeat) / 2.0;
    return ratio >= 0.4999 && ratio <= 0.7501 ? std::optional<double> (ratio) : std::nullopt;
}

std::vector<Groove> savedGrooves (te::Engine& engine)
{
    auto files = savedFolder (engine).findChildFiles (juce::File::findFiles, false, "*.groove");
    files.sort();
    std::vector<Groove> list;
    for (const auto& file : files)
        if (const auto tree = juce::ValueTree::fromXml (file.loadFileAsString()); tree.hasType (grooveTreeID) && tree[nameID].toString().isNotEmpty())
            list.push_back (grooveFrom (tree));
    return list;
}

bool saveGroove (te::Engine& engine, const Groove& g)
{
    juce::ValueTree tree (grooveTreeID);
    write (tree, g, nullptr);
    const auto file = savedFile (engine, g.name);
    if (file.existsAsFile())   // the one it replaces can be had back from the bin
        file.moveToTrash();
    return file.getParentDirectory().createDirectory().wasOk() && file.replaceWithText (tree.toXmlString());
}

void forgetGroove (te::Engine& engine, const juce::String& name)
{
    savedFile (engine, name).moveToTrash();
}

void useSavedGroove (te::Clip& clip, const Groove& saved, GrooveSettings settings)
{
    const auto there = findGroove (clip.edit, saved.name);
    settings.name = there.has_value() && *there == saved ? saved.name : addGroove (clip.edit, saved);
    setGroove (clip, settings);
}

bool renameGroove (te::Edit& edit, const juce::String& from, const juce::String& to)
{
    auto tree = grooveTree (edit, from);
    if (! tree.isValid() || to.trim().isEmpty() || findGroove (edit, to.trim()).has_value())
        return false;
    auto* um = &edit.getUndoManager();
    tree.setProperty (nameID, to.trim(), um);
    forEachClip (edit, [&] (te::Clip& clip)
    {
        if (clip.state[grooveID].toString() == from)
        {
            clip.state.setProperty (grooveID, to.trim(), um);
            clip.changed();
        }
    });
    return true;
}

void deleteGroove (te::Edit& edit, const juce::String& name)
{
    auto tree = grooveTree (edit, name);
    if (! tree.isValid())
        return;
    forEachClip (edit, [&] (te::Clip& clip)
    {
        if (clip.state[grooveID].toString() == name)
            setGroove (clip, {});
    });
    tree.getParent().removeChild (tree, &edit.getUndoManager());
}

//==============================================================================
GroovePlay::GroovePlay (Groove g, GrooveSettings s, juce::int64 sd, std::function<double (double)> tempoAt)
    : groove (std::move (g)), settings (std::move (s)), seed (sd), beatsPerSecondAt (std::move (tempoAt)) {}

GroovePlay::GroovePlay (const te::Clip& clip) : settings (grooveOf (clip)), seed (chanceSeed (clip))
{
    if (auto g = findGroove (clip.edit, settings.name))
        groove = *g;
    if (auto* midi = dynamic_cast<const te::MidiClip*> (&clip))
        beatsPerSecondAt = [&tempo = clip.edit.tempoSequence, offset = contentOffsetBeats (*midi)] (double beat)
        {
            return tempo.getBeatsPerSecondAt (tempo.toTime (te::BeatPosition::fromBeats (std::max (0.0, beat + offset))));
        };
}

size_t GroovePlay::stepAt (juce::int64 k) const
{
    // The template runs through its steps and round again; on a triplet base, which can't hold it whole, from each bar's start.
    const auto size = (juce::int64) groove.steps();
    const auto cycle = stepsPerBeat() % 3 == 0 ? (juce::int64) stepsPerBeat() * 4 : size;
    return (size_t) ((((k % cycle) + cycle) % cycle) % size);
}

bool GroovePlay::isActive() const
{
    return ! settings.isOff() && groove.steps() > 0 && (int) groove.late.size() == groove.steps()
        && (settings.amount > 0.0f || settings.velocity != 0.0f || settings.random.amount > 0.0);
}

double GroovePlay::start (double beat, int pitch) const
{
    if (! isActive())
        return beat;
    // The step the note is in, and how far through it: moved between the step's lateness and the next one's.
    // On another base the lateness keeps its share of a step.
    const auto step = 1.0 / stepsPerBeat(), scale = (double) groove.stepsPerBeat / stepsPerBeat();
    const auto k = (juce::int64) std::floor (beat / step + tolerance);
    const auto through = juce::jlimit (0.0, 1.0, beat / step - (double) k);
    const auto lateAt = [&] (juce::int64 i) { return groove.late[stepAt (i)] * scale; };
    auto late = (lateAt (k) + through * (lateAt (k + 1) - lateAt (k))) * settings.amount / 100.0;
    if (settings.random.amount > 0.0)
        late += roll (seed, beat, pitch) * settings.random.toBeats ({ step, beatsPerSecondAt != nullptr ? beatsPerSecondAt (beat) : 2.0 });
    return std::max (0.0, beat + late);
}

int GroovePlay::velocity (double beat, int, int velocity) const
{
    if (! isActive() || settings.velocity == 0.0f)
        return velocity;
    const auto k = (juce::int64) std::floor (beat * stepsPerBeat() + 0.5);   // the nearest step
    const auto change = groove.velocity[stepAt (k)] * settings.velocity / 100.0;
    return juce::jlimit (1, 127, juce::roundToInt (velocity + change));
}

Groove extractGroove (const std::vector<Note>& notes, const juce::String& name, GrooveTake take)
{
    Groove g { name, 4, std::vector<double> (16, 0.0), std::vector<double> (16, 0.0) };
    std::array<double, 16> late {}, velocity {};
    std::array<int, 16> count {};
    double total = 0.0;
    for (const auto& n : notes)
    {
        const auto nearest = std::round (n.start / sixteenth);
        const auto k = (size_t) (((juce::int64) nearest % 16 + 16) % 16);
        late[k] += n.start - nearest * sixteenth;
        velocity[k] += n.velocity;
        ++count[k];
        total += n.velocity;
    }
    const auto average = notes.empty() ? 0.0 : total / (double) notes.size();
    for (size_t k = 0; k < 16; ++k)
        if (count[k] > 0)
        {
            if (take != GrooveTake::velocity)
                g.late[k] = late[k] / count[k];
            if (take != GrooveTake::timing)
                g.velocity[k] = velocity[k] / count[k] - average;
        }
    return g;
}

std::vector<Note> committed (const std::vector<Note>& notes, const GroovePlay& play)
{
    auto out = notes;
    for (auto& n : out)
    {
        n.velocity = play.velocity (n.start, n.pitch, n.velocity);
        n.start = play.start (n.start, n.pitch);
    }
    return out;
}

juce::String extractGroove (te::MidiClip& clip, GrooveTake take)
{
    return addGroove (clip.edit, extractGroove (ClipNotes (clip).notes(), clip.getName(), take));
}

void commitGroove (te::MidiClip& clip, int pass)
{
    makeAllPermanent (clip, pass);   // the notes become what plays, so nothing is left to work on them
    ClipNotes source (clip);
    const auto notes = source.notes();
    GroovePlay play (clip);
    DriveReader reader (clip, pass);
    const auto each = drivenGroove (clip, notes, reader);
    std::vector<Note> written;
    for (size_t i = 0; i < notes.size(); ++i)
    {
        if (! each.empty())
            play.setAmounts (each[i]);
        written.push_back (committed ({ notes[i] }, play).front());
    }
    source.change (written);
    setGrooveDrives (clip, {});
    setGroove (clip, {});
}

void migrateSwing (te::Edit& edit)
{
    forEachClip (edit, [] (te::Clip& clip)
    {
        if (! clip.state.hasProperty (oldSwingID))
            return;
        const auto amount = juce::jlimit (0.0f, 100.0f, (float) clip.state[oldSwingID]);
        clip.state.removeProperty (oldSwingID, nullptr);
        if (amount > 0.0f)
        {
            clip.state.setProperty (grooveID, "Swing 16ths", nullptr);
            clip.state.setProperty (amountID, amount, nullptr);
        }
    });
}
} // namespace wwd
