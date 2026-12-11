# Docking panels and workspaces (roadmap 11.3a–11.3e)

Status: **Approved by Stephen, 2026-12-10**, with his answers to the taste items folded in (decisions.md 2026-12-10 "Docking: tabs are live workspaces, presets are saved layouts"). Values still marked DRAFT (icons, sizes, shipped preset contents, the bar's default place) are buildable defaults he'll judge at the playtest. Builds on [theme-adoption.md](theme-adoption.md) section 3 (`Panel`, `Workspace` tree), and replaces the window half of [windows.md](windows.md): *Open in window* becomes one case of floating (below). windows.md's refresh model (`SongWatcher`) stays as written.

## Purpose
Today the main window is one fixed arrangement: transport on top, the browser beside one view, the devices below, and the Arrangement, Mixer and Beat views take turns in the middle. Stephen can't see the mixer and the arrangement together without a second OS window, can't give the Beat view the big area while he programs drums, and every pop-up (Settings, Routing) is an OS window that falls behind the DAW when he clicks it. His friend, coming from Ableton and FL, expects to shape the screen to the job.

This system lets either of them put any panel anywhere (beside, above, as a tab of another, floating inside the app, or out on a second monitor), collapse what they don't need, and save the result as a named workspace they switch to with one key. Without it, every panel built after this (the notes editor in M8, automation lanes in M9, device panels in M10) would be placed by hand-written layout code and retrofitted later.

## Pillars served
- **1 (Sleek, modern UI):** "Dockable panels and saved workspaces (Beatmaking, Tracking, Mixing, Mastering)" is named in the pillar.
- **9 (User-customizable over hard-coded):** layouts and workspaces are user data files; shipped workspaces are a starting preset (decisions.md 2026-11-21 "Customization is data, not code").
- **5 and 6** indirectly: Arrangement, Mixer and Beat side by side instead of one at a time.

## Prior art
Behaviour only (CLAUDE.md "Legal"). Searches run 2026-12-09; sources at the end of this section.

| Product | What it does | Borrow? |
| --- | --- | --- |
| **After Effects / Premiere / Illustrator** (Stephen's named model) | Every tool is a panel. Drag a panel by its tab; while dragging, **drop zones** highlight: the centre of a panel groups it as a tab, its edges dock it beside, the window's outer edges dock full-length. Undock to a floating window from the panel menu. A **workspace** is a named layout; changes to it persist automatically, *Reset to Saved Layout* goes back, *Save Changes to this Workspace* and *Save as New Workspace* commit. A workspace bar lists them. Illustrator collapses panel stacks to icons. Maximise a panel with the backtick key. | **Yes**, as the core model: drop zones, tab groups, auto-kept changes with Reset and Save, a workspace bar, collapse, maximise. Adobe users report *Reset* not restoring floating panels reliably: our reset replaces the whole tree from the file, floats included, and a test covers it. |
| **Pro Tools** (Stephen's training) | Fixed Edit and Mix windows plus floating ones. **Window Configurations**, numbered 1–99, store which windows are open and where; recalled from the numeric keypad (`.` number `*`), with undo of the last recall. | **Yes**: numbered layouts recalled by one key, which is what the backlog's "Ctrl+1–9 like RPG hotbars" asks for. Not the 99 slots or keypad syntax: nine is enough for a home studio. |
| **Reaper** | A **docker** holds windows as tabs at the window's edges; **Screensets** save which windows are open, their place and size, and arrange-view zoom; load and save each by an assignable key. | **Yes**: a workspace saves panel placement only, not zoom or scroll (those belong to the view). Reaper's docker-only-at-edges is less flexible than Adobe's tree; not borrowed. |
| **Bitwig Studio** | Views (Arrange, Mix, Edit) plus side panels (browser, inspector, devices) toggled in or out at fixed places; **display profiles** spread the views across one, two or three monitors. | **Partly**: one-click "put this view on the second monitor" is our *Pop out*. Its fixed panel slots are less than Stephen asked for. |
| **Ableton Live** (the friend's reference) | No docking: a fixed main window with toggleable browser, detail and info areas, and a second window for Arrangement or Session. | **Its restraint**: the default workspace must look as calm as Live's single window, with docking available, never required. |
| **FL Studio** (the friend's other reference) | Playlist, Channel Rack, Piano Roll and Mixer are floating windows inside the main window that **snap** to each other and to edges (Alt to stop snapping); some detach to OS windows; *View ▸ Into workspace* pulls lost windows back on screen. | **Yes**: snapping for floats, Alt to stop it; floats and pop-outs that end up off every screen come back onto the main one. |
| **Logic Pro** | Screensets recalled with the number keys, lockable. | Confirms number-key recall; locking is *Not covered* for now. |

Not borrowed anywhere: per-song layouts (Pro Tools stores window configurations in the session). Our layouts are the user's, the same in every song, because the two users swap songs and shouldn't swap screens.

What the user can change (pillar 9): every panel's place, size, tab group and collapsed state; which panels are open; the workspaces, their names and order (and so which one Ctrl+N recalls); snapping on or off. Workspace files are plain JSON in the user's settings folder.

Sources: [Premiere Pro workspaces](https://learn.adobe.com/premiere-pro/using/workspaces.html), [After Effects workspaces, panels and viewers](https://helpx.adobe.com/ca/after-effects/desktop/get-started/get-familiar-with-the-interface/workspaces-panels-viewers.html), [Adobe community: Reset to Saved Layout and floating panels](https://community.adobe.com/t5/premiere-pro-discussions/faq-how-to-solve-issues-related-to-undocked-panels-in-premiere-pro-v14-5/td-p/11529321?page=1), [Sound On Sound: Using Window Configurations](https://www.soundonsound.com/techniques/using-window-configurations), [Avid Pro Tools Shortcuts 2025.10](https://resources.avid.com/SupportFiles/PT/Pro_Tools_Shortcuts_2025.10.pdf), [Cockos wiki: Screensets/Layouts](https://www.cockos.com/wiki/index.php/Screensets_Layouts), [Cockos wiki: Docker](https://www.cockos.com/wiki/index.php/Docker), [Bitwig user guide](https://bitwig.com/userguide/latest/a_musical_swiss_army_knife), [FL Studio manual: interface basics](https://www.image-line.com/support/flstudio_online_manual/html/basics_interface.htm), [FL Studio View menu](https://www.image-line.com/support/FLHelp/html/menu_view.htm), [Logic Pro screensets](https://help.apple.com/logicpro/mac/10.4.5/en.lproj/lgcp9bbbcb23.html).

## What Stephen will notice

### Panels
- **The panels:** Transport, Arrangement, Mixer, Beat, Devices, Sounds (the browser), Routing and Settings. Later systems add theirs (notes editor, automation) by registering a panel id; nothing else changes. The menu bar (with the workspace tabs at its right, below) and status strip are the window's own edges, not panels: they never move.
- **Each panel has one instance.** Opening the Mixer while it's already open brings it forward (selects its tab, expands it, raises its float or window); it never makes a second mixer.
- **Header:** the panel's name, a collapse chevron, a panel menu (⋯) and a close ✕ (DRAFT icons, from the icon system when it exists). Transport has no visible header; a thin grip on its left edge does the same job (DRAFT). With no header to show tabs, it's never in a tab group: nothing joins it as a tab, and it joins none (playtest 2026-12-10: the Mixer dropped there vanished). The panel menu holds: *Float*, *Pop out to window*, *Dock back* (when floating), *Collapse*, *Maximise*, *Close*.
- **Header type:** titles and tabs take their font and row height from the window's theme, not the panel's zone, so a group's tab strip keeps its size whichever panel shows (playtest 2026-12-10, Console 70). Tabs use the theme's `button` text (smaller than titles).
- **Focus:** the panel last clicked is the focused one (clicking a tab focuses the panel it shows); its header shows it with the theme's `accent` as a thin line (DRAFT). The Edit actions go to the focused panel's handler (actions.md, 9.0c): Delete in the Beat view clears the selected row's steps, not clips. At start the Arrangement has focus; opening a clip focuses the Notes panel or Beat view it shows.

### Dragging and docking
- **Drag a panel by its header (or a tab by its tab).** A drag starts only after the pointer moves 6 px (DRAFT), so a click on a header never moves anything.
- While dragging, the panel under the pointer shows its **drop box**, the shape of the panel: its middle two-thirds each way, split into a centre (the box's middle half each way: join as a tab) and four sides cut by the box's diagonals (dock beside, taking half its room, DRAFT), as Premiere's drop zones do. The ring around the box is "anywhere else", so a drop there floats. (Replaces 11.3b's compass of small square tiles: Stephen found tiles that didn't match the panels' shapes misleading, playtest 2026-12-10.)
- **The gap between two docked panels** catches the pointer a row wide (DRAFT): hovering it highlights the gap, and dropping there puts the panel between the two, as a new child of the split they share (not a split of either), taking a share of the room like the others that grow; its neighbours keep their sizes. Every meeting of two panels is one, resizable or not. Between the transport and the panels below, say.
- **The window's edges** are bands half a row deep (DRAFT), faintly outlined while dragging: they dock full-length along that edge.
- The zone under the pointer fills, and the place the panel would land fills with a translucent `accent` preview (DRAFT look). A pill by the pointer says where, by name: *Below Arrangement*, *Tab with Mixer*, *Between Transport and Devices*, *Along the window's left edge*, *Float*, with *(can't go here)* when refused (second playtest: "Transport" meant nothing until it was named on screen; the transport bar has no header, so its name shows only here). Over the dragged panel's own tab group, its sibling tabs stand in as the target, so a tab can split off beside them.
- **Drop on a zone:** the panel docks there. **Drop anywhere else inside the main window:** it floats there, as big as it was but at most half the docking area each way (DRAFT), never under its minimum. **Drop with the pointer outside the main window:** it pops out to its own window there (Stephen 2026-12-10: the drag counts as asking). **Esc** while dragging cancels.
- A drop that would squeeze any panel under its minimum size is refused: that zone shows greyed out and dropping there does nothing.
- **Dividers** between docked panels are draggable to resize; the pointer shows a resize cursor. Double-click a divider to give the two panels their default sizes back. This replaces the browser's own drag edge (browser.md): Sounds is sized like any panel.
- When a panel leaves a split, its neighbours take its room; a split left with one child disappears; a tab group left with one panel becomes that panel.

### Tab groups
- **Panel tabs** (9.0, the `tab` style, DRAFT look; second playtest: "Arrangement / Beat / Mixer look like buttons or toggles"): the tabs not selected sit back in a recessed strip (the `inset` material by default); the selected one is a gap in that strip, outlined on its top and sides, so it reads as the front of the panel below, as a browser's or Ableton's and Bitwig's selected tab joins its pane. The **focus line** (an accent line showing which panel the keys go to) tops the selected tab while its group has focus, and underlines a lone panel's title; it's no longer a line the width of the header. Right-click a tab ▸ Style panel tabs to change the strip's surface, the outline and the line's width (0 hides it).
- **Workspace tabs** (9.0d): the Arrange / Essentials / Mixing … tabs at the top right are drawn in the same `tab` style (`paintTabStrip`, the `window/tab` element), so both kinds of tab read alike: the current workspace opens into the window below, the others sit back. They have no focus line (DRAFT: the workspace has no keyboard focus of its own). Right-click a workspace tab: its menu, plus Style panel tabs.
- A tab group shows its panels' names as tabs along its header; the selected one is shown. Click a tab to switch, drag a tab to move just that panel, drag the group's empty header space to move the whole group.
- The default workspace puts Arrangement, Mixer and Beat in one tab group, so out of the box the app looks and works as today; the view buttons in the transport go, because the tabs replace them.

### Collapse and maximise
- **Collapse** (chevron, or double-click the header): a panel in a column shrinks to its header; one in a row shrinks to a narrow vertical strip with its name turned sideways (Illustrator's icon strip, DRAFT). Click it again to expand. A collapsed panel keeps its place and remembers its size.
- **Maximise** (panel menu, or **Tab**, a toggle, on the focused panel; Stephen 2026-12-10): the panel fills the whole area between menu bar and status strip; Tab again or Esc puts everything back. Nothing in the layout changes. Starting a drag, picking another tab of its group, popping it out, switching workspace or closing the song puts it back first. While a text field has keyboard focus, Tab stays the text field's (it moves focus as usual).

### Floating
- **A floating panel** sits inside the main window, above the docked panels, with the theme's float shadow. It's dragged by its header (it moves with the pointer and stays where it's let go, outside the window it pops out; hold **Ctrl** (Cmd on macOS) and the drop zones show, so letting go on one docks it, DRAFT: a float moved freely would otherwise dock whenever its header crossed a panel's box; Esc puts it back where it started), resized from its edges and corners, and **snaps** to the window's edges and other panels' edges within 8 px (DRAFT); hold **Alt** while dragging to stop snapping. Clicking a float brings it to the front. Floats stay inside the main window: resizing the window pulls them back inside.
- **Glass on a float blurs the real panels behind it**, not an imitation of the background (backlog, 2026-12-09). (Step 11.3e.)
- **Dock back:** drag a float onto a drop zone holding Ctrl, or *Dock back* in its panel menu returns it to where it was docked last.
- **A float is outlined** a line wide in the theme's `edge` colour, with a tight, light drop shadow, so it stands out from the panels under it on themes whose panels share its colour (playtest 2026-12-10, Graphite; the faint text colour tried first read too bright). Both are the theme's `parts.float` (outline colour, shadow size, offset and darkness, DRAFT defaults 8 / 2 / 0.3), and the shadow follows the Shadows setting. The outline is drawn inside the panel's own pixels, so at 125 or 150 % no side loses a pixel to the clip (it did: the bottom and right looked thinner).
- **Moving a float says how to dock it:** a pill by the pointer reads "Hold Ctrl to dock" (Cmd on macOS) while a float moves without it (a pop-out's own window would hide it) (second playtest: nobody would find Ctrl otherwise; DRAFT, a better teacher may follow).

### Popping out (second monitor)
- **Pop out to window** (panel menu, **Ctrl+Shift+W** on the focused panel, as *Open in window* is today) moves a panel into a window of its own; drag it to the second monitor. **No OS frame** (Stephen 2026-12-10: no inherited borders or minimise/close buttons): the window is just the panel, its header is the title bar (drag it to move the window; drag it over the main window holding Ctrl and the drop zones show, so it docks directly; meanwhile, only while Ctrl is held, the window turns half see-through over the main window so the zones under it show, DRAFT; let go anywhere but a zone and it stays a window there), its ✕ docks the panel back where it was, and its edges and corners resize it. It still appears as its own window to the OS, so it can sit on another monitor. Closing it docks the panel back.
- A popped-out window shows its slice of the one screen-space background, as all windows do now (theme-adoption.md 11.15). Its glass imitates the background, since it can't see the app behind it.
- **Lost windows come back:** a float or pop-out whose saved place isn't on any connected display (the laptop without the second monitor) opens centred on the main window's display instead. *View ▸ Bring all panels on screen* does the same on demand (FL's *Into workspace*).

### Closing and reopening
- **Close ✕** removes a panel from the layout. It's reopened from the **View** menu, which lists every panel (ticked when open); reopening puts it back where it was last docked if that place still exists, else floats it centred. Picking a ticked panel that shows closes it; one ticked but a hidden tab comes forward (second playtest).
- **The app opens maximised** the first time (second playtest: floats can't leave the main window, so it should have the whole screen), and after that **where it was left**: its size, place and maximised state when the app closed (an app preference, 9.0; a screen that's gone puts it back on one that's there). The theme's window size is where un-maximising goes the first time. Snapshot runs (the audit) fill a 1920×1080 screen at the display's scaling, then shoot each workspace again filling a 2560×1440 one. (9.0 bug fix: fitting the window on screen used to move a maximised window, whose frame hangs past the screen edge by design, which un-maximised it.)
- **Shortcuts to panels** (DRAFT): Ctrl+B stays the browser (Sounds). The others have no default keys (Ctrl+1–9 move to workspaces, below); they're assignable in 11.2.
- **Settings** opens as a floating panel inside the main window (never an OS window unless popped out), centred (Ctrl+,), wider than other floats by default and above them (Stephen 2026-12-10). Esc or ✕ closes it. It only floats or pops out: dragging it shows no drop zones, nothing joins it as a tab, it has no *Dock back*, its pop-out's ✕ closes it, and a layout that would dock it (an older one, or a place it once had) floats it centred instead (playtest 2026-12-10). **Routing** opens the same way but docks like any panel. **Plugin editors stay OS windows** (see *Not covered*).
- Settings is `SettingsPage` and Routing `RoutingMatrix` (`src/ui/`), each in a `Panel`; `SettingsWindow` and `RoutingWindow` are gone. Settings belongs to the app, Routing to the song (it goes with it, like the other song panels). Esc closes whichever of the two is the front float.
- The **browser's automatic show/hide for sample work** (browser.md, decisions.md 2026-12-02) keeps working: "shown" now means "open in the layout"; when it auto-shows and has no place in the current workspace, it docks at the left (DRAFT).

### Workspaces and presets
Two things, kept apart (Stephen 2026-12-10):
- A **workspace** is a tab on the workspace bar: a live layout (the tree of docked panels, the floats with their places, popped-out windows with their screen places, which panels are collapsed, which tab is selected in each group). **Changes stick automatically**: dragging, resizing or collapsing changes the current workspace, and the change survives switching away and restarting the app.
- A **preset** is a saved layout in a library. Shipped presets come with the app; the user saves their own. A preset is loaded *into a new workspace tab*, so loading one never wipes the layout you're in.

A workspace never holds song state (selection, zoom, scroll, which track's devices show): those belong to the views and stay as they are when you switch.

- **The workspace bar** sits at the right of the menu row, right-aligned (playtest 2026-12-10: three full-width bars was too many; the menus use only the row's left end). It isn't a panel: it doesn't move or close. Tried first, as a panel: the right end of the transport row (at 150% on a 1920 px screen it squeezed the transport's buttons to "..."), then a row of its own under the transport. One tab per workspace, the current one highlighted, a **+** at the end. **Ctrl+1 … Ctrl+9** switch to the first nine tabs, like a hotbar. Switching is instant: no animation (DRAFT).
- **+** opens the preset list: pick one to open it as a new tab (named after the preset), or *Copy of this workspace*.
- **A tab's right-click menu:**
  - **Reset to "Mixing"**: back to the preset the tab was made from (greyed out for a copy whose preset was deleted).
  - **Save as preset…**: asks a name; the current layout joins the preset list. Saving under an existing user preset's name asks to replace it.
  - **Rename…, Duplicate, Close tab** (the last tab can't be closed), and drag tabs to reorder (order sets the Ctrl+N slot).
- **Presets** are managed from the bottom of the + list: *Rename preset…*, *Delete preset…*, *Restore shipped presets*.
- **Shipped presets are never overwritten** (as with theme presets, decisions.md 2026-12-03): saving under a shipped preset's name makes the user's own preset of that name, which wins; *Restore shipped presets* removes those.
- **The app opens with the tabs it closed with**, each with its kept changes, on the tab that was current. **First launch** opens one tab per shipped preset, in order.
- **Shipped presets (DRAFT taste)**, in order (Stephen 2026-12-10: Arrange, an Essentials screen with everything core, Mastering; plus the pitch's four, less Tracking, which was Mixing with Devices as a tab: playtest 2026-12-10):
  1. **Arrange**: Transport on top; Sounds at the left; a tab group of Arrangement (selected) and Mixer; Devices below. Beat is closed (playtest 2026-12-10); it opens docked at the right of the Arrangement.
  2. **Essentials**: every core panel on one screen, nothing tabbed. Transport on top; Sounds at the left; Arrangement in the middle (the largest); Beat at the right of it; Mixer below the Arrangement and Beat; Devices at the bottom.
  3. **Mixing**: Transport; Arrangement across the top third; Mixer below it taking the rest; Devices at the bottom, collapsed; Sounds closed.
  4. **Beatmaking**: Transport; Sounds at the left; Beat on top (half the height), Arrangement below it; Devices at the bottom; Mixer a tab beside Arrangement.
  5. **Mastering**: Transport; Arrangement across the top half; Devices below at full height (the chain shows whichever track is selected; select Main to see the mastering chain); Mixer a tab beside Devices; Sounds closed.
  
  A **Session** preset (Arrange's counterpart for the clip-launch grid, Ableton's Arrangement/Session pair) is added when the grid exists (Milestone 20).

### What doesn't change
- Every view draws, scrolls and edits as before; only who places it changes.
- The song file holds no layout (pillar 8: two users, one song, their own screens).

## Technical design

### The layout tree (`Workspace`, data)
`src/ui/Workspace.{h,cpp}` grows from 11.13's read-only tree into the editable model. It knows no components, only panel ids, so it's tested without a window.
- **Nodes:** `split` (direction row or column, children), `tabs` (panel ids, selected index), `panel` (one id). A docked panel always sits in a `tabs` node of one or more; a one-panel `tabs` node draws as a plain panel header.
- **Sizes:** each child of a split has a `size` in logical px (at 100% UI scale) and a `grow` flag. `grow` children share what fixed ones leave, in proportion to their `size`. Dragging a divider between two `grow` children moves size between them; between a fixed and a `grow` child it changes the fixed one. Panels whose size comes from their content (Transport's height, Devices when empty: theme-adoption.md 11.13) report a measured size that overrides `size` along that axis and have no divider there.
- **Per panel:** `collapsed`, and its **last docked place** for *Dock back* and reopening: the neighbour it sat beside (a panel id, and how many levels above that panel's group the neighbour node was, so a panel that ran along a whole split comes back along it), the side, and its size and `grow` then. A tab remembers its group (side *centre*). Panel ids, not tree paths, because ids survive other panels moving.
- **Floats:** a list, front to back, of `{ node, bounds relative to the main window's content area, in logical px }`. A float's node is one tab group (one panel or several as tabs): dropping onto a float's panel offers only its centre zone (join as a tab), never a split inside the float.
- **Pop-outs:** a list of `{ node, screen bounds }`, the node one tab group as for floats. Screen bounds are logical px, so they hold no machine names or paths; whether the display is still there is judged by where the bounds fall on today's displays (below), so no display id is stored.
- **Operations** (pure functions on the tree, each returning the new tree or refusing): `dock (panel, target, side)`, `addTab (panel, target)`, `float (panel, bounds)`, `popOut (panel, bounds)`, `close (panel)`, `reopen (panel)`, `resize (divider, delta)`, `collapse (panel, bool)`, `select (tabs, index)`. Each normalises: empty splits and groups vanish, a one-child split collapses into its child, a panel id appears exactly once across docked, floating and popped-out parts.
- **Minimum sizes** come from each panel (`Panel::minimumSize()`: its content's minimum plus insets and header). A drop or a divider drag that would break one is refused; on a window resize, `grow` children shrink first, then fixed ones proportionally, then panels collapse from the last in tree order (DRAFT rule) so nothing draws below its minimum.

### Panels and the host
- **`Panel`** (existing) gains the header controls (chevron, ⋯, ✕, tabs when it heads a group), header drag, and `minimumSize()`. A registry (inside `DockHost`: `setPanel (id, panel)`) maps ids to the `Panel` objects: the session's (Arrangement, Mixer, Beat, Devices, Transport, Routing) and the app's (Sounds, Settings). Panels for song views are recreated with each song, as now; the registry rebinds ids, so the layout survives opening another song.
- **`DockHost`** (`src/ui/DockHost.{h,cpp}`), the main window's content between menu bar and status strip, replaces `MainComponent::resized`'s layout and the `shownView` / `windowed` bookkeeping. It lays out the docked tree (11.13's `layOut`, extended to tab groups, collapse and dividers), places floats above it in order, owns the drag (drop-zone overlay, preview, the commit as one tree operation) and the divider drags.
- **`PopOutWindow`** replaces `ViewWindow`: a top-level window **without the OS title bar or frame** (JUCE `DocumentWindow` with no native title bar and no title bar of its own, or a plain desktop `Component` with `windowHasDropShadow`), holding one tab group. The panel header drags the window (`ComponentDragger` on the top-level), a `ResizableBorderComponent` resizes it, the header's ✕ docks its panels back. It paints its slice of the screen-space background like `ThemedWindow`. Keyboard shortcuts reach the command manager from it, as `ViewWindow`'s do now. On macOS and Windows it must still show in the OS's window list (Alt+Tab, Mission Control) so it can't be lost.
- **Moving a panel** between host, float and window reparents its existing `Panel` component; nothing is recreated, so a view keeps its scroll, zoom and any drag-free state.
- **Glass over the docked panels** (11.3e): a float with a glass material samples a snapshot of what's under it (the `DockHost`'s docked layer, rendered without floats), at the theme engine's blur resolution. The snapshot is refreshed at most 30 times a second (DRAFT) while a glass float shows, and covers only the part under the floats. (JUCE has no "a component repainted" signal, so it isn't refreshed only on change; it's remade each tick.) The glass finds it through `GlassUnder` (`theme/RenderCaches.h`), an interface the theme layer looks for in a component's parents, so `Material` knows nothing of docking. It must keep the frame budgets in theme-engine.md (decisions.md 2026-12-09: while playing ≤ 4 ms, a whole-window repaint ≤ 16.7 ms); if it can't, the float's glass falls back to the background imitation it uses today and the audit's `frames.txt` says so for that preset. The test is the snapshot's own cost: a running average over 2 ms (half the playing budget, DRAFT), judged from the tenth snapshot on (the first are cold), falls back for the rest of the session. The snapshot starts from the background's own blurred glass level (painting the background into it would re-render the whole field at the snapshot's scale), then the docked panels, saturated and blurred as the theme's glass asks. This is the one place panels are buffered as an image (decisions.md 2026-12-09 set that aside for stale-image risk): it's blurred, and at most a tick old.

### Files
- **Presets** are JSON files in the app's settings folder, `layouts/presets/<name>.json` (their own folder, so no name can clash with `workspaces.json`), one per user preset, holding its name and layout. Shipped presets are built in (in code as data, like stock themes) and never written.
- **Workspaces** (the open tabs) are one file, `layouts/workspaces.json`: the tabs in bar order, each with its name, the preset it came from and its live layout, and which tab is current. Written on every layout change, debounced (DRAFT: 1 s after the last change) and on quit, with the same temp-file-and-rename write the song uses.
- A file names panels by id; an id the app doesn't know (a panel from a later version, or one removed) is skipped and kept in the file untouched, so opening an older or newer layout never loses it (as missing plugins keep their settings, pillar 8). A panel the file doesn't mention stays closed, except that a workspace with no docked panels at all opens Arrange's. A missing or unreadable `workspaces.json` opens the first-launch tabs.
- Files hold no machine paths. Pop-out places are screen coordinates, kept as saved while a display holds their top-left and centre (the header, the handle to move them, is reachable), else centred on the main window's display.
- `--settings <folder>` (the isolated folder used by the audit and by GUI checks) keeps workspaces too, so tests and audits never touch Stephen's layouts.

### Commands
- Removed: *Arrangement / Mixer / Beat* as view switches on Ctrl+1–3 (they become *Show panel* commands without default keys), *Open in window* (becomes *Pop out to window*, same key).
- Added (the workspace ones in a *Workspaces* submenu at the bottom of the View menu, the tabs listed by name first; second playtest: the list could get long): *Workspace 1…9* (Ctrl+1…9), *New workspace from preset…*, *Reset workspace to its preset*, *Save workspace as preset…*, *Close workspace*, *Bring all panels on screen*, *Maximise panel* (Tab, a toggle), *Pop out panel* (Ctrl+Shift+W), *Show panel: <name>* for each panel, *Close panel*. All are named actions, so 11.1's palette and 11.2's editor pick them up.

## Not covered
- **Plugin editors as panels.** Third-party plugin editors are native OS views; inside the main window they draw over every JUCE float and can't be blurred or clipped. They stay OS windows (PluginWindow). Revisit only if a plugin host technique for embedding them cleanly turns up.
- **Two of the same panel** (two arrangements at different zooms, two mixers). One instance each.
- **Per-song layouts.** Layouts are the user's, never the song's.
- **Locking the layout** against accidental drags (Logic's locked screensets). The 6 px drag threshold should be enough; add a lock if playtests say otherwise.
- **Undo of layout changes.** Song undo (Ctrl+Z) never touches the layout; *Reset workspace* is the way back.
- **Animated transitions** between workspaces.
- **Panels inside the arrangement** (an inspector strip on the left of the tracks, Bitwig-style) and placeable visualizers: panels register through the same registry later (ux-backlog "Everything on screen is open").
- **Touch and pen.**

## Tests
- **Tree operations** (`tests/WorkspaceTest.cpp`, no window): dock left/right/top/bottom of a panel and of the root; add as tab; move the last panel out of a group and out of a split (both normalise away); float and dock back to the last place; close and reopen to the last place, and to a float when that place is gone; each panel id appears exactly once after any sequence of 1,000 random operations.
- **Sizes:** a window resize keeps fixed sizes and shares the rest by `grow` proportion; shrinking below the sum of minimums collapses panels in the stated order; a refused drop leaves the tree unchanged.
- **Divider drag:** moving the divider between a fixed and a `grow` panel changes only the fixed size; double-click restores defaults.
- **Files:** every shipped workspace round-trips through JSON unchanged; an unknown panel id survives load and save; a file with no docked panels opens Arrange's tree; a pop-out saved on a display that no longer exists loads centred on the main display; no file contains a backslash, drive letter or the user's login name (as portability.md's checks).
- **Workspaces and presets:** a layout change survives writing and reading `workspaces.json`; opening a preset adds a tab and leaves the current one untouched; *Save as preset* under a shipped preset's name makes a user preset that wins, and *Restore shipped* removes it; *Reset* after floating and popping out panels restores the preset's tree exactly, floats and pop-outs included (Adobe's known reset bug); Ctrl+N maps to the Nth tab after a reorder; the last tab can't be closed; first launch opens the five shipped presets as tabs.
- **Song change:** opening another song keeps the layout; the Arrangement panel in a pop-out is the new song's.
- **Source rule:** `Main.cpp` no longer lays out panels by hand (no `setBounds` on a `Panel` outside `DockHost` and `PopOutWindow`).
- **Drop zones** (no window): a panel's box, centre and four sides at their edges and corners; the edge bands; docking between two panels lands in their common split, and is refused for the same group or a moving panel.
- **Audit:** `tools/audit.ps1` shoots every shipped preset in Graphite and two other presets at 150% (plus Settings floating over the Arrange workspace), and `frames.txt` includes a float with glass over the arrangement while playing.

## Steps
- **11.3a** The editable layout tree and files: node kinds, sizes, collapse, normalisation, JSON, the registry, `DockHost` laying out today's default as the Arrange workspace with Arrangement / Mixer / Beat as one tab group; dividers drag; collapse; Show panel / Close panel from the View menu. Tests above for operations, sizes and files.
- **11.3b** Drag and dock: header and tab dragging, drop zones and preview, refused drops, maximise.
- **11.3c** Floating and popping out: in-app floats with snapping and z-order, frameless `PopOutWindow` replacing `ViewWindow` (windows.md's window half deleted), off-screen recovery.
- **11.3d** Workspaces and presets: the bar (a panel), Ctrl+1–9, changes kept automatically, new tab from preset, Reset to preset, Save as preset, rename / duplicate / close / reorder tabs, preset management, the six shipped presets.
- **11.3e** Pop-ups as panels: Settings and Routing become panels that open floating; glass on floats blurs the docked panels behind, within the frame budget.

**Done when:** all tests pass and CI is green on Windows and macOS; the audit shows every shipped preset whole on every preset at 150%; Stephen's playtest (below) finds nothing that feels stuck or lost.

## Playtest (Stephen)
- Switch through the five workspace tabs with Ctrl+1–5. Each appears at once; the song plays on without a glitch.
- In Arrange, drag the Mixer tab onto the bottom of the Arrangement's drop box: both visible. Drag Devices into the gap between the transport and the panels below: it docks there, full width. Resize the divider. Collapse the Devices. Restart the app: the same layout.
- Float the Beat panel over the arrangement (drop it on the ring around a box); drag it near an edge (it snaps), hold Alt (it doesn't), hold Ctrl (the drop zones show). On a glass theme, the arrangement shows blurred through it.
- Pop the Mixer out to the second monitor, record a take with its meters there, close it: it docks back.
- Open Settings: it floats over the app and doesn't fall behind when you click the arrangement. Esc closes it.
- *Reset* the workspace to its preset: everything, floats and pop-outs included, goes back. Save one as a preset, open it in a new tab with +.
- Click the arrangement, press Tab: it fills the window; Tab again: back.
- Judge the workspace tabs at the right of the menu row, and the drop boxes' look.
- Second playtest (2026-12-10): the app opens maximised; dragging says where it lands by name; moving a float says "Hold Ctrl to dock"; a float's outline is even on all four sides and its shadow is tight and light; View ▸ a ticked panel closes it; View ▸ Workspaces is a submenu; in Console 70 the Arrangement and Mixer tabs sit in the same place.

## Taste items: Stephen's answers (2026-12-10)
1. **Shipped presets:** Arrange, Essentials (every core panel on one screen) and Mastering are wanted; a Session preset comes with the clip grid. The pitch's Beatmaking, Tracking and Mixing ship too. (Tracking dropped after the first playtest, decisions.md 2026-12-10.) Contents stay DRAFT until he sees them.
2. **Ctrl+1–9 for workspaces:** yes.
3. **Where the workspace bar sits:** undecided until he sees it; it's a movable panel, so any place can be changed (pillar 9).
4. **Dragging out of the main window pops out:** yes.
5. **Changes stick automatically:** yes; layouts can be saved as presets and loaded into new tabs.
6. **Header look:** fine as drafted; judged at the playtest.
7. **Settings floats inside the app**, not an OS window with its frame and buttons. Pop-out windows lose the OS frame too.
8. **Maximise is Tab** (a toggle), not backtick.
