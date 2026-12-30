# Around the app

## Start here
This guide sits beside your work: click a heading to open or close it. Drag the Guide by its header to move it or float it, and open it again from Help.
The window is made of panels. Drag a panel by its header to move it, drag the line between two panels to resize them, and use the View menu to bring back one you closed. {view.maximise} makes the panel you're in fill the window.
The tabs at the top right (Arrange, Recording, Beatmaking, Session, Mixing and Mastering) are ready-made layouts, one for each kind of work. There is a layout for a small screen and one for a large screen; a new tab, or Reset, takes the one that fits your window. "Everything" in the + list shows every panel at once. The + list draws each layout and says what it is for. A tab you have changed says so when you point at it; right-click it to reset it, to save it as a preset of your own, or to save over a preset of yours. If they don't all fit, » lists the rest. A tab opens the way you left it; to start each one fresh every time, turn off "Open workspaces as I left them" under Opening and saving in {options.settings}.

If a workspace you've had for a while is missing a newer panel, right-click its tab and choose "Add what's new": it puts the panel in and leaves the rest as you have it. The editors (Devices, Notes and Audio) share the space along the bottom; double-click a MIDI clip and Notes opens there. Pick a MIDI clip and Notes comes forward there, an audio clip and Audio does, a track and Devices does: only the tabs switch, and you can turn that off with "Editors follow what you pick" under Opening and saving in {options.settings}. {view.editor} folds that area away and back. The pin in the Devices header ({view.pinDevices}) keeps it on one track; the Mastering workspace starts with it on Main.
The word MIDI at the bottom left lights when your keyboard is heard.
Right-click almost anything to see what you can do with it. {view.palette} finds any command by name.
{file.openRecent} lists the last songs you worked on. {edit.undo} undoes and {edit.redo} redoes. {file.save} saves, and asks for a name the first time. A song is a folder: copy the folder and you've copied the song. If the song was also changed on another computer, or is open twice, saving never replaces the other one: yours goes beside it as a copy, and the app says so. If there's unsaved work from before the last save, the app asks which to open and keeps the other beside it. Files named (copy), (unsaved), (saved) or (before update) are those: open one like any song, or delete it when you're sure. If a song uses plugins this computer doesn't have, the app lists them once. If you close a song you never named and choose not to save it, it goes; one with sounds or recordings in it waits and goes to the bin the next time the app starts.
{edit.rename} renames whatever you've selected. To change a shortcut, or give a command a button on your MIDI keyboard, choose {options.keys}. Its last group lets knobs and faders move things like the selected track's volume, the same in every song.
On Windows, {menu.file}, {menu.edit} and the others open the menus from the keyboard.
No sound? Open {options.settings} and pick your speakers or interface under Audio. If two devices can't work together, the app says so and stays on what worked.

## The transport {transport}
The strip across the top plays and records. Its buttons are pictures: hold the mouse over one to see its name.
- {transport.play} starts and stops.
- In a narrow window, the controls that don't fit wait behind the » button at the end.
- {transport.record} records onto armed tracks. With Loop on it goes round and keeps every pass as a take. Recording over a clip keeps the old one as a take too.
- {transport.punch} records only inside the loop range: press Record a little before it and play along. What was there outside the part you recorded stays.
- {transport.recordAdds} puts the notes you record into the clip that's there, and you hear them the next time round. Beat tracks always do this.
- {transport.capture} makes a clip of what you just played on the keys, even though you weren't recording. On a beat track it goes into the pattern.
- {transport.loop} turns the loop on, round the time, clips or notes you've selected, and off again. Shift-drag on the ruler to choose the stretch, or select clips, time or notes and press {clip.loopPlayback}.
- {transport.metronome} turns the click on and off. The small button beside it gives you 1 or 2 bars of click before recording starts. What you play in them is kept, as a pickup before the take.
- Type in the tempo (BPM) box to change the speed, or press Tap in time a few times. The list beside it is the time signature.

