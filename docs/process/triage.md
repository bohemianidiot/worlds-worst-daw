# Triage: keeping the roadmap current

Runs **automatically at every handoff** ([handoff.md](handoff.md) step 2), at the start of 9.R-style simplify sessions, and whenever Stephen says "triage". It keeps every request in the right milestone and the order honest, between the bigger re-plans at checkpoints ([checkpoint.md](checkpoint.md)). It is a short pass: read the roadmap page, the inbox, and the current and next two milestone files.

1. **Empty the inbox.** Each item in [inbox.md](../inbox.md) "New" moves to a milestone's Backlog, a spec, `decisions.md` or the parking lot.
2. **Clean the current and next milestone files:** delete what's built and playtested (built but untried stays, marked *to playtest*: intake.md); merge duplicates; turn ripe Backlog items into steps (S items join a polish step, M items become a step, L items get a spec or a milestone of their own); check each Backlog item still points at a step ("→ 10.2").
3. **Check the order:** for each upcoming milestone, does what it **Needs** still come before it? Does anything just built or filed make an earlier piece necessary (breadth before depth: is some category or system missing a plain version that later work will be built against)? Is anything planned that no pillar asks for?
4. **Move or propose.** Moving a Backlog item between milestones, or a small step into a polish step: just do it. Moving a step to another milestone, adding or cutting a step or a milestone, or reordering milestones: propose it to Stephen in the handoff message; once he agrees, edit the files and log it in `decisions.md`.
5. **Update the roadmap page's table** (status column, one-liners) and the old-to-new map if anything was renumbered.
6. **Report in one line:** "Triage: n filed, n moved, n proposals (listed)".
