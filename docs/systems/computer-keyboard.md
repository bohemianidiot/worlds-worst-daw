# The computer keyboard as a MIDI keyboard

Status: **DRAFT by Claude**, 2026-12-21, built straight from Stephen's request (a MacBook with no MIDI keyboard needs to play and test). Taste items marked DRAFT are listed at the end.

## Purpose
Play and record notes with no MIDI controller: a laptop on the sofa, a quick test of an instrument. One setting switches the letter keys into a piano.

## Pillars served
- **9, customisable:** a named action (`options.computerKeyboard`, no default key) you can bind, find in the palette and tick in the Options menu; the choice is remembered.
- **3, every kind of device early:** every instrument and the Notes and Beat tools can be tried without hardware.
- **8, never get in the way:** off by default, and while on it never takes a key someone is typing a name with.

## Prior art
Behaviour only. **Ableton Live's Computer MIDI Keyboard** (M): the home row A to ; are the white keys and the row above the black ones; Z and X move the octave, C and V the velocity; it takes those keys over from the shortcuts while on. **FL Studio's Typing keyboard to piano** (Caps Lock): the same two-row layout. **Logic's Musical Typing** and **Bitwig's** do the same with a small window showing the keys. Common complaint: the takeover silently kills shortcuts, so the app says when it's on and what the keys now do.

## Behaviour
- **Switch:** Options ▸ *Computer keyboard as MIDI keyboard* (action `options.computerKeyboard`, ticked while on). Remembered across launches. Switching on says what the keys do in the status bar notice.
- **Keys** (DRAFT, Ableton's): A W S E D F T G Y H U J K O L P ; play C, C#, D, D#, E, F, F#, G, G#, A, A#, B, C, C#, D, D#, E from middle C (C4). Z and X move the octave down and up (four either way); C and V lower and raise the velocity by 16 (default 100). A held key plays until released; a key held down repeating plays once. Ctrl, Cmd and Alt with a key are never notes.
- **Where the notes go:** a MIDI input called **Computer keyboard**, always listed in a MIDI track's input menu after the real controllers (so a new track picks a real controller first; **on a machine with no controller a new MIDI or beat track connects to this input and arms, whether the switch is on or off**, so flipping the switch is all it takes). Pick it as the track's input and arm the track: the track plays and records like any keyboard (record quantize and the rest apply).
- **Plugin windows too:** the key listener is also on every plugin editor window, so clicking into an instrument such as Vital keeps the keys playing (what the editor itself doesn't use reaches the app instead of beeping). If a plugin swallows letters itself, a Mac-only event tap in `src/platform/` is the next step.
- **Takes the keys first, only while on:** the letters above are played instead of their shortcuts (V, D, C, E, P and so on), and every other key that types something does nothing (Stephen, 2026-12-27: single-key shortcuts off while it's on). Space, Enter, Delete, the arrows, the F keys and anything with Ctrl, Cmd or Alt work as usual. Pop-out windows pass it the keys too. *Until 2026-12-29 the shortcuts were asked first: D and E switched the Notes tool or, with nothing to switch, made the Mac's error beep.* A text field (or anything else that handles letter keys itself) being typed into keeps them: the window's listeners only see a key the focused part didn't take. Switching off, losing focus or leaving the app lets go of every held note.

## Connections
| Shared system | How |
|---|---|
| Named actions | `options.computerKeyboard` (Options menu, palette, bindable). |
| Saving | The switch is app settings (`computerKeyboard`); the octave and velocity are the session's. The input is Tracktion's virtual MIDI device named *Computer keyboard*, made once; a song records only the track's input choice. |
| Tracks and inputs | `isMidi` in `engine/Song.cpp` counts it as a MIDI input (Tracktion's own *All MIDI Ins* is still not offered). |

## Not covered
An on-screen keyboard window showing the keys (later); other keyboard layouts (the keys follow the typed character, so on AZERTY the piano's shape is lost until the layout is data); remapping the keys (10.3's shortcut editor, when the layout becomes data); velocity from the mouse; MIDI output from it.

## Tests
`tests/ComputerKeysTest.cpp`: the layout gives the right notes from middle C; case is ignored; other keys play nothing, and which keys it takes; `--check-start` presses L with it on and fails if the loop changes; the octave and velocity keys stop at their limits and a note past the MIDI range plays nothing. Checked once with a temporary probe in the audit run (the input listed after the real controllers, Tracktion's *All MIDI Ins* not offered); no test covers `isMidi`, because Tracktion refreshes its MIDI list on a timer the test harness can't pump. Not checked by ear: playing a note into a track, holding `;` on the Mac.

## Taste items (DRAFT)
The layout, the velocity step of 16, four octaves either way, no default key for the action, that it says so when switched on.

## Technical design
`src/engine/ComputerKeys` (the pure layout), `src/ui/ComputerKeyboard` (a `juce::KeyListener` added to the main window after the shortcuts, because JUCE asks the last one added first; it drives the virtual device's `keyboardState`, and a 15 ms timer finds lifted keys), `AudioEngine::computerKeyboardInput` (makes the device in `configureInputs`).
