# Mixer (roadmap 4.1–4.6)

Status: **Draft by Claude**, 2026-11-22, per decisions.md "Pace". Taste choices are marked DRAFT. Building (4.1 done 2026-11-23).

A Pro Tools-grade mixer (pitch pillar 6), cut down to milestone 4: faders, pan, mute/solo and meters; delay compensation shown in the UI; a stock EQ, compressor and limiter; buses and pre/post sends; sidechain as routing with a routing matrix; and RMS + LUFS on the main bus. Groups/VCAs, solo-safe and the mastering-chain presets come later. Tracktion Engine supplies the mixing graph, so most of our code is UI and three DSP devices.

## What Stephen will notice
- **Mixer view** (4.1). *View ▸ Arrangement* (Ctrl+1) and *View ▸ Mixer* (Ctrl+2) swap the middle of the window (DRAFT shortcuts); the transport strip, device panel and status strip stay. The device panel follows the selected track in both views, and clicking anywhere on a strip (its controls included) selects its track.
- **Channel strip**, one per track, left to right in track order, `size.strip.width` wide (DRAFT 84):
  - top to bottom: a colour bar with the track name (double-click renames); the output picker (4.4: *Main*, or a bus); sends (4.4); a pan knob; M and S; the fader beside a stereo meter; the fader's dB readout; and the track's added latency (4.2, `+1.5 ms`, shown only when non-zero).
  - **Fader**: −∞ … +6 dB (DRAFT), unity marked, double-click returns to 0 dB, Ctrl-drag for fine moves (1/10, DRAFT), wheel to nudge, right-click for MIDI learn. It's the track's Tracktion Volume & Pan, so it's undoable, automatable later and saved with the song. Its travel is the height left over in the strip, up to `size.fader`, so short windows squeeze the fader instead of cutting off the strip.
  - Rename is one undo step, from the strip or the track header. Mute and solo aren't undoable (Tracktion keeps them out of the song's undo, as Pro Tools does).
  - **Meters**: peak, post-fader, green / amber above −12 dBFS / red at 0 dBFS (`meter.ok/hot/clip`), with a 1.5 s peak-hold line and a clip light that stays on until clicked (DRAFT times).
- **Main strip** at the right edge: fader and meters for the master output, plus (4.6) a loudness box: *Momentary*, *Short-term*, *Integrated* LUFS and *RMS* (dBFS), with Reset. The master's devices (the mastering chain) show in the device panel when the Main strip is selected.
- **Track colours** (4.4): each new track gets the next colour from the theme's `track.palette` (DRAFT 8 colours); right-click the strip name → *Colour ▸*. Buses get colours too, and a strip's output picker shows the bus colour.
- **Delay compensation** (4.2): tracks with latency-adding devices (a lookahead limiter, linear-phase plugins) stay in time with the rest, automatically and always on. Each card already shows its own latency; each strip shows its track's total, and the status strip's device readout gains `· PDC 3.0 ms` (the largest track latency) when there is any.
- **Stock EQ, Compressor, Limiter** (4.3), in *+ Device ▸ Stock*, all with smoothed parameters:
  - **EQ** (DRAFT 6 bands): low cut (12/24 dB/oct), low shelf, two bells, high shelf, high cut; each band has on, frequency, gain (−18…+18 dB, not for the cuts), Q. A frequency-response curve on the card is a later step; for now the generic knobs.
  - **Compressor**: threshold (−60…0 dB), ratio (1…20), attack (0.1…100 ms), release (10…1000 ms), knee (0…12 dB), makeup (0…24 dB), mix (0…100%), and a read-only **GR** (gain reduction) value on the card. Sidechain source in 4.5.
  - **Limiter**: ceiling (−12…0 dBFS, default −1), release (1…500 ms), lookahead fixed at 1.5 ms (DRAFT), which it reports as latency, so it's the device that proves 4.2.
- **Buses and sends** (4.4). *+ Track ▸ Bus* adds a bus track (no input, no clips; a `B` badge in its header and strip). A strip's **output** goes to Main or any bus. **Sends**: the strip's *+ Send* lists buses; each send is a small row with the bus name, a level knob and a pre/post toggle (DRAFT default post). Right-click → Remove. Sends and outputs are undoable and saved.
- **Sidechain** (4.5). Devices that accept a sidechain (our Compressor; plugins that declare one) get a *Sidechain: none ▾* picker in the card header listing tracks and buses.
- **Routing matrix** (4.5): *View ▸ Routing* opens a window with tracks as rows and *Main* plus each bus as columns. A filled dot is the track's output (one per row; click to move it), a ring is a send (click to add/remove at 0 dB post), and sidechain feeds show as a small `SC` in the cell. Everything in it is also reachable from the strips.

