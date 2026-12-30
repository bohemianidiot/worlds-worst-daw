# Beat making (roadmap 5.1–5.4; storage rebuilt in 9.0b)

Status: **Draft by Claude**, 2026-12-02, per decisions.md "Pace". Stephen approved (2026-12-02) the name Chance, chance rolling the same each play with New chance roll, a new beat track's 4 rows, Ctrl+3, and the default values. **9.0b (2026-12-11, DRAFT, built overnight):** beats are MIDI (decisions.md 2026-12-10 "Beats are MIDI", "Beat rows run like the piano roll"); the sections on the beat track, patterns and playback below are rewritten for it, the Sampler's are unchanged. Taste items for 9.0b are at the end.

FL-style beat making (pitch pillar 4): a stock **Sampler** device, a **beat track** whose rows are Samplers, a 16-step sequencer with per-step velocity, pitch and chance plus swing, and **patterns** placed as clips on the arrangement. Samples are copied into the song folder, so a song stays self-contained, and a missing sample never crashes or loses settings.


## Purpose
FL-style beat making for his friend (pillar 4) and quick drums for Stephen: rows of samples, steps you click, clips of them on the timeline. Before 9.0b a beat was a second note model beside MIDI (a row was a note three different ways), so the piano roll, MIDI files, pads and playback each needed special cases, pads couldn't play rows and a drum MIDI file couldn't fill a beat. Since 9.0b **a beat is a MIDI clip whose notes are its rows**: one note model everywhere.

