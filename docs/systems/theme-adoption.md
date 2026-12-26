# Theme adoption: every screen on the theme engine (roadmap 11.10–11.17)

> **Being replaced (2026-12-26).** The new design is [graphics.md](graphics.md); read that first, and build from it. This page says what the app does until graphics.md's steps are ticked; what is kept from it is listed there.

Status: **Draft by Claude**, 2026-12-04, approved in direction by Stephen ("the deep fix is the next step"). Empty-state wording, Settings spacing values and the demo song's content are **DRAFT taste**. Extends [theme-engine.md](theme-engine.md), which stays true. The audit this answers is [../theme-diagnosis.md](../theme-diagnosis.md).

## Why
The theme engine works, but the app's screens only half use it. The audit at 150% found five causes behind the scattered ugliness:
- views still paint surfaces by hand;
- text skips the type rules;
- layout ignores materials and fonts;
- the painter differs from the prototype in small ways;
- internal data and words leak into the UI.

These steps fix each cause once, everywhere, in place of patching screens one at a time.

## What Stephen will notice
- Every preset looks whole on every screen. Lava's track headers and ruler are glass like their panel. Porcelain's selection is soft and follows the rounded card. Terminal is uppercase throughout. Console's screws never sit on text. Nothing pokes into a rounded corner.
- Text is cased and fonted the same everywhere: track names, the browser, hints, menus, rulers.
- Panels keep their content clear of corners, borders, bevels and decals. Controls are sized to their text, so "70%" never becomes "70…" and the metronome slider has room.
- Edge light follows the whole lit side of a rounded shape, as in the prototype. Pixel knobs get a stepped ring.
- Settings never shows internal names ("surface.control", "n1", "#FFFFFF0A").
- Every window, Settings and pop-ups included, shows its own slice of **one** background, so Lava's colours line up across windows.
- Empty screens look designed, not abandoned.
- Each panel has a slim **header** (its name). It's where dragging, docking, grouping and collapsing will attach in 11.3. Nothing moves yet.

## Direction for 11.3: Adobe-level workspaces (inspiration, not built here)
Stephen's note (2026-12-04): After Effects and Illustrator are the model. Every tool set is a panel that can be collapsed, dragged, snapped, grouped with others as tabs, or floated as its own window. Workspaces save the arrangement, and because everything is cleanly segmented, it all scales and aligns together. The Mixer and Beat views become panels like any other, not only tabs. 11.12's panel container and layout tree are built so 11.3 adds the interactions without rewriting the screens.

## Design

### 0. An audit you can rerun (11.10)
- `--snapshot` builds a **demo song** instead of one tone, so every preset is judged on content like the prototype's (DRAFT content):
  - five audio tracks with clips (a synthesised sound each, at different lengths and gains), one MIDI track with a clip;
  - one Beat track with a pattern of eight rows;
  - a stock EQ and compressor on track 1;
  - one bus with a send.
- It shoots at the display's scaling (done in a0a2feb) every view plus Settings (General, Appearance at full length, Style). It also shoots **Settings over the main window**, as both windows actually appear on screen.
- The first track is selected, so the shots show a selection and the device panel shows its EQ and compressor.
- `tools/audit.ps1 [-Themes …]` runs it for every shipped preset in isolated settings folders, on Windows audio, never ASIO (a busy interface pops a driver dialog that blocks the run). It writes `build/audit/<preset>/*.png` and `frames.txt`, plus one `index.html` showing each preset × screen beside the prototype's shot of the same preset. `-Screens notes*` shoots only the screens a change touches (wildcards of the snapshot's screen groups: a view's name, `notes-range`, `notes-beat`, `settings` for Settings, Appearance and Style, `routing`, `dock`, `floating`, `maximised`, `palette`, `workspace`), in seconds rather than minutes a preset (inbox, Stephen 2026-12-15).
- **Every step below ends with this audit.** The commit message lists the defects it removed and any left, by preset and screen.

