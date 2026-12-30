#include "Actions.h"
#include "DragFeel.h"

namespace wwd
{
namespace
{
juce::KeyPress key (int code, int mods = 0) { return juce::KeyPress (code, juce::ModifierKeys (mods), 0); }
constexpr int ctrl = juce::ModifierKeys::commandModifier;   // Ctrl on Windows, Cmd on macOS
constexpr int shift = juce::ModifierKeys::shiftModifier;
constexpr int alt = juce::ModifierKeys::altModifier;

std::vector<ActionInfo> makeList()
{
    // Every shortcut is DRAFT (actions.md). Ids are stable: never rename one.
    std::vector<ActionInfo> list {
        { "file.new", "New", "File", "Starts a new song", { key ('n', ctrl) } },
        { "file.open", "Open...", "File", "Opens a song", { key ('o', ctrl) } },
        { "file.openRecent", "Open recent", "File", "Lists the songs you opened or saved last", {} },
        { "file.save", "Save", "File", "Saves the song", { key ('s', ctrl) } },
        { "file.saveAs", "Save As...", "File", "Saves under a new name, and carries on in that one", { key ('s', ctrl | shift) } },
        { "file.export", "Export...", "File", "Writes the song or the loop to WAV: a mix or stems", { key ('e', ctrl | shift) } },
        { "file.importAudio", "Import audio file...", "File", "Adds sounds as clips at the playhead: on the selected audio track, or a new one", { key ('i', ctrl) } },
        { "file.importMidi", "Import MIDI file...", "File", "Adds a MIDI file's parts as clips at the playhead", {} },
        { "file.exportMidi", "Export MIDI file...", "File", "Writes the selected MIDI clip to a MIDI file", {} },

        { "edit.undo", "Undo", "Edit", "Undoes the last edit", { key ('z', ctrl) } },
        { "edit.redo", "Redo", "Edit", "Redoes the last undone edit", { key ('z', ctrl | shift), key ('y', ctrl) } },
        { "edit.delete", "Delete", "Edit", "Deletes what's selected in the focused panel",
          { key (juce::KeyPress::deleteKey), key (juce::KeyPress::backspaceKey) } },
        { "edit.selectAll", "Select all", "Edit", "Selects everything in the focused panel", { key ('a', ctrl) } },
        { "edit.cut", "Cut", "Edit", "Copies what's selected and removes it", { key ('x', ctrl) } },
        { "edit.copy", "Copy", "Edit", "Copies what's selected", { key ('c', ctrl) } },
        { "edit.paste", "Paste", "Edit", "Pastes where you last clicked in the arrangement, else at the playhead; a device, on the selected track", { key ('v', ctrl) } },
        { "edit.duplicate", "Duplicate", "Edit", "Copies what's selected to right after it", { key ('d', ctrl) } },
        { "edit.rename", "Rename", "Edit", "Edits the name of what's selected: a clip, track, marker, section, cell, scene, beat row, rack, source or take", { key (juce::KeyPress::F2Key) } },
        { "time.insert", "Insert time", "Edit", "Puts empty time as long as the selected stretch in at its start: everything after moves later, on every track", {} },
        { "time.delete", "Delete time", "Edit", "Takes the selected stretch out of the whole song: everything after closes up, on every track", {} },
        { "edit.split", "Split", "Edit", "Splits the selected clips (or the selected track's) at the playhead, or a selected stretch of time at both its ends", { key ('e', ctrl) } },
        { "edit.quantize", "Quantize", "Edit", "Moves note starts to the grid, as the Quantize adjustment in Properties is set: the selected notes, or the selected MIDI clips' notes", { key ('q') } },

        { "clip.edit", "Edit clip", "Clip", "Opens the selected clip in the Notes panel (a beat clip in the Beat view, an audio clip in the Audio panel)",
          { key (juce::KeyPress::returnKey) } },
        { "clip.loop", "Repeat clips", "Clip", "Turns Repeat on or off for the selected clips: on, a clip plays its content again and again to its end", { key ('l', ctrl | shift) } },
        { "clip.loopPlayback", "Loop playback", "Clip", "Play goes round what's selected: the time, the clips or the notes. Again turns the loop off", { key ('l', ctrl) } },
        { "clip.followTempo", "Follow tempo", "Clip", "The selected audio clips keep to the song's tempo at their own pitch, or play at their own speed", {} },
        { "clip.halfTempo", "Half its tempo", "Clip", "The sound was made at half the tempo it's set to: it plays twice as fast", {} },
        { "clip.doubleTempo", "Double its tempo", "Clip", "The sound was made at double the tempo it's set to: it plays half as fast", {} },
        { "clip.tapTempo", "Tap its tempo", "Clip", "Tap along with the sound as it plays: from the fourth tap, its tempo is what you tap", {} },
        { "clip.reverse", "Reverse", "Clip", "Plays the selected audio clips backwards, or forwards again; their place, length and warp markers stay with the sound", {} },
        { "clip.transposeUp", "Up a semitone", "Clip", "Raises the selected audio clips' pitch by a semitone; their length stays", {} },
        { "clip.transposeDown", "Down a semitone", "Clip", "Lowers the selected audio clips' pitch by a semitone; their length stays", {} },
        { "clip.octaveUp", "Up an octave", "Clip", "Raises the selected audio clips' pitch by an octave; their length stays", {} },
        { "clip.octaveDown", "Down an octave", "Clip", "Lowers the selected audio clips' pitch by an octave; their length stays", {} },
        { "clip.percussive", "Percussive sound", "Clip", "Stretches the selected audio clips in short steps, which keeps the snap of drums; off, in longer ones, smoother on notes and voices", {} },
        { "clip.clearMarkers", "Clear warp markers", "Clip", "Takes every warp marker off the selected audio clips", {} },
        { "clip.sliceHits", "Slice at its hits", "Clip", "Cuts the selected audio clip at each hit into the rows of a new beat track", {} },
        { "clip.sliceMarkers", "Slice at its warp markers", "Clip", "Cuts the selected audio clip at each warp marker into the rows of a new beat track", {} },
        { "clip.sliceBeats", "Slice every beat", "Clip", "Cuts the selected audio clip every beat into the rows of a new beat track", {} },
        { "clip.sliceEighths", "Slice every 1/8", "Clip", "Cuts the selected audio clip every 1/8 into the rows of a new beat track", {} },
        { "clip.sliceSixteenths", "Slice every 1/16", "Clip", "Cuts the selected audio clip every 1/16 into the rows of a new beat track", {} },
        { "clip.newChanceRoll", "New chance roll", "Clip", "Rolls the dice again for the selected clips' notes under 100% chance", {} },

        { "track.newAudio", "New audio track", "Track", "Adds an audio track", {} },
        { "track.newMidi", "New MIDI track", "Track", "Adds a MIDI track with no instrument", {} },
        { "track.newBeat", "New beat track", "Track", "Adds a beat track and shows it in the Beat view", {} },
        { "track.newBus", "New bus", "Track", "Adds a bus", {} },
        { "track.arm", "Arm track", "Track", "Arms the selected track for recording, keeping the others armed", {} },
        { "track.rename", "Rename track", "Track", "Edits the selected track's name", {} },
        { "track.savePreset", "Save devices as preset...", "Track", "Saves all the selected track's devices, or a beat track's kit, as one preset", {} },
        { "track.rack", "Put effects in a rack", "Track", "Holds all the selected track's effects together in one rack, with macros of its own", {} },
        { "track.duplicate", "Duplicate track", "Track", "Copies the selected tracks to below them, with their devices, automation, sends and clips", {} },
        { "track.duplicateEmpty", "Duplicate track without clips", "Track", "Copies the selected tracks to below them, with their devices, sends and mixer settings only", {} },
        { "track.delete", "Delete track", "Track", "Deletes the selected track", {} },
        { "track.group", "Group tracks", "Track", "Puts the selected tracks in a group: one fader, devices and folding for all of them", { key ('g', ctrl) } },
        { "track.ungroup", "Ungroup", "Track", "Takes the group apart; its tracks stay", { key ('g', ctrl | shift) } },
        { "track.fold", "Fold group", "Track", "Hides or shows the tracks in the selected group", {} },
        { "track.moveUp", "Move track up", "Track", "Moves the selected tracks above the one before them", {} },
        { "track.moveDown", "Move track down", "Track", "Moves the selected tracks below the one after them", {} },
        { "track.transposeInput", "Transpose what I play", "Track", "Puts a Pitch device first on the selected audio track, so you hear yourself in another key while you record. The recording stays as you played it", {} },
        { "track.soloSafe", "Solo-safe", "Track", "Soloing other tracks never silences this one (a reverb, a click)", {} },
        { "track.freeze", "Freeze", "Track", "Turns the selected tracks' clips and devices into plain audio, to save the computer work; again brings them back", {} },
        { "track.bounce", "Bounce to a new track", "Track", "Writes the selected tracks, or the selected stretch of time, through their devices to audio on a new track", {} },
        { "track.showTakes", "Show takes", "Track", "Shows or hides what has been recorded over the selected track", {} },
        { "take.next", "Next take", "Track", "The selected track plays all of its next take", {} },
        { "take.previous", "Previous take", "Track", "The selected track plays all of the take before", {} },
        { "take.use", "Use all of take", "Track", "The track plays all of the selected take", {} },
        { "take.delete", "Delete take", "Track", "Deletes the selected take; what the track plays from it stays", {} },
        { "take.deleteAll", "Delete all takes", "Track", "Deletes every take of the selected track; what it plays stays", {} },
        { "track.showAutomation", "Show automation", "Track", "Shows or hides the selected track's automation lanes", {} },
        { "automation.read", "Automation: Read", "Automation", "The selected track plays its automation and records none", {} },
        { "automation.touch", "Automation: Touch", "Automation", "While the song plays, writes a control's moves from grabbing it to letting go", {} },
        { "automation.latch", "Automation: Latch", "Automation", "While the song plays, writes a control's moves from the first one until you stop", {} },
        { "automation.write", "Automation: Write", "Automation", "Writes every control of the selected track from Play until you stop", {} },
        { "device.add", "Add device...", "Devices", "Lists the devices and plugins the selected track can have", {} },
        { "device.next", "Next device or rack", "Devices", "Picks the device or rack after the outlined one on the selected track", {} },
        { "device.previous", "Previous device or rack", "Devices", "Picks the device or rack before the outlined one on the selected track", {} },
        { "device.toggle", "Switch device or rack on or off", "Devices", "Switches the outlined device, or all of the outlined rack's", {} },
        { "device.remove", "Remove device or rack", "Devices", "Takes the outlined device, or the outlined rack with its devices, off its track", {} },
        { "device.moveEarlier", "Move device or rack earlier", "Devices", "Moves the outlined device or rack before the one in front of it", {} },
        { "device.moveLater", "Move device or rack later", "Devices", "Moves the outlined device or rack after the one behind it", {} },
        { "device.rack", "Put in a rack", "Devices", "Holds the outlined device or rack in a new rack, with macros of its own", {} },
        { "device.takeOut", "Take out of its rack", "Devices", "Puts the outlined device beside the rack it's in", {} },
        { "device.knobs", "Go to its knobs", "Devices", "Gives the keys to the outlined device's, rack's or source's knobs: Left and Right move between them, Up and Down turn one, typing sets its value, Esc goes back", {} },
        { "rack.fold", "Fold rack", "Devices", "Folds the outlined rack to its macros, or opens it", {} },
        { "rack.unpack", "Unpack rack", "Devices", "Takes the outlined rack apart; its devices stay", {} },
        { "rack.addChain", "Add a chain", "Devices", "Puts another chain beside what's in the outlined rack: each hears what comes in, and they're added up", {} },
        { "rack.soloChain", "Solo chain", "Devices", "Of its rack's chains, only the outlined one and others soloed are heard", {} },
        { "rack.savePreset", "Save rack as preset...", "Devices", "Saves the outlined rack, with its macros and sources, as a preset", {} },
        { "device.nextPreset", "Next preset", "Devices", "Puts the next of its presets on the outlined device", {} },
        { "device.previousPreset", "Previous preset", "Devices", "Puts the preset before on the outlined device", {} },
        { "modulation.macro", "New macro", "Modulation", "Adds a knob to the selected track that moves several others", {} },
        { "modulation.lfo", "New LFO", "Modulation", "Adds a wave to the selected track that moves its controls", {} },
        { "modulation.steps", "New Steps", "Modulation", "Adds a pattern of levels to the selected track", {} },
        { "modulation.random", "New Random", "Modulation", "Adds random levels to the selected track", {} },
        { "modulation.follower", "New Follower", "Modulation", "Adds a source to the selected track that follows how loud it is", {} },
        { "modulation.keys", "New Keys", "Modulation", "Adds a source to the selected track that follows the notes it plays", {} },
        { "modulation.next", "Next source", "Modulation", "Picks the selected track's next modulation source and shows its card", {} },
        { "modulation.previous", "Previous source", "Modulation", "Picks the modulation source before and shows its card", {} },
        { "modulation.map", juce::String::fromUTF8 ("Map to\xe2\x80\xa6"), "Modulation", "Then click what the outlined modulation source should move: everything it can move lights up. Shift-click for several, Esc cancels", {} },
        { "modulation.wholeSong", "Reach the whole song", "Modulation", "Moves the outlined source to Main with all it moves, so it can move things on any track; again brings it back to the selected track, if that's all it moves", {} },
        { "modulation.remove", "Remove source", "Modulation", "Removes the outlined source and lets go of everything it moves", {} },
        { "automation.learn", "Automate a control", "Automation", "Switch on, then move any control (a knob, a fader, or one in a plugin's own window): its automation lane opens", {} },

        // The tools (tools.md): one action a tool, run in the window you're in, so a letter means one thing everywhere. Tap the key to
        // switch, hold it to borrow the tool until you let go. The ids of those the Notes panel had first still say so.
        { "notes.pointerTool", "Pointer tool", "Tools", "Selects, moves and trims", { key ('v') } },
        { "tool.slip", "Slip tool", "Tools", "Drag inside a clip to move what it plays; its edges stay", { key ('y') } },
        { "tool.stretch", "Stretch tool", "Tools", "Drag a clip's edge to play it slower or faster at the same pitch; notes spread out", { key ('s') } },
        { "tool.range", "Range tool", "Tools", "Drag anywhere, over clips too, to select a stretch of time on the tracks you cross", { key ('a') } },
        { "notes.drawTool", "Draw tool", "Tools", "Draws notes, empty clips, and values in lanes", { key ('d') } },
        { "notes.splitTool", "Split tool", "Tools", "A line shows where a click cuts a clip or a note in two", { key ('c') } },
        { "tool.mute", "Mute tool", "Tools", "Click or drag across clips to silence them, or to bring them back", { key ('t') } },
        { "notes.eraseTool", "Erase tool", "Tools", "Click or drag across clips or notes to delete them", { key ('e') } },
        { "tool.marker", "Marker tool", "Tools", "Pins a moment of a sound with a warp marker, to pull it onto the beat", { key ('w') } },
        { "notes.lineTool", "Pitch line tool", "Tools", "Bends a note's pitch along a line", { key ('b') } },

        { "notes.quantizeInput", "Quantize while recording", "Notes", "Recorded notes land on the grid", {} },
        { "notes.alignToNotes", "Align selection to the notes' edges", "Notes", "The selection's box hugs the notes' own edges; off, it goes out to the grid (Duplicate follows it)", {} },
        { "notes.ghosts", "Show other clips' notes", "Notes", "Shows other clips' notes faintly in the Notes panel", {} },
        { "notes.glide", "Glide into the next note", "Notes", "Slides the end of each note up or down to the pitch of the one after it", {} },
        { "notes.clearLines", "Clear pitch lines", "Notes", "The notes play straight again, without their pitch lines", {} },
        { "notes.penFree", "Pen: Free", "Notes", "The Draw tool draws lanes freehand, following the mouse", {} },
        { "notes.penLine", "Pen: Line", "Notes", "The Draw tool draws a straight line in lanes, from where you press to where you let go", {} },
        { "notes.penSine", "Pen: Sine", "Notes", "The Draw tool draws a wave in lanes, easing between the two ends' values every step", {} },
        { "notes.penTriangle", "Pen: Triangle", "Notes", "The Draw tool draws ramps up and down in lanes, one per step", {} },
        { "notes.penSquare", "Pen: Square", "Notes", "The Draw tool draws a value that jumps between the two ends' every step", {} },
        { "notes.penRandom", "Pen: Random", "Notes", "The Draw tool draws a random value every step", {} },
        { "notes.nextPen", "Next pen shape", "Notes", "Switches the Draw tool to its next shape for lanes", { key ('p', shift) } },
        { "notes.flattenAdjustments", "Make every adjustment permanent", "Notes", "The clip's notes stay as they are, and the adjustments on them go", {} },
        { "notes.humanizeNow", "Humanize now", "Notes", "Loosens the notes a little at random, each up to 10 ms early or late and 8 softer or louder, the way the Humanize adjustment is set", {} },
        { "notes.glue", "Glue", "Notes", "Joins the selected notes that touch on the same pitch into one, or a track's selected clips into one clip", { key ('j', ctrl) } },
        { "notes.selectSamePitch", "Select the same pitch", "Notes", "Also selects every note on the pitches of the selected notes", {} },
        { "notes.invertSelection", "Invert selection", "Notes", "Selects the notes that aren't selected, and lets go of those that are", {} },
        // Adjustment tabs (properties-portal.md): each opens its tab in Properties; no default keys (Stephen, 2026-12-17).
        { "notes.adjustGroove", "Groove...", "Notes", "Opens the Groove adjustment in Properties: the clip's swing or feel, and how much of it plays", {} },
        { "notes.adjustQuantize", "Quantize...", "Notes", "Opens the Quantize adjustment in Properties: the notes' starts and ends go toward a grid, with swing, a catch range and more", {} },
        { "notes.adjustHumanize", "Humanize...", "Notes", "Opens the Humanize adjustment in Properties: loosens the notes' timing, velocity and length by random amounts", {} },
        { "notes.adjustVelocity", "Velocity...", "Notes", "Opens the Velocity adjustment in Properties: adds to the notes' velocities, evens them out, ramps them or accents the beat", {} },
        { "notes.adjustLength", "Length...", "Notes", "Opens the Length adjustment in Properties: legato with a gap or overlap, scaled or set lengths, limits, overlaps removed", {} },
        { "notes.adjustTranspose", "Transpose...", "Notes", "Opens the Transpose adjustment in Properties: moves the notes by semitones, octaves or a scale's notes, or fits them to a scale", {} },
        { "notes.adjustReverse", "Reverse...", "Notes", "Opens the Reverse adjustment in Properties: plays the notes backwards, whole or bar by bar, or runs only the melody backwards", {} },
        { "notes.adjustMirror", "Mirror...", "Notes", "Opens the Mirror adjustment in Properties: turns the melody upside down around a note", {} },
        { "notes.fixedLength", "Fixed length", "Notes", "Every note becomes one grid step long", {} },
        { "notes.removeOverlaps", "Remove overlaps", "Notes", "Cuts a note where the next one of the same pitch starts", {} },
        { "notes.quantizeEnds", "Quantize ends", "Notes", "Moves the notes' ends to the grid", {} },
        { "notes.cropToClip", "Crop to clip", "Notes", "Deletes the notes outside what the clip plays and cuts those across its edges", {} },
        { "notes.earlyNotes", "Play notes started before the clip", "Notes", "A note that starts before the clip's start but runs into it plays from the start; off, only notes starting inside play", {} },
        { "notes.mute", "Mute", "Notes", "Silences the selected notes or clips, or lets them play again; they stay where they are, drawn hollow or faint", { key ('0') } },
        { "notes.shapeGroove", "Shape groove...", "Notes", "Draw how late and how loud each step of the clip's groove plays, or set its swing", {} },
        { "notes.extractGroove", "Groove from this clip", "Notes", "Measures the clip's timing and velocity as a groove other clips can use", {} },
        { "notes.commitGroove", "Commit groove", "Notes", "Writes what the clip's groove plays into its notes and turns the groove off", {} },
        { "notes.settings", "Panel settings...", "Notes", "Shows the Settings tab of Properties: this clip's, this song's, and how the panel looks", {} },
        { "notes.resetInnerLayout", "Reset the inner layout", "Notes", "Puts the Notes panel's tool row, lanes and Properties back where they start", {} },
        { "notes.focusProperties", "Go to Properties", "View", "Gives the keys to the Properties beside the panel you're in: Up, Down and Tab move between rows, Left and Right change a value, Enter types or opens it, Esc goes back", {} },
        { "view.properties", "Show properties", "View", "Shows or hides the Properties beside the panel you're in: what is selected or the tool in use, and the panel's settings", { key ('p') } },

        { "beat.editInPianoRoll", "Edit in piano roll", "Beat", "Shows the beat clip in the Notes panel", {} },
        { "beat.renameRow", "Rename row", "Beat", "Edits the selected row's name", {} },
        { "beat.replaceSample", "Replace sample...", "Beat", "Picks a new sample for the selected row", {} },
        { "beat.rowNote", "Row note...", "Beat", "Sets the note the selected row answers", {} },
        { "beat.showNotes", "Show notes", "Beat", "Shows each row's note beside its name", {} },
        { "beat.firstRowAtTop", "First row at the top", "Beat", "Lists the lowest note first, as a channel rack does; off, the highest first, as the piano roll does", {} },
        { "beat.nextVariation", "Next variation", "Beat", "Plays the edited beat clip's next variation", {} },
        { "beat.removeVariation", "Remove variation", "Beat", "Takes the variation you're on out of the edited beat clip; the one before it shows", {} },
        { "beat.rowChannel", "Its own channel", "Beat", "Gives the selected row a channel in the mixer, with its own effects and fader, or puts it back in the beat track", {} },
        { "beat.showRowChannel", "Show its channel", "Beat", "Selects the selected row's channel, so the Devices panel shows its effects", {} },
        { "beat.fill2", "Fill every 2 steps", "Beat", "Turns on the selected row's first step and every 2nd after it, and its other steps off", {} },
        { "beat.fill4", "Fill every 4 steps", "Beat", "Turns on the selected row's first step and every 4th after it, and its other steps off", {} },
        { "beat.fill8", "Fill every 8 steps", "Beat", "Turns on the selected row's first step and every 8th after it, and its other steps off", {} },
        { "beat.moveRowUp", "Move row up", "Beat", "Moves the selected row up one place", {} },
        { "beat.moveRowDown", "Move row down", "Beat", "Moves the selected row down one place", {} },
        { "beat.removeRow", "Remove row", "Beat", "Removes the selected row and its notes", {} },

        { "transport.play", "Play / Stop", "Transport", "Starts or stops the transport", { key (juce::KeyPress::spaceKey) } },
        { "transport.goToStart", "Go to start", "Transport", "Moves the playhead to the start of the song", { key (juce::KeyPress::homeKey) } },
        { "transport.record", "Record", "Transport", "Records onto armed tracks", { key ('r') } },
        { "transport.loop", "Loop", "Transport", "Turns the loop on or off", { key ('l') } },
        { "transport.punch", "Punch", "Transport", "Records only inside the loop range, from wherever you press Record", {} },
        { "transport.recordAdds", "Overdub", "Transport", "Recorded notes go into the clip that's there, and play from the next time round", {} },
        { "transport.capture", "Capture what I just played", "Transport", "Makes a clip of the notes you just played on the armed track, though you weren't recording", {} },
        { "transport.tapTempo", "Tap tempo", "Transport", "Tap in time: from the fourth tap the tempo at the playhead follows", {} },
        { "transport.metronome", "Metronome", "Transport", "Turns the click on or off", {} },
        { "transport.stopReturns", "Stop returns to where Play began", "Transport", "Stop puts the playhead back where playback started", {} },
        { "transport.stopStays", "Stop stays where stopped", "Transport", "Stop leaves the playhead where it is; Stop again goes to the start", {} },
        { "transport.stopToStart", "Stop returns to the start", "Transport", "Stop puts the playhead at the start of the song", {} },

        { "session.launchCell", "Launch cell", "Session", "Starts the selected cell at the next launch point; in a group's column, its tracks' cells in that scene", {} },
        { "session.recordCell", "Record into cell", "Session", "Records what you play into the selected empty cell of an armed track, from the next launch point; again, and it plays round", {} },
        { "session.trigger", "Launch mode: Trigger", "Session", "A press starts the selected cells", {} },
        { "session.gate", "Launch mode: Gate", "Session", "The selected cells play while their button is held", {} },
        { "session.toggle", "Launch mode: Toggle", "Session", "A press starts the selected cells, the next stops them", {} },
        { "session.legato", "Legato", "Session", "The selected cells go on from where the track's playing cell had got to, instead of from their start", {} },
        { "session.launchAtGrid", "Launch at: As the grid's", "Session", "The selected cells wait for what the whole grid waits for", {} },
        { "session.launchAtNone", "Launch at: None", "Session", "The selected cells start at once", {} },
        { "session.launchAt16th", "Launch at: 1/16", "Session", "The selected cells start on the next 1/16", {} },
        { "session.launchAt8th", "Launch at: 1/8", "Session", "The selected cells start on the next 1/8", {} },
        { "session.launchAtQuarter", "Launch at: 1/4", "Session", "The selected cells start on the next 1/4", {} },
        { "session.launchAtHalf", "Launch at: 1/2", "Session", "The selected cells start on the next 1/2", {} },
        { "session.launchAtBar", "Launch at: 1 bar", "Session", "The selected cells start on the next bar", {} },
        { "session.launchAt2Bars", "Launch at: 2 bars", "Session", "The selected cells start on the next 2 bars", {} },
        { "session.launchAt4Bars", "Launch at: 4 bars", "Session", "The selected cells start on the next 4 bars", {} },
        { "session.launchAt8Bars", "Launch at: 8 bars", "Session", "The selected cells start on the next 8 bars", {} },
        { "session.launchScene", "Launch scene", "Session", "Starts the selected scene's cells; tracks with nothing there stop", {} },
        { "session.stopTrack", "Stop track", "Session", "Stops the selected track's cells at the next launch point", {} },
        { "session.stopAll", "Stop all cells", "Session", "Stops every cell at the next launch point", {} },
        { "session.trackToArrangement", "Back to arrangement: this track", "Session", "The selected track plays its arrangement again instead of its cells", {} },
        { "session.backToArrangement", "Back to arrangement", "Session", "Every track plays its arrangement again instead of its cells", {} },
        { "session.recordJam", "Rec jam", "Session", "Writes what you launch into the arrangement, from Play until you stop", {} },
        { "session.addScene", "Add scene", "Session", "An empty scene under the selected one", {} },
        { "session.renameScene", "Rename scene", "Session", "Edits the selected scene's name", {} },
        { "session.duplicateScene", "Duplicate scene", "Session", "Copies the selected scene and its clips to right under it", {} },
        { "session.deleteScene", "Delete scene", "Session", "Removes the selected scene and its clips", {} },

        { "tempo.addChange", "Add tempo change", "Tempo", "A tempo change at the playhead's beat: type its tempo", {} },
        { "tempo.addSignatureChange", "Add time-signature change", "Tempo", "A time-signature change at the playhead's bar", {} },

        { "marker.add", "Add marker", "Markers", "A numbered marker at the playhead", { key ('m') } },
        { "marker.previous", "Previous marker", "Markers", "Moves the playhead to the marker before it", { key (',') } },
        { "marker.next", "Next marker", "Markers", "Moves the playhead to the marker after it", { key ('.') } },
        { "timeline.rename", "Rename marker or section", "Markers", "Edits the selected marker's or section's name", {} },
        { "section.add", "Add section", "Sections", "An 8-bar song section from the playhead's bar", {} },
        { "section.loop", "Loop this section", "Sections", "Loops the selected sections (or the one at the playhead) and turns Loop on", {} },
        { "section.previous", "Previous section", "Sections", "Moves the playhead to the section before it", { key (',', shift) } },
        { "section.next", "Next section", "Sections", "Moves the playhead to the section after it", { key ('.', shift) } },
        { "view.markerLines", "Show marker guide lines", "View", "A line down the tracks at every marker", {} },
        { "section.movesMusic", "Moving a section moves its music", "Sections", "On: dragging or duplicating a section takes its music. Off: only the label moves", {} },

        { "view.arrangement", "Arrangement", "View", "Shows or hides the Arrangement panel", {} },
        { "view.session", "Session", "View", "Shows or hides the Session panel: a grid of clips to launch in time", {} },
        { "view.mixer", "Mixer", "View", "Shows or hides the Mixer panel", {} },
        { "view.beat", "Beat", "View", "Shows or hides the Beat panel", {} },
        { "view.notes", "Notes", "View", "Shows or hides the Notes panel", {} },
        { "view.audio", "Audio", "View", "Shows or hides the Audio panel: a sound up close, its tempo and pitch", {} },
        { "view.devices", "Devices", "View", "Shows or hides the Devices panel", {} },
        { "view.transport", "Transport", "View", "Shows or hides the Transport panel", {} },
        { "view.sounds", "Sounds", "View", "Shows or hides the sample browser", { key ('b', ctrl) } },
        { "view.findSound", "Find a sound", "View", "Searches your sample folders", { key ('f', ctrl) } },
        { "view.look", "Look", "View", "Shows or hides the Look panel: themes, and the look of everything", {} },
        { "look.next", "Next theme", "Look", "Wears the next theme in the list", {} },
        { "look.previous", "Previous theme", "Look", "Wears the theme before this one in the list", {} },
        { "look.undo", "Undo a change to the look", "Look", "Steps back through your changes to the look, never the song's", {} },
        { "look.drop", "Drop changes to the look", "Look", "Back to the theme as it was", {} },
        { "look.pick", "Pick a part to style", "Look", "Then click anything in the app: the Look panel shows what it's made of", {} },
        { "look.code", "The look as code", "Look", "Your changes and the theme as text, beside the controls", {} },
        { "look.install", "Install a theme...", "Look", "A theme pack or a theme file someone gave you: see what's in it, and try it first", {} },
        { "look.share", "Share this theme...", "Look", "Your theme with its fonts and corner marks, as one file", {} },
        { "look.folder", "Open the themes folder", "Look", "Theme files put there show up in the Look panel", {} },
        { "look.saveAs", "Save the look as a theme...", "Look", "A theme of your own, from this one and your changes", {} },
        { "view.editor", "Show editor", "View", "Folds the editor area (Devices, Notes and Audio) to its tabs, and back", { key (juce::KeyPress::tabKey, shift) } },
        { "view.pinDevices", "Stay on this track", "View", "The Devices panel keeps showing this track, whatever you pick next", {} },
        { "view.routing", "Routing...", "View", "Opens the routing matrix", {} },
        { "view.maximise", "Maximise panel", "View", "The focused panel fills the window; again to put it back", { key (juce::KeyPress::tabKey) } },
        { "view.popOut", "Pop out to window", "View", "Moves the focused panel into a window of its own", { key ('w', ctrl | shift) } },
        { "view.closePanel", "Close panel", "View", "Closes the focused panel (the View menu opens it again)", {} },
        { "view.bringOnScreen", "Bring all panels on screen", "View", "Moves every floating panel and panel window back where it can be seen", {} },
        { "view.rulerSections", "Show sections", "View", "Shows or hides the ruler's Sections row", {} },
        { "view.rulerMarkers", "Show markers", "View", "Shows or hides the ruler's Markers row", {} },
        { "view.rulerTempo", "Show tempo", "View", "Shows or hides the ruler's Tempo row: tempo and time-signature changes", {} },
        { "view.pinMain", "Keep Main at the bottom", "View", "Main's row in the arrangement stays in sight while the tracks scroll", {} },
        { "view.frameTime", "Show frame time", "View", "Shows how long the window takes to paint", {} },
        { "view.palette", "Command palette", "View", "Finds and runs any action by name", { key ('p', ctrl | shift) } },
    };
    for (int i = 1; i <= 9; ++i)
        list.push_back ({ "workspace." + juce::String (i), "Workspace " + juce::String (i), "Workspaces",
                          "Switches to workspace tab " + juce::String (i), { key ('0' + i, ctrl) } });
    for (int i = 1; i <= 9; ++i)
        list.push_back ({ "marker.goTo" + juce::String (i), "Go to marker " + juce::String (i), "Markers",
                          "Moves the playhead to marker " + juce::String (i), { key ('0' + i) } });
    for (int i = 1; i <= 8; ++i)
        list.push_back ({ "session.launchScene" + juce::String (i), "Launch scene " + juce::String (i), "Session",
                          "Starts scene " + juce::String (i) + "'s cells; tracks with nothing there stop", {} });
    list.insert (list.end(), {
        { "workspace.new", "New workspace from preset...", "Workspaces", "Opens a preset as a new workspace tab", {} },
        { "workspace.reset", "Reset workspace to its preset", "Workspaces", "Puts the current workspace back as its preset has it", {} },
        { "workspace.saveOver", "Save over your preset", "Workspaces", "Your preset this tab was made from takes its layout", {} },
        { "workspace.savePreset", "Save workspace as preset...", "Workspaces", "Saves the current workspace's layout as a preset", {} },
        { "workspace.close", "Close workspace", "Workspaces", "Closes the current workspace tab", {} },
        { "options.computerKeyboard", "Computer keyboard as MIDI keyboard", "Options", "Plays notes from the letter keys (A to ; with the row above as black keys; Z and X move the octave, C and V the velocity) into the Computer keyboard input, for a machine with no MIDI keyboard", {} },
        { "menu.file", "Open the File menu", "Menus", "Opens the File menu, to walk with the arrow keys", { key ('f', alt) } },
        { "menu.edit", "Open the Edit menu", "Menus", "Opens the Edit menu, to walk with the arrow keys", { key ('e', alt) } },
        { "menu.view", "Open the View menu", "Menus", "Opens the View menu, to walk with the arrow keys", { key ('v', alt) } },
        { "menu.options", "Open the Options menu", "Menus", "Opens the Options menu, to walk with the arrow keys", { key ('o', alt) } },
        { "menu.help", "Open the Help menu", "Menus", "Opens the Help menu, to walk with the arrow keys", { key ('h', alt) } },
        { "options.keys", "Keyboard shortcuts and MIDI buttons...", "Options", "Opens the list of every action, to change its keys or give it a button on your MIDI keyboard", {} },
        { "options.settings", "Settings...", "Options", "Opens Settings, floating over the app", { key (',', ctrl) } },
        { "help.guide", "Guide", "Help", "Shows or hides the guide: what each panel does, and how to make a first song", {} },
    });
    return list;
}
} // namespace

const std::vector<ActionInfo>& allActions()
{
    static const auto list = makeList();
    return list;
}

const ActionInfo* findAction (const juce::String& id)
{
    for (const auto& a : allActions())
        if (a.id == id)
            return &a;
    return nullptr;
}

ActionHandler& ActionScope::handle (const juce::String& id, std::function<void()> run, std::function<bool()> enabled,
                                    std::function<bool()> ticked)
{
    jassert (findAction (id) != nullptr);   // every handled action is in the list
    return handlers[id] = { std::move (run), std::move (enabled), std::move (ticked), nullptr };
}

const ActionHandler* ActionScope::handlerFor (const juce::String& id) const
{
    const auto it = handlers.find (id);
    return it != handlers.end() ? &it->second : nullptr;
}

void ActionScope::forward (const juce::String& id, std::function<const ActionScope*()> to, std::function<void()> first)
{
    const auto there = [id, to = std::move (to)]
    {
        const auto* scope = to();
        return scope != nullptr ? scope->handlerFor (id) : nullptr;
    };
    handle (id, [there, first = std::move (first)] { if (first != nullptr) first(); there()->run(); },
            [there] { const auto* h = there(); return h != nullptr && (h->enabled == nullptr || h->enabled()); },
            [there] { const auto* h = there(); return h != nullptr && h->ticked != nullptr && h->ticked(); });
}

const ActionHandler* Actions::handlerFor (const juce::String& id, ActionScope* in) const
{
    if (in != nullptr)
        if (const auto* h = in->handlerFor (id))
            return h;
    return app.handlerFor (id);
}

bool Actions::isEnabled (const juce::String& id, ActionScope* in) const
{
    const auto* h = handlerFor (id, in);
    return h != nullptr && (h->enabled == nullptr || h->enabled());
}

bool Actions::isTicked (const juce::String& id, ActionScope* in) const
{
    const auto* h = handlerFor (id, in);
    return h != nullptr && h->ticked != nullptr && h->ticked();
}

juce::String Actions::nameOf (const juce::String& id, ActionScope* in) const
{
    if (const auto* h = handlerFor (id, in); h != nullptr && h->name != nullptr)
        return h->name();
    const auto* info = findAction (id);
    return info != nullptr ? info->name : id;
}

bool Actions::run (const juce::String& id, ActionScope* in)
{
    if (! isEnabled (id, in))
        return false;
    const auto run = handlerFor (id, in)->run;   // a copy: running may replace the scope (File > Open)
    recent.removeString (id);
    recent.insert (0, id);
    recent.removeRange (recentCount, recent.size());
    run();
    if (onRun != nullptr)
        onRun();
    return true;
}

void Actions::addTo (juce::PopupMenu& menu, const juce::String& id, ActionScope* in, const juce::String& label, std::unique_ptr<juce::Drawable> icon)
{
    juce::PopupMenu::Item item (label.isNotEmpty() ? label : nameOf (id, in));
    item.setEnabled (isEnabled (id, in)).setTicked (isTicked (id, in));
    if (shortcutOf != nullptr)
        item.shortcutKeyDescription = shortcutOf (id);
    if (icon != nullptr)
        item.setImage (std::move (icon));
    item.setAction ([this, id, in] { run (id, in); });
    menu.addItem (std::move (item));
}

std::vector<const ActionInfo*> searchActions (const juce::String& text, const juce::StringArray& recent)
{
    const auto query = text.trim().toLowerCase();
    // 0: the name starts with it; 1: a word of the name does; 2: "category name" holds it; 3: holds its letters in order.
    const auto tierOf = [&query] (const ActionInfo& a) -> int
    {
        if (query.isEmpty())
            return 0;
        const auto name = a.name.toLowerCase();
        if (name.startsWith (query))
            return 0;
        for (const auto& word : juce::StringArray::fromTokens (name, " /()", ""))
            if (word.startsWith (query))
                return 1;
        const auto full = a.category.toLowerCase() + " " + name;
        if (full.contains (query))
            return 2;
        int at = 0;
        for (auto c : query)
            if (c != ' ' && (at = full.indexOfChar (at, c) + 1) == 0)
                return -1;
        return 3;
    };
    struct Hit { const ActionInfo* action; int tier, recency; };
    std::vector<Hit> hits;
    for (const auto& a : allActions())
        if (const auto tier = tierOf (a); tier >= 0)
        {
            const auto r = recent.indexOf (a.id);
            hits.push_back ({ &a, tier, r < 0 ? recent.size() : r });
        }
    // Empty text keeps the list's own order after the recently used (by category, as the menus have them).
    std::stable_sort (hits.begin(), hits.end(), [&query] (const Hit& x, const Hit& y)
    {
        if (x.tier != y.tier)
            return x.tier < y.tier;
        if (x.recency != y.recency)
            return x.recency < y.recency;
        return query.isNotEmpty() && x.action->name.compareIgnoreCase (y.action->name) < 0;
    });
    std::vector<const ActionInfo*> found;
    for (const auto& h : hits)
        found.push_back (h.action);
    return found;
}
} // namespace wwd
