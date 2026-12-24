# M18 — Jam

**Status:** built 2026-12-23 (overnight), waiting for its playtest · **Needs:** [M15](15-time-and-pitch.md), [M17](17-beat-2.md) · **Feeds:** nothing yet · **Checkpoint 7** after this milestone.

**Goal, in plain words:** pillar 5's other half: a clip-launch grid for jamming beside the arrangement, and a jam recorded into the arrangement.

**Pillars:** 5, 4.

## Steps
- [x] 18.1 Clip-launch grid and scenes (was 20.1). A **Session** workspace preset comes with it (docking.md).
- [x] 18.2 Record a jam into the arrangement (was 20.2).

## Backlog
- **Undo after recording into a cell went wrong once on the Mac** (CI run 51557731831, 2026-12-24): either the take stayed or the one before it went too. Cause unknown. It passed on the Mac at 441119b, and in four copies squeezed onto one core on Windows; saving is ruled out, as it goes round the undo list. The check in `tests/CellRecordTest.cpp` ("Ended by hand") now says which half failed and lists the undo steps: start from its message if it comes back. *Bug, S.*
- **Where's the session view?** (Stephen, 2026-12-17): he expected the clip-launch grid sooner and wants to be sure it's coming. It's 18.1, after time and pitch (15) and Beat II (17). Whether to move it earlier is for Checkpoint 3 (after M10), which re-plans the order: it needs clips that loop and launch quantised (built in 9.0a) more than warping (15), so it could come right after M11. *Order question, L.* → Checkpoint 3.

- **Possible settings, from the triage of 2026-12-23** (10-daily-driver.md "Settings candidates"): launch point and mode of new cells, whether a scene stops tracks with nothing in it, dragging between grid and arrangement copying or moving, how many empty scenes show, whether tracks go back (and the loop plays) when a jam ends. Decide them together by playing the grid. *Taste, S each.*
- **Built 2026-12-24, to playtest** (push 2, session I): legato, follow actions (Then, After, Chance), recording into a cell. They wait for Stephen's playtest.
- **Later:** launching from a grid controller's pads, with its lights; no short gap the first time a recorded sound comes round; recording onto a cell that has something in it (session.md "Not covered"). *Feature, M each.*
- **More possible settings** (review, 2026-12-24): the count-in when recording into a cell from stopped, whether a finished take plays by itself, how early a note may be, After and Chance for new cells. *Taste, S each.*

## Open questions
- None waiting on Stephen.