## Arrangement: your song on a timeline {arrangement}
Each row is a track. Time runs left to right, and the blocks on a track are clips.
- Main sits at the bottom with its level, and stays there while your tracks scroll. To let it scroll with them, turn off {view.pinMain} in the View menu.
- "+ Track" under the track names adds an audio track (for mics and instruments), a MIDI track (notes that play an instrument), a beat track (drums) or a bus (a group for mixing).
- On each track: the loudspeaker mutes it and the headphones solo it; the dot arms it for recording, the microphone lets you hear its input, and the list picks that input. Beside its name, the line with points shows its automation, and the pile (once it has takes) shows its takes.
- Ctrl-click headers to select several tracks, Shift-click for everything between. Mute, Solo, colour, delete and the mixer's faders then work on all of them.
- {track.group} puts the selected tracks in a group with its own fader and devices. - on its header folds it; {track.ungroup} takes it apart.
- Right-click a header, then Colour, to colour a track and its clips. A clip can have its own colour too.
- Click a header (or its strip in the mixer) and press Delete to remove the track. Delete always takes what you clicked last. While you record, undo and deleting tracks wait until you stop.
- Drag a header to move tracks, or into and out of a group. Drag its bottom edge to make the row taller or lower. In Settings, a height or size of 0 is Automatic: the theme's own.
- {track.soloSafe} keeps a track playing when you solo others: use it on a reverb.
- Under a track with takes shown, drag across a take to play that part of it, or press Use for all of it. The parts you hear are bright.
- Click a take to select it: {edit.delete} deletes it, {edit.rename} renames it, and what the track plays stays.
- {take.next} and {take.previous} play your takes one after another, to choose the best. Give them keys in Settings, Keys and MIDI.
- Double-click empty space on a MIDI or beat track to make a clip. Double-click any clip to open it.
- Tools sit in the corner over the track names. Tap a tool's key to switch, or hold it to borrow the tool until you let go; Esc goes back to the Pointer. The same key is the same tool in Notes.
- {notes.pointerTool}: everything below. {tool.range}: drag anywhere, over clips too, to select a stretch of time; double-click a clip for exactly its length.
- Hold the Pointer's button for two more. {tool.slip}: drag inside a clip to move what it plays while its edges stay; Ctrl+Alt-drag (Cmd+Option on a Mac) does the same with the Pointer. {tool.stretch}: drag either end of a clip to play it slower or faster at the same pitch; notes spread out.
- In Properties, the Pointer can be set to select time in the upper half of a clip, and move the clip by its name and lower half.
- {notes.splitTool}: a click cuts the clip where the line shows; Shift cuts every track, Alt goes off the grid. {tool.mute}: click or drag across clips to silence them; they stay, drawn faint, and the same again brings them back. {notes.eraseTool}: click or drag across clips to delete them, or across points in an automation lane.
- {notes.drawTool}: drag on a MIDI or beat track to make an empty clip, or click for one a bar long. In an automation lane it draws the line; its shapes, such as Sine and Square, are in Properties ({view.properties}), and the wheel changes their step while you draw.
- {notes.mute} silences the selected clips, or just a selected stretch of time, and brings them back. Slicing a clip mutes it: this is how to hear it again.
- {notes.glue}, called Join here, makes a track's selected clips, and what lies between them, one clip. Audio is written to a new file with its fades and levels in it; notes stay notes. With a stretch of time selected, the new clip is exactly that long.
- Click empty space, or a clip, to choose where {edit.paste} goes. Drag across empty space to select a stretch of time: copying, deleting and splitting then work on just that stretch. Click the bar numbers to move the playhead: it lands on the grid, or exactly there with Alt.
- Point at an audio clip and drag a square at its top corner to fade it in or out. Drag up or down as well to change the fade's shape.
- Shift-click adds a clip to the ones selected, or takes it out, and Shift-drag on empty space draws a box round whole clips. Notes, automation points and Session cells work the same way.
- After recording several takes, use the take lanes to pick the best parts. To keep different versions of a pattern in one clip, use its variations. To try parts against each other live, put them in the Session grid.
- {track.freeze} turns a track into plain audio to save the computer work; choose it again to get everything back. A frozen track also plays on a computer that doesn't have its plugins. {track.bounce} makes an audio copy on a new track. Nothing new goes on a frozen track until you bring it back.
- Drag a clip to move it, or drag its edges to trim it. {alt}-drag ignores the grid.
- Sections, markers and tempo changes each get a row over the bar numbers once there is one. Right-click the bar numbers to add the first.
- In a small panel, Properties, lanes and tools fold so the clips or notes keep most of it. Open one and it stays open.
- Properties, folded down the side at first ({view.properties} opens it), has the exact numbers for what's selected: a clip's start, length, repeat, level, pitch and fades, or a track's name, colour, input and output. With several selected, a typed value goes to all of them and a drag moves each by the same amount. Its Settings tab has the grid, the tempo at the playhead, what shows over the bar numbers, how tall the tracks are and whether the view follows the playhead.
- {edit.duplicate}, {edit.split} and {edit.delete} work on the selected clips; {edit.split} cuts them at the playhead. Copies and moves take the track's automation along; Settings, *Automation follows clips*, turns that off for clips. A selected stretch of time always takes it.
- With a stretch of time selected, {time.insert} puts that much empty time in and {time.delete} takes it out of the whole song: everything after moves, on every track.
- {track.duplicate} copies a track with everything on it; {track.duplicateEmpty} copies only its devices and mixer settings. Both are in a track's right-click.
- {clip.loop} makes a clip repeat its content to its end.
- The mouse wheel scrolls the tracks, Shift+wheel scrolls in time, and {ctrl}+wheel zooms.
- The ruler's top rows hold song sections, markers and tempo changes. Right-click them to add one. A faint line runs down the tracks at each marker, and sections can shade the tracks behind them (both in Properties, under View).

