# Handoff: after the overnight build-out (written 2026-12-23)

**Where things stand.** Branch `overnight-build` holds M10 to M19, built and tested by machine; `main` and the tag `before-overnight-2026-12-23` hold what was there before. What was built, the calls made and what waits for Stephen: [overnight-build.md](overnight-build.md). Direction and order: "Next, proposed by checkpoints 3 to 7" in [../roadmap.md](../roadmap.md).

**Pillars served:** 8 (never lose work) first, then 6 and 1.

## The next session: playtest feedback
Purpose: Stephen goes through [overnight-playtest.md](overnight-playtest.md), recording and saving first, and the session fixes what he finds. Nothing in M10 to M19 has been heard, recorded through the Scarlett or dragged by hand, so this matters more than any new feature.
Read first: CLAUDE.md, `docs/pitch.md`, this page, the playtest list, then only the spec of what he reports on.
Backlog: [10-daily-driver.md](../roadmap/10-daily-driver.md), "From the full device review" and the 2026-12-23 entries.
Prior art: in each spec. Takes, tracks, bounce, modulation, racks and note-lines wrote theirs from general knowledge: look it up before leaning on a detail.
Spec status: all DRAFT until he has tried them.
Done means: his recording and saving list passes, every fix has a test where one is possible, CI is green on Windows and the Mac.
Out of scope: new features, M20, M21, merging to `main` without his word.

## Working economically (Stephen, 2026-12-23)
The overnight run was one very long chat, and each turn re-sent all of it. From here: one task, one fresh session, started from a brief. Tasks that stand alone, each touching its own files, so they can run one at a time or side by side:

| Task | Model | Files | Done means |
|---|---|---|---|
| Playtest fixes, one session per area (recording, sounds, arranging, session grid, beats) | Opus for recording, Sonnet for the rest | that area's | his list for the area passes |
| 14.0 talk, then 14.1 | Opus | `DevicePanel`, `DeviceFace` | needs Stephen in the chat |

Don't run two that edit the same files. Run the build and tests once per step, and the reviewer once per batch.

## Leftovers no other file holds
**Check with real hardware** (the code is fixed and tested without it; steps in [overnight-playtest.md](overnight-playtest.md)): the Scarlett unplugged mid-take, a real capture from the KeyLab, and on the MacBook a dialog opened over a plugin window. Not settled: switching a Limiter or Saturator on while recording MIDI may leave the notes already played about 1.5 ms out. It needs a live take to measure, and is too small to lose anything.

**May be wrong, not confirmed:** all ten settled 2026-12-23 (push 2, session B). Two were fine: a beat cell pasted on another beat track brings its rows and sounds (tested), and audio cells from before 15.1 existed only for a few hours of the overnight run, in no song of Stephen's.

**Simplify:** the first pass of the overdue session is done (device helpers merged, a check for copied and unused code found little else). Left: one Timing helper for every device's LFO, the unison and rounded saw the Synth and Wavetable share, and its rebuild review, consistency sweep and docs check ([../process/simplify.md](../process/simplify.md)).

**Never looked at on screen:** device cards, Session, Mixer, Audio and Beat panels in the themes other than Graphite since the last changes (a picked rack, source and knob: seen in Graphite and Lava, push 2 session E; Main's sources and a rack's chains: Graphite only, session F).

**Never played live** (push 2 session I): recording into Session cells from the Scarlett or the KeyLab. The tests check it with made-up sound and notes. In the test player a sound recorded mid-song, into a cell or on the timeline, sits one audio buffer early (256 samples); whether that's so on the Scarlett needs a click recorded back through a cable.

**Never tried by hand** (push 2 session F): dragging a chain or a device between chains, and whether adding a chain while the song plays clicks.

From the chat that no other file holds: checked, nothing else missing from the repo.
