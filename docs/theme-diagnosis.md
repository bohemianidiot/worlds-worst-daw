# Theme engine diagnosis (2026-12-04)

Written after Stephen's first look at the built theme engine (11.4–11.8). The input for fixing it. Second pass: a screen-by-screen audit of all seven presets × every view, Settings and Style, **at Stephen's real 150% scaling** (the first pass only looked at 100% shots and at the bugs Stephen named).

## Round 1: named bugs (fixed in 16e9467)

| What Stephen saw | Root cause | Status |
| --- | --- | --- |
| Clicks miss; can't arm in Terminal | Whole-panel effects drew the panel at 1/scale² (JUCE had already scaled) | Fixed, test at 150% |
| Picking a theme sometimes "closes" Settings | Orbit's near-clear window colour made JUCE rebuild the native window as a layered one | Fixed: windows always opaque |
| Terminal's knobs are squares | Pixel circle needed `fullyRound` too | Fixed, test |
| Graphite teal everywhere (switches, sliders, focus, thumbnails) | Presets set `palette.accent`, but the `accent` role and its shades named Graphite's teal | Fixed: Graphite's shades are mixes of `palette.accent` |
| Sluggish on effect themes | A whole-panel effect re-renders the whole panel every repaint, then reads it back to the CPU | **Open**: measure (`--snapshot` writes `frames.txt`) and fix |

## Round 2: the audit. Five causes behind the "little ugliness everywhere"

The engine underneath (resolver, materials, effects, zones) works. What's unfinished is **the layer where the app's views use it**. 11.4 says "every custom `paint()` moved onto material roles". That wasn't done, and nothing checked it.

### 1. The views still paint themselves the old way
Counted in `src/ui`: `ArrangementView.cpp` has 25 raw fills, rectangles and lines and **zero** `paintMaterial` calls. `BeatView` has 7 and zero. `BrowserPanel` has 6 and zero. So:
- track headers are `g.fillAll (surface.strip)`: opaque slabs that ignore glass, opacity and corners (Lava's black headers, Porcelain's square ones);
- the ruler is a `fillRect (surface.strip)` bar (Lava's black ruler);
- the selected track or strip is `g.drawRect`: a hard square box, black on Porcelain, ignoring the card's rounded corners;
- strip colour bars, lane fills, scrollbars, meters and fader tracks are hand-drawn with fixed round caps (pill fader tracks and round slider thumbs in square Terminal).

### 2. Text bypasses the type system
`cased()` is called in 3 places (the LookAndFeel's buttons and labels). There are about 35 hand-written `drawText` calls, and those ignore case, tracking and the five font slots. So Terminal and Orbit show "Track 1", "Search", "Select a sound to hear it", "File Edit View" in mixed case beside uppercase buttons, and some text uses the wrong font slot.

### 3. Layout doesn't know about materials, fonts or decals
Every view places children with fixed Graphite-era token sizes (`size.field`, `size.button`, …) and puts content right at the panel's edge:
- content sits in rounded corners (the "Auto" bar, headers and selection box in Porcelain and Lava's corners; the header divider running into the curve);
- Console 70's screws sit on top of "File", the first transport tab and the status text, and thin bars get two screws stacked;
- fixed widths don't fit the theme's font: Orbit's "70…" is cut off, the metronome volume slider is squeezed to about 20 px, the Appearance chips wrap with one orphan ("Pixel", "200%");
- the Mixer's Main strip readouts ("Now", "3 s"…) touch the strip's edges; the mixer's scrollbar floats under two strips;
- the Settings page stacks rows and hints with no gap, and hints don't line up with the label column.

This is the same missing piece as dockable or floating panels: **a container that knows its material** (insets from corner radius, border, bevel and decal size) and lays out children with measured, not fixed, sizes.

### 4. The painter differs from the prototype in small ways
- **Edge light** is drawn only along the "straight run" of the lit side (`Material.cpp` `band`, `straightRunOnly`), so on rounded cards it's a floating line that stops short of the corners, and on pills it's a dash on top. The prototype's inset shadow wrapped the whole lit side.
- Pixel knobs get a smooth anti-aliased value ring around a stepped cap.
- Switch thumbs in Terminal are dark squares (a non-circle knob material).
- Glass cards have square thumbnails and fields inside rounded corners (no concentric radius on content painted by hand).

### 5. Theme data and words leak through
- Internal names shown to the user: "SURFACE.CONTROL", "EDGE", "n1", "magenta", "#FFFFFF0A" beside colour swatches.
- Orbit's first clip is a solid white block with an invisible name. The readability guard checks materials, not clip names or other parts.
- A zone's `tracks` list doesn't reach the track marks in its panel (Terminal's track 2 mark is blue in a green panel).
- The presets were tuned against the prototype's fake, busy content (device faces, five tracks). On the real, mostly empty app they read as unfinished, and empty states ("No devices on Track 1" in a huge panel) were never designed.

### Process cause
Checks rendered at 100%, followed the happy path, and compared code to the spec's wording. Nothing compared **screens** to the prototype at Stephen's scaling. From now on, `--snapshot` shoots at the display's real scale (this commit), and each step's "done" includes an audit of every preset × view against the prototype.

## What isn't the cause
- **A Settings drawer** (round 1's idea) fixes none of the above, and other pop-up windows will exist anyway. Dropped. What Stephen actually saw (Settings' lava not matching the main window's) is because the background is computed **per window**, at each window's own size. The fix is one background field in screen space, from which each window, pop-ups included, draws its own slice.
- **Starting over.** The resolver, theme files, materials, effects and the Appearance controls' wiring hold up. The work is finishing the adoption layer (1–3), then tuning (4–5).

## Proposed fix steps, by cause rather than by symptom
1. **Surfaces**: track headers, ruler, rows, selection, strips, scrollbars, meters and fader tracks become material or part paints. No raw `fillRect` or `drawRect` of a surface left in views (a test greps for it).
2. **Text**: one text helper per kind (main, heading, list, number, button) applies font slot, size, case and tracking. Views never call `drawText` with a raw font.
3. **Containers**: a panel and card container with insets from its material (corner padding, border, bevel, decals) and measured child sizes. Every view and the Settings page use it. This is also the base for dockable or floating views (11.3 workspaces).
4. **Painter parity**: edge light, rings, thumbs and switches checked side by side against the prototype per material feature.
5. **Data and words**: no internal names in the UI; the readability guard covers clip names and parts; zone track colours reach marks; one screen-space background for every window; designed empty states.
6. **Presets retuned** on the real app at 150%, after 1–5.
7. **Frame cost** of whole-panel effects, measured.
