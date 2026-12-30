# Playtest: the away week (29 December 2026)

Everything here passed its tests by machine, on Windows and on a Mac, and the panels were looked at in pictures. **Nobody has heard any of it, recorded into it through the Scarlett, or dragged anything with a real mouse.** That's what this list is for.

**Part 1 is the one that counts.** If you do only that, it was worth it. The other parts can go in any order, a few steps at a time. Every step stands alone: it says what to open first, and none needs one before it. Write down the number, what happened, and which computer.

- **What you need:** any song with a recording (audio track), some notes (MIDI track) and a beat (beat track). First *File, Save As...* and give it a new name, so your own song stays as it is.
- **On the Mac** read Cmd for Ctrl and Option for Alt.
- **Names of buttons:** the transport's buttons are pictures now. Hold the mouse over one to read its name.

## Open it on Windows
1. In the app that's open now, save the song (*File, Save*). It's from 18 December and unsaved. Close every window of the app; there may be two.
2. Double-click `Launch.cmd` in the project folder. It's already on this version (`away-week`). It builds first, so the first time takes several minutes. If it says it can't write the app's file, an old copy is still running.

## Open it on the Mac
Your Mac follows `overnight-build`, and this week isn't in there. So `Launch.command` alone gives you the old version. Move it over once:
1. Save your song and quit the app.
2. Open Terminal. Type `cd ` (with a space after it), drag the project folder onto the window, press Return.
3. Paste these one at a time, with Return after each:
   ```
   git fetch origin
   git switch away-week
   git submodule update --init
   ```
   The second should answer *Switched to* `away-week`. If it says your changes would be overwritten, stop and send me that text; nothing has been changed.
4. Double-click `Launch.command`. The first build takes several minutes. From then on it keeps itself on this week's version.

To go back: the same, with `git switch overnight-build`. A song saved by the new version may not open whole in the old one, which is why you work on a copy.

