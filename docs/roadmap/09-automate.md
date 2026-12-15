# M9 — Automate

**Status:** in progress (9.S–9.2 built: [done.md](done.md)) · **Needs:** the clip model, beats as MIDI, named actions (built) · **Feeds:** [10 Daily driver](10-daily-driver.md), [12 Tracking](12-tracking.md) (ranges for punch and comping), [13 Modulation](13-modulation.md) (the lane design) · **Checkpoint 3** follows [M10](10-daily-driver.md).

**Goal, in plain words:** a song can change over time and has a shape. Automation (built), markers, sections, tempo and metre changes, and a MIDI editor with real tools, so a song can be finished without workarounds.

**Pillars:** 5, 6, 7, 9.

## Steps
- [ ] 9.3 *(built 2026-12-15, spec [timeline.md](../systems/timeline.md); playtest pending)* **The timeline:** markers and song sections; tempo and time-signature changes; the loop remembered when a song reopens and checked against the leading DAWs. Brief: [handoffs/timeline.md](../handoffs/timeline.md). The spec says what audio clips do when the tempo changes (without warping they keep their time; warping is [15.1](15-time-and-pitch.md)).
- [ ] 9.4 **The MIDI editor's everyday tools**, researched in depth and specced first (its own planning session): a tool bar of edit modes (select, draw, trim, split, a pen with bezier handles shared with automation lanes, as Premiere's timeline tools); quantize with swing, groove templates and humanize; length and legato tools; release velocity; range selection beside note selection; Alt + wheel row height; Shift-drag locks timing; controller lanes (pitch bend, mod wheel, CC) on 9.1's lane design. Every tool is a named action. Moved out (2026-12-14): note expressions and pitch modulation to [13.3](13-modulation.md), transforms saved as rules to [20](20-extend.md).
- [ ] 9.R Simplify and rebuild review ([process/simplify.md](../process/simplify.md)): for each system built or patched in M9 and the theme engine's corners, does a clean rebuild beat another patch? Propose rebuilds as steps. Then deletions, merges, the line count, and a triage of every milestone file.

End of M9: the Mac playtest (decisions.md 2026-12-10).

## Backlog
For 9.3:
- **Loop on/off isn't remembered** when a song reopens; check looping against the popular DAWs' arrangement loop (Stephen, automation playtest, 2026-12-14). *Bug + spec gap, S–M.* **Done in 9.3** (timeline.md "The loop").
- **Custom and odd time signatures and groupings** (7/4 as 3+4 or 4+3, with accents), probably in a pop-up of their own; the grid menu's ratios maybe in a nested submenu (9.0 playtest, 2026-12-11). The spec decides whether 9.3 covers groupings or only the signature. *Spec gap, M–L.* **9.3 covers x/4 signatures only** (Stephen's pick, decisions.md 2026-12-15); eighth-note metres and groupings moved to [15](15-time-and-pitch.md)'s Backlog.
- **Flaky click-timing test** (CI on Windows, run 49031338396, 2026-12-12): beats 6 and 7 of "97.5 BPM in 4/4" landed 2,816 samples late in `tests/TransportTest.cpp` ClickTimingTest; passes locally and on the Mac. Likely Tracktion updating tempo data on another thread mid-render. Find the race while the tempo code is open. *Bug, S.* **9.3:** probable cause a queued signature-map rebuild run mid-render; every tempo edit and the test now apply the map at once (`applyTempoMap`). Unverified until CI runs it a few times.

