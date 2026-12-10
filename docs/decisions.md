# Decisions

Running log of real decisions: "chose X over Y because…". Newest at the bottom. Don't quietly undo an entry. If a decision changes, add a new entry that supersedes the old one.

## 2026-11-21 — Windows only
Both users make music on Windows. Dropping macOS and Linux halves the build and test matrix and removes AU hosting.

## 2026-11-21 — JUCE + Tracktion Engine + Signalsmith Stretch, GPLv3
Building on open engines puts the effort into UX and the device ecosystem, not into audio drivers and edit models. Tracktion Engine is GPLv3, so the project is GPLv3.

## 2026-11-21 — ASIO first, WASAPI fallback
The Scarlett 2i2 and UR44C both ship ASIO drivers, and ASIO gives the lowest latency for tracking.

## 2026-11-21 — Repo lives outside OneDrive
C++ build trees and `.git` folders don't survive file-sync tools well (file locks mid-build, sync thrash, corruption risk). GitHub is the sync and backup.

## 2026-11-21 — Solo developer for now
Only Stephen writes code. The friend is a target user and tester. The reviewer subagent is still committed to the repo so a future collaborator's Claude uses the same one.

## 2026-11-21 — Project-file sync method deferred
How the two users share *song projects* (Git LFS or a synced folder) gets decided when the project format is specced (roadmap 2.2). The format stays Git-friendly either way.

## 2026-11-21 — Device framework before any stock device; devices built by category
Stock devices and hosted plugins share one parameter API, so the API comes first. Order: mix utilities (gain, EQ, comp, limiter) → instruments (sampler, then synth) → creative effects → MIDI effects. Piano and strings become multisampled sampler instruments rather than separate engines, so there's one fewer DSP engine to maintain. See roadmap "Ordering logic".

## 2026-11-21 — VST3 + CLAP now; VST2 deferred
"As compatible as possible" is the goal, but Steinberg no longer licenses the VST2 SDK and its terms don't fit a GPLv3 app. Most current plugins (Vital included) ship VST3. If a must-have plugin is VST2-only, revisit with a clean-room VST2 header, as other open-source hosts do.

## 2026-11-21 — Customization is data, not code
Shortcuts, MIDI mappings, themes and workspaces are stored as user-editable files with shipped defaults. This keeps "make it customizable" from turning into per-feature settings code.

## 2026-11-21 — Taste sections are drafted, not forbidden
Claude may draft names, palettes, presets and defaults, but presents them as DRAFT for the user to react to. Supersedes the stricter "never fill in" wording.

## 2026-11-21 — Roadmap replaces the primer's six phases
The primer's phases were each too large for one playtest. They're split into small steps grouped into milestones in `roadmap.md`.

## 2026-11-21 — JUCE pinned to Tracktion Engine's own JUCE reference
Tracktion Engine is tested against one specific JUCE commit. Pinning `external/JUCE` to that same commit means the two can never drift apart, and the repo keeps a single JUCE copy (Tracktion's nested copy isn't initialized). Upgrades move both together in one commit. See `docs/systems/build.md`.

## 2026-11-21 — Dependencies arrive with the step that uses them
Signalsmith Stretch and the CLAP SDK get added when the first step needs them, not up front, so the repo never carries unused code.

## 2026-11-21 — Tests use JUCE's built-in UnitTest framework
It's already part of JUCE, so testing needs no extra dependency. Run through CTest via `build.ps1 -Test`.

## 2026-11-21 — Visual Studio 2022 Community for debugging
Build Tools compiles but has no debugger UI. Community is free for individuals and open-source projects, and opens CMake folders directly.

## 2026-11-21 — Pinned: Tracktion Engine v3.2.0, JUCE 19edd53
`external/tracktion_engine` is at tag `v3.2.0` (`0a5f4e6a5f53d09c89b414a44386a12df7fa1ec6`), its latest release. `external/JUCE` is at `19edd538429c93d277bf95b55aaa7e3eb545f951` (JUCE 8.0.6 plus 19 commits on `develop`), exactly the commit v3.2.0 references in its `modules/juce`.

## 2026-11-21 — build.ps1 uses Visual Studio's own CMake and Ninja
`build.ps1` prefers Visual Studio Community (then Professional, Enterprise, Build Tools) and puts that install's bundled CMake and Ninja first on PATH, ahead of any standalone copies. The IDE uses its bundled CMake on the same `build/<preset>` folder, so the command line and the debugger never re-configure over each other.

## 2026-11-21 — ASIO SDK added under its GPLv3 option
JUCE needs Steinberg's ASIO SDK to talk to ASIO drivers. Steinberg added a GPLv3 license option in October 2025, so it now fits this project. It's vendored under `external/asiosdk/` (Steinberg ships a zip, not a git repo), with its version and SHA-256 recorded here when it's added (roadmap 1.1). See `docs/systems/audio-engine.md`.

