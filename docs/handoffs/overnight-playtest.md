# Playtest: the overnight build-out (2026-12-23)

Everything here passed the automated tests on Windows and was looked at in screenshots. Nothing was heard, played on a real keyboard, recorded through the Scarlett, or dragged with a real mouse. That's what this list is for.

**To open it:** close the app, then `git switch overnight-build` in the project folder and double-click `Launch.cmd`. To go back to how it was: `git switch main`. Work on a copy of any song you care about: songs saved by the new version may not open fully in the old one.

Recording and saving come first, since a fault there matters most; after that any order. Stop whenever. For each: does it do what you'd expect, and does it feel right?

## 1. Recording and saving (20 min, Scarlett)
1. Loop four bars, arm, Rec, and go round three times. The takes appear under the track: drag across parts to build the best one. Try *Next take* from the command palette.
2. **Punch**: only the marked stretch records.
3. Play without recording, then *Capture what I just played*. On a beat track the hits should land in the pattern, from the playhead on if the song is stopped.
4. **Unplug the Scarlett in the middle of a throwaway recording.** What you'd recorded should still be there, as a clip. (It would have been deleted before; fixed and tested without the Scarlett.) Then change its buffer size mid-recording: the same.
5. *Transpose what I play* while monitoring: is the delay bearable?
6. Save, close, reopen: takes, devices and sounds are all as they were.
7. With takes on a track and another track frozen, change the song's tempo, then drag a section somewhere else. The takes should still line up with what plays.

