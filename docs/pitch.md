# The World's Worst DAW — Pitch

A Windows and macOS desktop DAW (digital audio workstation) for two home producers, built on open engines and released under GPLv3. Right now it has one developer (Stephen). The friend is a target user, not a contributor yet.

The name is a joke. The bar isn't: it should feel sleek, fast and fun, and pull the best ideas from Ableton, FL Studio and Pro Tools into one coherent tool.

## Who it's for

- **Stephen:** trained on Pro Tools. Tracks, mixes and masters.
- **Friend:** comes from video. Loves Ableton's look and FL's beat-making.

Both work at a desk with a USB audio interface and a USB MIDI controller. Anything outside that (control surfaces, surround, video sync, exotic drivers) can wait.

| Person  | OS         | CPU / GPU                          | Audio interface                      | MIDI gear | Monitors / headphones | Usual plugins |
| ------- | ---------- | ---------------------------------- | ------------------------------------ | --------- | --------------------- | ------------- |
| Stephen | Windows 11 | Ryzen 9 5950X / RTX 2060 Super     | Focusrite Scarlett 2i2               | Arturia KeyLab 61 MkII | ? | Vital, as many VSTs as possible |
| Friend  | Windows    | AMD / AMD                          | Steinberg UR44C (USB 2.0 or 3.0)     | Generic USB MIDI keyboard | ? | ? |

Windows and macOS are equal targets: every milestone must build and work correctly on both (CI builds both; Stephen tests on his MacBook each milestone), though Mac polish may follow. On Windows, ASIO is the main target and WASAPI the fallback (both interfaces have ASIO drivers); on macOS, Core Audio. A song folder opens on either OS with no machine-specific paths. Linux and iPad are out of scope. *(2026-12-08, decisions.md "macOS is an equal target".)*

## Design pillars

Each pillar names a reference DAW. The reference describes the behavior and quality bar only. Never copy proprietary code, art, presets, names or trademarks.

1. **Sleek, modern UI (Ableton).** Flat, vector, resizable and crisp at any scale. Themeable through design tokens (colors, type, spacing, radii). Dockable panels and saved workspaces ("Beatmaking", "Tracking", "Mixing", "Mastering"). One dark theme and one light theme.
2. **One device ecosystem (Ableton Racks, Vital, Bitwig).** Every device shares one parameter and modulation system. Any LFO, envelope, macro or MIDI controller can be dragged onto any parameter, with a per-target amount and polarity, and a modulation ring shows on the knob. Chains can be saved and nested.
3. **A few excellent stock devices.** One deep synth, a piano, a strings instrument, a drum sampler, and an EQ, compressor, reverb, delay, saturator, limiter and vocoder. Each ships with 3–6 neutral starting presets and well-named macros. Third-party plugins (Vital first) load like stock ones.
4. **FL-style beat making (FL Channel Rack).** A step sequencer with one row per sound showing the sample's name and waveform. Drag-and-drop samples, per-step velocity, pitch and probability, and swing. Patterns get placed on the timeline.
5. **Arrangement plus clip launching (Ableton Live).** A linear arrangement is the main canvas, with a clip-launch grid for jamming. A jam can be recorded into the arrangement.
6. **Pro Tools-grade mixing.** Inserts, pre/post sends, buses, groups/VCAs, and sidechain as normal routing. Peak, RMS and LUFS meters, a routing matrix, color-coded buses, and solo-safe/isolate. Fast trim, fade, crossfade and take comping. A mastering chain on the main bus.
7. **Time and pitch as first-class controls (Ableton warping).** Warp markers, and clip tempo and transpose set independently. Live input transpose while tracking, with the latency shown and the dry take kept.
8. **Collaboration-ready project folder.** A human-readable, diff-friendly project file, content-hashed assets, frozen bounces for plugins the other person doesn't own, and per-user change notes. A missing plugin must never crash the app or lose its settings.
9. **User-customizable over hard-coded.** Shortcuts, MIDI mappings, themes, layouts and workspaces are all data the user can remap or edit, never fixed in code. Defaults are just a starting preset. Plugin compatibility is broad: if a common Windows plugin won't load, that's a bug. *(DRAFT pillar added 2026-11-21 from Stephen's answers. Confirm or edit.)*

## Tech foundation

| Layer | Choice | License |
| --- | --- | --- |
| App, UI, audio/MIDI I/O, plugin hosting | JUCE | GPLv3 |
| Edit model (tracks, clips, tempo, automation, rendering) | Tracktion Engine | GPLv3 |
| Time-stretch / pitch-shift | Signalsmith Stretch | MIT |
| Own device format; hosting | CLAP for own devices; host VST3 + CLAP | MIT |
| Build | C++20, CMake; MSVC (Visual Studio 2022) on Windows, Clang (Xcode) on macOS; CI builds both | — |

Reference project worth reading before big architecture calls: MAGDA, an open-source DAW (GPLv3) built on Tracktion Engine.

## Scope

| Area | First build | Later | Not planned |
| --- | --- | --- | --- |
| Platform | Windows 10/11 and macOS, equal in correctness | — | Linux, iPad, other mobile |
| Audio I/O | ASIO (Scarlett 2i2, UR44C), WASAPI fallback, Core Audio on macOS, low-latency monitoring | Multiple interfaces | HDX, Dante |
| Timeline | Arrangement, tempo/time-sig changes, markers, loop/punch | Clip-launch grid, record jam to arrangement | Video tracks |
| Beat making | Step sequencer, drum sampler | Pattern variations, slicing | — |
| Audio editing | Trim, fade, crossfade, takes/comping, warp markers, clip transpose | Audio-to-MIDI, stem separation | — |
| Live retune | Input transpose on audio tracks | Pitch correction | — |
| Devices | Synth, drum sampler, EQ, comp, reverb, delay, saturator, limiter | Piano, strings, vocoder, multiband | Huge sample libraries |
| Modulation | Macros, LFO, envelope, drag-to-assign, MIDI learn | Modulating third-party plugins | — |
| Mixer | Inserts, sends, buses, sidechain, groups, LUFS, routing matrix | VCAs | Surround, Atmos |
| UI | Dark + light theme, dockable panels, workspaces | Theme editor | — |
| Collaboration | Git-friendly project folder that opens on Windows and macOS (no machine-specific paths), shared assets, freeze, change notes | Conflict viewer | Live co-editing, custom cloud |
| Plugins | VST3 and CLAP hosting, plugin scanner that survives bad plugins | AU (decided in roadmap 11.18), VST2 (see decisions.md), sandboxing | AAX |
| MIDI controllers | Any class-compliant USB keyboard; MIDI learn for knobs/faders | KeyLab-specific DAW-mode integration | Control-surface protocols (Mackie/HUI) |

The order things get built in is in [roadmap.md](roadmap.md).
