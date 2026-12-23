#pragma once

#include "Sampler.h"

namespace wwd
{
/** Presets (see docs/systems/presets.md): a device's settings, a whole chain of devices or a drum kit, as one text
    file that opens in any song. Message thread only. */
constexpr const char* presetExtension = ".wwdpreset";
bool isPresetFile (const juce::File&);

/** What a preset holds, without loading it. */
struct PresetInfo
{
    juce::StringArray types;      // each device's type, in chain order
    bool isKit = false;           // Samplers that each answer one note: a beat track's rows
    bool isRack = false;          // one rack and all that's in it: added to a track, never swapped with what's there
    bool hasInstrument = false;   // a new track can start from it
    bool isValid() const { return ! types.isEmpty(); }
};
PresetInfo readPreset (const juce::File&);

/** The preset folders, both in the app's settings folder and shown in the browser: the stock ones, written out from
    the app when its version of them changes, and the user's own. */
struct PresetFolders
{
    explicit PresetFolders (te::Engine&);
    juce::File stock, mine;

    /** The presets for a device, by name. */
    juce::Array<juce::File> stockFor (te::Plugin&) const;
    juce::Array<juce::File> mineFor (te::Plugin&) const;
};

/** Writes the stock presets, drum sounds and kits, if the ones there are from another version. Files the user put
    there are left alone. */
void writeStockSounds (const juce::File& folder);

/** Saves devices as a preset in `folder` under a name no file there has. A Sampler's sound is copied beside it.
    Returns the file, or none with `problem` in plain words. `asRows`: a beat track's Samplers keep their notes, so it's
    a kit. */
juce::File savePreset (const juce::Array<te::Plugin*>&, const juce::File& folder, const juce::String& name, juce::String& problem,
                       bool asRows = true);
/** Saves one device in the user's folder for its kind. */
juce::File saveDevicePreset (te::Plugin&, const juce::String& name, juce::String& problem);

/** Turns this device's controls to a preset of the same kind, keeping its place, automation and learned controls.
    Joins the caller's undo step (a hosted plugin's own state can't be undone). Returns a problem in plain words, or
    empty. */
juce::String applyPreset (te::Plugin&, const juce::File&);
/** Whether a preset holds one device of this one's kind. */
bool presetFits (te::Plugin&, const juce::File&);
/** The preset last put on this device, or empty. */
juce::String presetName (te::Plugin&);

/** Puts a preset on a track: a kit's sounds onto a beat track's rows by note, keeping its steps and its own effects
    (a new track gets the kit's); an instrument in place of the
    one there; effects at the end of the chain. Joins the caller's undo step. */
juce::String dropPreset (te::Track&, const juce::File&, bool isNewTrack = false);
/** Whether dropPreset would take it. */
bool takesPreset (te::Track&, const juce::File&);
/** A new track playing the preset (nullptr if it has no instrument). Joins the caller's undo step. */
te::AudioTrack* addTrackFromPreset (te::Edit&, const juce::File&, juce::String& problem);
} // namespace wwd
