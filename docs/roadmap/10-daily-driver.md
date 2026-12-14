# M10 — Daily driver

**Status:** next · **Needs:** [M9](09-automate.md) · **Feeds:** everything after it (less friction in every playtest) · **Checkpoint 3** after this milestone.

**Goal, in plain words:** the small things that make the app annoying to live in get fixed in one sweep, your shortcuts and KeyLab buttons become yours, and your real plugin folder is checked. Each item is small; together they decide whether you reach for the app or for Pro Tools.

**Pillars:** 9, 6, 2.

## Steps
- [ ] 10.1 **Polish: windows, saving, workspaces** (was 10.0): plugin and device windows stay above the main window (not above other apps); floating panels remembered across restarts, and whether workspace tabs reset at launch (a setting); a new song writes nothing until its first Save, which asks for a name (recordings before then go to a temporary place, recovery still works; saving.md); a MIDI input indicator in the status bar; an empty Devices panel stays resizable; workspace tabs that don't fit the bar get an overflow menu; each view reports a real minimum size.
- [ ] 10.2 **Polish: editing leftovers** from the automation review and playtests (Backlog below, "For 10.2").
- [ ] 10.3 **Shortcut editor and MIDI buttons** (was 11.2): every action with its keys, searchable, rebindable, saved as user data; map any action to a MIDI button; a global controller map so KeyLab knobs mean the same in every song; the palette grouped by category; keyboard access to the menu bar.
- [ ] 10.4 **Plugin check:** load every plugin in your folders, open its editor, save and reopen its state; fix what's ours, list what isn't (pillar 9: a common plugin that won't load is a bug).
- [ ] 10.5 **Update check at launch:** Launch.cmd / Launch.command pull the latest before building, fast-forward only, never losing local changes (and saying why when it can't).

Playtest list for this milestone (things never tried): ghost notes (on at 18%: do they earn their place?), *Quantize recorded notes*, the sample browser (6.1–6.3), and the recovery kill test again, noting the song name and notice text (the first `taskkill /F` once reopened empty; also `kill -9` on the Mac).

## Backlog
For 10.1:
- **Plugin and device windows stay above the main window** when you click back into it (automation playtest #7). *Bug-like spec gap, S.* Docking a plugin window (fixed size, padded or cropped in a panel) is later, with [14](14-look.md). *M.*
- **Floating panels come back when switching workspace tabs or reopening the app**; floats aren't remembered across restarts; should tabs reset to their defaults at launch, with a setting to keep the last layout? (#13). *Change of mind, S–M.* docking.md.
- **Save asks for a name the first time** (9.0c and automation playtests; 51 "Untitled" folders piled up, 47 binned 2026-12-14): a new song lives in a temporary place until its first Save, which works as Save As; untitled songs never saved are cleaned up. *Change of mind, M.* export.md / recovery.md.
- **A MIDI input indicator** showing incoming MIDI (#17). *Spec gap, S.*
- **An empty Devices panel at the bottom can't be made taller** (sizes to its content; maximising it is odd). *Spec gap, S.*
- **More workspace tabs than fit the bar** are reachable only by Ctrl+N or the View menu: overflow menu or scrolling (11.3d review). *Spec gap, S.*
- **A docked Mixer below the Arrangement starts short**; Essentials at 1920×1080 on Porcelain squeezes the mixer until + Send overlaps M and S. Each view should report a real minimum. *Spec gap, S.*

For 10.2:
- **One clipboard for clips and points:** copied automation points live in the Arrangement view, lost on a song switch; once a lane was clicked, Paste only looks at points. *Spec gap, S.*
- **Right-clicks:** Main's header doesn't select Main or offer *Show automation*; lane headers offer only the mode (no Hide, On); a point's right-click shows the grid menu rather than Delete, Cut, Copy, Duplicate. *Spec gap, S.*
- **The drag readout's width** is `size.rulerStep × 2`, cutting off long plugin values: measure the text. *Style drift, S.*
- **A track whose shown lanes' devices are all deleted stays open** (A lit, no rows). *Bug, S.*
- **Clicking a lane on Main selects Main**; clip Paste is then enabled but pastes nothing. *Bug, S.*
- **Add tracks and buses from the mixer**, not only the arrangement (9.0 playtest). *Spec gap, S.* mixer.md.
- **Pitch and Chance show no numbers** while dragging a step: show semitones and percent while dragging and on hover. *Spec gap, S.* beat.md.
- **New chance roll in the Beat view's Chance mode too**, not only the arrangement's clip menu. *Spec gap, S.* beat.md.
- **A pasted beat clip brings its rows' samples** when the target has no row on that note (bookmarked). *Spec gap, S.* beat.md.
- **Fade slope:** a drag sets the fade curve's shape, not only the fixed equal-power curve (a friend's look). *Spec gap, S.* editing.md.
- **Clicking to set the playhead snaps to the grid**; Alt goes off-grid. *Spec gap, S.* editing.md.

For 10.3:
- **Shortcut list in Settings** (9.0c playtest: he reached for it straight away). *M.*
- **Palette grouped by category** under collapsible headers once the list grows. *Taste, S.*
- **Keyboard access to the menu bar** (Alt+F / Alt+E style, or actions that open each menu). *S.*
- **MIDI mappings are per song**; a global controller map fits pillar 9 better. *Spec gap, M.*
- **App preferences** are typed getters on `AppPropertyStorage` in `AudioEngine.h`, UI ones mixed in; kept in 9.S, revisit now that the shortcut editor adds many more. *Clean-up, S.*

For 10.4:
- **"Are we gonna recognise this plugin?"** (automation playtest notes): which plugin wasn't said (Analog Lab?). Ask when this step starts.

## Open questions
- None waiting on Stephen.