## 2026-11-21 — What Stop does is a setting
Pro Tools returns to where Play began; Ableton stays where it stopped. Both users have different habits, so it's a preference. DRAFT default: return to where Play began.

## 2026-11-21 — Pinned: ASIO SDK 2.3.4
Downloaded from Steinberg's official link (`steinberg.net/asiosdk` → `download.steinberg.net/sdk_downloads/ASIO-SDK_2.3.4_2025-10-15.zip`). SHA-256 of the zip: `d5ebf0c20dd2c5f43771fd0c1418f4b361bf52434ee670097cfa6b3a335e2eca`. Its `LICENSE.txt` grants the Steinberg ASIO License "or alternatively" GPLv3; we use the GPLv3 option. The zip names GPLv3 by URL and doesn't include the GPL text itself. Only the three headers JUCE includes (`iasiodrv.h`, `asio.h`, `asiosys.h`) and `LICENSE.txt` are vendored, in `external/asiosdk/common/`.

## 2026-11-22 — Theme tokens: palette → tokens → components, in JSON
A theme is a JSON file with a named palette, colour tokens that point at it, surfaces (flat / raised / inset gradients with 1 px highlight and shade lines), fonts, type sizes, spacing, radii and layout sizes. Components read tokens only, through one `ThemeLookAndFeel` set as JUCE's default, so stock widgets are themed without per-component code. User themes can `extends` another theme and override only some keys. A bad value falls back to the parent per key with a status-strip notice, and an unreadable file on reload keeps the last good look. Layout sizes live in the theme too, so a theme can change density. See `docs/systems/theme.md`. 1.3 is split into 1.3 (tokens and Graphite) and 1.4 (user themes and Appearance settings), and the arrangement view moves to 1.5.

## 2026-11-22 — Look: glass and neumorphic minimalism, drawn cheaply
Stephen's direction: minimal neutrals, effective gradients, a mix of liquid glass and neumorphic minimalism, no AI-design tropes, and fast, light rendering first. It's achieved with flat gradients and 1 px edges only, with no blur, soft shadows, glow or cached images. Text keeps WCAG AA contrast, which a test checks. The DRAFT default is Graphite (neutral greys, teal accent). Fixed colour meanings: play green, record red, warning amber, accent only for on / selected / focus.

## 2026-11-22 — Bundled fonts via Git LFS
Inter (UI), JetBrains Mono (readouts) and Atkinson Hyperlegible (accessibility option), all SIL OFL 1.1, are bundled so both PCs look the same and the font becomes a real choice. Segoe UI is offered too, unbundled. Font files are the repo's first binaries, so they go through Git LFS per CLAUDE.md, and configure fails on an un-pulled LFS pointer. Stephen approved the new dependency. Versions and SHA-256s get recorded when 1.3 adds them.

## 2026-11-22 — App UI scale on top of Windows scaling
A 75–200% UI-scale preference multiplies with Windows' per-monitor scaling (`Desktop::setGlobalScaleFactor`), so either user can resize the whole UI without touching Windows settings.

## 2026-11-22 — Values are settings by default
When a feature brings up a value someone might want different (a colour, size, time, amount or default), it lives in data (a theme token, preference or preset), never as a constant in code. That makes it customizable almost for free. A *behaviour switch* (two ways the code can work) is different: it doubles what must be tested, so it's added only when someone actually wants both behaviours, and it still needs a justification under the bloat rules.

## 2026-11-22 — Pinned: bundled fonts
All SIL OFL 1.1, each family's licence beside its files in `resources/fonts/<Family>/OFL.txt`, stored through Git LFS.
- **Inter 4.1:** `github.com/rsms/inter/releases/download/v4.1/Inter-4.1.zip` (SHA-256 `9883fdd4a49d4fb66bd8177ba6625ef9a64aa45899767dde3d36aa425756b11e`), files `extras/ttf/Inter-Regular.ttf` (`40d692fce188e4471e2b3cba937be967878f631ad3ebbbdcd587687c7ebe0c82`) and `Inter-Medium.ttf` (`97ad806f526e41546d46365bb3a393145f75b7b1568913db74549ad8b8dba872`).
- **JetBrains Mono 2.304:** `github.com/JetBrains/JetBrainsMono/releases/download/v2.304/JetBrainsMono-2.304.zip` (SHA-256 `6f6376c6ed2960ea8a963cd7387ec9d76e3f629125bc33d1fdcd7eb7012f7bbf`), files `fonts/ttf/JetBrainsMono-Regular.ttf` (`a0bf60ef0f83c5ed4d7a75d45838548b1f6873372dfac88f71804491898d138f`) and `JetBrainsMono-Medium.ttf` (`31c92d01a8a08528b718a43addf0ad3df0af2ca4b7b3290a452f70f358e14d3d`).
- **Atkinson Hyperlegible 1.006:** the Braille Institute's release has no versioned download, so the files come from Google Fonts' official repo `googlefonts/atkinson-hyperlegible` at commit `1cb311624b2ddf88e9e37873999d165a8cd28b46`: `fonts/ttf/AtkinsonHyperlegible-Regular.ttf` (`7fb917c89019896d0b52ee84b7cbb3304c18cb90b19a62f5e32712bd23e97669`) and `AtkinsonHyperlegible-Bold.ttf` (`5a3b0c8cc8ca545155150b4512a1fa248298df121c50d6557e651e61fbdab92f`).

