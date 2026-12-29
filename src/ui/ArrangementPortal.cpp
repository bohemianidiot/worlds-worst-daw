#include "ArrangementView.h"
#include "ClipRows.h"
#include "PaletteField.h"
#include "PenRows.h"
#include "SeveralRows.h"
#include "TrackRows.h"
#include "engine/CellRecorder.h"
#include "engine/AppSettings.h"
#include "engine/Session.h"
#include "engine/Timeline.h"

namespace wwd
{
/** The Arrangement's Properties (arrangement.md "Properties"). */

juce::Array<te::Clip*> ArrangementView::timelineClips() const
{
    auto clips = selection.getClips();
    clips.removeIf ([] (te::Clip* c) { return isCell (*c); });
    return clips;
}

std::optional<te::TimeRange> ArrangementView::selectedTime() const
{
    const auto range = selection.getRange();
    return range.has_value() && ! range->isCursor() ? std::optional (range->time) : std::nullopt;
}

double ArrangementView::gridStep() const
{
    const auto beats = gridBeats (gridOf (edit), edit.tempoSequence, te::TimePosition::fromSeconds (viewStart), pixelsPerSecond, ThemeLookAndFeel::theme (*this).size.gridStep);
    return beats > 0.0 ? beats : 0.25;
}

PortalDescription ArrangementView::describe()
{
    const auto changed = [this] { refreshProperties(); };
    PortalDescription d;
    d.key = "arrangement";

    // What's selected: a stretch of time first (the clips it touches are only selected with it), then clips, then tracks.
    const auto hasTime = [this] { return selectedTime().has_value(); };
    const auto hasClips = [this, hasTime] { return ! hasTime() && ! timelineClips().isEmpty(); };
    const ClipRows clip { "arrangement.clip", { edit, [this] { return timelineClips(); }, [this] { return gridStep(); }, changed } };
    PortalBlock clips { .id = "clips", .heading = [this] { return clipsHeading (timelineClips()); },
                        .rows = { clip.name(), clip.colour(), clip.start(), beside (clip.length(), "arrangement.clip.start"), clip.repeat(), clip.muted(), clip.gain(), clip.transpose() }, .shown = hasClips };
    for (auto& row : clip.fades())
        clips.rows.push_back (std::move (row));

    PortalBlock tracks { .id = "tracks", .heading = [this] { return tracksHeading (selection.getTracks()); },
                         .rows = trackRows ("arrangement.track", edit, [this] { return selection.getTracks(); }, changed),
                         .shown = [this, hasTime, hasClips] { return ! hasTime() && ! hasClips() && selection.getTimelineItem() == nullptr && ! selection.getTempoMark() && ! selection.getTracks().isEmpty(); } };

    const auto action = [this] (const char* id, std::function<bool()> shown, const juce::String& name = {}) { return actionButton (actions, this, id, std::move (shown), name); };
    const auto hasEither = [hasTime, hasClips] { return hasTime() || hasClips(); };
    auto upperHalf = settingRow (&storage, settings::upperHalfSelects, "arrangement.tool.upperHalfSelects");
    upperHalf.label = "Upper half selects time";   // its name in Settings is too long here
    const PortalBlock pointer { .id = "pointer", .heading = [] { return juce::String ("Pointer tool"); },
                                .rows = { upperHalf },
                                .shown = [this] { return tools.get() == Tool::pointer; } };
    const PortalBlock stretch { .id = "stretch", .heading = [] { return juce::String ("Stretch tool"); }, .rows = { clip.sound() },
                                .shown = [this, hasClips]
                                {
                                    const auto all = timelineClips();
                                    return tools.get() == Tool::stretch && hasClips() && std::any_of (all.begin(), all.end(), [] (te::Clip* c) { return dynamic_cast<te::AudioClipBase*> (c) != nullptr; });
                                } };
    const PortalBlock split { .id = "split", .heading = [] { return juce::String ("Split tool"); },
                              .rows = { settingRow (&storage, settings::splitEveryTrack, "arrangement.tool.splitEveryTrack") },
                              .shown = [this] { return tools.get() == Tool::split; } };
    const auto scale = [this]
    {
        return TimeScale { gridStep(), edit.tempoSequence.getBeatsPerSecondAt (te::TimePosition::fromSeconds (viewStart)) };
    };
    const PortalBlock draw { .id = "draw", .heading = [] { return juce::String ("Draw tool"); },
                             .rows = penRows ("arrangement.tool", toolOptions, actions, *this, scale),
                             .shown = [this] { return tools.get() == Tool::draw; } };
    d.now = { pointer, stretch, draw, split, clips, describeTime(), describeTimelineItem(), describeTempoMark(), tracks,
              quickBlock ("arrangement", { action ("clip.edit", hasClips, "Edit"), action ("edit.split", hasEither), action ("edit.duplicate", hasEither), action ("notes.mute", hasEither), action ("notes.glue", hasEither, "Join"),
                                           action ("edit.quantize", [this, hasClips]
                                           {
                                               const auto all = timelineClips();
                                               return hasClips() && std::any_of (all.begin(), all.end(), [] (te::Clip* c) { return dynamic_cast<te::MidiClip*> (c) != nullptr; });
                                           }),
                                           action ("clip.loopPlayback", hasEither), action ("edit.delete", hasEither) }) };
    d.settings = { describeSong(),
                   { .id = "view", .heading = [] { return juce::String ("View"); }, .rows = { settingRow (&storage, settings::arrangementFollow, "arrangement.view.follow"), trackHeightRow(),
                                                                                      settingRow (&storage, settings::markerLines, "arrangement.view.markerLines"),
                                                                                      settingRow (&storage, settings::sectionShading, "arrangement.view.sectionShading") }, .tip = {} } };
    return d;
}

PortalBlock ArrangementView::describeTimelineItem()
{
    // A marker, or one or several sections (timeline.md "Focus and selection").
    const auto items = [this]
    {
        std::vector<te::Clip::Ptr> all;
        const auto chosen = selection.getSections();
        for (auto* section : chosen)
            all.emplace_back (section);
        if (all.empty())
            if (auto* item = selection.getTimelineItem())
                all.emplace_back (item);
        return all;
    };
    const auto changed = [this] { refreshProperties(); };
    const SeveralRows<te::Clip::Ptr> every { edit, items, changed };
    const auto isSection = [this] { return ! selection.getSections().empty(); };
    const auto alone = [items] { return items().size() == 1; };
    const auto beatOf = [this] (te::TimePosition time) { return edit.tempoSequence.toBeats (time).inBeats(); };
    const auto notRecording = [this] { return ! isAnythingRecording (edit); };

    auto name = every.name ("arrangement.timeline.name", "The name shown in the ruler; several sections get the same one",
                            [] (const te::Clip::Ptr& c) { return c->getName(); }, [] (const te::Clip::Ptr& c, const juce::String& n) { c->setName (n); });
    auto colour = colourRow ("arrangement.timeline.colour", "A section takes a colour by its name, so every chorus looks alike; a marker takes the accent",
                             { [items]() -> std::optional<int>
                               {
                                   const auto all = items();
                                   for (const auto& c : all)
                                       if (paletteColour (*c) != paletteColour (*all.front()))
                                           return {};
                                   return all.empty() ? -1 : paletteColour (*all.front()).value_or (-1);
                               },
                               [items] (const Theme& t)
                               {
                                   const auto all = items();
                                   if (all.empty())
                                       return juce::Colour();
                                   if (auto* section = dynamic_cast<te::ArrangerClip*> (all.front().get()))
                                       return t.trackColour (sectionColourIndex (*section));
                                   const auto own = paletteColour (*all.front());
                                   return own.has_value() ? t.trackColour (*own) : t.roles.accent;
                               },
                               [isSection] (const Theme&) { return juce::String (isSection() ? "By its name" : "The accent"); },
                               [this, items, changed] (int index)
                               {
                                   edit.getUndoManager().beginNewTransaction();
                                   for (const auto& c : items())
                                       setPaletteColour (*c, index < 0 ? std::nullopt : std::optional (index));
                                   changed();
                               } });

    auto start = fieldRow ("arrangement.timeline.start", "Start", "Where it starts, in bars.beats.ticks. A section moved here takes its music as dragging it does",
                           [this, items, beatOf] { const auto all = items(); return all.empty() ? juce::String() : positionText (edit, beatOf (all.front()->getPosition().getStart())); },
                           [this, items, notRecording, beatOf] (const juce::String& typed)
                           {
                               const auto all = items();
                               const auto beat = parsePosition (edit, typed);
                               if (all.empty() || ! beat || ! notRecording())
                                   return;
                               auto at = std::max (0.0, *beat);
                               // A section taking its music later is dropped where it will end: its own length leaves from before it.
                               if (dynamic_cast<te::ArrangerClip*> (all.front().get()) != nullptr && storage.get (settings::sectionsMoveMusic))
                               {
                                   const auto time = all.front()->getPosition().time;
                                   const auto from = beatOf (time.getStart()), end = beatOf (time.getEnd());
                                   if (at > from)
                                       at += end - from;
                               }
                               const auto to = edit.tempoSequence.toTime (te::BeatPosition::fromBeats (at));
                               edit.getUndoManager().beginNewTransaction();
                               if (auto* section = dynamic_cast<te::ArrangerClip*> (all.front().get()))
                                   selection.selectSections (moveSections (edit, { section }, to, false, storage.get (settings::sectionsMoveMusic)));
                               else if (auto* marker = dynamic_cast<te::MarkerClip*> (all.front().get()))
                                   moveMarker (*marker, to);
                               refreshProperties();
                           });
    start = when (std::move (start), alone, 0);
    auto length = fieldRow ("arrangement.timeline.length", "Length", "The section's label, in bars or a note value; the music under it doesn't change",
                            [this, items, beatOf]
                            {
                                const auto all = items();
                                if (all.empty())
                                    return juce::String();
                                const auto range = all.front()->getPosition().time;
                                return lengthText (edit, beatOf (range.getStart()), beatOf (range.getEnd()) - beatOf (range.getStart()));
                            },
                            [this, items, beatOf] (const juce::String& typed)
                            {
                                const auto all = items();
                                auto* section = all.empty() ? nullptr : dynamic_cast<te::ArrangerClip*> (all.front().get());
                                if (section == nullptr)
                                    return;
                                const auto from = beatOf (section->getPosition().getStart());
                                if (const auto beats = parseLength (edit, from, typed); beats && *beats > 0.0)
                                {
                                    edit.getUndoManager().beginNewTransaction();
                                    resizeSection (*section, edit.tempoSequence.toTime (te::BeatPosition::fromBeats (from + *beats)), true);
                                    refreshProperties();
                                }
                            });
    length = when (std::move (length), [alone, isSection] { return alone() && isSection(); }, 0);
    auto music = settingRow (&storage, settings::sectionsMoveMusic, "arrangement.timeline.movesMusic");
    music = when (std::move (music), isSection, 0);

    return { .id = "timelineItem",
             .heading = [this, items]
             {
                 const auto all = items();
                 if (auto* marker = all.empty() ? nullptr : dynamic_cast<te::MarkerClip*> (all.front().get()))
                     return "Marker " + juce::String (marker->getMarkerID());
                 return all.size() == 1 ? juce::String ("Section") : juce::String ((int) all.size()) + " sections";
             },
             .rows = { name, colour, start, length, music },
             .shown = [this] { return selection.getTimelineItem() != nullptr; } };
}

PortalBlock ArrangementView::describeTempoMark()
{
    // A selected tempo or metre tag: its value, as double-clicking it would set it.
    const auto at = [this]
    {
        const auto mark = selection.getTempoMark();
        return edit.tempoSequence.toTime (te::BeatPosition::fromBeats (mark ? mark->beat : 0.0));
    };
    const auto isTempo = [this] { const auto mark = selection.getTempoMark(); return mark && mark->tempo; };
    const auto notRecording = [this] { return ! isAnythingRecording (edit); };
    const auto step = [this] { edit.getUndoManager().beginNewTransaction(); };

    auto tempo = wwd::rowOf (PortalRow::Kind::number, "arrangement.mark.tempo", "Tempo", "Beats a minute from here");
    tempo.min = 20.0;   // the engine's range
    tempo.max = 300.0;
    tempo.step = 0.01;
    tempo.neutral = 120.0;
    tempo.get = [this, at] { return tempoAt (edit, at()); };
    tempo.set = [this, at] (double bpm) { setTempoAt (edit, at(), bpm); refreshProperties(); };
    tempo.text = [] (double bpm) { return juce::String (bpm, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd ("."); };
    tempo.dragStarted = step;
    tempo.enabled = notRecording;

    juce::StringArray beats;
    for (int n = 1; n <= 16; ++n)
        beats.add (juce::String (n));
    auto metre = choiceRow ("arrangement.mark.metre", "Beats in a bar", "The bar's length from here; new marks count quarter notes", beats,
                            [this, at] { return signatureChangeAt (edit, at()).numerator.get() - 1; },
                            [this, at] (int i) { auto& s = signatureChangeAt (edit, at()); setSignatureAt (edit, at(), i + 1, s.denominator.get()); refreshProperties(); });
    metre.dragStarted = step;
    metre.enabled = notRecording;

    return { .id = "tempoMark",
             .heading = [this, at, isTempo]
             {
                 const auto bar = edit.tempoSequence.toBarsAndBeats (at()).bars + 1;
                 return juce::String (isTempo() ? "Tempo change, bar " : "Metre change, bar ") + juce::String (bar);
             },
             .rows = { when (std::move (tempo), isTempo, 0), when (std::move (metre), [isTempo] { return ! isTempo(); }, 0) },
             .shown = [this] { return selection.getTempoMark().has_value(); } };
}

PortalBlock ArrangementView::describeTime()
{
    const auto beatsOf = [this] { const auto time = selectedTime(); return time ? edit.tempoSequence.toBeats (*time) : te::BeatRange(); };
    // Typing a place or a length selects the clips it now touches, as dragging does.
    const auto select = [this] (double from, double to)
    {
        const auto range = selection.getRange();
        if (! range)
            return;
        from = std::max (0.0, from);
        const auto at = [this] (double beat) { return edit.tempoSequence.toTime (te::BeatPosition::fromBeats (beat)); };
        selectTime ({ at (from), at (std::max (from + 1.0 / 16.0, to)) }, range->tracks);
    };
    const auto was = std::make_shared<te::BeatRange>();
    const auto draggable = [this, beatsOf, select, was] (PortalRow row, bool whole)
    {
        row.dragStarted = [beatsOf, was] { *was = beatsOf(); };
        row.nudge = [this, select, was, whole] (int steps)
        {
            const auto from = was->getStart().inBeats(), by = std::max (steps * gridStep(), whole ? -from : -was->getLength().inBeats());
            select (from + (whole ? by : 0.0), was->getEnd().inBeats() + by);
        };
        return row;
    };
    return { .id = "time", .heading = [] { return juce::String ("Time selection"); },
             .rows = { draggable (fieldRow ("arrangement.time.start", "Start", "Where the selected stretch starts, in bars.beats.ticks; its length stays. Type it, or drag it up or down",
                                            [this, beatsOf] { return positionText (edit, beatsOf().getStart().inBeats()); },
                                            [this, beatsOf, select] (const juce::String& typed)
                                            {
                                                if (const auto beat = parsePosition (edit, typed))
                                                    select (*beat, *beat + beatsOf().getLength().inBeats());
                                            }), true),
                       beside (draggable (fieldRow ("arrangement.time.length", "Length", "How long the selected stretch is, in bars.beats.ticks or a note value like 1/4. Type it, or drag it up or down",
                                                    [this, beatsOf] { return lengthText (edit, beatsOf().getStart().inBeats(), beatsOf().getLength().inBeats()); },
                                                    [this, beatsOf, select] (const juce::String& typed)
                                                    {
                                                        const auto from = beatsOf().getStart().inBeats();
                                                        if (const auto beats = parseLength (edit, from, typed); beats && *beats > 0.0)
                                                            select (from, from + *beats);
                                                    }), false), "arrangement.time.start") },
             .shown = [this] { return selectedTime().has_value(); } };
}

PortalBlock ArrangementView::describeSong()
{
    // The tempo and metre at the playhead, as the transport bar's: they change the mark in force there.
    const auto now = [this] { return edit.getTransport().getPosition(); };
    const auto step = [this] { edit.getUndoManager().beginNewTransaction(); };
    const auto notRecording = [this] { return ! isAnythingRecording (edit); };
    const auto since = [this] (const juce::String& name, te::TimePosition start)   // which mark, when it isn't the first
    {
        const auto bar = edit.tempoSequence.toBarsAndBeats (start).bars + 1;
        return bar > 1 ? name + " (from bar " + juce::String (bar) + ")" : name;
    };
    auto tempo = rowOf (PortalRow::Kind::number, "arrangement.song.tempo", "Tempo", "The tempo at the playhead, in beats a minute: it changes the tempo mark in force there");
    tempo.min = 20.0;   // the engine's range
    tempo.max = 300.0;
    tempo.step = 0.01;
    tempo.neutral = 120.0;
    tempo.get = [this, now] { return tempoAt (edit, now()); };
    tempo.set = [this, now] (double bpm) { setTempoAt (edit, now(), bpm); refreshProperties(); };
    tempo.text = [this, now, since] (double bpm) { return since (juce::String (bpm, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd ("."), tempoChangeAt (edit, now()).getStartTime()); };
    tempo.dragStarted = step;
    tempo.enabled = notRecording;
    juce::StringArray metres;
    for (int n = 1; n <= 16; ++n)
        metres.add (juce::String (n) + "/4");
    auto metre = choiceRow ("arrangement.song.metre", "Metre", "How many beats a bar has at the playhead: it changes the metre mark in force there", metres,
                            [this, now] { const auto& s = signatureChangeAt (edit, now()); return s.denominator.get() == 4 ? s.numerator.get() - 1 : -1; },
                            [this, now] (int i) { setSignatureAt (edit, now(), i + 1, 4); refreshProperties(); });
    metre.dragStarted = step;
    metre.enabled = notRecording;
    metre.unset = "Another";   // a song from before every metre was in quarters

    const auto changed = [this] { refreshProperties(); };
    auto songRows = gridRows ("arrangement.song", edit, changed);
    songRows.push_back (tempo);
    songRows.push_back (metre);
    const auto shows = [this] (const juce::String& id, const juce::String& name, const juce::String& tip, RulerRow which)
    {
        return toggleRow ("arrangement.song." + id, name, tip, [this, which] { return showsRow (edit, which); }, [this, which] (bool on)
        {
            timeline.setRowShown (which, on);
            refreshProperties();
        });
    };
    songRows.push_back (shows ("sections", "Show sections", "The song's sections, over the bar numbers", RulerRow::sections));
    songRows.push_back (shows ("markers", "Show markers", "The song's markers, over the bar numbers", RulerRow::markers));
    songRows.push_back (shows ("tempoRow", "Show tempo", "The tempo and metre marks, over the bar numbers", RulerRow::tempo));
    songRows.push_back (toggleRow ("arrangement.song.keepMain", "Keep Main in view", "Main's row stays at the bottom while the tracks scroll",
                               [this] { return pinsMain (edit); }, [this] (bool on) { setPinsMain (edit, on); refreshProperties(); }));
    return { .id = "song", .heading = [] { return juce::String ("Song"); }, .rows = std::move (songRows), .shown = {}, .tip = "Saved with this song" };
}

PortalRow ArrangementView::trackHeightRow()
{
    const SeveralRows<te::Track::Ptr> every { edit, [this]
                                              {
                                                  std::vector<te::Track::Ptr> all;
                                                  for (auto* track : te::getAudioTracks (edit))
                                                      all.push_back (track);
                                                  return all;
                                              }, [this] { refreshProperties(); } };
    auto row = every.number ("arrangement.view.trackHeight", "Track height", "Every track's row, 0 as the theme has it; drag a track's bottom edge for one alone. Saved with this song",
                             { 0.0, 360.0 }, 1.0, 0.0,   // heightOf keeps to the theme's limits
                             [] (const te::Track::Ptr& track) { return (double) trackHeight (*track); }, [] (const te::Track::Ptr& track, double v) { setTrackHeight (*track, juce::roundToInt (v)); });
    row.text = automaticAtZero;
    row.enabled = [this] { return ! te::getAudioTracks (edit).isEmpty(); };
    return row;
}
} // namespace wwd
