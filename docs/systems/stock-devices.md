# Stock devices: effects, instruments, MIDI effects (roadmap 11.2, 11.3, 11.5, 11.6; much of 16.1–16.3)

Status: **DRAFT by Claude**, 2026-12-23, written and built in the overnight run ([handoffs/overnight-build.md](../handoffs/overnight-build.md)). Not yet heard by Stephen. Every range, default and name is a taste item. How each looks: [device-kit.md](device-kit.md).

## Purpose
A song needs a synth, keys, a reverb, a delay and an arpeggiator before it needs any plugin. Until now the only stock sounds were the Sampler, Utility, EQ, compressor and limiter, so racks, presets and modulation had nothing to be built against (decisions.md 2026-12-14, breadth before depth).

## Pillars served
3 (every kind of device early), 2 (one parameter system: every control here can be automated, MIDI-learned and later modulated), 8 (they're ours, so a song that uses them always opens), 10 (both people always have them).

## Prior art
From general knowledge of these products, not a web search in this session: check before deepening any one device.
- **Ableton Live:** one device per job with few controls, and modes inside a device in place of near-duplicates (Chorus-Ensemble, Phaser-Flanger, Auto Filter). MIDI effects (Arpeggiator, Chord, Scale, Random, Note Echo) sit before the instrument in the same chain. *Borrowed:* both.
- **Bitwig, Vital:** free or tempo-synced time on anything that moves. *Borrowed:* a Timing switch (Song / Free) with both values kept, on every device with a time (Stephen, 2026-12-17: offer both).
- **Valhalla's reverbs:** size, decay and damping apart, slow movement in the tail. *Borrowed:* the control set.
- **Logic, Pro Tools:** plain stock pianos and organs are what people sketch with. *Not borrowed:* multi-gigabyte sample sets (pitch, "Not planned"); Keys is synthesised.

**Our own code rather than Tracktion's 4OSC and built-in effects, or Airwindows:** ours take note values, tooltips and sections, smooth every control, and don't tie saved songs to an engine's parameter list. The roadmap allowed either.

## Behaviour
**More** (16.1–16.3, 2026-12-23). A device's deeper controls go last, in a group called More that starts folded, so a card shows about nine knobs. Each does nothing until it's turned, so an older song sounds as it did. A click on any group's name folds it; the fold is saved with the device and isn't an undo step. Folded controls still work, and are still listed for automation, MIDI and modulation. From general knowledge: ducking and per-side offsets as in EchoBoy, H-Delay and Live's Delay; decay per band and shimmer as in Valhalla's and Live's Hybrid Reverb; lows kept clean as in bass saturators.

**+ Device** lists Instruments, MIDI effects, Tone, Dynamics, Space and time, Colour, Movement, Pitch, Utility, then Plugins. A MIDI effect goes first in the chain, then the instrument, then effects.

| Effect | What it does |
|---|---|
| Delay | Note values or ms, feedback to 110% (limited, so it can't run away), ping-pong, cuts on the repeats, wobble. A moved time glides like tape. More: Offset (the right side's time), Dirt and Smear (more each repeat), Duck, Width, Hold. |
| Reverb | Eight-line feedback network: size, decay, pre-delay, damping, low cut, width, movement, Hold (freeze). More: Space (Hall, Room, Plate), Early echoes, Low decay, High cut, Duck, Shimmer (an octave up, fed back; less the longer the decay, so it can't run away). |
| Saturator | Tape, Tube, Clip, Fold, Fuzz, Octave; drive, tone tilt, output. More: Bias, Keep lows, Auto level. Runs at twice the rate; its small latency is reported and the dry part of Mix is delayed to match. |
| Crusher | Bits, rate, jitter. |
| Chorus | Chorus, Flanger, Vibrato; speed, depth, feedback, width. More: Voices (1–4), Timing (Song or Free), Keep lows. |
| Phaser | 2–12 stages, free or synced sweep. |
| Tremolo | Free or synced, wave to chop, auto-pan. |
| Filter | Low, band, high pass, notch; drive; moved by the sound's level (Follow) and an LFO. |
| Pitch | ±24 semitones, fine, spread, window, feedback. Runs behind by about half its window, which its header says; not reported as latency, since the first of a sound comes sooner. Each grain is lined up with the last so notes don't cancel. |
| Gate | Threshold, attack, hold, release, range; shows its reduction. |
| Vocoder (16.4) | On the voice's track. 4–32 bands from 90 Hz to 9 kHz; each band of the second sound plays as loud as the voice is there, whatever its own tone, so a dull synth still speaks. The second sound is the sidechain track if one is picked (the usual synth), else its own buzz: a note or a chord, or noise for a whisper. Formant ±12 st, attack, release, Consonants (the voice above 5 kHz). Face: the voice's level per band. Live's Vocoder and Logic's EVOC are the references (from general knowledge). |

- **Synth:** two oscillators (sine, triangle, saw, square with pulse width), sub, noise; up to 7 detuned copies; a 12 dB filter with its own envelope, key follow and drive; an amp envelope; an LFO (free or synced) to pitch, cutoff and volume; mono with legato, glide. 16 voices.
- **Wavetable** (M19, 19.1–19.3; name DRAFT): the deep one, beside the Synth, which stays the quick one. Two oscillators, each moving through a table of 16 shapes (Shapes, Pulse, Sweep, Vowels, Bells, Folds, Steps, Drawbars: all worked out by our own code, nothing sampled), with a warp (Bend, Sync, Mirror, Fold, or Cross: the other oscillator shakes this one's phase, which is FM); up to 7 copies, sub, noise; a filter (Low 12, Low 24, Band, High, Notch, Off) with drive; a volume envelope; mono and glide; 16 voices.
  - **Every note has its own movement:** Envelope 2, two LFOs (free or on the song, starting with each note or running on, with a Rise) and eight **links**, each from a source (Envelope 2, LFO 1, LFO 2, Velocity, Key, Mod wheel, Pressure, Slide, Chance) to a control (each oscillator's Position, Warp and Level, Pitch, Noise, Cutoff, Resonance, Volume, Pan, LFO 2 speed), by −100 to 100%. Full moves pitch an octave, the cutoff six, a 0–100% control its whole range. This is the "built-in modulation" of 19.2: the track's own sources (13-modulation.md) can't tell one note of a chord from another. Both can move the same control.
  - Pressure and Slide read each note's own MIDI channel (MPE) as well as channel 1.
  - **Its face:** the two tables going back into the distance, A over B, with the shape heard now in front, moving with the newest note. Drag up and down on one for its Position; double-click puts it back.
  - The deep groups (Envelope 2, the LFOs, Links) start folded, so it opens at about the Synth's size.
  - 14 DRAFT presets.
  - *Prior art* (general knowledge; no web search this session): Serum, Vital, Pigments and Live's Wavetable share two table oscillators with a position and a warp, a sub and noise, and per-note modulation with a list or matrix of links; Live keeps it on one page. *Borrowed:* that shape, the table drawn in depth, one page. *Not borrowed:* loading your own tables, effects inside the synth (ours are devices).
- Voices are handed out by one class for both synths (`VoicePool.h`): chords, taking the oldest, and mono with gliding back to a key still down.
- **Keys:** Piano, Electric, Organ, Clav, Mallets, built from up to 20 ringing partials a note; tone, hammer, ring, release, tremolo, width, velocity. 24 voices.
- All three follow pitch bend (±2 semitones) and the sustain pedal; the Synth's mod wheel adds vibrato.

| MIDI effect | What it does |
|---|---|
| Arpeggiator | Up, Down, Up-down, As played, Random, Chord; step, gate, octaves, swing, accent, chance, hold. On the song's grid while it plays, its own clock while stopped; a phrase played just late starts at once. |
| Chord | 15 shapes or your own four notes, inversion, strum either way, level of the added notes. |
| Scale | Moves notes onto a scale (the Notes panel's list) or leaves them out; transpose. |
| Randomiser | Chance, velocity, pitch (in steps you choose), lateness. Rolls fresh each play. |
| Note echo | Repeats in note values or ms, fading, moving in pitch. |

A key let go always stops what it started, even if the device was changed while it was held.

**Sections:** a device can group its controls (`StockPlugin::section`); the card shows each group's name above its own columns (Synth, Keys).

## Connections
Named actions: none new (adding a device picks a value from a list). Styles: the card, knobs and `TextStyle::label`; faces are the `devices/screen` element; menu buttons are the zone's button with the shared chevron. Undo: one step per add, remove or turn, as every device. Saving: parameters in the device's state. Parameters: all of them, so automation and MIDI learn reach every control. Automation: yes. Routing and solo, export: ordinary plugins; Delay and Reverb report their tails. Song timeline: synced devices read the tempo map at each block. Clip playback: MIDI effects act after `playbackSequence`, so MIDI export writes the clip's own notes, not the arpeggio. Guide: Devices section. Mac: no OS code.

## Rules every device keeps (the full review, 2026-12-23)
- **Nothing jumps:** what a listener would hear step is smoothed, and a device starts at its settings (`settle`), never gliding to them. Drive fades its curve in over the first 3 dB (`dsp::Push`). A cut on the EQ fades in and out as it's switched.
- **Resonance has a ceiling:** the one filter the Filter, Synth and Wavetable share (`dsp::StateFilter`) rings up to about 12 dB over full scale, no further. Only the filter's own memory past full scale is bent, so ordinary levels go through untouched.
- **Off means off:** a device switched off hears nothing, so it starts again from silence when it's switched on (`StockPlugin::begin`), and a MIDI effect switched off tells the instrument after it to let every note go, on all 16 channels. One that looks ahead (Limiter, Saturator) reports no latency while off.
- **Notes belong to their channel**, so letting go of one of two equal notes (MPE) leaves the other.
- **Exports ring out:** the room after the last note is the devices' tails together, 4 to 30 s (DRAFT). All of it is rendered and the silence at the file's end cut off after, so a delay's or Note echo's later repeats are never lost to the quiet between them.
- Keys reads Tone, Tune, Ring, Hammer, Width and Velocity as a note starts, so moving them doesn't change one already sounding.

## Not covered
Oversampling the synths. A wavetable from your own sound. Dragging a link onto a knob inside the Wavetable (links are set as knobs for now). Freezing a MIDI effect's result into notes. Randomiser and Arpeggiator rolls differ between playback and export.

## Tests
`tests/StockDevicesTest.cpp`: every effect dry at Mix 0, finite at extremes and 10 random settings, a tooltip on every control; delay times; reverb decay; pitch; gate; filter; both instruments in tune, stopping, not clipping on one note; the pedal; arpeggio order, timing and note-offs; chord changes under a held key; overlapping keys in Scale; echoes; chain order.
**Playtest:** play each instrument, then each effect on it; an arpeggio with the song playing and stopped; does Keys' piano hold up for sketching?
