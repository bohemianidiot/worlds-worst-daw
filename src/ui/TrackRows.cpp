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
    const SeveralRows<Audio> audio { edit, [tracks]
                                     {
                                         std::vector<Audio> all;
                                         for (auto* t : tracks())
                                             if (auto* a = dynamic_cast<te::AudioTrack*> (t))
                                                 all.push_back (a);
                                         return all;
                                     }, changed };
    const auto noMain = [tracks] { const auto all = tracks(); return std::none_of (all.begin(), all.end(), [] (te::Track* t) { return t->isMasterTrack(); }); };
    const auto noBus = [tracks, noMain] { const auto all = tracks(); return noMain() && std::none_of (all.begin(), all.end(), [] (te::Track* t) { return isBus (*t); }); };

    auto name = every.name (prefix + ".name", "The track's name; several get the same one",
                            [] (const te::Track::Ptr& t) { return t->getName(); }, [] (const te::Track::Ptr& t, const juce::String& n) { t->setName (n); });
    name.enabled = noMain;

    auto colour = colourRow (prefix + ".colour", "The track's colour: one of the theme's track colours, or as the theme colours it. A group's goes to everything in it",
                             { [every]() -> std::optional<int>
                               {
                                   const auto of = [] (te::Track& t) { return hasPickedColour (t) ? colourIndex (t) : -1; };
                                   const auto all = every.things();
                                   for (const auto& t : all)
                                       if (of (*t) != of (*all.front()))
                                           return {};
                                   return all.empty() ? -1 : of (*all.front());
                               },
                               [every] (const Theme& t) { const auto all = every.things(); return all.empty() ? juce::Colour() : t.trackColour (colourIndex (*all.front())); },
                               [] (const Theme&) { return juce::String ("The theme's"); },
                               [every, tracks] (int index)
                               {
                                   every.undoStep()();
                                   setColours (tracks(), index);
                                   every.changed();
                               } });

    // Inputs by name: tracks of two kinds have two lists, and each takes the one it has.
    const auto inputOf = [] (te::AudioTrack& t) { return inputNames (t)[getTrackInput (t)]; };
    auto input = choiceRow (prefix + ".input", "Input", "What it records from. It can't change during a take", {},
                            [audio, inputOf]
                            {
                                const auto all = audio.things();
                                for (const auto& t : all)
                                    if (inputOf (*t) != inputOf (*all.front()))
                                        return -1;
                                return all.empty() ? -1 : getTrackInput (*all.front());
                            },
                            [audio] (int i)
                            {
                                const auto all = audio.things();
                                if (all.empty())
                                    return;
                                const auto picked = inputNames (*all.front())[i];
                                for (const auto& t : all)
                                    if (const auto at = inputNames (*t).indexOf (picked); at >= 0)
                                        setTrackInput (*t, at);
                                audio.changed();
                            });
    input.options = [audio] { const auto all = audio.things(); return all.empty() ? juce::StringArray() : inputNames (*all.front()); };
    input.unset = "mixed";
    input.dragStarted = audio.undoStep();
    input.enabled = [audio] { const auto all = audio.things(); return std::none_of (all.begin(), all.end(), [] (const Audio& t) { return isRecordingOn (*t); }); };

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

    auto monitor = audio.toggle (prefix + ".monitor", "Monitor", "Hear the input through the track",
                                 [] (const Audio& t) { return isMonitoring (*t); }, [] (const Audio& t, bool on) { setMonitoring (*t, on); });
    monitor.enabled = [audio] { const auto all = audio.things(); return std::any_of (all.begin(), all.end(), [] (const Audio& t) { return getTrackInput (*t) > 0; }); };

    return { name, when (colour, noMain, 0), when (input, noBus, 0), when (output, noMain, 0), when (monitor, noBus, 0) };
}
} // namespace wwd
