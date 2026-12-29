#pragma once

#include "Modulation.h"

namespace wwd
{
/** Racks (docs/systems/racks.md): devices beside each other in a chain, held together under a name with macros of their
    own. The sound still passes through the devices in the order they show; a rack is how they're kept, moved, switched
    and saved. A rack can hold racks, and chains side by side (RackChains.h), which are racks too. Every edit joins the caller's undo step; folding is a view's state. */
struct Rack
{
    juce::ValueTree state;

    explicit operator bool() const { return state.isValid(); }
    bool operator== (const Rack& o) const { return state == o.state; }
    juce::String id() const;
    juce::String name() const;
    /** The rack it's in, or "". */
    juce::String parent() const;
    bool isFolded() const;
};

/** The track's racks that have devices, and empty chains with the racks they're in, in the chain's order, each before the ones in it. */
std::vector<Rack> racksOf (te::Track&);
Rack findRack (te::Track&, const juce::String& id);
/** All the song keeps for the track, those with nothing in them too, in no order. */
std::vector<Rack> allRacks (te::Track&);
/** The innermost rack a device is in. */
Rack rackOf (te::Plugin&);
/** Its devices, those in racks inside it too. */
juce::Array<te::Plugin*> devicesIn (te::Track&, const Rack&);
/** The racks around a device or a rack's own, outermost first. */
std::vector<Rack> racksAround (te::Plugin&);

/** Holds these devices, and any between them, in a new rack ("Rack 2"), inside whichever rack held the first. */
Rack makeRack (te::Track&, const juce::Array<te::Plugin*>&);
/** One with nothing in it, inside `parent` ("" for none), as a chain or a plain one. */
Rack newRack (te::Track&, const juce::String& name, const juce::String& parent, bool asChain = false);
void setParent (te::Track&, const Rack&, const juce::String& id);
/** Holds a rack in a new one, where it stands. Not a chain. */
Rack wrapRack (te::Track&, const Rack&);
/** Out of its rack, into the one around that, to stand just after the rack it left (before it, for one that was first or
    can't go after). Not possible for an instrument between a rack's MIDI effects and effects. */
bool canTakeOut (te::Track&, te::Plugin&);
void takeOut (te::Track&, te::Plugin&);
void renameRack (te::Track&, const Rack&, const juce::String&);
void setFolded (const Rack&, bool);
/** Lets go of the devices, which stay; its macros stay on the track. Not a chain, nor a rack with two or more. */
bool canUnpack (te::Track&, const Rack&);
void unpackRack (te::Track&, const Rack&);
/** With its devices and macros; the last chain takes its rack with it. */
void removeRack (te::Track&, const Rack&);
/** On if any device in it is. Off remembers which were off already, for on again. A chain has a switch of its own: off, it's silent. */
bool isRackOn (te::Track&, const Rack&);
void setRackOn (te::Track&, const Rack&, bool on);

std::vector<ModSource> macrosOf (te::Track&, const Rack&);
void putInRack (const ModSource&, const juce::String& id);
ModSource addMacro (te::Track&, const Rack&);
/** The rack whose macro this is, or "". */
juce::String rackOf (const ModSource&);

/** Moves devices (a rack's, together) to just before `before` (nullptr: last) and into `into` ("" for none). MIDI
    effects stay first, then instruments, then effects: false, and nothing moved, if that would break. `whole`: the
    rack being moved, which keeps its devices. A rack stays devices in a row: what ends up between two of its devices
    joins it. */
bool canMoveDevices (te::Track&, const juce::Array<te::Plugin*>&, te::Plugin* before);
bool moveDevices (te::Track&, const juce::Array<te::Plugin*>&, te::Plugin* before, const juce::String& into, const Rack& whole = {});
/** Moves a device, or all of a rack (`whole`), one place later (1) or earlier (-1) among what's beside it in the same
    rack, going past a rack in one step. Not out of its rack, nor where canMoveDevices wouldn't. */
bool canNudge (te::Track&, const juce::Array<te::Plugin*>&, int step, const Rack& whole = {});
void nudge (te::Track&, const juce::Array<te::Plugin*>&, int step, const Rack& whole = {});
/** Says which rack a device is in, where it already stands ("" for none). */
void putInRack (te::Plugin&, const juce::String& id);
/** A device just put between two of a rack's is in that rack. */
void joinRackAround (te::Plugin&);

/** Racks, sources and what they move, among `devices`, for a preset; and putting them on the devices made from it
    (the same order; nullptr for one that couldn't be made). `picked`: for a copy, the rack that's copied (none: devices
    alone), so no rack around it comes; and the sources say which they are, so ones the track can still reach go on
    moving the copy, rather than copies of them. A rack's macros are always its own. */
juce::var describeLinks (te::Track&, const juce::Array<te::Plugin*>& devices, const std::optional<Rack>& picked = {});
void applyLinks (te::Track&, const juce::var& links, const juce::Array<te::Plugin*>& devices);
} // namespace wwd
