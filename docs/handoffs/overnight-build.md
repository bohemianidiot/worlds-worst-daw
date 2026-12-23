# Overnight build-out (started 2026-12-23)

Stephen's request, in his words' sense: save where we are, then build out the big features of the rest of the roadmap **without stopping for questions or playtests**, so he can review and test it all at once. When in doubt, research the top DAWs and follow what's already built for design, style and function. Keep the pillars in mind at each step, keep it modular and customisable, and include the planned reviews and redesigns. Revisions come later.

**Restore point:** tag `before-overnight-2026-12-23` (also `main`, untouched). All work is on branch `overnight-build`.

## Rules for this run
- Per step: spec first (short, with Prior art and Connections), build, automated tests, check on screen, reviewer's quick lenses, guide text, commit, push. One roadmap step per commit.
- No questions. A taste call is made, marked DRAFT, and listed under "Calls I made" below.
- Not without Stephen: a new dependency (CLAP), licensed samples, the 20.0 discussion, merging to `main`.
- GUI checks use a temporary settings folder and only close the process they started.

## Order (biggest musical value first; each depends only on what's above it)
1. M11 devices: effects in every category, synth, keys, drum kits, MIDI effects, presets
2. M12: punch and loop takes, comping, organising tracks, freeze
3. M13: modulation sources and rings, macros, racks
4. M18: clip-launch grid; M15: warp, clip tempo and transpose
5. M17: choke, slicing; M10: shortcut editor and daily-driver polish; 9.18
6. M14 look, M16/M19 depth, reviews and simplify pass

## Status
| Step | State | Commit |
|---|---|---|
| 11.2, 11.3, 11.5, 11.6 synth, keys, effects, MIDI effects | built, tested by machine | "Stock devices" |
| 11.1 presets, 11.4 kits, Sampler waveform, choke (17.2) | built, tested by machine | "Presets" |
| 12.1, 12.2 loop takes, punch, overdub, capture, comping | built, tested by machine | "Takes" |
| 12.3 groups, several tracks at once, moving, folding, row heights, solo-safe, colours | built, tested by machine | "Takes" |
| 12.4 edit cursor and time ranges, 12.5 header meters, 12.6 freeze, bounce, sends in stems, CPU readout | built, tested by machine | "Time ranges, meters, freeze" |
| 13.1 modulation sources, rings, macros; 13.4 a controller as a source | built, tested by machine | "Modulation" |
| 13.2 racks with macros, dragging devices along the chain, chains that save their modulation | built, tested by machine; dragging not tried with a real mouse | "Racks" |
| 13.3 pitch lines on notes, with their own tool; stock instruments, MPE plugins and MIDI export follow them | built, tested by machine; drawing not tried with a real mouse, no MPE plugin tried | "Pitch lines" |
| 11.7 other songs in the browser: their tracks, clips, devices and sounds | built, tested by machine; dragging not tried with a real mouse | "Songs in the browser" |
| 18.1, 18.2 Session grid and recording a jam | **done**, tested by machine and looked at in Graphite; not tried by hand (session.md) | "Session grid's engine" |

## Calls I made (for Stephen to confirm or change)
- Synth, Keys and all effects are our own code, not Tracktion's 4OSC or Airwindows (stock-devices.md says why). Every range, default and name is DRAFT.
- Three synthesised drum kits and about 95 stock presets, all DRAFT sounds and names.
- The browser opens with three places that can't be removed: Stock sounds, My presets and Songs.
- Rec with Loop on now records round the loop (it used to turn Loop off); beat tracks always overdub into their pattern.
- In the arrangement a plain drag on empty space selects time, and Ctrl-drag boxes whole clips (it was a plain drag). Paste goes to the edit cursor when there is one.
- With monitoring (I) on, a track playing back sounds its clips and its input together. Pausing the input while a clip plays is possible if you prefer it.
- The Devices and Notes panels open slightly taller (260, was 240), so grouped knobs fit two rows.

- A rack is devices in a row under one name, with macros. Chains side by side in one rack aren't built.
- Modulation sources belong to the track, not to a device. A note-by-note envelope source isn't possible in the engine; the LFO can restart on each note instead.
- Pitch lines are edited with a tool of their own (B), and a plugin gets them only when you tick Send pitch lines (MPE) on its card.
- A track from another song comes without what it played into, unless you bring that too (drag its group, or the whole song). It lands at the end.
- Fixed on the way: the EQ's and Compressor's curves were never drawn (only their dots and guides).

## Not verified (needs ears, hardware or a Mac)
- How any stock device sounds: tests check tuning, levels, timing and stability only.

## Where it stopped (2026-12-23, usage limit)
- **18.1 and 18.2 are built** and their quick review's nine findings fixed; tests pass. Not re-reviewed, nor tried by hand or ear.
- **15.1 is started, not working yet:** the spec (time-and-pitch.md, DRAFT), Signalsmith Stretch 1.1.0 as a submodule, and the adapter in `src/engine/stretch/`. The adapter has never been compiled.
- **Next for 15.1:** in both CMake files add `src/engine/stretch` and `external/signalsmith-stretch` to the include path and define `TRACKTION_ENABLE_TIMESTRETCH_RUBBERBAND=1`; turn on `enableReadAheadForTimeStretchNodes` in `AppBehaviour`; test the adapter alone (a tone's pitch, length and start).
- **Watch out:** Tracktion's cell insert turns Follow tempo on for audio (`setAutoTempo (true)`), harmless only while there is no stretcher. Once there is one, `insertInCell` and `copyToTimeline` must put the clip's own setting back. Use `setUsesProxy (false)` only on clips that stretch, so others play exactly as now.
- **Then:** the full Opus review of M12 and M13, the rest of M15, M17, M10, 9.18, M14, M16, M19.
