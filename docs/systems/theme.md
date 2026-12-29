# Theme (roadmap 1.3–1.4)

> **History (since 2026-12-29).** The app no longer works this way: [graphics.md](graphics.md) is the spec for themes, the Look panel, containers and drawing cost. Kept for the reasons and research behind what was carried over, which graphics.md lists under "What is kept". Don't build from it.

Extended by [theme-engine.md](theme-engine.md) (format 2: materials, zones, post effects, Appearance page; roadmap 11.4–11.8). This file stays true for everything that one doesn't change.

Status: **Draft**, 2026-11-22. The token structure is final once approved. The Graphite values, the fonts and the overall look are **DRAFT** taste. Stephen approved them as "simple and functional", to be tweaked later.

This system makes every pixel the app draws come from a theme: named colours, gradients, fonts, sizes, spacing and corner radii, read from a JSON file. 1.3 builds the token structure, the look and the shipped **Graphite** dark theme, and applies it to everything drawn so far (the transport strip, the status strip, Audio Settings, menus). 1.4 adds user theme files you can edit while the app is running, plus an Appearance section in Settings (theme, UI scale, font).

## What Stephen will notice

### The look (1.3)
- **Graphite (DRAFT):** minimal graphite neutrals with one teal accent. It aims for a mix of liquid glass and neumorphic minimalism, without the costly effects:
  - **Glass:** panels and strips have a very slight top-to-bottom gradient.
  - **Raised:** things you click (buttons, drop-downs, toggles) have a faint light top edge and a dark bottom edge.
  - **Pressed in:** things you read or type into (position, BPM, text fields, slider tracks) are the reverse.
  - **No AI-design tells:** no blur, no soft drop shadows, no glow, no neon, no purple-pink gradients, no oversized rounded cards. Everything is a flat gradient or a 1 px line, so it's cheap to redraw every frame.
- **Colours carry fixed meanings:** Play is green, Record red (later), warnings amber, meters green → amber → red (later). Teal means only "on / selected / keyboard focus".
- **Readable text:** text stays readable despite the soft surfaces. Main and secondary text meet WCAG AA contrast (4.5:1). Faint text (units like "bpm", hints) meets 3:1 and only ever sits next to main text.
- **Compact density with breathing room:** 24 px rows, a 32 px transport strip, 6–8 px between controls.
- **Fonts (DRAFT):** Inter for the interface. JetBrains Mono for numbers that change while you watch (position, BPM, latency), so the digits don't jiggle. Both are bundled, so the app looks the same on both PCs.
- **Everything is themed:** menus, popup lists, the stock device selector in Audio Settings, scrollbars, tooltips and the Windows title bar (dark). No default JUCE blue anywhere.
- **Crisp at any scale:** at 100–200% Windows scaling, lines and text stay sharp and nothing is a stretched image.

### Your own themes, UI scale and fonts (1.4)
- **Settings window:** *Audio Settings* becomes **Settings** (*Options → Settings…*, still **Ctrl+,**, or click the status readout). It has three sections stacked in a scrolling window: **Audio** (unchanged), **Preferences** (unchanged) and the new **Appearance**.
- **Appearance:**
  - **Theme:** a list of the shipped themes (Graphite) and every theme file in your themes folder. Picking one applies it at once.
  - **UI scale:** 75%, 90%, 100%, 110%, 125%, 150%, 175% or 200%. It multiplies with Windows' own scaling and applies at once.
  - **Font:** *Theme default*, Inter, Atkinson Hyperlegible (made for low-vision readers) or Segoe UI. It changes the interface text. Number readouts keep their fixed-width font.
  - **Duplicate theme:** writes a full copy of the current theme, with every value spelled out, to your themes folder as `<name> copy.json`, and switches to it. This is the starting point for customizing.
  - **Open themes folder:** opens `%APPDATA%\WorldsWorstDAW\themes\` in Explorer.
- **Live editing:** open your theme file in any text editor and save. The app repaints within a second, with no restart.
- **Mistakes never break the app:**
  - A typo'd or out-of-range value falls back to the theme it extends. The status strip shows an amber notice, for example: `Theme "Graphite copy": roles.accent "#3FC1C" isn't a colour (+1 more). Using Graphite for those.`
  - A file that can't be read at all (say, saved half-written) keeps the last good look and shows a notice.
