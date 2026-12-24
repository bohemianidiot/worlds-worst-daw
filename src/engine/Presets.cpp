#include "Presets.h"
#include "Beat.h"
#include "Devices.h"
#include "DrumSounds.h"
#include "Racks.h"
#include "Song.h"
#include "WholeFile.h"
#include <BinaryData.h>

namespace wwd
{
namespace
{
const juce::Identifier presetID ("preset");   // our property on a PLUGIN: the name of the preset last put on it
constexpr int kitsVersion = 1;                // raise it when the drum kits' sounds change

juce::var parse (const juce::File& file) { return juce::JSON::parse (file.loadFileAsString()); }

const juce::Array<juce::var>& devicesIn (const juce::var& preset)
{
    static const juce::Array<juce::var> none;
    const auto* list = preset["devices"].getArray();
    return list != nullptr ? *list : none;
}

/** A device's kind in a preset: ours by its type, a plugin by its own ID, so a preset only fits the same plugin. */
juce::String kindOfDevice (te::Plugin& plugin)
{
    if (auto* hosted = dynamic_cast<te::ExternalPlugin*> (&plugin))
        return "plugin:" + hosted->desc.name + ":" + juce::String::toHexString (hosted->desc.uniqueId);
    return plugin.getPluginType();
}

bool isStockType (const juce::String& type)
{
    return std::any_of (stockDevices().begin(), stockDevices().end(), [&] (auto& d) { return type == d.type; });
}

juce::var describe (te::Plugin& plugin, const juce::File& folder, bool asRow, juce::String& problem)
{
    auto* object = new juce::DynamicObject();
    juce::var device (object);
    object->setProperty ("type", kindOfDevice (plugin));
    object->setProperty ("name", plugin.getName());
    if (isHosted (plugin))
    {
        collectState (plugin);
        auto state = plugin.state.createCopy();
        state.removeProperty (te::IDs::id, nullptr);
        state.removeProperty (te::IDs::sidechainSourceID, nullptr);   // another song's track
        for (int i = state.getNumChildren(); --i >= 0;)   // automation and modifiers belong to the song
            if (state.getChild (i).hasType (te::IDs::AUTOMATIONCURVE) || state.getChild (i).hasType (te::IDs::MODIFIERASSIGNMENTS))
                state.removeChild (i, nullptr);
        object->setProperty ("state", state.toXmlString (juce::XmlElement::TextFormat().singleLine()));
        object->setProperty ("instrument", isInstrument (plugin));
        return device;
    }

    auto* values = new juce::DynamicObject();
    for (auto* param : plugin.getAutomatableParameters())
        values->setProperty (param->paramID, param->getCurrentBaseValue());
    object->setProperty ("values", juce::var (values));
    if (auto* sampler = dynamic_cast<SamplerPlugin*> (&plugin))
    {
        if (asRow && sampler->getRowNote() >= 0)
            object->setProperty ("row", sampler->getRowNote());
        if (sampler->getSamplePath().isNotEmpty())
        {
            const auto source = songFolder (plugin.edit).getChildFile (sampler->getSamplePath());
            const auto sounds = folder.getChildFile ("Samples");
            auto copy = sounds.getChildFile (source.getFileName());
            for (int n = 2; copy.existsAsFile() && ! copy.hasIdenticalContentTo (source); ++n)
                copy = sounds.getChildFile (source.getFileNameWithoutExtension() + " " + juce::String (n) + source.getFileExtension());
            if (! copy.existsAsFile() && ! (sounds.createDirectory() && source.copyFileTo (copy)))
                problem = "Couldn't copy " + source.getFileName() + " beside the preset.";
            object->setProperty ("sample", "Samples/" + copy.getFileName());
            object->setProperty ("sampleName", sampler->getSampleName());
        }
    }
    return device;
}

/** Turns one of our devices to the values in a preset; what it doesn't mention goes to its default. */
juce::String turnTo (te::Plugin& plugin, const juce::var& device, const juce::File& file)
{
    const auto values = device["values"];
    const auto partial = (bool) device["partial"];   // a stock kit's sounds: your own level, pan and tuning stay
    for (auto* param : plugin.getAutomatableParameters())
    {
        const auto wanted = values[juce::Identifier (param->paramID)];
        if (partial && wanted.isVoid())
            continue;
        setValue (*param, param->getValueRange().clipValue (wanted.isVoid() ? param->getDefaultValue().value_or (param->getCurrentBaseValue()) : (float) wanted));
    }

    if (auto* sampler = dynamic_cast<SamplerPlugin*> (&plugin); sampler != nullptr && device["sample"].toString().isNotEmpty())
    {
        if (const auto error = loadSample (*sampler, file.getSiblingFile (device["sample"].toString())); error.isNotEmpty())
            return error;
        if (const auto name = device["sampleName"].toString(); name.isNotEmpty())
            sampler->setSampleName (name);
    }
    return {};
}

void setPresetName (te::Plugin& plugin, const juce::File& file)
{
    plugin.state.setProperty (presetID, file.getFileNameWithoutExtension(), &plugin.edit.getUndoManager());
}

te::Plugin::Ptr create (te::Edit& edit, const juce::var& device, const juce::File& file, juce::String& problem)
{
    const auto type = device["type"].toString();
    if (isStockType (type))
    {
        auto plugin = createStock (edit, type);
        if (const auto error = turnTo (*plugin, device, file); problem.isEmpty())
            problem = error;
        return plugin;
    }
    auto state = juce::ValueTree::fromXml (device["state"].toString());
    if (! state.isValid())
    {
        problem = file.getFileNameWithoutExtension() + " uses a device this version doesn't have.";
        return {};
    }
    edit.createNewItemID().writeID (state, nullptr);
    return edit.getPluginCache().getOrCreatePluginFor (state);
}

juce::Array<juce::File> presetsIn (const juce::File& folder)
{
    auto files = folder.findChildFiles (juce::File::findFiles, false, "*" + juce::String (presetExtension));
    std::sort (files.begin(), files.end(), [] (auto& a, auto& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; });
    return files;
}

juce::String write (const juce::File& file, const juce::Array<juce::var>& devices, const juce::var& links = {})
{
    auto* preset = new juce::DynamicObject();
    preset->setProperty ("format", 1);
    preset->setProperty ("devices", devices);
    if (! links.isVoid())
        preset->setProperty ("links", links);   // racks, sources and what they move (Racks.h)
    return file.getParentDirectory().createDirectory() && writeWhole (file, juce::JSON::toString (juce::var (preset)))
               ? juce::String() : "Couldn't write " + file.getFullPathName() + ".";
}
} // namespace

bool isPresetFile (const juce::File& file) { return file.hasFileExtension (presetExtension); }

PresetInfo readPreset (const juce::File& file)
{
    // Asked on every mouse move of a drag, so the last answer is kept.
    static std::tuple<juce::File, juce::Time, PresetInfo> last;
    const auto changed = file.getLastModificationTime();
    if (std::get<0> (last) == file && std::get<1> (last) == changed)
        return std::get<2> (last);

    PresetInfo info;
    int rows = 0;
    const auto preset = isPresetFile (file) ? parse (file) : juce::var();
    for (const auto& device : devicesIn (preset))
    {
        const auto type = device["type"].toString();
        info.types.add (type);
        rows += device.hasProperty ("row") ? 1 : 0;
        info.hasInstrument = info.hasInstrument || (bool) device["instrument"]
                             || std::any_of (stockDevices().begin(), stockDevices().end(),
                                             [&] (auto& d) { return type == d.type && d.kind == DeviceKind::instrument; });
    }
    info.isKit = rows > 0;
    if (const auto* racks = preset["links"]["racks"].getArray())
    {
        int outermost = 0, inside = 0;
        for (const auto& rack : *racks)
        {
            outermost += (int) rack.getProperty ("parent", -1) < 0 ? 1 : 0;
            inside += rack["devices"].size();
        }
        info.isRack = outermost == 1 && inside == info.types.size();
    }
    last = { file, changed, info };
    return info;
}

//==============================================================================
PresetFolders::PresetFolders (te::Engine& engine)
{
    const auto library = engine.getPropertyStorage().getAppPrefsFolder().getChildFile ("Library");
    stock = library.getChildFile ("Stock sounds");
    mine = library.getChildFile ("My presets");
}

juce::Array<juce::File> PresetFolders::stockFor (te::Plugin& plugin) const
{
    return isHosted (plugin) ? juce::Array<juce::File>() : presetsIn (stock.getChildFile ("Presets").getChildFile (plugin.getName()));
}

juce::Array<juce::File> PresetFolders::mineFor (te::Plugin& plugin) const
{
    return presetsIn (mine.getChildFile (juce::File::createLegalFileName (plugin.getName())));
}

void writeStockSounds (const juce::File& folder)
{
    // Written again whenever the app brings other presets than the ones on disk.
    const auto text = juce::String::fromUTF8 (BinaryData::stock_json, BinaryData::stock_jsonSize);
    const auto brought = juce::String (kitsVersion) + " " + juce::String::toHexString (text.hashCode64());
    const auto version = folder.getChildFile ("version.txt");
    if (version.loadFileAsString().trim() == brought)
        return;

    bool ok = true;
    const auto stock = juce::JSON::parse (text);
    for (const auto& device : stockDevices())
        if (auto* presets = stock[juce::Identifier (device.type)].getDynamicObject())
            for (const auto& preset : presets->getProperties())
            {
                auto* object = new juce::DynamicObject();
                object->setProperty ("type", device.type);
                object->setProperty ("name", device.name);
                object->setProperty ("values", preset.value);
                ok = write (folder.getChildFile ("Presets").getChildFile (device.name)
                                .getChildFile (preset.name.toString() + presetExtension), { juce::var (object) }).isEmpty() && ok;
            }

    for (const auto& kit : drums::kits())
    {
        const auto place = folder.getChildFile ("Drum kits");
        juce::Array<juce::var> rows;
        for (const auto& hit : kit.hits)
        {
            const auto path = "Samples/" + juce::String (kit.name) + "/" + kit.name + " " + hit.name + ".wav";
            ok = drums::write (place.getChildFile (path), hit) && ok;
            auto* object = new juce::DynamicObject();
            object->setProperty ("type", SamplerPlugin::xmlTypeName);
            object->setProperty ("name", SamplerPlugin::getPluginName());
            auto* values = new juce::DynamicObject();
            values->setProperty ("choke", juce::String (hit.name).endsWith (" hat") ? 1 : 0);   // the closed hat stops the open one
            object->setProperty ("values", juce::var (values));
            object->setProperty ("partial", true);
            object->setProperty ("row", hit.note);
            object->setProperty ("sample", path);
            object->setProperty ("sampleName", hit.name);
            rows.add (juce::var (object));
        }
        ok = write (place.getChildFile (juce::String (kit.name) + presetExtension), rows).isEmpty() && ok;
    }
    if (ok)   // else it tries again next time
        writeWhole (version, brought);
}

//==============================================================================
juce::File savePreset (const juce::Array<te::Plugin*>& plugins, const juce::File& folder, const juce::String& name, juce::String& problem, bool asRows)
{
    const auto legal = juce::File::createLegalFileName (name.trim());
    if (legal.isEmpty() || plugins.isEmpty())
    {
        problem = plugins.isEmpty() ? "There are no devices to save." : "A preset needs a name.";
        return {};
    }
    juce::Array<juce::var> devices;
    for (auto* plugin : plugins)
        devices.add (describe (*plugin, folder, asRows, problem));
    if (problem.isNotEmpty())
        return {};
    const auto file = folder.getNonexistentChildFile (legal, presetExtension);
    auto* track = plugins.getFirst()->getOwnerTrack();
    if (const auto error = write (file, devices, asRows && track != nullptr ? describeLinks (*track, plugins) : juce::var()); error.isNotEmpty())
        problem = error;
    return problem.isEmpty() ? file : juce::File();
}

juce::File saveDevicePreset (te::Plugin& plugin, const juce::String& name, juce::String& problem)
{
    const auto file = savePreset ({ &plugin }, PresetFolders (plugin.engine).mine.getChildFile (juce::File::createLegalFileName (plugin.getName())), name, problem, false);
    if (file != juce::File())
        setPresetName (plugin, file);
    return file;
}

juce::String presetName (te::Plugin& plugin) { return plugin.state[presetID].toString(); }

bool presetFits (te::Plugin& plugin, const juce::File& file) { return readPreset (file).types == juce::StringArray (kindOfDevice (plugin)); }

juce::String applyPreset (te::Plugin& plugin, const juce::File& file)
{
    const auto preset = parse (file);
    const auto& devices = devicesIn (preset);
    if (! presetFits (plugin, file))
        return file.getFileNameWithoutExtension() + " isn't a preset for " + plugin.getName() + ".";

    setPresetName (plugin, file);
    if (! isHosted (plugin))
        return turnTo (plugin, devices[0], file);
    if (const auto state = juce::ValueTree::fromXml (devices[0]["state"].toString()); state.isValid())
        restoreState (dynamic_cast<te::ExternalPlugin&> (plugin), state);
    return {};
}

bool takesPreset (te::Track& track, const juce::File& file)
{
    const auto info = readPreset (file);
    if (! info.isValid())
        return false;
    const auto kind = kindOf (track);
    if (info.isKit)
        return kind == TrackKind::beat;
    if (info.hasInstrument)
        return kind == TrackKind::midi;
    // Effects go anywhere; MIDI effects only where there are notes.
    return playsMidi (track) || std::none_of (stockDevices().begin(), stockDevices().end(), [&] (auto& d)
    {
        return d.kind == DeviceKind::midiEffect && info.types.contains (d.type);
    });
}

juce::String dropPreset (te::Track& track, const juce::File& file, bool isNewTrack)
{
    if (! takesPreset (track, file))
        return file.getFileNameWithoutExtension() + " doesn't fit this track.";

    juce::String problem;
    const auto preset = parse (file);
    const auto info = readPreset (file);
    const auto soundsOnly = info.isKit && ! info.isRack && ! isNewTrack;   // swapping kits doesn't pile up effects
    juce::Array<te::Plugin*> made;   // one for each device in the preset
    te::Plugin* effectsFrom = nullptr;   // with an instrument, its effects come straight after it, before the track's own
    for (const auto& device : devicesIn (preset))
    {
        made.add (nullptr);
        if (device.hasProperty ("row"))   // a kit changes the sounds under the steps
        {
            const auto note = (int) device["row"];
            auto* row = rowFor (track, note);
            if (row == nullptr)
                row = addRow (track, note);
            if (row == nullptr)
                problem = "A beat track holds " + juce::String (maxRows) + " rows: some sounds were left out.";
            else if (const auto error = turnTo (*row, device, file); problem.isEmpty())
                problem = error;
            made.set (made.size() - 1, row);
            continue;
        }
        if (soundsOnly)
            continue;
        auto plugin = create (track.edit, device, file, problem);
        if (plugin == nullptr)
            continue;
        if (devicesIn (preset).size() == 1)
            setPresetName (*plugin, file);
        if (isInstrument (*plugin))
            effectsFrom = setInstrument (track, plugin);
        else
        {
            insertDevice (track, plugin);
            if (effectsFrom != nullptr)
            {
                const auto chain = deviceChain (track);
                moveDevices (track, { plugin.get() }, chain[chain.indexOf (effectsFrom) + 1], rackOf (*effectsFrom).id());
                effectsFrom = plugin.get();
            }
        }
        made.set (made.size() - 1, plugin.get());
    }
    if (! soundsOnly)
        applyLinks (track, preset["links"], made);
    return problem;
}

te::AudioTrack* addTrackFromPreset (te::Edit& edit, const juce::File& file, juce::String& problem)
{
    const auto info = readPreset (file);
    if (! info.isKit && ! info.hasInstrument)
    {
        problem = "Drop an effect preset on a track.";
        return nullptr;
    }
    auto* track = info.isKit ? addBeatTrack (edit) : addMidiTrack (edit, {});
    if (info.isKit)   // its empty rows make way for the kit's
        for (auto* row : rowsOf (*track))
            removeRow (*row);
    problem = dropPreset (*track, file, true);
    return track;
}
} // namespace wwd
