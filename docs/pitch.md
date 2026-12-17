# The World's Worst DAW — Pitch

A Windows and macOS desktop DAW (digital audio workstation) for two home producers, built on open engines and released under GPLv3. Right now it has one developer (Stephen). The friend is a target user, not a contributor yet.

The name is a joke. The bar isn't: it should feel sleek, fast and fun, and pull the best ideas from Ableton, FL Studio and Pro Tools into one coherent tool.

The mantra behind every choice: **study the best DAWs, borrow behaviour never code, and build the best version for our two users.**

## Who it's for

- **Stephen (the one building and playtesting it):** trained on Pro Tools. Tracks, mixes and masters, and makes beats and keys parts. Works at a Windows desktop and a MacBook, and a song must open on either.
- **His friend (designed for, not planned around yet):** comes from video. Loves Ableton's look and FL's beat-making. Out of planning for now: there's no build for them and no installer yet (decisions.md 2026-12-14). Their tastes still count when a design choice is close.

Both work at a desk with a USB audio interface and a USB MIDI controller. Control surfaces, surround, video sync and exotic drivers can wait.

| Person | Machines | Audio interface | MIDI gear | Usual plugins |
|---|---|---|---|---|
| Stephen | Windows 11 (Ryzen 9 5950X, RTX 2060 Super) and a MacBook | Focusrite Scarlett 2i2 (older model) | Arturia KeyLab 61 MkII | Vital, Analog Lab, as many VSTs as possible |
| Friend | Windows (AMD) | Steinberg UR44C | A generic USB keyboard | unknown |

Windows and macOS are equal targets: every milestone must build and work correctly on both (CI builds both; Stephen tests on his MacBook each milestone), though Mac polish may follow. On Windows, ASIO is the main target and WASAPI the fallback (both interfaces have ASIO drivers); on macOS, Core Audio. A song folder opens on either OS with no machine-specific paths. Linux and iPad are out of scope. *(2026-12-08, decisions.md "macOS is an equal target".)*

## Design pillars

Each pillar names the products it learns from. They set the behaviour and the quality bar only: never their code, art, presets, names or trademarks.

1. **Sleek, and yours to style (Ableton's clarity, Adobe's workspaces).** Vector and crisp at any size and any Windows or Mac scaling. A **theme engine**, not a theme: everything drawn is a style (colour, material from flat to glass to pixel art, corners, outline, shadow, glow, type) that you can change at the whole window, a panel or one kind of thing, and save as a preset. Graphite, in dark and light, is the default. Panels dock, float and pop out; workspace tabs (Arrange, Mixing, Beatmaking, Mastering) are live layouts you can save. Fast drawing is part of the look: a theme's effects cost frames only when it asks for them.

