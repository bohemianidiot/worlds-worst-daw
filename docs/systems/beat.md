# Beat making (roadmap 5.1–5.4)

Status: **Draft by Claude**, 2026-12-02, per decisions.md "Pace". Taste choices still open are marked DRAFT. Stephen approved (2026-12-02) the name Chance, chance rolling the same each play with New chance roll, a new beat track's 4 rows and 4-bar clip, the keys playing the selected row, Ctrl+3, and the default values.

FL-style beat making (pitch pillar 4): a stock **Sampler** device, a **beat track** whose rows are Samplers, a 16-step sequencer with per-step velocity, pitch and chance plus swing, and **patterns** placed as clips on the arrangement. Samples are copied into the song folder, so a song stays self-contained, and a missing sample never crashes or loses settings.


> **Checkpoint 2 (2026-12-10):** this storage is replaced in roadmap 9.0b (decisions.md "Beats are MIDI"): a pattern becomes a MIDI clip whose notes are its rows, rows go by note from 36 up, rows run like the piano roll, a row's place is its note. Until 9.0b is specced and built, this spec describes the app as it is.
## Build on Tracktion, or write our own?
We read `te::StepClip` and `te::SamplerPlugin` (Tracktion v3.2.0) first. We write our own of both, and reuse Tracktion's plugin chain, MIDI-in-chain, clips, undo and song file around them.

