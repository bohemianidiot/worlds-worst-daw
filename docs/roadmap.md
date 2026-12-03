# Roadmap

Baby steps. Each **step** is one system or slice, small enough to build, open and test in one sitting, then commit. Each **milestone** ends with something you can actually make music with. The steps follow the workflow in CLAUDE.md: interview â†’ spec in `docs/systems/` â†’ fresh session â†’ implement â†’ playtest â†’ review â†’ commit.

The list is a plan, not a contract. Reorder it freely, and log big changes in `decisions.md`.

`[F]` marks a step worth switching to Fable for (a high-stakes architecture call or tricky real-time code).

## Ordering logic

Build what everything else depends on first, so nothing gets built twice:

1. **Engine plumbing** (audio device, transport, tracks, save/load). Every feature needs it.
2. **The device framework** (one shared parameter API that stock devices *and* hosted VSTs both plug into), before any stock device. Otherwise the first devices would be rewritten when the framework arrives.
3. **Devices by category, in order of how soon you'd miss them:**
   - **Mix utilities:** gain/utility, EQ, compressor, limiter. The mixer is useless without them, and they're the simplest DSP, so they exercise the framework first.
   - **Instruments:** a **sampler** first, because one engine covers the drum sampler, every step-sequencer row, and later the piano and strings (as multisampled instruments, not separate engines). Then the **synth**.
   - **Creative audio effects:** delay, reverb, saturator. Then the **vocoder**, which waits for sidechain routing.
   - **MIDI effects:** arpeggiator, chord, scale, note randomizer. They're cheap once the framework exists, and the modulation system makes them more interesting.
4. **Modulation** (LFOs, envelopes, macros, drag-to-assign) layers on top of the parameter API. The API is *designed* to support it from day one, even though it's *built* later.

## Milestone 0 â€” It builds

- [x] 0.1 Toolchain: Visual Studio 2022 C++ workload, CMake, Ninja; JUCE + Tracktion Engine as pinned submodules.
- [x] 0.2 Empty JUCE window that opens and closes cleanly. One-command build script.
- [x] 0.3 Test target that runs from the command line.

## Milestone 1 â€” Make a sound

- [x] 1.1 Audio device setup ([spec](systems/audio-engine.md)): pick ASIO/WASAPI device, sample rate, buffer size; latency readout. Settings persist.
- [x] 1.2 Transport + metronome ([spec](systems/audio-engine.md)): play/stop, BPM, click you can hear through the Scarlett.
- [ ] 1.3 Theme tokens v0 ([spec](systems/theme.md)): token structure, shipped DRAFT Graphite theme and bundled fonts, applied to everything drawn so far. `[F]` for the token structure.
- [ ] 1.4 User themes and Appearance ([spec](systems/theme.md)): editable theme files with live reload, Settings window with theme, UI scale and font.
- [ ] 1.5 Arrangement view v0 ([spec](systems/arrangement.md)): track list, timeline ruler, playhead.

## Milestone 2 â€” Record a take

- [ ] 2.1 Audio track ([spec](systems/arrangement.md)): arm, input select, input monitoring, record a clip, play it back.
- [ ] 2.2 Save / load a project folder ([spec](systems/arrangement.md)): human-readable file, `assets/`. Round-trip test.
- [ ] 2.3 Clip basics ([spec](systems/arrangement.md)): move, trim, delete, zoom/scroll.
- [ ] 2.4 MIDI input: pick a controller (KeyLab 61 MkII as the test device), MIDI track, record notes.

## Milestone 3 â€” Play a plugin

- [x] 3.1 Device framework ([spec](systems/devices.md)): parameter API, device chain on a track, generic parameter panel. Designed for modulation and MIDI learn. `[F]`
- [x] 3.2 Plugin scanner: VST3 + CLAP, runs out of process or survives crashing plugins, remembers bad ones.
- [x] 3.3 Host a plugin in the chain (Vital first). Its parameters appear in the same API. Open its editor; play it from the KeyLab.
- [x] 3.4 First stock device: Gain/Utility. It proves the framework end to end.
- [x] 3.5 MIDI learn: map a KeyLab knob to any parameter. The mapping is user-editable data.

## Milestone 4 â€” Mix it

- [x] 4.1 Mixer view ([spec](systems/mixer.md)): faders, pan, mute/solo, peak meters.
- [x] 4.2 Plugin delay compensation. `[F]`
- [x] 4.3 Stock EQ, then compressor, then limiter.
- [x] 4.4 Buses and sends (pre/post), color-coded.
- [x] 4.5 Sidechain as routing; routing matrix view.
- [x] 4.6 RMS + LUFS metering on the main bus.

## Milestone 5 â€” Make a beat

- [x] 5.1 Stock sampler ([spec](systems/beat.md)): one-shot + pitched playback, ADSR, velocity.
- [x] 5.2 Step sequencer v0 ([spec](systems/beat.md)): rows = sampler instances, 16 steps, in time.
- [x] 5.3 Drag-and-drop samples with name + waveform; per-step velocity, pitch, probability; swing ([spec](systems/beat.md)).
- [x] 5.4 Patterns as clips on the arrangement ([spec](systems/beat.md)).

## Milestone 6 — Find sounds

- [ ] 6.1 Browser panel ([spec](systems/browser.md)): shows itself for sample work; your sample folders (panel and Settings), folder tree, preview through the main output.
- [ ] 6.2 Search across every place ([spec](systems/browser.md)).
- [ ] 6.3 Drag sounds onto beat rows, Samplers and the arrangement ([spec](systems/browser.md)).

## Later milestones (rough order, specced when we get there)

- Editing: fades, crossfades, takes and comping, piano roll, customizable grid (snap value, triplets, off).
- Synth (the deep one).
- Modulation: LFO, envelope, macros, drag-to-assign, modulation rings on knobs.
- Delay, reverb, saturator; then vocoder.
- MIDI effects: arpeggiator, chord, scale, randomizer.
- Time/pitch: warp markers, clip transpose, live input retune. `[F]` for retune latency.
- Piano and strings as multisampled sampler instruments.
- Customization: shortcut editor, theme editor, workspace editor, light theme.
- Collaboration: freeze cache, change notes, "what changed since my last pull".
- Polish: dockable panels, CPU meter, autosave/crash recovery.
- Clip-launch grid.
- VST2 hosting, if a must-have plugin needs it.
