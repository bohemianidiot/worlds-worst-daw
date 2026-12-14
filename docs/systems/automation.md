# Automation (roadmap 9.1–9.2)

Status: **Draft by Claude**, 2026-12-13, written and built in one session (CLAUDE.md "Session start"). Taste items are marked DRAFT and listed at the end.

## Purpose
A song needs things to change over time: Main fading out, a filter opening into the chorus, a vocal riding up in the bridge, a pan moving across. Until now every parameter held one value for the whole song, so Stephen couldn't finish a mix without bouncing and editing audio by hand. Automation lanes let him **draw** those changes under a track for volume, pan and any device or plugin parameter (9.1), and **record** them by moving a knob, a fader or a KeyLab control while the song plays (9.2). His partner, from Ableton and FL, expects both. The lane is also the shape that MIDI controller lanes and note expressions (9.4) and modulation (15.x) reuse, so it's designed once here.

## Pillars served
- **6, Pro Tools-grade mixing:** write, touch and latch modes, automation per parameter under its track, thinned recordings.
- **2, one device ecosystem:** every parameter (stock, plugin, fader, pan, send) automates the same way, through Tracktion's `AutomatableParameter`, which is also what MIDI learn and modulation use.
- **9, customisable:** which lanes show, and each track's write mode, are the user's; defaults are DRAFT.
- **5:** the arrangement is the canvas the lanes live in.

## Prior art
Research 2026-12-13 (a handful of searches; behaviour only). Sources: Ableton Live 12 manual ch. 25 "Automation and Editing Envelopes" and ch. 26 "Clip Envelopes"; Sound on Sound "Write Lines", "Pro Tools: Creative Automation", "Automation in Action" (Reaper); Pro Tools Expert "Pro Tools automation, everything you need to know"; PT Access ch. 19; Bitwig user guide ch. 9 "Automation" and Bitwig 6 reviews (MusicRadar, Sound on Sound, Tape Op); Image-Line's FL Studio manual "Automation & recording" and "Automation clips"; Apple's Logic Pro guide "Track automation vs region automation"; reaper.blog "Moving automation with items" and "Automation transitions"; the Cockos wiki "Advanced automation".

- **Pro Tools** (Stephen's DAW; the reference for mixing automation). Each track's view switches between its clips and any automated parameter, and extra lanes open under the track for more. Modes per track: **Off** (ignore), **Read** (play it back), **Write** (overwrite from Play to Stop: "the bulldozer", rarely used), **Touch** (write only while a control is held; on release it returns to what was there), **Latch** (write from the first touch until Stop, holding the last value), and in Ultimate **Touch/Latch** and **Trim** (a relative offset on top). After each pass recorded data is **thinned** ("Smooth and Thin Data After Pass", default "Some"). Write to selection/end fills a range with the current value. Praised: touch and latch are the fastest way to ride a mix; automation is per track, separate from clips. Complaints: Write mode wipes things by accident; dense recorded data is hard to edit until thinned; Trim is missing from the cheaper tiers.
- **Ableton Live** (his partner's DAW). Arrangement automation sits on lanes under the track (a chooser per lane picks device and parameter; *Show automation* from a control's right-click). Click a line segment to add a point; drag a point or a segment to move it; **Alt-drag a segment to curve it** (Live 11+); right-click a point for *Edit Value*; points snap to the grid. **Touching an automated control overrides it**: the lane goes grey, the control's LED goes dark, and a **Re-Enable Automation** button lights in the Control Bar. Session clips have clip envelopes (automation inside the clip, moving with it); arrangement clips have only modulation envelopes. Praised: fast drawing, curves, the override is safe. Complaints: people don't notice the override and wonder why automation "stopped working"; lanes clutter the arrangement.
- **FL Studio.** Automation is its own **automation clip** in the Playlist (a clip whose content is a curve), placed and moved like any clip; recorded movements land in a pattern's event data and can be turned into an automation clip. Praised: automation can be copied and reused as clips. Complaints: the curve lives away from the track it changes; one clip per parameter crowds the Playlist.
- **Bitwig Studio.** Lanes under the track; clip automation (moves with the clip) and track automation both exist; note expressions are per-note lanes in the editor; Bitwig 6 made automation central (editing several lanes at once, a "spray can" tool). Complaints from users: more steps to manage lanes in 6.
- **Reaper.** Envelopes per track and per plugin, shown as lanes or over the media; **automation items** (reusable, loopable pieces of envelope, like FL's clips); modes Trim/Read, Read, Touch, Latch, Latch Preview, Write; a **transition time** that glides from recorded data back into the existing curve; a toolbar toggle **"envelope points move with media items"**. Praised: depth and control; Latch Preview (try a value, then punch it in). Complaints: many options to learn.
- **Logic Pro and Cubase.** Track automation on lanes under the track; Logic also has **region automation** that moves with its region and wins over track automation; modes Read/Touch/Latch/Write (+ Trim in Logic). Cubase's Note Expression are per-note curves in the Key Editor.

**What makes automation work, at its most basic:** a curve per parameter over song time; points you can add, move, delete and select in ranges, snapped to the grid; segments you can curve; playback that follows the curve exactly, in export too; a visible sign on the control that it's automated; a defined answer to "what happens when I touch an automated knob"; undo per edit; and record modes so a knob ride becomes a curve. Everything else (trim, automation items, clip envelopes, write-to-selection) builds on that.

**Borrowed:** lanes under the track with a parameter chooser and *Show automation* on every control's right-click (Live, Pro Tools, Bitwig); curved segments by dragging a segment with Alt (Live); grid snapping with Alt to move freely (our editing rule); Read / Touch / Latch / Write per track with thinning after the pass (Pro Tools, Logic, Reaper; Tracktion implements these modes and the thinning, so we don't build them twice); automation lives on the track, not in clips, for 9.1 (Pro Tools, Live's arrangement, Cubase, Logic's track automation). **Not borrowed (yet):** Trim mode and Latch Preview (later, if wanted); FL's and Reaper's automation clips/items (a second container for curves; clip-relative lanes cover the "moves with the clip" need later); Live's override button (we use Pro Tools' Read rule, below: taste item 3); "points move with clips" (Reaper's toggle, Pro Tools' "automation follows edit"): DRAFT off, logged as later.