## Pillars served
4 (FL-style beats: rows, steps, patterns on the timeline), 5 (beat clips are ordinary clips, clips.md), 9 (a row's note and the pad mapping are data you can change), 3 (the Sampler).

## Prior art (9.0b: beats as MIDI)
Behaviour only. Searches 2026-12-11 (sources in clips.md, plus the ones below).
- **Ableton's Drum Rack** (friend): a MIDI track holds a rack of 128 pads, each answering one note; the bottom-left pad is 36 (C1 in Live's naming, C2 in ours: Middle C = C4); dragging a pad onto another swaps their notes; the MIDI clip's piano roll folds to named rows, one per pad. Praised: drums are just MIDI, so any controller, file or clip plays them. Complaint: no step-sequencer view of its own (Live's piano roll is the sequencer).
- **FL's Channel Rack** (friend): one row per channel with 16 steps; steps *are* notes (the channel's piano roll shows them), but each channel is its own instrument, so a whole drum part isn't one MIDI stream (a forum request for "split by note" of a drum pattern, Image-Line forum). Praised: the speed of clicking steps, swing, per-step graph values.
- **Cubase's drum maps** (Stephen rates Cubase highly): a map names each note (the "drum sound"), orders the rows and can remap input note to output note; the Drum Editor draws hits as diamonds without lengths. Praised as one of the best drum editors (Sound On Sound).
- **Logic's Step Sequencer**: rows are notes or kit pieces; per-step velocity, gate, chance and more as edit modes; chance rolls again on each repeat (Apple's guide); rows can have their own lengths.
- **Bitwig**: Drum Machine pads by note, the same as Live's; the clip editor folds to used notes.
- **Pro Tools** (Stephen): no step sequencer in the main window; drums are MIDI regions on an instrument track, the MIDI Editor's drum view names notes.
- **Standard: General MIDI drums** start at 35/36 (kick) on channel 10; pad controllers (the KeyLab's pads, MPCs, Push) send from 36 upward, one semitone a pad. Rows go from 36 upward (decisions.md 2026-12-10), not GM's kit map, because rows are any samples in any order.
- **Borrowed:** Live's drum rack (a row is a note, pads play rows by note, a row moved takes its note's place), Cubase's named rows, Logic's chance rolled per repeat, FL's step clicking and swing. **Not borrowed:** FL's channel-per-row (it's what split the note models), Cubase's input/output note remapping (later, with MIDI mappings), Live's 128 pads (32 rows here; 16 until 17.3).

## Beats as MIDI (9.0b)
- **A beat track is a MIDI track whose instruments are its rows.** It keeps its own kind (+ Track ▸ Beat track, the Beat view; its header now shows record controls like a MIDI track's, where the `Beat` badge stood) as a marked MIDI track (`beat="1"`), but nothing in it is special for playback: its clips are ordinary MIDI clips (clips.md), it records from the keys like any MIDI track (arm it), and its rows are Samplers that each answer one note. Taste item 1 (a kind of its own, or a MIDI track with a sequencer device).
- **A row is its note.** The first row is the lowest note (36, C2), each after it one semitone higher (which way they run down the panel is a setting, below). **+ Row** adds an empty row with the next note above the highest. **Drag a row's name** up or down to a new place: the rows' notes are renumbered so the list stays in order, and the moved row's sample, settings and steps go with it (every clip on the track is rewritten in the same undo step), so the row answers the pad of its new place. Move up / Move down in its menu do the same one place at a time.
- **A row's note** shows beside its name (`C2`) unless right-click a row ▸ **Show notes** is unticked (17.4, an app setting; DRAFT). Right-click a row ▸ **Note…** sets it by hand: the row moves to that note's place; if another row has that note, the two swap (samples and steps go with them).
- **Steps are notes.** Step k of a row is on when the clip has a note of the row's note starting inside that step (a 16th, or the clip's own step size, 17.1). Clicking a step on adds a note there, one step long, velocity 100; clicking it off removes every note of the row starting in it. A clip recorded from pads or drawn in the Notes panel shows in the steps the same way (an off-grid hit lights its 16th).
- **Per-note values** (on every MIDI note, stored on the note): **Pitch** (−24…+24 semitones, 0) and **Chance** (0…100%, 100). The Beat view's Velocity, Pitch and Chance modes edit them as before. Chance works on any MIDI clip's notes (the first of 9.4's per-note settings); Pitch only means something to a beat row (it shifts the row's sample), so only the Beat view shows it.
- **Chance** rolls once per note per repeat of a looped clip, from the clip's seed, the note's beat and its note number: the same every play (moving a row to another note, or opening a song from before 9.0b, rolls its hits afresh); right-click a clip ▸ **New chance roll** (any MIDI clip with a note under 100%). The Beat view offers New chance roll too: a right-click on a step in Chance mode, and Properties. **The value's number** shows on the step under the mouse and while dragging (10.2).
- **Swing** is the clip's (0…100%, the Beat view header): notes starting on an off 16th are delayed, 100% = on the triplet. The 16ths count from the loop's start (or the clip's content start with Loop off), so an unlooped clip trimmed by an odd 16th swings the steps the Beat view shows as on-beats (an edge case, left). Any MIDI clip can carry it; only the Beat view shows it (DRAFT). **Since 9.4b swing is the clip's Groove** (a template such as Swing 16ths plus an amount, the song's own grooves, extract and commit), the Groove button in the Beat view's header where Swing was and in the Notes panel's tool row; old swing migrates to Swing 16ths at the same amount ([midi-tools.md](midi-tools.md) owns it).
- **Beat clips** follow clips.md: Loop on with a one-bar loop when made; double-click empty beat-lane space for one (keep dragging to make it longer), or right-click ▸ New clip. The Beat view shows the loop range's steps (or the whole clip with Loop off), any number of 16ths: steps shrink to fit the view's width (down to `size.beat.step` / 2), then it scrolls sideways. **Length** in the header (1, 2, 4 bars; DRAFT) sets the loop's length (or the clip's, with Loop off). This is most of 19.1's "longer patterns"; what's left there is steps finer than a 16th. With no clip open, a click on a step opens the clip picked on the track, or the one at the playhead's bar, and changes nothing in it; only where there is none does it make a new one.
- **A beat clip pasted or moved onto another beat track** brings its notes; a note with no row there gets a new row with the sound it had (moved rather than pasted: an empty one), so nothing plays silently out of sight.
- **Patterns as things of their own are gone** (FL's model): each beat clip owns its notes, as every MIDI clip does (clips.md taste item 4). The pattern picker, *Pattern ▸*, *Make unique* and the delete rules go. Copy a clip to reuse it.
- **The Beat view and Notes panel edit the session's edit target** (clips.md): double-click a beat clip ▸ Beat view; row menu ▸ *Edit in piano roll* ▸ the Notes panel on the same clip, as named lanes (row name, lowest at the bottom; notes with no row show as lanes named by their note). Lengths are free in the Notes panel (a beat clip is MIDI); the Sampler's Note length (Whole sample) decides whether the length matters. With no beat clip being edited, the Beat view shows the selected beat track's rows (so samples can be loaded) with its steps off and the hint `Click a step to start a clip` (DRAFT): clicking a step makes a one-bar beat clip (clips.md's new clip) at the playhead's bar, edits it and turns the step on, one undo step.
- **Keys and pads play rows by note** (36 = the bottom row): the "selected row plays from the keys" rule (2026-12-03) and the arming exception are gone; the selected row is just the one the device panel shows.
- **MIDI files:** a beat clip exports as an ordinary MIDI clip (its notes are the rows' notes), on channel 10 (DRAFT, General MIDI's drums) with swing and chance as played. A MIDI file **dropped on a beat track** (or imported with one selected) goes onto it as clips; any note with no row gets a new empty row of that note (up to 32 rows), so nothing is silent by surprise.
- **Old songs migrate on open:** each pattern clip becomes a MIDI clip with its pattern's on-steps as notes (one 16th long, the step's velocity, Pitch and Chance on the note), Loop on over the 16 steps with the clip's offset kept, its swing and chance seed, named after the pattern; row k (chain order) gets note 36 + k, so the old top row is now the bottom one; the pattern player goes. Nothing else changes; the next save writes the new form.

## Build on Tracktion, or write our own?
We read `te::StepClip` and `te::SamplerPlugin` (Tracktion v3.2.0) first. We write our own of both, and reuse Tracktion's plugin chain, MIDI-in-chain, clips, undo and song file around them.

- **`SamplerPlugin` breaks our real-time rules.** Its `applyToBuffer` takes a `CriticalSection` that the message thread also takes, and allocates `new SampledNote` for every note on the audio thread. It also has no envelope (ADSR), a fixed velocity curve (−20 dB at velocity 0), no "missing" state (a sample that's gone just plays nothing), and it points at the source file instead of copying it into the song. Fixing those means rewriting most of it, so our Sampler is a new `StockPlugin`. It borrows the idea of storing the sound in the plugin's state.
- **`StepClip` didn't fit** (5.2's reasons, kept for the record; since 9.0b a beat is an ordinary MIDI clip and the
  rows answer notes, decisions.md 2026-12-10 "Beats are MIDI"):
  - It has no per-step pitch: every step on a row plays the row's one note number.
  - Its patterns live inside one clip, so placing a pattern in three places makes three copies. FL (and this spec) uses one pattern that many clips point at: edit it once and every clip follows.
  - Its swing is a named groove template from the engine's *user settings*, not the song, so the other person's PC could play the song with a different swing.
  - Chance is rolled when the playback graph is built (64 cached variants that cycle on each loop), so the same song can play differently after any unrelated edit.
  
  We kept its idea of MIDI fed into the track's chain; 9.0b dropped rows-as-channels for rows-as-notes.

## What Stephen will notice

### The Sampler (5.1)
- **+ Device ▸ Instruments ▸ Sampler**, and **+ Track ▸ MIDI track ▸ Sampler**. On a MIDI track it's a normal instrument: play it from the KeyLab, and the pitch follows the keys.
- **Loading a sample:** drag an audio file (WAV, AIFF, FLAC, OGG, MP3) from Explorer onto the Sampler's card, or press **Sample…** in its header. The header shows the sample's name; an empty Sampler reads `Drop a sample here` (DRAFT wording).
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
  | End | 0…100% | 100% | Where the sample stops (with a 5 ms fade), or goes back to Loop start. |
  | Loop | Off / On | Off | Repeats from Loop start to End until the key is let go, whatever Note length says; up to 10 ms of crossfade at the join. |
  | Loop start | 0…100% | 0% | Where the loop goes back to. |
  | Reverse | Off / On | Off | Plays it backwards, from End to Start. |
  | Choke | Off, 1…8 | Off | A hit on another row of the track with the same number stops this one. Not automatable in effect: the groups are read from the song. |
  | Attack | 0…5 s | 0 ms | How long the sound takes to fade in. |
  | Decay | 0…5 s | 0.5 s | How long it takes to fall from full to the Sustain level. |
  | Sustain | 0…100% | 100% | The level held while a key is down (As played) or until the sample ends (Whole sample). |
  | Release | 0…5 s | 20 ms | How long it fades out after you let go (As played). |
  | Velocity | 0…100% | 70% | How much quieter softer notes are. 0%: every note is full volume. |

  Root key, Tune and Fine tune use plain words (not "transpose", "coarse", "cents" as names). Times show `ms` under 1 s and `s` above (`20 ms`, `1.2 s`).
- **Pitch** follows the note in both modes: a note 12 above the Root key plays an octave up (twice as fast, half as long), like a tape.
- **Voices:** up to 16 notes at once per Sampler (DRAFT). A 17th steals the oldest, with a 5 ms fade so it doesn't click.

### The beat track and the Beat view (5.2–5.4, as changed by 9.0b)
- **+ Track ▸ Beat track** adds `Beat N` (a MIDI track marked beat, armed on the first MIDI input like a new MIDI track) with **4 empty rows** (notes 36–39) and **one blank bar**: an empty beat clip at the playhead's bar (clips.md's new clip), selects it and shows the Beat view on that clip. (After the 9.0b playtest it came with no clip; after the 9.0c playtest Stephen missed the blank bar, decisions.md 2026-12-12. A beat track with no clip, after deleting them, still makes one at the first step clicked.) Its arm button is a MIDI track's (the same click rules).
- **Beat view** (a panel, Ctrl+3): the edit target's beat clip. **Header** (left to right): the track and clip name, **A B C D**, **Length**, **Step size**, **Groove** (midi-tools.md; Swing until 9.4b), the edit modes **Steps / Velocity / Pitch / Chance**.
  - **Loop:** while the Beat view shows, the transport's loop covers the clip being edited and is on, so Play repeats it; leaving gives the song's loop back (`Song::borrowLoop`), unless you set another meanwhile: that one stays (arrangement.md "Loop").
