# Simplify session (every few steps; 9.R-style steps)

Deletions, merges and clarifications only, checked against the specs. Log the total line count in `docs/line-count.md`. Then:

- **Rebuild review:** for each system touched since the last one, has it piled up patches (special cases, flags, fixes of fixes) enough that a clean rebuild from its spec would beat another patch? Propose rebuilds as roadmap steps; don't do them in the simplify session.
- **Consistency sweep:** do the features built since the last one behave alike where they should (selection, Delete, right-click, undo, focus, saving), and does each spec's *Connections* still hold?
- **Checklist check:** is every system built since the last one that later features must plug into on the shared-systems list (`docs/systems/README.md`), and do the reviewer's and director's instructions (`.claude/agents/`) still match the project (no rule they miss, none that's stale)? Fix the list and instructions in the same session.
- **Docs check:** run [triage](triage.md) over every milestone file, not only the next two; nothing in a milestone's Backlog is already built; [docs/README.md](../README.md) lists every doc; CLAUDE.md holds rules and pointers, not detail that belongs on a page.
