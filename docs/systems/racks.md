# Racks (roadmap 13.2)

Status: **DRAFT by Claude**, built 2026-12-23 in the overnight run. Taste choices are marked DRAFT.

## Purpose
Several devices held together under one name, with a few knobs of the rack's own that turn whatever you choose inside. Moved, switched off, folded, saved and dropped as one thing.

## Pillars served
2 (stock devices and plugins sit in the same rack and answer to the same macros), 9 (your own devices, built from ours). Strains 2: one row of devices, no parallel chains yet.

## Prior art
From general knowledge of these programs, not looked up tonight; check before leaning on a detail.
- **Ableton Live:** racks hold chains side by side, with 8 to 16 macros; they nest, fold and save as presets. Group with Ctrl+G.
- **Bitwig:** containers and device layers; every device has nested chains and remote-control pages.
- **Reason's Combinator, FL Studio's Patcher:** a front panel over a wired inside.
- **Tracktion Waveform:** racks are wired graphs, and can't hold racks.
- **Borrowed:** Live's nesting, folding, macros and saving. **Not borrowed:** its Map mode (sources already drag), a fixed number of macros, wiring.

## Behaviour
- **Make one:** right-click a device's card, *Put in a rack*. Or right-click the track, *Put effects in a rack*, for all its effects. A rack made inside a rack is inside it.
- **It shows** as a surface under its devices, with its head at the left: fold, on/off, name, its macros' knobs, *+ Macro*. A rack inside another stands a little inside its surface.
- **Drag** a card, by anywhere that isn't a control, along the chain, into a rack or out of it. A line shows where it goes and the rack it would join is outlined. Drag a rack by its head to move all of it. MIDI effects stay before the instrument and effects after it: where a device can't go, no line shows.
- **A device added between two of a rack's** joins it; a new instrument takes the old one's place in its rack.
- **Fold** it to its macros and a count of its devices. Folding isn't an undo step.
- **Off** switches all its devices off; on again leaves off the ones that already were.
- **+ Macro** adds a macro (modulation.md) that shows on the rack's head as well as at the left, and opens its card. Drag it onto any knob of the track. As many as you like.
- **Pick it** (2026-12-23): press its head, or step to it with *Next device or rack* and *Previous*, which go through the chain as it stands. A picked rack has the accent outline a picked device has; one device, rack or modulation source is picked at a time. F2 renames it, Delete removes it with its devices.
- **Right-click its head** for the same commands: *Rename*, *Save as preset...* (My presets ▸ Racks), *Fold*, *Put in another rack*, *Unpack (keep the devices)*, *Move earlier*, *Move later*, *Remove with its devices*. All are named actions, so they're in the palette and can have a key.
- **Move earlier / later** moves the picked device or rack one place among what's beside it. A device goes past a rack in one step and stays in its own rack: *Take out* or a drag changes that (DRAFT). The panel scrolls to keep what moved in sight. Unpacking keeps its macros on the track. *Put in another rack* wraps the rack; its macros stay on it.
- **A rack stays devices in a row.** Whatever ends up between two of its devices joins it. *Take out* puts a device just after the rack, or just before it when it can't go after; it's greyed out for an instrument between the rack's MIDI effects and its effects. A preset with an instrument takes the old instrument's place inside its rack, effects included. Main's racks have no macros.
- **Saving a rack or a whole chain** keeps its racks, macros, the sources that move its controls, their settings and every amount. Dropped on a track, they come with it. A preset's effects follow its instrument, before effects the track already had. A kit dropped over a kit changes only the sounds.
- Everything but folding is one undo step.

## Connections
- **Modulation:** a rack's macros are the track's, marked with the rack. **Presets:** `links` in the preset file; older files have none and still load. **Automation:** macros have lanes. **Beat rows:** a rack can hold any of a track's devices, rows included. **Guide:** Devices. **Actions:** `rack.fold`, `rack.unpack`, `rack.savePreset`; `device.next`, `device.previous`, `device.toggle`, `device.remove`, `device.rack`, `device.moveEarlier`, `device.moveLater` act on a picked device or rack, `device.takeOut` on a device.
- **Style:** `devices/rack` (*Rack*, a panel material): the surface under a rack. Cards on it are `devices/card`.
- **Design:** a rack is a label, not a place in the engine. `src/engine/Racks`: the track's state keeps a `WWDRACKS` list (id, name, parent, folded), each device the id of its rack, and each macro too. Tracktion's own racks can't nest and would move the devices out of the track's chain, which everything else reads. `src/ui/RackHead`; the surfaces and dragging are the Devices panel's `Strip`.
- **Per-row effects aren't a rack:** a beat row with effects of its own has its own channel, a bus (beat.md 17.2). Such a row isn't in a rack.

## Not covered
- Chains side by side in one rack, and splitting by key or loudness.
- Dragging a device to another track. Picking several cards at once; cutting, copying and pasting devices.
- Racks on Main have no macros (Main has no modulation).

## Tests
- `SelectedPartsTest`: stepping through devices and racks, moving along the chain, each rack command from its action, undo.
- `RacksTest`: making, nesting, unpacking and undo; moving in, out, whole and refused; on/off; saving with macros, sources and amounts onto another track; a chain dropped before a track's own effects, and after a save; removing and undo.