- **What persists** (app-wide, in our `PropertyStorage`): the selected theme, UI scale and font.

## Token structure

There are three layers. Components only ever read the last one.

1. **Palette:** named base colours (`n1`, `accent`, …). It's raw material, and nothing draws from it directly.
2. **Tokens:** what things mean (`surface.panel`, `text.muted`, `accent`, `space.m`). Colour tokens point at palette names or give a literal hex.
3. **Components:** read tokens only, through the LookAndFeel or `Theme`. No component contains a colour, size, font name or radius.

All lengths are in **logical px**. JUCE multiplies them by Windows scaling × UI scale.

### Colour tokens (`roles`)

| Token | Graphite (DRAFT) | Used for |
| --- | --- | --- |
| `surface.window` | `n1` #121315 | window background, empty areas |
| `surface.strip` | `n2` #17181B | menu bar, status strip |
| `surface.panel` | `n4` #1D1E22 | Settings sections, popup menus, tooltips |
| `surface.field` | `field` #141518 | text-editor and list backgrounds |
| `surface.highlight` | `mix(accent, #000000, 0.51)` #1F5F62 | highlighted menu or list row |
| `divider` | `n0` #0D0E10 | 1 px lines between strips |
| `edge` | `n9` #2C2E33 | outline of windows, panels, popups |
| `text.primary` | #E4E6EA | main text |
| `text.muted` | #A3A7AF | captions, menu bar items, status readout |
| `text.faint` | #71757D | units, chevrons, hints (never alone) |
| `text.disabled` | #4E5259 | disabled controls, placeholder copy |
| `accent` | `accent` #3FC1C9 (the palette entry) | on / selected / focus, slider fill end |
| `accent.deep` | `mix(accent, #000000, 0.28)` #2D8B91 | slider fill start, switch track start |
| `accent.on` | `mix(accent, #000000, 0.81)` #0C2526 | text on a solid accent fill |
| `focus` | `mix(accent, #000000, 0.51)` #1F5F62 | 1 px keyboard-focus ring |
| `state.play` | `green` #4CC38A | Play label |
| `state.record` | `red` #E5534B | Record (later), meter clip |
| `state.warning` | `amber` #E3B341 | notices, meter hot |
| `meter.ok` | `green` | meter body (later) |
| `meter.hot` | `amber` | meter upper range (later) |
| `meter.clip` | `red` | meter clip (later) |
| `switch.knob` | #E4E6EA | the knob of a toggle switch |

Meter and record tokens ship now so the meaning is fixed before 4.1 uses them. In 1.3 only `meter.ok` is drawn, by the device selector's input meter.

### Surfaces (`surfaces`)

A surface is how a rectangle is filled. There are three kinds, and every widget uses one:

| Surface | Fill | Top inner line | Bottom inner line | Used by |
| --- | --- | --- | --- | --- |
| `flat` | one role colour (`surface.window`, `surface.strip`, `surface.panel`) | none | none | window, status strip, menu bar, Settings panels |
| `raised` | vertical gradient `top` → `bottom` | white at `highlight` alpha | black at `shade` alpha | buttons, combo boxes, switch knob |
| `inset` | vertical gradient `top` → `bottom` | black at `shade` alpha | white at `highlight` alpha | readouts, text editors, slider and switch tracks |

The transport strip is `raised` with a gentler gradient (`surfaces.strip`), so the bar itself reads as glass. Graphite values (DRAFT):

| Key | top | bottom | highlight | shade |
| --- | --- | --- | --- | --- |
| `surfaces.raised` | #2A2C31 | #222428 | 0.07 | 0.40 |
| `surfaces.raisedHover` | #2F3137 | #26282C | 0.09 | 0.40 |
| `surfaces.pressed` (a raised control while held, or a TextButton toggled on) | #1C1D21 | #212327 | 0.04 | 0.45 |
| `surfaces.inset` | #141518 | #1A1B1F | 0.04 | 0.50 |
| `surfaces.strip` | #202125 | #1A1B1E | 0.05 | 0.00 |

Every surface also has a 1 px `edge` outline at `radius.m`, except strips, which have a `divider` line on the side that meets the next strip. A TextButton toggled on draws `pressed` plus a 1 px `accent.deep` outline.

