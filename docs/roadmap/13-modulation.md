# M13 — Modulation and racks

**Status:** built 2026-12-23 (overnight), waiting for its playtest · **Needs:** [M11](11-every-piece.md) (devices in every category to modulate and rack), the automation lane design (9.1) · **Feeds:** [14 The look](14-look.md) (knobs show modulation rings), [16](16-effects.md), [19](19-instruments.md) (deep devices built on it), [17 Beat II](17-beat-2.md) (racks hold beat rows).

**Goal, in plain words:** pillar 2's "one device ecosystem": any LFO, envelope, macro or controller drags onto any parameter, stock or plugin, and chains save as racks with macros. Built before the device look so the look is designed with modulation in it, and before the deep devices so they're built on it.

**Pillars:** 2, 3, 9.

## Steps
- [x] 13.1 LFO and envelope sources; drag onto any parameter with amount and polarity; a modulation ring on the knob. Any source (LFO, pedal, knob, the mouse, a drawn lane) can drive any target (was 15.1). `[F]`
- [x] 13.2 **Racks with macros:** saved and nested device chains, macros on the rack, modulating third-party plugin parameters (was 10.5 + 15.2). Racks are designed to hold beat rows, so per-row effects ([17](17-beat-2.md)) don't need a second design.
- [x] 13.3 **Notes that move** (pitch lines, note-lines.md; per-note attack, release, decay, pressure and timbre, and sources driving them, are left, see its Not covered): per-note expressions (attack, release, decay; what Bitwig and Cubase call note expressions, and MPE) and pitch modulation of MIDI, on 9.1's lane design and 13.1's sources (moved from 9.4).
- [x] 13.4 The MIDI controller as a modulation source (was 15.3).

## Backlog
- **Pitch automation for MIDI, open to any source** (2026-12-14): the same target can be driven by a drawn lane, an LFO, a pedal, a knob or the mouse; 9.4 builds the drawn half, so this spec checks 9.4's and the other way round. *Spec gap, L.* → 13.1, 13.3.
- **Per-note pitch is the one he wants** (9.4 playtest, 2026-12-16): drawing a pitch curve on one or two notes so they glide into each other, not the channel's pitch wheel, which bends every note at once (9.4c built that lane). Keep the two apart on screen. *Confirmation of 13.3's scope.* → 13.3.
- **Per-note pitch the way Live does it** (Stephen, 2026-12-17): he found what he meant by per-note pitch bending: Live's per-note expression editing (added with MPE in Live 11), where each note in the piano roll gets its own pitch line with points, edited like automation. Emulate that behaviour. *Confirmation and prior art for 13.3, L.* → 13.3.
- **Every amount can be driven** (Stephen, 2026-12-17): the operations panel's amounts (velocity add and spread, humanize, the groove's amount and even which groove) and the lanes are targets like any knob: an LFO, a random source or a sequencer plugs into them with an amount and polarity (his comparison: Vital's modulation amount, both ways and biased). The note operations then become small effects with inputs. Ties to the pitch edit "everything connects" (inbox.md). *Spec gap, L.* → 13.1. *Built 2026-12-24, to playtest (push 2 J) for the adjustments' and the groove's amounts; left: which groove, and the controller lanes as targets.*
- **Per-note settings** (8.x playtest): a selected note carries its own envelope-like settings, chance and more, shown for the selected notes in the panel. Chance and pitch came with beats (9.0b), release velocity is 9.4. *Spec gap, L.* → 13.3.
- **Racks should hold beat rows** (Checkpoint 1). *Design note.* → 13.2.
- **A vector pen for curve lanes** (Stephen, 2026-12-16, from 9.R): shape an automation or controller line like a vector in a drawing app: each point gets arms ending in knobs (one each side, one at the ends), and dragging a knob aims and stretches the curve, so one or two points make a shape that today takes many small ones. Needs our own curve model (Tracktion's curve has one bend per line) and, for track automation, a dense run of points written for playback; controller lanes already play through our maths. Belongs with 13.1's drawn-lane source and 13.3's note expressions, which need the same model. Prior art in 09-automate.md (9.R research: Reaper's direct slope drag, Bitwig, Logic, Live one control per line; Cubase users asking for Béziers). **His answer after 9.8 (2026-12-17):** the stronger bend "feels good"; let it go all the way to a hard corner (9.9 i), and "ignore the Bézier curve and just stick with this for now". So the vector pen is no longer pressing: keep it here as an idea, not a planned step, unless he asks again. *Change of mind, L.* → no step for now.
- **A source sent to Main while a jam records** (session J, 2026-12-24): the jam's clips let go of it, because what the jam played names the source as it was. They should take it along. *Bug, S.*
- **Test still missing from session J** (2026-12-24): the pass shown in the Notes panel holding while a menu is open and just after. *S.*
- *Measured 2026-12-24 in the optimised build* (demo song, 44.1 kHz, 480 samples; `--snapshot=<folder> --screens=load` writes it to frames.txt): CPU 1.9% stopped, 2.8% with the arrangement playing, 2.8% with the grid playing (91% seen once was a Debug build). 1,000 notes draw in 9 ms a frame, swung and driven in 11 ms (worst 15), and take 6 ms to work out. Nothing to fix.

- *(built 2026-12-23, to playtest, push 2 session E)* **Rack commands are mouse-only** (review, 2026-12-23; adding a source, automation modes, launch modes and stepping through takes got actions the same day): rename, save, wrap, unpack, fold and remove a rack; take a device out; rename and remove a source; delete a take. They act on the thing under the mouse, so they need a selected device or source first. They're menu entries, not named actions, so no shortcut and not in the palette. *Spec gap, M.*
- *(built 2026-12-23, to playtest, push 2 session F)* **Sources on Main that reach every track, and chains side by side in a rack** with level, pan, on/off and solo. Left: chains with instruments in them, and key and loudness splits (racks.md).
- **A Follower on a frozen track** hears it before the fader (bounce.md "Not covered"). *Note.*
- **Map modulation to anything** (Stephen, 2026-12-27): not only knobs, faders, sends and the Notes panel's amounts, but tempo, automation lanes, audio clips' parameters and so on. Extends *Every amount can be driven*: whatever has a value can be a target. *Spec gap, L.*

## Open questions
- None waiting on Stephen.
