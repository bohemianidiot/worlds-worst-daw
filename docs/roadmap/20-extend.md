# M20 — Extend with code

**Status:** parked until after [version 1](23-version-1.md) (2026-12-26, DRAFT) · **Needs:** the song model settled ([M12](12-tracking.md), [M13](13-modulation.md)), named actions (built) · **Feeds:** [21 Collaborate](21-collaborate.md) (shared devices) · **Checkpoint 8** after this milestone.

**Goal, in plain words:** anyone can extend the app with code, in one language decided once: small devices as one plain-text file that runs at full speed, reloads when saved and draws with the theme; and Blender-style add-ons that read and change the song, run any action and add panels. Was old Milestones 12 (add-ons) and 17 (our own device format), merged because both choose a language (decisions.md 2026-12-14). Late on purpose: a scripting API locks the song model in place.

**Pillars:** 9, 2, 3.

## Steps
- [ ] 20.0 ★ **Discuss before speccing:** what it's for, and whether the device format is our own or an existing open one (the engine already supports Cmajor). Stephen's concern: a format of our own could end up closed and unwelcoming; whatever it is must be open, documented and plain text.
- [ ] 20.1 Load, run and hot-reload a device file; its parameters in the shared API (was 17.1). `[F]`
- [ ] 20.2 Device files draw their own panel from theme tokens (was 17.2).
- [ ] 20.3 MIDI effects written in it: arpeggiator, chord, scale, randomiser (was 17.3; M11's plain versions, unless they were already written in it).
- [ ] 20.4 Scripting engine and console: read and change the song, run any action (was 12.1). `[F]`
- [ ] 20.5 Add-on folder and manager: add-ons add commands, menus and shortcuts; enable and disable; a broken add-on can't crash the app (was 12.2).
- [ ] 20.6 Add-ons add their own panels, drawn with theme tokens, and custom painters (theme-engine.md); 2–3 example add-ons (was 12.3).
- [ ] 20.7 **Note transforms saved as rules** you can reapply (Cubase's Logical Editor, FL's tools; moved from 9.4): a rule is a small program over notes, so it's written on 20.4 rather than as a second rule engine.

## Backlog
- **Transforms saved as rules** (8.x playtest, "Per-note settings"): rules you can save as presets and apply. → 20.7.

## Open questions
- The 20.0 discussion. Cmajor is researched when it first matters (11.6's spec) and judged against this milestone's goals; if it isn't chosen then, 20.0 decides.
