# Handoff: playtest feedback on the overnight build and push 2 (written 2026-12-24)
**Purpose, in plain words:** Stephen goes through [overnight-playtest.md](overnight-playtest.md) and this session fixes what he finds. M10 to M19 and push 2 were built and tested by machine only: nobody has heard them, recorded through the Scarlett into them or dragged anything by hand. If recording or saving fails for him, nothing else in the app matters.
**Pillars served (pitch.md):** 8 (never lose work) first, then 6 and 1.
**Read first, in order:** CLAUDE.md, `docs/pitch.md`, this page, the playtest list, then only the spec of what he reports on. Calls made without him: [overnight-build.md](overnight-build.md) "Calls I made". What push 2 built: [push-2.md](push-2.md).
**Backlog items for this work:** [10-daily-driver.md](../roadmap/10-daily-driver.md), "From the full device review" and the 2026-12-23 entries; [15-time-and-pitch.md](../roadmap/15-time-and-pitch.md), "A stretched sound can miss a block"; [13-modulation.md](../roadmap/13-modulation.md), "A source sent to Main while a jam records".
**Prior art to study:** in each spec. Takes, tracks, bounce, modulation, racks and note-lines wrote theirs from general knowledge: look a detail up before leaning on it.
**Spec status:** all DRAFT until he has tried them. The taste items are the list's "Matters of taste".
**Done means:** part 1 of his list passes, every fix has a test where one is possible, CI is green on Windows and the Mac, and his answers to the taste questions are in the specs and `decisions.md`.
**Out of scope:** new features, the device redesign (14.0, 14.1: on hold until he says his playtest is done), M20, M21, the rebuilds proposed in [../roadmap.md](../roadmap.md), merging to `main` without his word.
**Model:** Opus for recording and saving, Sonnet for the rest. One session per area if he reports a lot; never two that edit the same files.

## Needs Stephen, his ears or hardware
- **The Scarlett:** unplugged mid-take; its buffer size changed mid-take; recording into Session cells from it and from the KeyLab.
- **Timing of a recorded sound:** in the test player a sound recorded mid-song sits one audio buffer early (256 samples). Whether it does on the Scarlett needs a click recorded back through a cable.
- **Limiter or Saturator switched on while recording MIDI** may leave notes already played about 1.5 ms out. Too small to lose anything; needs a live take to measure.
- **The KeyLab:** a real capture; its knobs on macros.
- **By hand:** dragging a chain or a device between chains, and whether adding a chain while the song plays clicks.
- **The MacBook:** a dialog opened over a plugin window.

From the chat that no other file holds:
- **He may playtest on the MacBook** (Stephen, 2026-12-24). A Mac still on `main` shows Properties in Notes only; it needs `git fetch origin`, `git switch overnight-build` and `git submodule update --init` once, then `Launch.command`, which updates itself from then on. Ask which computer and version a report comes from. On Windows the app he had open dated from 18 December, so he has to close it and use `Launch.cmd`.
- **One Mac test failure without a known cause:** in CI run 51557731831 (8d5cf3a), "Cells: recording into one (session.md) / Ended by hand it's as long as was played, one undo step" failed its sixth check, about undo. It passed in the next full Mac run (51657557888, 441119b, green on both), and the check now says which half failed. If he sees undo go wrong after recording into a cell, start here.
- **His newest request** is filed, not for this session: tools for the other windows, the Arrangement first ([10-daily-driver.md](../roadmap/10-daily-driver.md)).
- **As he tries things,** delete the Backlog items marked *to playtest* that hold up ([../process/intake.md](../process/intake.md)).
