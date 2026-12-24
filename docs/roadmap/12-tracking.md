# M12 — Track like Pro Tools

**Status:** built 2026-12-23 (overnight), waiting for its playtest · **Needs:** [M9](09-automate.md) (sections and ranges), [M11](11-every-piece.md) · **Feeds:** [21 Collaborate](21-collaborate.md) (freeze), [14 The look](14-look.md) (track headers get redesigned there, around what this adds) · **Checkpoint 4** after this milestone.

**Goal, in plain words:** recording and organising a session works the way you track in Pro Tools: punch in, loop takes and comp the best one, select and group tracks, see what's coming in, and bounce or freeze what's finished.

**Pillars:** 6, 5, 8, 10.

## Steps
- [x] 12.1 Punch in/out; loop recording into takes (was 13.1).
- [x] 12.2 Take lanes and comping (was 13.2).
- [x] 12.3 (VCAs left out: see tracks.md) **Tracks you can organise:** select several tracks; drag to reorder tracks and automation lanes; folder tracks and groups with their own effects; VCAs; solo-safe; colour labels on tracks and clips from a right-click (song data), with a group's colour tinting its children (was 13.3).
- [x] 12.4 **Selecting and pasting in the arrangement:** a plain click selects (an empty click deselects) and the ruler moves the playhead; range selection on 9.4's design; where Paste lands.
- [x] 12.5 **Seeing the input:** input monitoring in the arrangement; a strip shows the input while recording and the clips while playing; meters in the track headers.
- [x] 12.6 Freeze and bounce in place; stems that include sends; CPU meter (was 13.4).

## Backlog
- **Built 2026-12-23, to playtest** (takes.md): **Recording into a clip that's there** (9.4 playtest, 2026-12-16): record only controllers (mod wheel, a parameter) or more notes over an existing MIDI clip instead of a new clip over it; with the loop on, stack MIDI takes and stop at the loop's end. *Spec gap, L.* → 12.1.
- **Built 2026-12-23, to playtest, MIDI only** (takes.md): **Capture what was just played** without recording (Live's Capture MIDI): the last stretch of MIDI input kept, brought in as a clip from a button or key (9.4 playtest). *Spec gap, M.* → 12.1.
- **Colour labels** from a right-click on tracks and clips (Premiere's and Live's label colours), changing the mixer's colour bar; a group's colour tints its child tracks lighter or darker. Needs selecting several tracks and track groups (folder tracks with their own effects) (automation playtest #11). *Spec gap, L.* How the colours look: [14](14-look.md). → 12.3.
- **A clip's or a track's own colour** (theme-engine playtest 2026-12-03): right-click ▸ Colour…, using the theme engine's colour picker; song data, not theme. *Spec gap, M.* → 12.3. *A MIDI clip's own colour from the theme's list is built (9.12c, the Notes panel's Properties); left: audio clips, any colour from the picker, and the right-click.*
- **Recorded notes on any grid** (9.12c): Tracktion quantizes a recording only to its own list of steps, so *Quantize recorded notes* can't follow a typed grid like 1/5 or 5 per beat (the row says so). Quantizing the take ourselves when it lands, with Q's own code, would follow every grid. *Limit, S.* → 12.1.
- **Drag to reorder lanes and tracks** (2026-12-14): drag a lane by its header rather than retargeting through the parameter drop-down; the same for tracks. *Spec gap, M.* → 12.3.
- **Clicking the arrangement while playing moves the playhead**; he'd rather a click be about selection and the bar numbers move the playhead (research other DAWs) (9.0 playtest). *Change of mind, M.* arrangement.md. → 12.4.
- **Pasting lands at the playhead**, so a copied clip has to be dragged into line; the cursor / playhead / snap behaviour needs a pass (9.0 playtest). *Spec gap, M.* editing.md. → 12.4.
- **Input monitoring in the arrangement too**; the mixer strip shows the live input's level while a clip plays on that track; a track playing clips should show and play the clips, not the input (9.0 playtest). *Spec gap, S–M.* mixer.md. → 12.5.
- **Track meters in the arrangement's track headers** (a friend's look). *Spec gap, M.* arrangement.md. → 12.5.
- **Stems with sends** (export.md, 7.7): what a send feeds a bus isn't in any stem, because Tracktion renders a send only with its source's own output; needs a render-only route. *Spec gap, M.* → 12.6.
- **Solo a bus fed only by sends gives silence** (the spec's Pro Tools rule; he heard nothing). *Taste:* keep Pro Tools' rule and add solo-safe for returns, or let a soloed bus play what its sends bring while muting the senders' dry sound (Live, Logic). → 12.3.

## Open questions
- The bus-solo taste item above.
