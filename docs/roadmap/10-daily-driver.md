# M10 — Daily driver

**Status:** built 2026-12-23 (overnight), waiting for its playtest · **Needs:** [M9](09-automate.md) · **Feeds:** everything after it (less friction in every playtest) · **Checkpoint 3** after this milestone.

**Goal, in plain words:** the small things that make the app annoying to live in get fixed in one sweep, your shortcuts and KeyLab buttons become yours, and your real plugin folder is checked. Each item is small; together they decide whether you reach for the app or for Pro Tools.

**Pillars:** 9, 6, 2.

## Steps
- [x] 10.1 *(built 2026-12-23, to playtest)* **Polish: windows, saving, workspaces** (was 10.0): plugin and device windows stay above the main window (not above other apps); floating panels remembered across restarts, and whether workspace tabs reset at launch (a setting); a new song writes nothing until its first Save, which asks for a name (recordings before then go to a temporary place, recovery still works; saving.md); a MIDI input indicator in the status bar; an empty Devices panel stays resizable; workspace tabs that don't fit the bar get an overflow menu; each view reports a real minimum size.
- [x] 10.2 *(built 2026-12-23, to playtest; Auto grid waits for the talk, the loop items for 9.18)* **Polish: editing leftovers** from the automation review and playtests (Backlog below, "For 10.2").
- [x] 10.3 *(built 2026-12-23, to playtest; the shortcut language as a whole still waits, Backlog)* **Shortcut editor and MIDI buttons** (was 11.2): every action with its keys, searchable, rebindable, saved as user data; map any action to a MIDI button; a global controller map so KeyLab knobs mean the same in every song; the palette grouped by category; keyboard access to the menu bar.
- [x] 10.4 *(checked 2026-12-23: devices.md "Plugins checked"; which plugin gave Stephen trouble is still a question for him)* **Plugin check:** load every plugin in your folders, open its editor, save and reopen its state; fix what's ours, list what isn't (pillar 9: a common plugin that won't load is a bug).
- [x] 10.5 *(built 2026-12-23, to playtest)* **Update check at launch:** Launch.cmd / Launch.command pull the latest before building, fast-forward only, never losing local changes (and saying why when it can't).

Playtest list for this milestone (things never tried): ghost notes (on at 18%: do they earn their place?), *Quantize recorded notes*, the sample browser (6.1–6.3), and the recovery kill test again, noting the song name and notice text (the first `taskkill /F` once reopened empty; also `kill -9` on the Mac).

## Backlog
For 10.1:
- **Operations preview: keep or discard on leaving** (9.11 a): kept today, with Ctrl+Z undoing it. Known and accepted: another write (a recording) or the app's own undo during a preview joins or ends its undo step without the panel noticing. *Note.*
- **Settings is a layer above everything, not a dock container** (Stephen, 2026-12-17): it and any pop-up window or menu open above every panel, even a maximised one (9.11 b patches it). *(Built 2026-12-23, to playtest, settings.md:)* Also group Settings by what a setting controls and say where it applies: a Notes tab (Selection box becomes a tool option, Tallest lane lives here and shouldn't also limit the Arrangement), an Arrangement tab; no catch-all "Preferences". [handoffs/m9-playtest-2-feedback.md](../handoffs/m9-playtest-2-feedback.md) items 1, 14, 17. *Change of mind, L.*
- **Apply the modifier-key guides everywhere** (decisions.md 2026-12-17: Alt free and copy, Shift add and axis lock, Ctrl utility; mouse and wheel gestures): sweep every panel and change what differs (Notes: Shift adds to a selection, Ctrl no longer). *Change of mind, M.*
- *(built for Notes, Audio, Arrangement, Beat and Session, 2026-12-23, to playtest; left: Mixer and Devices)* **Each panel's ... menu holds container things; options move to its properties portal** (decisions.md 2026-12-17 "The properties portal"; supersedes the item below for every panel that gets a portal). Each window's portal comes when that window is next worked on; its spec gets a *Properties* section (first drafts in properties-portal.md "Other windows"). *Change of mind, M each.*
- *(built 2026-12-23, to playtest)* **A menu on every panel's header** (9.10 g built it for the Notes panel and the Arrangement; `PanelMenu::addPanelMenu`): the Mixer, Beat, Devices, Routing and Browser panels still hold their options only in right-clicks. Routing has nothing to put in one. *Spec gap, S.*
- Stock instruments: pitch bend range (fixed at 2 semitones) and the number of voices. Per device, in the song (stock-devices.md, 2026-12-23).
- **Alt-drag to copy clips in the arrangement and notes** (2026-12-23): the 2026-12-17 rule gives Alt both copying and "off the grid", so one drag would do both; settle that first. *Spec gap, S.*
- **A held arpeggio rings on in an export** (2026-12-23): with the Arpeggiator's Hold on, an export, freeze or bounce now plays it for the whole ring-out after the last clip. Stop it at the end instead? *Note.*
- **From the full device review (2026-12-23):** *(built, to playtest: knobs that take the keys and typed values, and moving a device along the chain)* A sidechain for the Gate; stock presets for the Utility. *S.* One name and range for the same idea across devices (Output, Volume, Makeup, Boost, Gain; Width, Spread, Stereo; Feedback's and Drive's ranges; ms against s), and one starting Timing (Song or Free): names and defaults are Stephen's to pick. *S.* Fuzz and Fold play quiet sounds 4 to 8 dB louder than Tape: level them, or leave them (Auto level does it)?
- **Hearing an operations preview** (9.9 a2): a slider's preview is drawn, not heard, until Apply. Making it heard means writing the clip live (an undo step opened on the first move, replaced on each move, discarded by undoing), and the panel then must tell its own writes from outside changes. *Proposed to Stephen; M.*
- *(built 2026-12-23, to playtest)* **Plugin and device windows stay above the main window** when you click back into it (automation playtest #7). *Bug-like spec gap, S.* Docking a plugin window (fixed size, padded or cropped in a panel) is later, with [14](14-look.md). *M.*
- *(built 2026-12-23, to playtest)* **Floating panels come back when switching workspace tabs or reopening the app**; floats aren't remembered across restarts; should tabs reset to their defaults at launch, with a setting to keep the last layout? (#13). *Change of mind, S–M.* docking.md.
- *(built 2026-12-23, to playtest)* **Save asks for a name the first time** (9.0c and automation playtests; 51 "Untitled" folders piled up, 47 binned 2026-12-14): a new song lives in a temporary place until its first Save, which works as Save As; untitled songs never saved are cleaned up. *Change of mind, M.* export.md / recovery.md.
- *(built 2026-12-23, to playtest)* **A MIDI input indicator** showing incoming MIDI (#17). *Spec gap, S.*
- *(built 2026-12-23, to playtest)* **An empty Devices panel at the bottom can't be made taller** (sizes to its content; maximising it is odd). *Spec gap, S.*
- *(built 2026-12-23, to playtest)* **More workspace tabs than fit the bar** are reachable only by Ctrl+N or the View menu: overflow menu or scrolling (11.3d review). *Spec gap, S.*
- *(built 2026-12-23, to playtest)* **A docked Mixer below the Arrangement starts short**; Essentials at 1920×1080 on Porcelain squeezes the mixer until + Send overlaps M and S. Each view should report a real minimum (the Mixer and Devices do; the others keep a field wide and two rows high). *Spec gap, S.*
- *(built 2026-12-23, to playtest)* **Review the File, Edit and View menus as a whole.** *Spec gap, M.*
- *(built 2026-12-23, to playtest)* **Open Recent** in the File menu. *Spec gap, S.*
- **Every panel and side panel resizes by its edges** (Stephen, 2026-12-17, now a CLAUDE.md UI rule): go through every view for panels, side panels, lanes and tracks that can't be dragged wider or taller at their edge (the Notes panel's operations panel is 9.10's; the Devices panel, the Beat view's rows *(built 2026-12-23, to playtest)*, the Mixer's strips, the Browser), and fix each. *Spec gap, M.*
- *(built 2026-12-23, to playtest)* **A new MIDI track picks a MIDI input** (the first controller found; none when there is none), and **a way to rescan** for a keyboard plugged in or switched on later (a Refresh in the input menu, or found on its own) (9.4 playtest, 2026-12-16). *Spec gap, S–M.*

For 10.2:
- *(built 2026-12-23, to playtest)* **The Notes panel in the shipped workspaces** (Stephen, 2026-12-23): it isn't there for him; it should be easy to find wherever notes are written. *Spec gap, S.* docking.md. → push-2.md session D.
- **How Auto grid should feel** (Stephen, 2026-12-17: "our current auto follow the grid subdivision is a little weird, and I want to talk about how that should feel"): talk it through with him before changing it; custom grid divisions come in 9.12. *Change of mind?, S–M.*
- *(built 2026-12-23, to playtest)* **One clipboard for clips and points:** copied automation points live in the Arrangement view, lost on a song switch; once a lane was clicked, Paste only looks at points. *Spec gap, S.*
- *(built 2026-12-23, to playtest)* **Right-clicks:** Main's header doesn't select Main or offer *Show automation*; lane headers offer only the mode (no Hide, On). (A point's right-click already offers Reset, Cut, Copy, Duplicate, Delete since 9.4c; the order of a lane's right-click is 9.5's, built: point or segment, Paste and Clear lane, the lane's own, Grid.) *Spec gap, S.*
- *(built 2026-12-23, to playtest)* **The drag readout's width** is `size.rulerStep × 2`, cutting off long plugin values: measure the text. *Style drift, S.*
- *(built 2026-12-23, to playtest)* **A track whose shown lanes' devices are all deleted stays open** (A lit, no rows). *Bug, S.*
- *(built 2026-12-23, to playtest)* **Clicking a lane on Main selects Main**; clip Paste is then enabled but pastes nothing. *Bug, S.*
- *(built 2026-12-23, to playtest, in the Mixer's … menu)* **Add tracks and buses from the mixer**, not only the arrangement (9.0 playtest). *Spec gap, S.* mixer.md.
- *(built 2026-12-23, to playtest)* **Pitch and Chance show no numbers** while dragging a step: show semitones and percent while dragging and on hover. *Spec gap, S.* beat.md.
- *(built 2026-12-23, to playtest)* **New chance roll in the Beat view's Chance mode too**, not only the arrangement's clip menu. *Spec gap, S.* beat.md.
- *(built 2026-12-23, to playtest)* **A pasted beat clip brings its rows' samples** when the target has no row on that note (bookmarked). *Spec gap, S.* beat.md.
- *(built 2026-12-23, to playtest)* **Fade slope:** a drag sets the fade curve's shape, not only the fixed equal-power curve (a friend's look). *Spec gap, S.* editing.md.
- *(built 2026-12-23, to playtest)* **Clicking to set the playhead snaps to the grid**; Alt goes off-grid. *Spec gap, S.* editing.md.
- *(built 2026-12-23, to playtest)* **Play starts at a grid line, or exactly where it stopped** (an option). *Spec gap, S.*
- *(built 2026-12-23, to playtest)* **A click in the bar numbers snaps the playhead** (an option). *Spec gap, S.*
- *(built 2026-12-23, to playtest)* **Delete removes the selected track** when a track (not a clip) is selected (9.4 playtest, 2026-12-16). *Spec gap, S.*
- **Loop a clip's length:** → 9.18. one action sets the song's loop to the selected clip, from the arrangement, and from the Notes panel for the clip it shows (9.4 playtest). *Spec gap, S.*
- **Loop, rethought as one clean design** → 9.18. (Stephen, 2026-12-17): Ctrl+L turning a clip's own Loop on (Live's clip-view habit, clips.md) confuses him: he expects Ctrl+L to loop playback in the arrangement. Two things share the word "loop" today (the song's playback loop and a clip repeating its content), reached by different menus, keys and the Notes panel's brace. Rethink them together: what Ctrl+L does (likely the playback loop over the selection, as Live's arrangement and Pro Tools do), how a clip's repeat is switched and named so it doesn't read as the same thing, and fold in the item above and 14-look.md's "Repeat lines on looped clips". *Change of mind, M.* clips.md, timeline.md; with 10.3's shortcut rethink.
- *(built 2026-12-23, to playtest)* **Recording starts where the mouse clicked, off the grid, and its clip starts a bar early with a count-in** (9.4 playtest: a take began a hair after the old clip's start, leaving a sliver of it, and a bar before the playhead). Check against arrangement.md: the count-in shouldn't move the take, and the start should follow the playhead's snap (the item above). *Bug, S.*

For 10.3:
- *Designed 2026-12-26: [tools.md](../systems/tools.md), roadmap 22.2.* **Tools for every window that needs them, the Arrangement first** (Stephen, 2026-12-24): Notes has a real set of tools (Pointer, Draw, Split, Erase, Pitch line); no other panel has any. Give each window that needs them the tools that fit its work, on the same pattern: a tool row, tap or hold a key, a pointer of its own, options in Properties (CLAUDE.md "Tools work like Adobe's"). For the Arrangement, look at least at Split, Draw, Erase, Mute and Glue; then go through Audio, Beat, Session and the automation lanes and say for each which tools earn a place, or why none does. Needs its own research and spec before building, and one set of keys with the shortcut rethink below. The Notes survey and its unbuilt ideas are in midi-tools.md. *Spec gap, L.*
- **Rethink the shortcut language as a whole, once the core windows are built** (Stephen, 2026-12-15): consolidate the defaults into one consistent logic across every panel (the same key meaning the same kind of thing everywhere), choose carefully which keys are universal, and decide whether and how keys can differ per window. 10.3 builds the editor (the mechanism); this design pass waits until most core windows exist, so Checkpoint 3 places it (likely after [14](14-look.md)). Until then, keys stay as each spec drafts them. *Change of mind, M.*
- *(built, to playtest: F2, `edit.rename`; racks, sources and takes too)* **A rename key** for whatever is selected (a track, clip, section, marker), the same everywhere: F2 or Ctrl+R (9.4 playtest, 2026-12-16). *Spec gap, S.*
- *(built 2026-12-23, to playtest)* **Shortcut list in Settings** (9.0c playtest: he reached for it straight away). *M.*
- **Palette grouped by category** under collapsible headers once the list grows. *Taste, S.*
- **Keyboard access to the menu bar** (Alt+F / Alt+E style, or actions that open each menu). *S.*
- **MIDI mappings are per song**; a global controller map fits pillar 9 better. *Spec gap, M.*
- *(built 2026-12-23, to playtest)* **App preferences** are typed getters on `AppPropertyStorage` in `AudioEngine.h`, UI ones mixed in; kept in 9.S, revisit now that the shortcut editor adds many more. *Clean-up, S.*

For 10.4:
- **"Are we gonna recognise this plugin?"** (automation playtest notes): which plugin wasn't said (Analog Lab?). Ask when this step starts.

Timeline follow-ups from 9.3 (its review and playtest, 2026-12-15), not yet in a step:
- **Section defaults customisable in Settings**, including the colour each known name gets.. *Spec gap, M.* *(2026-12-23, session H: the length and numbered names are settings; the list of known names and their colours is left: it needs a list editor in Settings.)*
- **Drawing a section previews past the next section** and is trimmed only on release; a Ctrl-drag looks like a move until release. *Polish, S.* *(built 2026-12-23, to playtest, session H)*
- **The playhead line stops at the bar numbers**, not through the Sections, Markers and Tempo rows. *Look, S.* *(built 2026-12-23, to playtest, session H)*
- **Tempo and signature tags can't be selected** (no outline, no Delete), and flags and tags keep the plain cursor while automation points show the hand. *Consistency, S.* *(built 2026-12-23, to playtest, session H)*
- **Row menus' "Add … here" items aren't actions**, so they show no shortcut. *Consistency, S.* *(built 2026-12-23, to playtest, session H)*
- **An old x/8 song:** the transport keeps /8 when you change the top number; the ruler's list makes it /4. Pick one (decision 5 says x/8 comes with 15). *Consistency, S.* *(built 2026-12-23, to playtest, session H: the ruler's list keeps /8, as the transport does)*
- **The corner above the track headers is two stacked header blocks;** check it reads as one at 150% on every preset. *Look, audit.* *(built 2026-12-23, to playtest, session H)*
- Tidy: the three row-name switches into one table; the two near-identical tempo-add lambdas in Main.cpp. *Simplify pass.* *(built 2026-12-23, to playtest, session H)*
- **Select several sections and move them together.** *Spec gap, M.* *(built 2026-12-23, to playtest, session H)*
- **Jump to sections** as to markers: each section gives a marker, or keys of their own. *Spec gap, S–M.* *(built 2026-12-23, to playtest, session H: keys of their own, Shift+, and Shift+. DRAFT)*
- **A toggle for whether moving a section moves its music**; think through where it lives. *Spec gap, M.* *(built 2026-12-23, to playtest, session H)*
- **Optionally, a new section is 1 bar, named "Section N", with the rename field open.** *Spec gap, S.* *(built 2026-12-23, to playtest, session H: two settings; the rename field already opened)*
- **Section overlay in the arrangement** (optional): each section's colour, or faint alternating bands. *Spec gap, S–M.* *(built 2026-12-23, to playtest, session H)*
- **Marker guide lines down the arrangement**, toggleable and styled. *Spec gap, S.* *(built 2026-12-23, to playtest, session H)*
- **Grid zoomed out in odd time signatures (not urgent):** in 3/4, past one line per beat the grid goes to 2-beat lines, which sit off centre in the bar. Wanted as a rule for every odd signature (5/4, 7/4 too): keep one line per beat until there's only room for the bar lines. Check each signature at every zoom; Auto snap follows the same step (`gridBeats`, `src/engine/Grid.cpp`), and so does the triplet grid. *Spec gap, S.* *(built 2026-12-23, to playtest, session H)*

A Settings plan (Stephen, 2026-12-17; proposed as its own step before Checkpoint 3, or the checkpoint places it):
- *(built 2026-12-23, to playtest, push 2 session C)* **A deep dive on Settings:** what goes in it, how it's organised (by panel? by kind?), searched and shown, and the empty Options menu ("we have nothing in our options"). Today settings land wherever each step put them. Study how Ableton, Bitwig, Reaper, Blender and Adobe's apps organise preferences. *Spec gap, L.*

- **AirPods as input and output** (Stephen, 2026-12-24, low priority). *Built 2026-12-26, to playtest on his Mac with the AirPods:* **the crash** was JUCE's input-and-output device being closed by Core Audio's thread while Settings was replacing it (his crash report; not reproduced, as nothing here has Bluetooth); changes now reach it on the message thread only ([audio-engine.md](../systems/audio-engine.md) "Devices on the Mac"). **An input that can't open beside the output** says so, and the app stays on the devices that worked. *Left:* say which rates don't match, and show a Bluetooth device's delay (poor for playing or recording live). *Spec gap, S.*

### Health check, 26 December 2026 (away week, session 1)
What four read-only reviews of the code found that wasn't small enough to fix on the spot, most serious first. Drawing cost is in [14-look.md](14-look.md) "Health check". File names and lines are as of that day. **Placed 2026-12-26:** 1, 2, 3, 5, 6 and 10 are roadmap 22.1 (away week, 1b); 4 waits for the playtest gate; 7, 8, 9 and 11 to 13 are for a simplify session (away week 12 takes what fits).

**Can lose work**
1. *Fixed 2026-12-27 (recovery.md "Two versions of a song").* **The same song open twice:** two copies of the app, or two computers, can both save it; the last save wins without a word, and the first to close takes the other's crash protection with it. On a network folder the second also takes a live autosave for a crash's (Song.cpp, `isOpenElsewhere`). Say it's open elsewhere and offer to open a copy. *Bug, M.*
2. *Fixed 2026-12-27, the same way.* **An autosave always beats the song file,** even one saved later on another computer: opening shows the older work, and saving keeps it (Song.cpp, the constructor). Count saves in both files and ask when the song is the newer. *Bug, S.*
3. *Fixed 2026-12-27.* **A crashed song kept outside the usual folder isn't found at launch,** only when it's opened by hand (Main.cpp, `findUnfinished`'s folders). Look through the recent songs too. *Bug, S.*
4. **Edits made while recording with notes added live** still undo together with the take, and an audio take recorded beside them joins whatever step is open. *Bug, M.*
5. *Fixed 2026-12-27.* **Names a Mac allows and Windows doesn't** (`Kick 1/2?`, a trailing dot) in imported samples and Save As make a song that can't open whole on Windows (Sampler.cpp `importSample`, Save As). *Bug, S.*

**Sound**
6. *Fixed 2026-12-27.* **One broken sample from a plugin silences what follows it** until the song is reopened: an infinite value stays in the EQ, Compressor, Delay and the loudness meter. Clean it at each stock device's input. *Bug, S.*
7. **The Pitch device's work comes in lumps** (Effects.cpp, `align()`), so a small buffer could click with several of them. Measure first. *S/M.*
8. **The Limiter looks through its whole window again for every sample** (MixDevices.cpp). A running maximum does the same for a fraction. *S.*
9. **Plugins that aren't ours keep an old echo or a held note through a mute**, as ours did until today. *S.*

**One thing done two ways**
10. *Fixed 2026-12-27.* **Tooltips say *Ctrl* on the Mac** in nine places (TimelineRuler, AudioView, MixerView, NotesPortal, Portal, Actions, ArrangementView, BeatView, CurveLaneEditor). DockHost.cpp's `commandKey()` is right: share it. *Bug, S.*
11. **Four copies of the "type a name" window** beside `askForName` (Portal ×2, BeatView, GrooveButton). *S.*
12. **The ruler has a rename field of its own** beside `InlineName`. *M.*
13. **dB and kHz are written out in three places** (ClipRows, BrowserPanel, StatusBar), and the list of root notes in two (NoteAdjustmentTabs, NotesPortal). *S.*

**Found 2026-12-27 (session 4), not looked into**
14. ~~**The screenshot run crashes**~~ Fixed 2026-12-27 (session 5). It was a real fault: a stock device never let go of its controls when it was deleted, so deleting one and then pressing Play (or anything else that dropped a control still held) could close the app.
- **Arrangement, for its revisit** (Stephen, 2026-12-27):
  - Clicking on a clip selects it but leaves the edit cursor (the little highlight bar) where it was; only empty space or the bar numbers move it. He expects a click on a clip to move it too. *Change of mind (editing.md 12.4), S.*
  - **Split** on a clip's right-click menu. The action exists (Ctrl/Cmd+E, Properties' quick actions) but isn't there. Later the slice tool too. *Spec gap, S.*
  - Dragging a beat clip longer repeats it; he expected it might extend. Which is the default needs a look. *Taste, S.*
  - **Moving the playhead needs more than it has:** the narrow bar numbers are the only way with the mouse, and isn't enough. Study how other DAWs do it first (Stephen, 2026-12-27). *Spec gap, M.*
  - **Shortcuts on a Mac laptop:** *Home* isn't on the keyboard (it's Fn+Left) and nothing says so. Check every default that uses a key a MacBook lacks (Home, End, Page Up/Down, forward Delete), and show or bind a Mac one. *Bug, S.*
  - **The loop should take in what's selected** (Stephen, 2026-12-27, Mac): two clips picked by Shift-click, then by drag selection; Cmd+L and the Loop button tried. He wants turning the loop on to set the loop range to the selection, the Loop button included (today it works on the ruler's range only). By the code Cmd+L already covers all selected clips (`toLoop`, `src/Main.cpp`), so reproduce that. Selecting should work as in Notes. *Bug (Cmd+L, unconfirmed) and change of mind (the button), S.*
  - **The loop range's ends can't be dragged** (Stephen, 2026-12-27, Mac). By the code they should (`rulerDragAt`, `ArrangementViewMouse.cpp`, within `size.edgeGrab` of an end, in the bar numbers). Not reproduced. *Bug, S.*
  - **Hiding takes is hard to find** (Stephen, 2026-12-27): he asked for a toggle that already exists (the track header's **T**, and *Show takes* on the track's menu). Make it say what it does. *Taste, S.*
  - **Names too alike:** *Loop it* and *Repeat clips* on the same menu confuse. *Loop it* could be *Loop playback* (wherever it appears); check other near-alike names at the same time. *Taste, S.*
- **Computer keyboard as MIDI: the piano keys beep** (Stephen, 2026-12-27, Mac, minor). While it's on, the piano keys themselves (A W S E D F T G Y H U J K O L P) make the system's error beep. By the code they're taken as handled (`ComputerKeyboard::keyPressed`), so the cause is unknown; whether the notes still sound isn't noted. Mainly D and E (Stephen), which are also the Notes panel's *Draw* and *Erase* tool keys: look there first. No key should beep. He'd also like shortcuts (at least single-key ones) off while it's on. *Bug (the beep) and change of mind (the shortcuts), S.*
- **Recording with Loop on, and pickups** (Stephen, 2026-12-27): Rec should start at the top of the loop, not play from 0 and only record once the loop begins. If he does start before the loop, what's played there should be recorded too (a pickup). takes.md already has Rec starting at the loop's start, so this is a fault: he confirms Punch was off. Keeping the pickup is new. *Bug (not reproduced) and spec gap, M.*
- **Punch over existing audio leaves a hole** (Stephen, 2026-12-27, Mac): with Punch on, recording over audio appears to record nothing and leaves empty space where the old audio was. It starts two beats before the loop range and keeps nothing from the lead-in. Punch was off when he saw the Loop fault above. Not reproduced; check first that a take was really written, and that Undo brings the audio back. *Bug, loses audio, M.*

## Settings candidates
Reviews list what could be a setting here. **Triaged 2026-12-23** (push 2, session C, by "What earns a setting" in settings.md; DRAFT, Stephen can overrule any line). About 145 ideas: **2 built, 8 were settings already, 20 parked, about 115 dropped.** A dropped one comes back when somebody asks for it, not because a review thought of it.

New since the triage (push 2, session D's review): whether Properties start folded, and whether a preset opens its main panel with them (both are remembered, per workspace); following the playhead by page or smoothly. Session E: whether clicking a knob gives it the keys. Session F: how loud a new chain in a rack starts; whether *+ Modulation* adds to the track or the whole song.

New (push 2, session J's reviews): whether the pass shown in the Notes panel follows the playhead or stays on the first; how many marks show at once before only the selected notes' do (300); how soon a turned source is heard (ten times a second); how far a new connection goes at first (+25%); whether a cell copied to the arrangement goes on in its own time, as a jam's does.

New (graphics.md 6.1's review): one dark or light for every theme, instead of each theme's own; which accents *Adjust* offers.

**Built:** *When the app opens* (a new song, or the last one); *Added loops follow the song's tempo* (a sound that states its tempo).

**Were settings already, now all on the page:** playhead snapping (now in the Notes panel's ruler and lanes too, which disagreed), where Play starts, workspaces at launch, other clips' notes and their strength, the selection box, the tallest lane, the lanes a new clip opens with.

**Parked, with the step that decides:**
| Idea | Where it waits, and why |
|---|---|
| Session: launch point and launch mode of new cells; whether a scene stops tracks with nothing in it; dragging between grid and arrangement copies or moves; how many empty scenes show; whether tracks go back, and whether the loop plays, when a jam ends | [18-jam.md](18-jam.md): one decision about how the grid feels, better made by playing it |
| Devices: whether pictures show; whether a knob its Timing switch leaves out hides or greys; the EQ analyser on or off, and its fall, tilt and range | 14.0/14.1, which redraw the devices. The analyser is likely a switch on the EQ |
| How a track header is arranged | 14: a look, so a theme's or a layout's |
| Section names' defaults, and their colours | Timeline follow-ups above: needs an editor for a list, not a switch |
| Where songs are saved | When someone keeps songs elsewhere. Open and Save As now start where the last song was, which may be enough |
| One MIDI map for each keyboard | When a second controller turns up |
| The Guide opens by itself on first launch | With the first copy for the friend |
| Which Quick actions show, and their order | When their list is too long or misses one. It would be edited in Properties, not here |
| Notes added later join their clip's adjustments | The Notes panel's next playtest: which is right may be plain once tried |
| Lane heights kept between sessions | To *remember*, not to set: with the Notes panel's layout |

**Dropped:**
- **Remembered or better by default, so no setting:** what a dropped source starts with; whether a rack or *More* or a new adjustment starts folded, and which groups do; Properties open at first, its width and which adjustment tabs start open; the first values of the Draw tool's random velocities, Split's later pieces, velocity ramp, accent, Keep within and Humanize; the Guide across workspace tabs; the most the lanes or Adjustments may take of the panel; where the Notes panel's parts start; the computer keyboard's octave, velocity, its range and whether it's announced; whether a controller-less machine's tracks connect to it; how many recent songs show; whether an unsaved song goes to the bin; Main pinned in new songs.
- **Belongs to the clip, tool, source, device or file, where most can be set already:** a new LFO's speed and restart, the starting Steps pattern, whether Steps and Random restart; the Reverb's duck and shimmer; how far a Wavetable link reaches, a ceiling on resonance; a new fade's shape; Swing's range, the Groove's default name; Melodic or Percussive as the usual sound; a clip's *Play notes started before*; Stretch to's anchor, whether Loop it turns looping on; Chance on every clip; what bends do in a plugin that isn't MPE; whether slicing mutes the clip and how its pieces end; a bounce's tail, its source and its fader automation; the metres a pattern offers, a new variation as a copy or empty, where a row's channel sits and what it follows; whether Q uses the tab's options.
- **How the app works, the same for everyone:** the playhead's pull, how long a hold opens variants, drag distances, how fine Ctrl is and which way is more; how close notes count as a chord or on the line, the shortest note, the velocity Reset puts back; how early a note still counts, how short a take is thrown away, how much of a pass is a whole take, the crossfade between takes, which take plays after a loop, whether Rec in a loop makes takes; what a drag on empty space selects, and a separate edit cursor; whether a clip made longer covers the next; where Follow puts the playhead; how near a hit a marker takes it, whether hits show; the window live transpose starts with; whether a preview waits for the beat (its own switch covers it); how often the sample-rate question comes; what counts as silence at an export's end and how long it rings; where a stopped capture lands; whether switching a variation is an undo step; how a chord fits the scale; how far a bend may go, whether every tool shows pitch lines; whether stepping presets includes the stock ones; what a rack takes from several tracks, whether folding belongs to the song; whether two adjustments of a kind fold together, whose adjustments a selection shows, what a first tweak takes, whether pointing lights their notes; which places a knob can have, how many, whether a learnt note still sounds; how a part of another song comes in (bars, mute, tempo, automation, colour); whether the Audio panel follows the selection; other layouts for the computer keyboard.
- **A look, so a style in the theme:** the selection's contrast guard, a picked colour over a by-kind look, how faint the softest note is, lanes in the track's colour, how long a source's picture is, knobs that show modulation, header meters, the CPU readout. The Guide's text size is the UI scale's.
- **Decided before:** a click on empty grid doesn't move the playhead (Stephen). Updates come with Launch.cmd, not the app.

Polish from M9's full review (2026-12-16; bugs were fixed in M9, these are consistency and simplification, none urgent):
- *2026-12-23: the tests now run in six parts at once; none of those flakes showed in this work, so nothing new is known.* **Rendering tests fail now and then on CI:** the cause isn't known. Run 50241005630 (9.13): on macOS, BeatTest's "a click on beats 1-4 sounds on the right samples" got four onsets in the wrong places; the rerun of the same code passed. Run 50202713813 (a docs-only commit): on Windows, TransportTest's clicks from beat 3 came 2,816 samples late (11 blocks of 256), although that test calls `applyTempoMap` (timeline.md "The flaky click test", so that fix isn't the whole answer); on macOS, a Sampler test rendered silence. Find out whether only the test renders drop or delay blocks, or playback can too. *Bug, M.* Do it first in the next simplify session, or sooner if CI keeps failing.
- **One Grid item everywhere:** the Notes lanes' right-clicks have a *Grid* submenu, the arrangement's automation lanes list the grid items flat; pick one. *Consistency, S.* *(built 2026-12-23, to playtest, session H)*
- **The Groove section's buttons as its own actions** (Commit, From this clip, as Fixed length is in Length), removing most of NoteOperations' Groove special cases and GrooveButton's two flags (`onOpen`, `listsAmounts`). Needs a one-line spec tweak. *Simplify, S–M.* *(2026-12-23, session H: left for a simplify session, a refactor with a spec change and no change you can see)*
- **The Notes ruler's clip trims use `trimmedStart`/`trimmedEnd`** (engine/Song.h), as the arrangement's do; its own limits differ at the start today. *Simplify, S.* *(built 2026-12-23, to playtest, session H)*
- **The pen step's name in 3/4 and 6/8:** the pen readout (`LaneStack.cpp`, beside the mouse) assumes 4-beat bars. *Bug, S.* *(2026-12-23, session H: checked, the readout names note values, which don't depend on the metre; nothing to fix)*
- **Reach:** an action (and key) to open the Quantize section; *Step width* also in Tool ▸ Pen shape; *Play notes started before the clip* on clips selected in the arrangement, as Loop is. *Reach, S each.* *(2026-12-23, session H: Quantize... is already an action (no key yet: the shortcut rethink); there is no Tool ▸ Pen shape menu any more, Step width is in Properties; early notes on selected clips built)*
- **Shared systems:** add the time selection (`NoteSpan`/`SpanPin`; 12.4 and punch will take it) to docs/systems/README.md; the tool button's menu mark as a convention for every tool row (`ToolButton` is private to NotesView.cpp today). *Docs and a move, S.* *(built 2026-12-23, to playtest, session H)*
- **A time selection re-catches notes by time after a change**, so Quantize or Humanize on it can change which notes are selected; check in the playtest, then decide. *Open, S.* *(2026-12-23, session H: on the playtest list)*
- **Reach:** the Devices panel's *+ Modulation* and its *Macro* have no named action, so no key and no search. *Reach, S.* (2026-12-24, session G)

## Open questions
- None waiting on Stephen.
