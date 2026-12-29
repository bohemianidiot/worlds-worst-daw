#include "MixerView.h"
#include "PortalRows.h"
#include "SeveralRows.h"
#include "TrackRows.h"
#include "engine/Settings.h"

namespace wwd
{
/** What the Mixer puts in its Properties (docs/systems/mixer.md "Inserts and parts"): the picked strips, then the strips' parts. */
PortalDescription MixerView::describe()
{
    using Track = te::Track::Ptr;
    const auto changed = [this] { refreshProperties(); };
    const auto pickedTracks = [this] (bool mainToo)
    {
        return [this, mainToo]
        {
            std::vector<Track> all;
            for (auto* t : selection.getTracks())
                if (mainToo || ! t->isMasterTrack())
                    all.push_back (t);
            return all;
        };
    };
    const SeveralRows<Track> every { edit, pickedTracks (true), changed }, tracks { edit, pickedTracks (false), changed };
    const auto hasTracks = [tracks] { return ! tracks.things().empty(); };
    const auto set = [] (te::AutomatableParameter& param, float value) { setValue (param, value); };

    PortalBlock strips { .id = "tracks", .heading = [this] { return tracksHeading (selection.getTracks()); },
                         .rows = trackRows ("mixer.track", edit, [this] { return selection.getTracks(); }, changed),
                         .shown = [this] { return ! selection.getTracks().isEmpty(); } };
    static constexpr double silence = -60.0;
    auto level = every.number ("mixer.track.level", "Level dB", "The fader: -60 is silence", { silence, 6.0 }, 0.1, 0.0,
                               [] (const Track& t) { return std::max (silence, (double) te::volumeFaderPositionToDB (baseValue (*faderOf (*t)->volParam))); },
                               [set] (const Track& t, double db) { set (*faderOf (*t)->volParam, db <= silence ? 0.0f : te::decibelsToVolumeFaderPosition ((float) db)); });
    auto pan = tracks.number ("mixer.track.pan", "Pan %", "Left is minus, right is plus", { -100.0, 100.0 }, 1.0, 0.0,
                              [] (const Track& t) { return 100.0 * baseValue (*faderOf (*t)->panParam); },
                              [set] (const Track& t, double v) { set (*faderOf (*t)->panParam, (float) (v / 100.0)); });
    auto mute = tracks.toggle ("mixer.track.mute", "Mute", "Silences it", [] (const Track& t) { return isMuted (*t); },
                               [] (const Track& t, bool on) { if (isMuted (*t) != on) toggleMute (*t); });
    auto solo = tracks.toggle ("mixer.track.solo", "Solo", "Hear only soloed tracks", [] (const Track& t) { return isSoloed (*t); },
                               [] (const Track& t, bool on) { if (isSoloed (*t) != on) toggleSolo (*t); });
    auto safe = tracks.toggle ("mixer.track.soloSafe", "Solo-safe", "Soloing other tracks never silences this one: for a reverb's bus or a click",
                               [] (const Track& t) { return isSoloSafe (*t); }, [] (const Track& t, bool on) { setSoloSafe (*t, on); });
    for (auto* row : { &pan, &mute, &solo, &safe })
        row->shown = hasTracks;
    for (auto& row : { level, pan, mute, solo, safe })
        strips.rows.push_back (row);

    PortalDescription d;
    d.key = "mixer";
    const auto action = [this, hasTracks] (const char* id, const char* name) { return actionButton (actions, this, id, hasTracks, name); };
    d.now = { strips, quickBlock ("mixer", { action ("track.group", "Group"), action ("track.duplicate", "Duplicate"),
                                             action ("track.freeze", "Freeze"), action ("track.delete", "Delete") }) };

    auto width = rowOf (PortalRow::Kind::number, "mixer.view.width", "Strip width", "Every track's strip, 0 as the theme has it; or drag the right edge of one");
    width.max = 140.0;
    width.text = automaticAtZero;
    width.get = [this] { return (double) storage.getStripWidth (0); };
    width.set = [this] (double v) { setStripWidth (juce::roundToInt (v)); };
    std::vector<PortalRow> view { width };
    const auto part = [&] (const juce::String& id, const juce::String& name, const juce::String& tip, MixerParts::Part MixerParts::* which, bool sized)
    {
        view.push_back (toggleRow ("mixer.view." + id, name, tip, [this, which] { return ! (parts.*which).folded; },
                                   [this, which] (bool open) { (parts.*which).fold (! open); partsChanged(); }));
        if (! sized)
            return;
        auto rows = rowOf (PortalRow::Kind::number, "mixer.view." + id + "Rows", "Rows", "How many show, the rest scroll; 0 as many as there are, making way for the faders. Or drag the line under them");
        rows.max = 16.0;
        rows.highest = (double) MixerParts::mostRows;
        rows.text = automaticAtZero;
        rows.get = [this, which] { return (double) (parts.*which).rows; };
        rows.set = [this, which] (double v)
        {
            const auto count = juce::roundToInt (v);
            parts.*which = { count, false, count > 0 };
            partsChanged();
        };
        view.push_back (when (std::move (rows), [this, which] { return ! (parts.*which).folded; }));
    };
    part ("inserts", "Inserts", "Each track's devices, on its strip", &MixerParts::inserts, true);
    part ("sends", "Sends", "What each track sends to buses", &MixerParts::sends, true);
    part ("pan", "Pan knobs", "Folded, pan is a small slider", &MixerParts::pan, false);
    part ("loudness", "Loudness", "Main's; folded, it shows the whole song's", &MixerParts::loudness, false);
    d.settings = { { .id = "view", .heading = [] { return juce::String ("View"); }, .rows = view, .shown = {}, .tip = "Kept with this workspace; the strips' width is the same everywhere" } };
    return d;
}
} // namespace wwd
