#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** The song's tempo map (docs/systems/timeline.md): tempo changes are steps at whole beats, time-signature changes sit at
    bar starts, and a beat is always a quarter note (x/4 signatures only, timeline.md decision 5). Every edit that changes
    where beats fall keeps clips, automation, markers, sections and the loop on their bars (decision 1). Each edit joins
    the caller's undo step and applies the map at once (applyTempoMap), so playback and the next read see it. */

/** The tempo playing at `time`, and the change in effect there (the first one before bar 2). */
double tempoAt (const te::Edit&, te::TimePosition);
te::TempoSetting& tempoChangeAt (const te::Edit&, te::TimePosition);

/** Sets the tempo of the change in effect at `time` (20–999 BPM). */
void setTempoAt (te::Edit&, te::TimePosition, double bpm);

/** A tempo change at the whole beat nearest `time`, starting at the tempo already playing there; the one already there
    if there is one. */
te::TempoSetting& addTempoChange (te::Edit&, te::TimePosition);

/** Moves a change (not the first) to the whole beat nearest `time`, kept between its neighbours. */
void moveTempoChange (te::TempoSetting&, te::TimePosition);

/** Removes a change (not the first: it does nothing then). */
void removeTempoChange (te::TempoSetting&);

/** The signature in effect at `time`, and its change. */
te::TimeSigSetting& signatureChangeAt (const te::Edit&, te::TimePosition);

/** Sets the change in effect at `time` to numerator/4 (1–16). */
void setSignatureAt (te::Edit&, te::TimePosition, int numerator);

/** A signature change at the bar start nearest `time`, with the signature already in effect there; the one already
    there if there is one. */
te::TimeSigSetting& addSignatureChange (te::Edit&, te::TimePosition);

/** Moves a change (not the first) to the bar start nearest `time`, kept between its neighbours. */
void moveSignatureChange (te::TimeSigSetting&, te::TimePosition);

/** Removes a change (not the first: it does nothing then). */
void removeSignatureChange (te::TimeSigSetting&);

/** The start of the bar `time` is in, and the bar start nearest it. */
te::TimePosition barStart (const te::Edit&, te::TimePosition);
te::TimePosition nearestBar (const te::Edit&, te::TimePosition);

/** Rebuilds the tempo map from the song now, rather than on the next message-loop pass, so nothing reads or plays a
    stale one (the flaky click test: a queued rebuild landing mid-render). */
void applyTempoMap (te::Edit&);
} // namespace wwd
