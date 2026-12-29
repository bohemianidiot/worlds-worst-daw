# Inbox

Where a note lands when nobody knows yet which milestone it belongs to. Triage ([process/triage.md](process/triage.md)) empties it at every handoff: each item moves to a milestone file's Backlog, a spec, `decisions.md` or the [parking lot](roadmap/parking-lot.md), and leaves this page. Replaces `ux-backlog.md` (2026-12-14), whose items now live in the milestone files.

Format of an item: **title**: the intent in plain words (who, date). *Tag (bug / spec gap / change of mind / taste), size (S / M / L).*

## Waiting on Stephen
Decisions only he makes that no milestone owns:
- None.

## New
- **A take that came out 2 seconds long instead of 8** (away-7, 2026-12-29): seen only in a test, in about a quarter of runs with 28 copies going at once, straight after 40 takes stopped in their count-in while the test fed the recorder one sample at a time, which no sound card does. The clip Tracktion made ended before the count-in did, so our "stopped in the count-in" rule (`Recorder::finished`) removed it. Never seen without that. Not explained; the file was not looked at. If a take ever goes missing after a count-in, start here: log the file's length in `finished`. *Bug, S.*
