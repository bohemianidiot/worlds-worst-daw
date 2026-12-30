# Workspaces: what ships, and how you pick and keep them

Status: **DRAFT, built** (specced 2026-12-26, built 2026-12-29 by away week session 11; roadmap 22.5). It replaces the "Shipped presets" list and "Notes where notes are written" in [docking.md](docking.md), which still says how panels dock, float and save. Names, contents and sizes are taste.

## Purpose
Stephen: the presets are cluttered, and leave out things added since (2026-12-26). In the app's own screenshots at his screen's size (1080p at 150%, about 1,280 by 720 points):
- **Arrange** shows one whole track. Half the window is Devices beside an empty Notes panel.
- **Essentials** shows seven panels, and less than one track.
- **Mixing** gives a third of the window to an arrangement one track tall, and its faders barely move.
- **Mastering** shows whichever track is picked, not Main.
- There's **nothing for recording,** though punch, takes and monitoring have come since Tracking was dropped (2026-12-10).

The cause is one habit: a panel for everything you might want, all at once.

## Pillars served
1 (workspaces are live layouts), 9 (all of it can be changed, and presets make that unnecessary), 6 and 4 (a place to record, a place for beats).

## Prior art
How Premiere, Live, Bitwig, Logic and others dock is in [docking.md](docking.md). For what ships:
- **Bitwig:** three views, *Arrange*, *Mix* and *Edit*, each with one thing in the middle and the panels that fit it. Beside them, **display profiles**: *Single Display (Large)*, *(Small)*, *Tablet*, six for more screens. The layout fits the job and the screen, separately.
- **Live:** one detail area at the bottom shows the clip or the track's devices; Shift+Tab swaps them. Live 12 can stack both.
- **Blender:** workspaces are named for jobs; new ones come from a list of templates by kind; you duplicate, reorder or delete them, but never the last.
- **Premiere:** its users' complaint is layouts that don't stay: panels regrouped in new projects, resets that hold only for a while, and a 2026 redesign that scattered controls and gave no way back.

**Borrowed:** one main thing per workspace; one detail area at the bottom; a layout for small screens and one for large; templates by job with a picture. **Avoided:** changing a layout someone already has.

