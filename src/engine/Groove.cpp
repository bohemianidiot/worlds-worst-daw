#include "Groove.h"
#include "Beat.h"

namespace wwd
{
namespace
{
// Our properties on a MIDICLIP, and the song's GROOVES (midi-tools.md "Saving").
const juce::Identifier grooveID ("groove"), amountID ("grooveAmount"), velocityID ("grooveVelocity"), randomID ("grooveRandom"),
    oldSwingID ("swing"), groovesID ("GROOVES"), grooveTreeID ("GROOVE"), nameID ("name"), stepsPerBeatID ("stepsPerBeat"),
    lateID ("late"), velocitiesID ("velocity");

constexpr double tolerance = 1.0e-6;      // beats
constexpr double sixteenth = 0.25;        // beats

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
    g.random = juce::jlimit (0.0f, 10.0f, (float) s.getProperty (randomID, 0.0f));
    return g;
}

void setGroove (te::Clip& clip, const GrooveSettings& g)
{
    auto* um = &clip.edit.getUndoManager();
    auto& s = clip.state;
    if (g.isOff())
    {
        for (const auto* id : { &grooveID, &amountID, &velocityID, &randomID })
            s.removeProperty (*id, um);
    }
    else
    {
        s.setProperty (grooveID, g.name, um);
        s.setProperty (amountID, juce::jlimit (0.0f, 100.0f, g.amount), um);
        s.setProperty (velocityID, juce::jlimit (-100.0f, 100.0f, g.velocity), um);
        s.setProperty (randomID, juce::jlimit (0.0f, 10.0f, g.random), um);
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
    return id == grooveID || id == amountID || id == velocityID || id == randomID;
}

const std::vector<Groove>& builtInGrooves()
{
    static const std::vector<Groove> list { swing ("Swing 8ths", 2), swing ("Swing 16ths", 4) };
    return list;
}

std::vector<Groove> songGrooves (const te::Edit& edit)
{
    std::vector<Groove> list;
    for (auto tree : groovesOf (edit))
    {
        Groove g;
        g.name = tree[nameID].toString();
        g.stepsPerBeat = juce::jlimit (1, 4, (int) tree.getProperty (stepsPerBeatID, 4));
        g.late = valuesOf (tree[lateID].toString(), g.steps());
        g.velocity = valuesOf (tree[velocitiesID].toString(), g.steps());
        list.push_back (g);
    }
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
    tree.setProperty (nameID, name, nullptr);
    tree.setProperty (stepsPerBeatID, g.stepsPerBeat, nullptr);
    tree.setProperty (lateID, listOf (g.late), nullptr);
    tree.setProperty (velocitiesID, listOf (g.velocity), nullptr);
    list.appendChild (tree, um);
    return name;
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
GroovePlay::GroovePlay (Groove g, GrooveSettings s, juce::int64 sd) : groove (std::move (g)), settings (std::move (s)), seed (sd) {}

GroovePlay::GroovePlay (const te::Clip& clip) : settings (grooveOf (clip)), seed (chanceSeed (clip))
{
    if (auto g = findGroove (clip.edit, settings.name))
        groove = *g;
}

bool GroovePlay::isActive() const
{
    return ! settings.isOff() && groove.steps() > 0 && (int) groove.late.size() == groove.steps()
        && (settings.amount > 0.0f || settings.velocity != 0.0f || settings.random > 0.0f);
}

double GroovePlay::start (double beat, int pitch) const
{
    if (! isActive())
        return beat;
    // The step the note is in, and how far through it: moved between the step's lateness and the next one's.
    const auto step = 1.0 / groove.stepsPerBeat;
    const auto k = (juce::int64) std::floor (beat / step + tolerance);
    const auto through = juce::jlimit (0.0, 1.0, beat / step - (double) k);
    const auto n = (juce::int64) groove.steps();
    const auto lateAt = [&] (juce::int64 i) { return (double) groove.late[(size_t) (((i % n) + n) % n)]; };
    auto late = (lateAt (k) + through * (lateAt (k + 1) - lateAt (k))) * settings.amount / 100.0;
    if (settings.random > 0.0f)
        late += roll (seed, beat, pitch) * settings.random / 100.0 * sixteenth;
    return std::max (0.0, beat + late);
}

int GroovePlay::velocity (double beat, int, int velocity) const
{
    if (! isActive() || settings.velocity == 0.0f)
        return velocity;
    const auto n = (juce::int64) groove.steps();
    const auto k = (juce::int64) std::floor (beat * groove.stepsPerBeat + 0.5);   // the nearest step
    const auto change = (double) groove.velocity[(size_t) (((k % n) + n) % n)] * settings.velocity / 100.0;
    return juce::jlimit (1, 127, juce::roundToInt (velocity + change));
}

Groove extractGroove (const std::vector<Note>& notes, const juce::String& name)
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
            g.late[k] = late[k] / count[k];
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

juce::String extractGroove (te::MidiClip& clip)
{
    return addGroove (clip.edit, extractGroove (ClipNotes (clip).notes(), clip.getName()));
}

void commitGroove (te::MidiClip& clip)
{
    ClipNotes source (clip);
    source.change (committed (source.notes(), GroovePlay (clip)));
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
