# Inbox

Where a note lands when nobody knows yet which milestone it belongs to. Triage ([process/triage.md](process/triage.md)) empties it at every handoff: each item moves to a milestone file's Backlog, a spec, `decisions.md` or the [parking lot](roadmap/parking-lot.md), and leaves this page. Replaces `ux-backlog.md` (2026-12-14), whose items now live in the milestone files.

Format of an item: **title**: the intent in plain words (who, date). *Tag (bug / spec gap / change of mind / taste), size (S / M / L).*

## Waiting on Stephen
Decisions only he makes that no milestone owns:
- None.

## New
- **Rendering tests fail now and then on CI:** the cause isn't known. Run 50241005630 (9.13): on macOS, BeatTest's "a click on beats 1-4 sounds on the right samples" got four onsets in the wrong places; the rerun of the same code passed. Run 50202713813 (a docs-only commit): on Windows, TransportTest's clicks from beat 3 came 2,816 samples late (11 blocks of 256), although that test calls `applyTempoMap` (timeline.md "The flaky click test", so that fix isn't the whole answer); on macOS, a Sampler test rendered silence. Find out whether only the test renders drop or delay blocks, or playback can too. *Bug, M.* For 10 or the next simplify session.
