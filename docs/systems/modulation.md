# Modulation (roadmap 13.1, 13.4)

Status: **DRAFT by Claude**, built 2026-12-23 in the overnight run. Taste choices are marked DRAFT.

## Purpose
Things that move knobs for you: a wave that goes round, a pattern, chance, how loud the track is, which key is played, or one knob (yours, or a MIDI controller's) that turns several others. Any of them drags onto any knob of the track, ours or a plugin's.

## Pillars served
2 (one device ecosystem: the same source moves a stock knob, a plugin's knob or the fader), 9 (every source and amount is the user's). Strains 2: a source reaches only its own track's devices and mixer, not Main, lanes or note amounts yet.

## Prior art
From general knowledge of these programs, not looked up tonight; check before leaning on a detail.
- **Bitwig:** modulators sit on a device; click one, then drag a knob to set its amount; the knob shows a coloured ring.
- **Vital, Serum:** drag a source onto a knob; a ring shows the amount and direction, with a live marker.
- **Ableton Live:** LFO and Shaper are devices with a Map button; racks have macros.
- **Tracktion Waveform:** modifiers and macros on a track, plugin or rack: the engine we stand on.
- **Borrowed:** Vital's drag and ring, Bitwig's coloured sources listed beside the devices, Live's macros. **Not borrowed:** Live's Map mode, sources hidden inside a device.

## Behaviour
- **Sources belong to a track** and show as chips down the left of the Devices panel, each with its name, colour and live level. They stay there while the cards scroll, so any knob can be reached. **+ Modulation** under them adds: *Macro*, *LFO*, *Steps*, *Random*, *Follower* (how loud the track is), *Keys* (which key, or how hard). Buses and audio tracks have them too; Main doesn't.
- **Drag a chip onto a knob** and it moves that knob by +25% (DRAFT). Or right-click any knob, fader or send: **Modulate** lists the track's sources (ticked ones are moving it; pick one to add or stop) and *New*.
- **The knob** stays where it's set and so does its number. A ring outside it, in the source's colour, runs from there to as far as the source takes it (either side for a source that goes both ways), with a dot where it is now. **Alt-drag** the knob to change how far. With several sources on a knob, the ring and Alt-drag are for the one whose card is open, else the first.
- **Click a chip** for its card, first among the devices: a picture (an LFO's wave with a dot at its place; Steps' bars, drawn by dragging across; for the others, the level over the last four seconds), its controls, and everything it moves with an amount from -100% to +100% and an x. Click again to close it.
- **Pick a source** (2026-12-23): a press on its chip or its card outlines the chip in the accent colour. F2 renames it, Delete removes it, and so does a right-click. *Next source* and *Previous source* pick the next one and show its card.
- **Knobs by keyboard and by number:** double-click the value under any knob to type one, as the knob says it: "50" on one showing 40% is 50%, "1.2k" on one in Hz is 1200, and a number alone is in the unit showing. *Go to its knobs* gives the keys to the picked device's, rack's or source's first knob, which gets the selection outline: Left, Right and Tab move between knobs, Up and Down turn one (Ctrl finely; held down it's one undo step), a digit or Enter types a value, or opens a list or flips a switch, and Esc gives the keys back. A click on a knob doesn't take the keys, so your shortcuts go on working (DRAFT).
- **Timing:** *Speed* is a length in the song's time or *Free*; *Rate* multiplies it, or is Hz when free. *Restart*: *Never*, *With song* (the same every time the song plays; still while it's stopped; the default) or *Each note*, which makes an LFO or Steps a shape per note.
- **A source's own controls are knobs too:** automate them, map a controller to them, or move them with another source. A source can't move itself, even through others.
- **A MIDI controller as a source (13.4):** right-click a macro's knob, *Learn MIDI*, turn the controller. That controller now moves everything the macro does.
- Every change is one undo step. Removing a source lets go of all it moved.

## Connections
- **Automation:** macros and sources' controls have lanes; a lane sets the knob, modulation adds to it. **Presets:** a device's preset leaves modulation out; a chain or a rack keeps the sources (racks.md). **Undo and saving:** Tracktion saves what a control plays, so `keepBase` puts the hand's setting there; a new way to set a control goes through `setValue` or `ParameterGesture`, which call it. **Writing automation:** a pass writes what the hand set (`AutomationPasses`). **Export, freeze, bounce:** heard, as it runs in the engine. **Saving:** Tracktion's own MODIFIERS and MACROPARAMETERS on the track. **Guide:** Devices. **Actions:** `modulation.next`, `modulation.previous`, `modulation.remove`, `device.knobs`.
- **Styles:** `devices/source` (*Modulation source*, a chip), `devices/modulation` (*Modulation ring*, the `knobArc` part: shown or not, its width). A source's colour is from the track palette. A card uses `devices/card` and `devices/screen`.
- **Design:** `src/engine/Modulation` over Tracktion's modifiers and macros; `src/ui/ModulationRail`; the ring and the drop are in `Knob`, so every knob has them. Anything that shows a control's setting reads `baseNormalised` / `baseText`, not the parameter's current value, which includes modulation.

## Not covered
- An attack-decay-release envelope per note, and each voice moving separately: the engine's sources are one per track. The Synth has its own envelopes. A drawn curve as a source.
- One source moving things on another track. Main's devices.
- The Notes panel's amounts as targets (roadmap 13, Backlog).
- Dropping a chip on a fader or send in the Mixer (use the right-click).

## Tests
- `ModulationTest`: every kind, its names and words, amounts and the base value, no loops, own track only, macro lanes, a controller on a macro after reading the song again, an LFO heard in a render and after a save.