## Behaviour

### Lanes (9.1)
- **A track's automation opens under it.** Each track header has an **A** toggle (DRAFT) beside R M S I. On: the track's lanes show as rows under its clips, each `size.automationLane` tall (DRAFT 56), with a slim header in the header column. Off: hidden (the points stay and play). The A shows lit while open, and carries a small record-coloured dot while the track's mode writes (Touch, Latch or Write). Right-click it, the track header, any lane header or Main's header for the mode.
- **Which lanes:** the first time a track's automation opens, it shows every parameter with points, or **Volume** if none has any. Each lane header has the parameter's name as a button (click: choose another parameter for this lane), **On** (off = the lane is kept but not played: Pro Tools' Off, Tracktion's curve bypass; an undo step), **+** (a lane below this one for the next parameter that hasn't one) and **x** (hide the lane; its points stay). The A toggle, the header's right-click *Show automation* and the action `track.showAutomation` (on the selected track) open and close a track's lanes; lanes that open scroll into view.
- **The chooser** lists Volume, Pan and each send's level (*Send: Reverb*), then a submenu per device in chain order with the parameters its card shows (a stock device's all, a plugin's pinned ones) and any others that already have points; a parameter with points has a tick. Main's lanes list Main's Volume and Pan and its mastering devices.
- **Show automation** on every control's right-click menu (knobs, faders, the pan knob: `showParameterMenu`) opens that track's lanes with a lane for that parameter, and scrolls it into view (when they open). For a plugin parameter not yet pinned, touch it in the plugin's window (which pins it, devices.md) and it's in the chooser.
- **Main** gets a row at the bottom of the arrangement (Live's place), with a header reading *Main* and only the A toggle; its row holds no clips, only its lanes.
- Which lanes are shown, and whether each track's are open, **save with the song** (like the grid: a mix reopens as you left it); they're view choices, so they're **not undo steps**.

### Drawing and editing points (9.1)
A lane draws its curve across the song from the first point to the last (flat before the first and after the last) as a line in the `automation` style; points are small squares on it. With no points the lane shows a faint flat line at the parameter's current value.
- **Double-click** in a lane: a new point there (time snapped to the grid, Alt free), at the mouse's height. Double-click a point: delete it. Double-click a curved segment: straighten it. (Click selects, double-click draws: the arrangement's and Notes panel's rule.)
- **Click** a point: select it alone. **Ctrl-click**: add or remove it. **Drag on empty lane space**: a selection box over the points it covers (Ctrl keeps the ones selected). Clicking empty lane space without dragging clears the selection and moves the playhead, like the clip lanes.
- **Drag a point** (or any selected point): every selected point moves by the same time (snapped, Alt free) and value; a point can't pass its neighbours that aren't selected; **Ctrl** for fine value moves (a tenth). While dragging, the value shows beside the mouse as the parameter spells it (`-6.0 dB`, `L 30`).
- **Drag a segment** up or down: both its points move together. **Alt-drag a segment** curves it (up bends it one way, down the other; Tracktion's curve −0.5…0.5, DRAFT range).
- Hovering a point or segment shows its value and time in the tooltip.
- **Selecting points** clears the selected clips and the reverse: the arrangement has one selection at a time. Points are selected in one lane at a time (DRAFT).
- **Edit actions with the Arrangement focused** act on the selected points when there are any, otherwise on clips (actions.md): **Delete** removes them; **Select all** selects every point in the lane last clicked; **Copy / Cut** copy them (times relative to the first); **Paste** puts them at the playhead in the lane last clicked, replacing that lane's points over the pasted range; **Duplicate** repeats them right after the last. Each is one undo step.
- **Undo** takes back each add, move, curve, delete, paste and lane on/off as one step. Showing or hiding lanes isn't undone.
- Clips moved, copied or deleted don't take track automation with them (DRAFT; Pro Tools' "automation follows edit" and Reaper's toggle are later).

### Playback and controls (9.1)
- Playback follows the lanes (Tracktion reads every curve that's on), in the song, in export, in stems and on loop.
- **A control with automation shows it:** knobs, faders and the pan knob draw a small mark in the `automation` colour (DRAFT: a dot at the control's bottom-left; the MIDI-learn dot stays top-right in the accent), and follow the curve as it plays.
- **Touching an automated control in Read** (taste item 3, DRAFT: Pro Tools' rule): the control moves while held, and the lane takes it back as playback goes on (stopped, it plays the lane's value at the playhead again when Play starts). Nothing is written; to change automation, draw it or use a writing mode. Not Live's override (no Re-Enable button), because Touch and Latch (9.2) give the same freedom deliberately.

### Recording automation (9.2)
- **Each track has a mode** (Tracktion's per-track mode, saved with the song): **Read** (default), **Touch**, **Latch**, **Write**. Set it from the A toggle's right-click, the track header's right-click (*Automation mode ▸*), or each lane header's right-click; Main's header and A toggle have it too. A track whose mode writes shows a small dot in the record colour on its A toggle, lanes open or not (DRAFT; the lit toggle's own text colour belongs to the theme, so the letter can't carry it).
- While playing, moving a control on a track in **Touch** writes from when you grab it until you let go, holds what you left it at to the release, then glides back to the lane as it was over **250 ms** (DRAFT; Pro Tools' AutoMatch, Logic's and Cubase's return time). Stopping while still holding ends the pass with a cut back to the lane at the stop point. **Latch** writes from the first move until Stop, holding the last value. **Write** writes every control on the track from Play, and after the first pass the track drops to Latch so a second pass doesn't wipe it (Tracktion's rule, as in Pro Tools' "after write pass, switch to Latch").
- **What writes:** any control's move: a knob or fader dragged with the mouse, a value typed, a wheel, and a **KeyLab control mapped with MIDI learn** (a controller has no "let go", so Touch ends it after a short pause; Tracktion's timer).
- Recorded passes are **thinned** after each punch-out (Tracktion's simplify: points closer than 10 ms or 0.2% of the range are merged). The new points replace what was there in the time written.
- **Undo** takes back a touch (from grab to release) as one step; a latch or write pass from a controller is one step per pass.
- Recording automation doesn't need the record button or an armed track (Pro Tools, Live: automation is written whenever the mode writes and the song plays).

### Customisation (pillar 9, DRAFT)
- Which lanes show and their order: the user's, saved per song. Each track's mode: the user's, per track.
- Default mode for new tracks (Read), the lane height (`size.automationLane`), Touch's return time (250 ms), curve range and thinning amount: theme token or code for now; a setting when someone asks (Pro Tools' thinning preference is the model).

### The lane shape that controller lanes and note expressions reuse
A lane is **a curve of values over a time range, drawn in a row, edited with the gestures above**, with an origin: the song (track automation, 9.1) or a clip's start (clip-relative: a clip's pitch bend, mod wheel or CC, and later clip automation, moving with the clip), or a note (note expressions, 9.4). The engine side is one set of point edits (`src/engine/Automation.h`: add, move, curve, delete, copy, paste over a range) and the UI one lane painter and gesture handler, so 9.4's controller lanes in the Notes panel and note expressions are a new *source* for the same lane, not a second editor. **Controller lanes don't ship in 9.1** (decided here): pitch bend and mod wheel are MIDI events inside clips, so they belong in the Notes panel under the piano roll beside velocity, which 9.4 rebuilds; shipping them now would mean building that panel's lane layout twice.

## Connections
| Shared system | Lanes and points | Track automation mode | Automated mark on controls |
|---|---|---|---|
| **Named actions** | Delete, Select all, Cut, Copy, Paste, Duplicate act on selected points through the Arrangement's handlers (points first, else clips). Showing a parameter's lane is a menu item on its control (it acts on the thing under the mouse, no selection: actions.md's rule for arguments). New action: `track.showAutomation` *Show automation* (toggles the selected track's lanes; app handler, on the selection; in the track header's right-click). | Picking a mode is a value (actions.md: values aren't actions); menu items. | n/a |
| **Styles** | New element `arrangement/automation` (*Automation lane*, part `clip`: line, points, fill). New roles `automation.line`, `automation.point`, `automation.off` in every theme (Graphite DRAFT). Lane rows use the track lane's fill and divider; lane headers are `arrangement/header`. Selection uses `paintSelection` / the accent. Size token `size.automationLane`. | The A toggle uses the header's toggle buttons; its writing colour is `roles.stateRecord`. | `roles.automation.line`, drawn by the controls' own painter; listed in theme-engine.md. |
| **Undo** | Every point edit and a lane's on/off is one step; showing, hiding and choosing lanes isn't. | Mode change is one step (Tracktion's property with the undo manager). | n/a |
| **Saving** | Points: Tracktion's `AUTOMATIONCURVE` inside each plugin's state (song). Shown lanes and open state: our track properties `wwdLanes` (`<pluginID>:<paramID>|…`) and `wwdLanesOpen` (song; view state that the mix needs back, like `grid`). Older songs have neither: closed, nothing shown. Round-trip tested. | `automationMode` on the track (song). | Derived. |
| **Focus and selection** | Points are selection state in `Selection` (session, not saved), exclusive with clips; the Arrangement panel's focus routes the Edit actions. Points selected in one lane at a time. | n/a | n/a |
| **Parameters** | Every lane is an `AutomatableParameter`: volume and pan (the fader's), sends, stock and plugin parameters. | Tracktion's record manager writes any parameter whose track's mode writes. | Every parameter control (Knob, strip fader, pan, send level). |
| **Routing and solo** | Automation changes the parameter, so the sound follows mute, solo and routing as before; export and stems render it (Tracktion renders with curves). | n/a | n/a |
| **Mac** | No OS code; Alt = Option, Ctrl = Cmd as elsewhere. | — | — |

## Not covered
- Trim mode, Latch Preview, Write to selection/end, Off as a mode (lanes have their own on/off).
- Clip automation and "points move with clips"; FL-style automation clips.
- Controller lanes (pitch bend, mod wheel, CC) and note expressions: 9.4, on this lane design.
- Editing several lanes at once; points selected across lanes.
- The automated mark on send levels (their small dial has no overlay yet) and the plugin's own window.
- Reordering lanes by dragging.
- Settings for thinning amount, glide time, curve range, default mode.
- Automation of tempo (9.3); modulation sources (15.x); control surfaces.

## Tests
- **Round trip:** a song with points on a Utility gain, Main volume, a track pan, a curved segment, a bypassed lane, shown lanes and a track in Latch saves and reopens with all of them.
- **Playback values:** at a point the parameter plays the point's value; halfway along a straight segment, halfway between; on a curved segment, bent the right way; before the first point the first value, after the last the last; a bypassed lane leaves the parameter alone. Rendered: a volume lane from 0 dB to −inf over a bar fades a constant tone in the export.
- **Point edits** (engine): add snaps, move keeps order and doesn't pass neighbours, delete, curve, copy/paste over a range replaces points there, duplicate lands after the last; each is one undo step and undo restores the curve exactly.
- **Actions:** with points selected the Arrangement's Delete/Copy/Paste act on points, otherwise clips. Checked in the app, not by an automated test (the routing lives in `ArrangementView`, which the tests don't build); the engine edits under them are tested above.
- **Selection:** clips and points are exclusive; a point count change from outside (undo, redo, a recording) drops the selected points; clicking another track drops its lane.
- **Recording:** in Touch, a gesture during playback writes points only between grab and release and the curve outside is unchanged; in Latch, the last value holds to Stop; in Write, the pass writes from Play and the track becomes Latch after; in Read nothing is written; a MIDI-mapped controller writes in Touch.
- Existing tests stay green (`.\build.ps1 -Test`).
- **Playtest (Stephen):** draw a fade-out on Main, a filter sweep on Vital (pin its cutoff by touching it in Vital's window, then *Show automation*), and a pan; then set a track to Touch and ride a KeyLab knob mapped with MIDI learn while it plays; save, reopen, export and listen.

## Taste items (DRAFT)
1. **How lanes look and open:** an **A** toggle in the track header opens lanes as rows under the track, 56 px each, with a name button, on/off and ✕ per lane and + Lane at the end; Main as a row at the bottom.
2. **How an automated control shows it:** a small dot in the automation colour at its bottom-left, and it moves with the curve.
3. **Touching an automated control in Read:** it moves while held and the lane takes it back (Pro Tools), rather than Live's override with a Re-Enable button.
4. **Curves:** Alt-drag a segment (Live), double-click to straighten.
5. **Clips moved don't take automation with them** (Live's arrangement, Pro Tools' default off in some setups); a toggle later.
6. **Write drops to Latch after a pass.**

## Technical design
- `src/engine/Automation.{h,cpp}`: lanes by id (`<plugin item ID>:<parameter ID>`), which a track shows (`wwdLanes`, `wwdLanesOpen` on the track's state, no undo), and point edits on Tracktion's `AutomationCurve` (values in the parameter's range; the lane draws them through `valueRange.convertTo0to1`). Moves set times and values in place, clamped so points keep their order (indices stay valid through a drag); a drag remembers the curve as it began and applies the whole offset each step. `bendSegment` probes which way Tracktion's curve value bends the segment (it depends on the slope) so up always raises the middle. Lane on/off writes the curve's `bypass` through the undo manager (Tracktion's own setter skips it).
- `Selection` holds the lane last clicked, its selected point indices and the lane's point count when they were picked, exclusive with clips; if the count changes from outside (undo, redo, recording), the indices would point at other points, so they drop.
- Recording uses Tracktion's **v2 record manager** (`EngineBehaviour::enableExperimentalAutomation`, on in the app and tests): v1 has no Touch, Latch or Write. Its own glide stays 0. v2 holds a released Touch at its last value and ramps to the lane's next point, so `AutomationPasses` (one per song) listens to every parameter's recording status: it copies the curve when Touch recording starts and, on a release while playing, holds the value to the release point and puts the old value back 250 ms later. It also starts a new undo step at each Play, so a pass is its own step.
- `ArrangementView` lays out rows (each track, its open lanes; Main and its lanes after the tracks) with headers to match (`TrackHeader` with A, `MainHeader`, `LaneHeader`); clip rows keep their old geometry through `trackTop`/`trackAt`, which skip lane rows. Lanes are drawn after clips, inside the lanes' clip region.
- Tracktion builds a curve's playback on a 10 ms timer after it changes (tests call `updateStream()`).

## Steps
- **9.1** Lanes under tracks and Main; draw, select, move, curve and delete points; actions; the automated mark; save and playback.
- **9.2** Per-track modes (Read, Touch, Latch, Write) set from the header and lanes; recording from controls and MIDI-mapped controllers; thinning; one undo step per touch.