## Session: jamming with clips {session}
The Session panel is a grid for trying things out: a column for each track, a row for each scene. Press a clip and it starts in time with the rest. The Session workspace shows it beside the arrangement.
- Double-click an empty cell on a MIDI or beat track for a new clip. Or drop a sound or a MIDI file in, or drag clips over from the arrangement (they're copied).
- Press a cell's triangle to start it. It waits for the next bar, and the track's other cell stops there. The Launch list sets how long it waits.
- To swap between versions of a part mid-bar, turn on Legato for them in Properties: a cell then goes on from where the last one had got to, instead of from its start. Set Starts at to 1/4 or None to swap quickly.
- A cell can lead to another by itself: in Properties, set Then to Next, Previous, Random, Again or Stop, After to how long it plays first, and Chance % to how often it happens. Cells next to each other on a track take turns; leave an empty cell between two groups.
- To record into a cell, arm the track (its record button): its empty cells get a red dot. Press one and play. It records from the next launch point; press it again and it plays round from the next one. In Properties, Record length can end it for you after so many bars. The action {session.recordCell} does the same from a key or a MIDI button.
- {notes.mute} silences the selected cells, or brings them back: they stay, drawn faint, and launch without a sound.
- A square stops the track. The triangles down the right start a whole row, and tracks with nothing there stop.
- A track plays its cells or its arrangement, never both. While it plays cells its lane in the arrangement is dimmed: press Back to arrangement on it to hear the arrangement again.
- Drag a clip to another cell to move it, or hold Alt to copy. Drag it into the arrangement to use it there. Double-click a clip to edit its notes.
- Rec jam writes what you play into the arrangement: turn it on, press Play and launch cells. Press Stop and the clips are there, where you heard them. One undo takes the whole jam back. If the app or the computer goes down mid-jam, the jam is there when you open the app again.
- Properties, beside the grid, shows what you clicked last. A cell has its loudness, its length and how it launches: on a press, only while held, or on and off in turn, and what it waits for. A scene has its name and colour, and a track's name shows the track. Select several cells to change them together.
- Drag the right edge of a track's name to set the columns' width, or the bottom edge of a scene to set the rows' height.

## Audio: a sound up close {audio}
Double-click an audio clip to see it large here, with its tempo and pitch in Properties at the side.
- {clip.followTempo} makes a clip keep to the song's tempo without changing its pitch. A file with its tempo in its name, like "120bpm", comes in following already (Settings, Sounds turns that off). Clips in the Session panel always follow.
- If a loop plays at half or double speed, its tempo was read wrong: press Half or Double, or type the right one.
- When a loop doesn't say its tempo, Properties may offer what its length says, like "4 bars at 92". Click it to set that tempo and have the clip follow the song. Nothing changes until you do. No offer? Play the clip and press Tap on each beat, four times or more.
- {clip.reverse} plays the clip backwards; press it again to turn it back. Its warp markers stay on their moments of the sound.
- Transpose moves the pitch in semitones and Fine in hundredths of one. The length stays the same.
- Percussive keeps the snap of drums; Melodic is smoother on notes and voices.
- Tools are along the top. {notes.pointerTool}: drag on the sound to select that stretch of the song. {tool.marker}: click to pin a moment with a warp marker, click a marker to remove it. {notes.splitTool}: a click cuts the clip in the song; hold its button to slice the clip to a beat track.
- To pull a hit onto the beat, pin it with a marker, then drag the marker. The sound on each side stretches to fit. With the Pointer, double-click adds or removes one. The small ticks show where hits start.
- Its level, name, colour and Repeat are in the Settings tab of Properties.
- The same settings are in the clip's right-click, under Time and pitch, and change every selected audio clip.

## Beat: making drums {beat}
The Beat panel is a step grid. Each row is one sound and each box is a moment in the bar.
- With no beat track selected, "New beat track" in the middle makes one with an empty bar.
- Click a box to turn a hit on or off; drag to paint several.
- Drag an audio file onto a row to give it a sound, or onto the space by "+ Row" to add one.
- Drag a clip from the arrangement or the Session grid onto a row the same way. An audio clip brings the part it plays, at its level and pitch; a MIDI or beat clip brings the sound it makes. The clip stays where it is.
- Right-click a row's name and choose "Fill every 2 steps", 4 or 8 for a steady hat or kick. It replaces the row's other steps.
- Length sets how long the pattern is: bars, a bar of another metre such as 7/8, or any number of steps. The button beside it sets how long one step is, triplets included. Groove adds swing: "Shape groove..." in its list lets you set the swing yourself or draw how late and how loud each step plays, and keep it for other songs.
- A, B, C and D are variations: up to four patterns in one clip. Pick an unused letter to start from a copy of the pattern you're on. Copies of the clip in your song can each play a different one.
- Right-click a row's name and choose "Its own channel" to give it its own fader and effects in the mixer. "Show its channel" opens those effects.
- Properties, beside the steps, holds the selected row's sound: how loud it is, its tune, where it starts and ends, the note that plays it. Drag a number or type it. Its Settings tab holds the clip's length and groove, and which way up the rows are listed.
- Drag the edge under any row to make them all taller; double-click it to fit them to the steps again.
- The Velocity, Pitch and Chance modes change how hard, how high and how often each step plays: drag up or down on a lit box. A lit box under the mouse shows that value as a number. Switch back to Steps to turn hits on and off.
- While the Beat panel shows, Play loops the pattern.

## Notes: the piano roll {notes}
Double-click a MIDI clip to edit its notes. Higher notes are higher up. With no clip open, the button in the middle opens the one at the playhead, or makes one.
- Double-click empty grid to add a note. Drag a note to move it, or drag its ends to change its length.
- Tools: {notes.pointerTool}, {notes.drawTool}, {notes.splitTool}, {notes.eraseTool} and {notes.lineTool}.
- To make one note slide or wobble, take the {notes.lineTool}, press on the note and drag up or down. Drag the line between two points to curve it; double-click it to add a point. {notes.glide}, in the right-click, slides each selected note into the one after it; {notes.clearLines} takes the lines off again. Built-in instruments follow these lines. For a plugin that can (its maker calls it MPE), right-click its card and tick Send pitch lines.
- The stalks under the grid are velocity (how hard each note is played). Drag them up or down.
- {edit.quantize} moves notes onto the grid, to tighten up timing.
- The Properties side panel has two tabs. Tool holds the options for the tool in your hand and what's selected, with Quick actions at the end; Settings holds the clip's, the song's and the panel's own. {view.properties} shows or hides it.
- To change a number in Properties, click it and type, or drag it up or down (hold Ctrl, or Cmd on a Mac, for small steps). "More" opens the options you'll need less often.
- Adjustments, under both tabs, are bigger changes such as Quantize and Humanize. "+ Add adjustment" adds one; click its name to fold or open it. An adjustment stays on the notes it was first used on (the selected ones, or all of them), so you can change it at any time. Notes you add later stay out of it, unless you select them together with one already in it and choose "Act on the selected notes" in its ... menu. Adjustments work from the top of the list down; drag one by its name to reorder them. Its eye turns it off and on, its round arrow gives the notes back as they were, and "Make permanent" in its ... menu keeps the result and lets the adjustment go.
- An LFO, a macro or another source from the Devices panel can turn an adjustment's number, or the groove's: hats that swell over four bars, or a feel you loosen with one knob. Right-click the source, choose {modulation.map}, then click the number; or right-click the number and choose Modulate. A line by the number shows how far it goes, and the row under it says how much: drag it, type it, or click its x to let go. Each note takes the source's value at the moment it starts. Turn the source while it plays and you hear it a moment later (after the take, if you're recording). Making an adjustment permanent keeps the notes as you see them and lets the source go. In a clip that repeats, each time round can differ; Settings, Clip, "Sources follow" can make them all alike, as a cell in the Session grid always is. A Follower can't do this: it hears sound, which comes after the notes.
- In Humanize, the - and + beside each amount choose which way notes may go: earlier or later, softer or louder, shorter or longer.
- The solid note is what you hear. When an adjustment, the groove or a source plays it somewhere else, a faint outline shows where you wrote it, and a ring in the velocity lane shows the velocity you wrote. Drag the solid note: the outline goes with the mouse, and the solid one shows how it will play. Settings, View, "Written notes" shows the outlines for the selected notes only, or hides them.
- To use Properties without the mouse, choose {notes.focusProperties} in the panel's ... menu (you can give it a key): Up and Down move between rows, Left and Right change a value, Enter types or opens, Esc goes back. It works in every panel that has Properties.

