#include "TrackRows.h"
#include "PaletteField.h"
#include "SeveralRows.h"
#include "engine/Mixer.h"
#include "engine/Song.h"
#include "engine/Tracks.h"

namespace wwd
{
juce::String tracksHeading (const juce::Array<te::Track*>& tracks)
{
    return tracks.isEmpty() ? juce::String() : tracks.size() == 1 ? tracks.getFirst()->getName() : juce::String (tracks.size()) + " tracks selected";
}

std::vector<PortalRow> trackRows (const juce::String& prefix, te::Edit& edit, std::function<juce::Array<te::Track*>()> tracks, std::function<void()> changed)
{
    using Audio = te::AudioTrack::Ptr;
    const SeveralRows<te::Track::Ptr> every { edit, [tracks]
                                              {
                                                  std::vector<te::Track::Ptr> all;
                                                  for (auto* t : tracks())
                                                      all.push_back (t);
                                                  return all;
                                              }, changed };
    // Each row acts on the tracks among them that have its value, and shows while there is one: Main has only a name, a
    // bus no input.
    const SeveralRows<te::Track::Ptr> coloured { edit, [every]
                                                 {
                                                     auto all = every.things();
                                                     std::erase_if (all, [] (const te::Track::Ptr& t) { return t->isMasterTrack(); });
                                                     return all;
                                                 }, changed };
    const auto audioOf = [tracks] (bool buses)
    {
        return [tracks, buses]
        {
            std::vector<Audio> all;
            for (auto* t : tracks())
                if (auto* a = dynamic_cast<te::AudioTrack*> (t); a != nullptr && (buses || ! isBus (*a)))
                    all.push_back (a);
            return all;
        };
    };
    const SeveralRows<Audio> audio { edit, audioOf (true), changed }, inputs { edit, audioOf (false), changed };
    const auto any = [] (const auto& rows) { return [things = rows.things] { return ! things().empty(); }; };

    auto name = every.name (prefix + ".name", "The track's name; several get the same one",
                            [] (const te::Track::Ptr& t) { return t->getName(); }, [] (const te::Track::Ptr& t, const juce::String& n) { if (! t->isMasterTrack()) t->setName (n); });
    name.enabled = any (coloured);

    auto colour = colourRow (prefix + ".colour", "The track's colour: one of the theme's track colours, or as the theme colours it. A group's goes to colouredthing in it",
                             { [coloured]() -> std::optional<int>
                               {
                                   const auto of = [] (te::Track& t) { return hasPickedColour (t) ? colourIndex (t) : -1; };
                                   const auto all = coloured.things();
                                   for (const auto& t : all)
                                       if (of (*t) != of (*all.front()))
                                           return {};
                                   return all.empty() ? -1 : of (*all.front());
                               },
                               [coloured] (const Theme& t) { const auto all = coloured.things(); return all.empty() ? juce::Colour() : t.trackColour (colourIndex (*all.front())); },
                               [] (const Theme&) { return juce::String ("The theme's"); },
                               [coloured] (int index)
                               {
                                   coloured.undoStep()();
                                   juce::Array<te::Track*> all;
                                   for (const auto& t : coloured.things())
                                       all.add (t.get());
                                   setColours (all, index);
                                   coloured.changed();
                               } });

    // Inputs by name: tracks of two kinds have two lists, and each takes the one it has.
    const auto inputOf = [] (te::AudioTrack& t) { return inputNames (t)[getTrackInput (t)]; };
    auto input = choiceRow (prefix + ".input", "Input", "What it records from. It can't change during a take", {},
                            [inputs, inputOf]
                            {
                                const auto all = inputs.things();
                                for (const auto& t : all)
                                    if (inputOf (*t) != inputOf (*all.front()))
                                        return -1;
                                return all.empty() ? -1 : getTrackInput (*all.front());
                            },
                            [inputs] (int i)
                            {
                                const auto all = inputs.things();
                                if (all.empty())
                                    return;
                                const auto picked = inputNames (*all.front())[i];
                                for (const auto& t : all)
                                    if (const auto at = inputNames (*t).indexOf (picked); at >= 0)
                                        setTrackInput (*t, at);
                                inputs.changed();
                            });
    input.options = [inputs] { const auto all = inputs.things(); return all.empty() ? juce::StringArray() : inputNames (*all.front()); };
    input.unset = "mixed";
    input.dragStarted = inputs.undoStep();
    input.enabled = [inputs] { const auto all = inputs.things(); return std::none_of (all.begin(), all.end(), [] (const Audio& t) { return isRecordingOn (*t); }); };

    // The buses every one of them may play into, after Main.
    const auto outputs = [audio]
    {
        const auto all = audio.things();
        std::vector<Audio> buses { nullptr };
        if (! all.empty())
            for (auto* bus : busesFor (*all.front()))
                if (std::all_of (all.begin(), all.end(), [&] (const Audio& t) { return busesFor (*t).contains (bus); }))
                    buses.push_back (bus);
        return buses;
    };
    auto output = choiceRow (prefix + ".output", "Output", "Where it plays to: Main, or a bus or group", {},
                             [audio, outputs]
                             {
                                 const auto all = audio.things();
                                 for (const auto& t : all)
                                     if (outputOf (*t) != outputOf (*all.front()))
                                         return -1;
                                 const auto buses = outputs();
                                 const auto at = all.empty() ? buses.end() : std::find_if (buses.begin(), buses.end(), [to = outputOf (*all.front())] (const Audio& b) { return b.get() == to; });
                                 return at == buses.end() ? -1 : (int) (at - buses.begin());
                             },
                             [audio, outputs] (int i)
                             {
                                 const auto buses = outputs();
                                 if (! juce::isPositiveAndBelow (i, (int) buses.size()))
                                     return;
                                 for (const auto& t : audio.things())
                                     routeTo (*t, buses[(size_t) i].get());
                                 audio.changed();
                             });
    output.options = [outputs]
    {
        juce::StringArray names;
        for (const auto& bus : outputs())
            names.add (bus == nullptr ? "Main" : bus->getName());
        return names;
    };
    output.unset = "mixed";
    output.dragStarted = audio.undoStep();

    auto monitor = inputs.toggle (prefix + ".monitor", "Monitor", "Hear the input through the track",
                                 [] (const Audio& t) { return isMonitoring (*t); }, [] (const Audio& t, bool on) { setMonitoring (*t, on); });
    monitor.enabled = [inputs] { const auto all = inputs.things(); return std::any_of (all.begin(), all.end(), [] (const Audio& t) { return getTrackInput (*t) > 0; }); };

    return { name, when (colour, any (coloured), 0), when (input, any (inputs), 0), when (output, any (audio), 0), when (monitor, any (inputs), 0) };
}
} // namespace wwd
