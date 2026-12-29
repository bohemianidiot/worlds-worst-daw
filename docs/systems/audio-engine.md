# Audio engine (roadmap 1.1–1.2)

Status: **Approved**, 2026-11-21.

This step gets sound out of the audio interface: picking the device (1.1), then play/stop, tempo and a metronome you can hear (1.2). There's no timeline, tracks or recording yet. Those come in 1.4 and 2.1.

## What Stephen will notice

### Audio device (1.1)
- **First launch is silent and automatic.** If there are no saved settings, the app picks a device by itself in this order: a Focusrite or Steinberg ASIO driver, then any other ASIO driver, then the Windows default output (WASAPI). There's no prompt.
- **Status readout** in a thin strip along the bottom of the main window, always visible. Example: `Focusrite USB ASIO · 48 kHz · 128 samples · out 4.1 ms`. Clicking it opens Audio Settings.
- **Audio Settings window**: opened from *Options → Audio Settings…*, with **Ctrl+,** (DRAFT shortcut), or by clicking the readout. It's a separate window you close when you're done. It shows:
  - Driver type (ASIO / Windows Audio), device, sample rate, buffer size, active inputs and outputs.
  - For ASIO, the stock **Control Panel** button that opens the driver's own panel (on the Scarlett, the buffer size is set there).
  - Latency, in both ms and samples: input, output and round trip.
  - A **Preferences** section (see 1.2).
- **Changes apply immediately** and survive a restart. Nothing needs saving.
- **Unplugging the interface** (at startup or mid-session) never crashes the app and never opens a blocking popup. If it happens:
  - The transport stops.
  - The app falls back to the next device in the first-launch order.
  - A non-blocking notice says what happened ("Scarlett 2i2 disconnected; using Speakers (Realtek)").
  - When the device comes back, the app switches back to it.

