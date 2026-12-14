# Handoff: ending a session that leaves work for a fresh one

A fresh session knows only what is written down, so the handoff is a committed file, not a chat message. When a session ends with work for a new one (a spec is approved, or a system is finished), Claude, in order:

1. **Chat to repo.** Everything decided or learned in the chat that a stranger would need goes into `decisions.md`, the spec, or a milestone file ([intake.md](intake.md)). Chat is not a store.
2. **Triage** ([triage.md](triage.md)): empty the inbox, clean the current and next milestones, check the order.
3. **Write the brief** `docs/handoffs/<name>.md` from the template below and commit it. It is deleted when that system is done (git keeps it).
4. **Audit it** in the session's last message: could a stranger build this from the brief and the repo alone? Fix any "no" first. Stephen reads and corrects the brief before starting the new session.
5. **Give a one-line prompt** in a code block: `Start from docs/handoffs/<name>.md. Follow CLAUDE.md "Session start".`

Brief template (every field filled in):
```
# Handoff: <system>, roadmap steps <x.y–x.z>
Purpose, in plain words: what this is for, who needs it, what goes wrong for Stephen without it.
Pillars served (pitch.md): <n, n>.
Read first, in order: CLAUDE.md, docs/pitch.md, decisions.md entries <...>, the spec <path or "none yet: write it first">, the milestone file, other files.
Backlog items for this work: the milestone file's Backlog entries that feed these steps, by title, or "checked: none".
Prior art to study: the questions to research for this subject (what's rated best, what makes it work, our users' DAWs, standards), or "in the spec's Prior art section".
Spec status: <approved / DRAFT with taste items listed / none>.
Done means: tests that must pass, behaviours to check, CI green on both OSes, the one playtest.
Out of scope: <...>
From the chat that no other file holds: <...> or "checked: nothing missing from the repo".
```

**When to start fresh:** at a system boundary, when the chat has been summarised, or when early decisions are fuzzy. Playtest fixes for a system stay in that system's build session, because it holds the context.