Sources: [Bitwig: views and display profiles](https://www.bitwig.com/userguide/latest/a_musical_swiss_army_knife), [Live 12 manual: Clip View](https://www.ableton.com/de/live-manual/12/clip-view/), [Live 12 shortcuts](https://www.ableton.com/en/live-manual/12/live-keyboard-shortcuts/), [Blender: workspaces](https://docs.blender.org/manual/en/4.3/interface/window_system/workspaces.html) (read through a search), Adobe's forum: [panels reset](https://community.adobe.com/bug-reports-728/project-bin-panels-keep-resetting-positions-1642085), [the redesign](https://community.adobe.com/questions-105/the-redesign-of-panels-in-premiere-v-27-has-made-workflows-slower-less-intuitive-than-before-1655305).

## Behaviour
### Three rules for a shipped workspace
1. **One main panel** gets at least half the window. At most two others beside Transport.
2. **One editor area** along the bottom, a group of tabs: *Devices*, *Notes*, *Audio*. Not side by side unless the window is large.
3. **Everything else is one key or tab away,** never squeezed in.

### The editor area follows what you pick
Pick a MIDI clip and *Notes* comes forward; an audio clip, *Audio*; a track or a device, *Devices*. That answers "I can't find Notes" (2026-12-23) without holding a place for it.
- It only switches tabs, and only where the tab showing is itself an editor, so nothing opens, closes or covers the arrangement. A tab you picked by hand stays until you pick another thing in the song.
- A setting: *Editors follow what you pick* (on, DRAFT). Double-click still opens the editor wherever it is.
- **Show editor** (`view.editor`, Shift+Tab, DRAFT) folds the area to its tabs, and back: every group showing an editor, and none that is showing something else.
- Clips going away (deleted, or a marker picked instead) are no pick, and nor is a clip being dragged.

### What ships
In this order, on Ctrl+1 to 6. **Small** is under 1,600 points wide or 880 tall; **Large** is the rest.

| Workspace | For | Small | Large adds |
|---|---|---|---|
| **Arrange** | Building the song | Sounds left; **Arrangement**, Mixer a tab behind it; editor below | Devices and Notes side by side; Properties open |
| **Recording** (new) | Tracking and comping | **Arrangement** the full width, Properties open (input, monitor); below, Mixer and Devices as tabs, folded | The Mixer open below |
| **Beatmaking** | Beats from sounds | Sounds left; **Beat** over the Arrangement, with Mixer and the editors as tabs beside the Arrangement | The editor area on its own below |
| **Session** | Jamming with clips | Sounds left; **Session**, with Arrangement and Mixer behind it; editor below | The Arrangement beside it |
| **Mixing** | Balance and effects | **Mixer** the full width, Arrangement and Routing behind it; Devices below, folded | The Arrangement above it |
| **Mastering** | Finishing | **Devices, held on Main**; Arrangement above; the Mixer's Main strip and loudness at the right | More height for the devices |

- **Essentials** moves from the tabs to the **+** list as *Everything*, for a large screen (DRAFT: Stephen asked for it on 2026-12-10; at his size it can't work).
- **Held on Main:** the Devices panel gets a pin in its header: *Stay on this track*. Mastering ships with it on Main. The pin is part of the layout (`inner`, like the Notes panel's parts) only for Main, which every song has; pinned to another track it belongs to the song that's open and isn't saved.
- The Beat view opens at the size of a 16-step bar and 8 rows without scrolling: a short panel gets smaller pads first, never under the theme's size.
- A small screen's Arrange starts with the Notes panel's lanes folded and its tools down the side, for an octave of keys. A small screen's Beatmaking has its bottom tabs 180 points deep.
- A mixer with no room for a whole strip shows Main alone (Mastering).
- The browser still shows itself only for sample work, or once you've shown it by hand (browser.md): a workspace's Sounds place is where it then opens. (DRAFT: the table below reads as if Sounds were always there.)

**Every panel there is, and where it lives** (nothing left out by accident; a test checks this table's list against the app's):

| Panel | In |
|---|---|
| Transport | all six |
| Arrangement | all six |
| Mixer | all six |
| Devices | all six |
| Notes, Audio | Arrange, Beatmaking, Session. Elsewhere a double-click docks them beside Devices |
| Sounds | Arrange, Beatmaking, Session; elsewhere Ctrl+B |
| Beat | Beatmaking. In others, a double-click on a beat clip docks it in the editor area |
| Session | Session |
| Routing | Mixing |
| Settings, Look, Guide | none: they open over or beside any workspace and never belong to one |

### Picking one
- The tabs stay where they are, at the right of the menu row, with Ctrl+1 to 9.
- **+** opens a list with a **small drawing of each layout**, made from the layout itself, its name and a line saying what it's for: the shipped ones, then yours, then *Copy of this workspace*.
- A new tab, or *Reset*, takes the small or large layout by the window's size at that moment. Resizing the window never swaps one for the other.

### Keeping one
As docking.md: changes stick by themselves, *Reset* goes back, *Save as preset* keeps your own. New:
- A tab that differs from its preset says so in its tooltip and offers *Reset to "Mixing"* and *Save as preset…*. **Save over "Mine"** updates a preset of yours from its tab.
- **Your open tabs are never rearranged by an update.** After this one, the status bar says once: *Workspaces have new layouts: right-click a tab ▸ Reset*. The new *Recording* is in the **+** list for anyone with tabs already.

**As built:** the pin is in the Devices header and its menu (`view.pinDevices`); showing a mixer strip's device lets it go, as does deleting its track. A tab's tooltip compares panels, places and sizes: the tab shown in a group, what's inside a panel, Sounds, Guide and Look don't count. A fresh start picks small or large by the screen, as the window has no size yet.

## Connections
Named actions: `view.editor`, the pin, *Save over*. Settings: *Editors follow what you pick*. Styles: the drawings in the list are an element. Saving: `workspaces.json` and presets read as before; *Essentials* tabs keep working and reset to *Everything*. Song: nothing about layouts goes in it. Guide: its workspace section is rewritten. Properties: opens in the main panel only where the table says.

## Not covered
Layouts for two screens (pop panels out; the tab remembers). Swapping small for large by itself. Hiding the tabs.

## Tests
- **At 1,280 by 720 points,** in Graphite and Porcelain, measured from the laid-out panels: *Arrange* shows at least three whole tracks at the default height with the editor open; Notes a whole octave; *Beatmaking* 16 steps by 8 rows; *Mixing* faders at least 120 points of travel. If one can't be met after session 10's room rule, write down by how much and why.
  - **Measured** (tests/WorkspaceFitTest.cpp): Graphite: 3 whole tracks, a whole octave, 16 steps by 8 rows, faders 240 points. Porcelain: **2 whole tracks, 64 points short of the third** (its taller transport and rounded tiles; the octave of Notes takes the rest), everything else met, faders 160.
- Every panel id is in the table above or listed as belonging to none.
- Picking a MIDI clip brings Notes forward in the editor area; not when the group shows the Arrangement; not with the setting off.
- Small and large chosen by size on opening and on Reset; an old `workspaces.json` with all six old tabs opens unchanged.
- Main's pin survives saving a layout and opening another song.
- *Playtest:* a day on each: which tab is never used?

## Steps
1. Small and large layouts, the six, *Everything*, and the measurements as tests.
2. The editor area: following, Show editor.
3. The Devices pin and Mastering.
4. The **+** list with drawings; the tooltip, *Save over*, the one-time notice.
