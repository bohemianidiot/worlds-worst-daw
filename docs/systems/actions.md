# Named actions and the command palette (roadmap 9.0c)

Status: **Draft by Claude**, 2026-12-11, written and built in one session (CLAUDE.md "Session start"). Taste items are marked DRAFT and listed at the end.

## Purpose
Every command in the app (Play, Delete, Duplicate, Loop clips, New chance roll, Show the Beat view…) is one **named action**: a stable id, a name you can read, a category and an optional default shortcut. A menu item, a keyboard shortcut, a right-click item, a transport button and the **command palette** all run an action the same way, and later a shortcut editor (10.3), a MIDI-mapped button (10.3) and an add-on script (roadmap 20.4) will too.

Who needs it: Stephen, to find and run any command by typing its name, without knowing where its menu is or what its shortcut is; and every later system, because automation (9.1), the MIDI editor's tool bar and saved rules (9.4), the shortcut editor and add-ons build on actions. Without it, commands are wired one by one (a switch in `Main.cpp`, each view's own menu code), Delete / Copy / Paste pick their panel by checking the focused panel's name, and every new feature needs its own hooks for shortcuts, menus and scripts.

## Pillars served
- **9, customisable:** every command can be found by name, and has one id that a shortcut, a MIDI button or a script can point at.
- **2 (workflow speed) in spirit:** keyboard-first; nothing needs the mouse.
- Underpins **4 and 5**: 9.4's beat and MIDI tools are actions.

## Prior art
Research 2026-12-11 (a handful of searches; behaviour only).