## 2026-11-22 — Graphite `text.faint` is #71757D, not #6E727A
The drafted #6E727A measured 2.89:1 on a raised button's top (#2A2C31), below the spec's own 3:1 rule for faint text. #71757D is the smallest step up that passes (3.02:1) and looks the same. Still DRAFT taste.

## 2026-11-22 — Pace: Claude drafts specs and builds a milestone at a time
Stephen found the plan-interview-build cycle too slow (a whole session went into the theme with no new features). From now on Claude drafts each system's spec itself, marks taste choices DRAFT, and builds several roadmap steps (ideally a milestone) per session, with one combined review and one playtest at the end.

## 2026-11-22 — Song format: a folder with Tracktion's Edit XML
A song is `<Name>/<Name>.wwdsong` (Tracktion's own Edit XML, human-readable and diff-friendly) plus `<Name>/assets/` for recordings, with clip paths stored relative to the song file. Using the engine's format means no serializer of our own to write or keep in sync. If the format ever needs to change, a converter can read this one. See `docs/systems/arrangement.md`.

## 2026-11-22 — Every launch starts a new song
Supersedes "reopens the last song" in arrangement.md. Stephen prefers a clean slate each time, with File → Open for older songs. A new song that's never saved is deleted with its folder when it's closed, so scratch Untitled folders don't accumulate. Saved and opened songs are never deleted.

## 2026-11-23 — The Main fader lives in the master track's chain
Tracktion's own master volume runs after the master plugins, so a meter or loudness meter at the end of the master plugin list would read pre-fader. Instead the master track gets the same shape as every track: mastering devices, then a Volume & Pan (the Main fader), then a Level Meter (and, in 4.6, the loudness meter). Tracktion's master volume stays at unity, unused. See `docs/systems/mixer.md`.

## 2026-11-23 — Undo re-reads parameters
Tracktion restores a parameter's saved value on undo but not the value it plays, so undoing a knob or fader move changed the song file but not the sound (this affected 3.4's Utility too). Our undo and redo re-read every attached parameter afterwards, and UI gestures write a never-moved value outside undo first so undo never removes it.

## 2026-12-02 — Sample browser: a side panel with places, preview outside the mix
A side panel beside the views (not its own view), so sounds can be dragged straight onto beat rows, Sampler cards and the arrangement. It shows itself for sample work (the Beat view, or a selected track with a Sampler) and stays hidden elsewhere unless shown by hand; the two cases remember their own shown/hidden choice. Places are only folders the user picks (in the panel or Settings), stored in app preferences, not the song; search never goes outside them. Preview is a second audio callback on the device manager, summed after Tracktion's mix on the same output pair: it bypasses the Main fader, meters and bounces, survives song changes, and needs no hidden plugin in the song. Search reads an in-memory index built in the background, so typing never touches the disk. Browser and Explorer drops share one drop path, so they can't behave differently. JUCE's `FileBrowserComponent` was rejected (a file-dialog design with no places, preview or background listing). See `docs/systems/browser.md`.

## 2026-12-03 — Roadmap re-planned after Milestone 6
The unordered "Later milestones" list became Milestones 7–21 plus a parking lot (see `roadmap.md`). Order: finish what a song needs first (export, clip editing, fades, grid, any view in its own window: M7; piano roll: M8; automation, markers, tempo changes: M9), then make devices visual (M10), then customisation and add-ons (M11–M12), then tracking, effects, modulation, the synth, our own device format, time and pitch, Beat II, jamming and collaboration. Export, piano roll and automation were missing from the old list though every song needs them. Steps 1.3–2.4 were ticked: they were built in `93f755a`, `9699ff0`, `4cd173a` and `0d2522b`. An installer for the friend stays in the parking lot until Stephen asks for it.