## 1. Recording and saving (Scarlett, 30 min)
| | Do this | You should see or hear |
|---|---|---|
| 1 | *+ Track, Audio track*. Pick the Scarlett's input in its list, click its dot to arm it, press R. Record a minute along with the click, then Space | A clip, in time with the click when you play it back |
| 2 | Record something short on any track. *File, Save*, close the app, open it, *File, Open recent* | Everything as you left it, the recording included |
| 3 | Arm an audio track. Shift-drag over four bar numbers, turn on *Loop*. Click the small arrow beside the metronome, *Count-in 1 bar*. Press R, come in **during the count-in**, go round three times, stop | It counts in, then starts at the loop. What you played in the count-in is kept, before the loop. The button with a pile on the track shows three takes |
| 4 | The same, but play the count-in very quietly, or only breathe | Quiet playing is kept, a breath isn't. Tell me if it's the other way round |
| 5 | On a track with a recording, Shift-drag over one bar in the middle of it. Turn on *Punch*, arm the track, put the playhead a bar earlier, press R, sing, and stop after the bar | Only that bar is new. The old recording still plays before and after it, with no hole |
| 6 | The same, but press R while the song already plays, once inside the bar and once after it | The same. From after it, the song first jumps back to a second before the bar |
| 7 | Start a throwaway recording and **pull the Scarlett's cable** | The app stays open and says so. What you had recorded is there as a clip |
| 8 | With *Loop* off, start a recording and end the app by force (Task Manager; on the Mac Option+Cmd+Esc). Open it again | The song comes back with the recording in it |
| 9 | Save a song. Open the app a second time (`Launch.cmd` or `Launch.command` again) and open the same song there too. Move a clip in both, save in both | The second one says your changes go in a copy beside it. You end with two songs and nothing lost |
| 10 | Open a song from before this week, change something, save. Look in its folder | Beside it is the old one, with *(before update* and the date in its name |
| 11 | *File, Export...*, Mix, Whole song. Play the file in another app | It sounds like the song. *Sample rate* is a choice in that window now |
| 12 | *File, Export...*, and press *Cancel* while it's busy | It stops. The app used to freeze here |

## 2. On the Mac only (20 min)
| | Do this | You should see |
|---|---|---|
| 13 | Press Shift+Cmd+P and scroll the whole list, up and down | It stays open. It used to crash |
| 14 | *View, Look*, pick *Porcelain*, *Dark* at the top. Open *Beatmaking*, click in the beat, press Tab so it fills the window, press Play | **No flicker.** This is a likely fix nobody has seen on a Mac. If it still flickers, try *Graphite* and tell me both |
| 15 | *Options, Computer keyboard as MIDI keyboard*. Click a MIDI track, click in Notes, play D and E on the laptop's keys | Notes sound, no beep, and the tool in Notes doesn't change |
| 16 | *View, Look*, and click through all eight themes with a song playing | It keeps playing and stays open. If it closes, it opens in Graphite with a button to try again: send me the newest `WorldsWorstDAW` file from `~/Library/Logs/DiagnosticReports` |
| 17 | Connect AirPods. *Options, Settings, Audio*: pick them as output, then as input. Put them in the case and take them out | The app stays open. If they can't be used that way, it says so and stays on what worked |
| 18 | Save a song on the PC into a folder both computers see. Open it on the Mac. Change and save on both | Neither replaces the other: one goes beside it as a copy, and the app says so. Plugins the Mac lacks are listed once |

## 3. Tools in the Arrangement (15 min)
Open the *Arrange* tab. The tools are at the left, over the track names. Click one or tap its letter; **hold the letter** to borrow it until you let go. Undo after each.

| | Do this | You should see |
|---|---|---|
| 19 | **Range**, A: drag across two tracks, over clips | A stretch of time is selected. Delete, Ctrl+C and Ctrl+D act on just that |
| 20 | **Draw**, D: drag on an empty bit of a MIDI track, then click on another | An empty clip as long as the drag; a click makes one bar |
| 21 | **Draw** on a line: show a track's Volume (the button with points beside its name). Take Draw, press P for Properties, pick *Square*, drag along the line, and turn the wheel while you drag | A square wave of volume, its steps changing with the wheel |
| 22 | **Split**, C: click a clip, then Shift-click one | It's cut at the line; with Shift, every track is |
| 23 | **Mute**, T: click a clip, play, click it again | It turns faint and silent, then comes back |
| 24 | **Erase**, E: hold E, drag across clips, let go of E | They're gone, and you have the Pointer back |
| 25 | **Slip:** hold the mouse on the Pointer's button and pick it (or Y), drag inside an audio clip | The sound moves inside the clip; its edges stay |
| 26 | **Stretch:** the same button (or S), drag an audio clip's end | It plays slower or faster at the same pitch |
| 27 | **Join:** click one piece of a vocal, Shift-click the next one after a gap, Ctrl+J, then listen where they meet | One clip, no click at the seams |

## 4. Moving a song around (15 min)
Open the *Arrange* tab.

| | Do this | You should see or hear |
|---|---|---|
| 28 | Draw a volume line under a clip. With Range (A) select that stretch, Ctrl+D, play both | The copy has the same line and sounds the same |
| 29 | Move a clip that has a volume line under it | The line goes along |
| 30 | Right-click a track's name, *Duplicate track* | A copy under it, sounding the same. *Duplicate track without clips* is beside it |
| 31 | Select two bars of time with Range. *Edit, Insert time*. Undo. *Edit, Delete time* | Everything after moves, on every track. The loop stays where it was (known) |
| 32 | Click a clip, then turn on *Loop* | The loop goes round that clip. Drag its ends in the bar numbers: they stay where you put them, also with the beat showing |
| 33 | Click in the middle of a clip | The thin edit line lands there too, and Ctrl+V pastes there |

## 5. Beats, sounds and the transport (20 min)
| | Do this | You should see or hear |
|---|---|---|
| 34 | *Beatmaking* tab, click a beat track. Drag an audio clip from the Arrangement onto a row, then a MIDI clip onto another | Each row plays that sound; the clips stay where they were |
| 35 | *Beatmaking*, right-click a row's name, *Fill every 2 steps* | A steady hat. It replaces that row's other steps |
| 36 | *Arrange*, click a track with no clips, open the *Notes* tab at the bottom | A button in the middle, *New clip on ...*, not just text. *Audio* and *Beat* have one too |
| 37 | Drop a drum loop whose name doesn't say its tempo on an audio track and double-click it | In Properties, an offer like *4 bars at 92*. Click it: the loop follows the song. Is the number right? |
| 38 | Double-click a loop and press *Tap* in its Properties on each beat, four times or more, while it plays | *Its tempo* follows your taps |
| 39 | Double-click an audio clip, press *Reverse*, play, press it again | Backwards, then as before |
| 40 | Double-click an audio clip. **Marker** (W): click a hit, then drag the marker | The sound stretches so that the hit lands where you drop it |
| 41 | The same panel, **Pointer** (V): drag over part of the sound, press Delete. Undo. **Split** (C): click | That stretch goes; a cut where you click |
| 42 | *View, Sounds*. Click the star at the right of a sound, then *Favourites*, then *This song* | Your starred sounds; every sound this song holds |
| 43 | In Sounds, type in the search, press the down arrow, and again | Each sound plays as you reach it |
| 44 | Press *Tap* beside the tempo at the top, in time, six times | From the fourth tap the song's tempo follows |

## 6. The mixer (10 min)
Open the *Mixing* tab.

| | Do this | You should see or hear |
|---|---|---|
| 45 | Click the *+* beside *Inserts* on a strip and add an EQ. Click its small light, then its name | Off and on; the name opens it in Devices |
| 46 | Drag that insert to another strip. Then drag it back, holding Alt as you let go | It moves; with Alt it's copied |
| 47 | Click the word *Sends*, then drag the line under *Inserts* | Folded and sized on every strip at once; the faders take the room |
| 48 | Press P | The picked strip's level, pan and routing beside the mixer |

## 7. Devices (25 min)
Every built-in device looks different. Click a track, open the *Devices* tab at the bottom, *+ Device*. Then drag the panel's top edge up and look again: tall, the picture moves above the controls.

| | Do this | You should see or hear |
|---|---|---|
| 49 | **EQ** on a recording: drag a dot, turn the wheel over it, double-click it | The sound changes with the picture. Low, one band's numbers; tall, all six |
| 50 | **Compressor, Limiter, Gate** on a drum or voice: play, and drag the line across the picture | The sound going by, and what's taken away |
| 51 | **Delay, Reverb, Filter, Tremolo:** drag the dots in the pictures | You hear what you drag |
| 52 | **Saturator, Crusher, Chorus, Phaser, Pitch, Utility, Vocoder:** turn the biggest control on each | Is the thing you'd reach for first the easiest to find? |
| 53 | **Synth, Wavetable, Keys, Sampler** on a MIDI track, from the KeyLab | Keys: can you tell its five pictures apart? Sampler: drag the dots on the sound, the fade in too |
| 54 | **Chord** and **Scale** before an instrument: click keys on their little keyboard. **Arpeggiator, Note echo, Randomiser:** drag on the pictures, hold a chord | You hear it change |
| 55 | Click a device, Ctrl+C, click another track, Ctrl+V | The same device with the same settings there |

## 8. Workspaces (10 min)
**First:** tabs you already had keep their old layout until you reset them. Right-click a tab, *Reset to ...*. *Recording* is new: it's in the *+* beside the tabs.

| | Do this | You should see |
|---|---|---|
| 56 | Click the *+* beside the tabs | A small drawing of each layout, with what it's for |
| 57 | Reset *Arrange*, then *Recording, Beatmaking, Session, Mixing, Mastering* | Each has room for its main thing. Which would you never use? |
| 58 | In *Arrange* click a MIDI clip, an audio clip, then a track's name | The tab at the bottom changes to *Notes*, *Audio*, *Devices* |
| 59 | Press Shift+Tab, and again | The bottom area folds away and comes back |
| 60 | Click the pin at the top right of *Devices*, then click another track | Devices stays on the first one |
| 61 | Move a panel, right-click the tab, *Save as preset...*. Move another, right-click, *Save over ...* | Your preset has the change |

## 9. The look (20 min)
Open *View, Look*. It opens beside your song.

| | Do this | You should see |
|---|---|---|
| 62 | *Themes*: click each one | All eight were redrawn. First impression of each? |
| 63 | *Adjust*: move *Corners* and *Depth*, then click the word *Corners* | The whole app follows; more settings unfold. *Undo* steps back |
| 64 | *Adjust*, click *Font* and try a few. *Load a font file...* with one of yours | The app's text changes at once |
| 65 | *Everything, Pick a part*, click a clip. Or right-click it, *Style clip...* | That part's few main settings. Did it land on the part you meant? |
| 66 | *Code*: move a slider in *Adjust*, then change that number in the text | Each moves the other |
| 67 | *Adjust*, change something, *Save as...*, then *Themes, Share...* on it | One `.lookpack` file. It says if a font may not be passed on |
| 68 | *Themes, Install a theme...*, pick a `.lookpack` (step 67 makes one, on either computer), *Try it*, *Cancel* | You wear it, then have your own back |
| 69 | Play a big song in *Lava* for a few minutes | It moves. If the computer can't keep up, *Fewer effects* shows at the bottom right: click it to read why |

## Your calls
Only these need you. Nothing waits for them; without an answer it stays as it is.

1. **When does this week become the version you use every day?** It lives on `away-week`; your Mac follows `overnight-build`, and `main` is older still. *I'd say: once part 1 holds up on both computers, make it the main one and let the Mac follow that.*
2. **Nothing new until you've recorded, saved and reopened real songs on both computers.** There's a lot built and little used. *I'd say yes. It's the most useful rule in the plan.*
3. **Is this the finish line:** your first whole song, then a version 1 your friend can install? Add-ons in code and sharing songs would wait until after. *I'd say yes to both.* It does make your friend count again, which the pitch says they don't; the pitch is yours to change.
4. **VCAs** (a fader that moves other faders). The pitch names them, nothing needs them: groups have a fader already. *I'd take them out of the pitch.*
5. **Stereo inputs** (recording 1 + 2 as one stereo clip) aren't built. The easy way could harm how your mono vocals play. *I'd do it together with you, with the Scarlett there, after part 1.*
6. **The same song open twice:** the second one goes on in a copy as soon as you change something, with a notice, and doesn't ask first (step 9). *I'd keep it: a question is easy to click away, a lost song isn't.*
7. **Loop takes what you selected,** even over a loop you set by hand (step 32). *I'd keep it; Undo doesn't bring the old loop back, so say if that bites.*
8. **Split (Ctrl+E) cuts at the playhead,** not where you clicked in a clip (step 33). *I'd change it to where you clicked when the song is stopped.*
9. **Colour:** Porcelain has a blue accent and coloured tracks, Lava is all magenta, clips wear their track's colour everywhere (step 62). *I'd keep all three. Look at Porcelain first, it changed most.*
10. **How devices look** (part 7): the EQ shows one band's numbers when the panel is low; the synths are still wide. *I'd keep the EQ, and give the two synths a window of their own next.*
11. **Money and libraries:** good piano and strings need recordings with a licence, and CLAP plugins need a new library. *I'd use free recordings only, and do CLAP after version 1.*

The smaller ones (letters for tools, wording, how faint a muted clip is) are in [away-week.md](away-week.md), "For Stephen", with what to try for each.

## Known, and left for now
- *Insert time* and *Delete time* don't move the loop.
- A device moved to another track may lose the knob it had on your MIDI controller.
- In Porcelain on a small screen, *Arrange* shows two whole tracks, not three.
- On a rack in a low Devices panel, *+ Macro* and *+ Chain* cover the numbers under the knobs.
- A track frozen before a tempo change plays at the old speed until you freeze it again.
- If you send a modulation source to Main in the middle of a jam, that jam's clips let go of it.

## Still untried from before this week
Built by 24 December and never tried, as far as I know. When the rest is done:
- **Session tab:** arm a track, press an empty cell with a red dot, play, press it again: it goes round. Then *Rec jam*, Play, launch some cells, Stop: the arrangement holds what you heard.
- ***Capture:*** play the KeyLab without recording, then press *Capture*: the notes land in a clip.
- **Best parts of several takes:** show a track's takes and drag across parts of them.
- **Freeze** a track and freeze it again to undo: it comes back as it was.
- **Modulation:** in Devices, *+ Modulation, LFO*, right-click it, *Map to…*, click a knob: it moves. Try a knob in Vital too.
- **Hardware:** change the Scarlett's buffer size in the middle of a recording; give a KeyLab button and fader a job in *Options, Settings, Keys and MIDI*.
- **Undo a plugin:** change something in Vital, delete it, undo: it comes back as you left it.
