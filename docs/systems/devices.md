# Devices (roadmap 3.1–3.5)

Status: **Draft by Claude**, 2026-11-22, per decisions.md "Pace". Taste choices are marked DRAFT. Built 2026-11-22 (3.1–3.5); playtested with the mixer.

A track holds a chain of devices: hosted plugins (Vital first) and stock devices, all with the same parameters, the same generic panel and the same MIDI learn. Tracktion Engine supplies most of the machinery. Our code is the UI and some glue.

## What Stephen will notice
- **Device panel** (3.1) along the bottom of the window, `size.devicePanel` of content (DRAFT 200; its panel adds the header and insets). It shows the **selected track's** chain left to right, scrolling sideways when it's wider than the window. Click a track header to select it (accent outline). A new track is selected straight away; a song opens with its first track selected (DRAFT).
- **Device card**: a header with an on/off switch (bypass), the name, **Edit** (opens the plugin's own window, plugins only) and ✕ (remove, undoable). If the plugin adds latency, the header shows it (`+5.3 ms`). The body is a grid of knobs, one per parameter, with its name and value.
  - Stock devices show every parameter.
  - Plugins show **pinned** parameters only (Vital has hundreds). **+** pins by touch (Stephen, 2026-12-14; it replaced a searchable list, and the window no longer pins whatever you touch, which added knobs nobody asked for): click it (it lights and the plugin's window opens), then move a control in the window; that one is pinned and + goes out. Click + again to cancel; removing the device or showing another track's chain cancels too. The status bar says what's happening. Right-click a knob → *Unpin*. Pins save with the song.
- **The Sampler's face** (11.4, 2026-12-23) is its waveform: drag Start, End and, with Loop on, Loop start; double-click one to put it back; what won't play is dim and a line follows the newest note.
- **+ Device** at the end of the chain: *Instruments*, *MIDI effects*, one group per kind of effect ([stock-devices.md](stock-devices.md)), then installed plugins. A MIDI effect goes first in the chain, an instrument after those, an effect after the last device. A device may name groups of controls; the card shows each name above its own columns.
- **+ Track** becomes *Audio track* and *MIDI track ▸ <instrument>* (7.1 adds *Empty* and instrument swapping, arrangement.md) (Vital first if it's installed, DRAFT; with no instruments found the submenu says so and points to Settings → Plugins). The built-in 4OSC placeholder is removed. A MIDI track is still "a track with an instrument on it".
- **Plugin scanner** (3.2): it runs in the background at each launch and scans only new or changed files in `C:\Program Files\Common Files\VST3`. The status strip shows `Scanning plugins: Vital (3/40)`, then `Plugins: 37 found` (plus `, 1 failed (Settings > Plugins)` if any). **Settings → Plugins** lists the found plugins (name, maker, format), has **Rescan** (re-reads every file; it reads **Cancel** while a scan runs, and Cancel lists the plugin being scanned as failed), and lists **failed** plugins with **Retry**.
- **A crashing or broken plugin** never takes the app down during a scan. The scan runs in a child process (Tracktion's out-of-process scanner). A file that fails is blocklisted, so it's skipped next time until you press Retry.
- **A missing plugin** in a song (the other person doesn't own it) shows a card reading `Missing: <name>` (warning colour, no knobs, Edit and + disabled). Its saved state stays in the song untouched (Tracktion keeps it), and a missing instrument still makes its track a MIDI track.
- **Utility** (3.4), the first stock device: Gain (−60…+24 dB, default 0; −60 is silence), Pan (−100…+100, constant-power: unity in the centre, so a default Utility changes nothing, and +3 dB on the side it's panned hard to, DRAFT), Width (0–200%, 0 = mono), Invert L, Invert R. All are smoothed (20 ms ramps, DRAFT), so moving them doesn't click.
- **MIDI learn** (3.5): right-click any knob → *Learn MIDI*, then turn a KeyLab knob. The knob gets a small accent dot, and the right-click menu shows `CC 74 · ch 1 — Forget`. Mappings save in the song file as readable XML (`<CONTROLLERMAPPINGS><MAP id channel param pluginID/>`), so they're editable data. DRAFT: per song for now, with a global controller map later.

## Theme tokens added
| Token | Graphite (DRAFT) | Use |
| --- | --- | --- |
| `size.devicePanel` | 200 | device panel content height (the panel adds its header and insets) |
| `size.knob` | 32 | knob diameter |
| `size.knobCell` | 68 | width of one knob with its name and value |
| `size.knobArc` | 3 | knob value-arc thickness |

Knobs draw an inset `surface.field` arc, an `accent` value arc (from zero for ranges that span it, like Pan and Gain), and a raised cap with a `text.primary` pointer. Cards are `surface.panel` panels; knobs fill top to bottom, then left to right.

## Technical design
- **Parameter API = Tracktion's `AutomatableParameter`.** It already carries modulation (modifiers, macros) and MIDI mappings, so stock devices and plugins share it with no wrapper of ours. A device = a `te::Plugin` in `track.pluginList` whose role is *device* ("Plugin roles" below).
- **Our properties on a `PLUGIN`:** `pinned="12|47|103"` (pinned parameter IDs, in pinning order) and `instrument="1"` (set when an instrument is inserted: Tracktion doesn't save whether a plugin is an instrument, and a missing one can't say). Pinning and unpinning are undo steps.
- **Knobs** poll their parameter at 30 Hz. They will show modulated values later for free. `ThemeLookAndFeel::drawRotarySlider` is new, and draws from tokens only.
- **Hosting:** add `JUCE_PLUGINHOST_VST3=1` to the app and the tests (the VST3 SDK is inside JUCE, so it's no new dependency). Insert with `getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, description)`. The plugin window is a `ThemedWindow` holding the plugin's editor, made by `AppUIBehaviour::createPluginWindow`, so Tracktion's `PluginWindowState` keeps one per plugin and closes it when the device or song goes. + uses the song's `ControlLearn` (Devices.h, shared with automation.md's *Automate a control*) on the plugin's parameters: the first one grabbed is pinned (one undo step). While it waits, its card is washed in the accent with a brighter accent outline, the style `devices/learning` (*Learn mode*). Tracktion loads only plugins in its known-plugin list, which the scanner fills. Plugin windows stay above the main window, not above other apps, and go down with it (10.1; `platform::keepAbove`: an owned window on Windows, a floating one that hides with the app on a Mac).
- **Scanner:** an `EngineBehaviour` subclass returns `canScanPluginsOutOfProcess() = true`. `Application::initialise` first calls `te::PluginManager::startChildProcessPluginScan (commandLine)` and returns if this is the child. A `PluginScanner` thread drives `juce::PluginDirectoryScanner` over the VST3 folder, with a dead-man's-pedal file (`PluginScanCrashes.txt`) in the settings folder. It calls `addToBlacklist` on failed files. Tracktion saves the known list (with the blocklist) in Settings.xml. Cancel aborts a hung plugin (Tracktion's waitForReply has no timeout).
- **Utility:** a `te::Plugin` subclass registered with `createBuiltInType`. Parameters come from `addParam` with `CachedValue`s, so changes are undoable. There's no allocation in `applyToBuffer`.
- **MIDI learn:** Tracktion's `ParameterControlMappings` only receives CCs for `UIBehaviour::getCurrentlyFocusedEdit()` / `getLastFocusedEdit()`, so a small `UIBehaviour` returns the open song's Edit. Learn = `engine.getMidiLearnState().setActive (true)` plus `edit.getParameterChangeHandler().parameterChanged (param, false)` (Tracktion ignores changes flagged as automation). The next CC maps it (Tracktion's async update), and a `MidiLearnState::Listener` (`MidiLearn`, one per open song) turns learn off afterwards and writes the mappings into the song at once (`saveToEdit`, one undo step), so the song counts as changed; it also re-reads them when undo or redo changes them in the song (Tracktion only reads them when a song opens). Forget = `removeParameterMapping`, written the same way. While waiting, the knob's value reads `Move a control` and its menu offers *Cancel MIDI learn* (mapped controllers don't move anything until learn ends).
- **CLAP hosting is deferred:** JUCE 8.0.6 can't host CLAP, so it needs a new dependency (Stephen's call, decisions.md). Vital ships VST3.

## Dragging a face, and the analyser (14.2, 2026-12-23)
- **A picture is a control.** Dragging across and up it turns the two controls it shows, as one undo step, from wherever they are (never a jump to the mouse): Filter (Cutoff, Resonance), Compressor (Threshold; down for more Ratio), Gate (Threshold, Range), Delay (Time or Note, Feedback), Reverb (Decay, Size), Saturator (Tone, Drive), Crusher (Rate, Bits), Tremolo (Shape, Depth), Chorus (Width, Depth), Phaser (Centre, Depth), Wavetable (each oscillator's Position), Synth (its volume envelope: attack, decay with sustain, sustain or release, by where you take hold). Double-click puts them back. The tooltip says which. The EQ and Sampler keep their own handles. *Prior art* (general knowledge): FabFilter's and Live's displays work this way.
- **The EQ's analyser** draws what comes out of it behind the curve: 4096 samples, −80 to 0 dB, leaning 3 dB an octave so a full mix looks level, falling 45 dB a second (DRAFT). The sound is only copied while the EQ's card exists (`SoundTap`, `Spectrum`).
- **Names inside a group** leave out the group's: the EQ's *Low shelf gain* reads *Gain* under *Low shelf*, and in full everywhere else (automation, MIDI).

## Tests
- Utility DSP: +6.02 dB doubles the amplitude, Pan hard left silences R, Width 0 makes L = R, Invert flips the sign.
- A song with Utility (non-default values), a pinned plugin parameter and a MIDI mapping round-trips through save and open.
- The chain shows only plugins whose role is device. Remove and bypass are undoable.
- Plugin roles are stored on each plugin and kept through save and open; a Volume & Pan the user adds stays theirs (and isn't taken for the fader); songs from before 9.0 get roles from each plugin's type.

## Plugin roles (9.0)
**Purpose.** In Tracktion a track's fader, meter, sends and a bus's return are plugins in the same list as your devices, so until 9.0 the device panel guessed which were yours by their type, and the strip found its fader as "the first Volume & Pan". Automation (9.1) lists what can be automated per device and per strip, so it needs to know whose each plugin is, not guess. Pillars: 6, 2.

**Prior art.** Every leading DAW keeps the mixer's own controls out of the device chain by construction, not by type: Pro Tools' fader, pan and sends are part of the track, and inserts A–J are slots; Logic's channel strip has fixed parts (gain, EQ thumbnail, sends, I/O, pan, fader) apart from its Audio FX slots; Ableton's mixer section (volume, pan, sends) is built into each track, with the device chain apart; Bitwig's track has its own volume and pan in the mixer, and devices live in the chain. All of them can host a user's own gain or utility device in the chain without it becoming the fader. Borrowed: whose a plugin is belongs to it, set when it's made. We keep Tracktion's plugins for the mixer (no reason to replace a working graph), so the role is a stored property rather than a separate structure.

**Behaviour.** Each plugin carries a role: **device** (yours: shown in the device panel and its cards) or **mixer** (the strip's: fader, meter, sends, a bus's return, Main's loudness meter; shown on the strip; the *hidden* role went with the pattern player in 9.0b). Our code sets the role wherever it adds a plugin. A plugin without one, which is the fader and meter Tracktion gives every new track, or any plugin in a song from before 9.0, takes it from its type; opening a song writes those down, so a song saved and opened again names every plugin's role (a track added since the last open is written down at the next). `faderOf` and `meterOf` look for the mixer's own, so a Volume & Pan device you add is never taken for the fader.

**Not covered.** Moving a plugin between roles (a mixer plugin can't become a device); the strip showing anything but its fixed parts.

## Undo restores what a parameter plays (9.0)
**Purpose.** Undoing a knob or fader move must change the sound back, exactly, every time; automation (9.1) adds many more parameter moves for undo to take back. Tracktion's undo restores a parameter's saved value but not the value it plays, so since 2026-11-23 our undo re-read every parameter of every plugin afterwards (decisions.md "Undo re-reads parameters"): a sweep over hundreds of values for any undo, rename included, which also re-set parameters the undo never touched. Pillars: 6, 2.

**Prior art.** In Pro Tools a plugin or fader move is undoable only while automation is off for it, and undo puts the control and the sound back together; with automation on, moves are automation writes, undone as such. Ableton Live records each parameter change as one undo step (a drag is one step) and the control and sound always agree after undo; Bitwig and Logic behave the same. The shared rule: the value saved, the value shown and the value heard are one value, and undo restores it as one. Borrowed: one step per drag (already built: `ParameterGesture`), and undo moves the sound with the saved value.

**Behaviour.** Undo and redo restore, bit for bit, the value each affected parameter plays, at the moment the undo changes its saved value. Parameters the undo didn't change aren't touched. A drag is one step; a wheel move or a double-click reset is one step.

**Technical design.** `wwd::undo` and `redo` listen to every parameter for the length of the undo or redo only (`ParametersFollowUndo` in Song.cpp). Tracktion calls a parameter's `currentValueChanged` when its saved value changes, with the value already read; the listener then sets the parameter to it (`updateFromAttachedValue`), which writes the same saved value back, a no-op that records nothing. Tracktion itself doesn't follow saved values, because outside undo they change because of the parameter (automation, modulation), and following them would feed back; listening only during undo keeps that loop closed. `ParameterGesture` still writes a never-moved value outside undo first, so undoing a first move restores a value rather than removing it. Known gap, unchanged: a parameter whose first-ever move came from a MIDI-mapped controller has no saved value before it, so undoing that move leaves it.

**Tests.** `MixerTest` "Undo restores exactly what a parameter plays" (bit for bit, through undo and redo; fails with the follower removed), and "Fader and pan move the track's Volume & Pan; undo restores them".

## A hosted plugin's settings (2026-12-23)
They live in the plugin until something asks for them. `collectState` (Devices.h) is the one way to ask, outside undo:
- **A save or an autosave** asks each plugin once. `Song::save` writes the file itself, as an autosave does; Tracktion's own save asked three times and could take Redo away.
- **A device or its track leaving the song** is asked as it goes (`RemovedDevices`), so undoing a delete, or redoing an add, brings it back as it was rather than as last saved. A controller learnt to one of its knobs finds the new knob (`MidiLearn`).
- **A plugin missing on this machine** isn't asked: what the file says is kept, the hand-set values of moved knobs included.
- **A preset** turns every knob to what it holds, one that a macro or LFO moves included (`restoreState`).

Known limit: a plugin that changes a knob itself while a macro moves that knob may take the moved value as the hand-set one (Tracktion checks only for LFOs and the like).

**Tests.** `HostedPluginTest`, with a plugin made of nothing but settings (`FakePlugin.h`).

## Known bug carried over (arrangement.md)
The 4OSC was silent in the app. On 2026-11-22 every engine path was checked and makes sound at the Scarlett's output: ASIO, the real KeyLab input, a copy of Stephen's Settings.xml, live keys, record, playback of the take, track added mid-playback, and save/reopen. So the cause is above the engine (UI/app flow) or in the environment. The 4OSC goes away in 3.3. If Vital is also silent, check whether audio takes and the click are audible, and compare with the engine paths above.

## Steps
- **3.1** Track selection, device panel, cards, knobs, chain filter.
- **3.2** Out-of-process scanner, blocklist, Settings → Plugins.
- **3.3** Host VST3, plugin window, pinning, missing-plugin card, latency label. Remove the 4OSC.
- **3.4** Utility.
- **3.5** MIDI learn.

## Faces (DRAFT, built early at Stephen's request, 2026-12-04; part of roadmap 14.1–14.2, was 10.1–10.2)
A stock device's card shows a **face** left of its knobs: a screen three knob columns wide (DRAFT), as tall as the knobs, in the theme's `screen` material (element `devices/screen`, so Style reaches it), with its lines in the screen's own text colour (else the accent), the theme's `parts.screen.grid` over it, its own guide lines when `parts.screen.guides` is on, and the effects aimed at screens. It repaints only when what it shows changes (polled 30 times a second); nothing is read from the audio thread but the gain reduction the devices already publish.
- *(Its card and handles are the kit's since 2026-12-29: [device-kit.md](device-kit.md), "The EQ".)* **EQ:** the response curve, 20 Hz–20 kHz across and ±18 dB up, computed from the same filter sections the EQ plays (so the picture is the sound), filled to 0 dB. A handle per band, filled while on. Drag a handle: frequency across, gain up and down (cuts move across only), one undo step. Mouse wheel over a handle: its Q (a cut's slope, a step per notch; one turn of the wheel is one undo step); off the handles the wheel scrolls the panel. Double-click a handle: the band on or off. Guides: ±12 and 0 dB; 100 Hz, 1 kHz, 10 kHz.
- **Compressor:** the transfer curve (level in across, level out up, −60 to 0 dB, makeup and Mix included), with the 1:1 line and the threshold as guides, and the gain reduction now as a bar down the right edge (0–24 dB).
- **Limiter:** the gain reduction over the last three seconds, hanging from the top (0–12 dB; guides at 3, 6, 9 dB).
- **The rest of the effects and the Synth (14.2, 2026-12-23, DRAFT):** Filter its response, Saturator and Gate level in against level out, Crusher a wave in the steps it's left with, Delay its repeats over two seconds (ping-pong above and below), Reverb its tail over six seconds, Tremolo two pulses, Chorus and Phaser a sweep for each side, Synth its two envelopes, Vocoder the voice per band. All drawn by one line-plotting face from the same formula the sound uses. Pictures only: dragging on them waits for 14.1. Keys, Pitch and the MIDI effects have none.
- **Only controls that do something (2026-12-23):** where a Timing switch picks between Note and Time (or Speed), the card shows the one in use. Both keep their values, and both can still be automated.
- Not yet: plugin faces, the slim collapsed tile.

## Plugins checked (10.4)
`tools/plugin-check.ps1` on Stephen's PC, 2026-12-23: 37 VST3 files. All load, play and open an editor. 31 come back from saved settings exactly. The rest, none of them ours to fix:
- **Vital** (its tempo) and **B-3 V2** (controls named "Unassigned"): what's lost isn't a setting.
- **Mic Mod, AVOX DUO, Auto-Tune Access** (Antares): a control moved by the app isn't in the settings the plugin hands over to save, also in a bare JUCE host without our app or Tracktion. Whether a control moved in the plugin's own window is, wasn't checked; a missing licence may be the reason.
- **V-Station** (Novation, an old plugin): hands its settings over but doesn't take them back, also in a bare JUCE host.

What isn't checked: AU plugins on the Mac, how they sound, a real session with many of them.

## Redesign direction (DRAFT, Checkpoint 1; built in roadmap 14.1)
Replaced by [device-kit.md](device-kit.md), 2026-12-29. Try `prototypes/device-panel/index.html` (open it in a browser). Each device is a card with a **face** (EQ curve, compressor gain-reduction and transfer curve, Sampler waveform, a plugin's name and maker) over **up to 8 large, plain-named controls**; an arrow shows the rest. Any card **collapses** to a slim tile (category icon, name, a tiny live visual). A thin **level meter between devices** shows the signal as it passes through the chain; a bypassed device dims its stretch. The track's colour runs along the panel's top, and the panel's top edge drags it taller. The prototype is throwaway; what survives a playtest gets specced with the device UI kit.
