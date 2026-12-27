# Settings

Status: **DRAFT**, 2026-12-23 (push 2, session C; drafted by Claude while Stephen is away). Taste items are marked DRAFT.

## Purpose
A setting used to land wherever the step that needed it put it: a typed getter here, a hand-made row there, a catch-all called "Preferences". Nobody could search them, see what they had changed, or put one back, and over a hundred ideas for more had no home. Now **each setting is declared once**, and the page, its search, its *changed* marks, *Reset* and the panels' own rows all come from that.

## Pillars served
9 (what you can change is data, and everything can be reached) and 1 (one clear page). It strains 1 if the list grows without care, so see "What earns a setting".

## Prior art
- **VS Code** (the model for the mechanism): a setting is declared as data (id, type, default, description), and the editor is built from the declarations. Search covers names and descriptions. A changed setting has a coloured bar at its left edge, `@modified` lists only those, and each has *Reset* in a gear menu that shows on hover. An extension's settings get a heading of their own. **Borrowed:** all of it, but with *Reset* in plain sight on a changed row and *Changed* as a button, since nobody guesses a gear or a typed filter.
- **Ableton Live** (the friend's): tabs by what they control (Display & Input, Theme & Colors, Audio, Link Tempo & MIDI, File & Folder, Library, Plug-Ins, Record Warp & Launch), split finer in 12 than in 11. Changes apply at once; there is no OK button. Live has no reset short of moving `Preferences.cfg` away, which also loses the audio and MIDI setup. **Borrowed:** groups named by what they control, changes at once. **Not:** the reset.
- **Bitwig:** settings are pages of the Dashboard (Behavior, Audio, Controllers, Synchronization, Shortcuts), beside projects and packages. "Behavior" is a catch-all, which we avoid.
- **Reaper:** a deep tree with several hundred options and a search field. It's the usual example of too many: Cubase users asking Steinberg for a search box call Reaper's page "way too many options".
- **Cubase:** the same request (a search field in Preferences) has been raised again and again for years. Search is the feature people miss most.
- **Blender:** sections down the left, a search field at the top (Ctrl+F) that filters sections and lights the matching ones, changes saved by themselves, *Load Factory Preferences* apart from the startup file, *Revert to Saved*. **Borrowed:** the list at the left, search over everything, a reset that says what it leaves alone.
- **Premiere:** categories down the left; a reset is keys held at launch, with a choice of what to reset (preferences, caches, layouts). **Borrowed:** separate things reset separately.
- **Pro Tools** (Stephen's): tabs by task (Display, Operation, Editing, Mixing and so on). Resetting means deleting files ("trashing prefs"), common enough that people sell and give away tools for it, and I/O settings go with them. **Learned:** a reset must never cost the audio setup.
- **FL Studio** (the friend's): F10 opens System settings (the program's: MIDI, audio, general, file) and Project settings (saved in the song) in one window. **Learned:** say plainly which is which. We keep a song's settings out of this page: they're in each panel's *Properties*.

**What the user should be able to change:** everything declared here, by hand in `Settings.xml` too, since each is stored under a readable name.

Sources: [VS Code settings](https://code.visualstudio.com/docs/configure/settings), [VS Code contribution points](https://code.visualstudio.com/api/references/contribution-points), [Live 12 manual](https://www.ableton.com/en/live-manual/12/first-steps/), [resetting Live](https://help.ableton.com/hc/en-us/articles/209070609), [Bitwig's Dashboard](https://www.bitwig.com/userguide/latest/the_dashboard/), [Steinberg forum: a search box for Settings](https://forums.steinberg.net/t/please-add-search-box-to-the-settings-window/1015936), [Blender preferences](https://docs.blender.org/manual/en/4.0/editors/preferences/introduction.html), [resetting Premiere](https://helpx.adobe.com/premiere-pro/using/reset-preferences.html), [trashing Pro Tools preferences](https://www.sweetwater.com/sweetcare/articles/how-do-i-trash-my-pro-tools-preferences), [FL Studio options](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/envsettings.htm).

## Behaviour
### The page
- **Settings** (Ctrl+comma, Options ▸ Settings, the status strip) opens floating as before (docking.md). A **list of groups** runs down the left; the chosen one shows at the right. The groups (DRAFT order): **Audio, Playback, Opening and saving, Notes, Beats, Sounds, Plugins, Appearance, Keys and MIDI**. There is no "General" or "Preferences".
- A group holds its settings, and what else belongs there: Audio the device and its latency, Sounds the sample folders, Plugins the plugin list. Appearance holds its two settings and, under them, the Look panel's page (graphics.md); Keys and MIDI is a page of its own. The list's edge drags.
- The status strip opens it on Audio, which is what the strip shows.
- **A setting is a row:** its name, its control (a switch, a list, or a number that slides and can be typed), and under them one line on what it does. One that depends on another (*Other clips' strength*) is grey while that one is off.
- Changes apply at once and are saved by themselves. They aren't undo steps: Ctrl+Z is the song's.
- **A line along the bottom says** that these are yours, the same in every song, and that a song's own settings are in each panel's Properties.
- The page opens on the group you had last.

### Search and Changed
- The **search field** above the list has the keys when Settings opens. It looks through every setting in every group: its name, its group, what it does, its choices, and extra words people might use for it (*click, metronome, jump*). Every word typed must be found somewhere; groups where a name has it come first. Matches show under their group's name, with *Open* to go to the whole group.
- The device, plugins, sample folders, themes and shortcuts aren't settings in this sense, but typing *interface*, *VST*, *samples*, *theme* or *shortcut* shows what their group holds, with *Open*.
- **Changed** (a button beside the search) shows only what differs from its default, wherever it is, and its button counts them. It and the search work together. One you reset stays in view until you look again, so you can change your mind.
- **Esc** in the field clears it; when it's empty, Esc closes Settings.

### Changed marks and Reset
- A changed setting has a bar in the accent colour at its left edge and a **Reset** button on its row. A right-click on a row has *Reset* too, naming the default ("Reset to Return to where Play began").
- **Reset all** shows in *Changed*. It asks first, and says that your audio device, plugins, sample folders, theme, shortcuts, MIDI map and workspaces stay as they are. (Shortcuts have their own reset, and so do themes and workspaces.)
- A reset forgets the saved value, so a better default in a later version reaches you.

### What earns a setting
The rule that keeps this page short (decisions.md "Values are settings by default"). Before declaring one, in order:
1. **Can the app get it right by itself,** or by remembering what you did last? Then do that, with no setting.
2. **Does it belong to a tool, a clip, a device or the song?** Then it goes in Properties or on the device, saved there.
3. **Is it a look?** Then it's a style in the theme.
4. **Do two people really want it different every day?** Then it's a setting. "Someone might" isn't enough: park it until someone asks.

## How it works
- **`src/engine/AppSettings.h`** is the list; `src/ui/SettingRows` draws it, `src/ui/SettingsPage` is the page. One declaration makes a setting:
  ```cpp
  inline const AppSetting<bool> playheadSnaps { { .id = "playheadSnaps", .group = playback, .name = "Clicks in the bar numbers land on the grid",
                                               .help = "Alt-click always puts it exactly where you click.", .words = "snap ruler" }, true };
  ```
  `id` is its key in `Settings.xml` and never changes. The type gives its control: `bool` a switch; an enum a list (`.choices`, in the enum's order); a number a slider from `.min` to `.max`, or a list if it has `.choices`. `.under` names the switch it depends on. The order in the file is the order on the page.
- **`src/engine/Settings.h`** has the types and `AppPropertyStorage`, which reads and writes `Settings.xml`: `storage.get (settings::playheadSnaps)`, `storage.set (…, false)`, `storage.isChanged (…)`, `storage.reset (…)`. A value that's out of range or no longer exists reads as the nearest allowed number, or as the default.
- **Whoever caches a value watches it:** `SettingsWatcher` calls back when one of the settings it names changes, whoever changed it, so the page, a panel's Properties and a menu always agree. Code that reads the setting when it needs it needs no watcher.
- **In a Properties panel:** `settingRow (storage, settings::x, "notes.view.x")` (`src/ui/PortalRows`) is the row, built from the same declaration (`.shortName` where the panel's heading already says the rest).
- **Not settings:** *what the app remembers* (window size, open song list, strip width, a panel's open tabs, tools' options) stays as named getters and `getPortalState` on `AppPropertyStorage`; *documents with an editor of their own* (theme, shortcuts, MIDI map, sample folders, workspaces, the audio device) stay with it. Neither shows in *Changed* or is touched by *Reset all*.
- **Older files:** every id is the key that was already in use, with values written the same way, so an old `Settings.xml` opens as it was. The Notes panel's View options were one block of text (`portal.notes.viewOptions`); at the first launch each becomes its own setting and the block goes.

## Connections
- **Named actions:** `options.settings`, `options.keys`; actions that switch a setting (`beat.showNotes`, `transport.stopReturns`…) write the same declaration. **Properties portal:** `settingRow`. **Styles:** `settings/section` for cards, `settings/changed` for the bar; rows use the theme's own controls and text styles. **Undo:** none, on purpose. **Saving:** `Settings.xml`, never the song. **Focus:** the search field has the keys on opening; Tab goes through the rows. **In-app guide:** its Settings section. **Mac:** nothing of its own. **Held keys, parameters, routing, automation, timeline, playback, takes, modulation, rendering:** they don't apply; a setting isn't part of the song's sound. One that changes what a command does must not change how an existing song plays or exports.

## Not covered
- Settings per workspace or per song (a song's own are in Properties).
- Taking settings to another computer; copying the settings folder works today.
- Settings in the command palette. DRAFT: not now; the search is one key away.
- The Appearance page's insides (theme-engine.md).

## Tests
- **Automated** (`tests/SettingsTest.cpp`): a `Settings.xml` from before opens with every value kept, the Notes panel's block included, and only once; every declaration is sound (one id each, a group the page has, a name and help, a default within its range); values out of range; changed, reset and reset all, which leaves everything else alone; the watcher; search finds by name, words, choices and group. A source rule: no code reads or writes a setting's key by hand.
- **Playtest:** find *Stop* by typing "stop"; change two things, press *Changed*, reset one, then all; the audio device is still there.
