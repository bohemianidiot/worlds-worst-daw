# Inbox

Where a note lands when nobody knows yet which milestone it belongs to. Triage ([process/triage.md](process/triage.md)) empties it at every handoff: each item moves to a milestone file's Backlog, a spec, `decisions.md` or the [parking lot](roadmap/parking-lot.md), and leaves this page. Replaces `ux-backlog.md` (2026-12-14), whose items now live in the milestone files.

Format of an item: **title**: the intent in plain words (who, date). *Tag (bug / spec gap / change of mind / taste), size (S / M / L).*

## Waiting on Stephen
Decisions only he makes that no milestone owns:
- **Pillar 1 wording** says "flat" and "one dark theme and one light theme"; the theme engine goes further. Proposed: "Sleek, modern UI. Vector and crisp at any scale, with a theme engine from flat to glass to pixel art; Graphite (dark and light) is the default." *S.*
- **Pillar 9 is still DRAFT** (since 2026-11-21); confirm or edit. Proposed addition: "every element on screen can be restyled, hidden or bound to a signal, as data". *S.*

## New
- **The theme audit can shoot only the screens a change touches**: `tools/audit.ps1` always shoots every screen of every theme (about 25 shots and a couple of minutes per theme), even when a step changed one panel. A `-Screens notes*` filter (and the app's snapshot mode skipping the rest) would make a step's visual check take seconds. Shots of a panel under test should show it maximised, at a real working size, not squeezed into the docked layout (Stephen, 2026-12-15). *Spec gap, S.*
