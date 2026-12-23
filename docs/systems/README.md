# System specs

One file per system. Name: `<system>.md`, matching the roadmap step. Claude drafts it from the pitch and the decisions (see CLAUDE.md "Staying on vision"); Stephen marks it up until a stranger could build from it. Required sections:

1. **Purpose**: who needs it and what goes wrong without it, in plain words.
2. **Pillars served**: which `pitch.md` pillars, and any it strains.
3. **Prior art**: research shaped by the subject, not a fixed list of programs: which products are rated best and used most for this feature, DAWs or not; what users praise and complain about in the leaders (threads where users list what they love are good input: Reddit can't be fetched, so Stephen pastes them); what makes the feature work at its most basic, so nothing core is missed for flashy extras; a proper write-up of each leader; then our two users' own DAWs (Pro Tools; Ableton and FL Studio) and relevant standards. Behaviour only (CLAUDE.md "Legal"). What we borrow, what we don't, and why; what the user should be able to change (pillar 9). As many searches as the subject needs, written down so the next session doesn't redo them. Keep the sources.
4. **Behaviour**: what the user sees, hears and does; settings and what is customisable.
5. **Connections**: for each thing it adds, its answer to every shared system below (or why it doesn't apply).
6. **Not covered**: known gaps and later work.
7. **Tests**: what is automated, what is the playtest.

Mark taste items `DRAFT`.

## Shared systems: what every new feature plugs into
The one list that spec *Connections* sections, the reviewer's lenses and the consistency sweep all check against. When a system becomes something every later feature must use, the step that builds it adds a line here in the same commit (CLAUDE.md workflow 5); the simplify session checks nothing is missing (workflow 6).

| Shared system | Every feature must answer | Spec |
|---|---|---|
| Named actions | Is each command an action, in the right focus scope, with a menu or right-click home? (It is then in the palette and Settings ▸ Keys and MIDI by itself.) Does something with a name answer `edit.rename`? Do its keys come from `Actions::shortcutOf`, never written out? | actions.md |
| Styles | Does everything drawn take a style group (or a new named style) and theme tokens? | theme-engine.md |
| Undo | Does each edit undo in one step? | editing.md |
| Saving | Is its state in the right place (song, app settings, workspace, or nowhere), and does it round-trip and open in older songs? | portability.md, docking.md |
| Focus and selection | Does it select like the other panels, and do Delete / Copy / Paste / Select all reach it? | actions.md, docking.md |
| Parameters | Is each value the user can turn a parameter (so MIDI learn, and later automation and modulation, reach it)? Does anything picked "by touching a control" use `ControlLearn` (Devices.h: Automate a control, a card's +)? | devices.md |
| Routing and solo | Does its sound follow mute, solo and routing, and appear in export? | mixer.md, export.md |
| Automation | Can each value it adds be automated (a parameter shows *Show automation*, and its control the automated mark), and does what it draws over time sit on a lane? | automation.md |
| Song timeline | Does what it places in time (clips, points, notes, ranges) stay on its bar when the tempo or signature changes (`EditTimecodeRemapperSnapshot`), move with a section when sections are reordered or copied (`moveSection`; a clip kept but not playing, such as a take, goes in `keptClips` in Timeline.cpp), and offer a section as a range where a range is picked (loop, export, later punch)? | timeline.md |
| Operations with amounts | In the Notes panel: is it a layer on the clip's notes, live, resettable and removable, each change one undo step (properties-portal.md "Adjustments as layers"; the core `src/engine/NoteLayers`, its tabs `src/ui/NoteAdjustments`, shown by the shell `src/ui/Portal`: a window describes its tabs as `PortalTab`s and the shell draws them)? Code that writes a clip's notes goes through `ClipNotes`, or calls `updateNotes` after, so the layers work again; one that can't be undone from under them calls `makeAllPermanent` first. In the Beat view: is it an `OperationCard`, which previews from the notes as they were, with Apply and Discard? | properties-portal.md, midi-tools.md |
| Clip playback | Does anything that changes what a MIDI clip plays (groove, chance, release, controller ramps, Pitch) go through `playbackSequence` (src/engine/Clips.h), so playback, MIDI export and the arrangement's drawing of what plays agree? | midi-tools.md, beat.md |
| Properties portal (replaces "Panel menu" from 9.12) | Does each option it adds have a row in its window's *Properties* portal: in **Tool** (the code's Now) if it belongs to a tool, a selection or a moment, else in the window's settings under where it's saved (Clip / Song / View); an amount-changing operation as an **adjustment**? Is a number a field, a drawable choice of 2–6 an icon row, a rare option under *More*? Does a value with two natural units offer both (note values or ms), and can its number be typed? The panel's ... menu holds only container things and *Show properties* (`PanelMenu::addPanelMenu`; `hasProperties` gives its header the Properties button); the right-click holds actions on what's under the mouse. **The shell is `src/ui/Portal`:** a window hands it a `PortalDescription` (Now blocks, settings groups, `PortalTab`s of `PortalRow`s: switch, slider with a typed value and a unit switch, chooser, typed field, buttons, custom; a length with units is a `TimeValue`, src/engine/TimeValue.h) and never draws rows itself; ids have no spaces (they're saved as space-joined lists). | properties-portal.md, docking.md |
| Tools and options | Does a new tool follow Adobe's pattern: an icon button in the tool row, its own themed pointer (`pointerFor`, NotesView), its options in the portal's Now (`NoteToolOptions` and `describeNow`, NotesPortal.cpp, are the pattern; rows are made with `src/ui/PortalRows`), variants on hold only (`ToolButton::onVariants`), never a right-click menu? | midi-tools.md |
| Curve lanes | Does a value drawn over time use `CurveLane` (src/engine/Automation.h: points, curves, shapes, copy and paste) and the shared `CurveLaneEditor` (src/ui: the painter, the bend handle and every point gesture), so it looks and behaves like automation and controller lanes? | automation.md, midi-tools.md |
| Parts inside a panel | Does a part of a panel that can move, fold or resize (a tool row, a lane stack, Properties) use `InnerLayoutOwner` (Panel.h, saved with the workspace) and `InnerDock` (the drag), so it docks and is remembered as the Notes panel's are? | properties-portal.md, docking.md |
| Several selected tracks | Does a command or button on a track act on `Selection::tracksFor` (all the selected ones), and does an output change go through `routeTo`? | tracks.md |
| Takes and recording | Does anything that starts or stops recording go through `Recorder` (src/engine/Recorder.h), so passes, punch and overdub work; and does a new kind of clip work in a take lane? | takes.md |
| Modulation | Is a value the user can turn a parameter shown by `Knob` or with `showParameterMenu`, so sources reach it, and does anything that shows or stores where it is set read `baseNormalised` / `baseText` (src/engine/Modulation.h), not the current value? | modulation.md |
| Pitch lines on notes | Does anything that cuts, joins, copies or makes notes carry `Note::line`, and does a new instrument bend per channel (`ChannelBends`, `VoiceBend`)? | note-lines.md |
| Parts of another song | Does a new property that points at another track or item, or at a file, come across in `bringTracks` (src/engine/SongParts.cpp: `renumber`, `Files`)? Is nothing of ours in a song's state called `id`, or typed as one of Tracktion's own items (`RACK`, `TRACK`, `PLUGIN`)? It numbers those itself. | song-parts.md |
| Sounds beside the song | Does something play in time with the song but outside it (a preview)? It asks `BeatClock` (src/engine/Transport.h), never Tracktion's own stream clock, which is a block out |
| Session cells | Does code that lists or edits a track's clips mean the timeline's (`track.getClips()`), or a selected clip that may be a cell (`isCell`, src/engine/Session.h)? An editor of one clip takes its playhead from `playheadIn` |
| Time and pitch | Does anything that reads, draws, cuts or copies an audio clip go through `src/engine/ClipTime.h` (its tempo, transpose, markers; `filePieces` for which part of the file plays) and draw it with `drawSound` (src/ui/ClipPicture.h)? | time-and-pitch.md |
| Racks | Does anything that lists, moves or adds a track's devices go through `insertDevice` / `moveDevices` and keep each device in its rack (src/engine/Racks.h)? | racks.md |
| Rendering to a file | Does anything that writes audio from the song (export, freeze, bounce, later resampling) use `RenderBatch` / `Exporter` (src/engine/Export.h) and `render` in Main.cpp, so sends, keys, cancelling and the progress window work? | export.md, bounce.md |
| Time ranges | Does a command in the arrangement act on `Selection::getRange` when there is one? | editing.md |
| In-app guide | Does the guide (`resources/help/guide.md`) say what this adds or changes, in plain words, naming commands as `{action.id}`? A new panel needs a section (tested). | help.md |
| Mac | Does it work on both OSes, with OS code only in `src/platform/`? | build.md |

