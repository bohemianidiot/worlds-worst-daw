# M10 — Daily driver

**Status:** next · **Needs:** [M9](09-automate.md) · **Feeds:** everything after it (less friction in every playtest) · **Checkpoint 3** after this milestone.

**Goal, in plain words:** the small things that make the app annoying to live in get fixed in one sweep, your shortcuts and KeyLab buttons become yours, and your real plugin folder is checked. Each item is small; together they decide whether you reach for the app or for Pro Tools.

**Pillars:** 9, 6, 2.

## Steps
- [ ] 10.1 **Polish: windows, saving, workspaces** (was 10.0): plugin and device windows stay above the main window (not above other apps); floating panels remembered across restarts, and whether workspace tabs reset at launch (a setting); a new song writes nothing until its first Save, which asks for a name (recordings before then go to a temporary place, recovery still works; saving.md); a MIDI input indicator in the status bar; an empty Devices panel stays resizable; workspace tabs that don't fit the bar get an overflow menu; each view reports a real minimum size.
- [ ] 10.2 **Polish: editing leftovers** from the automation review and playtests (Backlog below, "For 10.2").
- [x] 10.3 *(built 2026-12-23, to playtest; the shortcut language as a whole still waits, Backlog)* **Shortcut editor and MIDI buttons** (was 11.2): every action with its keys, searchable, rebindable, saved as user data; map any action to a MIDI button; a global controller map so KeyLab knobs mean the same in every song; the palette grouped by category; keyboard access to the menu bar.
- [ ] 10.4 **Plugin check:** load every plugin in your folders, open its editor, save and reopen its state; fix what's ours, list what isn't (pillar 9: a common plugin that won't load is a bug).
- [ ] 10.5 **Update check at launch:** Launch.cmd / Launch.command pull the latest before building, fast-forward only, never losing local changes (and saying why when it can't).

Playtest list for this milestone (things never tried): ghost notes (on at 18%: do they earn their place?), *Quantize recorded notes*, the sample browser (6.1–6.3), and the recovery kill test again, noting the song name and notice text (the first `taskkill /F` once reopened empty; also `kill -9` on the Mac).

## Backlog
For 10.1:
- **Operations preview: keep or discard on leaving** (9.11 a): kept today, with Ctrl+Z undoing it; a Settings candidate (Notes). Known and accepted: another write (a recording) or the app's own undo during a preview joins or ends its undo step without the panel noticing. *Note.*
- **Settings is a layer above everything, not a dock container** (Stephen, 2026-12-17): it and any pop-up window or menu open above every panel, even a maximised one (9.11 b patches it). Also group Settings by what a setting controls and say where it applies: a Notes tab (Selection box becomes a tool option, Tallest lane lives here and shouldn't also limit the Arrangement), an Arrangement tab; no catch-all "Preferences". [handoffs/m9-playtest-2-feedback.md](../handoffs/m9-playtest-2-feedback.md) items 1, 14, 17. *Change of mind, L.*
- **Apply the modifier-key guides everywhere** (decisions.md 2026-12-17: Alt free and copy, Shift add and axis lock, Ctrl utility; mouse and wheel gestures): sweep every panel and change what differs (Notes: Shift adds to a selection, Ctrl no longer). *Change of mind, M.*
- **Each panel's ... menu holds container things; options move to its properties portal** (decisions.md 2026-12-17 "The properties portal"; supersedes the item below for every panel that gets a portal). Each window's portal comes when that window is next worked on; its spec gets a *Properties* section (first drafts in properties-portal.md "Other windows"). *Change of mind, M each.*
- **A menu on every panel's header** (9.10 g built it for the Notes panel and the Arrangement; `PanelMenu::addPanelMenu`): the Mixer, Beat, Devices, Routing and Browser panels still hold their options only in right-clicks. *Spec gap, S.*
- **Settings candidates from M9's finish (the full review):** the playhead's pull distance in the Notes panel, whether a click on empty grid moves the playhead, whether ruler clicks snap (Notes and Arrangement disagree today), ghosts on or off as an app default rather than per song, the 400 ms variants hold. *Note.*
- Stock instruments: pitch bend range (fixed at 2 semitones) and the number of voices. Per device, in the song (stock-devices.md, 2026-12-23).
- **Settings candidates from M12:** take crossfade length, which take plays after looping, whether Rec with Loop on records takes, the edit cursor (or Paste always at the playhead), what a plain drag on empty space selects (time or whole clips), header meters on or off, CPU readout on or off, bounce tail length, what a bounce does to its source (mute, keep, delete). *Note.*
- **Settings candidates from M13:** the amount a dropped source starts with, a new LFO's speed and restart, whether knobs show modulation moving the dial itself; the starting Steps pattern, whether Steps and Random restart with each note, how long the source card's picture is; whether a new rack starts folded, whether folding belongs to the song (now) or your view, and whether *Put effects in a rack* takes every selected track. *Note.*
- **Settings candidates from 11.7:** whether a clip from another song keeps its bars or its seconds (bars now, audio at its own speed), whether a brought track comes muted, whether a song's tempo is offered with its tracks, whether a clip on a new track brings its automation, whether brought tracks keep their colour, which folder Songs is. *Note.*
- **Settings candidates from 13.3:** whether every tool shows pitch lines, how far a drag may bend (48 semitones), what the bends of a plugin that isn't MPE do. *Note.*
- **Settings candidates from 15.1:** whether files that state a tempo come in following it, Melodic or Percussive as the usual sound, whether a clip made longer stops at the next or covers it, whether the Audio panel follows the selection, how near a hit a new marker takes it, whether hits show. **From 15.2-15.4:** whether a synced preview waits for the beat, the window live transpose starts with (30 ms), whether the sample-rate question comes once a song or once a rate. **From 17.3:** whether slicing mutes the clip, how pieces are cut short (as played, or left to ring). **From 17.1-17.4:** the lengths and metres the Length menu offers, whether a new variation starts as a copy or empty, whether a row's channel sits under its beat track or at the end. **From 17.2:** whether row channels follow the beat track's output; whether switching variation is an undo step. **From 10.1:** where songs are saved by default; whether launch opens a new song or the last one. **From 10.3:** which places knobs and faders can have, how many. *Note.*
- **Settings candidates from the Guide (its review):** whether it follows you across workspace tabs, whether it opens by itself on first launch (helps the friend), its text size. *Note.*
- **Settings candidates from 9.12a (its review):** whether Properties opens with a window the first time, its default width, and which adjustment tabs start open (all remembered once changed; these are the starting values). *Note.* From 9.12b: the velocity that Reset and Erase put a note back to (100); the first values of the Draw tool's random velocities (80-110) and Split's later pieces (80). From 9.12c: how faint the softest note is (35%); whether a moved chord in *Draw in the scale* fits note by note or by scale steps; where Follow puts the playhead (Smooth: the middle; Page: the left edge). From 9.13 (a tab's options are already remembered, so only their first values and hidden limits are left): how close notes start to count as one chord (1/32 of a beat) and as on the line (1/16 of a beat); the shortest a note can get (a 1/256); the first values of the velocity ramp (40 to 100), the accent (+20) and Keep within (C2 to C6); whether Q uses all of the Quantize tab's options or only its grid.
- **Settings candidates from 9.16:** how much of the panel Adjustments may take by itself (55%); how far a number drags for its whole travel (200 px) how fine Ctrl is (a tenth) and which way is more (up or right); Quick actions' list and order; how much *Humanize* loosens (10 ms, 8 velocity); whether a new adjustment starts folded. *Note.*
- **Settings candidates from 9.17:** whether notes added later join the adjustments on their clip; with notes selected, only their adjustments or all of them; whether a first tweak with nothing selected takes the whole clip or what it plays; whether two of a kind fold together; whether pointing at an adjustment lights its notes. *Note.*
- **A tall-lane and lane-size setting set** (9.10 d added *Tallest lane*, in the Notes panel's Properties since 9.12; 9.9 h *Selection box*, which 9.11 e moved out of Settings into the Select tool's options): add them to the Settings plan when 10's Settings are built. *Note.*
- **Hearing an operations preview** (9.9 a2): a slider's preview is drawn, not heard, until Apply. Making it heard means writing the clip live (an undo step opened on the first move, replaced on each move, discarded by undoing), and the panel then must tell its own writes from outside changes. *Proposed to Stephen; M.*
- **Plugin and device windows stay above the main window** when you click back into it (automation playtest #7). *Bug-like spec gap, S.* Docking a plugin window (fixed size, padded or cropped in a panel) is later, with [14](14-look.md). *M.*
- **Floating panels come back when switching workspace tabs or reopening the app**; floats aren't remembered across restarts; should tabs reset to their defaults at launch, with a setting to keep the last layout? (#13). *Change of mind, S–M.* docking.md.
- *(built 2026-12-23)* **Save asks for a name the first time** (9.0c and automation playtests; 51 "Untitled" folders piled up, 47 binned 2026-12-14): a new song lives in a temporary place until its first Save, which works as Save As; untitled songs never saved are cleaned up. *Change of mind, M.* export.md / recovery.md.
- **A MIDI input indicator** showing incoming MIDI (#17). *Spec gap, S.*
- **An empty Devices panel at the bottom can't be made taller** (sizes to its content; maximising it is odd). *Spec gap, S.*
- **More workspace tabs than fit the bar** are reachable only by Ctrl+N or the View menu: overflow menu or scrolling (11.3d review). *Spec gap, S.*
- **A docked Mixer below the Arrangement starts short**; Essentials at 1920×1080 on Porcelain squeezes the mixer until + Send overlaps M and S. Each view should report a real minimum. *Spec gap, S.*
- **Review the File, Edit and View menus as a whole.** *Spec gap, M.*
- **Open Recent** in the File menu. *Spec gap, S.*
- **Every panel and side panel resizes by its edges** (Stephen, 2026-12-17, now a CLAUDE.md UI rule): go through every view for panels, side panels, lanes and tracks that can't be dragged wider or taller at their edge (the Notes panel's operations panel is 9.10's; the Devices panel, the Beat view's rows, the Mixer's strips, the Browser), and fix each. *Spec gap, M.*
- **A new MIDI track picks a MIDI input** (the first controller found; none when there is none), and **a way to rescan** for a keyboard plugged in or switched on later (a Refresh in the input menu, or found on its own) (9.4 playtest, 2026-12-16). *Spec gap, S–M.*

For 10.2:
- **How Auto grid should feel** (Stephen, 2026-12-17: "our current auto follow the grid subdivision is a little weird, and I want to talk about how that should feel"): talk it through with him before changing it; custom grid divisions come in 9.12. *Change of mind?, S–M.*
- **One clipboard for clips and points:** copied automation points live in the Arrangement view, lost on a song switch; once a lane was clicked, Paste only looks at points. *Spec gap, S.*
- **Right-clicks:** Main's header doesn't select Main or offer *Show automation*; lane headers offer only the mode (no Hide, On). (A point's right-click already offers Reset, Cut, Copy, Duplicate, Delete since 9.4c; the order of a lane's right-click is 9.5's, built: point or segment, Paste and Clear lane, the lane's own, Grid.) *Spec gap, S.*
- **The drag readout's width** is `size.rulerStep × 2`, cutting off long plugin values: measure the text. *Style drift, S.*
- **A track whose shown lanes' devices are all deleted stays open** (A lit, no rows). *Bug, S.*
- **Clicking a lane on Main selects Main**; clip Paste is then enabled but pastes nothing. *Bug, S.*
- **Add tracks and buses from the mixer**, not only the arrangement (9.0 playtest). *Spec gap, S.* mixer.md.
- **Pitch and Chance show no numbers** while dragging a step: show semitones and percent while dragging and on hover. *Spec gap, S.* beat.md.
- **New chance roll in the Beat view's Chance mode too**, not only the arrangement's clip menu. *Spec gap, S.* beat.md.
- **A pasted beat clip brings its rows' samples** when the target has no row on that note (bookmarked). *Spec gap, S.* beat.md.
- **Fade slope:** a drag sets the fade curve's shape, not only the fixed equal-power curve (a friend's look). *Spec gap, S.* editing.md.
- **Clicking to set the playhead snaps to the grid**; Alt goes off-grid. *Spec gap, S.* editing.md.
- **Play starts at a grid line, or exactly where it stopped** (an option). *Spec gap, S.*
- **A click in the bar numbers snaps the playhead** (an option). *Spec gap, S.*
- **Delete removes the selected track** when a track (not a clip) is selected (9.4 playtest, 2026-12-16). *Spec gap, S.*
- **Loop a clip's length:** → 9.18. one action sets the song's loop to the selected clip, from the arrangement, and from the Notes panel for the clip it shows (9.4 playtest). *Spec gap, S.*
- **Loop, rethought as one clean design** → 9.18. (Stephen, 2026-12-17): Ctrl+L turning a clip's own Loop on (Live's clip-view habit, clips.md) confuses him: he expects Ctrl+L to loop playback in the arrangement. Two things share the word "loop" today (the song's playback loop and a clip repeating its content), reached by different menus, keys and the Notes panel's brace. Rethink them together: what Ctrl+L does (likely the playback loop over the selection, as Live's arrangement and Pro Tools do), how a clip's repeat is switched and named so it doesn't read as the same thing, and fold in the item above and 14-look.md's "Repeat lines on looped clips". *Change of mind, M.* clips.md, timeline.md; with 10.3's shortcut rethink.
- **Recording starts where the mouse clicked, off the grid, and its clip starts a bar early with a count-in** (9.4 playtest: a take began a hair after the old clip's start, leaving a sliver of it, and a bar before the playhead). Check against arrangement.md: the count-in shouldn't move the take, and the start should follow the playhead's snap (the item above). *Bug, S.*

For 10.3:
- **Rethink the shortcut language as a whole, once the core windows are built** (Stephen, 2026-12-15): consolidate the defaults into one consistent logic across every panel (the same key meaning the same kind of thing everywhere), choose carefully which keys are universal, and decide whether and how keys can differ per window. 10.3 builds the editor (the mechanism); this design pass waits until most core windows exist, so Checkpoint 3 places it (likely after [14](14-look.md)). Until then, keys stay as each spec drafts them. *Change of mind, M.*
- **A rename key** for whatever is selected (a track, clip, section, marker), the same everywhere: F2 or Ctrl+R (9.4 playtest, 2026-12-16). *Spec gap, S.*
- **Shortcut list in Settings** (9.0c playtest: he reached for it straight away). *M.*
- **Palette grouped by category** under collapsible headers once the list grows. *Taste, S.*
- **Keyboard access to the menu bar** (Alt+F / Alt+E style, or actions that open each menu). *S.*
- **MIDI mappings are per song**; a global controller map fits pillar 9 better. *Spec gap, M.*
- **App preferences** are typed getters on `AppPropertyStorage` in `AudioEngine.h`, UI ones mixed in; kept in 9.S, revisit now that the shortcut editor adds many more. *Clean-up, S.*

For 10.4:
- **"Are we gonna recognise this plugin?"** (automation playtest notes): which plugin wasn't said (Analog Lab?). Ask when this step starts.

Timeline follow-ups from 9.3 (its review and playtest, 2026-12-15), not yet in a step:
- **Section defaults customisable in Settings**, including the colour each known name gets.. *Spec gap, M.*
- **Drawing a section previews past the next section** and is trimmed only on release; a Ctrl-drag looks like a move until release. *Polish, S.*
- **The playhead line stops at the bar numbers**, not through the Sections, Markers and Tempo rows. *Look, S.*
- **Tempo and signature tags can't be selected** (no outline, no Delete), and flags and tags keep the plain cursor while automation points show the hand. *Consistency, S.*
- **Row menus' "Add … here" items aren't actions**, so they show no shortcut. *Consistency, S.*
- **An old x/8 song:** the transport keeps /8 when you change the top number; the ruler's list makes it /4. Pick one (decision 5 says x/8 comes with 15). *Consistency, S.*
- **The corner above the track headers is two stacked header blocks;** check it reads as one at 150% on every preset. *Look, audit.*
- Tidy: the three row-name switches into one table; the two near-identical tempo-add lambdas in Main.cpp. *Simplify pass.*
- **Select several sections and move them together.** *Spec gap, M.*
- **Jump to sections** as to markers: each section gives a marker, or keys of their own. *Spec gap, S–M.*
- **A toggle for whether moving a section moves its music**; think through where it lives. *Spec gap, M.*
- **Optionally, a new section is 1 bar, named "Section N", with the rename field open.** *Spec gap, S.*
- **Section overlay in the arrangement** (optional): each section's colour, or faint alternating bands. *Spec gap, S–M.*
- **Marker guide lines down the arrangement**, toggleable and styled. *Spec gap, S.*
- **Grid zoomed out in odd time signatures (not urgent):** in 3/4, past one line per beat the grid goes to 2-beat lines, which sit off centre in the bar. Wanted as a rule for every odd signature (5/4, 7/4 too): keep one line per beat until there's only room for the bar lines. Check each signature at every zoom; Auto snap follows the same step (`gridBeats`, `src/engine/Grid.cpp`), and so does the triplet grid. *Spec gap, S.*

A Settings plan (Stephen, 2026-12-17; proposed as its own step before Checkpoint 3, or the checkpoint places it):
- **A deep dive on Settings:** what goes in it, how it's organised (by panel? by kind?), searched and shown, and the empty Options menu ("we have nothing in our options"). Today settings land wherever each step put them. Study how Ableton, Bitwig, Reaper, Blender and Adobe's apps organise preferences. *Spec gap, L.*
- **Candidates so far** (every step's review now lists its own, CLAUDE.md workflow 5): how far the Notes selection box's span snaps (grid or notes, 9.9); the tallest a lane can be (9.10); whether *Play notes started before the clip* starts on or off for new clips; ghost notes' strength; whether workspace tabs reset at launch (10.1); playhead snapping and where Play starts (10.2); section defaults and colours (timeline follow-ups above); lanes in the track colour or the accent (14-look.md); lane heights remembered between sessions, and the lane options a new clip starts with, the most of the panel the lanes may take, and where the Notes panel's parts start in a new workspace (9.14); Stretch to's default anchor (start, middle or end), whether Loop it turns looping on, and whether Chance shows on every clip, not only beat clips (9.15); the computer keyboard's layout, velocity step and default, octave range (and remembering the octave), whether to announce it, and whether a controller-less machine's new tracks connect to it (computer-keyboard.md); the shortcut list (10.3); the Session grid's launch wait and launch mode for new songs and clips, whether a scene stops tracks with nothing in it, how many empty scenes show, whether a jam turns the song's loop off, and whether dragging between grid and arrangement copies or moves (session.md).

Polish from M9's full review (2026-12-16; bugs were fixed in M9, these are consistency and simplification, none urgent):
- **Rendering tests fail now and then on CI:** the cause isn't known. Run 50241005630 (9.13): on macOS, BeatTest's "a click on beats 1-4 sounds on the right samples" got four onsets in the wrong places; the rerun of the same code passed. Run 50202713813 (a docs-only commit): on Windows, TransportTest's clicks from beat 3 came 2,816 samples late (11 blocks of 256), although that test calls `applyTempoMap` (timeline.md "The flaky click test", so that fix isn't the whole answer); on macOS, a Sampler test rendered silence. Find out whether only the test renders drop or delay blocks, or playback can too. *Bug, M.* Do it first in the next simplify session, or sooner if CI keeps failing.
- **One Grid item everywhere:** the Notes lanes' right-clicks have a *Grid* submenu, the arrangement's automation lanes list the grid items flat; pick one. *Consistency, S.*
- **The Groove section's buttons as its own actions** (Commit, From this clip, as Fixed length is in Length), removing most of NoteOperations' Groove special cases and GrooveButton's two flags (`onOpen`, `listsAmounts`). Needs a one-line spec tweak. *Simplify, S–M.*
- **The Notes ruler's clip trims use `trimmedStart`/`trimmedEnd`** (engine/Song.h), as the arrangement's do; its own limits differ at the start today. *Simplify, S.*
- **The pen step's name in 3/4 and 6/8:** the pen readout (`LaneStack.cpp`, beside the mouse) assumes 4-beat bars. *Bug, S.*
- **Reach:** an action (and key) to open the Quantize section; *Step width* also in Tool ▸ Pen shape; *Play notes started before the clip* on clips selected in the arrangement, as Loop is. *Reach, S each.*
- **Shared systems:** add the time selection (`NoteSpan`/`SpanPin`; 12.4 and punch will take it) to docs/systems/README.md; the tool button's menu mark as a convention for every tool row (`ToolButton` is private to NotesView.cpp today). *Docs and a move, S.*
- **A time selection re-catches notes by time after a change**, so Quantize or Humanize on it can change which notes are selected; check in the playtest, then decide. *Open, S.*

## Open questions
- None waiting on Stephen.
