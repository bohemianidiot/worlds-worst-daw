#pragma once

#include "AudioEngine.h"
#include <optional>

namespace wwd
{
/** The song's tempo map (docs/systems/timeline.md): tempo changes are steps at whole beats, time-signature changes sit at
    bar starts, and a beat is a quarter note in every new signature (x/4 only, timeline.md decision 5). Every edit that changes
    where beats fall keeps clips, automation, markers, sections and the loop on their bars (decision 1). Each edit joins
    the caller's undo step and applies the map at once (applyTempoMap), so playback and the next read see it. */

/** The tempo playing at `time`, and the change in effect there (the first one before bar 2). */
double tempoAt (const te::Edit&, te::TimePosition);
te::TempoSetting& tempoChangeAt (const te::Edit&, te::TimePosition);

/** Sets the tempo of the change in effect at `time` (20–300 BPM: Tracktion's range). */
void setTempoAt (te::Edit&, te::TimePosition, double bpm);

/** A tempo change at the whole beat nearest `time`, starting at the tempo already playing there; the one already there
    if there is one. */
te::TempoSetting& addTempoChange (te::Edit&, te::TimePosition);

/** Moves a change (not the first) to the whole beat nearest `time`, kept between its neighbours. */
void moveTempoChange (te::TempoSetting&, te::TimePosition);

/** Removes a change (not the first: it does nothing then). */
void removeTempoChange (te::TempoSetting&);

/** A place in the song as bars, beats and ticks (960 to a beat), counted from 1: "5.1.000"; and a typed one ("5", "5.3",
    "5.3.480") as song beats. */
juce::String positionText (const te::Edit&, double songBeat);
std::optional<double> parsePosition (const te::Edit&, const juce::String&);
/** A length in bars, beats and ticks, in the signature at `songBeat`: "2.0.000" is two bars. Typed: "2" (bars), "0.2" (two
    beats), "1.2.240", or a note value ("1/4"). */
juce::String lengthText (const te::Edit&, double songBeat, double beats);
std::optional<double> parseLength (const te::Edit&, double songBeat, const juce::String&);

/** The signature in effect at `time`, and its change. */
te::TimeSigSetting& signatureChangeAt (const te::Edit&, te::TimePosition);

/** Sets the change in effect at `time` to numerator (1–16) / denominator; denominator 0 keeps its own (x/4 for every new
    one; a song from before 9.3 may hold another). */
void setSignatureAt (te::Edit&, te::TimePosition, int numerator, int denominator = 0);

/** A signature change at the bar start nearest `time`, with the top number already in effect there over 4 (decision 5);
    the one already there if there is one. */
te::TimeSigSetting& addSignatureChange (te::Edit&, te::TimePosition);

/** Moves a change (not the first) to the nearest bar line of the signature before it, at least a bar after that one
    and a bar of its own before the next. */
void moveSignatureChange (te::TimeSigSetting&, te::TimePosition);

/** Removes a change (not the first: it does nothing then). */
void removeSignatureChange (te::TimeSigSetting&);

/** The start of the bar `time` is in, and the bar start nearest it. */
te::TimePosition barStart (const te::Edit&, te::TimePosition);
te::TimePosition nearestBar (const te::Edit&, te::TimePosition);

/** Markers (timeline.md "Markers"): Tracktion's marker clips on the song's marker track, numbered from 1, on their bar
    when the tempo changes. Only a marker's start matters (the clip is a bar long because Tracktion's are). */
te::MarkerClip* addMarker (te::Edit&, te::TimePosition);     // the lowest free number, no name; nullptr if one is there
std::vector<te::MarkerClip*> markers (te::Edit&);            // in time order
te::MarkerClip* markerNumbered (te::Edit&, int number);
te::MarkerClip* nextMarker (te::Edit&, te::TimePosition);     // the first one after `time`, or nullptr
te::MarkerClip* previousMarker (te::Edit&, te::TimePosition); // the last one before `time`, or nullptr
void moveMarker (te::MarkerClip&, te::TimePosition);   // not onto another marker: it stays put then

/** Sections (timeline.md "Sections"): Tracktion's arranger clips on the song's arranger track, on whole bars, never
    overlapping. Each returns the section made, or nullptr where there's no room. */
te::ArrangerClip* addSection (te::Edit&, te::TimePosition, int bars = 8, bool numbered = false);   // from the bar `time` is in, cut at the next one
te::ArrangerClip* addSection (te::Edit&, te::TimeRange, bool numbered = false);   // over the bars the range touches, cut at its neighbours
std::optional<te::TimeRange> sectionRange (te::Edit&, te::TimeRange);   // where that one would go; nothing inside another
std::vector<te::ArrangerClip*> sections (te::Edit&);          // in time order
te::ArrangerClip* sectionAt (te::Edit&, te::TimePosition);

/** Moves a section's start (or, with `end`, its end) to the bar line nearest `edge`, keeping it at least a bar long and
    off its neighbours. Only the label changes, never the music under it. */
void resizeSection (te::ArrangerClip&, te::TimePosition edge, bool end);

/** The name list a new section takes its name from (DRAFT, taste item 2), and the next one for this song: from the list,
    or (`numbered`) "Section N". */
extern const juce::StringArray sectionNames;
juce::String nextSectionName (te::Edit&, bool numbered = false);

/** A section's colour as an index into the track palette: its own if one was picked, else one picked by its name, so
    every chorus looks alike. The caller wraps it to the palette's size. */
int sectionColourIndex (const te::ArrangerClip&);

/** Reorders the song (decision 3): the section and everything in it (clips on every track, cut at its edges; automation
    on every lane, its value kept at each edge; markers) moves to the bar line `to`, and the music between closes up
    behind it, so the song keeps its length. With `copy`, a copy goes in at `to` and everything from there on moves later
    by its length. `to` is a place in the song as it is now, taken to sectionDropAt; it marks where the section is
    inserted (moving later, it ends there). Clips keep their bars, content and length in beats wherever they land
    (unwarped audio its seconds); tempo and signature changes stay put. Returns the section moved, or its copy; the
    original unchanged when `to` is inside it. Joins the caller's undo step. */
te::ArrangerClip* moveSection (te::ArrangerClip&, te::TimePosition to, bool copy);

/** The same for several at once: they're lifted out and put back together at `to`, in the song's order, and the rest keeps
    its order around them. Without `withMusic` only the labels move (or are copied), each as far from the first as it
    stood (each cut at the next section that stays), and nothing under them; nothing happens unless each has a place.
    Returns the sections moved, or the copies (the ones given when nothing happened). */
std::vector<te::ArrangerClip*> moveSections (te::Edit&, std::vector<te::ArrangerClip*>, te::TimePosition to, bool copy, bool withMusic = true);

/** Puts empty time, as long as a range, in at its start: everything from there on moves later, on every track, with the
    automation, takes, markers, sections, tempo and signature changes. A section it falls inside grows. */
void insertTime (te::Edit&, te::TimeRange);
/** Takes a range out of the whole song, and all in it: everything after it closes up. The tempo and the metre after it
    stay as they were there. */
void deleteTime (te::Edit&, te::TimeRange);

/** Where a section dropped at `time` goes in: the nearest bar line, or, if that's inside another section, that
    section's nearer edge, so sections never overlap. */
te::TimePosition sectionDropAt (te::Edit&, const std::vector<te::ArrangerClip*>& moving, te::TimePosition);

/** The section starting after `time`, or the last starting before it; nullptr when there's none. */
te::ArrangerClip* nextSection (te::Edit&, te::TimePosition);
te::ArrangerClip* previousSection (te::Edit&, te::TimePosition);

/** Loop this section (or these): the loop from the first one's start to the last one's end, and Loop on. */
void loopSections (const std::vector<te::ArrangerClip*>&);

/** A marker's or a section's colour from the theme's track palette, picked in its Colour menu; none means its default
    (a marker's: the accent). Our property `paletteColour`, as on tracks; undoable. */
std::optional<int> paletteColour (const te::Clip&);
void setPaletteColour (te::Clip&, std::optional<int>);

/** The ruler's rows over the bar numbers (timeline.md "The ruler's rows"), top to bottom, and which show: those
    with something in them, unless hidden, and an empty one that was opened by hand. Saved with the song as our property
    `rulerRows` on the Edit (not undoable, like the grid). */
enum class RulerRow { sections, markers, tempo };
constexpr RulerRow rulerRows[] { RulerRow::sections, RulerRow::markers, RulerRow::tempo };
bool showsRow (te::Edit&, RulerRow);
std::optional<RulerRow> rowOf (const te::Clip*);   // a marker's or a section's row; none for anything else
void showRow (te::Edit&, RulerRow, bool shown, bool evenEmpty = false);   // evenEmpty: opened by hand

/** Whether Main's row stays at the bottom of the arrangement while the tracks scroll (automation.md); saved with the song
    as our property `mainScrolls` (not undoable, like the ruler's rows). It does unless turned off. */
bool pinsMain (const te::Edit&);
void setPinsMain (te::Edit&, bool);

/** Rebuilds the tempo map from the song now, rather than on the next message-loop pass, so nothing reads or plays a
    stale one (the flaky click test: a queued rebuild landing mid-render). */
void applyTempoMap (te::Edit&);
} // namespace wwd
