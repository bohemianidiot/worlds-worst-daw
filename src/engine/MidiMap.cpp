#include "MidiMap.h"
#include "Beat.h"
#include "Devices.h"
#include "Mixer.h"
#include "Modulation.h"
#include "Notes.h"
#include "Racks.h"

namespace wwd
{
namespace
{
constexpr int numKnobs = 8, numFaders = 8;   // DRAFT: a KeyLab's row of each

bool isTarget (const juce::String& id) { return id.startsWith ("control."); }
} // namespace

juce::String MidiSource::describe() const
{
    const juce::String dot (juce::CharPointer_UTF8 (" \xc2\xb7 "));
    return (kind == Kind::note ? pitchName (number) : "CC " + juce::String (number)) + dot + "ch " + juce::String (channel);
}

const std::vector<ControlTarget>& controlTargets()
{
    static const auto list = []
    {
        std::vector<ControlTarget> l {
            { "control.main", "Main volume", "The song's own fader" },
            { "control.volume", "Selected track: volume", "The selected track's fader" },
            { "control.pan", "Selected track: pan", "The selected track's pan" } };
        for (int i = 1; i <= numKnobs; ++i)
            l.push_back ({ "control.macro" + juce::String (i), "Selected track: macro " + juce::String (i),
                           "The selected track's macros, in the order the Devices panel lists them" });
        for (int i = 1; i <= numKnobs; ++i)
            l.push_back ({ "control.knob" + juce::String (i), "Selected track: device knob " + juce::String (i),
                           "The knobs of the selected track's first device; on a beat track, the selected row's" });
        for (int i = 1; i <= numFaders; ++i)
            l.push_back ({ "control.track" + juce::String (i), "Track " + juce::String (i) + " volume",
                           "The fader of a track by its place from the top, whichever is selected" });
        return l;
    }();
    return list;
}

te::AutomatableParameter* resolveControl (te::Edit& edit, te::Track* selected, const juce::String& id)
{
    const auto volumeOf = [] (te::Track* track) -> te::AutomatableParameter*
    {
        auto* fader = track != nullptr ? faderOf (*track) : nullptr;
        return fader != nullptr ? fader->volParam.get() : nullptr;
    };
    const auto number = id.getTrailingIntValue() - 1;

    if (id == "control.main")
        return edit.getMasterVolumePlugin()->volParam.get();
    if (id.startsWith ("control.track"))
        return volumeOf (te::getAudioTracks (edit)[number]);
    if (selected == nullptr)
        return nullptr;
    if (id == "control.volume")
        return volumeOf (selected);
    if (id == "control.pan")
    {
        auto* fader = faderOf (*selected);
        return fader != nullptr ? fader->panParam.get() : nullptr;
    }
    if (id.startsWith ("control.macro"))
    {
        auto left = number;
        for (const auto& source : sourcesOf (*selected))
            if (source.kind() == SourceKind::macro && left-- == 0)
                return source.controls().front().param;
        return nullptr;
    }
    if (id.startsWith ("control.knob"))
    {
        te::Plugin* device = isBeatTrack (*selected) ? rowFor (*selected, selectedRow (*selected)) : nullptr;
        if (device == nullptr)
            device = deviceChain (*selected).getFirst();
        return device != nullptr ? shownParameters (*device)[number] : nullptr;
    }
    return nullptr;
}

MidiMap::MidiMap (te::Engine& e) : engine (e)
{
    engine.getDeviceManager().addChangeListener (this);
    listen();
}

MidiMap::~MidiMap()
{
    engine.getDeviceManager().removeChangeListener (this);
    stopListening();
    cancelPendingUpdate();
}

void MidiMap::stopListening()
{
    for (const auto& weak : heard)
        if (const auto device = std::dynamic_pointer_cast<te::PhysicalMidiInputDevice> (weak.lock()))
            device->removeListener (this);
    heard.clear();
}

void MidiMap::listen()
{
    stopListening();
    for (const auto& device : engine.getDeviceManager().getMidiInDevices())
        if (auto* physical = dynamic_cast<te::PhysicalMidiInputDevice*> (device.get()))
        {
            physical->addListener (this);
            heard.push_back (device);
        }
}

void MidiMap::learn (const juce::String& id)
{
    learningId = id;
    loser.clear();
    sendChangeMessage();
}

void MidiMap::stopLearning()
{
    if (learningId.isNotEmpty())
    {
        learningId.clear();
        sendChangeMessage();
    }
}

std::optional<MidiSource> MidiMap::sourceOf (const juce::String& id) const
{
    const auto it = sources.find (id);
    return it != sources.end() ? std::optional (it->second) : std::nullopt;
}

void MidiMap::assign (const juce::String& id, const MidiSource& source)
{
    loser.clear();
    for (auto it = sources.begin(); it != sources.end();)   // one source does one thing
        if (it->second == source && it->first != id)
        {
            loser = it->first;
            it = sources.erase (it);
        }
        else
            ++it;
    sources[id] = source;
    held.erase (id);
    sendChangeMessage();
}

void MidiMap::remove (const juce::String& id)
{
    sources.erase (id);
    held.erase (id);
    loser.clear();
    sendChangeMessage();
}

void MidiMap::handleIncomingMidiMessage (const juce::MidiMessage& m)
{
    if (! m.isMidiClock() && ! m.isActiveSense())
        heardAt = std::max (1u, juce::Time::getMillisecondCounter());
    Event e;
    if (m.isController())
        e = { { MidiSource::Kind::controller, m.getControllerNumber(), m.getChannel() }, m.getControllerValue() };
    else if (m.isNoteOnOrOff())
        e = { { MidiSource::Kind::note, m.getNoteNumber(), m.getChannel() }, m.isNoteOn() ? (int) m.getVelocity() : 0 };
    else
        return;
    {
        const juce::ScopedLock sl (lock);
        waiting.push_back (e);
    }
    triggerAsyncUpdate();
}

void MidiMap::handleAsyncUpdate()
{
    std::vector<Event> events;
    {
        const juce::ScopedLock sl (lock);
        events.swap (waiting);
    }
    for (const auto& e : events)
    {
        const auto was = last.find (e.source) != last.end() ? std::optional (last[e.source]) : std::nullopt;
        last[e.source] = e.value;
        const auto isNote = e.source.kind == MidiSource::Kind::note;
        const auto pressed = isNote ? e.value > 0 : e.value >= 64 && was.value_or (0) < 64;

        if (learningId.isNotEmpty())
        {
            // A knob takes a controller; an action a button or a key, as it's pressed, not let go.
            if (isTarget (learningId) ? ! isNote : pressed)
            {
                assign (std::exchange (learningId, {}), e.source);
            }
            continue;
        }

        for (const auto& [id, source] : std::map (sources))   // a copy: an action may change the map
        {
            if (source != e.source)
                continue;
            if (isTarget (id))
                turn (id, (float) e.value / 127.0f, was.has_value() ? std::optional ((float) *was / 127.0f) : std::nullopt);
            else if (pressed && ! buttonsRest && onPress != nullptr)
                onPress (id);
        }
    }
}

void MidiMap::turn (const juce::String& id, float to, std::optional<float> from)
{
    auto* parameter = resolve != nullptr ? resolve (id) : nullptr;
    if (parameter == nullptr)
        return;
    const auto now = baseNormalised (*parameter);
    const auto it = held.find (id);
    // It still has hold if nothing else moved the value since. A stepped value lands off where the knob is, so what's
    // compared is where it was left.
    const auto holds = it != held.end() && it->second.first == parameter && std::abs (it->second.second - now) < 1.0e-3f;
    const auto passes = std::abs (to - now) <= 1.5f / 127.0f || (from.has_value() && (*from - now) * (to - now) <= 0.0f);
    if (waits && ! holds && ! passes)
        return;
    parameter->midiControllerMoved (to);
    keepBase (*parameter, &parameter->getEdit().getUndoManager());
    held[id] = { parameter, baseNormalised (*parameter) };
}

juce::String MidiMap::toText() const
{
    juce::XmlElement xml ("MIDIMAP");
    for (const auto& [id, source] : sources)
    {
        auto* e = xml.createNewChildElement ("MAP");
        e->setAttribute ("name", id);
        e->setAttribute (source.kind == MidiSource::Kind::note ? "note" : "cc", source.number);
        e->setAttribute ("channel", source.channel);
    }
    return sources.empty() ? juce::String() : xml.toString (juce::XmlElement::TextFormat().singleLine());
}

void MidiMap::fromText (const juce::String& text)
{
    sources.clear();
    held.clear();
    if (const auto xml = juce::parseXML (text))
        for (const auto* e : xml->getChildWithTagNameIterator ("MAP"))
        {
            const auto isNote = e->hasAttribute ("note");
            const MidiSource source { isNote ? MidiSource::Kind::note : MidiSource::Kind::controller,
                                      e->getIntAttribute (isNote ? "note" : "cc", -1), e->getIntAttribute ("channel") };
            if (juce::isPositiveAndBelow (source.number, 128) && source.channel >= 1 && source.channel <= 16)
                sources[e->getStringAttribute ("name")] = source;
        }
    sendChangeMessage();
}
} // namespace wwd
