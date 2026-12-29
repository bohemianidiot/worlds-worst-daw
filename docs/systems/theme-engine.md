# Theme engine (roadmap 11.4–11.8)

> **History (since 2026-12-29).** The app no longer works this way: [graphics.md](graphics.md) is the spec for themes, the Look panel, containers and drawing cost. Kept for the reasons and research behind what was carried over, which graphics.md lists under "What is kept". Don't build from it.

Status: **approved for building** 2026-12-03 (Stephen: "let's implement it"); preset looks, names, stock fonts and default values stay **DRAFT taste**. Revised six times on 2026-12-03 after Stephen's playtests of the prototype (tiers and the style editor, universal effects, parts, a colour system with a picker and library, explicit saving, artwork-only pixels; then plain menus, a gradient builder, freeform backgrounds with a light point, separate shadow and inner shading, border and decal controls, heading fonts, and effects you aim at panels or kinds of artwork; then contrast-keeping line colours (`ink`), panel and card surfaces on the Settings tab, pixels that keep thin lines, a dither you can see, a tunable edge light, and no blend modes; then per-setting undo and reset, a Detail level for grid lines, ticks and dividers, and a direction for opening every on-screen element to styling; then Light and Dark on every theme, one wave polarity per panel, clip glow, effects aimed at kinds of thing with bloom kept to lit things, and five font slots with their own sizes). Extends [theme.md](theme.md) (tokens v1, built in 1.3–1.4), which stays true for everything this file doesn't change. The format, the pipeline, the rendering rules and the Appearance page are Claude's design for Stephen to mark up. Every preset's look, name and the default values are **DRAFT taste** (CLAUDE.md "Taste sections"). The adoption pass that puts every screen on this engine is [theme-adoption.md](theme-adoption.md) (11.10–11.17). The prototype is `prototypes/theme-engine/index.html`. Open it in Edge; `index.html#Lava` or `#Porcelain/dark` opens straight into a look.

Stephen's brief: "the happy marriage of Android or Linux and Apple". Complete freedom for people who write their own theme, and a clean, understandable settings page with presets for everyone else. Everything combinable, with good performance. The four reference boards are kept outside git at `%USERPROFILE%\Documents\WorldsWorstDAW-references\theme-boards\1–4.webp`.

## What Stephen will notice

- **Appearance becomes a real page** (Settings → Appearance) with three tabs: **Settings**, **Style** and **Code**.
- **Settings** holds the quick, whole-window controls:
  - a **gallery of presets** with live thumbnails;
  - **Colour:** mode (Dark / Light, on every theme), accent, intensity, and where panel colours come from;
  - **Track colours:** your own list, or generated from a colour range;
  - **Background:** solid, a gradient you build on a bar (any number of colour stops, any direction), or freeform (soft points of colour you drag, with motion; lava is freeform that moves). One freeform point can be **the light**: everything is lit from its side, and when it drifts the light moves with it;
  - **Panels:** a look (each explained in a line), corners, gaps, borders with their width, colour and bracket length, and corner decals with their size and colour. Decals and corner brackets can be on together;
  - **Depth & light:** shadows (outside) and inner shading (inside) as separate sliders, glow, edge light, glass blur, a light-direction dial;
  - **Type & density:** an overall text size, then five kinds of text (main, headings, lists and files, numbers, buttons and tabs), each with its own font and size. A font button opens a list where each font is drawn in itself: stock fonts (Windows ones and a few Google fonts with flair), plus Add a Google font… and Load a font file…;
  - **Effects:** pixels, dither (with a monochrome switch), scanlines, bloom and screen tint, each with an **On** row: the kinds of thing it covers (lit things, screens, clips, meters, knobs and faders, whole panels, the background). Text and buttons that aren't on are never touched unless you pick Whole panels;
  - a **Rendering cost** line says, in words, what the current look costs.
- **Style: right-click anything, choose Style…** The window's right-click menu holds the thing's own commands (MIDI map…, Rename track…) and Style items for it, its panel and everything. The Style tab shows the **tiers** under the click, widest first: Everything › the panel › each kind of thing it sits in › the thing itself (Everything › Devices › Card › Knob). Pick a tier and edit it with the same full set of controls at every tier (colour, opacity, gradient, glass, corners, outline, shadow, glow, edge light, grain, text colour). **Where** narrows any edit to the panel you clicked. Things that aren't surfaces (a track, clips, meters, the playhead, knob rings) have their own controls. The Settings window itself offers no Style items: it's styled with the rest of the app, from Everything.
- **Menus are plain.** Right-click menus, the colour picker and other popovers look the same on every theme: opaque, in the window theme's card colour and text, a hairline edge and a soft shadow. No decals, glow, grain, glass or zone colours. Opaque even on glass looks, whose card colour is see-through (Lava's is white at 5 %): the fill is the card colour laid over the background's solid base (`menuFill`), for menus, tooltips, alerts and popovers alike; a test checks every preset in both modes (9.0 fix: menus were see-through on Orbit and Lava).
- **One colour picker everywhere:** the theme's colours, the track colours, your recent and saved colours, and your colour groups. Your colour library belongs to you, not to a theme.
- **Edits are a draft until you save.** The header shows the theme's name and "unsaved changes". **Save as** writes a theme file of your own (built-in presets are never changed); **Save** updates your own theme; **Revert** drops the draft; **Delete** removes your theme. The Code tab shows the draft as theme-file lines and takes edits as you type; your saved theme files live in your themes folder and reload when you edit them in any editor (1.4's live reload).
- **Looks that can't happen today:**
  - hollow line frames with corner brackets;
  - soft white-on-white depth;
  - frosted glass over moving coloured light;
  - saturated panels each in their own colour;
  - rubber buttons with real shadows and a glossy screen;
  - pixel-art screens with dither and scanlines;
  - combinations of any of these, per zone.
- **Every setting can be undone or reset on its own.** Right-click a setting's row: **Undo** steps that one setting back (its own history, not the app's), **Reset to theme** drops your edit. Double-clicking the setting's name resets it too.
- **Detail** sets how many lines the window draws, from **Bare** (a clean floating void, no grids or guides) to **Cockpit** (sixteenth-note grid, ticked meters, gridded device screens, divided lists). Each kind of line follows it or takes its own value.
- **Graphite still looks exactly as it does now** and costs no more to draw. Effects are opt-in per theme.

## Concepts

A theme is layered. Each layer only names the one before it:

1. **Palette:** raw colours (`accent`, `n1`, `orange`). Unchanged from v1.
2. **Roles:** what colours mean (`text.primary`, `surface.card`, `meter.ok`). Unchanged from v1, plus four surface roles (below).
3. **Materials:** how a kind of surface is painted. A material has fill, glass, stroke, edge light, shadow, inner shading, glow, decals and grain. Components ask for a material by its role (`panel`, `card`, `raised`, `active`, `inset`, `knob`, `screen`), never for a colour.
4. **Parts:** things that aren't surfaces but carry style: a track (its colour mark and lane tint), clips, meters, the playhead, knob rings. Each has a few named keys (`parts`).
5. **Zones:** a part of the window (transport, browser, arrangement, mixer, devices, beat, settings), shown to Stephen as a **panel**. A zone is a theme overlay scoped to that part, so it can change any palette entry, role, material, part or post effect there.
6. **Post effects:** an optional image pass: pixels, dither, scanlines, bloom, tint. Set once for the whole window, and every zone wears it unless that zone has its own.

**Tiers.** Every edit lands at one tier. Your edits beat the theme's at every tier (an edit to every clip changes the clips inside a panel the theme styled specially), and among your own edits the narrower tier wins: the whole window (`materials.*`, `parts.*`, `post`) → a zone (`zones.<z>.…`) → one kind of thing. "Everything" is not a separate key: it writes the same value into every material at once, so each kind can still be refined afterwards. This is what the style editor walks through.

Around them sit four more parts:
- `background`: what's behind the panels;
- `light`: one light direction for every shadow, edge highlight and reflection;
- `cables`: patch-cable lines between devices and routes;
- `adjust`: the meta-parameters, multipliers and picks that the Appearance page edits.

`variants` lets a theme ship its light or dark twin.

## Theme files, format 2

UTF-8 JSON, as in v1, with `"format": 2`. Shipped presets are `resources/themes/graphite.json` and `resources/themes/presets/preset-*.json`. User themes are `%APPDATA%\WorldsWorstDAW\themes\*.json`, or a folder `themes\<Name>\theme.json`, which may sit beside the SVG decals and fonts it uses.

```json
{
  "name": "Lava", "format": 2, "extends": "Graphite", "mode": "dark",
  "palette":  { "accent": "#FF3D9A", "accent2": "#FF8A1F", "violet": "#7B3DFF" },
  "roles":    { "surface": "#120F18", "text.primary": "#F6F2FA", "highlight": "accent@0.25" },
  "tracks":   ["#FF3D9A", "#FF8A1F", "#7B3DFF"],
  "trackRange": null,
  "parts":    { "clip": { "fill": 0.55, "wave": "ink", "radius": 8, "outline": 0 },
                "track": { "mark": { "show": true, "width": 3, "radius": 2, "inset": 6, "glow": 0 }, "lane": 0 },
                "meter": { "width": 6, "radius": 0, "glow": 0 }, "playhead": { "width": 1, "glow": 6 },
                "knobArc": { "show": true, "width": 3 } },
  "type":     { "ui": "Inter", "readout": "JetBrains Mono", "size": 12, "case": "none", "tracking": 0 },
  "light":    { "angle": -45 },
  "background": { "kind": "freeform", "base": "n1", "grain": 0.08, "motion": 0.4, "spread": 0.45,
                  "lights": [ { "x": 0.15, "y": 0.2, "r": 0.55, "color": "accent", "a": 0.75, "light": true } ] },
  "layout":   { "gap": 12 },
  "materials": {
    "panel": { "fill": "glass", "glass": { "blur": 36, "tint": "#0C0A12@0.5", "reflection": 0.25, "saturate": 1.3 },
               "stroke": { "width": 1, "color": "#FFFFFF1A", "style": "full" },
               "edge": { "top": "mix(backdrop, #FFFFFF, 0.6)@0.4" },
               "shadow": { "kind": "drop", "size": 40, "offset": 14, "color": "mix(backdrop, #000000, 0.75)@0.6" }, "radius": 22 }
  },
  "zones":    { "devices": { "palette": { "accent": "#FF8A1F" } },
                "arrangement": { "adjust": { "look": "screen" }, "post": { "scanlines": 0.25, "bloom": 0.35 } } },
  "post":     { "bloom": 0.3 },
  "cables":   { "style": "curve", "width": 3, "colors": ["#FFFFFF"], "glow": 0.5, "sag": 34 },
  "adjust":   { "look": "theme", "radius": 1, "shadow": 1, "inner": 1, "glow": 1, "edge": 1, "blur": 1, "vibrance": 1,
                "space": 1, "text": 1, "border": "theme", "decals": "theme", "zoneColours": true,
                "fonts": { "num": "Orbitron" }, "sizes": { "head": 1.2 }, "flip": false },
  "variants": { "light": { "mode": "light", "palette": { "...": "..." } } }
}
```

