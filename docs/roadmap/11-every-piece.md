# M11 — Every piece in play

**Status:** built 2026-12-23 (overnight), waiting for its playtest · **Needs:** [M10](10-daily-driver.md) · **Feeds:** every later milestone (features get built and tested against real sounds in every category); the deep versions in [16](16-effects.md) and [19](19-instruments.md) replace these one at a time.

**Goal, in plain words:** before any one kind of device gets its best version, every kind we plan has a plain, working one, so every new feature can be tried with real sounds in every category. Today the only stock instrument is the Sampler, and the only stock effects are Utility, EQ, compressor and limiter. Without stand-ins, modulation, the device look, racks and presets would each be designed against a world with no synth, no reverb and no arpeggiator, and get reworked when those arrive. This is "breadth before depth" (decisions.md 2026-12-14).

**Pillars:** 3, 2, 4, 9.

## Steps
- [x] 11.1 **Presets for every device and plugin** (was 10.3): save, browse and drop from the browser panel; preset packs; DRAFT starting presets. Drops carry typed payloads (a preset, a MIDI file, a device), not only sounds.
- [x] 11.2 **A simple synth:** a few waves and an ADSR, a handful of DRAFT presets. The spec decides whether it's the engine's own synth (Tracktion's 4OSC, already in the app) behind a plain panel, or our own small one.
- [x] 11.3 **Keys:** one instrument with presets such as piano, organ and electric piano. The spec decides synthesised or sampled (sampled needs a sample set whose licence fits GPLv3).
- [x] 11.4 **Drum kits and the Sampler:** stock kits as preset packs for beat tracks (was 19.4; licence and taste), Sampler presets, and the Sampler's waveform editor for start, end and loop (was 10.4).
- [x] 11.5 **Effects in every category:** two or three each for space (reverb), time (delay), colour (saturation, tape), movement (chorus, phaser) and pitch. Drawn from the engine's built-ins and its bundled Airwindows set (MIT), on today's generic panel. They're plain stock devices, not labelled as temporary (Stephen, 2026-12-14); a song using one keeps opening when it's improved or replaced (pillar 8).
- [x] 11.6 **MIDI effects:** arpeggiator, chord, scale, note randomiser, plain versions.
- [x] 11.7 **Other songs in the browser:** a Songs place that opens another song's tracks, clips, devices and samples for dragging in.

*11.2, 11.3, 11.5 and 11.6 built 2026-12-23 in the overnight run, spec [stock-devices.md](../systems/stock-devices.md): our own synth, keys, ten effects and five MIDI effects. Not yet playtested. 11.1 and the kits of 11.4: [presets.md](../systems/presets.md). 11.7: [song-parts.md](../systems/song-parts.md).*

## Backlog
- **The browser opens other songs** (Stephen, from Live): Live's browser browses your other projects' contents and drags them into this song. His Live projects hold the set file, `Samples/Recorded`, `Samples/Processed`, `Backup/` and project info. Our songs are folders already. *Spec gap, L.* browser.md. → 11.7.
- **Should Velocity, Humanize and the rest work live, as Groove does?** (Stephen, 2026-12-17): he sees the operations panel less as the velocity's controls (those are the stalks) and more as a small effect passed over the notes, and asked whether the others would be better live too. Answer drafted: yes in the long run, as MIDI effects on the track (this step), so there's one non-destructive system and the panel keeps its quick Apply for a one-off change; 9.7's note (09-automate.md) already pointed here. Since 2026-12-22 adjustments are live layers on a clip's notes (9.17); what's left here is effects on a whole track. *Spec input.* → 11.6.
- **A step sequencer device** (Stephen, 2026-12-17): a small sequencer or LFO in the Devices panel whose output drives the notes' velocity (or any operation's amount). The device is 11.6's; the routing is 13's. *Spec gap, M.* → 11.6, 13.1.
- **Drops only know sounds**; presets, MIDI files and devices need typed payloads (Checkpoint 1). *Design note.* → 11.1.

## Open questions
- None waiting on Stephen. Settled 2026-12-14: stand-ins are plain stock devices with no special label, improved or replaced in place later (decisions.md). Cmajor gets researched when it becomes relevant (11.6's spec, the first place a device language matters), against the goals in [20](20-extend.md) (open, documented, plain text, welcoming), and decided then; until that research says otherwise, 11.6 is planned as plain C++.
