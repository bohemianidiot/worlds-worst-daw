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
| Missing tests (below) | Sonnet | `tests/` | each has a test, or a line saying why not |
| Guide and doc leftovers (below) | Sonnet | `resources/help/`, `docs/` | the list is empty |
| Settings as data | Opus | `src/ui/SettingsPage.*`, a new declaration file | each setting declared once; page, search and defaults come from it |
| 14.0 talk, then 14.1 | Opus | `DevicePanel`, `DeviceFace` | needs Stephen in the chat |

Don't run two that edit the same files. Run the build and tests once per step, and the reviewer once per batch.

## Leftovers no other file holds
**Check with real hardware:** the Scarlett unplugged mid-take (our `handleLoss` against Tracktion's own rebuild); *Capture* on a beat track (may make a clip instead of adding to the pattern) and on a frozen track; switching a Limiter or Saturator on while recording (earlier notes could land about 1.5 ms out).

**May be wrong, not confirmed:** a hosted device that's mapped, deleted and brought back by undo may save its modulated values; bouncing a track whose fader moves also bakes the move into its pre-fader sends; a song loop on beforehand can't be turned off mid-jam (Song.cpp, the loop hold); a jam turned off mid-take may open an undo step while recording; *All devices* presets may lose modulation on hosted knobs; a cell's paste in the Beat view; audio cells saved before 15.1 don't follow the tempo; Mac plugin windows may float over dialogs; a learnt MIDI button still runs its action while Settings waits for a key; a manual save asks hosted plugins for their state twice.

**Missing tests:** dragging device pictures; the pinned Main row's clicks; the instruments' mono return, Pressure and Slide; which parameters become menus; folds from an older song; More at its defaults changes nothing; the longest delay at 192 kHz; Hold with ping-pong and Offset; Shimmer at 20 s; a launch close to the bar; recording during a jam; unfreezing a clip that follows the tempo after a change; `laneColour`; tabs shown and recent songs.

**Guide lines owed:** the Beat view's step numbers; *Workspaces: Open as I left them*; unsaved songs going to the bin; the two modulation bullets that both say "drag onto any knob". **Docs owed:** beat-dot and tab-text contrast fallbacks in theme-engine.md; the EQ picture's constants under Style drift in 14-look.md; that a track's colour wins over `automation.line`, beside the setting.

**Not named actions yet:** a group's launch button, *Launch at*, *Remove variation*, slicing, rack commands.

**Simplify:** the first pass of the overdue session is done (device helpers merged, a check for copied and unused code found little else). Left: one Timing helper for every device's LFO, the unison and rounded saw the Synth and Wavetable share, and its rebuild review, consistency sweep and docs check ([../process/simplify.md](../process/simplify.md)).

**Never looked at on screen:** device cards, Session, Mixer, Audio and Beat panels in the themes other than Graphite since the last changes; the outline on a picked device.

From the chat that no other file holds: checked, nothing else missing from the repo.