### Colours
A colour value is any of:
- `#RRGGBB` / `#RRGGBBAA`;
- a palette name;
- a **role name**, which is new: materials, zones and other roles may name roles, and resolution stops after 10 hops with a problem;
- `name@alpha`, which multiplies that colour's alpha (`text.primary@0.2`);
- `mix(a, b, t)`, which interpolates in sRGB and may nest (`mix(accent, #000000, 0.3)`);
- `backdrop`: the background colour under the centre of the thing being painted. Only allowed inside materials. It makes shadows, edge light and glass tints match coloured lighting (board 1);
- `ink` / `ink.light` / `ink.dark`, each with an optional `@alpha`: a colour for **lines drawn on a surface** (waveforms and notes on clips, drawings on device screens), mixed 20% towards the surface so it stays in its hue. `ink.light` and `ink.dark` are always light or dark. Plain `ink` picks one for you, **once per panel, for every clip in it**: light if the panel's clips are dark on average, else dark. The average is over the track colours as drawn: each clip fill over the lane over its panel's fill over the window background (translucent layers, like Orbit's near-clear panels, must never be read as solid). So a yellow clip among dark ones keeps the same light waves as its neighbours. On a screen, `ink` is picked against that screen's fill over what's behind it;
- `none`.

**Lines never vanish.** Wherever a fixed line colour meets its surface (a clip's `wave`, a screen's drawing colour, which is its `text` or else `accent`), it's drawn as you set it, unless it falls under 1.3:1 against that surface (orange waves on an orange clip), where it's drawn as `ink` instead.

### Icons
The app's icons have names (`src/ui/theme/Icons.cpp`: record, mute, solo, input, automation, takes, bus, loop, star, play, stop, punch, overdub, capture, metronome; since 14.1 the waves, filter types and an EQ's bands; DRAFT shapes) and are drawn as vectors in their button's text colour. A theme can draw any of them its own way: `"icons": { "mute": "M3 3 L13 13 M13 3 L3 13" }`, SVG path data in a 16-unit box, stroked; `fill:` before it fills it instead. The `icon` part (element `window/icon`, *Icons*; Settings ▸ Appearance ▸ Icons) has the lines' weight, letters instead of icons on track and transport buttons, and the mark on folds and drop-downs: a triangle (the default) or a chevron, and its size.

### Merging
The same rules hold for `extends`, variants, zones, looks and your overrides:
- Objects merge key by key. Anything else replaces: numbers, strings, arrays (`tracks`, `lights`, `colors`).
- **`null` removes** an inherited value: `"stroke": null` means no stroke.
- **Materials merge per property, and each property replaces whole.** `materials.knob.fill` replaces the inherited fill entirely, so a radial fill never mixes with an inherited linear one. A material that leaves `shadow` out keeps the parent's `shadow`.
- **`variants` aren't inherited.** They belong to the file that declares them, so Orbit doesn't get Graphite's light twin.

### Materials
Every key is optional. A missing material falls back to `panel`.