### Type (`type`)

| Key | Graphite (DRAFT) | Notes |
| --- | --- | --- |
| `type.fonts.ui` | `Inter` | all interface text |
| `type.fonts.readout` | `JetBrains Mono` | position, BPM, latency numbers, device readout values |
| `type.sizes.small` | 11 | status strip, units |
| `type.sizes.body` | 12 | controls, labels, menus |
| `type.sizes.label` | 13 | row captions in Settings (Stop, Input latency, …) |
| `type.sizes.title` | 16 | Settings section headings |

- **Sizes** are point heights in logical px, set with `Font::withPointHeight` so they match design-tool sizes.
- **Weights:** there are only two, regular and strong. Strong is used only for headings and the Play label. A bundled family supplies both files. For a system font, strong is its bold.
- **Font names** resolve first against the bundled fonts, then against installed Windows fonts. An unknown name is an invalid value.

### Spacing, radii and sizes

| Key | Graphite (DRAFT) | Replaces in `Layout.h` |
| --- | --- | --- |
| `space.xxs` / `xs` / `s` / `m` / `l` / `xl` / `xxl` | 2 / 4 / 6 / 8 / 12 / 16 / 24 | `gap` → `space.m` |
| `radius.s` / `m` / `l` | 3 / 5 / 8 | — |
| `radius.pill` | — (computed: half the height) | — |
| `line` | 1 | edge and divider thickness |
| `size.row` | 24 | `rowHeight`; also the menu bar and popup-menu item height |
| `size.caption` | 120 | `labelWidth` |
| `size.button` | 60 | `buttonWidth` |
| `size.field` | 120 | `fieldWidth` |
| `size.fieldWide` | 240 | `wideFieldWidth` |
| `size.slider.track` | 6 | linear slider track height |
| `size.slider.thumb` | 10 | diameter of the slider thumb shown while hovered or dragged |
| `size.switch.width` | 30 | toggle switch width (its height is `size.row` − 2 × `space.xs`) |
| `size.scrollbar` | 10 | scrollbar thickness |
| `size.settings.width` / `height` / `list` | 520 / 640 / 140 | `settingsWidth` / `settingsHeight` / `settingsList` (the opening size, and the list of groups added to its width) |
| `size.window.width` / `height` | 1280 / 800 | the main window's opening size |
| `size.window.minWidth` / `minHeight` | 800 / 500 | the main window's smallest size |

`Layout.h` is deleted in 1.3. Sizes live in the theme so a theme can also change density.

### Window chrome
`window.titleBar`: `"dark"` or `"light"` (Graphite: `"dark"`). Windows keep their native title bars, so Snap layouts and Windows' own crisp rendering still work. On Windows 11 and 10 (20H1+), the app asks Windows for a dark title bar with `DwmSetWindowAttribute(DWMWA_USE_IMMERSIVE_DARK_MODE)` on every top-level window when the window is created and on every theme change. Older builds ignore it.
- Every top-level window derives from **`ThemedWindow`** (a `DocumentWindow` with a native title bar). It sets the title bar whenever Windows (re)creates the native window (`parentHierarchyChanged`) and on every theme change (`lookAndFeelChanged`), along with its native background: the backdrop's base colour, always opaque (theme-engine.md, Crispness).

## Theme files

### Format
UTF-8 JSON. Shipped Graphite, in full shape (abbreviated here):

```json
{
  "name": "Graphite",
  "window": { "titleBar": "dark" },
  "palette": { "n0": "#0D0E10", "n1": "#121315", "accent": "#3FC1C9", "...": "..." },
  "roles": { "surface.window": "n1", "accent": "accent", "text.primary": "#E4E6EA", "...": "..." },
  "surfaces": {
    "raised": { "top": "#2A2C31", "bottom": "#222428", "highlight": 0.07, "shade": 0.40 },
    "...": {}
  },
  "type": { "fonts": { "ui": "Inter", "readout": "JetBrains Mono" },
            "sizes": { "small": 11, "body": 12, "label": 13, "title": 16 } },
  "space": { "xxs": 2, "xs": 4, "s": 6, "m": 8, "l": 12, "xl": 16, "xxl": 24 },
  "radius": { "s": 3, "m": 5, "l": 8 },
  "line": 1,
  "size": { "row": 24, "strip": 32, "...": 0 }
}
```