For 9.4:
- **The MIDI editor's tools, leader by leader** (8.x playtest, 2026-12-10): Cubase's Key Editor and Logical Editor, Live's clip view and MIDI Transformations, FL's piano roll tools, Logic, Bitwig's operators, Pro Tools' Event Operations; not just the core 8.x built. *Spec gap, L.*
- **A tool bar in the Notes panel** like Premiere's timeline tools (select, draw, trim ends, loop, fade, smart crop, split). Changes the "one smart tool" draft; the arrangement may want the same. *Change of mind, M.*
- **A pen tool with bezier handles** for curves, one pen for lanes and notes; Alt-drag to bend stays (automation playtest #2). *Spec gap, M.*
- **Range selection, as well as note selection** (2026-12-14): select a stretch of time (and rows) as a visible zone, like Live's time selection. With notes selected, dragging the last note's end moves every selected end (today); with a range, dragging its edge scales the whole phrase in proportion. Duplicate repeats the range. Research Live, Cubase, Logic, Bitwig, FL and Pro Tools (Selector vs Grabber). The arrangement takes the same design in [12](12-tracking.md). *Spec gap, L.*
- **Alt + wheel makes rows taller** (Notes panel; arrangement lanes too if it fits). Alt while dragging stays off-grid. *Spec gap, S.*
- **Shift while dragging a note locks its timing** (pitch only); in the arrangement, Shift keeps a clip's time while moving it between tracks. Check which axis each DAW locks. *Spec gap, S.*
- **Swing should be customisable**: amount, what it shifts (8ths or 16ths), groove templates (9.0 playtest). *Spec gap, M.*
- **Release velocity** per note (per-note settings, 8.x playtest); the rest of per-note settings is [13](13-modulation.md). *Spec gap, S.*
- **Pitch automation for MIDI, open to any source** (2026-12-14): the drawn half (controller and pitch-bend lanes) is here; the spec checks [13.3](13-modulation.md) so any source (LFO, pedal, knob, mouse) can later drive the same target. *Spec gap, L.*

For 9.R:
- **Integrated loudness is advanced by the Mixer view's timer**, so engine state depends on a view (Checkpoint 1). *Spec gap, S.*


From the 9.3 full review (2026-12-15), left for the playtest or later:
- **The song's own loop goes stale while the Beat view borrows the loop:** a tempo or signature edit meanwhile remaps the borrowed range but not the saved one (seconds), so the handed-back loop lands off its bars. Store it in beats or remap it. *Bug, S.*
- **Drawing a section previews past the next section** and is trimmed only on release; a Ctrl-drag looks like a move until release. *Polish, S.*
- **The playhead line stops at the bar numbers**, not through the Sections, Markers and Tempo rows. *Look, S.*
- **Tempo and signature tags can't be selected** (no outline, no Delete), and flags and tags keep the plain cursor while automation points show the hand. *Consistency, S.*
- **Row menus' "Add … here" items aren't actions**, so they show no shortcut. *Consistency, S.*
- **An old x/8 song:** the transport keeps /8 when you change the top number; the ruler's list makes it /4. Pick one (decision 5 says x/8 comes with 15). *Consistency, S.*
- **The corner above the track headers is two stacked header blocks;** check it reads as one at 150% on every preset. *Look, audit.*
- Tidy: the three row-name switches into one table; the two near-identical tempo-add lambdas in Main.cpp. *Simplify pass.*


Stephen's 9.3 playtest (2026-12-15). Its one bug (tempo and signature tags at one bar) is fixed, and the loop's shortcut was checked (**L**). An arrow names the milestone that builds an item; no arrow means M9 or undecided, for triage.

Timeline:
- **A marker added while playing lands exactly where tapped**; stopped, it snaps to the grid as now. *Change of mind, S.*
- **Select several sections and move them together.** *Spec gap, M.*
- **Jump to sections** as to markers: each section gives a marker, or keys of their own. *Spec gap, S–M.*
- **A toggle for whether moving a section moves its music**; think through where it lives. *Spec gap, M.*
- **Optionally, a new section is 1 bar, named "Section N", with the rename field open.** *Spec gap, S.*
- **Section defaults customisable in Settings**, including the colour each known name gets. → 10. *Spec gap, M.*
- **Section overlay in the arrangement** (optional): each section's colour, or faint alternating bands. *Spec gap, S–M.*
- **Marker guide lines down the arrangement**, toggleable and styled. *Spec gap, S.*
- **Tempo and signature changes anywhere**, not only on a bar (later; a tempo change already goes on any whole beat, so this is finer positions and mid-bar signatures). → 15. *Spec gap, M.*
- **Grid zoomed out in odd time signatures (not urgent):** in 3/4, past one line per beat the grid goes to 2-beat lines, which sit off centre in the bar. Wanted as a rule for every odd signature (5/4, 7/4 too): keep one line per beat until there's only room for the bar lines. Check each signature at every zoom; Auto snap follows the same step (`gridBeats`, `src/engine/Grid.cpp`), and so does the triplet grid. *Spec gap, S.*

Transport (both options off by default):
- **Play starts at a grid line, or exactly where it stopped** (an option). → 10. *Spec gap, S.*
- **A click in the bar numbers snaps the playhead** (an option). → 10. *Spec gap, S.*

Look (→ 14):
- **Square section corners** as an option. *Taste, S.*
- **Something more intentional than the track colour side bar**, which clashes with rounded corners in Lava and Porcelain. *Taste, M.*
- **The Sections, Markers and Tempo rows read as an empty box with stray lines** in most presets; Graphite's row lines are better. *Taste, S–M.*
- **Quick right-click recolour** for tracks, sections and anything else with a colour. *Spec gap, S.*
- **Tempo and metre icons.** *Taste, S.*

App (→ 10):
- **Review the File, Edit and View menus as a whole.** *Spec gap, M.*
- **The first Save of a new song opens Save As** (today it makes an "Untitled" folder). *Change of mind, S.*
- **Open Recent** in the File menu. *Spec gap, S.*

## Open questions
- None waiting on Stephen.