## 2026-12-03 — Design checkpoints every second milestone
Product design fell behind the features. After every second milestone a no-code session reviews what was built (settings, intuitiveness, fit, other DAWs, looks, whole-program flow, what we'd do from scratch) and turns findings into `docs/ux-backlog.md` entries, DRAFT spec edits and roadmap steps. Every second milestone rather than every step or milestone, because sessions cost tokens. Checkpoint 1 reviews Milestones 3–6 and is seeded with Stephen's notes.

## 2026-12-03 — Pop-out windows are one mechanism for every view
The Beat view pop-out Stephen asked for is built as "any view can have its own window" (roadmap 7.5), not a Beat-only special case, so the later dockable panels and workspaces (11.3) extend it rather than replace it.

## 2026-12-03 — Named actions before shortcuts and add-ons
Every command becomes a named action with a command palette (11.1) before the shortcut editor (11.2) and add-ons (M12). Shortcuts, MIDI-mapped buttons and scripts then all call the same actions, so no feature needs its own hooks for each.

## 2026-12-03 — Our device format proves itself with the MIDI effects
The arpeggiator, chord, scale and randomizer are written in our own device format (M17) rather than as native devices. That gives the format real users from day one and keeps four small devices out of the C++ code. The format's language is chosen in its spec. Starred as a discussion point: Stephen worries a format of our own could be closed and unwelcoming, so whether to adopt an existing open format instead is decided before M17 is specced.

## 2026-12-03 — A director agent at design checkpoints
A read-only `director` subagent (`.claude/agents/director.md`) checks each checkpoint's milestones and specs against the pitch's pillars, this log and the roadmap's intent, and flags patches that should have been redesigns. It runs once per checkpoint, advisory only. Planner, designer and tester agents were considered and dropped: the roadmap, the checkpoints and Stephen's playtests already cover them, and more roles would slow the project down. Checkpoints decide and draft instead of quizzing Stephen; unclear ideas become prototypes to playtest.

## 2026-12-03 — Milestone 7 starts with foundations
Checkpoint 1's director pass found the layers under M3–6 patched one case at a time. Two redesigns come first, before the features that need them: (1) every track stores its **kind** (audio, MIDI, beat, bus) instead of it being guessed from its devices (a MIDI track was "a track with an instrument", which is why an empty MIDI track couldn't exist); (2) **selection and view state belong to the open song's session**, not to the views, and nothing a view does for itself (the Beat view's loop, its selected row) is written into the song. Views in their own windows (7.6) also bring one refresh model for every view. Solo audibility, plugin roles and undo at the parameter layer get a polish step at the start of Milestone 9, before automation needs them.

## 2026-12-03 — CLAP hosting deferred, with a step
Supersedes the CLAP half of "VST3 + CLAP now". JUCE 8.0.6 can't host CLAP, so it needs a new dependency (Stephen's call when the step comes). 3.2 was ticked as "VST3 + CLAP" but built VST3 only. It's now roadmap 14.5.

## 2026-12-03 — Device panel direction: faces, tiles, signal flow (DRAFT)
The device panel redesign (M10) aims at: a card per device with a visual face (curve, meter, waveform) and up to 8 large plain-named controls, the rest behind an expand arrow; any device collapsing to a slim tile; a thin level meter between devices so the signal flow shows; the track's colour along the panel; category icons. Resizable and pop-out panels come from 7.6's window mechanism, which grows into 11.3's workspaces. Shown first as an interactive prototype (`prototypes/device-panel/`) for Stephen to try before it's specced.

## 2026-12-03 — The Beat view's selected row stays in the song
Narrows Checkpoint 1's "nothing a view does for itself is written into the song". The selected row is what the keys play (the pattern player reads it on the audio thread), so it's part of how the song plays, not view state; the current pattern goes with it. The Beat view's borrowed loop is the part that never reaches the file (`Song::borrowLoop`).

