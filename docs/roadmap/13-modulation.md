# M13 — Modulation and racks

**Status:** planned · **Needs:** [M11](11-every-piece.md) (devices in every category to modulate and rack), the automation lane design (9.1) · **Feeds:** [14 The look](14-look.md) (knobs show modulation rings), [16](16-effects.md), [19](19-instruments.md) (deep devices built on it), [17 Beat II](17-beat-2.md) (racks hold beat rows).

**Goal, in plain words:** pillar 2's "one device ecosystem": any LFO, envelope, macro or controller drags onto any parameter, stock or plugin, and chains save as racks with macros. Built before the device look so the look is designed with modulation in it, and before the deep devices so they're built on it.

**Pillars:** 2, 3, 9.

## Steps
- [ ] 13.1 LFO and envelope sources; drag onto any parameter with amount and polarity; a modulation ring on the knob. Any source (LFO, pedal, knob, the mouse, a drawn lane) can drive any target (was 15.1). `[F]`
- [ ] 13.2 **Racks with macros:** saved and nested device chains, macros on the rack, modulating third-party plugin parameters (was 10.5 + 15.2). Racks are designed to hold beat rows, so per-row effects ([17](17-beat-2.md)) don't need a second design.
- [ ] 13.3 **Notes that move:** per-note expressions (attack, release, decay; what Bitwig and Cubase call note expressions, and MPE) and pitch modulation of MIDI, on 9.1's lane design and 13.1's sources (moved from 9.4).
- [ ] 13.4 The MIDI controller as a modulation source (was 15.3).

## Backlog
- **Pitch automation for MIDI, open to any source** (2026-12-14): the same target can be driven by a drawn lane, an LFO, a pedal, a knob or the mouse; 9.4 builds the drawn half, so this spec checks 9.4's and the other way round. *Spec gap, L.* → 13.1, 13.3.
- **Per-note pitch is the one he wants** (9.4 playtest, 2026-12-16): drawing a pitch curve on one or two notes so they glide into each other, not the channel's pitch wheel, which bends every note at once (9.4c built that lane). Keep the two apart on screen. *Confirmation of 13.3's scope.* → 13.3.
- **Per-note settings** (8.x playtest): a selected note carries its own envelope-like settings, chance and more, shown for the selected notes in the panel. Chance and pitch came with beats (9.0b), release velocity is 9.4. *Spec gap, L.* → 13.3.
- **Racks should hold beat rows** (Checkpoint 1). *Design note.* → 13.2.
- **A vector pen for curve lanes** (Stephen, 2026-12-16, from 9.R): shape an automation or controller line like a vector in a drawing app: each point gets arms ending in knobs (one each side, one at the ends), and dragging a knob aims and stretches the curve, so one or two points make a shape that today takes many small ones. Needs our own curve model (Tracktion's curve has one bend per line) and, for track automation, a dense run of points written for playback; controller lanes already play through our maths. Belongs with 13.1's drawn-lane source and 13.3's note expressions, which need the same model. Prior art in 09-automate.md (9.R research: Reaper's direct slope drag, Bitwig, Logic, Live one control per line; Cubase users asking for Béziers). The 9.8 playtest records what still feels limited. *Change of mind, L.* → 13.1 or its own step at Checkpoint 4.

## Open questions
- None waiting on Stephen.