- **VS Code's Command Palette (Ctrl+Shift+P)**, the best-known one, and the model for most others (Godot, which Stephen uses, has the same thing on the same key). Every command has an id (`editor.action.formatDocument`), a title and a category shown as a prefix (`File: Save`). The palette fuzzy-matches the title, shows each command's keybinding at the right, and lists **recently used first**. Commands that don't apply right now are **hidden** by "when" clauses rather than greyed. Praised: you never need to remember where a command lives, and it teaches shortcuts by showing them. Complaints: hidden commands confuse people ("why isn't it in the list?"), and ranking sometimes puts a word-middle match above a start match.
- **Bitwig Studio's Commander** (Ctrl+Enter, per third-party shortcut lists; the user guide doesn't name it): type a command's name and run it; described as the fastest way to run any command when you forget its shortcut. Bitwig's shortcuts are editable in Settings ▸ Shortcuts and assignable to MIDI controllers, the same action list behind all three.
- **Reaper's Action List** is the deepest: thousands of actions, each with an id, searchable by name, each bindable to keys or MIDI, and **custom actions** that chain several into one macro. Actions are split into **sections** by where the keyboard focus is: *Main* (the arrange view and app-wide), *MIDI Editor*, *MIDI Event List*, *MIDI Inline Editor*, *Media Explorer*. A key runs the action bound in the focused section's list, and some actions (Undo) exist in several sections. This is our model for **focus-scoped handlers**: one action, a handler per place.
- **Pro Tools** (Stephen's DAW): **Commands Keyboard Focus** (the a–z button, Ctrl+Alt+1) makes single letters run edit commands in the Edit window; there are three focus zones (Edit window, Clip List, Groups List), each with its own single-key set. The most common complaint is that keys "stop working" when focus is off, so **the focus must always be visible**, as our focus line is (docking.md).
- **Ableton Live** (his partner's DAW): Delete, Copy, Duplicate act on whatever has focus (the Arrangement, the clip's notes in Detail view, a device); Tab switches views and moves focus. Live 12 added a Navigate menu with focus shortcuts; I found no command palette in Live 12's manual or release notes, so the brief's "Live 12's Command Palette" isn't something we can study (noted, not borrowed). Live's **Drum Rack**: Delete on a selected pad removes the pad's chain.
- **Logic's Key Commands window**: every command searchable with its key; commands are grouped by area (Global, Piano Roll, Tracks), again the Reaper idea. **FL Studio** has no palette and no general key editor, a common complaint from people coming from other DAWs.

**What makes it work, at its most basic:** a single list of commands with stable ids; a name search that ranks start-of-word matches first; the shortcut shown beside each result; recently used first; a rule for which place handles a command when several could.

**Borrowed:** stable ids with a category prefix (VS Code); the palette's fuzzy search, shortcut beside each, recently used first (VS Code, Bitwig); focus-scoped handlers (Reaper's sections, Live's Delete); a visible focus (Pro Tools' lesson). **Not borrowed:** Reaper's custom actions (macros) — later, with add-ons; hiding commands that don't apply (VS Code) — we grey them instead, so Stephen learns they exist (DRAFT); single-key focus modes (Pro Tools' a–z) — our shortcuts are always on.

## Behaviour

### Actions
- An action has an **id** (`category.name`, stable forever, e.g. `edit.delete`, `transport.goToStart`: what a saved shortcut, a MIDI mapping or a script will name), a **name** (`Delete`), a **category** (`Edit`), a one-line description, and **default shortcuts** (DRAFT, as before this step). The list lives in one place (`src/ui/Actions.cpp`).
- **What a panel does, from anywhere:** the app forwards an action to the panel that has it (`ActionScope::forward`: the Session grid's, the Devices panel's), so its check and tick are the panel's own, and no check means it can always run.
- **Who runs it:** the **focused panel's handler, else the app's** (Reaper's sections). The focused panel is the one last clicked, shown by its focus line (docking.md "Focus"); at start the Arrangement has focus, and opening a clip (double-click, Enter, a new clip, Edit in piano roll) focuses the Notes panel or Beat view that shows it, so the next Delete acts there. With no handler in either, the action is **disabled**: greyed in menus and the palette, and its shortcut does nothing.
- A handler says what the action does, whether it can run now, and, for a toggle, whether it's on (a tick in menus). It may give a name for now (a workspace tab's name).
- **Picking one value from a list is not an action** (the grid size, a scale, the quantize amount, a track colour, an input, which instrument a new MIDI track gets): those are settings choices, which would be actions with arguments (out of scope; 11.2 may add them). Their menus stay as they are.

### Where the Edit actions go (focus)
| Action (DRAFT keys) | Arrangement | Notes panel | Beat view | Mixer, Devices, others |
| --- | --- | --- | --- | --- |
| Delete (Del, Backspace) | whichever was picked last (editing.md): a take, automation points, a stretch of time, clips, a section or mark, or tracks | the selected notes | **clears the selected row's steps** in the clip being edited (docking.md promised "deletes steps"; Live's Delete on a pad) | Devices: the picked device, rack or modulation source. Session: the scene, cells or tracks picked last. Mixer: the picked tracks. Others: disabled |
| Select all (Ctrl+A) | every point of the lane last clicked, else every clip | every note | disabled | disabled |
| Cut / Copy / Paste (Ctrl+X/C/V) | points (paste at the playhead, in the lane last clicked), else clips (paste at the playhead, on the selected track) | notes | disabled | disabled |
| Duplicate (Ctrl+D) | clips | notes | disabled | disabled |
| Quantize (Q) | the selected MIDI clips (app) | the selected notes, or all | the selected MIDI clips (app) | the selected MIDI clips (app) |
| Repeat clips (Ctrl+Shift+L) | the selected clips (app) | the clip being edited | the selected clips (app) | the selected clips (app) |
Split, Edit clip, Export MIDI file, New chance roll, Loop playback (Ctrl+L), Arm track and Delete track act on the selection (`Selection`), whichever panel has focus. Rename track belongs to the Arrangement (it opens the header's name field).

### The list (ids; names as the menus show them)
- **File:** `file.new` New, `file.open` Open…, `file.save` Save, `file.saveAs` Save As…, `file.export` Export…, `file.importAudio` Import audio file… (Ctrl+I, DRAFT), `file.importMidi` Import MIDI file…, `file.exportMidi` Export MIDI file…
- **Edit:** `edit.undo`, `edit.redo`, `edit.delete`, `edit.selectAll`, `edit.cut`, `edit.copy`, `edit.paste`, `edit.duplicate`, `edit.rename` Rename (F2), `edit.split`, `edit.quantize`
- **Clip:** `clip.edit` Edit clip (Enter), `clip.loop` Repeat clips (*Loop clips* until 9.18), `clip.loopPlayback` Loop playback (*Loop it* from 9.18 to 2026-12-29), `clip.newChanceRoll` New chance roll, `clip.sliceHits` / `clip.sliceMarkers` / `clip.sliceBeats` / `clip.sliceEighths` / `clip.sliceSixteenths` Slice an audio clip to a beat track
- **Devices** (2026-12-23): `device.add`, `device.next`, `device.previous` (which picks the outlined one, as a click on its card does), `device.toggle`, `device.remove`, `device.moveEarlier`, `device.moveLater`, `device.rack`, `device.takeOut`, `device.knobs`, `device.nextPreset`, `device.previousPreset`, `rack.fold`, `rack.unpack`, `rack.savePreset`, `modulation.next`, `modulation.previous`, `modulation.remove`. The panel handles them (`DevicePanel::everywhere`) and the app hands them on, so they work from any panel, on what's outlined there. No keys by default (DRAFT).
- **Track:** `track.newAudio` New audio track, `track.newMidi` New MIDI track (empty), `track.newBeat` New beat track, `track.newBus` New bus, `track.arm` Arm track (adds to the armed set, as right-click ▸ Arm did), `track.rename` Rename track, `track.delete` Delete track, `track.showAutomation` Show automation (the selected track's lanes, a toggle; automation.md, 9.1), `automation.learn` Automate a control (a toggle: the next control moved opens its lane; in the palette and a lane's parameter list; automation.md)
- **Notes:** `notes.quantizeInput` Quantize while recording, `notes.ghosts` Show other clips' notes (the app runs both wherever focus is; the first is the song's, the second yours, 9.12), `notes.settings` Notes settings... (opens the Settings tab of Properties), `notes.humanizeNow` Humanize now (9.16)
- **Beat:** `beat.editInPianoRoll`, `beat.renameRow`, `beat.replaceSample` Replace sample…, `beat.rowNote` Row note…, `beat.showNotes` Show notes, `beat.moveRowUp`, `beat.moveRowDown`, `beat.removeRow` (all on the selected row; the Beat view's handlers), `beat.removeVariation`
- **Transport:** `transport.play` Play / Stop (Space), `transport.goToStart` Go to start (Home; a Mac shows *home (Fn+Left)*, as `keyText` does for the four keys a MacBook hasn't got: Home, End, Page Up, Page Down; no other default uses one, and Delete is the Mac's own Delete key as well as Fn+Delete), `transport.record` Record (R), `transport.loop` Loop (L), `transport.metronome` Metronome, `transport.stopReturns` Stop returns to where Play began, `transport.stopStays` Stop stays where stopped, `transport.stopToStart` Stop returns to the start
- **Tempo (timeline.md, 9.3):** `tempo.addChange` Add tempo change, `tempo.addSignatureChange` Add time-signature change (at the playhead, then its field or list)
- **Markers (timeline.md, 9.3):** `marker.add` Add marker (M), `marker.goTo1` … `marker.goTo9` Go to marker N (1–9), `marker.previous` Previous marker (`,`), `marker.next` Next marker (`.`), `timeline.rename` Rename marker or section
- **Sections (timeline.md, 9.3):** `section.add` Add section, `section.loop` Loop this section; `edit.duplicate` and `edit.delete` act on a selected section (Delete keeps the music)
- **View:** `notes.focusProperties` Go to Properties (gives the keys to the Properties of the panel you're in, whichever it is; the id is from when only Notes had them), `view.arrangement`, `view.mixer`, `view.beat`, `view.notes`, `view.devices`, `view.transport` (show or hide each panel), `view.look`, `view.sounds` (Ctrl+B), `view.findSound` (Ctrl+F), `view.routing`, `view.maximise` (Tab), `view.popOut` (Ctrl+Shift+W), `view.closePanel`, `view.bringOnScreen`, `view.frameTime`, `view.rulerSections` / `view.rulerMarkers` / `view.rulerTempo` Show sections / markers / tempo (the ruler's rows; View ▸ Ruler), `view.palette` Command palette (**Ctrl+Shift+P**, DRAFT)
- **Look (graphics.md):** `look.next`, `look.previous` Next / Previous theme, `look.undo` Undo a change to the look, `look.drop` Drop changes to the look, `look.saveAs` Save the look as a theme...
- **Workspaces:** `workspace.1` … `workspace.9` (Ctrl+1–9, named after the tab), `workspace.new`, `workspace.reset`, `workspace.savePreset`, `workspace.close`
- **Options:** `options.settings` Settings… (Ctrl+,), `options.keys` Keyboard shortcuts and MIDI buttons..., `options.computerKeyboard` Computer keyboard as MIDI keyboard (no key; computer-keyboard.md)

### Menus, right-click items and buttons
- The menu bar lists actions (name, shortcut, tick, greyed when disabled), as before.
- **Right-click menus are built from actions** where the item acts on what the click selected: a clip (the right-click selects it first: Split, Loop playback, Repeat clips, Export MIDI file…, New chance roll), a track header (Arm track, Rename track, Delete track), the Notes panel (Cut, Copy, Paste, Duplicate, Delete, Quantize, Mute, Glue, *Adjust*, Loop playback, Align, Notes settings...; its settings are in Properties, 9.12), a Beat row's name (the Beat actions). Each shows its shortcut.
- **+ Track:** New audio track, New beat track, New bus are actions; *MIDI track ▸* lists Empty (`track.newMidi`) and then each instrument (a value).
- **Transport buttons** run `transport.play`, `transport.record`, `transport.loop`, `transport.metronome`.
- **Right-click on Play/Stop** (roadmap 9.0c): *Stop returns to where Play began*, *Stop stays where stopped* (ticked as the setting is; the same setting as Settings ▸ Playback's *Stop*), and *Go to start*.
- Items that act on a thing under the mouse that has no selection stay plain menu items until arguments exist (10.3): the panel header menu (Pop out, Dock back, Collapse, Maximise, Close for *that* panel), a send's *Remove send*, a strip's *Colour*, empty lane space's *New clip* (at the mouse), and the Style items.

### Command palette
- **Ctrl+Shift+P** (DRAFT; VS Code's and Godot's key; Cmd+Shift+P on macOS), or *View ▸ Command palette*: a box drops from the top-centre of the window, drawn like a drop-down menu (the `menu` element, so the menu style reaches it), with a search field and a list.
- Empty, it lists **recently run actions first** (the last 8, DRAFT, kept across restarts), then every action under its category's heading. Typing filters by name and category, ranked: name starts with the text, then a word in the name starts with it, then the text appears in the name, then its letters appear in order (fuzzy); ties go to the recently used, then alphabetical. Each row shows `Category: Name` and the shortcut at the right.
- **Disabled actions show greyed** below the ones that can run (DRAFT; VS Code hides them) and can't be run.
- Up/Down move, Enter or a click runs the highlighted action **on the panel that had focus when the palette opened**, and closes the palette; Esc or a click anywhere outside closes it, and so does opening another song.

### The shortcut editor (10.3)
*Prior art: VS Code's keyboard shortcuts page (one searchable list, click a row, press the key, a conflict is named); Logic's Key Commands window (search by name, or by pressing the key; learns a controller button in the same window); Reaper's action list (key or MIDI in one place); Bitwig's (shortcuts and controller buttons side by side). FL Studio has none, a common complaint. The common trouble is a key taken silently from another command, so ours always says whose it was.*
- **Settings ▸ Keys and MIDI** (Options ▸ *Keyboard shortcuts and MIDI buttons...*, `options.keys`): every action by category, with its keys and its MIDI button in two columns. The search field finds by name, category or key (`ctrl+d`).
- **Click a key cell, then press the key.** Until then no MIDI button runs its action. It replaces the action's keys; right-click adds another, takes one off or puts the default back. Esc, a click elsewhere or closing Settings leaves it (so Esc can't be a shortcut). **A key runs one action:** given to a second, it leaves the first, and the line above the list says so ("Ctrl+D now runs Split. It was Duplicate's, which has no key now.").
- **Reset keys** puts every default back, after asking.
- Saved with the app's settings, by action id and only what was changed, so a later version's new defaults reach every action you hadn't changed; a new default never takes a key you gave to something else.
- Menus, tooltips, the palette and the Guide show the keys as they are now.

### MIDI buttons and knobs (10.3)
*Prior art: Ableton Live's MIDI Map mode and Bitwig's (click a control, move a knob; one map a song); Live's Takeover Mode (None, Pick-up, Value scaling), Logic's Smart Controls (eight knobs that follow the selected track), Reaper's global MIDI-bound actions. Live users' standing complaint is redoing the map in every set, which is Stephen's too: this map is the app's.*
- **A button or key for an action:** click its MIDI cell and press it. It runs the action as a shortcut would (the focused panel's), as it's pressed, not let go; not under an open dialog or menu. A name being typed is kept first, and the palette closes. A key learnt this way still plays its note. A button set to *toggle* in the keyboard's own settings works every second press: set it to *momentary*.
- **Knobs and faders** (their own group at the end of the list) move a **place**, not a thing, so they mean the same in every song: the main volume; the selected track's volume, pan, macros 1-8 and first device's knobs 1-8 (on a beat track the selected row's); tracks 1-8's volumes. (DRAFT list, sized for a KeyLab.)
- **Knobs wait until they pass the value** (on; DRAFT): a knob takes hold only where the control stands, so nothing jumps on selecting another track. Off, it goes straight there.
- One button or knob does one thing in this map; taking it for another says whose it was. A song's own MIDI learn (devices.md) is separate and both work at once.
- `src/engine/MidiMap.{h,cpp}` listens to every MIDI input that's on, by Tracktion's own listener; messages are queued and acted on by the message thread. Endless (relative) encoders aren't supported yet: set them to absolute.

### Menus from the keyboard (10.3)
- **Alt+F, E, V, O, H** open the File, Edit, View, Options and Help menus, then the arrow keys and Enter; actions like any other (`menu.file`...), so the keys can change.
- **F2 renames what's selected** (`edit.rename`): clips (all the selected ones), a marker or section, a cell or scene, a beat row, a rack, chain or modulation source, a take, else the selected track, from any panel. Where it can't be typed in place (out of view, another panel) a small dialog asks.

### Customisation (pillar 9, DRAFT)
- Shortcuts are the user's (`src/ui/Shortcuts`), given to JUCE's key mappings; per-workspace shortcuts: no (DRAFT: one set; Reaper's sections already make keys mean different things per panel).
- Rename or hide an action from the palette: not now (DRAFT: no one has asked; the id stays stable, so it can come later without breaking anything).

## Not covered
- Add-on scripting (roadmap 20.4), macros, the 9.4 tool bar.
- Actions with arguments (values, the thing under the mouse): the items listed above stay menu items.
- Panel-specific handlers in the Mixer: later.

## Tests
- **Registry:** every action listed once, ids unique and `category.name`-shaped, every name and category non-empty, every default shortcut used by one action only.
- **Dispatch:** an action runs the focused scope's handler when it has one, else the app's; with neither it's disabled and running it does nothing; disabled handlers don't run; ticks come from the handler.
- **Shortcuts (10.3):** given, taken from another action, taken off, reset, kept in text; every default survives the trip; Esc refused.
- **MIDI map (10.3):** a press runs once, the learning press doesn't, a release never; one source does one thing; the text round trip; a knob waits, passes, holds, and waits again on another track; every target resolves.
- **Palette ranking:** a start-of-name match beats a word-start match beats a substring beats a fuzzy match; recently used break ties; text that matches nothing returns nothing.
- Existing tests stay green (`.\build.ps1 -Test`); the source rules test checks no `getFocused() ==` is left in `src/`.
- **Playtest (Stephen):** open the palette (Ctrl+Shift+P), find and run five commands; Delete in the Arrangement (clips), the Notes panel (notes) and the Beat view (the selected row's steps); double-click a clip, then Delete (it deletes notes in the Notes panel, which now has focus: right?); right-click Play/Stop and switch where Stop leaves the playhead.

## Taste items (DRAFT)
1. The palette's shortcut, **Ctrl+Shift+P** (VS Code, Godot) — alternatives: Ctrl+K, Bitwig's Ctrl+Enter.
2. Its look: a drop-down menu with a search field, top-centre.
3. Which actions it lists: all, disabled ones greyed at the bottom (not hidden).
4. Delete in the Beat view clears the selected row's steps in the edited clip (not *Remove row*).

## Build history
- **9.0c** Named actions, focus-scoped handlers, the palette, Stop's right-click menu.
