# Docs map

Every doc in the repo, what it holds, and when to open it. Keep one topic per page and link rather than repeat: a fact lives in one place. New docs get a row here.

## Always
| Doc | Holds | Open when |
|---|---|---|
| [../CLAUDE.md](../CLAUDE.md) | The rules and where everything is | Every session (loaded automatically) |
| [pitch.md](pitch.md) | Who it's for, the pillars, scope | Every session that builds or specs; anything about direction |

## Planning
| Doc | Holds | Open when |
|---|---|---|
| [roadmap.md](roadmap.md) | Milestone table, ordering logic, old-to-new numbers | Deciding what's next; a step number you don't recognise |
| `roadmap/NN-*.md` | One milestone: goal, needs and feeds, steps, its Backlog, open questions | Working on, filing into, or planning that milestone |
| [roadmap/done.md](roadmap/done.md) | Built milestones and steps, as planned | An old step number (`7.3`, `11.19`) |
| [roadmap/parking-lot.md](roadmap/parking-lot.md) | Unscheduled ideas | Triage; "did we ever plan X?" |
| [inbox.md](inbox.md) | Notes with no milestone yet; calls waiting on Stephen | Filing a note you can't place; triage |
| [decisions.md](decisions.md) | Every decision, dated, with why | A choice looks odd; before changing direction; entries a brief cites |

## How we work
| Doc | Holds | Open when |
|---|---|---|
| [process/intake.md](process/intake.md) | Filing a note mid-session | Stephen mentions something for another part |
| [process/triage.md](process/triage.md) | Keeping the roadmap current | Every handoff; "triage" |
| [process/handoff.md](process/handoff.md) | Ending a session, the brief template | A spec is approved or a system is finished |
| [process/simplify.md](process/simplify.md) | Simplify, rebuild review, consistency sweep | A simplify step (9.R-style) |
| [process/checkpoint.md](process/checkpoint.md) | Design checkpoint and re-plan | A checkpoint in the roadmap table |
| [handoffs/](handoffs/) | The brief for the next build session | Starting a session from a brief |

## Systems
| Doc | Holds | Open when |
|---|---|---|
| [systems/README.md](systems/README.md) | Spec sections; the shared-systems list every feature plugs into | Writing a spec; a review |
| `systems/<name>.md` | One system's spec | Building, changing or reviewing that system |

## Records
| Doc | Holds | Open when |
|---|---|---|
| [line-count.md](line-count.md) | `src/` and `tests/` size over time | Simplify sessions, checkpoints |
| [theme-diagnosis.md](theme-diagnosis.md) | Why theme adoption (11.10–11.17) happened | History of the theme engine |
| [../prototypes/](../prototypes/) | Throwaway prototypes, never imported by `src/` | A spec points to one |
