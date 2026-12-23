# Parts of another song (roadmap 11.7)

Status: **DRAFT by Claude**, built 2026-12-23 in the overnight run. Taste choices are marked DRAFT.

## Purpose
Open another of your songs inside the browser and drag its tracks, clips, devices or sounds into the one you're in.

## Pillars served
3 (your old work is a drag away), 8 (songs stay plain folders; nothing is linked, everything is copied), 9 (your own songs are a library). Strains none.

## Prior art
Looked up 2026-12-23 (search summaries, not the full pages).
- **Ableton Live:** the browser unfolds a set to its tracks, which drag into this one; a whole set drags in beside the last track ([help: Merging Live Sets](https://help.ableton.com/hc/en-us/articles/360001830524)). Old forum posts say return tracks and MIDI mappings don't come across. Stephen asked for this one.
- **Logic:** import from another project, picking tracks and what comes with each (effects, routing, content) ([guide](https://support.apple.com/guide/logicpro/import-data-and-settings-from-other-projects-lgcpce085447/10.7/mac)).
- **Cubase Pro:** *Import ▸ Tracks from Project*, a dialog that ticks tracks ([help](https://steinberg.help/cubase_pro_artist/v10/en/cubase_nuendo/topics/track_handling/track_handling_importing_tracks_from_projects_t.html)).
- **Borrowed:** Live's set as a folder. **Better here:** buses come too, and a whole song keeps its sends and sidechains. **Not borrowed:** the dialogs.

## Behaviour
- **Songs** is a place in the browser: the folder new songs are kept in. A song in any other place opens the same way. A song's own folder is listed as the song.
- **Open a song** with its arrow. It lists its tracks, then *Sounds* (its recordings and samples) and whatever else is in its folder. It shows the song as last saved, and reads it again each time it's opened. The song you're in is there too, as last saved.
- **Open a track** to see *All devices* (if it has two or more), each device, then its clips. A dimmer word at the right says what each thing is.
- **Drag:**
  - a **clip** onto a track that takes its kind, snapped as any drop; below them all, onto a new track with the devices it had, without its old automation;
  - a **track** anywhere in the arrangement: it lands at the end. A group brings what's in it;
  - a **song**: every track;
  - a **device** or *All devices* wherever a preset goes; a drum track's is a kit;
  - a **sound** wherever a sound goes.
- **Double-click or Enter** on a clip or device adds it: a clip at the playhead, on the selected track if it fits there. Right-click: *Add to this song*; on a song, *Add all its tracks to this song*, *Open this song*, *Show in Explorer*.
- **Click** an audio clip to hear its file.
- **What comes with a track:** devices with their settings, racks, modulation, automation, clips, takes, name, colour, level, pan and mute. Clips and automation stay on their bars at this song's tempo; audio keeps its speed. Files are copied into this song.
- **What doesn't:** its input and arming, solo, MIDI Learn, and anything it pointed at that isn't brought too: a send to a bus, its group, a sidechain. A frozen track comes unfrozen.
- One undo step per drop. The other song is never changed. A part that's gone since the list was read, or a file that's missing, is said in the status bar; the rest still comes, and what played that file shows it as missing.

## Under the hood
`src/engine/SongParts.{h,cpp}`. The file is read on the browser's thread, then opened as an Edit for examining (`openForCopying`: brought up to date as opening does, plugins not loaded, never played or saved). What mustn't come is taken off that copy; the track's state is then copied, moved to this song's tempo, its files imported, and its items renumbered. Tracktion's own renumbering isn't used: it doesn't know our references. A device becomes a preset in a temporary folder, so everything that takes presets takes it.

## Connections
browser.md (places, search, drops), presets.md (devices), tracks.md (groups), mixer.md (routes), modulation.md and racks.md (kept with the track), bounce.md (unfreezing).

## Not covered
Songs from other programs. Several parts in one drag. Dropping a track between others. The song's markers, tempo or Main devices. Sending something the other way. Previewing a MIDI clip. **Unchecked:** whether *All devices* keeps modulation on a plugin's knobs (plugins aren't loaded in the copy that's read).

## Tests
`tests/SongPartsTest.cpp`: the listing; a track alone at another tempo with its rack, macro, automation and nothing left pointing out; a group and a whole song with their routes, sends and sidechain on the new tracks, unique ids, saved and reopened; clips onto a track and alone; devices, chains and kits as presets; the other file untouched. `tests/BrowserTest.cpp`: a song's folder listed as the song.