## Devices: instruments and effects {devices}
This panel shows what's on the selected track, in the order the sound passes through it.
- "+ Device" adds an instrument or an effect. Built-in instruments: the Sampler (plays a sound file), Synth (electronic sounds from scratch) and Keys (piano, electric piano, organ, clav and mallets). Plugins you have installed are listed too.
- Built-in effects are grouped by what they do. Tone: EQ and Filter. Dynamics (loud and quiet): Compressor, Limiter and Gate. Space and time: Reverb and Delay. Colour (grit): Saturator and Crusher. Movement: Chorus, Phaser and Tremolo. Pitch moves a sound up or down, and says how far behind it runs: a shorter Window is quicker. Vocoder makes a synth speak: put it on a voice's track and pick the synth's track in its Sidechain box, or let it play its own notes. Mix sets how much of an effect you hear.
- MIDI effects change the notes before the instrument plays them: Arpeggiator plays held keys one at a time, Chord adds notes to each key, Scale keeps you in key, Randomiser varies them and Note echo repeats them.
- Where a device has Timing, Song follows the tempo and Free uses the time you set by hand; the knob beside it changes to match.
- The Sampler shows its sound's waveform: drag the dots to set where it starts and ends, and with Loop on, where it loops from. The dot just under Start's (End's, with Reverse on) is the fade in: drag it sideways and the wave grows along the line. Drop a sound from the Browser or a clip from your song on it to play that. Choke, on a beat track, makes one row stop another with the same number, as a closed hat stops an open one.
- Wavetable is the synth for sounds that move. Drag up or down on its picture to pick a shape, and open Links to have an envelope, an LFO or your playing move a control, separately for every note.
- A device's picture can be dragged: hold the mouse over it to see what it turns.
- The EQ is worked on its picture: drag a dot across to choose which sounds and up or down for how much, turn the wheel over it to make it narrower or wider, double-click to switch it on or off. The buttons under it, drawn as what each band does, pick one, and its exact numbers are beside them. Make the panel taller and every band's numbers show at once. Behind the curve is the sound going through; Output, at the end, evens out how loud it is.
- Controls look like what they do: a dial for an amount, a switch for on or off, small pictures for waves and filter types, - and + for whole steps (or drag the number up and down), and a fader beside a meter for a level.
- The Compressor's picture is the sound over the last few seconds: the bright part is what it takes away. Drag the line across it for Threshold.
- The Limiter's picture shows what it takes off the peaks: drag the line for Ceiling; the fader beside it is Boost. The Gate's shows the sound coming in and what it shuts out: drag the Threshold line, or the fainter Range line. On the Reverb's, drag the dot sideways for how long the tail rings and up for how big the space is. Utility's Gain is a fader beside a meter of what comes out; on Pitch, the wide number between - and + is the semitones.
- On the Delay's picture, drag the first repeat sideways for the time and up for how loud, and the second repeat for how long they go on. The Filter, Tremolo and Synth have dots to drag too.
- Chord shows a small keyboard with the notes it plays; the key you press has a ring. Click other keys to build a chord of your own. Scale shows its notes the same way: click a key to make it the home note.
- The Arpeggiator's picture is the pattern it plays from three held keys: drag across for how long each note is held and up for more octaves. Note echo's is the repeats: drag up or down to move each one's pitch, and sideways for how fast they fade.
- Keys shows its five instruments as pictures: grand piano, electric piano, organ, clav and mallets, in that order. Click one to play it; new notes use it.
- Pull the Devices panel tall and the pictures move above the knobs.
- Click a group's name on a device, like More, to fold or unfold its knobs. More holds the deeper controls, and each does nothing until you turn it.
- Presets, beside a device's name, sets all its knobs at once to a ready-made sound. "Save as preset..." there keeps your own. To save a whole track's devices, right-click the track and choose "Save devices as preset...".
- Click a device to pick it (it gets an outline). Then "{device.nextPreset}" and "{device.previousPreset}" step through its sounds while you play, and "{device.toggle}", "{device.next}" and "{device.previous}" work from the keyboard or a button on your controller: give them keys in Settings, Keys and MIDI, or find them in the command palette.
- The switch on a device turns it off and on; the x removes it.
- Edit opens a plugin's own window. Its "+" adds one of the plugin's controls to the card: click it, then move that control.
- Right-click a knob, a switch or a number to link it to a knob on a MIDI controller, to automate it or to put it back.
- {automation.learn} waits for you to move any control. While it waits, as after a device card's +, the devices it can learn from are tinted and outlined.
- A note that starts before its clip but runs into it plays from the clip's start. Right-click the clip and untick "Play notes started before the clip" to leave it silent.
- Drag a device by its card to change the order the sound passes through.
- {edit.copy}, {edit.cut}, {edit.paste} and {edit.duplicate} work on the device or rack you clicked last. To put it on another track, copy it, select that track and paste: its settings, and what moves its knobs, come along.
- To hold several devices together, right-click one and choose Put in a rack, then drag others onto it by their cards. A rack folds, switches off, moves and saves as one. "+ Macro" on it adds a knob that can turn any of the knobs inside. To put all a track's effects in one, right-click the track.
- A rack can play its effects side by side as well as one after another. Press "+ Chain" on it: what was there becomes Chain 1, and Chain 2 is empty. Both hear the same sound and are added together, so a squashed copy can sit under the clean one. Each chain has its own level, pan, on/off and solo. Only effects go in chains.
- Click a rack by its name, or a modulation source, to pick it, as you pick a device. {edit.rename} renames it, {edit.delete} removes it, and {device.moveEarlier} and {device.moveLater} move a device or rack along. {rack.unpack} takes a rack apart and keeps its devices.
- To set a knob exactly, double-click the number under it and type. To work knobs without the mouse, pick a device and choose {device.knobs}: Left and Right go between them, Up and Down turn one, and Esc goes back.
- "+ Modulation", at the left, adds something that moves knobs for you. LFO is a wave that goes round and round, Steps is a pattern you draw, Random changes by chance, Follower follows how loud the track is, Keys follows what you play. A Macro is one knob that turns several others. {modulation.next} and {modulation.previous} go through them.
- To connect one, right-click it and choose {modulation.map}: everything it can move lights up, and the next click connects that. Shift-click to connect several, Esc to cancel. Or start from the other end: right-click any control, faders and sends too, and choose Modulate. The coloured ring shows how far it moves the knob, and the dot shows where it is now. To change how far, Alt-drag the knob, or right-click it and choose Modulate, How far. Click its name at the left for its settings and a list of what it moves.
- One source can move things on several tracks, in step: in "+ Modulation", choose "For the whole song", or pick a source you have and choose {modulation.wholeSong}. It then lives on Main, and shows below the others at the left on every track.
- To turn several knobs from one on your MIDI controller, add a Macro, drag it onto each of them, then right-click the Macro's own knob and choose Learn MIDI.

## Sounds: your samples {sounds}
Show it with {view.sounds}.
- "+ Add folder..." adds a folder of audio files from your computer.
- "Stock sounds" and "My presets" are always there: drag a preset onto a track, a device or the empty space below the tracks, or double-click it. A drum kit changes the sounds of a beat track and keeps its pattern.
- "This song" lists every sound your song holds. "Favourites" lists what you've starred: click the star at the right of a row, or right-click it, from any folder.
- Click a sound to hear it, or move with the up and down arrows: each plays as you reach it (down arrow from the search box steps into the results). With Sync on, a loop that says its tempo plays at your song's, starting on the next beat. Drag it onto a beat row, a Sampler or an audio track.
- If a sound you drop into the song was made at another sample rate than your interface runs at, you're asked once whether to switch. It plays at the right pitch either way. "Offer to switch sample rate" in {options.settings}, Audio, turns the question on or off.
- Right-click an audio clip and choose "Slice to a beat track" to cut a loop at its hits, its warp markers or every so many beats. Each piece gets its own row, and a beat clip plays them back as the loop did.
- "Songs" holds your other songs. Open one with its arrow to see its tracks, and a track to see its devices and clips. Drag any of them into this song: a clip onto a track, a device onto a track's devices, a whole track anywhere in the Arrangement. Double-click a clip or a device to add it where you're working. Right-click a song to add all its tracks. The other song isn't changed.
- {view.findSound} searches all your folders.

## Mixer: balancing the song {mixer}
One strip per track, and Main (everything together) on the right.
- The fader sets how loud the track is, the knob sets left or right, the loudspeaker mutes and the headphones solo.
- The meter shows the level, here and at the end of each track's header. Keep Main out of the red.
- "CPU" at the bottom of the window is how hard the computer is working. If it gets near 100%, freeze a track or two.
- Inserts are the track's devices, in the order the sound passes them. Click one to open it, its light to switch it off, the + to add one. Drag one to move it, to another strip too; hold Alt as you let go to copy it. An orange name is a plugin this computer doesn't have. "Frozen" means the track is frozen, so its devices rest.
- The + beside Sends copies some of a track to a bus, for example to share one effect between tracks. Make the bus first ("+ Track", then "Bus" in the Arrangement).
- Click Inserts, Sends or Pan to fold it on every strip, and drag the line under it to size it. In a small window they make way for the faders by themselves; what you set by hand stays. Drag a strip's right edge to make them all wider.
- {view.properties} opens the Properties beside the strips: the picked track's level, pan and routing, and under Settings which parts show.
- Main's Inserts are the effects on the whole song.
- {view.routing} shows where every track goes.

## Settings {settings}
{options.settings} holds your audio device, plugin list, sample folders, the look of the app and how it behaves, in groups down the left. What you set there is yours, the same in every song; a song's own settings are in each panel's Properties.

- Looking for something? Just type: the search looks in every group, and knows other words for things ("ghost", "zoom", "pickup").
- To carry on where you were each time, set "When the app opens" to the last song, under Opening and saving.
- "Fewer effects" at the bottom right means this computer couldn't keep up, or is saving its battery, so the app draws less: first the background stands still, then glass loses its blur, then shadows and glow go. Your theme isn't changed, and the effects come back when there's room. Click it to see why, or to have them all anyway. Settings, Appearance, Effects chooses for good.
- If the app closes just after you pick a theme, it opens in Graphite next time, with a button at the bottom right to try that theme again.
- A setting you've changed has a coloured bar at its left, and Reset puts it back. "Changed", beside the search, lists only those, with "Reset all". Your audio device, plugins, sample folders, theme, shortcuts and workspaces stay when you reset.

## Look: themes and colours {look}
{view.look} opens the Look panel beside your song, so you see what you change. It always looks plain itself, so you can find your way back from anything. The same page is in Settings, under Appearance; "Open beside the song" there brings it out here.

- Themes has a picture of each theme: click one to wear it. Dark, Light and System at the top choose the mode; a theme made for the other mode is turned over.
- Adjust has ten controls for everything at once: colours, corners, depth, glass, movement, text and spacing. Some themes add sliders of their own underneath, like Heat in Lava. Click the name of Corners, Depth or Font to open what's behind it, such as a font for titles only.
- Everything reaches every part of the app. Press "Pick a part" and click a mixer strip, a clip or a button: you see its few main settings, with the finer ones behind a button. Right-click anything and choose Style for the same. Esc stops picking. The wider kinds it belongs to stand beside its name: change Cards and the strips follow. "Only in Mixer" keeps a change to that panel.
- Looking for one setting? Type in the box at the top of Everything. It knows other words for things, such as "radius" or "transparent".
- Font opens a list of every font you have, each name drawn in itself. The ones under "With the app" look the same on every computer. Click to try one; click outside to close. "Load a font file..." adds one of your own.
- A dot beside a name means you've changed it, and the arrow at its right puts the theme's own back. Double-click a number to type one.
- Your changes stay with each theme, also after you close the app, until you press "Drop changes". "Save as..." makes a theme of your own from what you see, and "Save" puts later changes into it.
- "Undo" steps back through the look, one step for a whole drag. {edit.undo} does the same while you're in this panel, and never touches your song there. (In Settings, use the button: there {edit.undo} is the song's.)
- "Code" beside the tabs shows the same look as text. Each control writes a line there, and a line you type moves the control. A line that doesn't work turns red and is skipped; the reason is underneath, and a click on it takes you there. Rest the mouse on a word to read what it does. The second tab is the theme itself: yours can be changed there, the app's own can be read. Every word there is, is listed under "Writing a look" at the end of this guide.
- The bottom of the panel says how hard the look is to draw, and whether any text is hard to read.
- "Install a theme..." opens a theme someone gave you: a pack (.lookpack, with its fonts and corner marks) or a single .look file. You can also drop it on the window. You first see who made it, what's in it, how hard it is to draw and anything that won't work here. "Try it" wears it for now, and "Cancel" brings back what you had. A theme only changes how the app looks: it can't run anything.
- A theme from a pack stays as its maker left it. Your changes lie over it as with any theme, and "Save as..." makes one of your own from it. "Delete" takes the whole pack.
- "Share..." writes a theme of yours as one file, with the fonts and corner marks it uses. It tells you if a font may not be passed on.
- Themes are files, in a folder of their own: {look.folder} opens it. Put one there and it appears in the list. Themes you made before this version open as they were.