## Technical design
- **Mixing graph = Tracktion's.** Fader/pan = the track's `VolumeAndPanPlugin` (`faderOf (track)`). **Main = the master track's own chain**: its mastering devices, then a `VolumeAndPanPlugin` (the Main fader) and a `LevelMeterPlugin`, added by `ensureMainChain` on every song open. Tracktion's `edit.getMasterVolumePlugin()` runs *after* the master plugins, so a meter in the master list would read pre-fader; it stays at unity, unused (decisions.md 2026-11-23). Outputs = `track.getOutput().setOutputToTrack (bus)` / `setOutputToDefaultDevice`. A **bus** is an `AudioTrack` whose state carries `bus="1"` (our property, like `instrument`), with no input assigned. Sends = Tracktion `AuxSendPlugin` on the source, `AuxReturnPlugin` on the bus, sharing a bus number; **pre/post = where the send sits relative to the Volume & Pan plugin** in the plugin list (pre: before it; post: after it). The device chain filter (`deviceChain`) also hides AuxSend/AuxReturn, since strips show them.
- **PDC**: Tracktion's playback graph compensates latency automatically (`te::Plugin::getLatencySeconds`, summed by the graph). Our job is to report it: `trackLatency (track)` sums its plugins' latency (bypassed ones too: Tracktion keeps them in the live graph, delay and all), `compensatedLatency (edit)` is the largest, and stock devices with lookahead override `getLatencySeconds`. A test renders an impulse through a dry track and a track with a test-only 72-sample latency device and checks both arrive at the master on the same sample (built 4.2, before the limiter).
- **Meters**: strips read Tracktion's `LevelMeasurer` (the track's `LevelMeterPlugin`, `measurer.addClient`) on the UI's 30 Hz timer; peak-hold and clip are UI state. The master meter uses the master `LevelMeterPlugin`. Ballistics (DRAFT constants in `MixerView.cpp`): −60 dBFS floor, 24 dB/s fall.
- **Undo** re-reads parameters (`wwd::undo`/`redo`): Tracktion restores a parameter's saved value on undo but not the value it plays. `ParameterGesture` (knobs and faders) writes a never-moved value outside undo first, so undo always restores a value rather than removing it.
- **Loudness** (4.6): a hidden `LoudnessMeterPlugin` (built-in type, not shown in the device chain) at the end of the master's plugin list implements ITU-R BS.1770-4 / EBU R128: K-weighting (two biquads), 400 ms momentary and 3 s short-term windows on 100 ms blocks, gated integrated loudness (−70 LUFS absolute, −10 LU relative). Audio-thread side writes block energies into a lock-free ring; a message-thread reader does the gating. RMS is a 300 ms window (DRAFT).
- **Stock DSP** (4.3) builds on `juce::dsp` (`IIR::Coefficients` for EQ bands, own envelope follower for the compressor so GR can be read, `dsp::DelayLine` for the limiter's lookahead), as `te::Plugin` subclasses registered in `registerStockDevices`. GR is published as an atomic and shown by a read-only knob variant (the card's knob, not draggable).
- **Sidechain**: `Plugin::setSidechainSourceID (trackID)`; our Compressor declares `canSidechain()` and reads the sidechain channels Tracktion appends to its buffer. Verify the channel layout in 4.5 before relying on it.
- **Track colours**: Tracktion's track `colour` property; the palette is a theme token list `roles.track.palette` (new token type: a list of colours).
- **Mixer view** components: `MixerView` (horizontal `Viewport` of strips + the Main strip, one `Strip` class for both), `RoutingWindow`. Like the device panel, it polls the song at 30 Hz: it rebuilds the strips when the track list changes and refreshes every control and meter.

## Theme tokens added (DRAFT values)
| Token | Graphite | Use |
| --- | --- | --- |
| `size.strip.width` | 84 | channel strip width |
| `size.fader` | 220 | fader travel, at most (the fader cap reuses `size.knob` × `size.toggle`) |
| `size.meter` | 6 | one meter bar's width |
| `roles.track.palette` | 8 colours | new-track colours |
| `roles.meter.peakHold` | #E4E6EA (as `text.primary`; roles can only name palette entries) | peak-hold line |

## Tests
- Fader and pan move the track's Volume & Pan; undo restores them.
- PDC: impulse through a dry track and a limiter track lands on the same master sample.
- EQ: a bell at +6 dB, 1 kHz raises a 1 kHz sine by 6 dB (±0.2) and leaves 100 Hz within 0.2 dB. Low cut at 100 Hz: −3 dB at 100 Hz (±0.5).
- Compressor: 4:1 at −20 dB threshold, hard knee, a steady −8 dBFS sine settles at −17 dBFS (±0.5); GR reads 9 dB.
- Limiter: a +6 dBFS burst never exceeds the −1 dBFS ceiling; reports 1.5 ms latency.
- Sends: a post send at 0 dB delivers the source to the bus; muting the fader silences a post send and not a pre send.
- Routing round-trip: outputs, sends (pre/post, level), bus flags and colours survive save and open.
- Loudness: EBU Tech 3341 case 1 (stereo 1 kHz sine at −23 dBFS) reads −23.0 ±0.1 LUFS momentary/short-term/integrated; gating ignores −80 dBFS silence.

## Steps
- **4.1** View switch, mixer view, channel strips (colour bar, pan, M/S, fader, peak meters), Main strip.
- **4.2** Latency per track and PDC readout; the PDC test (with a test-only latency device until the limiter lands, or build 4.3's limiter first). `[F]`
- **4.3** EQ, Compressor (with GR), Limiter.
- **4.4** Buses, outputs, pre/post sends, track colours.
- **4.5** Sidechain picker, routing matrix window.
- **4.6** Loudness meter (LUFS + RMS) on the Main strip.
