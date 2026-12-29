# Mixer (roadmap 4.1–4.6)

Status: **Draft by Claude**, 2026-11-22, per decisions.md "Pace". Taste choices are marked DRAFT. Built 2026-11-23 (4.1–4.6); playtested 2026-12-02.

A Pro Tools-grade mixer (pitch pillar 6), cut down to milestone 4: faders, pan, mute/solo and meters; delay compensation shown in the UI; a stock EQ, compressor and limiter; buses and pre/post sends; sidechain as routing with a routing matrix; and RMS + LUFS on the main bus. Groups/VCAs, solo-safe and the mastering-chain presets come later. Tracktion Engine supplies the mixing graph, so most of our code is UI and three DSP devices.

## What Stephen will notice
- **Mixer view** (4.1). *View ▸ Arrangement* (Ctrl+1) and *View ▸ Mixer* (Ctrl+2) swap the middle of the window (DRAFT shortcuts); the transport strip, device panel and status strip stay. The device panel follows the selected track in both views, and clicking anywhere on a strip (its controls included) selects its track.
- **Channel strip**, one per track, left to right in track order, `size.strip.width` wide (DRAFT 84):
  - top to bottom: a colour bar with the track name (double-click renames); the output picker (4.4: *Main*, or a bus); the **Inserts**, **Sends** and **Pan** parts ("Inserts and parts" below); M and S; the fader beside a stereo meter; the fader's dB readout; and the track's added latency (4.2, `+1.5 ms`, a line that's there only while some track has any).
  - **Fader**: −∞ … +6 dB (DRAFT), unity marked, double-click returns to 0 dB, Ctrl-drag for fine moves (1/10, DRAFT), wheel to nudge, right-click for MIDI learn. It's the track's Tracktion Volume & Pan, so it's undoable, automatable later and saved with the song. Its travel is the height left over in the strip; the parts above it make way until it has `size.fader`.
  - Rename is one undo step, from the strip or the track header. Mute and solo aren't undoable (as in Pro Tools); who solo lets through is in "Solo" below.
  - **Meters**: peak, post-fader, green / amber above −12 dBFS / red at 0 dBFS (`meter.ok/hot/clip`), with a 1.5 s peak-hold line and a clip light that stays on until clicked (DRAFT times). An armed track that isn't monitored shows its input while stopped or recording, and its clips while playing back (12.5). With I (monitoring) on you hear, and see, both.
- **CPU** (12.6): the status strip ends with how much of each audio buffer's time the song takes; near 100% means dropouts.
- **MIDI** (10.1): the strip starts with the word MIDI, which lights in the accent while notes, knobs or wheels come in from any MIDI input that's on.
- **The mixer's … menu** adds an audio, MIDI or beat track or a bus (10.1).
- **Main strip** at the right edge: fader and meters for the master output, plus (4.6) a loudness box under its name: `Now` (momentary, 0.4 s), `3 s` (short-term), `Song` (integrated, since Reset) in LUFS and `Avg` (RMS) in dBFS (DRAFT labels; each line's tooltip explains it in plain words), `—` until there's enough signal, and **Reset**. Integrated loudness keeps counting while the arrangement is showing. The master's devices (the mastering chain) show in the device panel when the Main strip is selected.
- **Track colours** (4.4): each track gets the next colour from the theme's `track.palette` (DRAFT 8 colours, by position in the track list; songs from before 4.4 get theirs when opened); right-click the strip name → *Colour ▸*. Buses get colours too, and a strip's output picker is underlined in the destination bus's colour. The arrangement's header stripe still shows the track type.
- **Delay compensation** (4.2): tracks with latency-adding devices (a lookahead limiter, linear-phase plugins) stay in time with the rest, automatically and always on. Each card already shows its own latency; each strip shows its track's total, and the status strip's device readout gains `· PDC 3.0 ms` (the largest track latency plus Main's own devices, which delay everything) when there is any.
- **Stock EQ, Compressor, Limiter** (4.3), in *+ Device ▸ Stock*, all with smoothed parameters:
  - **EQ** (DRAFT 6 bands): low cut (12/24 dB/oct), low shelf, two bells, high shelf, high cut; each band has on, frequency (20 Hz…20 kHz), gain (−18…+18 dB, not for the cuts), Q (0.1…10; the cuts have a 12/24 slope instead). Knob names are short (`LC freq`, `B1 gain`, DRAFT). Defaults (DRAFT): cuts off at 30 Hz / 18 kHz; shelves and bells on and flat at 100 Hz, 400 Hz, 2.5 kHz, 8 kHz. Switching a shelf or bell off glides it flat; a cut switches instantly. A frequency-response curve on the card is a later step; for now the generic knobs.
  - **Compressor**: threshold (−60…0 dB, default −18), ratio (1…20, default 4), attack (0.1…100 ms, default 10), release (10…1000 ms, default 100), knee (0…12 dB, default 6), makeup (0…24 dB), mix (0…100%), and a live **GR 9.0 dB** (gain reduction) readout in the card's header. Sidechain source in 4.5.
  - **Limiter**: boost (0…+24 dB, default 0: turns the sound up before limiting, so it gets louder without passing the ceiling), ceiling (−12…0 dBFS, default −1), release (1…500 ms, default 50), lookahead fixed at 1.5 ms (DRAFT), which it reports as latency (shown on its card and strip).
- **Buses and sends** (4.4). *+ Track ▸ Bus* adds a bus track named `Bus N` (no input, no clips: clips can't be dragged onto it; a `B` badge in its header, in place of R / I / input, and beside its strip name). A strip's **output** picker (under the name) goes to Main or any bus that doesn't already feed this track, so routing never loops. **Sends**: the *+* of the strip's Sends part lists the buses it doesn't send to yet; each send is a small row with the bus name, a level dial (double-click for 0 dB; its tooltip reads the level) and **P** (lit = pre-fader; DRAFT default post). Right-click a send → *Remove send*. Sends and outputs are undoable and saved. A new bus takes the lowest free `Bus N`. Deleting a bus sends the tracks that went to it back to Main and removes the sends to it, in the same undo step.
- **Sidechain** (4.5). Devices that accept a sidechain (our Compressor; plugins that declare more inputs than outputs) get a picker in the card header: *No sidechain*, then `SC: <track>` for each track and bus except the device's own and those its track already feeds (a sidechain counts as feeding, so no loops). Deleting the source track unkeys the device, in the same undo step.
- **Routing matrix** (4.5): *View ▸ Routing...* opens a window with tracks (and buses) as rows and *Main* plus each bus as columns, the row names marked with their colour. A filled dot is the track's output (one per row; **click** a cell to move it there), a ring is a send (**right-click** a bus cell to add one at 0 dB post, or remove it), a dash marks a cell that would make a loop, and `SC` marks a track keying a device on that column's track. Everything in it is also reachable from the strips. It follows changes made elsewhere (it repaints on song changes).

## Technical design
- **Mixing graph = Tracktion's.** Fader/pan = the track's `VolumeAndPanPlugin` (`faderOf (track)`). **Main = the master track's own chain**: its mastering devices, then a `VolumeAndPanPlugin` (the Main fader) and a `LevelMeterPlugin`, added by `ensureMainChain` on every song open. Tracktion's `edit.getMasterVolumePlugin()` runs *after* the master plugins, so a meter in the master list would read pre-fader; it stays at unity, unused (decisions.md 2026-11-23). Outputs = `track.getOutput().setOutputToTrack (bus)` / `setOutputToDefaultDevice`. A **bus** is an `AudioTrack` whose state carries `bus="1"` (our property, like `instrument`), with no input assigned and an `AuxReturnPlugin` first in its chain (a device added to a bus goes after it). Sends = Tracktion `AuxSendPlugin` on the source, `AuxReturnPlugin` on the bus, sharing a bus number (the lowest no send or return uses, so a send left by a deleted bus stays silent); **pre/post = where the send sits relative to the Volume & Pan plugin** in the plugin list (pre: before it; post: after it). Sends, returns, the fader and the meters carry the `mixer` role (devices.md "Plugin roles"), so the device panel (`deviceChain`, role `device`) never shows them; strips do.
- **PDC**: Tracktion's playback graph compensates latency automatically (`te::Plugin::getLatencySeconds`, summed by the graph). Our job is to report it: `trackLatency (track)` sums its plugins' latency (bypassed ones too: Tracktion keeps them in the live graph, delay and all), `compensatedLatency (edit)` is the largest plus the master track's own latency, and stock devices with lookahead override `getLatencySeconds`. A test renders an impulse through a dry track and a limiter track (72 samples at 48 kHz) and checks both arrive at the master on the same sample.
- **Meters**: strips read Tracktion's `LevelMeasurer` (the track's `LevelMeterPlugin`, `measurer.addClient`) on the UI's 30 Hz timer; peak-hold and clip are UI state. The master meter uses the master `LevelMeterPlugin`. Ballistics (DRAFT constants in `src/ui/LevelMeter.h`, shared with the track headers): −60 dBFS floor, 24 dB/s fall.
- **Undo** restores what a parameter plays (devices.md, "Undo restores what a parameter plays", 9.0).
- **Loudness** (4.6): a hidden `LoudnessMeterPlugin` (built-in type, not shown in the device chain) at the end of the master's plugin list implements ITU-R BS.1770-4 / EBU R128: K-weighting (two biquads), 400 ms momentary and 3 s short-term windows on 100 ms blocks, gated integrated loudness (−70 LUFS absolute, −10 LU relative). The audio thread writes one 100 ms block (K-weighted and plain mean squares) at a time into a lock-free `AbstractFifo` (1024 blocks; full only if nobody reads for 100 s); `update()` on the message thread (the mixer's 30 Hz timer, shown or not) keeps the last 3 s and every 400 ms gating window and does the gating (in mean squares, so a long song costs no logarithms). Reset bumps a generation number that each block carries, so blocks measured before it are dropped. Tests: EBU Tech 3341 cases 1 and 3. RMS is the plain mean square over 300 ms, averaged across L and R, so a sine reads 3 dB under its peak (DRAFT). K-weighting coefficients come from BS.1770's prototypes at any sample rate. The plugin is hidden from the device chain like the Level Meter.
- **Stock DSP** (4.3, `MixDevices`, `StockDsp`): `te::Plugin` subclasses of a small `StockPlugin` base (float parameters saved in state via `addFloat`, plus an optional header readout), registered in `registerStockDevices` with `wwd`-prefixed type names (Tracktion's own built-ins already use `compressor`). Nothing allocates on the audio thread: EQ bands are our own RBJ biquads (coefficients are plain numbers, recomputed from smoothed values every 32 samples; cuts are 1 or 2 Butterworth sections); the compressor is a peak detector (falls at the release rate) → soft-knee gain computer → attack/release smoothing in dB, with GR published as an atomic and shown as the card header's readout; the limiter takes the minimum target gain over a lookahead window, averages it over the lookahead so the gain is never above what the delayed sample needs, then releases. The compressor's threshold, ratio, knee and times and the limiter's ceiling are read once per block, not smoothed: the gain smoothing and the lookahead ramp already keep them from clicking. Each device clears its state on `reset()` (stop, seek).
- **Sidechain**: `setSidechain` = `Plugin::setSidechainSourceID (trackID)` (one undo step) plus, the first time, Tracktion's `guessSidechainRouting` wires (0→0, 1→1, and the source's L/R into inputs 2/3, 0-based). Our Compressor names four inputs (`getChannelNames`), which makes `canSidechain()` true; when keyed, its buffer has the source on channels 2 and 3 and its detector listens there (verified by a test that renders a tone track keying a silent one).
- **Track colours**: our track property `paletteColour` holds an index into the theme's `roles.track.palette` (a new token type: a JSON list of hex colours; unlike single colour roles it can't name palette entries, which keeps the parser simple), so colours follow the theme (Tracktion's own `colour` property would pin one RGB value). `ensureTrackColours` gives every track without one its list position, on song open and when a track is added.
- **Mixer view** components: `MixerView` (horizontal `Viewport` of strips + the Main strip, one `Strip` class for both), `RoutingMatrix` (a panel since docking 11.3e). Like the device panel, it follows the song through `SongWatcher`: on a song change it rebuilds the strips if the track list changed and re-reads each strip's output and sends (they walk the routing graph); every frame it refreshes the controls and meters. The routing matrix repaints on song changes.

## Inserts and parts (22.4)
**Purpose.** Pillar 6 names inserts first, and the strips had none: to see or move a compressor you selected the track and opened Devices. And at 1,280 by 720 points a fader had 50 points of travel, because everything above it kept its full size. Pillars: 5 (panels resize), 6, 9 (sizes are yours).

**Prior art.** *Pro Tools*: inserts at the top of each strip; dragging one moves it, Alt-drag copies it with its settings, to other tracks too; dropping on an insert replaces it; which parts of the strip show is one choice for the whole window ([Avid](https://apps.avid.com/proToolsFirstHelp/version12.0/enu/Pro%20Tools%20First%20Help/plugs1.plugins.40.10.html)). *Cubase*: Alt-drag copies an insert between channels in the mixer, not in the project window's inspector, which people ask for ([forum](https://forums.steinberg.net/t/copy-paste-insert-fx/645767)); parts of the strip fold for all channels at once (from memory). *Studio One*: devices are dragged between channels (from memory). **Borrowed:** drag moves, Alt-drag copies, one size for all strips. **Not:** replacing on drop (a drop goes between, with a line showing where), Pro Tools' ten fixed slots.

**Inserts.**
- A slim row for each device in the chain's order, on every strip, Main's too. A **rack** is a row with a fold mark, its devices set in under it; the fold is the rack's own, so Devices shows the same. A rack's chains are rows inside it (an empty one shows in Devices only). A beat track's rows are one line, *12 sounds*.
- **Click** opens it: the Devices panel comes up with it picked, and a plugin's own window opens. Its **light** switches it off and on (a rack's, all of it). **Right-click** has the Devices panel's menu for it. ***+*** in the part's heading, or a click below the last row, adds a device.
- **Drag** moves it, along the strip or to another one; **Alt** as you let go copies it. A line shows where it goes; anywhere on the strip off its inserts is after the last. A strip that can't take it stays unmarked. A drag from the Devices panel's cards lands here too, and Alt copies there as well. One undo step.
  - The rules are the Devices panel's: MIDI effects, then the instrument, then effects. A device alone can go into a rack or out of it. A rack goes whole, with its macros and what's folded. An instrument takes the place of the other MIDI track's own. A chain moves in Devices only.
  - What moves it comes along or goes on moving it, as with a paste (editing.md). A **move keeps its automation**, its rack's macros' and chains' too; an LFO that comes along is a copy, and its own knobs' automation stays behind. A copy starts without any (as paste does).
  - A frozen track's strip neither gives nor takes, and its + is off (its devices rest, and its sound is a file).
- **State at a glance:** switched off: its light is out and its name faint. **Missing** on this computer: its name in the warning colour, and the tooltip says so. **Frozen:** the heading reads *Frozen*, every name is faint and no light shows.

**Parts.** Inserts, Sends and Pan on the tracks, Inserts and Loudness on Main. Each has a heading with a fold mark, and one size for all strips, so everything lines up across.
- **Fold** by the heading: folded, Inserts and Sends say how many there are, Pan becomes a small slider, Loudness shows the *Song* number.
- **Size** by dragging the line under a part: a row at a time for Inserts and Sends (what doesn't fit scrolls, and the heading says how many there are); past its heading it folds.
- **By itself (DRAFT)** a part is as tall as the fullest strip needs, and the fader gets the rest. While a fader has less than `size.fader` of travel, the parts make way in this order: Sends down to one row, Inserts to two, Pan folds, Sends fold, Inserts down to one row. Inserts never fold by themselves. Main's Loudness folds only while Main's fader has under half that. With room again they come back.
- **What you size or open by hand stays** (properties-portal.md, "Room"), as long as the fader keeps two rows' height. It's kept with the workspace. *0* for a part's rows in Properties gives it back to the rule.
- The strips' width: drag any strip's right edge, or Properties.

**Properties** (P, properties-portal.md "Other windows"). *Tool*, for the picked strip or strips: name, colour, input, output, monitor (the rows every window has), then **Level** (dB), **Pan**, **Mute**, **Solo**, **Solo-safe**; Quick actions. *Settings ▸ View*: strip width; Inserts, Sends, Pan and Loudness open or folded, and how many rows. Open in *Mixing*, folded elsewhere.

**Technical design.** `MixerParts` (`src/ui/MixerParts.h`) holds the sizes and works out what fits, away from any component. `InsertList` (`src/ui/InsertList`) is a strip's rows. `placeDevices` and `canPlaceDevices` (`SongPiece.h`) are the one way a dragged device lands, for the strips and the Devices panel: on its own track through `moveDevices`, elsewhere as a copy and paste of a `SongPiece`, less the original. New style: *Mixer inserts* (`mixer/strip/insert`).

**Connections.** Actions: `view.properties`, `device.*` through the Devices panel. Undo: every drop is one step. Automation and modulation as above. Not here: insert presets on the strip, dragging a sound or a preset onto a strip, sizing Main's width.

**Tests.** `MixerPartsTest`: the order parts make way in, by-hand sizes, saving. `MixerTest`: a device and a rack moved and copied between tracks, automation kept by a move, an instrument replaced, frozen tracks refused, one undo step. `ViewsTest`: a mixer 372 points tall has 120 points of fader travel; a click, a light and a drop on the strip; sizes kept with the workspace.

## Solo (9.0)
**Purpose.** Solo is how Stephen checks one part of a mix. Until 9.0 it was Tracktion's flag plus a patch that kept a soloed track's send buses on (solo-isolate), and that patch let through every other track feeding the same bus chain: solo a vocal that sends to a reverb which outputs to a group, and the group's drums came too. Solo-safe (pitch pillar 6) and automation both need one place that knows who is heard. Pillars: 6.

**Prior art.** *Pro Tools* (solo in place): soloing implies a mute on everything else; soloing an aux input fed by a bus goes silent, because its source tracks are implied-muted, so engineers solo-safe their returns and submix auxes (Ctrl-click the S; Avid recommends it for effect returns, and warns against solo-safing everything). Its AFL/PFL modes listen on a separate bus instead of muting. *Ableton Live*: soloing a group solos its tracks; returns stay audible while soloing when Solo In Place is on (otherwise solo cuts what goes through the sends); Exclusive Solo (the default) solos one track at a time unless Ctrl/Cmd is held; there is no solo-safe, a common complaint. *FL Studio*: plain solo hears only that mixer insert (soloing a bus leaves it silent, a common complaint); Alt-solo solos the insert and everything routed to and from it; an option restores the previous mute pattern after a solo. *Tracktion*: a soloed bus solos its direct inputs only, one level. What makes solo work at its most basic: what you solo is what you hear, including the effects and buses it needs to sound right, and nothing else. Borrowed: solo in place; downstream buses and send returns stay audible (Live's Solo In Place, Pro Tools' solo-safed returns, without needing the click); soloing a bus brings its own tracks (Live's groups, FL's Alt-solo). Not borrowed yet: exclusive solo, AFL/PFL (no cue output), restore-after-solo. Sources: Avid's solo-safe page and Pro Tools help "Soloing tracks in a submix"; Sound on Sound "Pro Tools solo modes"; Ableton manual ch. 18 "Mixing"; FL Studio manual "Mixer menu".

**Behaviour.**
- With nothing soloed, every track is heard except muted ones.
- With anything soloed, a track is heard if it is soloed; or it is downstream of a soloed track (its output, its sends' buses, and on through buses to Main); or it outputs into a soloed bus, directly or through other buses (a bus's own tracks), and then their sends' buses too.
- A track that only *sends* to a soloed bus isn't heard: its dry signal would come with it (Pro Tools' rule). To hear just a reverb's return, solo the track feeding it. DRAFT; solo-safe (later) is the answer for returns.
- A track heard again starts clean: its stock devices drop the echoes and held notes they had when it went silent.
- Mute wins over solo. A muted bus silences itself and everything whose output goes into it, sends included (Tracktion's mute).
- Solo follows routing: changing an output, a send or the track list re-works who is heard within one message-loop pass.
- Solo-safe (later) is one more input to the same rule: a safe track is always heard.

**Technical design.** The user's mute and solo are our track properties `muted` and `soloed`. `heardBySolo` works out the heard set; `updateAudibility` writes Tracktion's own `mute` as the result (user mute, or not heard while something is soloed) and never sets Tracktion's `solo` or `soloIsolate`, so Tracktion's audibility is exactly ours. The graph reads that flag every block, so a solo click needs no graph rebuild. Tracktion's mute inheritance (an input of a muted bus is muted) agrees with the rule, because a heard track's output bus is always heard. The song's `AudibilityWatcher` reruns it once per message-loop pass on any song change except its own writes and the transport's position; clicks run it at once. Songs from before 9.0 stored mute and solo in Tracktion's flags: `adoptMuteAndSolo` copies them on open, once, and marks the song `ownMuteSolo`.

**Not covered.** Solo-safe, exclusive solo, AFL/PFL cue, solo on Main, undoable mute.

**Tests.** `MixerTest` "Solo: who is heard with solo, mute and buses in play": two tracks into Drums into Group, a send to Verb, a fourth track sending to Verb; checks solo of a track, two tracks, a bus, a send-only return, mute on a bus and on a soloed track, and a routing change, against Tracktion's own `shouldBePlayed`. "Songs from before 9.0 keep their mute and solo".

## Theme tokens added (DRAFT values)
| Token | Graphite | Use |
| --- | --- | --- |
| `size.strip.width` | 84 | channel strip width (Main's, and the tracks' until you set theirs) |
| `size.strip.widthMin` / `widthMax` | 64 / 140 | how far the strips' width goes |
| `size.fader` | 120 | the travel a fader is given before the parts above it get theirs (the cap reuses `size.knob` × `size.toggle`) |
| `size.meter` | 6 | one meter bar's width |
| `roles.track.palette` | 8 colours | new-track colours |
| `roles.meter.peakHold` | #E4E6EA (as `text.primary`; roles can only name palette entries) | peak-hold line |

## Tests
- Fader and pan move the track's Volume & Pan; undo restores them.
- PDC: impulse through a dry track and a limiter track lands on the same master sample.
- EQ: a bell at +6 dB, 1 kHz raises a 1 kHz sine by 6 dB (±0.2) and leaves 100 Hz within 0.2 dB. Low cut at 100 Hz: −3 dB at 100 Hz (±0.5).
- Compressor: 4:1 at −20 dB threshold, hard knee, a steady −8 dBFS sine settles at −17 dBFS (±0.5); GR reads 9 dB.
- Limiter: a +6 dBFS burst never exceeds the −1 dBFS ceiling; reports 1.5 ms latency. Boost +12 dB raises a −20 dBFS tone to −8 dBFS.
- Solo: soloing a track keeps its send bus audible; who is heard with solo, mute and buses in play ("Solo" below); songs from before 9.0 keep their mute and solo.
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

## Later (playtest feedback, 2026-12-02; needs its own spec)
Stephen: the stock devices work but feel bare next to good stock plugins in other DAWs. They need **visualizers** and the
functionality people expect: an EQ response curve with draggable band handles and an analyser; a compressor gain-reduction
meter and transfer curve; limiter input/output and reduction meters. Knob names like `LC freq` mean little to a new
user: band icons and plain names belong there too. The compressor's defaults pump on a full mix ("sounds like a volume
knob being turned"); better defaults and a few named starting presets belong there too. Spec this as its own system
(stock device UIs) before building.

## From the 4.1–4.6 playtest (2026-12-02)
Built (Stephen approved):
- **A parameter that picks from named things** (a filter's type, a note length; 2026-12-23) is a button too: it opens them as a menu, the one in use ticked, and has the shared chevron after its name. It can be automated, learnt and modulated (right-click) as a knob can; double-click, the wheel and Alt-drag are the dial's alone.
- **Two-state parameters are buttons, not knobs:** any parameter with exactly two states (EQ band *on*, cut *slope*,
  Utility *invert*) shows as a button that reads its value (`On`, `12 dB/oct`) and flips with a click; lit (accent) when
  on. Right-click still opens MIDI learn.
- **Limiter GR readout:** the Limiter's card header shows `GR x.x dB` like the Compressor's, so you can see it working
  (it only acts on peaks above its ceiling, −1 dBFS by default).
- **Input meter on armed tracks:** while an audio track is armed and not monitored, its strip meter shows the input's
  level, so levels can be set before recording.
- **View tabs:** *Arrangement* / *Mixer* tabs at the left of the transport strip (DRAFT placement), beside Ctrl+1 / Ctrl+2;
  the lit tab is the view shown.
- **Strip width:** dragging any strip's right edge, or Properties ▸ Settings (until 22.4 a zoom bar under the strips), sets the track strips' width (`size.strip.widthMin`…`widthMax`, DRAFT 64–140;
  until it's moved, `size.strip.width`). Saved as an app preference. Main keeps the theme width, for its loudness box.
- **Info line:** the status strip's right half shows what the control under the mouse does (its tooltip), unless a
  notice is up. Mixer, header, transport, device-card and knob controls carry tooltips for it. (Like Ableton's info view.)

Built later (2026-12-02, after the beat milestone):
- **Solo keeps the buses a track sends to** (replaced in 9.0 by our own audibility, "Solo" below).
- **Limiter Boost** (0…+24 dB): pushes the sound into the ceiling to make it louder.
- **PDC readout counts Main's devices**, and **plain loudness labels** `Now` / `3 s` / `Song` / `Avg` (DRAFT).