### Transport and metronome (1.2)
- **A transport strip** along the top of the main window (icons and one metre control since 22.4, away week, DRAFT shapes and order):
  - **Play/Stop** (a triangle, a square while playing), **Record**, **Loop**, **Punch**, **Overdub** and **Capture** are icons, each with a tooltip naming it and its key. A theme that asks for letters in place of icons gets the words. **Space** toggles Play.
  - **Position** in bars.beats.ticks and in min:sec. It counts from bar 1 (there's no timeline until 1.4).
  - **BPM**: 20–300 with two decimals (Tracktion's range; it read 20–999 until 9.3, but the engine never went past 300). Type a value, or drag up and down on it. It shows and sets the tempo in effect at the playhead (timeline.md, 9.3).
  - **Tap**, beside the BPM (`transport.tapTempo`, so it can have a key or a controller button): tap in time and from the fourth tap the tempo at the playhead follows, to one decimal; the button counts the first three. A pause of two seconds starts again. One undo step for a run of taps. Greyed while recording. The same `TapTempo` as the Audio panel's *Tap*.
  - **The metre** is one list: 1/4 to 16/4 (a song from before 9.3 in eighths also lists n/8), the signature in effect at the playhead. Tempo and metre are greyed out while recording.
  - **Metronome:** an icon that turns the click on and off, with a small button beside it for the **count-in** (none, 1 bar, 2 bars; it shows 1 or 2 when one is set), which a right-click on the metronome opens too. The **click volume** slider follows.
  - **Prior art** (22.4's table): Logic's and Live's control bars are icons, keep the metronome and count-in together (Logic's count-in is in the metronome's menu, Live's beside its metronome), and show the signature as one field; Live has *Tap* beside the tempo. From memory, not re-checked.
- **The click** uses the engine's built-in pair of samples: the high click on beat 1 of each bar and the low click on the other beats. It plays through the main outputs, and only while playing.
- **Click volume** goes from 20% to 100%. That's the range the engine allows. The toggle silences the click completely.
- **What Stop does** is a setting in *Settings ▸ Playback*:
  - **Return to where Play began** (DRAFT default, Pro Tools style). Pressing Play again replays the same passage.
  - **Stay where stopped.** Pressing Stop a second time while stopped jumps to bar 1 (Ableton style).
  - **Return to the start.** Stop always goes to the song's start (Stephen's 9.0c playtest).
- **Right-click Play/Stop** (9.0c): *Stop returns to where Play began*, *Stop stays where stopped*, *Stop returns to the start* (the same setting as in Settings, ticked as it is) and *Go to start*, all actions (actions.md).
- **Go to start** (**Home**, DRAFT; roadmap 8.0, Stephen's playtest 2026-12-09): the playhead goes to the start of the song. While playing, playback carries on from the start, and in *Return to where Play began* mode Stop then returns to the start (the start is now where this playback began). Ignored while recording. A named action (`transport.goToStart`, actions.md), so the shortcut editor and MIDI mapping (11.2) reach it. `Transport::jumpTo`, which marker jumps share (timeline.md); tested beside the Stop behaviours.
- **What persists:**
  - App-wide and kept across restarts: device settings and the Stop behaviour.
  - Song settings, which reset on restart until project save/load arrives (2.2): BPM, time signature, metronome on/off and click volume. Defaults are 120 BPM, 4/4, metronome on, volume 70%.
- **The look:** plain JUCE default widgets until theme tokens (1.3). Spacing and sizes come from one place of named constants, so 1.3 only has to swap them. From 1.3 on, the look is specced in [theme.md](theme.md), and in 1.4 the Audio Settings window becomes the Settings window (same shortcut, same contents, plus Appearance).

## Technical design

### ASIO SDK
- Steinberg's official ASIO SDK 2.3.4 download, used under its **GPLv3 option** (dual-licensed since October 2025).
- Only the files JUCE needs (the headers `iasiodrv.h`, `asio.h` and `asiosys.h`) are committed under `external/asiosdk/common/`, with the SDK's `LICENSE.txt`. It's vendored rather than a submodule because Steinberg publishes a zip, not an official git repository.
- The version and the zip's SHA-256 are recorded in `decisions.md`.
- The app target sets `JUCE_ASIO=1` and adds `external/asiosdk/common` to the include path.
- No ASIO logo anywhere. The word appears only as the driver type name, which is what JUCE reports.

### Engine and settings
- One `tracktion::Engine`, created in `Application::initialise` before the window and destroyed after it.
- A small `PropertyStorage` subclass names the app `WorldsWorstDAW`, so settings land in `%APPDATA%\WorldsWorstDAW\`. It also reports the app version.
- Device setup is saved and restored by Tracktion's own `DeviceManager` (`SettingID::audio_device_setup` / `audiosettings`). We don't write any persistence code for it.
- The Audio Settings window wraps JUCE's `AudioDeviceSelectorComponent` on the engine's `juce::AudioDeviceManager`, plus our latency rows and the Preferences section. Write no custom device UI unless the stock one can't do something listed above.

### First-launch device pick
- Runs only when there's no saved device setup.
- The preference order is a pure function: it takes the available (type, device name) pairs and returns the pick. That keeps it unit-testable without hardware.
- Match: type `ASIO` with a name containing `Focusrite` or `Steinberg`, then any `ASIO`, then the `Windows Audio` default output.

### Device loss
- The device the user chose (or the first-launch pick) is the **wanted** device. It's saved under its own key in our `PropertyStorage`, because Tracktion's saved setup follows whatever device is open. That way quitting while on a fallback doesn't forget the interface.
- **At startup**, if the wanted device isn't what came up running, open it. If it won't run, it's lost.
- **Mid-session**, listen for the `AudioDeviceManager` change broadcast on the message thread. A pure function (`classifyDeviceChange`, unit-tested) decides what each broadcast means. Its inputs are the wanted device, an explicit *lost* flag, the fallback, the device the manager is set to, whether that device is running, and whether its driver still lists the wanted device.
- **Lost** means the wanted device is selected but not running (ASIO drivers stay listed when unplugged, so the device simply stops), or its driver no longer lists it and JUCE switched by itself (Windows Audio).
- **On a loss:** stop the transport, open the first device in the first-launch order that actually runs (skipping the lost one), and show the notice. If nothing runs, close the device and wait.
- **A pick that won't open** (2026-12-26: AirPods as the input beside speakers they share no sample rate with): the app goes back to the devices that last ran and says *Those devices wouldn't open together. Still on Speakers and Microphone.* It waits half a second first, because JUCE restarts a device that changed by itself, closed for a moment, and that isn't a loss. An input unplugged on its own is replaced by the system's usual one, on the same output. An ASIO device that stops is a loss, as above.
- **Recording when a device starts** (the fallback after a loss, or the same one with another buffer size or sample rate): the recording ends there and its takes are kept (`TakesOutliveDevice`). Tracktion remakes its inputs then, and would delete what they were recording.
- **While lost:** whenever the set of listed devices changes (hardware was plugged or unplugged), retry the wanted device after 1 s. If it doesn't run, reopen the fallback. A driver's own reset requests don't change the list, so they don't trigger retries.
- A running device the user switches to in Audio Settings becomes the new wanted device, so the old one is not "lost". Picking the current fallback itself is indistinguishable from staying on it, so the interface still takes over when it returns.

### Devices on the Mac
- **The crash** (Stephen's Mac, 2026-12-24, choosing AirPods in Settings): on Core Audio's own thread, in `AudioIODeviceCombiner::restartAsync` > `close`, a jump to address 1, while the message thread was changing the device. JUCE makes a separate input and output into one device, `AudioIODeviceCombiner`, which closes and restarts itself on whichever thread Core Audio reports a change, with no lock shared with opening, closing or deleting it on the message thread. Nor does taking a listener off wait for one already being told. So a device could be used after it was deleted. That is the reading of the report and JUCE's code; it hasn't been reproduced.
- **What we do** (`src/platform/DeviceChanges_mac.mm`): the build renames the two Core Audio functions JUCE adds and removes its listeners with, so they come to ours. Ours passes each change on by a message, to a listener that's still there. Every device is opened, changed, told and deleted on the message thread, so none of it can overlap. JUCE itself isn't touched; JUCE 9 replaces the combiner with one of the system's own. When JUCE moves to it, see whether this can go.
- **Not tested with a real Bluetooth device:** CI has none. The tests check that a change made on another thread reaches a listener on the message thread, and never one that has gone.

### Latency readout
- Input and output latency come from `AudioIODevice::getInputLatencyInSamples` / `getOutputLatencyInSamples`. Round trip is in + out, which matches Tracktion's `DeviceManager::getRecordAdjustmentSamples`.
- ms = samples × 1000 ÷ sample rate. Shown to one decimal.
- The readout refreshes on every device change broadcast. It doesn't poll.

### Song state (the Edit)
- One in-memory `tracktion::Edit`, owned by the app beside the Engine. It's the single source of tempo, time signature and click state.
- Use Tracktion's existing properties: the tempo sequence's first tempo and time signature, `Edit::clickTrackEnabled`, `clickTrackEmphasiseBars` (always on) and `clickTrackGain`.
- The click is rendered by Tracktion's `ClickNode` with its built-in `bigclick`/`littleclick` samples. **No new DSP.**
- The Edit is not saved (2.2 owns the project file).

### Transport
- `TransportControl::play` / `stop`, driven from the UI on the message thread.
- **Return mode:** when Play is pressed, store the transport position. On Stop, `setPosition` back to it.
- **Stay mode:** Stop leaves the position where it is. Stop while already stopped calls `setPosition(0)`.
- The mode is an enum stored in our `PropertyStorage`. The logic lives in one small class that the UI calls, so it can be tested with a real Edit and no device.
- The position readout refreshes at screen rate from a UI timer that reads the transport position. It does nothing on the audio thread.

### Real-time
No code of ours runs on the audio thread in 1.1–1.2. The engine's graph renders everything, and UI changes go through Tracktion's message-thread APIs. The commit messages say so.

### Code layout
```
src/engine/AudioEngine.{h,cpp}      Engine, PropertyStorage, Edit, first-launch pick, device-loss handling
src/engine/Transport.{h,cpp}        Play/stop and the Stop-behaviour rule
src/ui/AudioSettingsWindow.{h,cpp}  device selector + latency rows + Preferences
src/ui/TransportBar.{h,cpp}         top strip
src/ui/StatusBar.{h,cpp}            bottom readout
src/ui/Layout.h                     named spacing/size constants (deleted in 1.3; see theme.md)
src/Main.cpp                        composes the above
```

## Tests
Link `tracktion::tracktion_engine` into `WorldsWorstDAWTests` (it only links `juce_core` today). Tests never open a real audio device.

- **Device preference (1.1):** the pick for a set of device lists: Scarlett ASIO + Realtek WASAPI → Scarlett. UR44C ASIO → UR44C. Unknown ASIO + WASAPI → the ASIO device. WASAPI only → the default output. Empty list → none.
- **Settings round trip (1.1):** write the Stop behaviour to a `PropertyStorage` pointed at a temp folder, recreate it, read it back.
- **Click timing (1.2):** render 2 bars offline with the click on, at 48 kHz:
  - At 120 BPM in 4/4: onsets at every multiple of 24 000 samples (±1 sample), and only there.
  - Bar 1 onsets have a higher peak than the other beats.
  - Repeat in 3/4, and at 97.5 BPM (onsets at multiples of 29 538.46, rounded, ±1).
  - Click off: the render is silent.
- **Stop behaviour (1.2):**
  - Return mode: play from 2.0 s, move to 5.0 s, stop → 2.0 s.
  - Stay mode: same sequence → 5.0 s, then a second stop → 0.

## Steps
- **1.1 Audio device setup:** ASIO SDK, Engine and PropertyStorage, Audio Settings window, status readout, first-launch pick, device-loss fallback. Tests: device preference, settings round trip.
- **1.2 Transport and metronome:** Edit, transport strip, BPM, time signature, metronome toggle and volume, Stop-behaviour preference, Space shortcut. Tests: click timing, stop behaviour.

**Done when** the tests pass, and on the Scarlett 2i2 (ASIO):
1. First launch picks Focusrite USB ASIO with no prompt. The readout's buffer size matches Focusrite's control panel.
2. Changing the buffer size updates the latency numbers, and the setting is still there after a restart.
3. Play → the click is audible in headphones, accented on beat 1, steady at 60, 120 and 180 BPM and in 3/4.
4. Unplugging the Scarlett while playing stops the transport and shows the notice, and the app keeps running. Replugging switches back.
5. Both Stop behaviours do what they say.

## Out of scope
Count-in and pre-roll (with recording, 2.1), tempo or time-signature changes partway through a song (built in 9.3: timeline.md), choosing custom click sounds in the UI, MIDI click output, more than one interface at a time, the themed look (1.3, see theme.md), timeline and playhead (1.5), and saving song settings (2.2).