## 2026-12-03 — Stems are what Main hears; recovery opens without asking (DRAFT)
Stems (7.7) are one file per track that outputs to Main and one per bus, with everything routed into it, so without sends they add up to the mix (what a send feeds a bus isn't in a stem yet: ux-backlog "Stems with sends"). A stem per track whatever its routing was considered: Tracktion renders a track routed into an unrendered bus as silence, and soloing each track during a background render would flip the song's own solo buttons. Crash recovery has no dialog: a song whose autosave was left behind opens from it, unsaved, with a notice, and the launch opens the newest such song. Nothing is written until Save, so declining is just closing without saving. An open song holds a system lock so another copy of the app never takes its autosave for a crash (a single-instance app was tried and dropped: Tracktion's plugin scanner is a second copy of the exe). Export is modal (a progress window with Cancel): Tracktion renders with the song's own devices, so the song can't play or change meanwhile.

## 2026-12-03 — Theme engine: layers, zones and adjust, in one file format (DRAFT)
Stephen asked for complete freedom for people who write themes and a clean settings page with presets for everyone else ("Android or Linux and Apple"). Theme format 2 layers palette → roles → **materials** (fill, glass, stroke, edge light, depth, glow, decals, grain) → **zones** (a part of the window wearing its own overlay) → **post effects** (pixels, dither, scanlines, bloom, tint), plus a window background, one light direction and patch-cable tokens. The Appearance page's meta-parameters are an `adjust` block of multipliers and picks applied after resolution, and every control writes a line of a `<Preset> (mine).json` that extends the preset, so clicking and coding are one path (no separate settings store). Stock looks (flat, outline, soft, glass, hardware, pixel, screen) are theme fragments in data, not code. Zones are separate `ThemeLookAndFeel` instances on each zone root, so widgets need no per-zone code. Format 1 files keep loading. See `docs/systems/theme-engine.md` and `prototypes/theme-engine/`.

## 2026-12-03 — Effects are allowed per theme; Graphite stays cheap
Narrows "Look: glass and neumorphic minimalism, drawn cheaply" (2026-11-22): that stays true of Graphite, the default, but a theme may now use blur, soft shadows, glow and post effects. They're opt-in, labelled with a rendering cost on the Appearance page, held to a frame-time budget (≤ 4 ms per preset, ≤ 8 ms for a moving background on Stephen's PC), and frozen by Windows' "Animation effects" setting. Readability is checked per zone, glass included, with a Fix button.

## 2026-12-03 — Rendering: JUCE's Direct2D, raster only for edgeless content, no shader dependency yet
JUCE 8.0.6 already draws through Direct2D on Windows, and its image blur runs on the GPU there, so glass, shadows, glow and post effects need no new dependency. Sharpened crispness rule (supersedes theme.md's "no cached images"): anything with an edge is vector every frame; only edgeless content (blur, shadow, glow, background light, grain) may be cached as an image, at physical resolution and never scaled, except a moving background drawn at quarter resolution because it has no edges. Pixel effects scale by integer blocks on purpose. Glass blurs the window background only, not live content beneath it (components can't read what's under them, and the boards only need the background). User shaders would need an OpenGL context or HLSL compiled into Direct2D effects: parked as 11.9, Stephen's call.

## 2026-12-03 — Theme engine is roadmap 11.4–11.8
Replaces the old 11.4 ("light theme and an in-app theme editor"): the Appearance page is the editor, and Graphite's light variant is the light theme. It stays in Milestone 11 rather than moving earlier, because finishing songs (M8–M9) and the device cards (M10) come first, and the cards then get skinned for free. 10.1 draws every card and panel through one surface-painting call so it moves onto materials without a rewrite. Stephen's four reference boards are kept outside git (`%USERPROFILE%/Documents/WorldsWorstDAW-references/theme-boards/`) until he decides whether they belong in LFS.

## 2026-12-03 — Theme engine after the first playtest: tiers, a style editor, drafts (DRAFT)
Change of mind on four parts of the theme engine spec, from Stephen's playtest of the prototype. (1) **Styling is tiered, not preset-shaped:** every edit lands at the whole window, a panel (zone) or one kind of thing, the narrower tier wins, and the same full set of surface controls (colour, opacity, gradient, glass, corners, outline, shadow, glow, edge light, grain, text) exists at every tier. A right-click **style editor** walks those tiers (Everything › panel › card › knob), like MIDI learn; the Settings page's Zones section is gone. Translucency without blur is a plain `opacity`, so it never forces the expensive glass. (2) **Effects are universal:** window `post` reaches every zone; a zone may override it, and "same as window" undoes that. (3) **Colour is a system you choose:** track colours are your list or a generated hue range, and panels take one accent, the theme's palettes, or the track colours. Non-surface pieces (track marks, clips, meters, playhead, knob rings) are named `parts` with their own keys. (4) **Edits are a draft until Save / Save as** (built-in presets are never written); this replaces the auto-written `<Preset> (mine).json`, which overwrote itself as Stephen clicked around. Also: light comes from the scene (a knob's body never rotates), corners push content inward, fully round never makes a big box an oval, cables never cross between panels, and the Glow, Depth and Edge sliders add the effect where a theme had none.

## 2026-12-03 — Theme engine, second playtest: your edits win, Style lives in the context menu (DRAFT)
From Stephen's second playtest. (1) **Your edits beat the theme at every tier**: an edit to every clip also reaches a panel the preset styled specially (Console 70's clip fill couldn't be changed before). Among your own edits the narrower tier wins. (2) **Right-click opens a context menu**, not the style editor: the thing's own commands (MIDI map…, Rename track…) and Style items for it, its panel and everything. (3) **You style a track, not its colour bar**: `parts.track` holds the mark and a lane tint, and a hidden mark keeps its space. A single clip's own colour is song data, later. (4) **Pixels and dither touch artwork only**, sampled at block centres so edges stay hard; text is never pixelated (it was unreadable). Bloom is real bloom (bright parts glow), in their own colour or a chosen one. (5) **One colour picker** with theme, track, recent and saved colours and colour groups; the colour library is the user's, shared by every theme. (6) Translucent fills get a **blend** mode (`auto` multiplies dark, screens light) so stacked layers don't turn grey. (7) Background colours, gradient stops and lights are editable on the page.


## 2026-12-03 — Theme engine, third playtest: plain menus, freeform with a light, shadow apart from inner (DRAFT)
From Stephen's third playtest. (1) **Menus and popovers are plain**: opaque, in the window theme's card colour, a hairline edge and a shadow, the same on every theme. Styling them like containers made Terminal's unreadable, Lava's see-through, Orbit's cluttered with decals and Console's white. (2) **Backgrounds are solid, gradient or freeform.** A gradient is stops plus an angle, built on a bar like other gradient editors (Colour isn't shown for it: the stops are the colours). "Lights" and "Lava" were the same thing at different fullness, so they're one freeform kind with `spread` and `motion`. (3) **A freeform point can be the light**: the light angle is the direction from the window's centre to it, and it moves when the point drifts. The dial then moves that point. (4) **Depth splits into `shadow` (outside: drop, soft) and `inner` (inside: inset, bevel)**, with separate sliders, so a surface can have both. (5) Borders get width, colour and bracket length; decals get size and colour, more kinds, and their own layer, so they never replace corner brackets. (6) A **heading font** and size apart from the body font; more fonts with flair; Google fonts by name (downloaded once, free licences). (7) **Effects are aimed**: `post.on.<effect>` lists panels and kinds of artwork (clips, device screens, meters, knobs, faders), e.g. scanlines and bloom on the tracks panel and the visualizers only. Dither gets a monochrome switch.

## 2026-12-03 — Theme engine, fourth playtest: lines keep contrast, no blend modes, surfaces on Settings (DRAFT)
From Stephen's fourth playtest. (1) **Lines drawn on a surface keep contrast with it.** A new colour, `ink`, is light on a dark surface and dark on a light one, in the surface's hue; clip waveforms default to it, and any fixed line colour (a wave, a screen drawing) that drops under 2.5:1 against its surface is drawn as ink (an orange wave vanished on an orange clip). (2) **Blend modes are gone** (change of mind): in practice they only read as more translucency, so `opacity` alone stays. (3) **Panel and card colour, opacity and corners are on the Settings tab**, writing the same values as the style editor's Everything tier; "Corners" became "Round everything", a scale, because scaling a 0 px panel corner could never round it (that's why only Glass seemed to allow round panels). (4) **Pixels average each block and keep any block a quarter covered**, so thin notes and 1 px lines survive; dither gets a full threshold step and can cover the background, where gradients make it show. (5) **Edge light** gets a width and softness and sits inside the outline, which had hidden a 1 px edge on most themes. (6) The picker writes Recent once, when it closes.

## 2026-12-03 — Theme engine, fifth round: per-setting undo, Detail, an open element registry (DRAFT)
From Stephen's notes after the fourth playtest. (1) **Each setting has its own undo and reset** (right-click its row; double-click its name to reset), apart from the app's Ctrl+Z: trying a colour and going back shouldn't mean undoing everything since. (2) **Detail** is one level from Bare to Cockpit for line work (arrangement grid, meter ticks, screen grids and guides, list dividers), each kind following it or set on its own. (3) **Ink stacks on the real background**: Orbit's near-clear panels were read as solid white, so its waveforms went dark on dark. (4) Direction, pending Stephen: **everything on screen is open** — an element registry (built in 11.4, since adding it later means revisiting every component), hiding any element, signal-bound visuals and placeable visualizers later. Proposed, not made: pitch edits to pillars 1 and 9 (ux-backlog).

## 2026-12-03 — Theme engine, sixth round: both modes everywhere, one wave look per panel, effects by kind, five font slots (DRAFT)
From Stephen's notes on round five. (1) **Every theme has Light and Dark.** Mode is a parent control for people who never open Style, so it can't be greyed out on Lava: themes without a declared variant derive one (`adjust.flip` inverts the lightness of near-neutral colours, before the look and your edits). (2) **One wave look per panel.** Picking light or dark lines clip by clip (round four) made a yellow clip's waves dark among light ones and the Contrast option looked like a toggle that did nothing; `ink` now picks once per panel from the average of its clips, with `ink.light` and `ink.dark` to force it, and a fixed colour is kept unless it all but vanishes (under 1.3:1). (3) **Effects are aimed at kinds of thing, not panels.** The panel-by-panel Where row was long and the artwork chips did little; Stephen wants text and buttons that aren't on left alone. `post.on` now lists kinds: lit things, screens, clips, meters, knobs and faders, whole panels, background. Bloom glows lit things whole and anything else only where it's brighter than its panel, so a bloom colour can no longer fill a light theme with colour. Clips gained a glow of their own (Signal's clips didn't glow while everything else did). (4) **Five font slots** (main, headings, lists and files, numbers, buttons and tabs), each with a font and a size, under a wider overall Text size (60–180%). The font list is drawn in each font, and the stock list is data, so Stephen's favourite fonts become stock by adding lines. (5) **Wells follow their panel:** a theme's solid lane, grid or field colour is read as a tint over its panel, so Glass makes lanes see-through too; a colour you pick yourself stays as you set it. (6) **New theme from scratch** starts a theme of your own with every flourish off.

## 2026-12-03 — Theme engine is built now, ahead of Milestones 8–10
Stephen approved the theme engine spec after six prototype rounds and asked to build it next. Roadmap 11.4–11.8 move to right after Milestone 7; the numbering stays so links hold. It was placed in Milestone 11 so the device cards (10.1) would exist first and only need moving onto materials. Built first instead, the engine wraps today's panels, cards and controls, and 10.1 is designed on materials from the start, which avoids that move. Actions, shortcuts and workspaces (11.1–11.3) stay in Milestone 11. The style editor's tiers need the element registry, which comes with the engine (11.4).

## 2026-12-04 — Theme adoption before Milestone 8; Adobe-style workspaces; no Settings drawer
Stephen's first look at the built theme engine (11.4–11.8) found glitches and "a Frankenstein of a sleek prototype and a half-built app". A first pass fixed the named bugs (clicks at 150%, Settings vanishing, square pixel knobs, Graphite's teal leaking). An audit at 150% then traced the rest to five causes: views still paint surfaces and text by hand (11.4's "every custom paint() on materials" wasn't done), layout ignores materials and fonts, small painter differences from the prototype, and internal data leaking into the UI ([theme-diagnosis.md](theme-diagnosis.md)). Fixing them by cause is roadmap 11.10–11.17 ([theme-adoption.md](systems/theme-adoption.md)), built now. Starting over was rejected: the resolver, files, materials and effects hold up. A Settings drawer in the main window (proposed in the first pass) is dropped: it fixes none of this, and pop-up windows will exist anyway. Mismatched backgrounds are fixed instead by one background in screen space that every window draws its slice of. Direction for 11.3 (Stephen): Adobe-level workspaces, with panels that collapse, drag, snap, group as tabs and float; 11.13's `Panel` and `Workspace` tree are its base. Process change: every step is checked by an audit of every preset × screen at the display's scaling against the prototype, not against the spec's wording alone.

