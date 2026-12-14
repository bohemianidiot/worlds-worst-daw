# M11 — Every piece in play

**Status:** planned · **Needs:** [M10](10-daily-driver.md) · **Feeds:** every later milestone (features get built and tested against real sounds in every category); the deep versions in [16](16-effects.md) and [19](19-instruments.md) replace these one at a time.

**Goal, in plain words:** before any one kind of device gets its best version, every kind we plan has a plain, working one, so every new feature can be tried with real sounds in every category. Today the only stock instrument is the Sampler, and the only stock effects are Utility, EQ, compressor and limiter. Without stand-ins, modulation, the device look, racks and presets would each be designed against a world with no synth, no reverb and no arpeggiator, and get reworked when those arrive. This is "breadth before depth" (decisions.md 2026-12-14).

**Pillars:** 3, 2, 4, 9.

## Steps
- [ ] 11.1 **Presets for every device and plugin** (was 10.3): save, browse and drop from the browser panel; preset packs; DRAFT starting presets. Drops carry typed payloads (a preset, a MIDI file, a device), not only sounds.
- [ ] 11.2 **A simple synth:** a few waves and an ADSR, a handful of DRAFT presets. The spec decides whether it's the engine's own synth (Tracktion's 4OSC, already in the app) behind a plain panel, or our own small one.
- [ ] 11.3 **Keys:** one instrument with presets such as piano, organ and electric piano. The spec decides synthesised or sampled (sampled needs a sample set whose licence fits GPLv3).
- [ ] 11.4 **Drum kits and the Sampler:** stock kits as preset packs for beat tracks (was 19.4; licence and taste), Sampler presets, and the Sampler's waveform editor for start, end and loop (was 10.4).
- [ ] 11.5 **Effects in every category:** two or three each for space (reverb), time (delay), colour (saturation, tape), movement (chorus, phaser) and pitch. Drawn from the engine's built-ins and its bundled Airwindows set (MIT), on today's generic panel. A song using one keeps opening when the deep version arrives (pillar 8).
- [ ] 11.6 **MIDI effects:** arpeggiator, chord, scale, note randomiser, plain versions.
- [ ] 11.7 **Other songs in the browser:** a Songs place that opens another song's tracks, clips, devices and samples for dragging in.

## Backlog
- **The browser opens other songs** (Stephen, from Live): Live's browser browses your other projects' contents and drags them into this song. His Live projects hold the set file, `Samples/Recorded`, `Samples/Processed`, `Backup/` and project info. Our songs are folders already. *Spec gap, L.* browser.md. → 11.7.
- **Drops only know sounds**; presets, MIDI files and devices need typed payloads (Checkpoint 1). *Design note.* → 11.1.

## Open questions
- **What stand-ins are called and how they look in + Device** (a "Sketch" label, or simply stock devices that get better later). *Taste, DRAFT.*
- **MIDI effects and the device format:** decisions.md 2026-12-03 says the MIDI effects get written in our own device format ([20](20-extend.md)) to prove it. The engine already supports **Cmajor**, an existing open device language, which would answer M20's "our own or an existing open format?" If it's chosen now, 11.6 is written in it and nothing is built twice. It means adding the Cmajor runtime (a dependency: Stephen's call). If not, 11.6 is plain C++ and M20 rewrites it.