## Routing {routing}
{view.routing} shows tracks down the side and destinations across the top. Click a cell to change where a track goes.

# Make your first song

## 1. A new song
1. Choose {file.new}, then {file.save} and give it a name.
2. Set the tempo at the top to 90.
3. You'll need a few short sounds: a kick, a snare and a hat, or any audio files you like. On a Mac, the folder /System/Library/Sounds has some to practise with (press Command+Shift+G in the folder picker and type that path).
4. Open Sounds ({view.sounds}) and use "+ Add folder..." to add the folder with your sounds.

## 2. Make a beat
1. In the Arrangement, choose "+ Track", then "Beat track".
2. In the Beat panel, drag a sound from Sounds onto each of three rows.
3. Press {transport.play}. The pattern loops while the Beat panel shows.
4. Click boxes: kick on 1 and 9, snare on 5 and 13, hat on every other box.
5. Try a little Groove for swing.

## 3. Play a part
1. Close the Beat panel (the x on its header), so Play stops looping the pattern.
2. Choose "+ Track", then "MIDI track", then "Keys" or "Synth" (or any instrument plugin you have).
3. Turn a few of its knobs in the Devices panel. On Keys, Type changes the instrument.
4. No MIDI keyboard? Turn on {options.computerKeyboard} in the Options menu: the A to ; keys play notes, and Z and X change octave. While it is on, no letter, number or sign works as a shortcut (Space, Delete and the arrows still do), so turn it off when you have finished playing.
5. Click the small button beside the metronome and choose a count-in, then click Record and play. Press {transport.play} to stop.
6. Double-click the new clip. In the Notes panel, select all the notes and use {edit.quantize} if the timing wobbles. Add or fix notes by hand.

