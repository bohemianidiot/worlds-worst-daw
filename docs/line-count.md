# Line count

Total lines of `.cpp`/`.h` under `src/` and `tests/`, logged after each simplify session and checkpoint (CLAUDE.md workflow 6).

| Date | Point | src | tests | Note |
| --- | --- | --- | --- | --- |
| 2026-12-03 | Checkpoint 1 (after M6) | 13,515 | 2,668 | first entry; no simplify session yet |
| 2026-12-03 | End of M7 (before its simplify session) | 15,145 | 3,281 | M7 added editing, grid, windows, export, autosave |
| 2026-12-10 | After docking (11.3a–e) | 28,387 | 4,995 | layout tree, DockHost, pop-outs, workspaces; ViewWindow, SettingsWindow, RoutingWindow gone |
| 2026-12-10 | End of M8 (piano roll, 8.0–8.3) | 30,830 | 5,397 | Notes panel, quantize, scales, ghosts, beat rows as notes, MIDI files; no simplify session since docking |
| 2026-12-10 | Checkpoint 2 (after M8, no code) | 30,830 | 5,397 | no simplify session has run yet; 9.S is next |
| 2026-12-10 | After 9.S (first simplify session) | 30,867 | 5,445 | src was 30,923 at its start (the M8 row's count was a little low); -56 net: shared device helpers, one PlacedNode for floats and pop-outs, dead container-radius walk gone, routing walks and the last two timers moved onto SongWatcher. The big files are dense rather than duplicated; the larger cuts are design steps already planned (9.0a clip model, 9.0b beats as MIDI, 9.0c named actions) |
| 2026-12-16 | End of M9's build steps, after 9.R | 39,537 | 7,907 | src was 39,544 at 9.R's start; four merges (Step shape, replacePoints, groove actions, loudness on SongWatcher, one lane rule). M9 added ~8.7k to src (automation, timeline, MIDI tools); the bigger cuts are the proposed rebuilds 9.6 and 9.7, which take ranges and operations out of NotesView.cpp |
| 2026-12-23 | End of the overnight build-out (M10-M13, M15-M18, most of M16 and M19, part of M14) | 71,073 | 14,748 | no simplify session since 9.R: the next one is due before more features |
| 2026-12-23 | After the overnight run's reviews and a first simplify pass | 71,505 | 15,046 | device fixes, takes and frozen clips following the song, one held-key rule; -45 net from merging device helpers. Little is copied between files; the big files are dense |
| 2026-12-24 | End of push 2, after its simplify session (G) | 80,509 | 20,580 | push 2 added ~8.5k to src (note drives, Map to…, cell takes, Written notes). G merged two LFO clocks and two unisons, and one rule for what was picked last; its own net is up, from safety fixes and their tests. The biggest files (NotesView, ArrangementView, Main) are the three rebuilds proposed in roadmap.md |
| 2026-12-29 | End of the away week, after its full review and simplify pass | 95,405 | 26,042 | the week added ~15k to src (the Look panel and its language, tools, `SongPiece`, device kit, packs). One merge (`askForName`); the three big files are in parts; Theme.cpp and Portal.cpp are now the largest |