## 2026-12-04 — Headers and rulers are cards and wells, Graphite included (11.12)
The arrangement's track headers and the mixer's strip tops now paint the `header` part (default: a `card`) and the ruler paints the `ruler` part (default: an `inset` well), in every preset. Graphite changes with them on purpose: its headers become slim stroked cards and its ruler a well, so the default look matches the others instead of being the one hand-painted exception. Graphite drops the header's divider (`parts.header.divider: false`), because the card's own outline already separates it and the two lines doubled. Selection follows the thing's corners at the `selection` part's width (1 by default), so the Beat view's row selection and the clip selection thin from 2 to 1.

## 2026-12-04 — Docking panels and longer beats come next
Stephen, after the theme adoption build: the Mixer and Beat views shouldn't be locked into tabs. They become panels you can drag, dock to any side of another panel or window, nest as tab groups, or float, like Adobe's workspaces (roadmap 11.3, built on 11.13's `Panel` and `Workspace` tree; windows.md's *Open in window* becomes one case of floating). And the Beat view needs longer unique sequences and other time signatures, FL-style (roadmap 19.1). 11.3 is pulled forward to follow 11.17, before Milestone 8: it's structure, and every panel built after it (notes editor, automation lanes, device panels) would otherwise be retrofitted. 19.1 stays in Beat II (Stephen, 2026-12-05): it's a feature that adds on cleanly later, so it waits unless 16 steps block real beats. 11.3 gets its own spec session first.