- **Colours:** `#RRGGBB`, `#RRGGBBAA`, or a palette name. Palette entries must be hex. Role and surface colours may name palette entries but not other roles, so there are no chains or cycles.
- **Numbers and ranges:** alphas 0–1, `space` and `radius` 0–64, type sizes 8–48, `line` 1–4, `size` 0–4000. Out of range is invalid.
- **Optional `extends`:** a user theme may name another theme (shipped or user, by `name`). Any key it leaves out comes from that theme, so a user theme can be as small as `{ "name": "Red accent", "extends": "Graphite", "roles": { "accent": "#E5534B" } }`. With no `extends`, a user theme extends Graphite. Chains may be any length. A missing parent is an error, and the theme that names it extends Graphite instead. A cycle is an error, and the selected theme extends Graphite directly (a loop has no order to apply).
- **Unknown keys** are reported as problems (they're nearly always typos) and otherwise ignored.
- **Nesting:** sections are JSON objects, and keys inside `roles` and `size` may contain dots (`"surface.window"`, `"slider.track"`). Problems spell paths with dots throughout (`roles.surface.window`).
- **Palette names follow the palette:** a colour spelled as a palette name keeps pointing at that name, so a theme that only changes `palette.accent` recolours every token that names `accent` (in Graphite: the accent and its shades).

### Where they live
- **Shipped themes** live in `resources/themes/*.json` and are embedded in the exe with `juce_add_binary_data`. They're read-only, and a shipped theme must define every key (a test checks this).
- **User themes** are `%APPDATA%\WorldsWorstDAW\themes\*.json`, the `themes` folder beside the settings file (so tests with a temporary settings folder get a temporary themes folder). The folder is created the first time it's needed. The theme list is re-read each time Settings opens. A user theme's display name is its `name`. If two files share a name, the later one alphabetically by filename gets " (2)" appended in the picker.

### Loading and problems
- **One function** resolves a theme: `resolveTheme (json, parent) -> { Theme, problems }`. It starts from the parent's resolved values and applies each key that validates. Each invalid key is a problem, and its value stays the parent's. Following `extends` (finding the parent, catching cycles) is `ThemeManager`'s job; a shipped theme resolves on top of an empty `Theme`.
- **Problem strings** are short: `<path> "<value>" isn't a colour` / `… is out of range (0–64)` / `… isn't a known key` / `… isn't an installed font` / `… isn't a number` / `… isn't "dark" or "light"`.
- **Unreadable JSON:** at startup, use Graphite and report the problem. A load with several notices (theme problems and an uninstalled Font preference) shows them as one. On a live reload, keep the current theme and report it. Notepad and other editors can leave a half-written file for a moment, so the look never flashes.
- **A missing selected theme:** at startup, use Graphite and report it. The preference is kept, so restoring the file restores the theme. While running, a selected file that disappears keeps the current look like an unreadable one (some editors save by deleting and renaming), and the watcher keeps watching for it.
- **Notice wording** for whole-file failures: `Theme "X": the file can't be read (<parser message>). Keeping the current look.` (or `Using Graphite.` at startup), and `Theme "X" isn't in the themes folder. Using Graphite.` A Font preference that isn't installed: `Font "X" isn't installed. Using the theme's font.`
- A notice raised before the status strip exists (at startup) is kept and shown once the main window is up.
- **The notice** is shown through `StatusBar::showNotice` after every load or reload that has problems: the first problem, then `(+N more)`. A reload with no problems shows nothing.

### Live reload (1.4)
- `ThemeManager` runs a message-thread `juce::Timer` at 500 ms. It compares the modified time and size of the selected user file and of every user file in its `extends` chain, and calls `reload()` on a change.
- On a change, it re-resolves and applies. Shipped themes never change, so selecting Graphite watches nothing.
- No audio-thread code is involved.

### Duplicate theme (1.4)
- It writes the *resolved* current theme with every key, plus `"extends": "Graphite"`, so keys added in future versions still get defaults.
- Keys are written in the spec's order with a 2-space indent, so a diff stays readable.
- The file name is `<name> copy.json` (then `copy 2`, …). The new theme is selected after writing.

## How components read tokens

### Pieces
- **`Theme`** is a plain value type with one named member per token, for example `theme.roles.accent` (`juce::Colour`), `theme.size.row` (`int`) and `theme.surfaces.raised`. Fonts are resolved `juce::Typeface::Ptr`s.
  - A single table lists every token as (JSON path, valid range, accessor to its member). That table drives parsing, validation, unknown-key detection, Duplicate's writer and the "shipped theme is complete" test. Adding a token means one table row and one member.
- **`ThemeManager`** is owned by `Application`, created from the engine's `AppPropertyStorage` before any window.
  - It holds the current `Theme` and owns the shared `ThemeLookAndFeel`.
  - It reads and writes the theme, UI-scale and font preferences.
  - It lists user themes, watches files (1.4), and reports problems through a `std::function<void (const juce::String&)> onNotice`, the same pattern as `AudioEngine::onNotice`.
- **`ThemeLookAndFeel`** derives from `juce::LookAndFeel_V4` and is set with `LookAndFeel::setDefaultLookAndFeel` at startup, so stock JUCE widgets need no per-component code.
  - **`apply (const Theme&)`** sets every relevant JUCE colour ID from the tokens. This covers `ResizableWindow`, `TextButton`, `ToggleButton`, `ComboBox`, `PopupMenu`, `Label`, `TextEditor`, `ListBox`, `ScrollBar`, `Slider`, `TooltipWindow`, `AlertWindow` and `CaretComponent`. It also covers the colour IDs `AudioDeviceSelectorComponent` uses.
  - **Draw overrides**, so the surfaces look as specced:
    - `drawButtonBackground` (raised, raisedHover or pressed);
    - `drawToggleButton` (a switch: `inset` pill track, filled `accent.deep` → `accent` when on, and a raised `switch.knob` pill, with the label to the right);
    - `drawComboBox` (raised, with a `text.faint` chevron);
    - `drawLinearSlider` (horizontal: an inset track `size.slider.track` high with an `accent.deep` → `accent` fill to the value and no thumb, plus a raised round thumb `size.slider.thumb` across while hovered or dragged; `LinearBarVertical`, the BPM: an inset field with the value in the readout font);
    - `fillTextEditorBackground` / `drawTextEditorOutline` (inset, with its outline in `focus` when focused);
    - `drawPopupMenuBackground` / `drawPopupMenuItem`;
    - `drawMenuBarBackground` / `drawMenuBarItem`;
    - `drawScrollbar`;
    - `drawTooltip`;
    - `drawTickBox` (used by the device selector's channel lists: an inset square with an `accent` tick);
    - `drawLevelMeter` (the device selector's input meter: an inset bar filled with `meter.ok`).
  - **Fonts:** every piece of text has a **text style**: `body` (the default), `small`, `label`, `title` (strong), `strong` (the Play label) or `readout` (the fixed-width font). `Theme::font (TextStyle)` maps a style to a font, and a component opts in with `ThemeLookAndFeel::setTextStyle (component, style)`. `getLabelFont`, `getTextButtonFont`, `getComboBoxFont` and the slider text box (`createSliderTextBox`, which inherits the slider's style) all read it, so fonts follow a theme change with no per-component code. Menus use `body`. `getTypefaceForFont` maps JUCE's default sans-serif to the ui font, so stock widgets that pick their own font size (the device selector's channel lists) still use the theme's typeface.
  - **Focus:** a focused control draws its 1 px outline in `focus` instead of `edge` while it has keyboard focus, and only then. (It's drawn on the edge, not outside it: JUCE's outside-the-edge outline is a separate window per control, which isn't worth the cost.)
  - **Accessor:** `static const Theme& ThemeLookAndFeel::theme (const juce::Component&)` returns the theme of the component's LookAndFeel. Custom layout code reads sizes and fonts from it.
- **Components** set up their bounds in `resized()` from `theme(*this).size.*` and `space.*`.
  - They re-read per-instance colours in an overridden `lookAndFeelChanged()`, which then calls `resized()` and `repaint()`.
  - Per-instance roles go through colour IDs: the Play button's off-state text colour is `state.play`, captions are `text.muted`, and the status strip's notice is `state.warning`. The position, BPM and latency values use the `readout` text style.
  - Any `paint()` that draws directly uses token values only.

### Settings layout (1.4)
The three sections stack in a vertical `Viewport` that always fills its width. Each section is a `title` heading, `space.s`, then its rows, all on a `surface.panel` panel padded by `space.m`. Sections are `space.xxl` apart, with `space.xl` around the stack. Appearance rows are `size.row` high with `space.s` between them. The device selector sets its own height, and the stack re-lays itself out (asynchronously) when it does.

### Applying a change
`ThemeManager::reload` resolves, then `apply` calls `lookAndFeel.apply (theme)`, then calls `sendLookAndFeelChange()` on every top-level window. It reapplies the dark title bar, and repaints.

### UI scale (1.4)
- The preference is a number in [0.75, 2.0], default 1.0, and is applied with `juce::Desktop::getInstance().setGlobalScaleFactor`. It multiplies with Windows' per-monitor scaling, and both stay vector.
- After a change, any top-level window that no longer fits its display's user area is shrunk and moved to fit (`ThemedWindow::fitToScreen`, also run on every theme change since sizes are tokens). A window's minimum size gives way to a display too small for it.
- The choices are a combo box of the eight values above. Other values in the settings file are clamped.

### Font preference (1.4)
- `"theme"` (Theme default) or a font name. Anything but `"theme"` replaces `type.fonts.ui` after the theme is resolved. `type.fonts.readout` is never replaced.
- The listed choices are the bundled fonts plus Segoe UI. Any installed font name typed into the settings file also works.

## Fonts

- **Bundled** (all under the SIL Open Font License 1.1):
  - **Inter** (Regular, Medium = strong);
  - **JetBrains Mono** (Regular, Medium = strong);
  - **Atkinson Hyperlegible** (Regular, Bold = strong).
- **Files:** `.ttf` files go in `resources/fonts/<Family>/`, with each family's `OFL.txt` beside them. They're downloaded from each project's official release. The build session records each version and SHA-256 in `decisions.md`.
- **Git LFS:** this is the repo's first binary asset, so 1.3 adds `*.ttf filter=lfs diff=lfs merge=lfs -text` to `.gitattributes` and runs `git lfs install` (git-lfs 3.7.1 is already installed).
  - CMake configure **fails with a clear message** if any `.ttf` is still an LFS pointer file (it starts with `version https://git-lfs`). A clone without LFS can't silently build a fontless app.
- **Embedding and registration:** fonts are embedded with `juce_add_binary_data` (one `WorldsWorstDAWResources` target holding themes and fonts). They're registered at startup with `juce::Typeface::createSystemTypefaceFor`, before the first window.
- **Segoe UI** is not bundled. It's always present on Windows 10/11.

## Crispness
- **Vector only.** Everything is drawn with `Graphics` paths, gradients and text. No cached images, no bitmaps, no `DropShadow`/`GlowEffect`.
- **Pixel-snapped lines.** Lines are `line` logical px thick. Outlines and dividers are snapped to whole physical pixels by using `Graphics::getInternalContext().getPhysicalPixelScaleFactor()`, so a 1 px edge never smears across two pixels at 125% or 150%.
- **Text** is JUCE's own vector text at the scaled size.

## Real-time
No theme code runs on the audio thread. Loading, watching, parsing and drawing all happen on the message thread. Repaints at screen rate (the position readout) draw two gradients and some text, so they cost no more than today's widgets. Say so in the commit messages.

## Code layout
```
resources/themes/graphite.json             shipped DRAFT theme, every key
resources/fonts/<Family>/*.ttf, OFL.txt     bundled fonts (Git LFS)
src/ui/theme/Theme.{h,cpp}                 Theme value type, token table, resolveTheme, contrastRatio
src/ui/theme/ThemeManager.{h,cpp}          current theme, prefs, user files, watching, notices
src/ui/theme/ThemeLookAndFeel.{h,cpp}      colour IDs, draw overrides, fonts, theme() accessor
src/ui/theme/Fonts.{h,cpp}                 registers bundled typefaces, resolves names
src/ui/theme/ThemedWindow.{h,cpp}          top-level window base: background and dark title bar
src/ui/SettingsPage.{h,cpp}                1.4: renamed from AudioSettingsWindow (SettingsPage, a panel, since 11.3e); settings.md
src/ui/AppearanceSection.{h,cpp}           1.4: theme picker, UI scale, font, duplicate, open folder
src/ui/Layout.h                            deleted in 1.3
```

## Tests
Tests use JUCE `UnitTest` and touch no window and no real `%APPDATA%`. File tests use a temp folder.

**1.3**
- **Shipped theme is complete:** every token in the table is present in `graphite.json`, valid, with zero problems.
- **Contrast (WCAG relative luminance):** `contrastRatio` returns 21 for black on white and 1 for equal colours. The Graphite pairs meet these minimums:
  - ≥ 4.5: `text.primary` and `text.muted` on `surface.window`, `surface.strip`, `surface.panel`, `surface.field`, and both ends of `surfaces.raised` and `surfaces.inset`;
  - ≥ 4.5: `accent` and `state.play` on both ends of `surfaces.raised`, and `accent.on` on `accent`;
  - ≥ 4.5: `state.warning` on `surface.strip`;
  - ≥ 3.0: `text.faint` on `surface.panel`, both ends of `surfaces.inset` and `surfaces.raised`.

  (`text.disabled` is exempt, as WCAG allows.)
- **Validation:** `resolveTheme` on hand-written JSON:
  - a bad hex gives a problem, and the value stays the parent's;
  - an out-of-range number gives a problem;
  - an unknown key gives a problem;
  - a role naming another role gives a problem;
  - an unknown font gives a problem.

**1.4**
- **Partial override:** `{ "extends": "Graphite", "roles": { "accent": "#FF0000" } }` changes only `accent`, with zero problems.
- **Extends chain and cycle:** A extends B extends Graphite resolves. A ↔ B gives a problem, and each falls back to Graphite.
- **Unreadable reload:** load a valid user file, overwrite it with `{"name": "x", "roles": {`, reload. The theme is unchanged and there's one problem.
- **Duplicate round trip:** duplicate Graphite, then resolve the written file. The result equals Graphite member for member, with zero problems.
- **Preferences round trip:** theme name, UI scale (also clamping 3.0 → 2.0) and font survive recreating `PropertyStorage` in a temp folder.

## Steps
- **1.3 Theme tokens v0** `[F]` for the token structure:
  - `Theme`, the token table, `resolveTheme` and `contrastRatio`;
  - shipped `graphite.json`, `ThemeLookAndFeel` and `ThemeManager` (shipped theme only);
  - bundled fonts with LFS and the pointer check;
  - the dark title bar;
  - TransportBar, StatusBar, AudioSettingsWindow and Main moved onto tokens, and `Layout.h` deleted.

  Tests: complete, contrast, validation.
- **1.4 User themes and Appearance:**
  - the user themes folder, `extends`, per-value fallback and notices;
  - live reload;
  - Audio Settings renamed to Settings, with the Appearance section (theme, UI scale, font, duplicate, open folder);
  - persisted preferences.

  Tests: partial override, chain and cycle, unreadable reload, duplicate round trip, preferences round trip.

**Done when** the tests pass, and on Stephen's PC:
1. The app opens in Graphite with menus, popups, the device selector, scrollbars and the title bar all themed. No default JUCE colours remain.
2. At 100%, 150% and 200% Windows scaling, text and 1 px edges are sharp. At 125%, edges don't blur into 2-pixel lines.
3. While playing at 120 BPM, the position readout updates smoothly and its digits don't shift sideways.
4. (1.4) Duplicate Graphite, change `accent` in Notepad and save. The app repaints teal → new colour within a second.
5. (1.4) Type `"#3FC1C"` for a colour: an amber notice appears and everything else stays. Delete a closing brace and save: the look stays and a notice appears.
6. (1.4) UI scale 75% and 200% apply at once, and the main window still fits the screen. The Font setting switches between Inter, Atkinson Hyperlegible and Segoe UI live, and the number readouts stay fixed-width.
7. (1.4) Restart: the theme, scale and font are as you left them.

## Out of scope
The light theme (later, in Customization), the in-app colour editor (Customization milestone), per-track and bus colours (with the arrangement and mixer), icons and the logo (taste, later), animated transitions, shortcuts for UI scale, and theme import/export beyond copying files.
