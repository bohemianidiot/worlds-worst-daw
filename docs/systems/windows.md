# Views in their own windows, one refresh model (roadmap 7.6)

Status: **Draft by Claude**, 2026-12-03, per decisions.md "Pace". Shortcuts and window defaults are DRAFT.

**Being replaced in part (2026-12-09):** the *Windows* half (*Open in window*, `ViewWindow`, the `windowed` set) is superseded by [docking.md](docking.md), where a view in its own window is one case of popping a panel out. It stays true until 11.3c deletes it. The *One refresh model* half stays as written.

Two foundations the director asked for (decisions.md, "M7 starts with foundations"): any view can live in its own window, by one mechanism, so a second monitor holds the Beat view or the mixer while the arrangement stays in the main window; and every view learns about song changes the same way, instead of each one polling or listening in its own style.

## What Stephen will notice
- **View ▸ Open in window** (**Ctrl+Shift+W**, DRAFT) moves the shown view into a window of its own. The main window shows the first view still docked (arrangement, mixer, Beat, in that order). One view always stays in the main window, so the command is off when only one is left. The Beat view is the case this is for: Beat in a window beside the arrangement, both playing the same song.
- **Close the window** (its close button) and the view returns to the main window and shows there.
- **Picking a windowed view** (View menu, its shortcut, or the transport bar's view buttons) brings its window to the front instead of docking it.
- A view's window keeps its place and size: reopening it, opening another song, or restarting the app puts it back where it was (per view, in the app's settings; DRAFT default: the main window's minimum size, centred).
- Which views are windowed carries across songs, like the shown view does: open another song and its Beat view opens in the window the last one had.
- Shortcuts work in every window: the menu bar's commands answer from a view's window too.
- A sound loaded from the browser (Enter or double-click) goes to the Beat view when it is shown or has a window, else to the arrangement when that's shown, as before. A Beat window also counts as sample work, so the browser shows itself for it.
- **Nothing else looks different.** The refresh model is plumbing: what Stephen notices is that every view updates the moment anything changes, wherever the change came from (another view, another window, undo), and that views out of sight cost nothing.

## Technical design

### Windows
- **`ViewWindow`** (`src/ui/ViewWindow.{h,cpp}`, a `ThemedWindow`): holds one view component it doesn't own (the `Session` owns every view, as now). Closing it hands the view back through `onClose`. Its bounds save to the app's settings as `window.<view>` (`getWindowStateAsString`), restored when it opens.
- **`MainComponent`** keeps `std::set<View> windowed` beside `shownView`, both across songs, and the open `ViewWindow`s (closed with the song, reopened for the next one's views). The *Open in window* command and `dock (view)` (the window's close button, run after the button handler returns) are the only two ways a view moves; `showView` brings a windowed view's window to front instead. `resized` lays out only docked views.
- Each window adds the command manager's key listener (`getKeyMappings`), so shortcuts reach the main window's command target from any window.
- No view knows whether it's windowed: each is a plain component sized by whoever holds it.

### One refresh model
- **`SongWatcher`** (`src/ui/SongWatcher.{h,cpp}`), one per `Session`, owned beside `Selection`:
  - listens to `edit.state` (one `ValueTree::Listener` for the whole song) and coalesces every change into one `songChanged()` call per message-loop pass (`juce::AsyncUpdater`);
  - runs one 60 Hz timer (the display's rate, so the arrangement's playhead stays smooth; it replaces that view's VBlank callback) and calls `frame()` on its listeners: meters, playhead, step lights, anything that moves while playing;
  - `SongWatcher::Listener { virtual void songChanged() {} virtual void frame() {} }`. A view that isn't showing returns from `frame()` at once (the mixer still counts integrated loudness first, which must run while it's hidden). Every listener gets `songChanged()`, so a view never shows stale data when it appears. `flush()` delivers a pending one at once (tests).
  - `Selection` listens too: `songChanged()` drops selected things that went away.
- **Selection** stays the session's `ChangeBroadcaster`: what's selected is not the song.
- Not moved yet (simplify session after M7): the transport bar's own VBlank readout and the routing window's 10 Hz poll.
- A loop change is a song change, so the arrangement relays out on it (coalesced to once a pass) rather than repainting only the ruler; cheap enough not to special-case.
- **Rule:** views don't start their own timers or add their own listeners on the edit's state. `ArrangementView` and `MixerView` split their work: structure on `songChanged()`, playhead or meters and values on `frame()`. `BeatView` and `DevicePanel` have one `refresh()` (rows or cards for what's there, then their values, the step light and knobs) run on both, because their values can change without the song's state changing (MIDI learn, the playing step). A component inside a view (a knob, a strip) is refreshed by its view, not by its own timer.
- Interactive state that a drag is changing (a knob being turned) isn't overwritten by `songChanged()`: the view skips the control under the mouse, as the knobs do now.

## Tests
- `SongWatcher`: two changes in one message-loop pass give one `songChanged()`; a change after that gives another; the playhead moving gives none and the loop changing gives one; a listener removed gets nothing.
- (Windows are checked by hand; see the playtest.)

## Steps
- **7.6** `SongWatcher` and every view moved onto it; `ViewWindow`, *Open in window* / dock, window bounds and windowed views remembered.

## Playtest (Stephen)
- Open the Beat view in its own window, drag it to the second screen, play: steps light in time while the arrangement's playhead moves.
- Edit a pattern in the Beat window: the arrangement's pattern clips redraw at once. Undo from the main window: the Beat window follows.
- Close the Beat window: it docks. Reopen it: same place. Restart the app: same place again.