- **`SamplerPlugin` breaks our real-time rules.** Its `applyToBuffer` takes a `CriticalSection` that the message thread also takes, and allocates `new SampledNote` for every note on the audio thread. It also has no envelope (ADSR), a fixed velocity curve (−20 dB at velocity 0), no "missing" state (a sample that's gone just plays nothing), and it points at the source file instead of copying it into the song. Fixing those means rewriting most of it, so our Sampler is a new `StockPlugin`. It borrows the idea of storing the sound in the plugin's state.
- **`StepClip` doesn't fit FL-style patterns:**
  - It has no per-step pitch: every step on a row plays the row's one note number.
  - Its patterns live inside one clip, so placing a pattern in three places makes three copies. FL (and this spec) uses one pattern that many clips point at: edit it once and every clip follows.
  - Its swing is a named groove template from the engine's *user settings*, not the song, so the other person's PC could play the song with a different swing.
  - Chance is rolled when the playback graph is built (64 cached variants that cycle on each loop), so the same song can play differently after any unrelated edit.
  
  We keep its useful ideas: rows as MIDI channels, compact per-row value lists, and MIDI fed into the track's chain.

## What Stephen will notice

### The Sampler (5.1)
- **+ Device ▸ Instruments ▸ Sampler**, and **+ Track ▸ MIDI track ▸ Sampler**. On a MIDI track it's a normal instrument: play it from the KeyLab, and the pitch follows the keys.
- **Loading a sample:** drag an audio file (WAV, AIFF, FLAC, OGG) from Explorer onto the Sampler's card, or press **Sample…** in its header. The header shows the sample's name; an empty Sampler reads `Drop a sample here` (DRAFT wording).
- **The sample is copied into the song**, to `<Song>/assets/samples/<file name>`. Copy the song folder and the samples go with it. Loading the same file twice reuses the copy. A different file with the same name becomes `kick 2.wav`. The original file is never moved or changed.
- **A missing sample** (deleted or renamed in `assets/samples/`, or a file that won't decode) shows `Missing: kick.wav` in the warning colour, plays silence, and keeps every setting. **Sample…** can relink it (the new file is copied in). Saving keeps the old path, so putting the file back fixes it.
- **Controls** (all with tooltips for the info line; DRAFT ranges, approved defaults):

  | Control | Range | Default | Tooltip (DRAFT) |
  | --- | --- | --- | --- |
  | **Note length** (button) | `Whole sample` / `As played` | Whole sample | Whole sample: a note plays the sample to the end (drums). As played: the sound stops when you let go of the key (instruments). |
  | Volume | −60…+12 dB | 0 dB | Volume of this sound. |
  | Pan | −100…+100 | 0 | Left–right position. |
  | Tune | −24…+24 semitones | 0 | Raises or lowers the pitch in semitones. |
  | Fine tune | −100…+100 cents | 0 | Small pitch adjustment, in hundredths of a semitone. |
  | Root key | C-1…G9 | C4 (MIDI 60) | The key that plays the sample at its own pitch. Shows as a note name. |
  | Start | 0…100% | 0% | Skips the start of the sample. |
  | Attack | 0…5 s | 0 ms | How long the sound takes to fade in. |
  | Decay | 0…5 s | 0.5 s | How long it takes to fall from full to the Sustain level. |
  | Sustain | 0…100% | 100% | The level held while a key is down (As played) or until the sample ends (Whole sample). |
  | Release | 0…5 s | 20 ms | How long it fades out after you let go (As played). |
  | Velocity | 0…100% | 70% | How much quieter softer notes are. 0%: every note is full volume. |

  Root key, Tune and Fine tune use plain words (not "transpose", "coarse", "cents" as names). Times show `ms` under 1 s and `s` above (`20 ms`, `1.2 s`).
- **Pitch** follows the note in both modes: a note 12 above the Root key plays an octave up (twice as fast, half as long), like a tape.
- **Voices:** up to 16 notes at once per Sampler (DRAFT). A 17th steals the oldest, with a 5 ms fade so it doesn't click.

### The beat track and step sequencer (5.2)
- **+ Track ▸ Beat track** adds a track named `Beat N` with **4 empty rows**, Pattern 1, and one pattern clip at bar 1, 4 bars long, and switches to the Beat view on it. Its header shows a `Beat` badge where an audio track has R / I / input (DRAFT: beat tracks don't record in this milestone; they stay armed so the keys play them, and Rec leaves them out).
- **Beat view:** a third view tab, *Beat* (Ctrl+3), beside Arrangement and Mixer. It shows the selected beat track's current pattern. With no beat track selected it reads `Select a beat track, or add one with + Track ▸ Beat track` (DRAFT).
- **Header row** (left to right): the track name, the pattern picker (5.4), **Swing** (5.3) and the edit-mode buttons (5.3).
  - **Loop** is the transport's Loop button (arrangement.md, "Loop"). While the Beat view shows, the loop covers the pattern clip being edited and is turned on when the view opens, so pressing Play repeats the beat. Leaving the Beat view puts the song's loop range and on/off back as they were, and a save always writes the song's own loop (`Song::borrowLoop`, arrangement.md 7.2). *(Changed 2026-12-02: the Beat view had its own Loop button, which turned looping off on leaving and so wiped the arrangement's loop.)*
- **Rows, one per Sampler** on the track, top to bottom in chain order:
  - a **mute** button (M, lit = muted; it bypasses that row's Sampler);
  - the **row name** (the sample's name, or `Empty`, or `Missing: …`). Click it to hear the sound and select the row (outlined in the accent colour); the device panel then scrolls to that Sampler's card and outlines it;
  - **16 step buttons**, in groups of 4 (every other group shaded), each one 16th note. Click toggles a step. Drag across steps to paint them all on (or off, if the first was on).
  - **Right-click the name:** *Rename*, *Replace sample…*, *Move up*, *Move down*, *Remove row* (all undoable).
  - **+ Row** under the rows adds an empty Sampler. Up to 16 rows (one MIDI channel each).
- **Playing:** steps play in time with the song (same sample as the click), while the transport is inside a pattern clip of this track. The step under the playhead lights (`beat.stepPlaying`).
- **Hearing a step while stopped:** clicking a step on plays that row once (DRAFT).
- **Keys:** the KeyLab plays the **selected row**, pitched by the keys (Root key = the sample's own pitch), like FL.
- **The device panel** shows the beat track's chain as usual: its Samplers, then any effects added after them, which affect all rows together. Per-row effects come later.

### Samples, waveforms, per-step values and swing (5.3)
- **Drag-and-drop:** drop one or more audio files from Explorer onto a row to replace its sample (several files: the first replaces it, the rest become new rows below it), or onto the empty space under the rows to add a row per file. While dragging, the row a drop would replace is outlined, or a line shows under the rows where new ones would go. Files are copied into `assets/samples/` as in 5.1.
- **Row name + waveform:** each row shows the sample's name over a small waveform of the whole sample (`beat.wave`), drawn from a min/max summary (256 slices) made when the sample loads. Missing samples show no waveform and the warning colour.
- **Edit modes** (header buttons, one lit at a time): **Steps** (default: click toggles), **Velocity**, **Pitch**, **Chance**. In a value mode, each on-step shows its value as a fill from the bottom of the step and its number on hover (tooltip + info line); drag up/down on a step to set it (Ctrl for fine moves), drag across steps to draw a line of values, double-click to reset. Off steps can't be edited in value modes.

  | Value | Range | Default | Tooltip (DRAFT) |
  | --- | --- | --- | --- |
  | Velocity | 1…127 | 100 | How hard this step hits. Softer is quieter (set by the Sampler's Velocity). |
  | Pitch | −24…+24 semitones | 0 | Raises or lowers this step's pitch. |
  | Chance | 0…100% | 100% | How likely this step is to play each time round. 100%: always. |

  "Chance" is the plain name for probability.
- **Chance is the same every time you play the song**: each repeat of the pattern rolls once, from a seed stored on the clip, so a bounce sounds like the playback you liked. Right-click a pattern clip → **New chance roll** picks a new seed (undoable).
- **Swing** (per pattern, 0…100%, default 0%): delays every second 16th. 100% moves it two-thirds of the way to the next 8th (a triplet feel); 50% is halfway there (DRAFT range, like FL's). Tooltip: `Delays every second step for a shuffled feel. 0%: straight.`

### Patterns as clips (5.4)
- **A pattern belongs to its beat track** and holds every row's steps. **Pattern clips** on that track point at a pattern: editing a pattern changes every clip that uses it.
- **Pattern picker** in the Beat view header: the current pattern's name, with *New pattern* (empty, next `Pattern N`), *Duplicate pattern*, *Rename…* and *Delete pattern* (only when no clip uses it, and never the last one; otherwise greyed, reading `Delete pattern (used by N clips)`, since menu items have no tooltips). Picking a pattern isn't an undo step (it's a view setting); New, Duplicate, Rename and Delete are.
- **Placing:** double-click an empty spot in a beat track's lane to add a clip of the Beat view's current pattern there (snapped to the bar, one pattern long). Clips move, trim, delete, undo and overwrite like other clips. Dragging the right edge past the pattern's length repeats it; trimming the start starts mid-pattern.
- **Drawing:** a pattern clip shows its pattern's name (read from the pattern, so renaming it renames every clip) and a tiny dot grid of its steps (one dot row per sound row), repeated, with a thin line where each repeat starts (DRAFT look, `beat.clip.*` tokens).
- **Right-click a pattern clip:** *Pattern ▸* (pick another), *Make unique* (copies the pattern to a new one used only by this clip), *New chance roll*.
- **Double-click a pattern clip:** opens the Beat view on its pattern, with Loop on that clip.

## Technical design
- **Sampler** (`SamplerDevice`, `wwdSampler`, a `StockPlugin` like the EQ, so its parameters are ordinary `AutomatableParameter`s: MIDI learn and later modulation work for free; *Note length* has two states, so the card shows it as a button).
  - **State:** our properties on its `PLUGIN`: `sample` (path relative to the song folder, `assets/samples/kick.wav`), `sampleName`, and `channel` (0 = every MIDI channel; 1–16 when it's a beat-track row). The same rule as missing plugins: we never rewrite `sample` when the file can't be found.
  - **Loading** happens off the audio thread (on a shared loader thread, so neither the audio nor the UI stalls). It decodes with JUCE's `AudioFormatManager` into a `SampleData` (a stereo `AudioBuffer<float>` at the file's rate) and makes the min/max waveform summary, which the UI reads through a small lock shared only with the loader (never the audio thread), up to 10 minutes (DRAFT; longer files are refused with a notice). The audio thread picks up a new `SampleData` through a lock-free pointer swap (`RealtimeSwap`); the old one is freed by a later swap on the loader or message thread, once the audio thread has finished two blocks since, never on the audio thread.
  - **Voices:** a fixed pool of 16, allocated in `initialise`. Each voice reads the buffer with 4-point (cubic) interpolation at `2^(semitones/12) × fileRate / deviceRate`, where semitones = note − Root key + Tune + Fine/100. A linear-segment ADSR per voice; Whole sample ignores note-off. Velocity gain = `(1 − v) + v × (vel/127)²` with v = the Velocity amount (DRAFT curve: velocity 64 at 100% is about −12 dB). Volume and Pan are smoothed (20 ms, like Utility); Pan is the same constant-power law as Utility. Output = input audio + the voices, so Samplers in series sum (that's how a beat track's rows mix).
  - **Assets:** `SampleAssets::import (song, file)` copies into `assets/samples/`, reuses an existing file with identical bytes (compared by size, then content), and otherwise picks the next free `name N.ext`. The plugin is pointed at the copy, one undo step. Save As already copies `assets/`.
  - **Missing:** `Missing: <name>` is the card's header readout (`StockPlugin::getReadout`), in the warning colour. The card shows the readout in the warning colour when `getReadout` marks it a warning. Silence, settings untouched.
- **Beat track:** a MIDI-type track (our `beat="1"` property, like `bus`) whose chain is: a hidden `PatternPlayer` (built-in type `wwdPatternPlayer`, hidden from the device chain like the Level Meter), then one Sampler per row (row k listens on MIDI channel k+1), then any effects. Row order = the Samplers' order in the chain. Tracktion allows 16 devices per track by default; our engine raises that to 64 (`editLimits()`), so 16 rows fit with the player, the mixer's own devices and effects.
- **Patterns live in the `PatternPlayer`'s state**, so Tracktion saves them with no extra file and undo covers every edit:
  ```xml
  <PLUGIN type="wwdPatternPlayer" selectedRow="0">
    <PATTERN id="1" name="Pattern 1" steps="16" swing="0">
      <ROW sampler="1029" on="1000100010001000" velocity="100,100,…" pitch="0,0,…" chance="100,100,…"/>
    </PATTERN>
  </PLUGIN>
  ```
  A `ROW` is keyed by its Sampler's item ID, so reordering or removing rows can't shift steps onto the wrong sound. Value lists are one line per row, so a song diff shows which row changed. `steps` is 16 in this milestone; the data allows more later.
- **Pattern clips** are Tracktion `MidiClip`s with no notes and our properties `pattern="1"` and `chanceSeed="…"`. Move, trim, delete, overwrite, undo and save already work for MIDI clips; only the drawing and menus are new. The arrangement recognises them by the `pattern` property.
- **Playback (the audio-thread part, call it out in the commit):** whenever a pattern, a pattern clip, the tempo or the time signature changes, the message thread builds a **schedule** for that track: a sorted array of note events in edit seconds (start, row channel, note = 60 + step pitch, velocity, and note-off when the next step starts, swing included), with swing applied and chance already rolled from `hash (chanceSeed, repeat index, row, step)`. It's handed to the `PatternPlayer` by the same lock-free pointer swap as the Sampler's sample data. `applyToBuffer` binary-searches the block's edit-time range and writes the events into the block's MIDI buffer at their sample offsets, and it sends all-notes-off when playback stops or jumps (a seek, or the loop wrapping). No allocation, locks or logging. Because events come from the edit timeline, loop, seek and export are exact.
  - The player also: rewrites live MIDI input to the selected row's channel; plays audition notes the UI posts through a small lock-free FIFO (clicking a row name or a step). The Beat view works out the step under the playhead itself, from the transport position and the clip (`stepAt`), so the audio thread does nothing extra for it.
- **Beat view** (`BeatView`, beside `ArrangementView` and `MixerView`): polls the song at 30 Hz like the others, reads and writes the `PatternPlayer` state through small `Pattern` helpers in `src/engine/Beat.{h,cpp}` (which also builds the schedule, so it's testable without UI). Every edit is one undo step; a drag is one undo step.
- **Not reused from Tracktion:** `StepClip` and `SamplerPlugin`, for the reasons above.

## Theme tokens added (DRAFT values)
| Token | Graphite | Use |
| --- | --- | --- |
| `size.beat.step` | 22 | step button width and height at the smallest; steps, their gaps and the rows grow with the view's width up to 3x (Stephen, 2026-12-02: "make the sequencer UI bigger"; DRAFT cap) |
| `size.beat.stepGap` | 3 | gap between steps (doubled between groups of 4) |
| `size.beat.rowName` | 180 | row name + waveform width |
| `size.beat.row` | 30 | row height |
| `roles.beat.stepOff` | #26282D | an off step |
| `roles.beat.stepOn` | accent | an on step |
| `roles.beat.stepShade` | #1D1F23 | an off step in every other group of 4 |
| `roles.beat.stepPlaying` | `text.primary` | outline of the step under the playhead |
| `roles.beat.value` | accent, lighter | value fill in Velocity/Pitch/Chance modes |
| `roles.beat.wave` | #35585B | row waveform (dim, so the name reads over it) |
| `roles.beat.clipDot` | `text.secondary` | dots in a pattern clip |

## Tests
- **Sampler:** a note at the Root key reproduces the sample sample-for-sample (Volume 0 dB, Velocity 0%, Attack 0); +12 semitones lasts half as long (±2 samples); velocity 64 at Velocity 100% is −12 dB (±0.5); Attack 10 ms reaches full level after 480 samples at 48 kHz; As played starts its release at note-off; Whole sample ignores note-off.
- **Assets:** importing copies into `assets/samples/`; the same file twice keeps one copy; a different file with the same name becomes `name 2.ext`.
- **Missing sample:** a song whose sample file was deleted opens without error, its Sampler is silent and reads `Missing: …`, and a save and reopen keeps every setting and the `sample` path.
- **Schedule:** at 120 BPM, a step on every beat lands at 0, 0.5, 1.0, 1.5 s exactly; swing 100% moves the second 16th from 0.125 to 0.1667 s; chance 0% never plays and 100% always does; 50% gives the same result for the same seed and about half over 64 repeats; a clip trimmed to start at step 5 starts there; a clip twice a pattern long plays it twice; two clips sharing a pattern both change when it's edited.
- **Render:** a beat track with a click sample on beats 1–4 renders onsets on the right samples (the PDC test's offline render).
- **Round trip:** patterns (steps, velocity, pitch, chance, swing), rows tied to their Samplers, pattern clips' `pattern` and `chanceSeed`, and Sampler settings and sample paths survive save and open. Save As then deleting the original source file still plays.

## Steps
- **5.1** Sampler: voices, ADSR, velocity, Note length, card with Sample… and drop, assets copy, missing state, tests.
- **5.2** Beat track, `PatternPlayer` and schedule, Beat view with rows, 16 on/off steps, playhead, Loop, audition, keys play the selected row; one pattern and its first clip.
- **5.3** Drag-and-drop onto rows, row waveforms, Velocity / Pitch / Chance modes, swing, New chance roll.
- **5.4** Multiple patterns and the picker, placing clips by double-click, clip drawing and menus, Make unique, double-click to open.

## Out of scope (later)
Recording on beat tracks, per-row effects and mixer channels, choke groups (closed hat stops open hat), pattern lengths other than 16 steps, a sample browser, slicing, stock drum samples (a licensing and taste decision), a piano-roll for samplers, and the Sampler's waveform editor (it goes with the stock-device UI spec).