## 4. Record a sound (optional)
1. Choose "+ Track", then "Audio track". Pick your microphone from its input list and click the dot to arm it.
2. To sing or play in another key than the song's, right-click the track and choose {track.transposeInput}, then turn Pitch. You hear it moved; the recording stays as you played it.
3. Wear headphones, press {transport.record}, and sing, clap or play.
4. Press {transport.play} to stop. Your take appears as a clip.

## 5. Arrange it
1. In the Arrangement, drag the right edge of the beat clip to repeat it for more bars.
2. Select your other clips and use {edit.duplicate} to copy them along the song. Leave some parts out at the start so the song builds.
3. Right-click the bar numbers and choose Add section here to mark Intro, Verse and Chorus. Drag a section to reorder the song, or hold Alt to copy it. Ctrl- or Shift-click selects several, to move, copy or delete together; Shift+, and Shift+. step between sections. "Moving a section moves its music" (right-click a section) switches that off, to move only the label. Click a tempo or metre tag to select it: Delete removes it, F2 edits it. Settings sets a new section's length, and can number new sections and ask their names. A selected section or marker shows its name, colour and place in Properties (P).

## 6. Add effects
1. Click a track, then the Devices tab at the bottom.
2. Choose "+ Device", then a group.
3. Try EQ (under Tone) to take out low rumble, Compressor (under Dynamics) to even out loud and quiet, and Reverb (under Space and time) to put it in a room.

## 7. Mix it
1. Open the Mixing tab at the top.
2. Start with the drums, then bring each other track in until it sits well. Pan some parts left and right.
3. To stop the loudest moments clipping, click Main in the Mixer, click the folded Devices strip at the bottom to open it, then choose "+ Device", "Dynamics", "Limiter".

## 8. Automate a change
1. Go back to the Arrange tab at the top.
2. Click the line with points beside a track's name to show its Volume lane.
3. Double-click on the line to add points, then drag them to make a fade in or out.

## 9. Export
1. Choose {file.export}, pick "Mix" and "Whole song", and click Export. Leave the sample rate as it is unless someone asks for 44.1, 48 or 96 kHz.
2. "Stems" writes a file per track and bus instead, each bus with the effects your sends feed it.
3. The finished WAV file is in the exports folder inside your song's folder.