## 2026-12-08 — macOS is an equal target; iPad out of scope; songs open on both OSes
Supersedes "Windows only" (2026-11-21). From Stephen's audit decisions: he also records on a MacBook, on the go. macOS is equal to Windows in correctness from now on: CI builds both, Stephen tests on the Mac each milestone, and only polish may lag. The cost of the port grows with every Windows-only milestone, so it comes now (roadmap 11.18), before docking. AU hosting comes back as an open question, decided in 11.18 (many Mac plugins are AU-only). A song folder must open on Windows and macOS with no machine-specific paths; 11.20 proves it in CI. iPad stays out of scope; an iPad companion remote mixer is parked. Linux stays out.

## 2026-12-08 — The floor before docking: Mac foundation, crash-safe recorder, portability proof
A thin core still ships first, but it has a floor: the things that lose work. Roadmap 11.18–11.20 (Mac foundation, crash-safe multitrack recorder, portability proof) come before 11.3 (docking). Stephen records sessions on the go, and today a crash mid-take can lose the take: autosave skips while recording and the clip is only created when recording stops. Nothing else moves and no feature leaves the spec; punch, comping, freeze and warping keep their places. Detailed multi-input hardware planning is parked.

## 2026-12-08 — Licence: GPLv3 or AGPLv3 is open
The docs say GPLv3, but the pinned JUCE 8.0.6 `LICENSE.md` offers AGPLv3 (or a commercial licence), not GPLv3; Tracktion Engine offers GPLv3, and the ASIO SDK is used under its GPLv3 option. GPLv3 allows combining with AGPLv3 code, so the mix is probably workable, but the project's own licence may need to be AGPLv3. The wording stays as it is until a licence review, which must happen before the first public release.

