# How devices look: the kit, and each device's look (roadmap 14.1, 14.2)

Status: **DRAFT by Claude**, 2026-12-29 (away week, session 8). Direction is Stephen's: decisions.md 2026-12-23 "How devices look: one picture, or one main dial", and 14-look.md "Each control's form fits its job". Every look below is a taste item. What a device *does* is in [stock-devices.md](stock-devices.md); how a card behaves in a chain is in [devices.md](devices.md).

## Purpose
Today every setting is a knob, or a button that hides what it can be, in columns, whatever it does. You read eighteen names to find one. A device should show what it does, put the control you reach for first where your hand goes, and give each setting the form that says what kind of thing it is. Two halves: a **kit** every device is built from, so they look like one family, and a **look** for each device, made from the kit.

## Pillars served
3 (every kind of device, looked after), 4 (faster to read and set), 5 (it looks intended), 9 (every part follows the Look panel). It strains 2 if a device hides a control: so nothing is hidden for good (below).

## Prior art
Looked up 2026-12-29: Live's and FabFilter's manuals read, the other links seen only as search excerpts; **†** marks general knowledge. `prototypes/device-looks/` has the round before this, from 2026-12-23.

| Kind | Who does it well, and how | Taken | Left |
|---|---|---|---|
| EQ | [Live's EQ Eight](https://www.ableton.com/en/live-manual/12/live-audio-effect-reference/): drag a band's point for frequency and gain, a modifier or a cut's height for Q, each band its own on/off, a number under each dial, one Gain for the whole. [FabFilter Pro-Q](https://www.fabfilter.com/help/pro-q/using/bandcontrols): a band's controls appear under it when it's picked, its shape picked from a list of shapes, the wheel steps the slope, double-click types. Logic's Channel EQ †: every band's numbers in a row of columns under the picture. | The picture is the control; numbers under it; one picked band when it's low, all of them when there's height; a level at the end. | Bands you add and remove; floating controls over the curve. |
| Compressor | Live's: three views of one device (small, the curve of in against out, the level over time). Pro-C: the same choice, and Production Expert's [writers and readers](https://www.production-expert.com/production-expert-1/why-use-a-third-party-compressor-plugin) praise the feedback it gives. | The level over time with what's taken away, Threshold dragged on it. | Three views to choose from. |
| Filter | Live's Auto Filter: one handle for frequency and resonance on the curve, the moved curve drawn beside the set one. | Both. | |
| Delay | [FabFilter Timeless](https://www.fabfilter.com/help/timeless/using/overview): repeats drawn in time and edited there, one large time knob. Live's: note times as a row of buttons. | Repeats you drag; note values as a list. | |
| Reverb, colour | [Valhalla](https://valhalladsp.com/?p=149652): as few controls as the job needs, no picture, controls a mode doesn't use hidden with their values kept. Decapitator, RC-20 †: one big control. | One main dial, a few more round it; `isInUse` already hides. | |
| Synths | [Vital](https://www.edmprod.com/vital-synth/) †: each oscillator is a block with its wave in the middle, level and pan beside it, pitch as numbers you drag, copies as a number, a switch at its corner; types are picked by stepping through names; a source dragged on shows on the control. Its manual couldn't be reached on 2026-12-23; today only copies on Scribd turned up, not opened. | A block per part, in the order the sound goes; numbers for whole steps; a switch at the corner of what it switches. | Effects and pages inside the synth. |
| Movement | Live's Auto Pan, Shaperbox †: the wave that moves it, dragged. | Yes. | |
| MIDI effects | Live's Chord, Scale and Arpeggiator †: whole-step numbers and a small keyboard or pattern. | A small keyboard or steps as the picture. | |

**What people like** †**:** seeing what a control does while turning it, few controls, and nothing that moves away. **What they complain of:** tiny text, and pictures that can't be touched.

**Customisation:** all of it through the Look panel (below). Which controls show on a condensed card is ours for now; choosing your own is a later wish.

## Behaviour: the kit
### Each control's form fits its job
A setting takes its form from what it is, everywhere it shows (`usualForm`, `src/ui/DeviceControls.h`); a device's layout may name another.

| Form | For | Looks and works |
|---|---|---|
| **Dial** | an amount you ride: cutoff, drive, mix | the knob as it is |
| **Switch** | on or off | a pill: a click flips it |
| **Two-way** | one of two named things: 12 or 24, Song or Free | both words side by side, the one in use lit; a click on the other takes it. Words that don't fit fall back to a button that says which is on |
| **Pictures** | a wave, a filter's type | small drawings: all in a row, the one in use lit, if there's room; else the one in use, its name under it, and the rest in its menu with their pictures |
| **List** | named things without a picture, note lengths | a button that opens them |
| **Stepper** | whole steps: octave, semitones, voices | the number between − and +: click one for a step, drag up and down for more |
| **Number** | settings a picture already turns | the value in a field: drag up and down |
| **Fader** | a level | upright, from 0 dB either way where it goes both ways, with a meter beside it |
| **Handle** | what's best set on the picture | a dot on it: drag, turn the wheel over it, double-click |

- **Every form is the same control underneath** (`Knob`): right-click for automation, MIDI learn, modulation and *Put back*; the marks for mapped and automated; *Map to…* lights it; the keys work it (Up and Down, typing a value). How far a source moves it shows as a ring on a dial and as a line along the edge of everything else, in the source's colour with a dot where it is now.
- **Double-click** puts a dial or a fader back; on a number or a stepper it types, as every number field does. *Put back* on the right-click works for all.
- **Amounts either side** (pan, fine, gain) fill from the middle.

### Pictures
A picture (`DeviceFace`) is either dragged anywhere (devices.md "A picture is a control") or has **handles**. A handle says which settings go across, up and with the wheel, and what a double-click switches; the kit draws it, finds it under the mouse and makes one drag one undo step. A press picks it: the picked one has a ring round it, and the device can show its numbers. Where a source moves a handle, a line in the source's colour runs from where you set it to where it is now.

**They cost nothing when nothing moves:** a picture is asked 30 times a second for one number that changes when its drawing would, and draws only then; hidden, not even that. It reads what the audio thread publishes without locks and never writes to it. What it needs from the sound (`SoundTap`) is only kept while the card exists.

### Layout: the room it has
One card, laid out for its height (DRAFT sizes, all in theme sizes):
- **Low** (as the panel opens): the picture beside the controls.
- **Tall** (the body taller than the picture is wide): the picture on top, at most three fifths as high as it's wide and never more than half the body, the controls under it. A rule for every device with a picture (Stephen, 2026-12-23).
- **Blocks** (`BlockLayout`): controls that belong together, laid in rows; a block with a name folds to it. A field takes less height than a dial, so three fit where two dials do. Beside the picture the blocks stand side by side; under it they also stack while there's room. A main dial is two cells across and down, first; a level stands at the right end with its meter. A two-way or a list whose words don't fit one cell takes two.
- **A device's own table** (`arrange` in DeviceLayout.cpp) says its main dial, its blocks and forms, its level and how wide its picture is. Whatever it leaves out follows in the device's own groups, and a device without a table is all such groups. To give one a look, add its table; only the EQ needed code.
- **A device can have a layout of its own** (`DeviceLayout`): it names forms, places the controls and may show fewer at once, but every control must be reachable on the card in one click. What belongs together sits together, the main control is largest, and the order follows the sound.

### Smaller cards (specified, not built)
Full, **condensed** (the picture and the essentials below, about half as wide) and **minimised** (its switch and name on a narrow upright tab), from a double-click on the header or its right-click, saved with the device, not an undo step. Stock and plugins; a plugin's condensed card is its first three pinned controls. The **A/B** pair (14-look.md): a small *A | B* two-way in the header; the other set is kept with the device, each flip one undo step.

## Every stock device
*Kind* is decisions.md's: one **picture**, or one main **dial**. Bold is the main control; *essentials* are what a condensed card keeps. Forms not named are the usual ones. All DRAFT.

| Device | Kind | Planned look | Essentials |
|---|---|---|---|
| **EQ** | picture | *Built with the kit.* **Curve with six handles**, analyser behind; band buttons drawn as their shapes; numbers for Freq, Gain, Q; Output as a fader with a meter | picture, picked band |
| Filter | picture | *Built.* **Response, one handle** that rides the curve of a low or high pass (a band pass and a notch stay as high however sharp, so there it only shows how much Resonance); fainter, the curve where the LFO and Follow have it; type as pictures; Drive dial; Follow and LFO together | picture, type, Mix |
| Compressor | picture | *Built.* **Level over time with what's taken away** (four seconds; the sidechain's when it listens to one), Threshold a line across it, the wheel its Ratio; the curve of in against out faintly over it, for when nothing plays; the rest as numbers; Makeup fader with meter | picture, Ratio, Makeup |
| Limiter | picture | *Built.* **Reduction over time**, Ceiling a line with a handle; Boost as a fader with a meter | picture, Gain |
| Gate | picture | *Built.* **Level over time**, Threshold and Range as two lines with a handle each; times as numbers | picture |
| Delay | picture | *Built.* **Repeats in time**: the first is dragged for time and Mix, the second for Feedback; Timing two-way; note list; ping-pong switch | picture, Mix |
| Reverb | picture | *Built.* **The tail** over twenty seconds, stretched so a short one has room, with one handle halfway down it: across for decay, up for size; Space as a list; Hold switch | picture, Mix |
| Chorus | dial | *Built.* **Depth**; type list; sweep beside it; Voices stepper | Depth, Mix |
| Phaser | dial | *Built.* **Depth**; the sweep beside it; Stages stepper | Depth, Mix |
| Tremolo | picture | *Built.* **The wave**, a handle for shape and depth; Timing two-way; Stereo and Mix dials | picture |
| Saturator | dial | *Built.* **Drive**; its curve beside it; type list; Output fader | Drive, Mix |
| Crusher | picture | *Built.* **The wave in its steps**, dragged for rate and bits | picture, Mix |
| Pitch | dial | *Built.* **Semitones** as a large stepper; Fine from the middle; Window number | Semitones, Mix |
| Vocoder | picture | *Built.* **The voice's bands** as they sound (nothing on it to drag); Formant from the middle, first; Bands stepper; its own sound's note, chord and noise together; Output a fader with a meter | picture, Formant |
| Utility | dial | *Built.* **Gain** as a fader with a meter; Pan from the middle, Width from 0; flips as switches (no Mono switch: Width at 0% is mono) | Gain |
| Sampler | picture | *Built.* **The sound**, with start, end, loop and the fade in (Attack: a line the wave grows along, from End with Reverse) as handles. Release isn't on it: it runs from when the key is let go, wherever the sound is by then. Tune stepper; Volume a fader with a meter | picture, Level |
| Synth | picture | *Built, but for the window.* **Envelope** with three handles, the oscillators as blocks (wave pictures, octave stepper) before it, filter after, Volume a fader with a meter; its own window with every control | picture, Cutoff |
| Wavetable | picture | *Built, but for the window.* **The two tables**; a block each (table list, position on the picture, Pitch stepper), then copies, filter and volume; the second envelope, LFOs and links start folded; Volume a fader with a meter; its own window | picture, Cutoff |
| Keys | dial | *Built.* **Tone**; Type as a row of pictures of the five instruments (`piano`, `electricPiano`, `organ`, `clav`, `mallets` in Icons.cpp, so a theme can redraw them); how it's struck and rings under it, then Movement; Volume a fader with a meter (there is no Pedal setting: the pedal is played) | Type, Tone |
| Arpeggiator | picture | *Built.* **The pattern as steps**, sixteen of them as it plays three held keys, with their length, lateness and loudness (paler all over the less often a step plays; Random is one example); dragged for Gate and Octaves; Style list; Octaves stepper; Step list | picture |
| Chord | picture | *Built.* **A small keyboard** with the notes it plays lit and a ring on the key you play; a click adds a note or takes it out, which makes what is lit a chord of your own, with Inversion back at 0; Shape list; Inversion stepper | picture |
| Scale | picture | *Built.* **A small keyboard** (the Chord's, `KeyboardFace`) with the scale's notes lit and a ring on its home note; a click on a key makes it the home note; Key and Scale lists; Transpose stepper | picture |
| Randomiser | dial | *Built.* **Chance**; Velocity and Late as dials; the three for pitch together, its range and step as steppers | Chance |
| Note echo | picture | *Built.* **The repeats** side by side, as many as there are: as high as they're moved, as tall as they're loud, as long as Gate holds them; dragged for Pitch and Fade | picture |

**Left open** (14-look.md 14.0): whether every device keeps to the theme's one accent (drawn so), and what else than the two synths opens a window.

### The EQ
- **Picture** on top: 20 Hz to 20 kHz, ±18 dB. A handle a band: across is frequency, up is gain, the wheel is Q (a cut's slope), double-click switches the band.
- **Low card:** one row under it: six buttons with the bands' shapes, the picked one lit and those switched off faint; then the picked band's switch and numbers. Pressing a handle picks its band.
- **Tall card:** a column a band: its button and switch, then Freq, Gain and Q (a cut: Freq and Slope). Nothing to pick to see a value. Its picture is where the work is done, so it may take more than half the body, but it's still never higher than three fifths of its width.
- **Output** (new): −18 to +18 dB after the bands, at 0 in every song made before it, a fader at the card's right end beside a meter of what comes out.

## Connections
- **Parameters, automation, modulation, *Map to…*, MIDI:** every form is a `Knob`, so all as before.
- **Undo:** one step a drag, click, wheel turn or typed value. A wheel turn is everything the wheel or a touchpad does on a control until the mouse leaves it or something else is changed, so Ctrl+Z goes back to where it was before (`WheelTurn`, src/ui/SongSlider.h; the mixer, tempo, groove swing and modulation amount too). **Saving:** nothing new but the EQ's Output, a parameter like the rest, and which of a device's new blocks are folded, kept as its groups' are; which band is picked isn't saved.
- **Styles:** switches are the zone's switch, fields its field, lit halves and buttons *Buttons that are on*, pictures and icons follow *Icons* (weight), faders *Fader grooves*; new: *Device meters* (`devices/meter`). Screens as before.
- **Held keys:** Ctrl finely, Alt-drag for how far a source moves it (`DragFeel.h`), as on a dial.
- **Named actions:** none new: *Work its knobs* reaches every form, and on the EQ's low card Left and Right past the band's ends go on to the band beside. **Guide:** Devices. **Mac:** no OS code.
- Not touched: routing, takes, the timeline, rendering (the EQ's Output is in its sound, so it's exported).

## Not covered
Plugins' own faces. Dragging a source onto a handle. The smaller cards and A/B (above). Your own choice of essentials.

## Tests
`tests/DeviceKitTest.cpp`: which form each kind of parameter gets, and for every stock device that switches and wave and filter lists get theirs; clicks, drags, steps and Enter, and one undo step (typing a value: `SelectedPartsTest`); the tall and low layouts keep inside the card, never overlap and reach every control; a handle picks, drags, wheels and switches; every stock device's card, low and tall, with everything unfolded; each built picture's handles stay under the mouse; keys clicked on the Chord and the Scale; the Arpeggiator's order. `MixDevicesTest`: the EQ's Output, and an EQ saved before it sounds as it did.
**Playtest:** set up an EQ on a vocal from the picture alone, then from the numbers. Is anything harder to find than before? Pull the Devices panel tall.