### 1. Text through one door (11.11)
- `ThemeText` (`src/ui/theme/ThemeText.{h,cpp}`):
  - `draw (Graphics&, const Theme&, TextStyle, String, Rectangle<float>, Justification, int maxLines = 1)`;
  - `width (const Theme&, TextStyle, String)`;
  - each applies the slot's font and size, `case` and `tracking`. Numbers (`readout`) never take `case`.
- Every `drawText`, `drawFittedText` and `drawSingleLineText` in `src/ui` outside `ThemeText` and the LookAndFeel goes through it. Label and TextEditor text already passes through the LookAndFeel: it gets `case` and tracking there too (placeholders included).
- `TextStyle` maps onto the five slots as now: `title` → head; `list` → list; `readout` → num; `button` → button; the rest → ui.
- Test (`tests/SourceRulesTest.cpp`, reading `src/ui` through a `WWD_SOURCE_DIR` define): no raw text-drawing calls outside the allowed files.

### 2. Surfaces through materials and parts (11.12)
Every surface a view fills, outlines or bands is a material role or a part. New parts (theme-engine.md "parts" table gains them; DRAFT defaults equal today's Graphite look):

| Part | Keys | Replaces |
| --- | --- | --- |
| `header` | material role (default `card`), `divider` true/false | track headers' `fillAll (surface.strip)` and the header column's divider |
| `ruler` | material role (default `inset`), `ticks` | the ruler's `fillRect (surface.strip)` |
| `selection` | `width`, `color` (default `accent`), `glow` | `drawRect` boxes around the selected track, strip or row; drawn **on the selected thing's own shape** (its radius) |
| `scrollbar` | `width`, `radius`, `color` | JUCE's default scrollbar look |
| `fader` | `track` role (default `inset`), `width` | hand-drawn round-capped fader tracks; caps follow the material's radius |

- Lanes, grid lines and clips stay as they are (they're parts already).
- Mixer strips, the colour mark and the Main strip use `card` and `track.mark` as they do now. Their selection uses `selection`.
- Test (same source test): in views, no `fillAll`, `fillRect`, `drawRect` or `fillRoundedRectangle` that takes a `roles.surface*` colour.
- Readability guard: covers `header` in its part's material. **Clip names** are readable by construction (below), tested once on `textOn` rather than per theme.
- A clip's name is drawn in `clip.name` where that reads at 4.5:1 on the clip, else in white or black, whichever reads better (one fixed colour can't read on every track colour: Signal's lime clips).
- List row highlights are one painter (`paintRowHighlight`), not hand fills.

### 3. Panels and layout (11.13) `[F]`
- **`Panel`** (`src/ui/Panel.{h,cpp}`): the container for a zone. It owns a header (name; later the drag handle, tab strip and collapse chevron) and holds one content component.
  - It paints its zone's `panel` material.
  - Its **content insets** are the largest of: `cornerPadding (radius)`, stroke width, inner bevel size, decal `size + inset`, and `space.s`.
  - The content never draws in the inset band, so corners, bevels and screws stay clear.
  - Cards inside get the same rule from the `card` material: `Panel::insetsFor (const Material&)` is one function used by both.
- **Layout from JUCE**: views lay out with `juce::FlexBox` and `juce::Grid` (part of JUCE, no new dependency), with gaps from `space.*`. A control's width comes from its text (`ThemeText::width` plus padding), with token sizes as minimums only. Chips wrap into **balanced rows**, never one orphan.
- **The main window** is a small **layout tree** (`Workspace`, data): splits (row or column, with sizes) of panels. Today's arrangement is the default tree:
  - transport across the top;
  - the browser beside the view;
  - the device panel below;
  - the status strip at the bottom.
  
  `gap` spaces the panels. 11.3 later makes the tree editable (drag, dock, tab groups, float, collapse, saved workspaces) and saves it. Here it's only built and laid out.
  - A split gives each panel its own size along it (the strips their content's height plus the panel's insets; the browser its width) and the rest to the view. Each panel gets a divider on the sides it shares with a later panel, while docked.
  - Panel titles (DRAFT): Sounds, Arrangement / Mixer / Beat, Devices. The view in a window of its own takes its panel with it.
- **Settings** is laid out by the same `Panel` and FlexBox rules: section cards with a header, a label column, `space.m` between rows and `space.l` between a row and its hint, hints aligned to the controls. **Settings spacing is fixed** (its own zone's `space` scale, not `adjust.space`) so a dense theme can't crush it (DRAFT).
- The menu bar, transport and status strip are panels too, with no header. The menu bar and status strip hold one line of body text; the transport one row of controls.
- Mixer strips and device cards keep their content inside `Panel::insetsFor` of their card material (device cards never tighter than `space.m`).

### 4. Painter parity (11.14)
- **Edge light** paints the whole side facing the light, corners included: the shape minus itself shifted by the edge width towards the light, clipped to the shape. That's the prototype's inset-shadow look. `straightRunOnly` goes.
- **Pixel ring**: when the knob material is `pixel`, the value ring is drawn as stepped cells on the same 8 × 8 grid ratio, not as a smooth arc.
- **Switch and slider thumbs** ask for a circle (as knob caps do), so a pixel material steps them. Like a knob cap, a thumb stays round in a square theme; its fill, outline and depth follow the material.
- **Concentric content**: thumbnails, fields and screens painted inside a rounded card take `concentricRadius`.
- The audit's `index.html` puts the prototype's shot and the app's side by side, so each of these is checked by eye.

### 5. Data and words (11.15)
- **Colour fields** show a swatch and a plain name: "Theme: Magenta" for a palette entry, "Theme: Control surface" for a role (a table of plain names, one per role, in `Theme.cpp`), and the hex for a literal. Never `n1` or a role key. The Code tab keeps the real keys.
- **Zone track colours** reach the track marks and the mixer's strips in that panel.
- **One background in screen space**: the backdrop is computed for the main window's display area, and each window (Settings, view windows, pop-ups) paints the slice under its own screen position. A window over another display gets the field extended past the edge. A moving background stays one field.
- **Empty states** (DRAFT): the device panel with no devices shows one line ("No devices on Track 1 · + Device") at its top and keeps the height you gave it (it shrank to that line until 10.1, so it couldn't be made taller). The mixer's empty area shows nothing, and strips sit left with Main at the right, as now. The Beat view's "Select a beat track…" sits in a card, not mid-void.

### 6. Presets retuned on real content (11.16)
- Each preset is checked on the demo song at 150% against its prototype shot and retuned **in the app** (theme files, live reload). Values may move; names stay DRAFT.
- Every preset in both modes passes the readability guard, which now includes headers.
- The Settings window is one panel, like each of the main window's, so no text sits on the bare background (its title row did, unreadable on Graphite light, whose background was missing).

### 7. Frame cost (11.17)
- `frames.txt` for every preset on the demo song: each must meet theme-engine.md's budgets on Stephen's PC (while playing ≤ 4 ms a frame, Lava with motion ≤ 8 ms; a whole-window repaint ≤ 16.7 ms), all means. Run with Release and the app closed, since a running Release copy locks the exe.
- If whole-panel effects miss the budget, they stop re-rendering the whole panel per repaint (e.g. scanlines become a vector overlay drawn in the panel's `paintOverChildren`; tint and bloom render only the repainted area). Show Stephen the numbers first if the fix changes how an effect looks.
- **Baseline (2026-12-04, Release, whole-window repaint at 150%, demo song, mean/worst ms):** every preset misses the budget, so the cost isn't only the effects. Profile before fixing.

  | Preset | Arrangement | Mixer | Beat |
  |---|---|---|---|
  | Graphite | 6.2 / 11.6 | 8.7 / 12.2 | 5.0 / 6.6 |
  | Graphite light | 6.0 / 7.5 | 8.8 / 12.2 | 5.2 / 6.1 |
  | Console 70 | 9.0 / 11.2 | 13.7 / 17.0 | 8.6 / 10.1 |
  | Lava | 27.4 / 32.9 | 28.7 / 37.1 | 26.8 / 33.1 |
  | Orbit | 13.9 / 15.2 | 8.7 / 10.7 | 6.0 / 10.0 |
  | Porcelain | 10.0 / 12.7 | 12.0 / 14.8 | 6.9 / 8.6 |
  | Porcelain dark | 10.9 / 13.3 | 12.8 / 14.8 | 8.0 / 9.1 |
  | Signal | 9.7 / 12.1 | 9.8 / 13.9 | 4.2 / 5.8 |
  | Terminal | 31.1 / 35.0 | 8.8 / 10.2 | 5.2 / 8.1 |

  Measured before the device faces (10.2) landed.
- **After the first fixes (2026-12-08, same method, device faces included):** edge-light and bevel bands became cached masks, and glass levels are drawn straight from the field at blur resolution (theme-engine.md "Render caches"). Arrangement / Mixer / Beat, mean ms: Graphite 5.0 / 7.4 / 3.7, Graphite light 5.0 / 7.4 / 3.7, Console 70 7.6 / 12.0 / 7.1, Lava 20.4 / 23.4 / 18.8, Orbit 15.9 / 10.8 / 7.8, Porcelain 9.2 / 11.6 / 6.8, Porcelain dark 10.0 / 11.0 / 7.2, Signal 8.8 / 9.1 / 3.1, Terminal 22.1 / 7.2 / 4.2.
- **Part 2 (2026-12-08, same method):** three look-neutral fixes, checked by pixel-diffing every screen before and after.
  - Terminal's track area rendered through an offscreen image only for its scanlines (about 10 ms); they're now a `PanelScanlines` overlay.
  - Bloom alone no longer uploads its artwork as an image: the CPU copy only feeds the glow, and the artwork draws again straight onto the screen. The threshold and blur loops work on raw pixel rows.
  - Lava's field works out each light once per image instead of per pixel, the glass level saturates in the same pass, and the colour behind each surface comes from colours worked out once per frame.

  The only pixels that changed are waveform edges in Terminal and Orbit: they're now drawn by the GPU, as in every other preset. Painting the glow's copy straight at quarter size was faster still, but it dims a thin line's glow (Orbit's playhead) to about a quarter, so it stays full size. Moving bloom artwork into a GPU image made Orbit slower (16 → 19 ms): each of about 15 glowing items per frame waited for its own readback.

  Arrangement / Mixer / Beat, mean ms: Graphite 4.9 / 8.4 / 3.6, Graphite light 4.8 / 7.2 / 3.6, Console 70 7.2 / 12.1 / 7.3, Lava 10.8 / 15.5 / 9.7, Orbit 13.0 / 10.1 / 7.2, Porcelain 8.6 / 12.6 / 7.9, Porcelain dark 9.7 / 11.3 / 7.2, Signal 9.0 / 8.8 / 3.1, Terminal 10.6 / 7.2 / 4.0. Runs vary by about ±1 ms.
- **Part 3 (2026-12-08): finished surfaces cached.** Each surface's fill, reflection, inner shading, bands, stroke and decals are drawn once into an image and drawn 1:1 after that. The key is a hash of the draw commands themselves (to 1/64 px, plus the renderer), not a list of material inputs that could fall out of date. Pixel-diffed against part 2: identical apart from run-to-run content (status bar, audio device name) and one Orbit panel whose edge sits on a half physical pixel. Drawn directly, its top corner arm smears across two rows; from the cache it's one row. A surface's first frame is drawn directly, so that panel differs by a row between its first frame and later ones.

  Arrangement / Mixer / Beat, mean ms: Graphite 3.5 / 4.4 / 2.2, Graphite light 3.6 / 4.3 / 2.2, Console 70 4.7 / 7.1 / 3.7, Lava 7.7 / 8.3 / 7.4, Orbit 9.0 / 6.7 / 4.3, Porcelain 6.2 / 7.7 / 4.1, Porcelain dark 6.9 / 9.6 / 6.8, Signal 8.7 / 7.5 / 3.1, Terminal 9.4 / 4.7 / 2.6.
- **What's left after part 3:** the surface cache took about a third off most presets. Graphite meets the budget on two of three screens, but most presets are still 4–9 ms. Candidates:
  - Buffer static panels (`setBufferedToImage`), so a window repaint redraws only what changed. Look-neutral; whatever reads the background under it must invalidate when the background moves.
  - Signal's and Terminal's arrangements (about 9 ms) and Orbit's are dominated by their post effects; profile those next.
  - Find why some panels' edges sit on half physical pixels (the Orbit corner above): the snap should put every surface on whole ones. Until then, the cache draws such a surface slightly differently from its first, direct frame.
- **Closed (2026-12-09, decisions.md):** measured as the budget says, during playback. The audit now also plays each view for a second (master and click off for it, then put back). Mean ms while playing, Arrangement / Mixer / Beat: Graphite 0.7 / 0.7 / 0.3, Graphite light 0.6 / 0.7 / 0.3, Console 70 0.9 / 1.1 / 0.4, Orbit 1.4 / 1.5 / 0.7, Porcelain 1.1 / 2.6 / 0.4, Porcelain dark 2.0 / 3.6 / 0.3, Signal 2.3 / 0.7 / 0.3, Terminal 1.5 / 0.8 / 0.3: all within 4 ms. Whole-window means are 2–10 ms, within one 60 Hz frame. **Lava misses:** 9.2 / 10.6 / 9.0 while playing, against its 8 ms, since its motion repaints the whole window every frame (worst frames up to 19 ms). Stephen accepted that for now: the remaining fix is a smaller field (a look change), left for the Graphics revisit.
- **Before part 3 (per whole-window frame, 150%):** no single cost dominates any more. A frame is 60–170 surfaces, 50–130 labels, 15–25 knobs and 15–45 buttons, each a few draw calls, about 10–30 µs apiece. Timers can't split it finer, because the GPU's waits land on whichever call comes next. The budget needs fewer draw calls per frame, not faster ones. Candidates, for Stephen's call:
  - (Done in part 3) cache each finished surface as one image.
  - Lava's remaining moving-background cost (field about 2.5 ms, glass level about 1.5 ms) drops further only by rendering the field smaller, a look change.
  - Watch: band masks are keyed by exact size, so a zoom or resize misses the cache for every clip until it settles. Profile a zoom drag before relying on them for clips.

## Tests
- Source rules: no raw text drawing outside `ThemeText` and the LookAndFeel; no raw surface fills or outlines in views.
- `ThemeText`: Terminal's `case: uppercase` uppercases a `title`, never a `readout`; tracking widens `width`.
- `Panel::insetsFor`: radius 22 → at least 6; a 2 px bevel → at least 2; a screw decal of 10 px at inset 4 → at least 14.
- Balanced wrap: 7 chips that fit 6 per row make rows of 4 + 3.
- Readability: every shipped preset's headers pass in both modes; clip names read at 4.5:1 on any fill (`textOn` test).
- Background slice: two windows at different screen positions sample the same colour at the same screen point.
- Existing theme tests stay green; Graphite's snapshot is unchanged apart from intended fixes (the commit says which).

## Steps
- **11.10** The audit: demo song, Settings over the main window, `tools/audit.ps1`, side-by-side `index.html` with the prototype.
- **11.11** Text through `ThemeText`; source-rule test.
- **11.12** Surfaces: `header`, `ruler`, `selection`, `scrollbar` and `fader` parts; source-rule test; readability guard for headers; clip names by construction.
- **11.13** `Panel`, insets, FlexBox and Grid layout, measured widths, balanced wrap, the default `Workspace` tree, Settings on the same rules. `[F]`
- **11.14** Painter parity: edge light, pixel ring, thumbs, concentric content.
- **11.15** Data and words: plain colour names, zone track colours on marks, one screen-space background, empty states.
- **11.16** Presets retuned on the demo song at 150%.
- **11.17** Frame cost measured, and fixed where over budget.

**Done when**, on Stephen's PC at 150%, the audit shows no defect from theme-diagnosis.md on any preset or screen. Every theme-engine.md "Done when" item still holds. Stephen's playtest of the seven presets finds nothing that reads as "half-built".