2. **One device ecosystem (Ableton's racks, Bitwig, Vital).** Every device, ours or a plugin's, shares one parameter and modulation system. Any LFO, envelope, macro, MIDI controller or drawn lane can drive any parameter, with an amount and polarity, and a ring on the knob shows it. Chains save as racks with macros, nest, and can hold beat rows. And it reaches beyond devices: **any value the app has** (a note operation's amount, the groove and which groove, a lane, a step) is a target any source can drive (LFO, envelope, sequencer, random, controller), and you can see what drives what.

3. **Every kind of device early, excellent ones later.** Breadth before depth: a plain working instrument and two or three effects in every category come first (a simple synth, keys with presets such as piano and organ, drum kits, EQ, dynamics, space, MIDI effects), each with a few starting presets, so every feature is built and tested against all of them. The deep synth, piano, strings and our own effects come later and replace them in place; songs that used them keep opening. Third-party plugins (VST3 and CLAP, Audio Units on the Mac) load like stock ones, and a common plugin that won't load is a bug.

4. **Beats are notes (FL's Channel Rack, Live's Drum Rack).** The step sequencer is a view of an ordinary MIDI clip: one row per sound, each row a note, so keys, pads, the piano roll and MIDI files all agree. Per-step velocity, pitch and chance; a groove per clip (swing, or a feel taken from another clip); samples dragged straight onto rows. Patterns are clips on the timeline like any other.

5. **The arrangement is where a song is shaped (Ableton Live, Pro Tools, Cubase).** A linear arrangement is the main canvas: clips that loop or show more of what they hold, automation on tracks, and a timeline with sections, markers, tempo and metre changes. A MIDI editor with real tools (draw, split, erase, ranges, note operations, controller lanes) so a part is finished here, not in another app. Later, a clip-launch grid for jamming, recorded straight into the arrangement.

6. **Track and mix like Pro Tools.** Recording that works the way you track: punch in, loop takes, comp the best one, see what's coming in. Mixing to Pro Tools' standard: inserts, pre and post sends, buses, groups and VCAs, sidechain as normal routing, peak, RMS and LUFS meters, a routing matrix, solo-safe, fast trims, fades and crossfades, and a mastering chain on the main bus.

7. **Time and pitch are first-class (Ableton's warping).** Warp markers; clip tempo and transpose set apart; live input transpose while tracking, with the latency shown and the dry take kept.

8. **Never lose work, never get in the way.** Recording survives a crash, and the song comes back after one. Songs are plain folders that open on Windows and the Mac, with no machine's paths in them. A missing plugin never crashes the app or loses its settings. Latency, including what plugins add, is always shown. Nothing heavy runs where it could glitch the audio.

9. **Customisable over hard-coded.** Shortcuts, MIDI mappings, themes, styles, layouts and workspaces are all data you can change and share, never fixed in code. Every command is a named action you can search for, bind to a key or a MIDI button, and remap. Defaults are only a starting preset. **Open all the way down, with presets that make it unnecessary** (Blender's depth, Adobe's presets): everything can be reached, wired and shared as tools other people made, and good presets mean someone who never opens any of it still has fun.

10. **Collaboration-ready (later).** A song folder two people can pass back and forth: a readable, diff-friendly song file, shared assets, frozen bounces for plugins the other person doesn't own, and change notes.

*Pillars rewritten 2026-12-16 (decisions.md "Pillars rewritten"). Numbers before that date: 1–7 and 9 are the same pillars; old 8 (collaboration-ready folder) is now 10, and 8 is new (never lose work). Old 9's "plugin compatibility is broad" moved to 3.*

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
| Beat making | Step view of a MIDI clip, drum sampler, drum kits | Pattern variations, slicing | — |
| Audio editing | Trim, fade, crossfade, takes/comping, warp markers, clip transpose | Audio-to-MIDI, stem separation | — |
| Live retune | Input transpose on audio tracks | Pitch correction | — |
| Devices | Plain stand-ins in every category: simple synth, keys, drum kits, two or three effects per category, MIDI effects | The deep synth, piano, strings, our own effects, vocoder, multiband | Huge sample libraries |
| Modulation | Macros, LFO, envelope, drag-to-assign, MIDI learn | Modulating third-party plugins | — |
| Mixer | Inserts, sends, buses, sidechain, groups, LUFS, routing matrix | VCAs | Surround, Atmos |
| UI | Theme engine with presets (Graphite dark and light by default), style editor, dockable panels, workspaces (built) | The visual revisit (M14) | — |
| Collaboration | Git-friendly project folder that opens on Windows and macOS (no machine-specific paths), shared assets, freeze, change notes | Conflict viewer | Live co-editing, custom cloud |
| Plugins | VST3 and CLAP hosting, plugin scanner that survives bad plugins | AU (built on macOS), VST2 (see decisions.md), sandboxing | AAX |
| MIDI controllers | Any class-compliant USB keyboard; MIDI learn for knobs/faders | KeyLab-specific DAW-mode integration | Control-surface protocols (Mackie/HUI) |

The order things get built in is in [roadmap.md](roadmap.md).