## 2. Sounds (20 min)
1. + Track, MIDI track, **Wavetable**. Go through its presets from the KeyLab. Drag its picture up and down. Try the pitch and mod wheels.
2. The same with **Synth** and **Keys**. Which presets are worth keeping?
3. A beat track with each of the three **kits** (Presets on its Sampler or the browser's My presets and Stock sounds).
4. On a vocal or guitar: **EQ** (the live picture), Compressor, Delay, Reverb (try Shimmer and Duck), Saturator's modes, Chorus, **Vocoder** (pick a synth track as its Voice or Sidechain source).
5. Drag on the devices' **pictures**: the tooltip says what they turn.

## 3. Arranging (15 min)
1. Drag across empty space (a stretch of time), then Delete, Ctrl+D, Ctrl+X. Shift-drag boxes whole clips. In the Notes panel the plain drag boxes notes instead. **Is this the right way round?**
2. **Main** now stays at the bottom while tracks scroll.
3. Groups: Ctrl+G, fold, drag tracks in and out. Freeze a heavy track; bounce one.
4. Drop in a loop with a known tempo, *Follow tempo*, change the song's tempo. Then the Audio panel: drag a warp marker, transpose it.
5. **Shift adds to a selection** everywhere now, and **Alt-drag copies** Session cells and song sections (Ctrl still does both).
6. *Open recent*, Save on a new song, closing one you never saved.

## 4. Session grid (10 min)
1. The Session workspace tab. Double-click cells to make clips, launch them, launch a scene. How a cell launches is in Properties now, not its right-click: select a few and change *Press* and *Starts at*.
2. **Rec jam**, Play, launch things, Stop: the arrangement should hold what you heard.
3. During a jam, press **Rec** on an armed track that was playing its cells, play a bit, Stop: your take must still be there, after what the jam wrote. Then turn Rec jam off while still recording: the jam appears once you stop, and Undo takes them back one at a time. (A fault here was fixed; with the Scarlett is the real check.)
   Then, in a song you don't mind losing, end the app from Task Manager in the middle of a jam and open it again: the jam should be in the arrangement, up to about its last second.

## 5. Moving things (10 min)
1. Devices panel, + Modulation, LFO. Drag it onto a knob, on one of our devices and on Vital. Alt-drag a ring.
2. Put effects in a rack, + Macro, turn it with a KeyLab knob.
3. Click a device, then *Next preset* from the command palette, or give it a KeyLab button.
4. Change some settings inside Vital, delete it, undo: it should come back as you left it.
5. On the MacBook: with a plugin window open, open a dialog (close an unsaved song). It should come up in front of the plugin.
6. Notes panel, B: bend a note's pitch line.
   Then click a rack by its name, or an LFO at the left: F2 renames it, Delete removes it. Double-click the number under a knob and type one. *Go to its knobs*, in the command palette, turns them with the arrow keys: do they go the way you expect?

7. **Properties beside the Arrangement, Beat and Session** (the button at the top right of each panel, if they're folded). Click a clip and drag or type its Start, Length and Gain; select three clips of different gains and drag it: they keep their differences. Is anything there you'd never use, or missing?
8. **Notes has its own place now**, beside Devices. Your own tabs are as you left them: right-click one and choose *Add what's new in ...*, or just double-click a MIDI clip. The Session workspace is in the + list beside the tabs. Is Notes tall enough there?
9. **One LFO for the whole song.** + Modulation, *For the whole song*, LFO. Drag it onto a filter on one track and a pan on another: they move in step, and still do in an export. Is it clear which sources are the track's and which are the song's?
10. **Chains side by side.** Put a Compressor in a rack, squash it hard, press *+ Chain* and turn the first chain's Level down under the clean one. Solo each, and add a chain while it plays: any click? A new chain starts at full level, so two are louder than one (as in Live): right, or should it start lower?

11. **A looper in the Session grid.** Arm a track: its empty cells get a red dot. Press one, play, press it again: it plays round from the next bar. Try the KeyLab, then a guitar or voice through the Scarlett. Is it in time, and does the first time round (a moment late for sound) bother you? From stopped you get a bar or so of count-in: right?
12. **Cells that lead on.** Pick a few cells above each other on a track, set *Then* to Next or Random and *After* to 2 bars in Properties, and launch one. Then *Legato* on two versions of a part, with *Starts at* 1/4, and swap between them.
13. **Map to… (connect by click).** Right-click an LFO at the left of Devices, *Map to…*: every knob, fader and send it can move lights up, on Vital too (there, turn the knob in its own window). Click one: connected, and the knob hasn't moved. Again with Shift held, for several; Esc stops. Right-click a connected knob ▸ Modulate ▸ *How far…* and type a number.
14. **An LFO on notes.** In Notes, open Adjustments ▸ Velocity. Right-click an LFO in Devices, *Map to…*, click the number beside *Add*. A line shows how far it goes, a row under it says how much (drag it, type it, x lets go). Loop the clip: do the velocities swell? Put a macro on Humanize's *Timing* or the groove's *Amount* the same way and turn it while the clip plays: you should hear it within a moment, with no click or gap.
15. **Solid and faint.** Give a clip some swing or Humanize and zoom in. The solid note is what you hear, the outline where you wrote it. Drag one, also under Quantize at 100%: does it make sense at once? Too faint, too much, or right? (Properties ▸ Settings ▸ View ▸ *Written notes* turns it down or off.) A swung note is now drawn late: is that what you want?

## 6. Beats (10 min)
1. A pattern longer than a bar, 7 steps, triplets; variations A, B, C.
2. Give the snare its own channel. Slice a drum loop into rows.
3. In Properties, change the kick's Tune, Start and Volume while the beat plays. Drag the edge under a row to make them all taller; double-click it to go back.

## 7. Keys and look (10 min)
1. Settings, Keys and MIDI: change a shortcut; teach a KeyLab button and a fader.
2. **Settings is new** (Ctrl+comma): groups down the left, and you can just type what you want ("stop", "ghost", "vst"). Change two things, press **Changed**, reset one, then all: your audio device and shortcuts must still be there. Are the groups where you'd look, and do the lines under each setting help or get in the way?
3. In *Opening and saving*, set *When the app opens* to the last song, and reopen the app.
4. Settings, Appearance: **Calm** (new), then Lava, Porcelain and Orbit. Icons in place of R M S I A: clearer or not? Track colours: a bar, a wash (Lava) or a dot (Porcelain)?

## 8. Sections, markers and tempo (10 min)
1. Ctrl-click or Shift-click two song sections and drag them past another: their clips and automation should go too, and one Undo puts all back. Ctrl-drag copies them. Right-click a section, untick *Moving a section moves its music*, and drag: only the label should move.
2. Shift+, and Shift+. jump to the previous and next section (DRAFT keys): do they work on your keyboard, and are they the right keys?
3. Click a tempo tag, then Delete, or type its number in Properties. Marker lines run down the tracks; in Properties, View, try the two kinds of section shading (off by default).
4. Drag a new section into an existing one: the preview should stop where the section will.
5. Set 3/4 or 7/4 and zoom out: a line per beat, then only bar lines.
6. A device card's +, then a knob in the plugin's window: the card is tinted while it waits. Is that enough to notice?
7. Notes panel: drag a time selection, then Quantize or Humanize it: the selection is re-caught by time afterwards. Does it surprise you?

## Questions only you can answer
- **VCAs** (a fader that moves other faders with no sound through it): needed? I'd leave them out for now; groups and moving several faders together cover most of it.
- **When does this become the main version?** I'd say after recording, saving and the Mac hold up, not after every matter of taste.
- Is a row of device cards, as in Live, the final shape, with more picture than knobs? That's the first talk to have after this playtest.
- Which plugin gave you trouble before the plugin check (10.4)?
- CLAP plugins need a new library. Yes or no?
- Piano and strings need recordings with a licence. Is there a budget, or free ones only?
- Glass on floating panels and Lava's background cost more time per frame than we allow. Keep the look, or make it lighter?
- The talks still to have: Auto grid, the look of device panels (14.0), writing your own devices (20.0), sharing songs (21).
