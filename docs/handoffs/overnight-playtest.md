# Playtest: the overnight build and push 2 (2026-12-24)

Everything here passed its tests by machine on Windows, and the panels were looked at in screenshots. Nobody has yet heard it, played it from a keyboard, recorded into it through the Scarlett or dragged anything with a real mouse. That's what this list is for.

**To open it:** save and close the app, then double-click `Launch.cmd` in the project folder. The first time takes several minutes, as it builds. (The folder is already on the new version, `overnight-build`. To go back: `git switch main`, then `Launch.cmd` again.)

**Before you start:** a song saved by the new version may not open in the old one, or not fully. Try things on a new song or a copy.

Part 1 matters most, then go in order. Stop whenever you like. For each line: did it happen as written, and did it feel right?

## 1. Recording and saving (25 min, Scarlett)
1. Arm a track, record a minute, Stop. The recording is there, in time with what you played along to. Save, close, open: all as you left it.
2. Turn Loop on over four bars, arm, Rec, and go round three times. Three takes appear under the track. Drag across parts of them to build the best one.
3. **Punch** on, Rec: only the marked stretch is recorded over.
4. Play along without recording, then *Capture what I just played*. The notes land in a clip.
5. **Pull the Scarlett's cable in the middle of a throwaway recording.** What you had recorded is still there, as a clip.
6. Record again and end the app from Task Manager while it records. Open it: it offers the song back, with the recording in it.
7. In the Session workspace (the + beside the tabs), arm a track. Its empty cells get a red dot. Press one, play, press it again: it plays round from the next bar. Try the KeyLab, then a guitar or voice. The first time round starts a moment late for sound: does it bother you?
8. *Rec jam*, Play, launch some cells and a scene, Stop. The arrangement holds what you heard.

## 2. The everyday things (15 min)
1. Click a clip, then a track's header, then press Delete: the track goes, not the clip. Undo. **Delete always takes what you clicked last**, in every panel, the mixer and the Session grid too.
2. Drag across empty space: a stretch of time is selected; Delete, Ctrl+D and Ctrl+X act on it. Shift-drag boxes whole clips.
3. Put a few tracks in a group (Ctrl+G), fold it, drag one out. Freeze a track and unfreeze it: it comes back as it was.
4. Drag two song sections past another one: their clips and automation go along, and one Undo puts it all back.
5. The button at the top right of a panel opens **Properties**. Change a clip's Start, Length and Gain there.
6. Open Settings (Ctrl+comma) and type what you're after: "stop", "ghost", "vst".

## 3. Sounds (15 min)
1. Play **Wavetable**, **Synth** and **Keys** from the KeyLab, and go through their presets. Which would you keep?
2. A beat track with each of the three kits.
3. On a voice or guitar: EQ, Compressor, Delay, Reverb, Saturator, by dragging on their pictures.

## 4. Things that move (15 min)
1. In Devices, *+ Modulation*, LFO. Right-click it, *Map to…*: everything it can move lights up. Click a knob: it moves. Try one in Vital's own window.
2. **An LFO on notes.** In Notes, open Adjustments, Velocity. *Map to…* as before, then click the number beside *Add*. Loop the clip: the velocities swell.
3. Put a macro on the groove's *Amount* the same way and turn it while the clip plays. You should hear it within a moment, with no click or gap.
4. **Solid and faint.** Give a clip some swing and zoom in. The solid note is what you hear, the outline is where you wrote it. Drag one: does it make sense at once?

## If you have more time
- **Hardware:** change the Scarlett's buffer size mid-recording (what you had stays). Turn a KeyLab knob mapped to a macro. On the MacBook, open a dialog with a plugin window open: it comes up in front.
- **Loops:** drop in one with a known tempo, *Follow tempo*, change the song's tempo. In the Audio panel drag a warp marker.
- **Beats:** a pattern of 7 steps, or longer than a bar; variations A, B, C; the snare on its own channel; slice a drum loop into rows.
- **Chains side by side:** a Compressor in a rack, squashed hard, *+ Chain*, and turn the first chain's Level down under the clean one. Add a chain while it plays: any click?
- **One LFO for the whole song:** *+ Modulation*, *For the whole song*. Put it on two tracks: they move in step.
- **Cells that lead on:** pick a few above each other, set *Then* to Next and *After* to 2 bars, launch one.
- **Pitch lines:** in Notes press B and bend a note's line.
- **Punch in from a jam:** while *Rec jam* runs, press Rec on an armed track, play, Stop. Both your take and the jam are there.
- **Keys:** teach a KeyLab button and a fader in Settings, Keys and MIDI. Shift+, and Shift+. jump between sections.
- **Undo a plugin:** change settings inside Vital, delete it, undo. It comes back as you left it.

## Matters of taste
No right answer; say what you'd rather have.
1. A swung or humanized note is now drawn where it sounds, so a little late. Is that what you want? (*Written notes*, in the Notes panel's settings, turns the outline down or off.)
2. A cell dragged to the arrangement by hand: should an LFO on its notes then follow the song, or the clip itself as it did in the cell? It follows the song now.
3. A plain drag in the arrangement selects time, in Notes it boxes notes. The right way round?
4. Icons in place of the letters R, M, S, I and A: clearer or not?
5. A new chain in a rack starts at full level, so two are louder than one. Or should it start lower?
6. The theme **Calm** is new; Lava and Porcelain mark tracks in new ways. Settings, Appearance.
7. Is Notes tall enough in its new place beside Devices?

## Known, and left for now
- If you send a modulation source to Main in the middle of a jam, that jam's clips let go of it.
- A track frozen before a tempo change plays at the old speed until you freeze it again.

## Questions only you can answer
- When does this become the main version? I'd say once part 1 holds up, and the Mac does.
- **VCAs** (a fader that moves other faders, with no sound through it): needed? I'd leave them out.
- Is a row of device cards, as in Live, the final shape, with more picture than knobs? The drafts to react to are in `prototypes/device-looks/`. That talk comes after this playtest.
- Which plugin gave you trouble before?
- CLAP plugins need a new library: yes or no?
- Piano and strings need recordings with a licence: is there a budget, or free ones only?
- Glass on floating panels and Lava's background take longer to draw than we allow. Keep the look, or make it lighter?
