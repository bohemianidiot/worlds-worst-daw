#include "RackChains.h"
#include "RowChannels.h"
#include "Sampler.h"
#include "MidiEffects.h"
#include "Song.h"

namespace wwd
{
namespace
{
const juce::Identifier racksID ("WWDRACKS"), rackID ("WWDRACK") /* a RACK, or an "id", is Tracktion's to number */, idID ("rackID"), nameID ("name"), parentID ("parent"), foldedID ("folded"), chainID ("chain"),
                       inRackID ("wwdRack"), wasOffID ("wwdWasOff");

juce::UndoManager* undoOf (te::Track& track) { return &track.edit.getUndoManager(); }

Rack innermost (te::Track& track, te::Plugin& plugin) { return findRack (track, plugin.state[inRackID].toString()); }

/** `rack` and the racks around it, innermost first. */
std::vector<Rack> outwards (te::Track& track, Rack rack)
{
    std::vector<Rack> found;
    while (rack && found.size() < 32)   // a hand-edited song can't go round for ever
    {
        found.push_back (rack);
        rack = findRack (track, rack.parent());
    }
    return found;
}

/** The order the chain keeps: MIDI effects, instruments (a beat track's rows), effects. */
int place (te::Plugin& plugin) { return isMidiEffect (plugin) ? 0 : isInstrument (plugin) ? 1 : 2; }

juce::Array<te::Plugin*> afterMoving (te::Track& track, const juce::Array<te::Plugin*>& moving, te::Plugin* before)
{
    juce::Array<te::Plugin*> chain;
    for (auto* plugin : chainParts (track))   // an empty chain's parts are passed as devices are
    {
        if (plugin == before)
            chain.addArray (moving);
        if (! moving.contains (plugin))
            chain.add (plugin);
    }
    if (before == nullptr)
        chain.addArray (moving);
    return chain;
}

te::AutomatableParameter* findParameter (const juce::Array<te::AutomatableParameter*>& params, const juce::String& id)
{
    for (auto* p : params)
        if (p->paramID == id)
            return p;
    return nullptr;
}

/** The kind by a name that a preset can keep. */
juce::String kindName (SourceKind kind)
{
    for (const auto& type : sourceTypes())
        if (type.kind == kind)
            return type.name;
    return {};
}

/** How a preset names a source's control: a macro's has the same name wherever the macro lives. */
juce::String controlKey (const ModSource& source, const juce::String& paramID) { return source.kind() == SourceKind::macro ? juce::String ("amount") : paramID; }

/** What moves a device's or a source's controls, read from the song's state: a plugin that isn't loaded (in a song opened
    only to copy from) has no controls to ask. */
struct Move { te::EditItemID source; juce::String control; float amount; };
std::vector<Move> movesIn (const juce::ValueTree& state)
{
    std::vector<Move> moves;
    for (const auto& assignment : state.getChildWithName (te::IDs::MODIFIERASSIGNMENTS))
        moves.push_back ({ te::EditItemID::fromProperty (assignment, te::IDs::source), assignment[te::IDs::paramID].toString(), (float) assignment[te::IDs::value] });
    return moves;
}
std::vector<Move> movesIn (const ModSource& source)
{
    if (source.macro == nullptr)
        return movesIn (source.state());
    auto moves = movesIn (source.state().getParent());   // a track's macros keep theirs together
    std::erase_if (moves, [&] (auto& m) { return m.control != source.macro->paramID; });
    return moves;
}
bool has (const std::vector<Move>& moves, const ModSource& source)
{
    return std::any_of (moves.begin(), moves.end(), [id = te::EditItemID::fromID (source.state())] (auto& m) { return m.source == id; });
}

juce::String freeName (te::Track& track)
{
    juce::StringArray names;
    for (const auto& rack : racksOf (track))
        names.add (rack.name());
    int n = 1;
    while (names.contains ("Rack " + juce::String (n)))
        ++n;
    return "Rack " + juce::String (n);
}

/** A rack is devices in a row: whatever stands between two of its devices is in it too, on its own or as the outermost
    of its racks that doesn't hold them. */
void keepTogether (te::Track& track)
{
    const auto chain = deviceChain (track);
    for (int pass = 0; pass < 64; ++pass)   // each pass nests one thing deeper; the limit is for a hand-edited song
    {
        bool changed = false;
        for (const auto& rack : racksOf (track))
        {
            const auto held = devicesIn (track, rack);
            auto within = outwards (track, rack);
            std::reverse (within.begin(), within.end());
            for (int i = chain.indexOf (held.getFirst()) + 1; ! changed && i < chain.indexOf (held.getLast()); ++i)
            {
                if (held.contains (chain[i]))
                    continue;
                const auto around = racksAround (*chain[i]);
                size_t shared = 0;
                while (shared < std::min (around.size(), within.size()) && around[shared] == within[shared])
                    ++shared;
                if (shared == around.size() || isChain (around[shared]))
                    putInRack (*chain[i], rack.id());
                else
                    setParent (track, around[shared], rack.id());
                changed = true;
            }
            if (changed)
                break;
        }
        if (! changed)
            return;
    }
}

/** The rack a device is taken out of: out of a chain, it's out of the rack the chain is in. */
Rack rackToLeave (te::Track& track, te::Plugin& plugin)
{
    const auto rack = rackOf (plugin);
    return isChain (rack) ? findRack (track, rack.parent()) : rack;
}

/** Where a device taken out of its rack goes: just after the rack, else just before it; false: nowhere in the order the
    chain keeps. */
bool placeOutside (te::Track& track, te::Plugin& plugin, te::Plugin*& before)
{
    const auto held = devicesIn (track, rackToLeave (track, plugin));
    const auto chain = deviceChain (track);
    if (held.isEmpty())
        return false;
    if (held.getLast() == &plugin || held.getFirst() == &plugin)   // where it is
    {
        before = chain[chain.indexOf (&plugin) + 1];
        return true;
    }
    for (auto* place : { chain[chain.indexOf (held.getLast()) + 1], held.getFirst() })
        if (canMoveDevices (track, { &plugin }, place))
        {
            before = place;
            return true;
        }
    return false;
}
} // namespace

Rack newRack (te::Track& track, const juce::String& name, const juce::String& parent, bool asChain)
{
    juce::ValueTree state (rackID);
    state.setProperty (idID, juce::Uuid().toString(), nullptr);
    state.setProperty (nameID, name, nullptr);
    state.setProperty (parentID, parent, nullptr);
    if (asChain)
        state.setProperty (chainID, true, nullptr);
    track.state.getOrCreateChildWithName (racksID, undoOf (track)).appendChild (state, undoOf (track));
    return { state };
}

void setParent (te::Track& track, const Rack& rack, const juce::String& id) { juce::ValueTree (rack.state).setProperty (parentID, id, undoOf (track)); }
bool isChain (const Rack& rack) { return rack.state[chainID]; }

std::vector<Rack> allRacks (te::Track& track)
{
    std::vector<Rack> found;
    for (const auto& state : track.state.getChildWithName (racksID))
        found.push_back ({ state });
    return found;
}

void putInRack (te::Plugin& plugin, const juce::String& id)
{
    auto* um = &plugin.edit.getUndoManager();
    if (id.isEmpty())
        plugin.state.removeProperty (inRackID, um);
    else
        plugin.state.setProperty (inRackID, id, um);
}

juce::String Rack::id() const       { return state[idID].toString(); }
juce::String Rack::name() const     { return state[nameID].toString(); }
juce::String Rack::parent() const   { return state[parentID].toString(); }
bool Rack::isFolded() const         { return state[foldedID]; }

Rack findRack (te::Track& track, const juce::String& id)
{
    return id.isEmpty() ? Rack() : Rack { track.state.getChildWithName (racksID).getChildWithProperty (idID, id) };
}

std::vector<Rack> racksAround (te::Plugin& plugin)
{
    auto* track = plugin.getOwnerTrack();
    if (track == nullptr)
        return {};
    auto found = outwards (*track, innermost (*track, plugin));
    std::reverse (found.begin(), found.end());
    return found;
}

Rack rackOf (te::Plugin& plugin)
{
    auto* track = plugin.getOwnerTrack();
    return track != nullptr ? innermost (*track, plugin) : Rack();
}

std::vector<Rack> racksOf (te::Track& track)
{
    std::vector<Rack> found;
    for (auto* plugin : chainParts (track))
        for (const auto& rack : racksAround (*plugin))
            if (std::find (found.begin(), found.end(), rack) == found.end())
                found.push_back (rack);
    return found;
}

juce::Array<te::Plugin*> devicesIn (te::Track& track, const Rack& rack)
{
    juce::Array<te::Plugin*> found;
    for (auto* plugin : deviceChain (track))
    {
        const auto around = racksAround (*plugin);
        if (std::find (around.begin(), around.end(), rack) != around.end())
            found.add (plugin);
    }
    return found;
}

Rack makeRack (te::Track& track, const juce::Array<te::Plugin*>& plugins)
{
    const auto chain = deviceChain (track);
    int first = chain.size(), last = -1;
    for (auto* plugin : plugins)
        if (const auto i = chain.indexOf (plugin); i >= 0)
        {
            first = std::min (first, i);
            last = std::max (last, i);
        }
    if (last < 0)
        return {};

    // In the innermost rack that holds them all; a rack they'd cut in two goes in whole.
    std::vector<Rack> shared = racksAround (*chain[first]);
    for (int i = first; i <= last; ++i)
    {
        const auto around = racksAround (*chain[i]);
        while (! shared.empty() && std::find (around.begin(), around.end(), shared.back()) == around.end())
            shared.pop_back();
    }
    if (! shared.empty() && ! chainsOf (track, shared.back()).empty())   // they're in several of its chains: the rack goes in whole
        shared.pop_back();
    const auto parent = shared.empty() ? juce::String() : shared.back().id();

    const auto made = newRack (track, freeName (track), parent);

    for (int i = first; i <= last; ++i)
    {
        const auto around = racksAround (*chain[i]);
        if (around.size() == shared.size())
            putInRack (*chain[i], made.id());
        else if (std::find (around.begin(), around.end(), made) == around.end())
            setParent (track, around[shared.size()], made.id());
    }
    return made;
}

Rack wrapRack (te::Track& track, const Rack& rack)
{
    if (isChain (rack))
        return {};
    const auto made = newRack (track, freeName (track), rack.parent());
    setParent (track, rack, made.id());
    return made;
}

bool canTakeOut (te::Track& track, te::Plugin& plugin)
{
    te::Plugin* before = nullptr;
    return placeOutside (track, plugin, before);
}

void takeOut (te::Track& track, te::Plugin& plugin)
{
    const auto rack = rackToLeave (track, plugin);
    te::Plugin* before = nullptr;
    if (rack && placeOutside (track, plugin, before))
        moveDevices (track, { &plugin }, before, rack.parent());
}

void renameRack (te::Track& track, const Rack& rack, const juce::String& name) { juce::ValueTree (rack.state).setProperty (nameID, name, undoOf (track)); }
void setFolded (const Rack& rack, bool folded)                                { juce::ValueTree (rack.state).setProperty (foldedID, folded, nullptr); }

namespace
{
/** Its devices and racks go into the one around it, and its macros stay on the track. */
void letGo (te::Track& track, const Rack& rack)
{
    const auto parent = rack.parent();
    for (auto* plugin : deviceChain (track))
        if (innermost (track, *plugin) == rack)
            putInRack (*plugin, parent);
    for (const auto& inside : racksOf (track))
        if (inside.parent() == rack.id())
            setParent (track, inside, parent);
    for (const auto& macro : macrosOf (track, rack))
        putInRack (macro, {});
    track.state.getChildWithName (racksID).removeChild (rack.state, undoOf (track));
}
} // namespace

bool canUnpack (te::Track& track, const Rack& rack) { return rack && ! isChain (rack) && chainsOf (track, rack).size() < 2; }

void unpackRack (te::Track& track, const Rack& rack)
{
    if (! canUnpack (track, rack))
        return;
    const auto chains = chainsOf (track, rack);
    letGo (track, rack);
    for (const auto& chain : chains)   // the one it has, which stands in the parent now
        letGo (track, chain);
    settleChains (track);
}

void removeRack (te::Track& track, const Rack& picked)
{
    const auto around = findRack (track, picked.parent());
    const auto rack = isChain (picked) && chainsOf (track, around).size() == 1 ? around : picked;
    std::vector<Rack> going;
    for (const auto& r : racksOf (track))
        if (const auto outer = outwards (track, r); std::find (outer.begin(), outer.end(), rack) != outer.end())
            going.push_back (r);
    const auto parts = partsIn (track, rack);
    for (const auto& r : going)
        for (const auto& macro : macrosOf (track, r))
            if (macro.track() == &track)   // one sent to Main may move other tracks
                removeSource (macro);
    for (auto* plugin : parts)
    {
        if (auto* row = dynamic_cast<SamplerPlugin*> (plugin))
            removeRowChannel (*row);
        plugin->deleteFromParent();
    }
    for (const auto& r : going)
        track.state.getChildWithName (racksID).removeChild (r.state, undoOf (track));
}

bool isRackOn (te::Track& track, const Rack& rack)
{
    if (auto* strip = isChain (rack) ? stripOf (track, rack) : nullptr)
        return baseValue (*strip->on) >= 0.5f;
    const auto devices = partsIn (track, rack);
    return std::any_of (devices.begin(), devices.end(), [] (auto* p) { return p->isEnabled(); });
}

void setRackOn (te::Track& track, const Rack& rack, bool on)
{
    if (auto* strip = isChain (rack) ? stripOf (track, rack) : nullptr)
        return setValue (*strip->on, on ? 1.0f : 0.0f);
    const auto devices = partsIn (track, rack);
    const auto allWereOff = std::all_of (devices.begin(), devices.end(), [] (auto* p) { return (bool) p->state[wasOffID]; });
    for (auto* plugin : devices)
    {
        if (on)
        {
            plugin->setEnabled (allWereOff || ! (bool) plugin->state[wasOffID]);
            plugin->state.removeProperty (wasOffID, undoOf (track));
        }
        else
        {
            if (plugin->isEnabled())
                plugin->state.removeProperty (wasOffID, undoOf (track));
            else
                plugin->state.setProperty (wasOffID, true, undoOf (track));
            plugin->setEnabled (false);
        }
    }
    if (on)
        wakeChains (track);
}

void putInRack (const ModSource& source, const juce::String& id)
{
    if (id.isEmpty())
        source.state().removeProperty (inRackID, &source.edit().getUndoManager());
    else
        source.state().setProperty (inRackID, id, &source.edit().getUndoManager());
}

juce::String rackOf (const ModSource& source) { return source.state()[inRackID].toString(); }

std::vector<ModSource> macrosOf (te::Track& track, const Rack& rack)
{
    std::vector<ModSource> found;
    for (const auto& source : sourcesFor (track))   // one sent to Main stays on its rack's head
        if (rackOf (source) == rack.id())
            found.push_back (source);
    return found;
}

ModSource addMacro (te::Track& track, const Rack& rack)
{
    const auto macro = addSource (track, SourceKind::macro);
    if (macro)
        putInRack (macro, rack.id());
    return macro;
}

bool canMoveDevices (te::Track& track, const juce::Array<te::Plugin*>& moving, te::Plugin* before)
{
    if (moving.isEmpty() || moving.contains (before))
        return false;
    int last = 0;
    for (auto* plugin : afterMoving (track, moving, before))
    {
        if (place (*plugin) < last)
            return false;
        last = place (*plugin);
    }
    return true;
}

namespace
{
/** What a nudge puts the devices in front of (nullptr: last), or nothing where they can't go. */
std::optional<te::Plugin*> nudgedBefore (te::Track& track, const juce::Array<te::Plugin*>& moving, int step, const juce::String& level)
{
    const auto chain = deviceChain (track);
    const auto at = moving.isEmpty() ? -1 : chain.indexOf (step > 0 ? moving.getLast() : moving.getFirst()) + step;
    if (! juce::isPositiveAndBelow (at, chain.size()))
        return {};
    const auto around = racksAround (*chain[at]);
    auto beside = around.begin();   // the rack it's in just inside `level`, if any: gone past whole
    if (level.isNotEmpty())
    {
        beside = std::find_if (around.begin(), around.end(), [&] (const Rack& r) { return r.id() == level; });
        if (beside == around.end())
            return {};
        ++beside;
    }
    const auto past = beside != around.end() ? devicesIn (track, *beside) : juce::Array<te::Plugin*> { chain[at] };
    auto* before = step < 0 ? past.getFirst() : chain[chain.indexOf (past.getLast()) + 1];
    return canMoveDevices (track, moving, before) ? std::make_optional (before) : std::nullopt;
}

juce::String levelOf (const juce::Array<te::Plugin*>& moving, const Rack& whole) { return whole ? whole.parent() : moving.isEmpty() ? juce::String() : rackOf (*moving.getFirst()).id(); }

/** Where a chain is among its rack's, and how many there are. */
std::pair<int, int> placeAmongChains (te::Track& track, const Rack& chain)
{
    const auto chains = chainsOf (track, findRack (track, chain.parent()));
    return { (int) (std::find (chains.begin(), chains.end(), chain) - chains.begin()), (int) chains.size() };
}
} // namespace

bool canNudge (te::Track& track, const juce::Array<te::Plugin*>& moving, int step, const Rack& whole)
{
    if (isChain (whole))
    {
        const auto [at, count] = placeAmongChains (track, whole);
        return juce::isPositiveAndBelow (at + step, count);
    }
    return nudgedBefore (track, moving, step, levelOf (moving, whole)).has_value();
}

void nudge (te::Track& track, const juce::Array<te::Plugin*>& moving, int step, const Rack& whole)
{
    if (isChain (whole))
        return moveChain (track, whole, placeAmongChains (track, whole).first + step);
    const auto level = levelOf (moving, whole);
    if (const auto before = nudgedBefore (track, moving, step, level))
        moveDevices (track, moving, *before, level, whole);
}

bool moveDevices (te::Track& track, const juce::Array<te::Plugin*>& moving, te::Plugin* before, const juce::String& into, const Rack& whole)
{
    if (! canMoveDevices (track, moving, before) || ! canHold (track, into, moving) || isChain (whole))
        return false;
    const auto target = outwards (track, findRack (track, into));
    if (whole && std::find (target.begin(), target.end(), whole) != target.end())
        return false;   // into itself

    const KeepRowChannels rowChannels (track);
    const auto wanted = afterMoving (track, moving, before);
    orderPlugins (track, wanted);
    if (whole)
        setParent (track, whole, into);
    else
        for (auto* plugin : moving)
            putInRack (*plugin, into);
    keepTogether (track);
    settleChains (track);
    return true;
}

void joinRackAround (te::Plugin& plugin)
{
    auto* track = plugin.getOwnerTrack();
    if (track == nullptr)
        return;
    const auto chain = deviceChain (*track);
    const auto i = chain.indexOf (&plugin);
    if (i <= 0 || i + 1 >= chain.size())
        return;
    const auto left = racksAround (*chain[i - 1]), right = racksAround (*chain[i + 1]);
    juce::String shared;
    for (size_t d = 0; d < std::min (left.size(), right.size()) && left[d] == right[d]; ++d)
        shared = left[d].id();
    if (shared.isNotEmpty())
        putInRack (plugin, shared);
}

//==============================================================================
juce::var describeLinks (te::Track& track, const juce::Array<te::Plugin*>& devices, const std::optional<Rack>& picked)
{
    const auto object = [] (std::initializer_list<std::pair<const char*, juce::var>> properties)
    {
        auto* o = new juce::DynamicObject();
        for (const auto& [name, value] : properties)
            o->setProperty (name, value);
        return juce::var (o);
    };

    // The racks wholly among them.
    juce::Array<juce::var> racks;
    std::vector<Rack> kept;
    std::vector<RackPartPlugin*> strips;   // beside those: a chain's
    for (const auto& rack : racksOf (track))
    {
        if (const auto around = outwards (track, rack); picked.has_value() && std::find (around.begin(), around.end(), *picked) == around.end())
            continue;
        const auto held = devicesIn (track, rack);
        const auto parent = std::find_if (kept.begin(), kept.end(), [&] (auto& r) { return r.id() == rack.parent(); });
        const auto asChain = isChain (rack) && parent != kept.end();   // saved on its own, it's a plain rack
        if (std::any_of (held.begin(), held.end(), [&] (auto* p) { return ! devices.contains (p); }) || (held.isEmpty() && ! asChain))
            continue;
        juce::Array<juce::var> own;
        for (int i = 0; i < devices.size(); ++i)
            if (rackOf (*devices[i]) == rack)
                own.add (i);
        racks.add (object ({ { "name", rack.name() }, { "folded", rack.isFolded() }, { "devices", own },
                             { "parent", parent == kept.end() ? -1 : (int) (parent - kept.begin()) } }));
        strips.push_back (asChain ? stripOf (track, rack) : nullptr);
        if (auto* strip = strips.back())
        {
            auto* values = new juce::DynamicObject();
            for (auto* param : strip->getAutomatableParameters())
                values->setProperty (param->paramID, param->getCurrentBaseValue());
            racks.getReference (racks.size() - 1).getDynamicObject()->setProperty ("chain", juce::var (values));
        }
        kept.push_back (rack);
    }

    // The sources that move something among them or are one of those racks' macros, and then the ones that move those.
    const auto all = sourcesFor (track);   // Main's are saved as the track's own: another song's Main hasn't got them
    std::vector<ModSource> sources;
    const auto isIn = [&] (const ModSource& s) { return std::find (sources.begin(), sources.end(), s) != sources.end(); };
    for (const auto& source : all)
    {
        const auto isRacks = std::any_of (kept.begin(), kept.end(), [&] (auto& r) { return r.id() == rackOf (source); });
        if (isRacks || std::any_of (devices.begin(), devices.end(), [&] (auto* p) { return has (movesIn (p->state), source); })
            || std::any_of (strips.begin(), strips.end(), [&] (auto* p) { return p != nullptr && has (movesIn (p->state), source); }))
            sources.push_back (source);
    }
    for (bool more = true; more;)
    {
        more = false;
        for (const auto& source : all)
            if (! isIn (source) && std::any_of (sources.begin(), sources.end(), [&] (auto& s) { return has (movesIn (s), source); }))
            {
                sources.push_back (source);
                more = true;
            }
    }

    juce::Array<juce::var> described;
    for (const auto& source : sources)
    {
        auto* values = new juce::DynamicObject();
        juce::Array<juce::var> moves, steps;
        for (const auto& control : source.controls())
            values->setProperty (controlKey (source, control.param->paramID), control.param->getCurrentBaseValue());
        if (auto* pattern = dynamic_cast<te::StepModifier*> (source.modifier.get()))
            for (int i = 0; i < 64; ++i)
                steps.add (pattern->getStep (i));
        const auto id = te::EditItemID::fromID (source.state());
        for (int d = 0; d < devices.size(); ++d)
            for (const auto& m : movesIn (devices[d]->state))
                if (m.source == id)
                    moves.add (object ({ { "device", d }, { "control", m.control }, { "amount", m.amount } }));
        for (size_t c = 0; c < strips.size(); ++c)
            for (const auto& m : strips[c] != nullptr ? movesIn (strips[c]->state) : std::vector<Move>())
                if (m.source == id)
                    moves.add (object ({ { "chain", (int) c }, { "control", m.control }, { "amount", m.amount } }));
        for (size_t s = 0; s < sources.size(); ++s)
            for (const auto& m : movesIn (sources[s]))
                if (m.source == id)
                    moves.add (object ({ { "source", (int) s }, { "control", controlKey (sources[s], m.control) },
                                         { "amount", m.amount } }));
        const auto rack = std::find_if (kept.begin(), kept.end(), [&] (auto& r) { return r.id() == rackOf (source); });
        described.add (object ({ { "kind", kindName (source.kind()) }, { "name", source.name() }, { "values", juce::var (values) }, { "steps", steps },
                                 { "moves", moves }, { "rack", rack == kept.end() ? -1 : (int) (rack - kept.begin()) } }));
        if (picked.has_value())
            described.getReference (described.size() - 1).getDynamicObject()->setProperty ("lasting", lastingIdOf (source));
    }
    return racks.isEmpty() && described.isEmpty() ? juce::var() : object ({ { "racks", racks }, { "sources", described } });
}

void applyLinks (te::Track& track, const juce::var& links, const juce::Array<te::Plugin*>& devices)
{
    static const juce::Array<juce::var> none;
    const auto listOf = [] (const juce::var& v) -> const juce::Array<juce::var>& { return v.getArray() != nullptr ? *v.getArray() : none; };
    const auto rackList = links["racks"], sourceList = links["sources"];

    std::vector<Rack> racks;
    for (const auto& rack : listOf (rackList))
    {
        // An outermost one goes in the rack its devices were put in (an instrument takes the old one's place).
        juce::String around;
        for (const auto& i : listOf (rack["devices"]))
            if (auto* plugin = devices[(int) i]; plugin != nullptr && around.isEmpty())
                around = rackOf (*plugin).id();
        const auto parent = (int) rack.getProperty ("parent", -1);
        racks.push_back (newRack (track, rack["name"].toString(), parent >= 0 && parent < (int) racks.size() ? racks[(size_t) parent].id() : around, rack.hasProperty ("chain")));
        setFolded (racks.back(), rack["folded"]);
        for (const auto& i : listOf (rack["devices"]))
            if (auto* plugin = devices[(int) i])
                putInRack (*plugin, racks.back().id());
    }
    keepTogether (track);
    settleChains (track);
    std::vector<RackPartPlugin*> strips;
    for (size_t i = 0; i < racks.size(); ++i)
    {
        strips.push_back (isChain (racks[i]) ? stripOf (track, racks[i]) : nullptr);
        if (strips.back() != nullptr)
            for (auto* param : strips.back()->getAutomatableParameters())
                if (const auto value = listOf (rackList)[(int) i]["chain"][juce::Identifier (param->paramID)]; ! value.isVoid())
                    setValue (*param, param->getValueRange().clipValue ((float) value));
    }

    std::vector<ModSource> sources;
    std::set<size_t> there;   // the ones a copy found where they were
    for (const auto& described : listOf (sourceList))
    {
        ModSource source;
        if (const auto lasting = described["lasting"].toString(); lasting.isNotEmpty() && (int) described["rack"] < 0)
            for (const auto& s : sourcesFor (track))
                if (lastingIdOf (s) == lasting)
                    source = s;
        if (source)
        {
            there.insert (sources.size());
            sources.push_back (source);
            continue;
        }
        for (const auto& type : sourceTypes())
            if (described["kind"].toString() == type.name)
                source = addSource (track, type.kind);
        sources.push_back (source);
        if (! source)
            continue;
        juce::StringArray names;
        for (const auto& other : sourcesOf (track))
            if (! (other == source))
                names.add (other.name());
        if (const auto name = described["name"].toString(); name.isNotEmpty() && ! names.contains (name))
            source.setName (name);
        if (const auto rack = (int) described.getProperty ("rack", -1); rack >= 0 && rack < (int) racks.size())
            putInRack (source, racks[(size_t) rack].id());
        for (const auto& control : source.controls())
            if (const auto value = described["values"][juce::Identifier (controlKey (source, control.param->paramID))]; ! value.isVoid())
                setValue (*control.param, control.param->getValueRange().clipValue ((float) value));
        if (auto* pattern = dynamic_cast<te::StepModifier*> (source.modifier.get()))
            for (int i = 0; i < std::min (64, listOf (described["steps"]).size()); ++i)
                pattern->setStep (i, (float) listOf (described["steps"])[i]);
    }
    for (int s = 0; s < (int) sources.size(); ++s)
        for (const auto& move : listOf (listOf (sourceList)[s]["moves"]))
        {
            te::AutomatableParameter* target = nullptr;
            const auto control = move["control"].toString();
            if (move.hasProperty ("device"))
            {
                if (auto* plugin = devices[(int) move["device"]])
                    target = findParameter (plugin->getAutomatableParameters(), control);
            }
            else if (move.hasProperty ("chain"))
            {
                if (const auto c = (int) move["chain"]; c >= 0 && c < (int) strips.size() && strips[(size_t) c] != nullptr)
                    target = findParameter (strips[(size_t) c]->getAutomatableParameters(), control);
            }
            else if (const auto other = (int) move["source"]; there.count ((size_t) other) > 0)
                continue;   // it's moved as it was
            else if (other >= 0 && other < (int) sources.size() && sources[(size_t) other])
                for (const auto& c : sources[(size_t) other].controls())
                    if (controlKey (sources[(size_t) other], c.param->paramID) == control)
                        target = c.param;
            if (target != nullptr && sources[(size_t) s])
                modulate (sources[(size_t) s], *target, (float) move["amount"]);
        }
}
} // namespace wwd