| Key | Value | What it draws |
| --- | --- | --- |
| `fill` | colour · `{ "linear": [c…], "angle": deg }` · `{ "radial": [c…], "at": "x% y%" }` · `{ "mesh": [{x,y,r,color,a}…], "base": c }` · `"glass"` · `"none"` | the shape's fill. Mesh is the lava-lamp / multi-point fill: radial blobs over a base. |
| `opacity` | 0–1, default 1 | multiplies the fill's alpha. The background shows through unblurred: the cheap way to translucency (no backdrop cache, no blur). |
| `glass` | `{ blur 0–64, tint colour, reflection 0–1, saturate 0.5–2 }` | with `fill: "glass"`: the backdrop under the shape, blurred, saturated, then tinted |
| `reflection` | 0–1 | a diagonal sheen from the light side (glossy screens, glass) |
| `stroke` | `{ width 0–4, color, style: "full" \| "corners", length }` | outline, or only corner brackets of `length` |
| `edge` | `{ top: colour, bottom: colour, width 1–8, soft 0–12 }` | an inner highlight `width` px wide (default 1) on the side facing the light, and shade on the far side (v1's `highlight`/`shade`), blurred by `soft` px. It sits just inside the outline, which would otherwise cover it. |
| `shadow` | `{ kind, size, offset, strength 0–2, color \| light + dark }` | **outside** the shape: `drop` (a shadow away from the light, in `color`) or `soft` (a `light` and `dark` pair, the soft-UI look) |
| `inner` | `{ kind, size, offset, strength 0–2, light, dark }` | **inside** the shape: `inset` (pressed in), `bevel` / `bevelIn` (hard two-sided pixel bevel of `size` px, raised or pressed). A material can have a shadow and inner shading at once. |
| `glow` | `{ size, color, strength 0–1 }` | soft outer glow / bloom around the shape |
| `decals` | `{ kind: brackets \| dots \| crosses \| screws \| squares \| diamonds \| ticks \| notches \| path, path: "<SVG path>", size, width, color, inset }` | a mark at each corner, mirrored per corner, drawn **over** a corner-bracket stroke (the two never replace each other). `inset` < 0 places it outside the shape. `path` is SVG path data in a 16-unit box, or `"file:corner.svg"` beside the theme: the way to add decals without code. |
| `grain` | 0–1 | noise over the fill |
| `padding` | 0–48 | inner padding at least this wide, beyond what corners, stroke and decals need: a panel without decals that sits beside decalled ones keeps its content in line with theirs (Console 70's arrangement screen) |
| `text` | colour | text colour inside this material (a saturated screen with dark text). It beats the colours a button sets for its state (record red, solo accent): a theme that fills lit buttons with the accent sets it so their labels stay readable |
| `radius` | 0–64, or 999 for fully round | corner radius. Fully round is half the short side on controls (short side ≤ 48 px) and 16 px on anything bigger, so a large box never becomes an oval. |
| `shape` | `"round"` (default) or `"pixel"` | `pixel` draws a round control (a knob) as a stepped circle on an 8 × 8 grid of vector cells: round, but pixel art. Edge cells facing the light take the `inner` (else `shadow`) light colour, those facing away its dark one. |

**Corners move content.** A material with corners keeps what's inside clear of them:
- `panel`, `card` and `screen` keep what they hold `space.m` in, or `min(radius, 40) × 0.29` plus the outline (the inset at which a corner's curve clears a square box), or their own padding, whichever is largest (`containerInset`);
- a box sitting in its container's corner follows the container's curve: its radius is the container's less its distance from the edge (concentric corners), never under 3 px, and square in a square one. `"radius": "nest"` says so in a theme file; every shipped theme's `card` does (graphics.md "Containers").

**Light belongs to the scene, not the control.** Shading, edge light, reflection and shadows come from `light.angle` and never turn with a control. A knob's body stays still and only its pointer and ring rotate, so the lit side of a knob stays lit at any value.

**Material roles**, and what components use them for:

| Role | Used for |
| --- | --- |
| `panel` | each zone's container |
| `card` | device cards, mixer strips, Settings sections |
| `raised` | buttons, combo boxes, fader thumbs, pads |
| `active` | a raised control that's on or selected |
| `inset` | fields, meter and fader tracks, switch tracks |
| `knob` | knob caps and slider thumbs |
| `screen` | readouts, device faces, the position display |

**Migration from format 1:**
- `surfaces.raised`, `raisedHover`, `pressed`, `inset` and `strip` map to the `raised`, `active`, `inset` and `panel` materials. Each becomes a `linear` fill plus `edge`.
- v1 files keep loading unchanged. The migration happens in the resolver, not on disk. A test checks that Graphite v1 and Graphite v2 resolve to identical paint.

**New roles:** `surface`, `surface.card`, `surface.control`, `surface.field`. Stock looks fill from these. v1's `surface.panel` / `surface.field` keep their meaning, and `surface` defaults to `surface.strip`.

### Background
`background.kind`:
- **`solid`:** `base`.
- **`gradient`:** `gradient: { angle, stops: [{ color, at }…] }`. `angle` is in degrees as in CSS (0 = towards the top, 90 = towards the right, 180 = downwards). `at` is 0–1 along a line through the window's centre at that angle, just long enough that the corners take the end colours. Any number of stops, at least two.
- **`freeform`:** `base` plus `lights` (points). Each point is a radial glow at `x`, `y` (window fractions) with radius `r` (fraction of the longer side) and alpha `a`. It blends with screen on a dark base and multiply on a light one. `spread` 0.05–0.9 is how full the glows are (where the falloff reaches 60%): low is a soft haze, high is the fuller lava-lamp blob. `motion` 0–1 makes the points drift; 0 is still.

A point with `"light": true` (at most one) is **the light**: see Light. `grain` 0–1 adds noise over everything. Freeform with no `lights` listed defaults to three points drawn from `accent`.

### Light
`light.angle` is in degrees, clockwise from up, measured to where the light comes from (−45 = top-left). **If the background is freeform and a point is marked `light`, the angle comes from that point instead:** the direction from the window's centre to the point, in window pixels. With motion, the light follows the drifting point (re-resolved at the backdrop's repaint rate, 4 times a second is plenty), so shadows and edge light swing with it. The angle sets:
- drop-shadow, soft-shadow and inset offsets;
- which side `edge.top` and a bevel's light side are on;
- the sheen direction of `reflection`.

### Layout, type, tracks, parts, cables
- **`layout.gap`** (0–32): space between zones. 0 is today's docked panels with dividers. Above 0, panels float on the background as modular tiles (board 1).
- **`type`:** adds `case` (`none` / `uppercase` / `lowercase`), `tracking` (em) and `head` (the heading font; unset = `ui`) to v1's fonts and sizes. `type.size` is the body size; v1's named sizes scale with it. **Headings** are panel titles, device names and track names.
- **`tracks`:** v1's `track.palette`, moved to the top level so a zone can recolour tracks. New tracks take them in order.
- **`trackRange`:** `null`, or `{ hue 0–360, span 0–360, sat 0–1, light 0–1, count 2–12, shuffle }`. When set, `tracks` is generated: `count` colours spread evenly from `hue` across `span` degrees at that saturation and lightness, in order, or shuffled by the seed `shuffle` (so the result is repeatable). Editing a colour in `tracks` turns a range into a plain list (Keep as list does the same).
- **`parts`:**

  | Part | Keys | What |
  | --- | --- | --- |
  | `clip` | `colour` (`track`, or `role`: Graphite's `clip.fill` roles), `fill` (alpha of the track colour, drawn translucent over the lane, so grid lines show through; effects aimed at clips work on that translucent colour), `repeat` 0–1 (a looped MIDI clip's notes after the first time round), `muted` 0–1 (a muted clip's strength, name and all, in the Arrangement and the Session grid; DRAFT 0.35), `start` 0–4 px (notes: a line down where each note begins, in the `wave` colour; Graphite 2, DRAFT), `wave` (colour, default `ink`; in Settings and the style editor: Contrast / Light lines / Dark lines / a colour), `radius`, `outline` (px, in the track colour), `glow` (px, in the track colour) | arrangement clips |
  | `track` | `mark: { show, shape, width, radius, inset, glow, wash, colour }` (`shape`, 2026-12-23: `bar` down the edge; `dot` beside the name, three times `width` across, which moves the name along; `wash`, the colour fading in from the edge, `wash` strong; Lava washes and Porcelain has dots, DRAFT, as a bar fights their round corners; mixer strips draw the same along their top; `colour`: `track`, every preset's, or `type`, Graphite's audio/MIDI roles), `laneColour` (`track`, the default, or `highlight`: automation lines in their track's colour, or all in `automation.line`; a track colour under 2:1 on the lane gives way to that), `lane` (0–0.4: the lane tinted with the track colour) | a track: its colour mark on the header and mixer strip, and its lane. A hidden mark keeps its space, so names don't shift. |
  | `meter` | `width`, `radius`, `glow` | level meters |
  | `playhead` | `width`, `glow` | the playhead line |
  | `knobArc` | `show`, `width` | the value ring around knobs |
  | `grid` | `lines` 0–4 | arrangement grid: none, bars, beats, eighths, sixteenths |
  | `meter` (also) | `ticks` 0–24 | tick lines across level meters |
  | `screen` | `grid` 0–12, `guides` true / false | a grid of divisions over device screens; a screen's own guide lines (the EQ's level lines) |
  | `list` | `dividers` true / false | lines between list rows (the browser, menus of items) |
  | `header` | `material` (a role, default `card`), `divider` true / false | track headers and the corner above them (theme-adoption.md) |
  | `ruler` | `material` (default `inset`), `ticks` true / false | the arrangement's ruler |
  | `selection` | `width` (0 hides it), `color` (default `accent`, moved towards white or black until it reads 3:1 on the panel; one you set is kept) | the outline on the selected track, strip or row, on its own shape, and the edges of a stretch of time or the edit cursor. **Crisp in every theme** (Stephen, 2026-12-27): it had a `glow`, which Porcelain used and which blurred it; an older theme that has one still opens |
  | `scrollbar` | `width`, the whole bar as `size.scrollbar` is (0: `size.scrollbar`), `radius` (−1: fully round), `color` (default `edge`) | scrollbar thumbs, the element `window/scrollbar` (graphics 6.2, so *Pick a part* names one) |
  | `fader` | `track` (a role, default `inset`), `width` (0: `size.sliderTrack`) | fader and slider grooves; their ends follow the material's radius |
  | `curve` | `width` (in `line`s), `point` (px; 0: `size.fadeHandle`), `fill` 0-1 (the colour under it), `glow` | automation and note-lane curves (element `arrangement/automation`) |
  | `drop` | `faint`, `lit`, `wash` 0-1, `width` (in `line`s), `color` (unset: the accent) | where a dragged panel, part or lane can land (element `window/drop`) |
  | `tab` | `back` (a role, default `inset`: the box the selected tab sits in; the others are quiet words), `outline` true / false (that box's outline), `focus` 0–6 px (the accent line along the selected tab's foot while its group has focus, and under a lone panel's title; 0 hides it) | panel tabs and workspace tabs (docking.md; element `window/tab`, 9.0 and 9.0d, DRAFT look) |
  | `float` | `outline` (a colour, default `edge`), `shadow` 0–48, `offset` 0–24, `darkness` 0–1 (0: none; DRAFT 8, 2, 0.3, times the Shadows setting) | a panel floating over the others (docking.md) |

  A `grid`, `ticks`, `screen` or `dividers` key left unset **follows `adjust.detail`** (see Adjust).

  **The Session grid (session.md)** draws in the arrangement's zone: `arrangement/session/cell` (the `clip` part), `arrangement/session/empty` (inset), `arrangement/session/recording` (inset: a cell being recorded into), `arrangement/session/head` (the `header` part: the row of track names and the stop row), `arrangement/session/scene` (raised) and `arrangement/session/progress` (the `playhead` part). `arrangement/back` (raised) is the Back to arrangement button on a dimmed lane.
  **The Audio panel (time-and-pitch.md)** draws in the arrangement's zone: `arrangement/audio/sound` (the `clip` part: the sound in the clip's colour) and `arrangement/audio/marker` (the `handle` part: a warp marker's diamond, line and glow). Its tool row's strip is `arrangement/audio/tools` (the header part), styled with the Notes panel's as *Tool rows*. Its Properties are `arrangement/notes/portal`, the one look for that panel.
  **The Guide panel (help.md)** draws in the browser's zone; its section cards are the element `browser/guide`, its section titles the zone's buttons.

  **The Properties panel (properties-portal.md, 9.16)** has elements of its own under `arrangement/notes/portal`: `/tab` (*Tool* and *Settings*), `/block` (a block's title, and the line over it), `/field` (a typed or dragged value), `/check` (a switch), `/icon` (an icon row's button). An element a theme doesn't set follows its material (`inset`, `control`, `active`). Sizes: `portal` (260, its width), `portal.row` (24), `portal.header` (24), `portal.min` (200, the narrowest it drags), `portal.pad` (8), `portal.field` (48), `portal.icon` (14).

  **M12 (2026-12-23):** `arrangement/take` (*Take*, the `clip` part), `arrangement/header/meter` (*Track header meter*, the `meter` part) and `arrangement/range` (*Time range*, the `selection` part: the edges of a stretch of time or the edit cursor, filled with `selection.box`).
  **Note amounts (2026-12-24, modulation.md):** `arrangement/notes/portal/modulation` (*Modulated amount*, the `knobArc` part: the line by a number in Properties showing how far a source takes it, in the source's colour, and its dot; shown or not, its width). A source's own row has a dot of its colour before its name. **Where a note was written (2026-12-24, properties-portal.md):** `arrangement/notes/written` (the `clip` part: `outline`, `fill` its strength, `radius`, `glow`; Graphite 1 px at 55%), in the note's own line colour: the hollow mark behind a note that plays elsewhere, and the ring on its velocity stalk.
  **M13:** `devices/source` (*Modulation source*, the `raised` material) and `devices/modulation` (*Modulation ring*, the `knobArc` part). Sources take the track palette's colours. A slider across fills from its `arcOrigin`, as knobs do. A group's name on a card (*More*, *Filter*) is the label text style in `text.muted` (`text.primary` under the mouse) with the shared chevron. `devices/rack` (*Rack*, the `panel` material) is the surface under a rack and its devices, `devices/chain` (*Rack's chain*, the same material) under each of its chains. `devices/learning` (*Learn mode*, the `clip` part: fill alpha and outline width, in the accent) lies over a card while its + or *Automate a control* waits.
  **The Notes panel (piano roll, notes.md, 8.1)** draws in the arrangement's zone through three elements of its own: `arrangement/notes/note` (the `clip` part: notes, their velocity strength, the selected outline from `selection`), `arrangement/notes/keys` (the `header` part behind the keyboard) and `arrangement/notes/velocity` (the `ruler` part: the velocity lane's well) and, from 8.2, `arrangement/notes/ghost` (the `clip` part: other clips' notes behind these; Graphite sets its `fill` to 0.09 under `elements`). Its grid lines, ruler and playhead are the arrangement's elements. From 13.3 `arrangement/notes/pitchLine` (*Pitch line on a note*, the `selection` part's colour; none: the automation line's). From 9.4a (midi-tools.md) two more: `arrangement/notes/tools` (*Notes tools*, the `header` part: the tool row across the panel's top; its buttons are the zone's toggle buttons, lit by the `active` material, with vector icons in the button text colour) and `arrangement/notes/range` (*Selection span* from 9.6, *Range* before; the `selection` part: the outline of the box round several selected notes or of a time selection's zone, the box's two stretch handles (tabs above its top corners, size `size.edgeGrab`) and the span's edges in the ruler, in the part's colour or the accent; a time selection's zone and the ruler mark are filled with `selection.box`). From 9.4b: a **muted note** is the `arrangement/notes/note` element's outline with no fill (at least a line wide); the **Groove button** is one of the tool row's buttons (and the Beat view header's); the Beat view's groove **Amounts card** is the zone's popover, drawn plain as the `menu` element is; from 9.7 the **operations panel** down the Notes panel's right is `arrangement/notes/operations` (*Note operations*, the `card` material; its section headers, Apply and Discard are the zone's buttons, its sliders the zone's sliders, its labels the body and muted text; size `notes.panel`, 220); the velocity lane's header under the keys is `arrangement/header`, as the corner over the keys is. The `selection` part gets its own editor in the Style tab (Outline width, Glow). Colours: roles `notes.rowBlack`, `notes.rowScale`, `notes.rowRoot`, `notes.outside`, `notes.key`, `notes.keyBlack`, `notes.root`; sizes `notes.row`, `notes.keys`, `notes.velocity`, `notes.toolbar` (24, the tool row's height), `notes.panel` (220, the operations panel's width, 9.7). From 9.4c the **controller lanes** under the velocity lane reuse these: each lane's well is `arrangement/notes/velocity`, its header (chooser, + and x) `arrangement/header` with the zone's buttons, its full name the muted text, pitch bend's centre line `grid.bar`, the curves and points the automation lane's roles; size `notes.lane` (64, each controller lane's height). From 9.5: the Draw button's **menu mark** (a corner triangle) is drawn in its icon's colour; a **lit key** takes the accent (9.9 d); the **lane slider** at the lanes' right is the zone's slider (upright sliders now draw in the fader part's style, filling from the bottom) over an `arrangement/header` column, width `scrollbar`; the **pen readout** is the readout text in `text.primary`; the ruler is dimmed outside the clip with `notes.outside`. No new tokens or elements. From 9.9 e–k: the selection box is the `arrangement/notes/range` element's `selection.box` fill with its two edge lines (width from the part's outline width, colour or accent; the part's Glow reaches the box), no outline; the operations panel's section headers and the Groove picker carry a chevron in `text.faint` (stroke 1.5 lines). From 9.10 the tool row's **options bar** (pen-shape buttons, the divider in `divider`, the step-width drop-down) uses the tool row's own buttons and the zone's combo box; the **tool pointers** are drawn in `text.primary` over a `surface` halo. From 9.10 d the lane headers' **fold arrows** are a `text.faint` chevron that shows a header button's background when hovered (one painter, `paintChevron`, shared with the combo boxes, the operations panel's section headers and the Groove picker: `paintChevron`); the lane slider and its column are gone. From playtest 3 the Notes ruler's **playhead flag** (its grab handle: a triangle `space.s` half-wide and `space.m` tall in the `playhead` role) is no style of its own yet (Style drift, 14-look.md). From 9.12 (properties-portal.md) the operations panel becomes the **Properties panel**, `arrangement/notes/portal` (*Properties*, the `card` material, replacing `arrangement/notes/operations`): its header the `header` part with the title text and a `text.faint` fold chevron; part titles the title text, block headings the label text in `text.muted`, row labels the body text, slider values the readout text in `text.muted`, the dividers between parts `divider`; rows' switches, sliders, choosers and buttons the zone's; adjustment titles `/block` with the fold chevron, their eye, reset and ••• marks drawn as lines in `text.muted`, Humanize's − and + the `/icon` buttons, the notes of the adjustment the mouse is on outlined by `arrangement/notes/adjusted` (*Notes of an adjustment*, 9.17: the `selection` part, `text.primary` unless it has a colour), a dragged tab's landing line `accent`; a slider's **unit button** (9.12b) the zone's button, a **typed field** the `field` element's `inset` material with the body text; the Draw tool's **pen shapes** the zone's toggle buttons with line icons (they left the tool row with its options bar, whose divider is gone); a **clip's colour** (9.12c) the `field` element's `inset` material with a swatch of the clip's corner radius; **note names** the small text, `clip.name` or whichever of black and white reads on the note; the Groove template's field the portal's `inset` material. The panel header's **Properties button** is a header control (an outlined box with its right column filled), `accent` while Properties shows. Sizes `portal` (260, its width; replaces `notes.panel`) and `portal.row` (24, a row). From 9.14 the **lane stack**: headers and its bottom row the `arrangement/header` part, a selected header outlined in the `header` part's selection look, each header's ... button the zone's; the dot by a hidden lane holding data is `arrangement/notes/laneData` (*Lane data dot*, the `selection` part's colour, else `accent`); part grips are the transport's dots (`paintGrip`) and a dragged part's places are docking's drop boxes. Size `notes.laneHeaderMax` (200: how wide the headers may get). From 9.8 the **bend readout** (`Bend 40%` by the handle while a line bends, in automation and controller lanes) is the readout text in `text.primary`, as a moving point's value is; no new tokens.
  **Automation lanes (automation.md, 9.1)** draw in the arrangement's zone through the element `arrangement/automation` (*Automation lane*, the `clip` part: its line and points); rows use the track lane's fill and divider, lane headers the `arrangement/header` element, the lane last clicked the `selectionBox` tint. Colours: roles `automation.line` (the line and its points, the A toggle and On when lit, and the automated mark on knobs and faders), `automation.point` (*Selected automation point*), `automation.off` (a lane that's off, or one with no points); size `automationLane`. From 9.4c (midi-tools.md "Curves") a **bend handle** sits in the middle of a segment: the element `arrangement/automation/handle` (*Bend handle*) with its own part, `handle` (`size`: the diamond across, 0 = the fade handle's size; `glow`), filled in `automation.point`; the Style tab edits it. A track whose automation mode writes (9.2) shows a dot in `state.record` at its A toggle's top right, the automated mark's size. A lane takes its track's colour, which wins over `automation.line` for the line and points (not on Main's lanes, nor where that colour is under 2:1 against the lane); the setting *Automation lines* (`track.laneColour`: Track colour or Highlight, Style tab, Track) puts every lane back on `automation.line`.
  **The timeline rows (timeline.md, 9.3)** sit above the bar numbers and paint as the `arrangement/ruler` element (the `ruler` part), each row its own well with the part's divider; their labels in the corner draw on the `arrangement/header` element. Tempo and signature tags are text in the text roles with a tick in the ruler's tick colour. Size `rulerRow` (one row's height). Markers' flags are the element `arrangement/marker` (*Marker*, the `clip` part: its fill alpha, radius, outline and glow over the marker's colour, the accent unless one is picked from the track palette; the selected one outlined by `selection`; the spot line clipped to the flag's corners), their text in `clipName` kept readable on the flag as clip names are (`textOn` over the real backdrop). Marker guide lines are the element `arrangement/markerLine` (*Marker guide line*: fill alpha and glow of the marker's colour) and the washes behind the lanes `arrangement/sectionShade` (*Section shading*: fill alpha), both in graphite.json's `elements`. A selected tempo or signature tag is outlined by `selection` on the element `arrangement/tempo` (*Tempo tag*). Song sections are the element `arrangement/section` (*Song section*, the `clip` part over the section's track-palette colour, its name drawn as markers' are; the selected one, a drawn new one and a moved one's landing line drawn by `selection`).

- **`cables`:**
  - `style`: `none` / `curve` / `straight` (straight is orthogonal runs);
  - `width`;
  - `colors`: cycled per cable;
  - `glow`;
  - `sag`: px. A cable shorter than 140 px is drawn straight (neighbouring cards in a chain line up); longer ones sag by 15% of the length past 140 px, up to `sag`.

  Cables only join things in the same container (a device chain, the routing view). A cable from one panel into another (a mixer strip into a sidechain input) is never drawn across the window. Graphite's style is `none`.

### Zones
`zones.<zone>` is a partial theme: any palette entries, roles, tracks, parts, materials, `adjust` or `post`. The zones are `transport`, `browser`, `arrangement`, `mixer`, `devices`, `beat` and `settings`, and each new view adds its own. `background`, `light` and `layout` are window-wide and ignored inside a zone (that's a problem notice).

### Post effects
**Effects are universal.** `post` is the whole window's, and every zone wears it. A zone with its own `zones.<zone>.post` (merged over the window's) wears that instead. `"post": null` in your file on a zone means **same as window**, even where the preset gave that zone its own. Setting any effect to 0 turns it off; 0 on something the theme never had is removed from your file, not written.

| Key | Range | Effect |
| --- | --- | --- |
| `pixel` | 0, 2–8 | block size in physical px. Each block is the average of what's in it, and a block at least a quarter covered is drawn solid, so a 1 px line or a thin MIDI note becomes a row of blocks instead of vanishing. **Artwork only:** waveforms, notes, device faces, meters, knobs, fader tracks. Text, numbers and labels are never pixelated. |
| `dither` | 0–1 | 4×4 ordered (Bayer) dither with a full step of threshold, down to `round(2 + 6 × (1 − dither))` levels per channel (8 at a touch, 2 at full). It shows on shading and gradients (screens, knobs, meters, a gradient or freeform background); a flat colour stays flat. Artwork and the background only, inside the artwork's shape. |
| `ditherMono` | true / false | greyscale before dithering: a one-colour dither (combine with `tint` for a green or amber screen) |
| `scanlines` | 0–1 | dark lines every `max(2, pixel)+1` px, plus a slight CRT vignette |
| `bloom` | 0–1 | lit things glow whole, in their own colour. On anything else (whole panels, screens, clips, meters) only what's **brighter than the panel under it** glows: the threshold is the panel's perceived lightness + 0.2 for a whole panel (0.55–0.97) and + 0.1 for artwork (0.45–0.97). So on a light theme, artwork doesn't bloom and a bloom colour can never fill the screen |
| `bloomColor` | colour | unset: each bright part glows in its own colour. Set: one colour for all |
| `tint` | colour | monochrome phosphor: luminance mapped onto the colour |
| `on` | `{ <effect>: [kind…] }` | **what** each effect covers, by kind of thing, not by panel: `lit` (buttons and tabs that are on, track marks, the playhead), `screens` (device faces and visualizers), `clips`, `meters`, `controls` (knobs and fader tracks), `panels` (whole panels, text and all) and `background` (the window's, from the window's `post` only). Which kinds each effect can take: pixels and dither: screens, clips, meters, controls, background; bloom: lit, screens, clips, meters, panels; tint: screens, clips, meters, panels; scanlines: screens, clips, meters, controls, panels. Unset: bloom on lit, screens, clips and meters; tint and scanlines on panels; pixels on screens, clips, meters and controls; dither on those and the background. An effect on whole panels isn't applied again to what's inside. To aim an effect at one panel only, give that panel its own `post` (style editor). |

### Light and Dark
Every theme has both modes. A theme that declares the other mode in `variants` (Porcelain's Smoke) uses it. Otherwise `adjust.flip` derives it: every near-neutral colour (chroma ≤ 0.15, alpha ≥ 0.5) in the palette, roles, materials, zones and background has its HSL lightness inverted; saturated colours, track colours and names stay. The flip runs on the theme's own values, before the look and before your edits, so what you set is kept as you set it. The Mode control writes `variant` where the theme has one, else `adjust.flip`, and a line says which.

### Wells follow their panel
A **well** is a surface sunk into its panel, not an object on it: the track lane (`track.lane`). When a theme gives it as a solid near-neutral colour, it's read as **the black or white tint that gives that colour over the zone's `surface`**: `#16171A` on a `#17181B` panel becomes `#0000000A`. Over a solid panel nothing changes; under Glass or a see-through panel, lanes are as see-through as their panel instead of staying solid boxes. Grid lines aren't converted: they cross lanes, lane dividers and each other, and as tints they'd stack where the theme's solid lines cover. A look that wants see-through grid lines writes them as tints itself (`screen`'s `accent@0.08`). Fields aren't converted either: they're the `inset` material, which each look writes in see-through terms where it wants that (Glass's `#00000033`), because fields sit on cards and strips as often as on panels. Like Light and Dark, this runs on the theme's own values before the look and your edits, so a solid lane you pick yourself stays solid. Objects on a panel (buttons, knobs, cards, clips) keep their own fills.

### Adjust (the meta-parameters)
`adjust` keys are multipliers and picks applied **after** everything else is resolved, so a preset's own proportions survive:
- `look`: `theme`, or a stock look (`flat`, `outline`, `soft`, `glass`, `hardware`, `pixel`, `screen`);
- `radius`, `shadow`, `inner`, `glow`, `edge`, `blur`: multipliers (0–2.5; `edge` 0–4) on every material's radius, shadow strength and offset, inner-shading strength, glow, edge-light alpha and glass blur. `edgeWidth` (1–6 px) sets every edge light's width; Above 1, `shadow`, `glow` and `edge` also **add** the effect to materials that have none, from a small built-in table of defaults per role (a soft accent glow on screens and lit buttons, a drop shadow on cards, a top edge light), at strength `value − 1`. So the sliders always do something, on every theme;
- `detail` 0–4 (Bare, Clean, Normal, Detailed, Cockpit; default 2): the line work. Per level, grid lines / meter ticks / screen grid / list dividers are 0/0/0/off, 1/0/0/off, 2/0/0/off, 3/6/4/on, 4/12/8/on, and screen guides show from Normal up. A part's own key wins;
- `vibrance` 0–1.6: scales saturation of every resolved colour (greys are unaffected);
- `space` 0.75–1.3: scales `space.*`, `size.row` and track heights;
- `text` 0.6–1.8: scales all type;
- `flip`: true draws the theme in its other mode (see Light and Dark below);
- `border`: `theme` / `none` / `line` / `corners`, for `panel` and `card` (Corners defaults to 2 px brackets 12 px long). `borderWidth` (0.5–4 px), `borderColor` and `cornerLength` (4–40 px) then refine whatever stroke `panel` and `card` end up with;
- `decals`: `theme` / `none` / any decal kind, for `panel` and `card`; `decalSize` (4–24 px) and `decalColor` refine them;
- `zoneColours`: where panel colours come from. `false` (one accent: every zone's `palette` is ignored), `true` (the theme's own zone palettes), or `"tracks"` (each zone takes the next track colour as its `accent`). Your own zone palette (from the style editor) wins over all three;
- `fonts`: `{ ui, head, list, num, button }`, a font per kind of text: main text; headings (panel, device and track names); lists and files (the browser); numbers (transport clock, tempo, ruler, device readouts); buttons and tabs. Unset, each takes the theme's (`type.ui`, `type.head`, `type.list`, `type.readout`, `type.button`), and headings, lists and buttons follow your main font when neither you nor the theme names one. v1's Font preference becomes `fonts.ui`. A font file you load is copied into your themes folder and registered when a theme names it. Files from before round 6 (`font`, `headFont`, `headScale`) are read as `fonts.ui`, `fonts.head`, `sizes.head`;
- `sizes`: `{ ui, head, list, num, button }`, 0.6–2.4 each, on top of `text`;
- `webFonts`: Google Fonts the theme uses, by family name. The app downloads each once (they're under free licences) into the fonts folder beside your themes and registers it; offline, the name falls back to the main font. *(Not built. Since 2026-12-29 the list shows every font there is, and there's no stock list: graphics.md "Fonts".)* **The stock list was to be data** (`resources/themes/fonts.json`: name plus either a CSS-style family list or `google`), so favourite fonts become stock by adding a line. DRAFT list: the Windows fonts (Inter, Segoe UI, Bahnschrift, Atkinson Hyperlegible, Cascadia Code, Consolas, Georgia, Cambria, Gabriola, Segoe Print, Ink Free, Impact) and a few Google fonts with flair (Pirata One and UnifrakturMaguntia blackletter, Press Start 2P pixel, Orbitron, Bungee, Monoton, Syne).

**Stock looks** are shipped theme fragments, `resources/themes/looks/<look>.json`. They're data, not code. Each holds a full set of the seven materials written only in roles, so it takes on any theme's colours. The `screen` look also sets roles and post: a glowing monochrome screen in the zone's accent.

A look replaces whole materials, and is always applied **before** the edits at its own tier, so an edit is never overwritten by a look:
- set globally, it's applied before your window-level edits and before zones;
- set on a zone, it's applied to that zone's base before the zone's own materials and your zone edits.

### Resolving
`resolveTheme` keeps v1's contract: per-key validation, a problem list, and a bad key keeps the parent's value. The order is:

1. Follow `extends` to the root. Each file merges onto its parent; the parent's `variants` are dropped.
2. If your file names `"variant"` and the preset declares it, merge the variant.
3. Apply `adjust.look` (global), then merge your draft (unsaved edits). Generate `tracks` from `trackRange` if set.
4. **For each zone:** take the result without its `zones` and `variants` (the window's `post` stays, so effects are universal), apply the zone's own look if it has one, merge the preset's `zones.<zone>`, merge your window-wide edits again (all but `palette`, `post`, `adjust` and the window-only keys, so your edits beat the preset's zone), then your draft's `zones.<zone>` (where `post: null` drops the preset's zone post), then finalize. A zone's own `post` (yours, else the preset's) replaces the window's whole rather than merging into it. Finalizing resolves colours, applies `adjust` (with its boosts) and derives the paint values.

Every zone gets its own resolved `Theme`. The window-level one (for `background`, `light`, `layout`) is step 3 finalized.

New problem strings:
- `materials.panel.shadow.kind "inset" isn't drop or soft` (and `inner.kind` must be inset, bevel or bevelIn)
- `zones.mixer.background is window-wide and is ignored in a zone`
- `adjust.look "glas" isn't a look`
- `roles.edge "backdrop" only works inside a material`

## Rendering in JUCE

### What we have, and what's honest
- JUCE 8.0.6 (our pin) draws every window through **Direct2D** on Windows: the GPU fills paths, gradients and text.
- Its image blur on a Direct2D image runs as a GPU effect (`Direct2DPixelData::applyGaussianBlurEffectInArea` uses `CLSID_D2D1GaussianBlur`; verified in `external/JUCE`).
- `Component::setCachedComponentImage` lets us keep a component's picture and draw only what changed in it (`PanelPicture`, below).
- `Drawable::parseSVGPath` turns decal path strings into `Path`s.

So **everything in this spec is built with JUCE alone: no new dependency.**

What JUCE can't do cheaply:
- **True backdrop blur of other components** (glass seeing live content under it). Components can't read what's painted beneath them. Glass here sees the **window background only**, which is what the boards show. Glass over live content (a floating panel over moving tracks) is out of scope.
- **User-written shaders.** These would need either:
  - an `OpenGLContext` on the window (`juce_opengl` is part of JUCE, but attaching it moves that window off Direct2D onto JUCE's GL renderer, a rendering-quality and maintenance change); or
  - compiling HLSL into Direct2D custom effects (`d3dcompiler`, a Windows SDK component and a new kind of build input).

  Both are Stephen's call. They're parked (was step 11.9, now the roadmap's parking lot), not designed here. The fixed post effects cover all four boards.

### Painting a material
One function, `paintMaterial (Graphics&, Rectangle<float> area, const Material&, const PaintContext&, radius)`, used by `ThemeLookAndFeel` and by every custom `paint()`. No component paints a surface any other way. It paints in this order:

1. `shadow` (drop or soft) and glow: **outside** the shape.
2. Fill: solid, gradient, radial or mesh, or glass (the blurred backdrop region plus tint).
3. Reflection sheen.
4. Grain.
5. `inner`: inset or bevel.
6. Edge light.
7. Stroke.
8. Decals.

`PaintContext` carries:
- the zone's resolved `Theme`;
- the shape's bounds in window coordinates (to sample `backdrop` and cut the glass region);
- the physical pixel scale.

**Shadows and glow outside a component's bounds:** JUCE clips each component to its bounds, so a component's own shadow can't be drawn by it.
- A component that paints a material across its **whole bounds** (a button, a card, a zone root) doesn't paint its own shadow and glow. `paintMaterial` records them, and the nearest **host** paints them outside it, before the children draw.
- A host is any component that painted a surface across its own bounds; it covers its children and the children of plain containers inside it that paint no surface. A container that paints no surface itself but must show its children's shadows (the main window's content, for floating panels) calls `paintOutsideLayers` in its `paint()`. Nothing registers by hand.
- When a component's shadow or glow changes (a button turns on), its area of the window repaints, so the host catches up one frame later.
- A material painted inside a component (a fader cap, a clip) paints its own shadow and glow, clipped to that component.
- Shape-aware shadows (round knobs, pill buttons) come free, because the shadow is the same shape.

### Caches: blurs are drawn once
| Cache | Key | Made by | Invalidated |
| --- | --- | --- | --- |
| **Backdrop** (per window) | window size × physical scale × background tokens | gradient and lights computed per pixel on the CPU (JUCE has no screen or multiply blending) into an `Image`, with each light's position and reach worked out once per image, not per pixel (11.17) | resize, scale change, theme change, each animation frame |
| **Glass levels** | backdrop × blur radius × saturate | the field drawn again at about 3 px per blur sigma (never finer than the backdrop's image; a blur has no finer detail), saturated in the same pass and blurred (three box passes on the CPU); the background's pixels and dither are left out, since a blur erases them (11.17) | with the backdrop |
| **Shadow / glow masks** | physical size × radius × blur (× offset, inner) | single-channel image, blurred once (three box passes ≈ a Gaussian of sigma blur / 2), tinted at draw time | theme change; all let go past 64 MB |
| **Shadows and glows round a shape** | everything about the shadow and glow × radius × physical scale, not the size | `RenderCaches::paintFrame`: drawn once from the masks round a small box, kept as up to nine images (four corners, four sides one pixel thick, the middle where it's wanted) and stretched, so every size shares them and each is a plain picture, with no mask or clip to set up (graphics.md 5.2) | with the masks |
| **Edge and bevel bands** | physical size × radius × stroke inset × shift (quarter px) | single-channel image of the band the edge light or bevel uncovers, anti-aliased once and drawn 1:1, tinted at draw time; replaces a path clip per paint, the biggest cost of every surface (11.17) | with the masks |
| **Finished surfaces** | a hash of every draw command the surface makes (shapes, colours, gradients, masks used, in physical pixels from its top-left) × physical size | the surface's fill, reflection, inner shading, edge bands, stroke and decals drawn once into one image and drawn 1:1, so a surface is one draw. Kept from its second use, so sizes seen once (a resize) don't fill it. A glass surface is what shows through it, drawn live, under a cached image of the rest; grain surfaces are drawn live, as they depend on where they sit, but for a panel's own in its picture (since 5.5). Shadows and glows stay their own masks. Images are keyed by address, so a surface may only draw cached masks, which never change once made (11.17) | theme change; surfaces alone let go past their own 64 MB |
| **Grain tile** | none | 512 × 512 noise, tiled (a smaller tile costs more: each repeat is a draw of its own) through a 1 / scale transform so one noise pixel is one physical pixel | never |

**Only panels, floats and pop-outs are glass** (graphics.md "Cost"): a glass material on something inside another surface shows its tint alone.

A glass panel draws its window-aligned rectangle of the right glass level, then tints it, drawn up smoothly from the level's lower resolution (it has no edges).

### Crispness (CLAUDE.md UI rules)
This replaces theme.md's "no cached images" line with a sharper rule:
- **Windows are opaque.** The window's native background is the backdrop's base colour at full opacity; a see-through one makes JUCE rebuild the window as a layered one (slow, and it can drop behind the main window).
- **Anything with an edge is vector, every frame:** shapes, strokes, text, decals, icons, waveforms. 1 px lines stay snapped to physical pixels as in v1. One exception: edge-light and bevel bands, and finished surfaces, are cached images rendered at physical resolution and drawn 1:1 on whole physical pixels, so they're the same pixels as the vector they replace.
- **Only edgeless content may be raster:** blur, shadow, glow, the background's light field, grain. It's cached at physical resolution and never scaled.
- One exception: a **moving** background renders about 160 px wide (never more than one pixel for every 4 × 4 units of the window), whatever the screen's scale, and is drawn up with bilinear resampling. Its lights have no edges, so it looks identical, and a sharper screen costs no more per frame. Shadows, shading and panels' pictures take their colour from the lights at rest, so nothing but the background and the glass changes as they drift.
- Pixel effects average **whole** blocks of physical pixels in place. That's the intended look and it stays sharp. A moving background with pixels or dither on it renders at full resolution.

### Moving backgrounds
- `background.motion > 0` redraws the backdrop (and its glass levels) on a timer 15 times a second: it drifts, and nobody sees more.
- It pauses while the window is minimized or another app is fullscreen.
- **Reduce motion:** Windows' "Animation effects" off (`SPI_GETCLIENTAREAANIMATION`) or the Appearance **Motion** slider at 0 freezes the lights where they are.
- Each frame repaints the whole window, but only the background, each panel's glass and the panels' pictures (below) are drawn. This is the moving background's cost on the Appearance page.

### Panels are pictures (graphics.md 5.2)
Where a panel is glass, the background moves, or bloom or tint covers whole panels, each panel keeps its content (everything but its own surface) as a picture, `PanelPicture`, and draws again only the parts that asked for a repaint. The window's frame is then the background, each panel's surface and its picture. On the Mac the window reads a picture after painting has returned, so it's given a copy of the part it draws (`platform::readsPicturesLater`, 2026-12-29); else the next change shows half drawn.
- The picture is in physical pixels on the window's own pixel grid, laid pixel for pixel, so text and 1 px lines are the same pixels as if drawn straight to the window.
- Anywhere else a panel is drawn straight to the window: with nothing moving behind it a picture saves nothing, and keeping it up to date cost Graphite about 1 ms a frame while playing.
- Moving the panel or resizing the window draws its picture afresh, as colours come from the background where it sits.
- A panel out of sight, hidden or closed lets go of it. So does the graphics card when it's reset; then it's drawn again.
- What moves in a panel should repaint only its strip: the playheads of the Arrangement, Notes and Audio views do.

### Post effects
Each zone whose resolved `post` aims tint or bloom at whole panels (`post.on`) gets a `PanelPostEffect`, which its picture runs on the parts that were drawn again: the tint in the picture itself, the bloom as a quarter-size picture laid under it (graphics.md 5.2). Scanlines aimed at whole panels don't need the panel as an image: a `PanelScanlines` child on top of the zone's root, which takes no clicks, draws them over everything in it, so under a whole-panel tint or bloom they're tinted and dim what glows, like any other content of the panel (11.17; a panel through an offscreen image cost Terminal's track area about 10 ms a frame). Window `post` reaches every zone through resolution, so there is no separate window pass and an effect never applies twice.
- **Kind targets:** artwork of an aimed kind (screens, clip artwork, meters, knob and fader tracks, the playhead and track marks) is painted through `paintArt`: drawn into an offscreen image of just its area, run through the effects `post.on` aims at its kind and not already at its panel, then drawn back 1:1. With bloom alone, the image only feeds the glow and the artwork is drawn again straight onto the screen, so the image is never uploaded (11.17). Text is drawn after the layer, so it's never touched.
- **lit:** a button or tab that's on blooms (unless its material has a glow of its own, which wins) as a glow of its own material colour (size `(1.5 + 5 × bloom) × 2`, strength `0.4 + 1.1 × bloom`), drawn with the other outside layers; the playhead and track marks use `paintArt`.
- **background:** pixels and dither aimed at `background` (window `post` only) run once on the backdrop image when it's rendered.
- **pixel and dither** run on artwork only:
  1. each `pixel` × `pixel` block becomes the average of what's in it (coverage ≥ 25% drawn opaque, less cleared), with blocks counted from the component's top-left snapped to the window's pixel grid, so partial repaints never shimmer;
  2. dither if asked.

  Layer areas are rounded out to the block grid.
- **dither:** Bayer 4×4 threshold to `round(2 + 6 × (1 − dither))` levels per channel, in cells of `pixel` px; with `ditherMono`, on its luminance.
- **tint:** luminance mapped onto the tint colour, after pixels and dither, so the result is a pure phosphor.
- **bloom:**
  1. threshold a quarter-size copy at the panel-relative level in the table above (lit things: no threshold), keeping colour or flooding `bloomColor`;
  2. blur it (three box passes on the CPU, as the masks);
  3. draw it under the image.
- **scanlines:** vector lines drawn over the result, not baked in.

A zone with whole-panel tint or bloom repaints through an offscreen image; artwork layers cover only their own area. These are the costs the Appearance page shows.

### Performance budget and the cost line
- **Budget:** on Stephen's PC (Ryzen 9 5950X, RTX 2060 Super) at 2560 × 1440 and 150% scaling, with playback running:
  - every preset paints a frame in ≤ 4 ms (mean), measured by **View → Show frame time** (a small overlay: last and worst paint time over 2 s), or by the audit's `<View> playing` line in `frames.txt` (a second of playback per view, with the master and click turned off for it);
  - Lava with motion ≤ 8 ms;
  - a whole-window repaint (resize, theme switch, a moving background) fits one frame at 60 Hz: mean ≤ 16.7 ms (the audit's `<View>` line: the window repainted whole 60 times a second);
  - Graphite is unchanged from today, within noise.
- **Rendering cost** on the Appearance page is a word plus what drives it, for example "Medium: glass on 6 surfaces · moving background". It's computed from the resolved theme:
  - glass surfaces: 1 + 0.4 each;
  - moving background: 4;
  - per post-effect zone: pixel 1.5, dither 1.5, bloom 2.25, scanlines 0.3 (doubled for the whole window);
  - glows: 0.05 each.

  Under 2 is **Light**, under 6 **Medium**, otherwise **Heavy**. Same thresholds as the prototype.

### Per-zone themes in code
- Each zone root (the transport bar, each view's root component, the browser panel, the device panel, the Settings window) gets its own `ThemeLookAndFeel` instance, set with `setLookAndFeel`.
- JUCE passes a LookAndFeel down the component tree, so every widget inside reads its zone's theme with **no per-component code**. The existing `ThemeLookAndFeel::theme (component)` accessor already does the lookup.
- A view in its own window (7.6) keeps its zone. `ThemeManager` owns the window-level theme and the zone themes, and rebuilds them all on any change.

### Readability guard
Two places fall back on their own when a theme's colour would vanish: the dots that draw a beat clip's rows use `beat.clipDot` unless it contrasts under 2.5:1 with the clip's colour, then a line colour made to read on it (ArrangementViewPaint.cpp); an unshown panel tab's name uses `text.muted` unless that contrasts under 3:1 with the strip, then text made to read on it (Panel.cpp).

`contrastRatio` (v1) is extended per zone:
- `text.primary` and `text.muted` against each material that carries text: `panel`, `card`, `screen` with its own `text`, `active` with `text`.
- For gradients, both ends. For glass, the tint composited over the **darkest and lightest** backdrop sample under that zone. Panels sit over the background; cards, screens and lit buttons sit over the panel, so they're composited over the panel's colours.
- Below 4.5:1, the Appearance page shows an amber line under Rendering cost, for example "Text is hard to read on Mixer (3.1:1)", with a **Fix** button. Fix first moves `text.*` (and a material's own `text`) towards white or black. Where no single text colour can pass on every surface (a see-through glass panel over a light background beside a dark card), it also raises the window's glass tint alpha, a tenth at a time, until one can. It writes those to your draft.
- Shipped presets must pass in every zone (a test).

## Appearance page
Replaces 1.4's Appearance section with its own page in Settings: Appearance is one of the groups in Settings (settings.md, which also has the styles `settings/section`, its cards, and `settings/changed`, *Changed setting*: the `selection` part's colour, else `accent`, and width, for the bar at a changed setting's left). UI scale is an app setting, in the page's Theme section. The Font preference moves into `adjust.fonts.ui` (migrated once): into your selected theme's file, or, on a preset, into a new theme of yours called "<Preset> (mine)", which is then selected. A font that's no longer installed gets a notice instead.

| Group | Control | Writes |
| --- | --- | --- |
| Theme | gallery: thumbnail per preset and per user theme (background, panel, card, accent, raised), name, DRAFT tag on shipped ones | the selected theme (preference, as in 1.4) |
| | **New theme from scratch…**: asks a name and makes a theme of yours that extends Graphite with every flourish off: Flat look, no effects, no zone overrides, a solid background, one accent, grey track colours, no clip glow (DRAFT) | a new theme file |
| Colour | Mode: Dark / Light, on every theme. A line says whether the theme has its own other mode or it's derived | `variant` or `adjust.flip` |
| | Accent: 10 swatches + colour picker | `palette.accent` |
| | Intensity slider | `adjust.vibrance` |
| | Panel colours: One accent / Theme's / Track colours | `adjust.zoneColours` |
| Track colours | A swatch per colour (click for the picker), + and − | `tracks` |
| | Generate from a range…: Start hue, Spread, Saturation, Lightness, How many; In order / Shuffle; Keep as list | `trackRange.*` |
| | Save as a group; Your groups (click to use, right-click to delete) | your colour library |
| Background | Style: Solid / Gradient / Freeform, with a one-line explanation | `background.kind` |
| | Colour (the base; hidden for a gradient, which has none) | `background.base` |
| | Gradient: a bar showing the gradient with a handle per stop. Click the bar to add a stop (in the colour already there); drag a handle to move it; click a handle for the picker. Direction dial (5° steps), Remove stop, Reverse | `background.gradient` |
| | Points (Freeform): a preview with dots you drag; click one for Point colour, Size, Strength and **Is the light** (☀ on its dot); + Add point, Remove; Spread and Motion sliders | `background.lights`, `.spread`, `.motion` |
| | Grain slider | `background.grain` |
| Panels | Look: Theme / Flat / Outline / Soft / Glass / Hardware / Pixel, with a line saying what the chosen look does | `adjust.look` |
| | Gaps slider | `layout.gap` |
| | Panel colour, Panel opacity, Panel corners; Card colour, Card opacity, Card corners. The same values the style editor writes at Everything › Panel / Card. A line names any panel with its own panel or card style | `materials.panel.fill`, `.opacity`, `.radius`; likewise `materials.card` |
| | Round everything: scales every corner, buttons and knobs too. A line says panel corners show only with gaps | `adjust.radius` |
| | Borders: Theme / None / Line / Corners. With a border: Border width, Border colour (or Theme), Bracket length (corner borders) | `adjust.border`, `.borderWidth`, `.borderColor`, `.cornerLength` |
| | Decals: Theme / None / one chip per kind. With decals: Decal size, Decal colour (or Theme) | `adjust.decals`, `.decalSize`, `.decalColor` |
| Depth & light | Shadows, Inner shading, Glow, Edge light (to 400%), Edge width, Glass blur sliders, and a line saying what edge light is | `adjust.shadow`, `.inner`, `.glow`, `.edge`, `.edgeWidth`, `.blur` |
| | Light from: a dial. With a light point, the dial moves that point around the centre, and a line says so | `light.angle`, or the light point's `x`, `y` |
| Type & density | Text size slider (all text), with a line saying what each kind of text covers | `adjust.text` |
| | Main text, Headings, Lists and files, Numbers, Buttons and tabs: per row, a font button drawn in its font (Theme's when unset) and a size slider. The button opens a list: Theme's font, every stock font drawn in itself (Google ones marked), Add a Google font…, Load a font file… (.ttf, .otf, .woff, .woff2; .woff and .woff2 load only where Windows reads them). Reset on the row resets both. **Not built yet:** downloading Google fonts (new network I/O, waiting on Stephen's OK); until then Google fonts in the stock list show only if installed in Windows, and a line under Density says so | `adjust.fonts.<slot>`, `adjust.sizes.<slot>`, `adjust.webFonts` |
| | Density: Compact / Normal / Roomy | `adjust.space` (0.8 / 1 / 1.2) |
| Effects | Pixels: Off 2 3 4 6. Dither and Monochrome, Scanlines, Bloom sliders, Bloom colour (own colours or one). Screen tint: None / Green / Amber / Ice | `post.*` |
| | Under each effect that's on, **On**: a chip per kind it can take (Lit things, Screens, Clips, Meters, Knobs and faders, Whole panels, Background), toggled on and off | `post.on.<effect>` |
| | One line per panel that has its own effects, with **Same as window** | `zones.<z>.post: null` |
| Detail | Detail: Bare / Clean / Normal / Detailed / Cockpit | `adjust.detail` |
| | Track grid, Meter ticks, Screen grid, List dividers: Follow, or a value | `parts.grid.lines`, `parts.meter.ticks`, `parts.screen.grid`, `parts.list.dividers` |
| — | Rendering cost line, readability line with Fix | — |

**Every setting row, on both tabs:** right-click for **Undo** (this setting's own last value, up to 20 steps; a drag or a run of picks within 0.7 s is one step) and **Reset to theme** (removes the lines this setting writes from your draft); double-click the setting's name to reset. A setting learns which lines it writes by running its own setter once without writing, so reset works on edits from an earlier session too. Ctrl+Z (the app's undo) is separate and covers whole edits (not wired yet: the app's undo covers song edits only).

### Style tab: the style editor
- **Right-click** anything in the window (outside text fields and plugin windows) opens its context menu, drawn plain (see Menus are plain, above; it uses the window theme, never the zone's): the thing's own commands first (MIDI map… on a control, Rename track… on a track; each system adds its own), then **one Style item** for the most specific thing under the mouse (**Style <kind>s…**, or **Style <panel>…** where nothing narrower is under it; 9.10 e). It opens the Style tab at that tier, whose tier buttons (Everything › the panel › the thing) choose a wider group instead. Without a selection the tab says how to start.
- **Tier buttons**, widest first: **Everything**, the **panel** (zone), then each styled thing between the panel and the click (a card, then a knob in it). Hovering a tier outlines it in the window; clicking selects it. The thing clicked is selected first.
- **Where:** Whole window / Only in <panel> (for a panel: Every panel / Only this one). It picks the tier the edit is written to: `materials.<role>` or `zones.<z>.materials.<role>`, likewise for parts.
- **Everything** writes each edit into all seven materials at once.
- **A panel** also shows: its look (`zones.<z>.adjust.look`), its accent (`zones.<z>.palette.accent`, or Theme), and **Own effects** (off = same as window; on copies the window's effects into `zones.<z>.post` to edit).
- **Material controls**, the same at every tier: Fill (Colour / Gradient / Glass / None), Opacity, Colour, Blur (glass), Corners and Fully round, Outline and its colour, **Shadow · outside the shape** (None / Drop / Soft) and **Inner shading · inside the shape** (None / Inset / Bevel / Bevel in), each a framed group of its own (they work together) with a line saying what it does, Size, Distance (not for bevels), Strength and its colours (Colour for a drop; Lit side and Dark side otherwise), Glow with size and colour, **Edge light** (a framed group: Lit edge, Dark edge, Width, Softness), Grain, Text colour, **Reset to theme**. Each writes one property of the material, replacing it whole (the merge rule).
- **Part controls** are the `parts` keys of that part, plus Reset to theme. Right-clicking a track styles every track (its mark and lane tint); a single clip's or track's own colour is song data, not theme (roadmap 12.3).

### The colour picker and your colour library
Every colour control opens the same picker:
- the current colour, its hex (also accepts a palette or role name), an opacity slider and **Wheel…** for any colour;
- **Theme colours:** the theme's palette entries. Picking one writes its name, so it follows the theme;
- **Track colours**, **Recent** (the last 12 colours you ended on: one entry per picker visit, written when the picker closes, so dragging through the wheel isn't fifty picks), **Saved** (+ saves the current colour, right-click removes) and each of **your groups**.

Recent, Saved and groups are your **colour library**: `%APPDATA%\WorldsWorstDAW\colours.json`, shared by every theme and every song. The prototype keeps it in the browser's local storage.
- The Style tab and the Settings tab write the same draft. Nothing is a second-class path.

### Saving
- **Edits are a draft** held in memory per theme: switching themes, or closing Settings, keeps each draft until you quit the app (unsaved drafts aren't kept across runs). The gallery marks a theme with a draft with ●, and the header shows "unsaved changes".
- **Save as…** asks for a name and writes `themes\<Name>.json`: `"extends": "<Preset>"` plus the draft, with the chosen variant and any picked look **baked in** (the look's materials merged under your edits, `adjust.look` back to `theme`), so the file means the same on its own. Built-in presets are never written.
- **Save** (your themes only) merges the draft into the file. **Revert** drops the draft. **Delete** (your themes only) asks, then removes the file.
- Your themes appear in the gallery after the presets, tagged YOURS.
- **A setting equal to the theme's own value is removed** from the draft (the prototype's `prune`), so the file stays the true list of what you changed.
- Editing a saved theme file in any editor live-reloads it, as in 1.4.
- The prototype's **Code** tab stands in for the draft view: it shows the draft live, applies edits as you type, and reports problems in the app's wording. The prototype keeps saved themes in the browser's local storage.

## DRAFT presets
One per board direction, plus Graphite. All DRAFT: names, palettes and effects are for Stephen to react to.

| Preset | Board | Look |
| --- | --- | --- |
| **Graphite** (+ light variant) | today | Unchanged: graphite neutrals, teal, docked panels, 1 px edges. The light variant is the long-promised light theme. Its accent is `palette.accent`, and its accent shades (`accent.deep`, `accent.on`, `focus`, `surface.highlight`, `ruler.loop`, `selection.box`, `beat.stepOn`) are mixes of it, so a preset or the Accent control that sets `palette.accent` recolours every one (2026-12-04: they named Graphite's teal, which leaked into every preset; the dark shades moved by at most 3 per channel, the light variant's by up to 9). |
| **Orbit** | 1 Minimal spaceship | Near-black, panels as hollow 1 px frames with bright corner brackets, cross marks off the card corners, uppercase tracked labels, white glow on active buttons, faint orange and blue light field with grain, orange/blue/violet/green patch cables, light bloom. 12 px gaps. |
| **Porcelain** (+ dark variant "Smoke") | 2 Material without colour | White on white, soft two-sided depth, graphite accent, 16 px gaps. Smoke is its dark twin: frosted glass panels over a grey light field, with lighter matte cards inside. |
| **Lava** | 3 Vibrant colour | Animated lava-lamp background in magenta, violet, orange and blue with light grain. Glass panels with a touch of grain, whose edge light and shadows take the colour under them. Each zone has its own accent pair. Device faces are lava-filled screens. |
| **Signal** | 3 Vibrant colour (flat) | Black, big round cards, each zone one saturated colour (lime, yellow, orange, pink, violet) with black text on its screens, which glow in their colour, as do lit buttons. Wide glowing track marks and rounded glowing meters. Bahnschrift numbers. |
| **Console 70** | 4 Mid-century hardware | Warm light body, rubber buttons with shadows, round dark knobs with shape-aware shadows, screws in panel corners, orange highlight, and the track area as a glossy dark screen with orange waveforms (a zone). Helvetica-style type. Behaviour reference only: no product names or art. |
| **Calm** | none (easy reading) | Slate greys, strong text contrast, Atkinson Hyperlegible a size up, pale blue highlight, heavier icons and playhead, Detail Bare, no glow, no motion. |
| **Terminal** | 4 Pixel / sci-fi | Light grey panels with hard two-sided bevels, square boxes, stepped pixel-circle knobs, uppercase mono. The track area is a green CRT zone with soft scanlines and bloom, readable by default; pixels and dither are one slider away. |

## Where this goes: everything on screen is open (direction, DRAFT)
Stephen's aim (fourth playtest): the theme engine shouldn't be limited to the sliders someone thought of. The app has a fixed set of things it shows (panels, clips, meters, scopes, knobs, the playhead…); anyone should be able to make each of them look any way at all, hide it, or make it react, while the DAW keeps working. One person wants a black void with a single green line wobbling to their input. A DJ wants every macro lit in its own colour in its own corner, flashing when triggered. A dyslexic user on a cheap laptop wants a calm, readable, fast window. Tiers, materials and parts are the start of this; four things finish it:
1. **An element registry.** Every component the app draws registers once, by name, with its zone, its material role or part, and the outputs it paints (fills, lines, text, values). The Style tab's tiers, the Code tab's completions and the docs all read this registry, so a thing is styleable because it exists, not because someone added a slider. Theme files can address one element by name (`"elements": { "mixer/strip/meter": { … } }`) as well as by kind. **This is the one piece to build in 11.4**, because adding it later means revisiting every component.
2. **Anything can be hidden or reduced** (`"visible": false`, or `"chrome": false` for a frame without its decoration) without losing what it does: shortcuts, MIDI and the other views still reach it.
3. **Signal bindings.** Any visual property can follow a live value: a track's or the input's level, a MIDI note or CC, a macro, the beat. `{ "bind": "macro:3", "to": "glow.strength", "range": [0, 1] }` lights a section when its macro moves. The audio thread only publishes atomics (CLAUDE.md real-time rules); painting reads them on the UI timer.
4. **Visualizers are elements you place**: scope, spectrum, level and the like, sized and placed through 11.3's workspaces, so "only a scope" is a layout plus a theme.

Accessibility is the same system at the calm end: a DRAFT **Calm** preset (Atkinson Hyperlegible, high contrast, Detail Bare, no motion or effects, the cheapest path), and the readability guard stays on for every theme. Points 2–4 are roadmap 14.5; point 1 is in 11.4 now.

## Code-level customisation, now and later
- **Now (11.4–11.8):** theme files (format 2) with live reload, `extends`, variants, zones, looks, SVG decal paths and decal files, and fonts bundled in a theme folder (`.ttf` / `.otf` registered when the theme loads, released when it unloads). Every visual property in this spec is a file key.
- **Add-ons (roadmap 20.6):** the scripting engine may register **custom painters**: a named material property (`"painter": "my-addon.hexgrid"`) that draws into the same `PaintContext`, and custom decals. Specced with 20.6. The design here leaves that hook: materials are data plus one paint function.
- **Shaders:** parked (roadmap parking lot, was 11.9; Stephen's call). See "What we have, and what's honest".

## Tests
JUCE `UnitTest`s, no windows, as in v1.
- **Format 1 still loads:**
  - Graphite v1 and Graphite v2 resolve to equal paint values (materials, roles, sizes) with zero problems;
  - every v1 user-theme test from theme.md passes unchanged.
- **Merging:**
  - `null` clears an inherited stroke;
  - a radial `fill` replaces an inherited linear one;
  - a material without `shadow` keeps the parent's;
  - variants aren't inherited (Orbit has none);
  - arrays replace.
- **Colours:** `mix`, `@`, a role naming a role, a 12-hop chain gives a problem, `backdrop` outside a material gives a problem, a bad hex keeps the parent's value.
- **Zones:**
  - a zone's palette override changes `accent.deep` (derived by `mix`) in that zone only;
  - `adjust.zoneColours: false` drops zone palettes, `"tracks"` gives zone n track colour n;
  - a zone look applies before the zone's own materials, so an edit survives it;
  - window `post` reaches every zone; a zone's own `post` replaces it; `post: null` in the draft restores the window's;
  - `background` in a zone is a problem.
- **Parts and colours:** `parts.track.mark.show: false` hides every track mark and keeps the name where it was; `trackRange` with the same values and seed gives the same colours; an edit to `parts.clip.fill` reaches a zone whose preset sets its own clip fill.
- **Effects:** a zone with `pixel: 3` pixelates its waveforms and faces and leaves every text component untouched; bloom with no `bloomColor` keeps each part's colour; `on.scanlines: ["arrangement", "screens"]` gives the tracks panel and every device face scanlines and nothing else; an effect on a panel isn't doubled on its artwork.
- **Light point:** a freeform point at the top-left of the window gives the same paint as `light.angle` pointing there; moving it re-lights every zone.
- **Detail:** `detail 0` gives no grid, ticks, screen grid, guides or dividers; `parts.meter.ticks: 12` at `detail 0` still ticks meters.
- **Wells:** Graphite's `lane` resolves to a black tint that, over its `surface`, gives the original colour within 1 per channel; a lane you set yourself is untouched; under the Glass look, a lane shows the background through it.
- **Light and Dark:** every preset with `adjust.flip` resolves with zero problems and passes the readability guard; saturated colours and track colours are unchanged.
- **Ink:** `ink` on a 90% orange clip is dark; on a dark grey lane-coloured clip it's light; a fixed `wave` equal to the clip colour is drawn as ink.
- **Corners:** fully round is half the short side up to 48 px and 16 px above; a box in a 20 px corner 8 px in gets radius 12; padding is `round(min(r, 40) × 0.29)`.
- **Adjust:** `shadow 0` removes every outer shadow and leaves inner shading; `inner 0` the reverse; `radius 2` doubles every radius but 999; `vibrance 0` turns accents grey and leaves greys equal; `glow 1.5` gives a screen with no glow the table's glow at half strength.
- **Shipped presets:** every file resolves with zero problems; each defines every v1 token through its chain; contrast passes in every zone, with glass checked against its backdrop extremes.
- **Pixel effect:** pixelating a known 8 × 8 image by 2 gives the expected block averages, a 1 px line on transparent survives as blocks, and block origins don't move when the repaint area does.
- **Caches:** the same shape painted twice makes one shadow mask; a theme change empties the caches.
- **Saving round trip:**
  - a draft saved as a new theme, then re-read, resolves to the same paint as before saving, with a variant and a look baked in;
  - setting a value back to the theme's removes the key; 0 on an effect the theme never had removes it;
  - Save on your theme merges the draft and leaves an empty draft;
  - a hand-added key survives a page save.

## Steps
- **11.4 Theme engine core** `[F]`:
  - format 2, the resolver pipeline, materials, colour expressions, merging rules and stock looks as data;
  - `paintMaterial` with fill, gradient, radial, mesh, stroke, corners, edge, decals and radius;
  - per-zone LookAndFeels and the zone list;
  - the **element registry**: every component registers its name, zone, role or part and outputs (see "Where this goes"); the style editor's tiers come from it;
  - every custom `paint()` and every `ThemeLookAndFeel` override moved onto material roles, and the parts (`parts.*`) read from the theme;
  - concentric corners and corner padding; `opacity`; `ink` (per-panel polarity, `ink.light`, `ink.dark`) and the line-contrast rule; wells following their panel; Light and Dark by `adjust.flip`; the pixel knob shape; knob bodies that don't rotate;
  - Graphite rewritten as format 2 and checked identical; the v1 → v2 migration in the resolver.

  Tests: format 1, merging, colours, zones, adjust.
- **11.5 Backgrounds, depth and light:**
  - `background` (solid, gradient with stops and angle, freeform with spread and motion) on a per-window backdrop cache; the light point;
  - `light`;
  - shadow (drop, soft) and inner (inset, bevel); glow; reflection; grain; decals over corner brackets;
  - hosts painting outside layers; shadow, glow and grain caches;
  - moving backgrounds with reduce-motion;
  - View → Show frame time.

  Tests: caches.
- **11.6 Glass and post effects:**
  - glass from blurred backdrop levels;
  - `PostEffect` (pixel, dither with mono, scanlines, bloom, tint) per zone and per kind of artwork, aimed by `post.on`;
  - the repaint grid rounding.

  Tests: pixel effect.
- **11.7 Appearance page and style editor:**
  - the Settings tab as tabled, track colours with ranges and groups, panel colours from tracks, the gradient builder and the freeform points editor;
  - plain menus and popovers (window theme, opaque) for the context menu and the picker; the command palette (actions.md, 9.0c) is drawn with the same menu calls, so it has no style of its own;
  - the Style items in the window's context menu; the Style tab: tiers with outlines, Where, material and part controls;
  - the colour picker and the colour library;
  - drafts, Save / Save as / Revert / Delete, with pruning and baking;
  - the gallery with live thumbnails and New theme from scratch; the five font slots with sizes, the font list drawn in each font, loading a font file, and the stock list as `fonts.json` (Google fonts by name: left for later, see the Appearance page table);
  - rendering cost, the readability guard with Fix;
  - the Font preference migrated into `adjust.fonts.ui`.

  Tests: saving round trip.
- **11.8 DRAFT presets:**
  - Graphite light, Orbit, Porcelain / Smoke, Lava, Signal, Console 70, Terminal;
  - cables tokens drawn by the device chain and the routing view (dormant until the device cards, roadmap 14.1).

  As built: the cable tokens are read and resolved for every preset, and nothing draws them yet, because the device panel has no cables and the routing view is a matrix. They wait for the device cards (roadmap 14.1). Every preset in both modes resolves with no problems and passes the readability guard (a test). To pass, a few DRAFT values moved from the prototype:
  - lit buttons get dark text on bright accents (Console 70's orange, Lava's browser and devices zones, Signal's screens via `ink.dark`);
  - Lava's lit buttons are the zone accent darkened;
  - Signal's mixer pink is lighter;
  - the dark screens and CRT panels of Console 70 and Terminal carry a little colour, so the derived Dark/Light flip leaves them dark.

  Graphite's own zone touches (the transport gradient, the square mixer strips) are pinned back to each preset's panel and card. Known gap: the guard checks materials, not role-painted strips (track headers paint `surface.strip`), so a preset's zone that darkens its panel also sets `surface.strip`.

  Tests: shipped presets.
- **Shader layer (parked, was 11.9):** decide OpenGL context vs Direct2D custom effects with Stephen before speccing.

**Done when** the tests pass, and on Stephen's PC:
1. Graphite looks and feels exactly as before, and its frame time hasn't moved.
2. Each DRAFT preset looks like its prototype screenshot, within what Direct2D draws differently from a browser.
3. Lava with motion plays a song smoothly at 150% scaling. Frame time is within budget, and Windows' "Animation effects" off stops the motion.
4. Every Appearance control changes the look within a frame. Right-click a knob, pick Everything, and an edit reaches every surface; pick Only in Devices, and it stays there. Save as, then open the file in Notepad: it shows exactly the lines changed, and editing it changes the page's controls.
5. Terminal's track area, with Pixels set to 2, shows sharp square pixels at 100%, 125%, 150% and 200%, with no shimmer while the playhead moves. Text and 1 px lines elsewhere stay crisp.
6. Set Glass with a very light background: the readability line appears, and Fix makes the text pass.

## Code layout
```
resources/themes/graphite.json             Graphite, with its light variant (Graphite light)
resources/themes/presets/preset-*.json     the other shipped presets, format 2 (DRAFT); each extends Graphite
resources/themes/looks/*.json              stock looks: flat, outline, soft, glass, hardware, pixel, screen
resources/themes/looks/boosts.json         the Boosts adjust: per-role extra glow and shine
src/ui/theme/Theme.{h,cpp}                 + Material, Background, PostSpec, Zone themes; resolver pipeline; colour expressions; v1 migration
src/ui/theme/Material.{h,cpp}              paintMaterial, PaintContext, paintOutsideLayers, paintPanel, paintDivider, corner helpers
src/ui/theme/Elements.{h,cpp}              element registry and zone marks: tagElement, elementOf, zoneOf
src/ui/theme/RenderCaches.{h,cpp}          backdrop, glass levels, shadow/glow masks, finished surfaces, grain tile
src/ui/theme/PostEffect.{h,cpp}            pixel, dither, tint, bloom, scanlines; PanelPostEffect and PanelScanlines (whole panels), paintArt (artwork)
src/ui/theme/ThemeManager.{h,cpp}          + zone themes, drafts and saving, ColourLibrary (recent, saved, groups in colours.json)
src/ui/theme/ThemeLookAndFeel.{h,cpp}      draws every widget through paintMaterial
src/ui/AppearancePage.{h,cpp}              replaces AppearanceSection: Settings, Style (tiers, outlines, material and part controls) and Code tabs
src/ui/AppearanceControls.{h,cpp}          a setting with its undo and reset; the row controls (choice, chips, number, switch, colour)
src/ui/StyleMenu.{h,cpp}                   the Style items in context menus, and the tiers under a right-click
src/ui/ColourPicker.{h,cpp}                the colour picker popover
src/ui/FrameTimeOverlay.{h,cpp}            View → Show frame time
```

## Out of scope
- Glass that blurs live content under it.
- User shaders (parking lot, was 11.9).
- Animated transitions between themes.
- Per-track materials.
- Themed plugin editors: third-party windows draw themselves.
- Icon sets: taste, later.
- Sharing or downloading themes beyond copying files.
