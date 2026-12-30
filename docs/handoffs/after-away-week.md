# Handoff: playtest feedback on the away week (written 2026-12-29)
**Purpose, in plain words:** Stephen goes through [away-week-playtest.md](away-week-playtest.md) and this session fixes what they find. M10 to M19, push 2 and the away week were built and tested by machine: apart from an evening on the Mac (27 December, away-week.md section P), nobody has heard them, recorded through the Scarlett into them or dragged anything by hand. If recording or saving fails, nothing else in the app matters.
**Pillars served (pitch.md):** 8 (never lose work) first, then 6, 5 and 1.
**Read first, in order:** CLAUDE.md, `docs/pitch.md`, this page, the playtest list, then only the spec of what they report on. What the week built, how, and what each part didn't check: [away-week.md](away-week.md), "How it went" in each section; every taste call: its "For Stephen". Calls made before that: [overnight-build.md](overnight-build.md) "Calls I made".
**Backlog items for this work:** [22-first-song.md](../roadmap/22-first-song.md) Backlog (found by the week's full review); [10-daily-driver.md](../roadmap/10-daily-driver.md) "Health check" 4 and 14 to 17; [14-look.md](../roadmap/14-look.md), the review's list; [inbox.md](../inbox.md), the take that came out short.
**Prior art to study:** in each spec. Takes, tracks, bounce, modulation, racks and note-lines wrote theirs from general knowledge: look a detail up before leaning on it.
**Spec status:** all DRAFT until Stephen has tried them.
**Done means:** part 1 of the list passes on both computers, every fix has a test where one is possible, CI is green on Windows and the Mac, and the answers to "Your calls" are in the specs and `decisions.md`.
**Out of scope:** new systems (22.6 is a gate), M20, M21, merging to `main` or pushing to `overnight-build` without Stephen's word.
**Model:** Opus for recording and saving, Sonnet for the rest. Never two sessions that edit the same files.

## Which version a report comes from
- **Ask which computer and branch.** The Mac updates itself from the branch it's on: `overnight-build` until Stephen switches it (the playtest list says how), then `away-week`. On the PC the project folder is on `away-week`, but the app left open there dates from 18 December until it's closed and `Launch.cmd` is used.
- When Stephen says the week is good: merge to `main`, and tell them the Mac's `git switch`, or it stays on the old branch without saying so.

## Needs Stephen, their ears or hardware
- **The Scarlett:** unplugged mid-take; its buffer size changed mid-take; recording into Session cells from it and from the KeyLab. **Stereo inputs** (22.1) wait for a session with it there: away-week.md 1b, item 7.
- **Timing of a recorded sound:** in the test player a sound recorded mid-song sits one audio buffer early (256 samples). Whether it does on the Scarlett needs a click recorded back through a cable.
- **Limiter or Saturator switched on while recording MIDI** may leave notes already played about 1.5 ms out. Too small to lose anything; needs a live take to measure.
- **The KeyLab:** a real capture; its knobs on macros.
- **By hand:** dragging a chain or a device between chains, and whether adding a chain while the song plays clicks.
- **The MacBook:** a dialog opened over a plugin window; the Beat panel's flicker (a likely fix, unseen); AirPods; Lava's crash report, if it ever comes.
- **As things hold up,** delete the Backlog items marked *to playtest* ([../process/intake.md](../process/intake.md)).
