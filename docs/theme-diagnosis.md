# Theme engine diagnosis (2026-12-04)

Written after Stephen's first look at the built theme engine (11.4–11.8). Input for the next design checkpoint. Nothing here is decided yet.

## Bugs with a known root cause

Fixed on 2026-12-04 (one commit), except the last row: the frame-timing run (`--snapshot` now writes `frames.txt`) couldn't start, because the Focusrite's ASIO driver showed a "Select ASIO Driver" dialog. It needs measuring when the interface is free.

| What Stephen saw | Root cause | Fix |
| --- | --- | --- |
| Clicks don't land where the controls look like they are; can't arm tracks in Terminal | `PanelPostEffect::applyEffect` (`src/ui/theme/PostEffect.cpp`) scales by `1/scale` again. JUCE already did that before it called the effect (`juce_Component.cpp:210`). Any panel with a whole-panel effect (Terminal's tracks panel: scanlines and bloom) is drawn at 1/scale² and squeezed towards its top-left. At 150% the tracks panel is drawn at two-thirds size, while clicks still go to the real positions. At 100% nothing goes wrong. The snapshot check renders at 1.0, so it never caught this. | Remove the extra transform. Add a test that renders a panel effect at scale 1.5. Run checks at 150%. |
| Picking a theme sometimes closes Settings | `ThemedWindow::lookAndFeelChanged` passes the theme's `surface.window` to `setBackgroundColour`. Orbit's is `#FFFFFF05`, which is almost fully see-through. JUCE then calls `setOpaque(false)`, and that **destroys and recreates every native window** (`juce_Component.cpp:540`), Settings included, as a see-through layered window. The recreated window can end up behind the main one. While Orbit is selected, every window is layered, which is slow. | The window colour is always opaque (the backdrop paints the real background). |
| Terminal's knobs are squares | `paintMaterial` only draws the stepped pixel circle when `shape: pixel` **and** the material is fully round (`Material.cpp:356`). Terminal's knob has `radius: 0`. The prototype draws the pixel circle whenever `shape` is `pixel`. | Use the pixel shape on knobs whatever the radius. |
| Graphite teal shows up in every theme (selection outline, focus, ruler loop, highlight) | Graphite's roles name `tealDim` / `teal` directly instead of `accent`. Every preset `extends Graphite` and inherits them unless it remembers to override each one. | Graphite's roles derive from `accent`. Bigger version: see "Presets" below. |
| Gallery thumbnails all show teal | Same family as above (thumbnail accent read from an inherited role). Not traced line by line yet. | Check it with the fix above. |
| Clicking is sluggish and glitchy on effect themes | A whole-panel effect re-renders the whole panel into an image on **every** repaint, including each playhead frame. Tint and bloom then read that image back from the GPU and process it on the CPU. | Cache the panel image and redraw only what changed, or keep whole-panel effects to cheap vector overlays (scanlines). Measure with Show frame time at 150%. |

## Why the build looks like a Frankenstein: structure, not polish

1. **The prototype showed a DAW that doesn't exist yet.** It had device faces, a docked mixer and browser, cables and five busy tracks. Every preset was tuned against that content. The real app has an empty device panel, a mixer in another view and two tracks, so the same values look unfinished on it.
2. **The browser gave the prototype layout for free.** CSS flex and gaps, padding that grows with corner radius, `backdrop-filter` over live content, and text rendering. In the app, every view still does its own pixel arithmetic from Milestones 1–7, written for Graphite's dense docked look. The engine paints materials onto that old layout, but **the layout doesn't respond to the material**. "Corners move content" was only built inside `paintMaterial`, not in the views. So Lava's rounded glass panels have square, opaque track headers and a black ruler poking into their corners.
3. **Every preset is "Graphite plus overrides".** Each preset is a 300-line file of literal colours on top of Graphite's ~60 roles, plus seven materials, plus zones. Anything a preset forgets is Graphite's. Two colour systems (v1 roles that components still paint directly, such as `surface.strip` on track headers, and v2 materials) mean a preset must set both to look whole.
4. **Settings became a separate OS window.** In the prototype it was a 340 px drawer inside the same window, over the same background, so you watched the app change beside it. The separate window has its own copy of the background, its own zone, the opacity bug above, and costs a second window to paint.
5. **The Appearance page translated the controls, not the design.** The prototype's drawer had calm, fixed spacing rules: 14 px between sections, a 92 px label column, rows 4 px taller than a control, a small-caps section header. The app stacks rows with **no gap** (`AppearancePage.cpp` `layout`: `y += h`), takes all spacing from the theme being edited (so Terminal's density and Consolas uppercase squeeze the page), and puts about 60 controls in one long scroll, 2,150 lines of code. Menus were made plain in round 3 so they'd stay readable on every theme. Settings never got the same rule.

## Options for the checkpoint (Claude's recommendation first)

- **A. Fix the bugs now** (small, one build session): the six rows above. Every theme becomes usable again, and the look issues remain.
- **B. Then a design checkpoint, "theme reset"** (no code), deciding:
  - **Settings as a drawer inside the main window** (docked on the side and pushing the app over, like the prototype), not a separate window. It shares the backdrop, glass works without extra cost (it samples the same background), and it's cheaper than a second window. All of Settings, not only Appearance.
  - **Settings is chrome, not canvas.** It takes the theme's colours and surface, but has its own fixed type, spacing and density, with no effects. Same reasoning as plain menus.
  - **Appearance reorganised**: a short top (gallery, Mode, Accent, Look, Background), then one section at a time from a section list (Colour, Background, Panels, Light, Text, Effects, Detail) instead of one endless scroll. Style and Code stay as they are.
  - **Layout that responds to style**: zones get padding from their material (corners, borders, bevels) and an inner layout of their own, so headers, rulers and lists sit inside rounded and bevelled panels. Track headers, the ruler and strips paint materials, not v1 roles.
  - **Presets rebuilt as seeds**: each preset is a short file (mode, base, accent, look, background, type, a few signature touches). Everything else is derived. Graphite is the default seed, not every preset's parent. Fewer presets, each tuned **in the app** (Code tab, live reload, snapshots at 150%), not in the web prototype.
  - **The web prototype's role from now on**: layout and interaction ideas only. Taste for looks is tuned on the real app.
- **C. Build** the checkpoint's steps in a fresh session.
