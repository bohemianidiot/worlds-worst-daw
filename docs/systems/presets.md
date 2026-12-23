# Presets and drum kits (roadmap 11.1, kits of 11.4)

Status: **DRAFT by Claude**, 2026-12-23, overnight run. The sounds, their names and their levels are taste items nobody has listened to yet.

## Purpose
Turning thirty knobs is a slow way to hear what a synth can do. Presets give every device good starting points, let the user keep their own, and make a beat track playable without hunting for samples.

## Pillars served
4 (open formats: a preset is a small text file), 7 (a new user hears something good straight away), 9 (the user's own beside ours), 10 (a preset opens on the other person's machine).

## Prior art
From general knowledge, not a web search in this session.
- **Live:** presets are files in the browser, dragged onto a track or a device; a chain saves as one preset; "hot swap" replaces the sound under the same notes. *Borrowed:* all three (a kit changes the sounds under the steps).
- **FL Studio:** every plugin's window has a preset menu, and presets drag from the browser. *Borrowed:* the menu on each card.
- **Logic, Bitwig:** presets stay one list per device whether ours or theirs, with the user's kept apart on disk. *Borrowed.*
- **Not borrowed:** databases of tagged presets. Files and search do the job at this size.

## Behaviour
- **On a card:** the Presets button beside the device's name lists Stock and Mine, ticks the last one used, and has *Save as preset…*. The button then shows that preset's name; it stays while knobs are turned (DRAFT).
- **In the browser:** two places are always first and can't be removed: *Stock sounds* (Presets by device, Drum kits with their sounds) and *My presets*. Presets are listed by name and found by search. Double-click or Enter puts one on the selected track, or a new track if it doesn't fit there.
- **Drag a preset** to: a device of its kind (turns that device, keeping its automation and learned controls); the Devices panel, or a track it fits (an instrument replaces the instrument, effects are added); below the tracks (a new track, if it has an instrument or is a kit). The lane it would land on is outlined.
- **Save devices as preset…** (`track.savePreset`; a track's right-click, the Track menu, the command palette): all of a track's devices in *Chains*, or a beat track's rows and effects in *Drum kits*.
- **Drum kits:** Deep, Punch and Dusty, ten sounds each, made by our own code when the app first runs a version (`DrumSounds`), so there is nothing to license and no audio in the repository. Rows follow the General MIDI drum map. A stock kit keeps each row's own level, pan and tuning; a kit you saved brings them. On a track that exists, only the sounds change; a new track gets the kit's effects too.
- A saved name never replaces a file: the second one is "Name (2)".

**The file** (`.wwdpreset`, JSON): `{ "format": 1, "devices": [ { "type", "name", "values": { control: value }, "row", "sample", "sampleName", "partial" } ] }`. A control it leaves out goes to its default (or stays as it is, if the entry is `partial`), so old presets survive new controls. A Sampler's sound is copied to `Samples` beside the preset, and into the song when used. A plugin's entry holds its own saved `state`.

Kept in `Library` in the app's settings folder. The stock ones are listed in `resources/presets/stock.json` and written out when `stockVersion` changes.

## Connections
Named actions: `track.savePreset`; picking a preset is a value from a list. Styles: existing buttons, menus and the drop outline. Undo: one step. **Except** a plugin's own state, as with any change made in a plugin's window. Saving: the last preset's name is on the device, in the song. Parameters: `setValue` (Devices.h) sets one inside the caller's undo step. Drops: `SoundDropTarget::takesFile` says which files a place takes. Browser: `isBrowserFile`. Guide: Devices, Browser. Mac: no OS code.

## Not covered
Hearing a preset before loading it. Next and previous on a card. Deleting or renaming in the app (*Show in Explorer* does it). Several presets dropped at once. Tags and favourites (10). Presets for EQ-like panels in the mixer.

## Tests
`tests/PresetsTest.cpp`: every stock preset's controls exist and are in range; every instrument preset is heard and doesn't clip; save, change, put back, undo; the wrong device is refused; chains; kits keep a row's level; drums at their level and the same every time; the built-in places.
**Playtest:** play through the Synth and Keys presets; swap kits under a beat; save one of your own and drag it back.
