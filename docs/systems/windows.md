# Views in their own windows, one refresh model (roadmap 7.6)

Status: **Draft by Claude**, 2026-12-03, per decisions.md "Pace". Shortcuts and window defaults are DRAFT.

**Replaced in part (11.3c, 2026-12-10):** the *Windows* half (*Open in window*, `ViewWindow`, the `windowed` set) is gone and deleted from this file: [docking.md](docking.md) replaced it, where a view in its own window is one case of popping a panel out (`PopOutWindow`). The *One refresh model* half stays as written.

Two foundations the director asked for (decisions.md, "M7 starts with foundations"): any view can live in its own window, by one mechanism, so a second monitor holds the Beat view or the mixer while the arrangement stays in the main window; and every view learns about song changes the same way, instead of each one polling or listening in its own style.

## What Stephen will notice
- **Nothing looks different.** The refresh model is plumbing: what Stephen notices is that every view updates the moment anything changes, wherever the change came from (another view, another window, undo), and that views out of sight cost nothing.

## Technical design

### One refresh model
- **`SongWatcher`** (`src/ui/SongWatcher.{h,cpp}`), one per `Session`, owned beside `Selection`:
  - listens to `edit.state` (one `ValueTree::Listener` for the whole song) and coalesces every change into one `songChanged()` call per message-loop pass (`juce::AsyncUpdater`);
  - runs one 60 Hz timer (the display's rate, so the arrangement's playhead stays smooth; it replaces that view's VBlank callback) and calls `frame()` on its listeners: meters, playhead, step lights, anything that moves while playing;
  - `SongWatcher::Listener { virtual void songChanged() {} virtual void frame() {} }`. A view that isn't showing returns from `frame()` at once (the mixer still counts integrated loudness first, which must run while it's hidden). Every listener gets `songChanged()`, so a view never shows stale data when it appears. `flush()` delivers a pending one at once (tests).
  - `Selection` listens too: `songChanged()` drops selected things that went away.
- **Selection** stays the session's `ChangeBroadcaster`: what's selected is not the song.
- The transport bar refreshes on `frame()`; the routing matrix repaints on `songChanged()`.
- A loop change is a song change, so the arrangement relays out on it (coalesced to once a pass) rather than repainting only the ruler; cheap enough not to special-case.
- **Rule:** views don't start their own timers or add their own listeners on the edit's state. `ArrangementView` and `MixerView` split their work: structure (and the mixer strips' outputs and sends, which walk the routing graph) on `songChanged()`, playhead or meters and values on `frame()`. `BeatView` and `DevicePanel` have one `refresh()` (rows or cards for what's there, then their values, the step light and knobs) run on both, because their values can change without the song's state changing (MIDI learn, the playing step); a device card's sidechain picker, which walks the routing graph, follows `songChanged()` only. A component inside a view (a knob, a strip) is refreshed by its view, not by its own timer.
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
