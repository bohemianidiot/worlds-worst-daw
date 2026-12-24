# Organising tracks (roadmap 12.3)

Status: **DRAFT by Claude**, built 2026-12-23 in the overnight run.

## Purpose
A real song has twenty tracks. You need to put the drums together, turn them all down at once, fold them away, and move things into an order that makes sense.

## Pillars served
6 (groups, buses and mixing several tracks at once), 9, 10. Strains 6: no VCAs (decisions.md 2026-12-23).

## Prior art
From general knowledge of these programs, not looked up tonight.
- **Ableton Live:** Ctrl+G groups the selected tracks into one that is also a bus: fader, devices, fold, nesting; the group's tracks play into it unless sent elsewhere. **Borrowed whole.**
- **Logic:** folder stacks (volume only) and summing stacks (a bus). We make only the summing kind.
- **Pro Tools:** solo-safe (Ctrl-click Solo) for returns; edit and mix groups whose faders move together; VCAs. **Borrowed:** solo-safe; faders that move together, for whatever is selected.
- **Reaper:** drag a track on to another to put it inside. **Borrowed** for groups.

## Behaviour
- **Selecting several:** Ctrl-click (Cmd) a header or strip adds or takes away, Shift-click takes everything up to it. Mute, Solo, Colour, Delete (the key too, here, in the mixer and in the Session grid), Group, dragging, row height and the mixer's fader then act on all of them. Faders keep their differences (each moves by the same dB). The Devices and Properties panels show the last one clicked.
- **Group** (Ctrl+G): a new bus named *Group N* where the first track was, in its colour, with the tracks under it, set in, playing into it. A track already playing into another bus keeps doing so. Groups go in groups. **Ungroup** (Ctrl+Shift+G) or deleting the group keeps its tracks; they stay in the group it was in, if any, and play into whatever it did.
- **- / +** on the group's header (*Fold group*) hides its tracks in the arrangement and the mixer. They still play.
- **Dragging a header** moves the selected tracks; a line shows where they land and how far in. Over a group's lower part: into it. A track moved in or out plays into its new group, or Main, unless it was going somewhere else. *Move track up / down* do the same without the mouse.
- **Automation lanes** move by their header too, within their track.
- **Row height:** drag the bottom edge of a track's header, or of an automation lane's (all of that track's lanes, takes too). A track too low for its buttons shows its name.
- **Solo-safe:** soloing others never silences it; its S is lit in the accent colour without the button being on. For a reverb return, whose sends come from the soloed track. (Answers "solo a bus fed only by sends gives silence": the Pro Tools rule stays.)
- **Colour:** right-click a header, a strip's name or a clip. A group's colour goes to everything in it (DRAFT: the same colour, not a tint). A clip can go back to *As its track*. **Where a colour comes from, nearest first** (2026-12-23): the clip's own; its track's, if someone picked it; otherwise the theme's way of colouring (the track's place in the palette, or by kind in Graphite: audio teal, MIDI amber). Until then a picked colour was stored but never drawn in Graphite, which is why colours "did nothing". *As the theme colours it* gives a picked one back.
- Everything is an undo step except fold, row height and solo-safe, which are saved with the song like Mute and Solo.

## Connections
- **Actions:** `track.group`, `track.ungroup`, `track.fold`, `track.moveUp`, `track.moveDown`, `track.soloSafe`; `track.delete` takes all selected. **Selection** holds the selected tracks for every view (`getTracks`, `tracksFor`). **Mixer:** groups are buses, so solo, sends, sidechains and stems need nothing new. **Look:** uses the header and strip styles that exist; no new element.
- **Design:** `src/engine/Tracks` (groups as a property on each track, not Tracktion's folder tracks, which would nest the song's track list and break everything that walks it), `src/ui/TrackMenus.h` (what header and strip share). Outputs keep the bus's id beside Tracktion's track number, which goes stale when tracks move (`routeTo`, `restoreOutputs`).

## Not covered
- VCAs: selected faders moving together, and a group's fader, do most of it. Dragging strips in the mixer. Any colour from the picker (the theme's colours only). Arming several at once.

## Tests
- `TracksTest`: grouping, nesting, undo, moving in and out, up and down, solo, solo-safe, ungroup, delete.
