#pragma once

#include "Devices.h"

namespace wwd
{
/** Modulation (docs/systems/modulation.md): sources that live on a track and move any parameter by an amount. Built on
    Tracktion's modifiers and macros, which play on the audio thread. Every edit joins the caller's undo step. */
enum class SourceKind { lfo, steps, random, follower, keys, macro };

struct SourceType
{
    SourceKind kind;
    const char* name;      // "LFO"
    const char* describe;  // for its menu item
};
const std::vector<SourceType>& sourceTypes();

/** One source: a Tracktion modifier or a macro. */
struct ModSource
{
    te::Modifier::Ptr modifier;
    te::MacroParameter::Ptr macro;

    explicit operator bool() const { return modifier != nullptr || macro != nullptr; }
    bool operator== (const ModSource& o) const { return modifier == o.modifier && macro == o.macro; }

    SourceKind kind() const;
    juce::String id() const;
    juce::String name() const;
    void setName (const juce::String&) const;
    /** Its colour in the theme's track palette, given when it was made. */
    int colour() const;
    /** The track it lives on. */
    te::Track* track() const;
    /** Its level runs -1..1 round a middle, so what it moves goes both ways from where it's set. */
    bool goesBothWays() const;
    /** Its output now: 0..1, or -1..1 for one that goes both ways. */
    float level() const;
    te::AutomatableParameter::ModifierSource& get() const;

    /** Its controls, in the order its card shows them, with our names for them. */
    struct Control { te::AutomatableParameter* param; juce::String name; };
    std::vector<Control> controls() const;
};

std::vector<ModSource> sourcesOf (te::Track&);
ModSource findSource (te::Edit&, const juce::String& id);
/** Named "LFO 1", "Macro 2": the lowest number that kind doesn't use on the track. */
ModSource addSource (te::Track&, SourceKind);
/** Lets go of everything it moves. */
void removeSource (const ModSource&);

/** The source whose card shows in the Devices panel ("" for none); a view's state, so no undo. */
ModSource shownSource (te::Track&);
void setShownSource (te::Track&, const juce::String& id);

/** What moves a parameter, and by how much: -1..1 of its whole travel. */
struct Modulation { ModSource source; te::AutomatableParameter::ModifierAssignment::Ptr assignment; float amount() const { return assignment->value; } };
std::vector<Modulation> modulationsOf (te::AutomatableParameter&);
std::vector<te::AutomatableParameter*> targetsOf (const ModSource&);

/** Only things on its own track, and not if it would drive itself, directly or through other sources. */
bool canModulate (const ModSource&, te::AutomatableParameter&);
constexpr float firstAmount = 0.25f;   // DRAFT
void modulate (const ModSource&, te::AutomatableParameter&, float amount = firstAmount);
void setAmount (const Modulation&, float amount);
void stopModulating (const ModSource&, te::AutomatableParameter&);

/** Where the control itself is set (or its automation is), without what the sources add: what knobs show and lanes
    draw. */
float baseValue (te::AutomatableParameter&);
/** 0..1 over the parameter's travel, and as the device spells it. */
float baseNormalised (te::AutomatableParameter&);
/** Every control in the song that can be modulated or automated: the devices', the sources' and the macros. */
juce::Array<te::AutomatableParameter*> allControls (te::Edit&);
/** Tracktion saves what a control plays, modulation and all. Puts its own setting there instead, so undo, a save and a
    lane of one point keep what the hand set. For one control after it's set, as part of that undo step (`undo`), or
    for all of them before an undo or a save. */
void keepBase (te::AutomatableParameter&, juce::UndoManager* undo);
void keepBases (te::Edit&);
juce::String baseText (te::AutomatableParameter&);
} // namespace wwd
