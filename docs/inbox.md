# Inbox

Where a note lands when nobody knows yet which milestone it belongs to. Triage ([process/triage.md](process/triage.md)) empties it at every handoff: each item moves to a milestone file's Backlog, a spec, `decisions.md` or the [parking lot](roadmap/parking-lot.md), and leaves this page. Replaces `ux-backlog.md` (2026-12-14), whose items now live in the milestone files.

Format of an item: **title**: the intent in plain words (who, date). *Tag (bug / spec gap / change of mind / taste), size (S / M / L).*

## Waiting on Stephen
Decisions only he makes that no milestone owns:
- None.

## New
- **Two test files crash when run on their own** (session J, 2026-12-24): `SongPartsTest`, and the one at index 39 of the test list, check something before their first `beginTest`. Harmless in the normal run. *Bug, S.*