- **Rows run from the first (the lowest note) down, with + Row under the last** (17.4, DRAFT: he found + Row above them odd, and rows upside down from how he built them), or, with *First row at the top* off, from the highest note down as the piano roll does, with + Row above. Each shows its note beside its name (*Show notes*, on). Both are app settings, in the panel's … menu. Each row: a **mute** button (bypasses the row's Sampler), the **row name** over its waveform (click: hear it and select it, the device panel shows its Sampler; drag up or down: move it, renumbering notes), then the **steps**, in groups of 4, every other group shaded. **Right-click the name** (it selects the row): *Edit in piano roll*, *Rename row*, *Replace sample…*, *Row note…*, *Show notes*, *Move row up*, *Move row down*, *Remove row* (removing a row deletes its notes from the track's clips), all actions on the selected row (actions.md, 9.0c). With the Beat view focused, **Delete** clears the selected row's steps in the clip being edited (actions.md taste item 4).
- **Steps:** click toggles, drag paints (all on, or all off if the first was on); the step under the playhead lights. Clicking a step on while stopped plays it once.
- **Value modes** (Velocity, Pitch, Chance) as 5.3: an on step's value is a fill from its bottom; drag up or down (Ctrl: finer), across to draw a line, double-click to reset. They edit the step's first note.
- **Drag-and-drop** of audio files as 5.3: onto a row replaces its sample (the rest of the files become new rows just above it, the rows above moving up a note), past the end + Row stands at adds a row per file there.
- **Arrangement:** a beat clip draws a dot per note of each row (one dot row per sound row, the lowest at the bottom), repeated with the loop (clips.md); double-click opens the Beat view; right-click has *Loop*, *New chance roll*, *Export MIDI file…*.

### Steps, lengths and variations (17.1)
*Prior art: FL gives each pattern a length and steps per beat; Logic's step sequencer gives a pattern (and a row) its own length and step rate; Maschine and MPCs keep several patterns a pad press apart. Ours are the clip's, because a beat clip is its pattern.*
- **Step size** (header, beside Length): 1/8, 1/8 triplet, 1/16, 1/16 triplet, 1/32, per clip. It changes what a step shows and places, never the notes already there; one off the new grid shows in the step it starts in. Groups and shading are one beat.
- **Length:** 1, 2, 3, 4 or 8 bars (of the song's metre where the clip starts), a bar of 3/4, 5/4, 6/8 or 7/8, or any number of steps up to 256. A length that isn't the song's bar goes round against it.
- **Variations A to D** (header): up to four patterns in one clip, one playing. A letter not used yet starts as a copy of the one you're on; dim letters are unused. Each has its own notes, adjustment layers, length and step size; the groove and chance seed are the clip's. A clip with Loop off keeps one length for all of them. Copies of a clip carry them all, so one clip can play A in the verse and B in the chorus; the arrangement shows the letter after the name. *Remove variation* in Properties takes out the one you're on (DRAFT; the old menu listed them all). *Next variation* is an action, so it can have a key. Moving or removing a row reaches the patterns not playing, and the track's Session cells.

### A row's own channel (17.2)
*Prior art: Live's Drum Rack gives each pad a chain with its own mixer strip and effects; FL routes a channel to a mixer track; Pro Tools uses a multi-out drum instrument.*
- **Right-click a row's name ▸ Its own channel** gives it a bus just under the beat track, named and coloured after it, playing where the beat track plays: its own fader, pan, effects, sends, automation and modulation, in the mixer like any other. *Show its channel* opens its effects in the Devices panel. The same item puts the row back and removes the channel (kept if something else plays into it).
- The beat track's fader and effects then don't touch that row; its **mute** does (it mutes the channel, so anything else sent there too). The channels follow the beat track's output and are deleted with it. A row with its own channel leaves the rack it was in: its effects are the channel's now. Soloing the channel plays that row alone.
- A track whose rows have channels can't be frozen or bounced as one (its file would be missing them): the items are greyed out. Put the rows back, or bounce the channels by exporting stems.
- **How:** rows add to one stream as it goes down the chain. A row with a channel stands before those without, followed by a hidden send to its bus and a hidden *cut* that empties the stream. A last cut, the *gate*, closes when only a row's channel is soloed, since the track must keep running to feed it (`src/engine/RowChannels.h`). A cut with no send before it lets sound through, so a deleted bus or a track copied to another song never goes silent.

### Properties (push 2, session D; DRAFT)
The panel's side panel, as every window's (properties-portal.md "Other windows"). It serves pillar 4: a sound's tune, length and level sit beside its steps, so shaping a kit doesn't mean leaving the beat for the Devices panel.

**Tool:**
- **The selected row** (*its name*): *Name*, *Replace sample...*, *Note* (a name or a number; a row already on it swaps), *Mute*, *Its own channel*; then its Sampler: *Volume*, *Pan*, *Tune*, *Start*, *End*, *Note length*, and under *More* the *Fine tune*, *Attack*, *Release*, *Choke* and *Reverse*. They are the Sampler's own parameters: automation, MIDI learn and modulation see the same ones, and a modulated one shows where it is set, not where it is being moved to.
- **Quick actions**, as they apply: *Edit in Notes*, *Clear row*, *New chance roll*, *Next variation*, *Remove variation*.

**Settings:**
- **Clip:** *Name*, *Colour*, *Length*, *Step size*, *Groove* with its amount, *Repeat*.
- **View:** *First row at the top*, *Show each row's note*, *Row height* (new, yours in every song: automatic, or a height; a drag of the edge under any row sets it for all, a double-click there goes back to automatic).

**The header keeps** the variations, Length, Step size, Groove and the four modes (DRAFT): they're what you reach for with every beat, and Properties may be folded. They're the same values, shown twice on purpose.

**Moved:** everything in the ... menu.

**Tests:** a row's values typed, dragged and undone in one step; Note swapping; the clip's length and step size from the panel and the header agreeing; the row height kept, and automatic again.

### Slicing a loop (17.3)
*Prior art: Live's Slice to New MIDI Track (at transients, warp markers or a note length, one pad each), Logic's Convert Regions to New Sampler Track, FL's Slicex. All leave the original and lay down the notes that rebuild it; ours does too.*
- **Right-click an audio clip ▸ Slice to a beat track** (the arrangement and the Audio panel; not Session cells): *At its hits*, *At its warp markers*, *Every beat*, *Every 1/8*, *Every 1/16*.
- It makes a beat track just below the clip's own (in its group, in its colour, named after the clip): one row per piece, lowest first, and a clip over the same time whose notes play the pieces as the loop did, at any tempo. A looping clip gives a looping beat clip. The audio clip is muted, not removed (DRAFT). One undo step. The Beat view opens on it.
- A row is an ordinary Sampler: the whole loop's sample with Start and End around its piece, so a cut can be moved by ear afterwards. Pieces stop where the next begins (Note length *As played*); the clip's gain and transpose carry over as the row's Volume, Tune and Fine tune.
- More pieces than a beat track has rows: the shortest join the one before. Nowhere to cut says so in the status strip.
- **Rows go up to 32** (16 before), so two bars of 16ths fit.

## Technical design
- **Sampler** (`SamplerDevice`, `wwdSampler`, a `StockPlugin` like the EQ, so its parameters are ordinary `AutomatableParameter`s: MIDI learn and later modulation work for free; *Note length* has two states, so the card shows it as a button).
  - **State:** our properties on its `PLUGIN`: `sample` (path relative to the song folder, `assets/samples/kick.wav`), `sampleName`, and `rowNote` (absent: an instrument; 0–127: a beat row, 9.0b). The same rule as missing plugins: we never rewrite `sample` when the file can't be found.
  - **Loading** happens off the audio thread (on a shared loader thread, so neither the audio nor the UI stalls). It decodes with JUCE's `AudioFormatManager` into a `SampleData` (a stereo `AudioBuffer<float>` at the file's rate) and makes the min/max waveform summary, which the UI reads through a small lock shared only with the loader (never the audio thread), up to 10 minutes (DRAFT; longer files are refused with a notice). The audio thread picks up a new `SampleData` through a lock-free pointer swap (`RealtimeSwap`); the old one is freed by a later swap on the loader or message thread, once the audio thread has finished two blocks since, never on the audio thread.
  - **Voices:** a fixed pool of 16, allocated in `initialise`. Each voice reads the buffer with 4-point (cubic) interpolation at `2^(semitones/12) × fileRate / deviceRate`, where semitones = note − Root key + Tune + Fine/100. A linear-segment ADSR per voice; Whole sample ignores note-off. Velocity gain = `(1 − v) + v × (vel/127)²` with v = the Velocity amount (DRAFT curve: velocity 64 at 100% is about −12 dB). Volume and Pan are smoothed (20 ms, like Utility); Pan is the same constant-power law as Utility. Output = input audio + the voices, so Samplers in series sum (that's how a beat track's rows mix).
  - **Assets:** `SampleAssets::import (song, file)` copies into `assets/samples/`, reuses an existing file with identical bytes (compared by size, then content), and otherwise picks the next free `name N.ext`. The plugin is pointed at the copy, one undo step. Save As already copies `assets/`.
  - **Missing:** `Missing: <name>` is the card's header readout (`StockPlugin::getReadout`), in the warning colour. The card shows the readout in the warning colour when `getReadout` marks it a warning. Silence, settings untouched.
- **Beat track:** an `AudioTrack` with our `beat="1"` (`TrackKind::beat`). Chain: the row Samplers (any order; a row is found by its note), then any effects. No hidden device. Tracktion's 16-device default is raised to 96 (`editLimits()`), so 32 rows fit with the mixer's devices and effects.
- **Rows:** a Sampler with our `rowNote` property (0–127) is a row: it answers only that note (on any channel) and plays its sample at the pitch a C4 would (so its Root key and Tune still set the row's pitch), shifted by the note's Pitch. A Sampler without `rowNote` is an instrument, pitched by the key, as before. Moving and renumbering rows rewrites `rowNote` on the Samplers and the note numbers in every MIDI clip on the track, as one undo step.
- **Notes carry their values** as our properties on Tracktion's `NOTE` (`pitch`, `chance`; absent = 0 and 100), which Tracktion keeps through copies, splits, loops and saves. Clips carry `chanceSeed` (and, since 9.4b, the groove's properties in place of `swing`: midi-tools.md).
- **Playback** (the audio-thread part: the Sampler's row filter and per-note pitch): our `EngineBehaviour::createPlaybackMidiSequence` (`playbackSequence` in `Clips.cpp`, also used by the tests' engine) wraps Tracktion's default for every MIDI clip, on the message thread when the playback graph is built: it moves notes by the clip's groove (9.4b; swing before), drops notes whose chance roll fails (`hash (seed, note's beat in the looped clip, note number)`, so each repeat rolls once), and on a beat track sends a **polyphonic aftertouch** for the note's own number, value 64 + Pitch, at the note-on's time, before it (Tracktion sends a clip's controllers before its notes). A row Sampler takes an aftertouch for its note as the pitch of its note-on on the same sample (either order), so the keys and pads always play at Pitch 0, and a live pressure message never retunes a later hit. (The spec first said a pitch-bend; a bend is per channel, so two rows hitting at once would take each other's Pitch. Aftertouch carries the note number.) Nothing new runs on the audio thread beyond the Sampler reading it.
- **Auditions** (clicking a row or a step) are Tracktion's guide notes on the track, as the Notes panel's, by the row's note.
- **Migration** (`migrateBeats (edit)`, from `Song`'s open): for each beat track with a `wwdPatternPlayer`, sets each row's `rowNote` (36 + chain index), turns each pattern clip into notes as described above, then deletes the player and the clips' `pattern` property. Tested by a round trip on an old song file in `tests/data`.
- **`src/engine/Beat.{h,cpp}`** keeps rows (add, remove, move, set note, drop samples, names), steps (on/off and values over a clip's notes) and the new-track template; the schedule, the pattern player and patterns are deleted.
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
| `roles.beat.clipDot` | `text.secondary` | dots in a beat clip |

### Clips on rows, fills, and a panel with nothing in it (22.4; DRAFT)
*Prior art: Live makes a Simpler of audio dropped on a Drum Rack's pad, with Start and End markers on the sound, so one file can fill several pads with different parts; its users ask for chops made in the Arrangement to go straight onto pads. FL's Channel Rack has "Fill each 2, 4, 8" on a channel's right-click: the first step and every 2nd, 4th or 8th after it on, all others off ([manual](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/stepsequencer_menu.htm)). Borrowed: both. Different: a clip keeps the part, level and pitch it had, and a MIDI clip can go on a row too, as the sound it makes.*

**A clip on a row.** Drag clips from the Arrangement or a Session cell onto a row (it replaces its sound) or past the last (a new row). Several: the first replaces, the rest become rows after it, as files do. The clips stay where they are, and the row's steps stay. One undo step.
- **An audio clip** gives its sound with *Start* and *End* round the part it plays, its gain as *Volume* and its transpose as *Tune* and *Fine tune*, so the cut can still be moved. Once through, for a loop. It plays at its own speed: warping and following the tempo stay with the clip. A Sampler takes up to 10 minutes of file; a longer one says so.
- **A MIDI or beat clip** gives what it sounds like: it's written through its track's devices, before the fader, exactly as long as the clip, behind the window Bounce uses. Cancel changes nothing. Not with nothing to hear or write: a muted clip, no instrument, a Session cell, rows with channels of their own. The status strip says which. While recording it says to stop first.
- **On a Sampler** in the Devices panel, or on *Choose an instrument*, one clip does the same.
- **The panels wait for the mouse.** Pressing a clip selects its track, which would take the row or Sampler you're dragging to out of view; the Beat and Devices panels follow the selection when you let go. After a drop, the track dropped on is selected.

**Fills.** Right-click a row's name ▸ *Fill every 2 steps*, *4*, *8*: the first step and every 2nd, 4th or 8th after it on, the row's other steps off, over the steps shown. Hits already on those steps keep their velocity, pitch and chance. With no clip it makes one, as a step clicked does. Named actions on the selected row, so they can have keys. One undo step.

**Sixteen steps fit a side panel.** Steps shrink first, to half their size; then the rows' names give up to half their width; only then does the view scroll sideways.

**Nothing to show: a button that starts it.** One look for all (`EmptyState`: a line of text over a button, in the panel's middle):
- **Beat,** no beat track selected: *New beat track*.
- **Notes,** no clip open: *Edit (the clip's name)* for a MIDI clip that's selected, or at the playhead's bar on the selected track; else *New clip on (track)*, a bar at the playhead, if the track plays MIDI; else *New MIDI track*, with a clip.
- **Audio,** no audio clip: *Import audio file...*.
- **Devices** keeps its one line: *+ Device* on a track with none, *New MIDI track* with no track.

## Tests
- **Clips on rows (22.4):** the sample, Start, End, Volume and Tune are the clip's, from the timeline and a cell; several clips; one undo; what can't be written says why; the panel keeps its rows while a clip on another track is pressed.
- **Fills (22.4):** the right steps, in an odd length and another step size; a hit keeps its velocity; one undo.
- **Empty panels (22.4):** each button's words and what it makes; a clip there already is opened, never replaced.
- **Sampler:** a note at the Root key reproduces the sample sample-for-sample (Volume 0 dB, Velocity 0%, Attack 0); +12 semitones lasts half as long (±2 samples); velocity 64 at Velocity 100% is −12 dB (±0.5); Attack 10 ms reaches full level after 480 samples at 48 kHz; As played starts its release at note-off; Whole sample ignores note-off.
- **Assets:** importing copies into `assets/samples/`; the same file twice keeps one copy; a different file with the same name becomes `name 2.ext`.
- **Missing sample:** a song whose sample file was deleted opens without error, its Sampler is silent and reads `Missing: …`, and a save and reopen keeps every setting and the `sample` path.
- **Playback (9.0b):** at 120 BPM, a step on every beat lands at 0, 0.5, 1.0, 1.5 s exactly (the playback sequence); swing 100% moves the second 16th from 0.125 to 0.1667 s; chance 0% never plays and 100% always does; 50% gives the same result for the same seed and about half over 64 repeats of a looped clip; a note's Pitch arrives as aftertouch for its note right before its note-on, on beat tracks only; a row Sampler answers only its note and plays a Pitch +12 note an octave up (alone, and through the engine's render).
- **Rows (9.0b):** + Row takes the next note above the highest; moving a row renumbers the notes and its steps follow it in every clip; setting a row's note to another row's swaps them; removing a row deletes its notes.
- **Migration (9.0b):** an old song (tests/data) with two pattern clips sharing a pattern, swing, Pitch and Chance on steps, and a clip trimmed to start at step 5, opens with each clip's notes at the same times, velocities, Pitch and Chance, Loop on over 16 steps, the same swing and seed, rows on 36 upward in chain order, and no pattern player; its playback sequence matches the old schedule's note-on times.
- **MIDI file on a beat track (9.0b):** a file with notes 36, 38 and 50 dropped on a beat track with rows 36–39 lands as one clip and adds one row (50).
- **New beat track and arming (after the 9.0b playtest):** a new beat track has 4 rows on 36–39 and no clip; clicking its arm button runs a MIDI track's rule without crashing (it did), and a Ctrl-click twice puts it back.
- **Render:** a beat track with a click sample on beats 1–4 renders onsets on the right samples (the PDC test's offline render).
- **Round trip:** beat clips (notes with Pitch and Chance, swing, seed, loop), rows' notes, and Sampler settings and sample paths survive save and open. Save As then deleting the original source file still plays.

- **Steps, lengths, variations (17.1):** step sizes and odd lengths keep the notes; a variation starts as a copy, keeps its own notes, layers, length and step size, and one undo brings the other back; a moved or removed row reaches the variations that aren't playing and the cells.
- **Row channels (17.2), by rendering:** giving a row a channel changes nothing heard; its fader moves only its row, the beat track's only the rest; mute, solo; a row that loses its channel (by hand, or its bus deleted) plays in the beat track and not in the next row's channel; output, deletion and undo; 32 rows with channels fit.
- **Slicing (17.3):** one row a piece with its start and end, saved in the song; notes where the pieces sounded; one undo; nothing made when there's nowhere to cut.

## Steps
- **5.1** Sampler: voices, ADSR, velocity, Note length, card with Sample… and drop, assets copy, missing state, tests.
- **5.2** Beat track, `PatternPlayer` and schedule, Beat view with rows, 16 on/off steps, playhead, Loop, audition, keys play the selected row; one pattern and its first clip.
- **5.3** Drag-and-drop onto rows, row waveforms, Velocity / Pitch / Chance modes, swing, New chance roll.
- **5.4** Multiple patterns and the picker, placing clips by double-click, clip drawing and menus, Make unique, double-click to open.
- **9.0b** Beats are MIDI: row notes, steps over clip notes, per-note Pitch and Chance, clip swing, the playback hook, the Beat view and Notes panel on the edit target, row drag and Note…, MIDI files onto beat tracks, migration, the pattern player deleted. (Builds on 9.0a's clip model.)

## Out of scope (later)
Linked clips (clips.md), a row length of its own (Logic's), stock drum samples (a licensing and taste decision), a piano-roll for samplers, and the Sampler's waveform editor (it goes with the stock-device UI spec).

## Taste items for the playtest (9.0b, DRAFT)
1. **A beat track stays a kind of its own** (a marked MIDI track with its own view; its header now shows record controls where the Beat badge was) rather than becoming any MIDI track with a "beat rack" device on it. Underneath it already is a MIDI track whose rows are Samplers answering one note each, so making it a device later is a small step.
2. **Rows from 36 (C2) upward**, + Row at the end, a row's note shown (both 17.4); *Note…* swaps with a row already on that note.
3. **No shared patterns:** each beat clip owns its notes (copy a clip to reuse it). FL users expect editing one pattern to change every clip of it.
4. **Length** in the Beat view header (1, 2 or 4 bars) and steps that shrink to fit before scrolling.
5. **Swing is the clip's**, as it was the pattern's; Chance and swing work on any MIDI clip but only the Beat view edits them for now.
6. **Old songs** flip their rows: the old top row becomes the bottom (note 36), as the piano-roll order decided.