## 2026-12-09 — Frame budget measured during playback; the graphics deep dive comes later
11.17 measured whole-window repaints, 60 a second, against the 4 ms budget, but theme-engine.md's budget was always "with playback running", where only the playhead, meters and clock repaint. After three rounds of fixes (whole-window frames now 2–10 ms, down from 5–16), Stephen agreed to stop chasing the stricter number: the audit now also measures a second of playback per view, which is what the 4 ms (Lava with motion 8 ms) applies to; a whole-window repaint (resize, theme switch, Lava's motion) only has to fit one frame at 60 Hz (16.7 ms). Buffering whole panels as images was set aside; it's common practice (macOS layers, browser compositing, JUCE's own `setBufferedToImage`) but adds stale-image risk for no felt gain. Lava still misses its 8 ms while playing (9–10.6 ms; its motion repaints everything); accepted for now, since the fix (a smaller field) changes its look. Slowness is handled when a real case feels slow, profiled as it happens. A **Graphics revisit** goes on the roadmap after Checkpoint 4, once docking and device panels exist, to rethink the engine's options and presets as a whole.

## 2026-12-09 — Audio Units are hosted on macOS, alongside VST3
Many Mac plugins ship only as Audio Units, and Tracktion Engine and JUCE host them with one flag (`JUCE_PLUGINHOST_AU`, macOS only). So the Mac build hosts VST3 and AU. The plugin scanner now scans every hosted format that can be scanned (VST3 everywhere, AU on macOS), through the same out-of-process scanner and blocklist. AU appears in the same plugin list with no extra UI. Not hosted: VST2 (discontinued, licence-encumbered) and AUv3 app extensions (iOS-style, out of scope with iPad). CLAP stays planned for both OSes. Untested until Stephen has AU plugins on the Mac; CI only proves it compiles.

## 2026-12-09 — A song file never holds a machine's paths or login name
11.20 found two real portability bugs: Tracktion on Windows wrote clip paths with backslashes (`assets\tone.wav`), which a Mac can't resolve, and `modifiedBy` holds the saving machine's login name. Both, and a hosted plugin's full install path, are now normalised on every write (Save, Save a copy, autosave) and every read, so old songs open. A plugin is saved by its bundle name (`Vital.vst3`) and found on the other OS by name and format, because the VST3 class ID's byte order differs between Windows and macOS and so cannot be the cross-OS key. `modifiedBy` is dropped rather than replaced; per-user change notes (pillar 8) will carry a user-chosen name when built.

## 2026-12-10 — Docking: tabs are live workspaces, presets are saved layouts
Stephen approved docs/systems/docking.md (roadmap 11.3a–e) with these answers. (1) A workspace tab's layout changes stick automatically (Adobe's model, not the theme engine's draft-until-Save); any layout can be saved as a **preset**, and presets open as **new tabs**, so loading one never wipes the current layout. (2) Shipped presets: Arrange (today's layout), Essentials (every core panel on one screen), Mixing, Beatmaking, Tracking, Mastering; a Session preset joins with the clip grid (M20). (3) Ctrl+1–9 switch tabs, taking those keys from the view switches. (4) Dragging a panel out of the main window pops it out (the drag counts as asking). (5) Settings and other pop-ups float inside the app; pop-out windows have no OS frame, title bar or buttons, the panel header is their title bar. (6) Tab toggles maximise on the focused panel. (7) The workspace bar is itself a panel, so its place is the user's; its default spot is judged when Stephen sees it. (8) Built on Opus, not Fable, despite the `[F]` mark.
