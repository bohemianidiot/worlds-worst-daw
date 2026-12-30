# Graphics: themes, the Look panel, containers and drawing cost

Status: **designed 2026-12-26; built 2026-12-29** (away week, [away-week.md](../handoffs/away-week.md)). [theme.md](theme.md), [theme-engine.md](theme-engine.md) and [theme-adoption.md](theme-adoption.md) are history. Try it: [prototypes/graphics-page/index.html](../../prototypes/graphics-page/index.html) (double-click). Every look, name, default and number of pixels is **DRAFT** taste.

## Purpose
Today's style system can do almost anything, and that is how it presents itself: 89 rows on one page, 32 more on a second tab for whatever you click, and JSON on disk for the rest. Stephen calls it clunky, overbearing, spread out and confusing. It was built before most of the app, so the app's views also each solve corners, padding and shadows their own way, and it shows, Porcelain most of all.

It has to serve three people without three systems:
- **someone who picks a theme** and changes a setting or two;
- **someone who tweaks** on a short, clean page;
- **someone who writes themes** as code, down to one part of one panel.

### What goes wrong today
From the app's own screenshots of 24 December (Porcelain's arrangement, Lava's session view), enlarged with the contrast raised:

| What you see | Why |
| --- | --- |
| A rectangle of a slightly different colour round the panels, with hard corners outside the round ones (Porcelain and Lava) | A panel can't draw outside itself, so its **holder** draws its shadow, and the holder's own rectangle cuts that shadow off in a straight line. The panels sit against that rectangle's edge, so the cut runs right past their corners |
| The same in small, round buttons and device cards | The same cut, by the row or list that holds them |
| Square ends inside a round panel (track lanes, headers, scrolled lists) | Each view fills its own rectangle; nothing cuts it to the panel's shape |
| Titles and tabs that don't line up with what's under them | `Panel::insetsFor` is asked for by some views and not others, and says nothing about words |
| Corners that look wrong inside each other | `concentricRadius` exists and one place uses it |
| Selected things dark on dark in Porcelain | The text colour is set beside the fill, not worked out from it |

**Where the page and this spec differ,** the spec wins: the page writes `999` for `round`, wants blocks on their own lines, caps a card's corner as a whole rather than only the corner that needs it, has 23 parts, steps down only when you press the button, and shows a made-up pack.

## Pillars served
- **1, sleek and yours to style:** the whole of it. It also holds pillar 1 to its last line: effects cost frames only when a theme asks for them.
- **9, customisable, open all the way down, with presets that make it unnecessary:** three depths over one language.
- **8, never get in the way:** drawing steps down before it can disturb the sound.
- **Strains 3 and 9 a little:** a theme can't draw things of its own invention (custom painters). That waits for M20's language.

## Prior art
Researched 2026-12-26. Behaviour only.

| Product | What it does | Liked | Disliked | Borrowed |
| --- | --- | --- | --- | --- |
| **Vivaldi** | A theme is four colours (background, foreground, highlight, accent) and about nine settings: corner rounding, contrast, transparency, blur, saturation limit. Themes are shared on a site | A few settings change everything | Its settings as a whole: hard to find, asked to be split into basic and advanced. One user couldn't find corner rounding by searching for it | A page of about ten broad controls. Search finds a setting by any likely word |
| **Ableton Live 12** | Follow the system's light or dark; warm, cool or neutral; high contrast; four sliders (grid lines, brightness, colour intensity, hue) | Quick, always looks right | No editor: people edit undocumented files, reselect the theme to see a change, and keep copies because updates overwrite them | The small set. Our file is documented, live, and never overwritten |
| **FL Studio** | Hue, saturation, brightness, contrast, and a few pickers (text, selection, meters, steps); presets; a theme is one file, shared on the forum | One tint recolours everything | Extremes needed a separate switch to keep things visible | One file per theme. Readable text is worked out, not left to a switch |
| **Bitwig** | Contrast and brightness only; users built an editor that patches the program itself | Its clarity | "Doesn't resolve the problem" of a too-dark piano roll. People will go that far for theming | Openness from the start |
| **Reaper** | Themes are images plus WALTER, a layout language; a script gives sliders for a theme's parameters | Can become anything | "A cryptic proprietary scripting language"; packed files to unpack first | **A theme can offer sliders of its own.** Our code reads as plain words |
| **Blender** | Every colour of every editor in one long page | Complete | The same 17 colours repeated for 17 editors, 289 where 17 would do. An add-on sells grouped controls | Inheritance: a part follows its kind until you say otherwise |
| **VS Code** | Hundreds of named colours, set by lines of JSON that apply as you save, for one theme or all; a command writes your current look out as a theme | Everything has a documented name; tweak now, make a theme later | Not for casual users: no page for it | Your changes are a small file over a theme, and *Save as…* makes it one |
| **Obsidian, Style Settings** | A comment in a theme's CSS declares a slider (title, default, min, max, step), and it appears in one settings pane | The nearest thing to what Stephen asked for: the coder decides what the casual user gets | CSS itself: any selector, so updates break themes | `let heat = 60% control "Heat" 0%..100%`. We name the parts, so an update can't break them silently |
| **Material You (Android)** | One seed colour grows whole palettes; roles point into them; contrast is a level | One pick recolours everything and stays readable | Less control for anyone particular | Colours worked out from one another; contrast as one setting |
| **iOS and macOS** | Liquid Glass shipped, was criticised as hard to read, and got *Clear or Tinted* in 26.1. SwiftUI's concentric shapes: inner radius = outer radius less the distance | Corners that always agree | Glass over busy content | *Glass* is one slider down to solid. The concentric rule |
| **Windows acrylic** | Turns into a plain colour on battery saver, on weak hardware, or when transparency is off. Advice: don't stack it, don't use it on large areas | Never the reason a PC is slow | It switches without saying why | Stepping down, but ours says so |
| **KDE Plasma** | Global themes can run code; in March 2024 one deleted a user's files | Total freedom | Exactly that | A theme is data. It can't run anything |

**What we take from all of it:** people love a handful of controls that change everything, plus a documented way down. They hate repeated settings, settings they can't find, and files that break. **What we leave:** images as theme parts, any selector language, code in themes.

**What the user should be able to change:** everything in the register below, for the whole window, one panel, one kind of thing or one part.

Sources: [Vivaldi themes](https://help.vivaldi.com/article/browser-themes/), [Vivaldi's settings, from its users](https://forum.vivaldi.net/post/333805), [Live 12 manual](https://www.ableton.com/en/live-manual/12/first-steps/), [editing Live themes](https://forum.ableton.com/viewtopic.php?p=1836508), [FL Studio themes](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/envsettings_themes.htm), [Bitwig themes](https://cdm.link/2024/07/bitwig-themes/), [Bitwig theme editor](https://github.com/Berikai/bitwig-theme-editor), [WALTER](https://www.reaper.fm/sdk/walter/walter), [on WALTER](https://www.kvraudio.com/forum/viewtopic.php?p=9038064), [Blender T45352](https://developer.blender.org/T45352), [Quick Theme Editor](https://blenderartists.org/t/to-make-it-easier-to-create-new-themes-in-blender/1617116/2.md), [VS Code themes](https://code.visualstudio.com/api/extension-guides/color-theme), [Style Settings](https://github.com/obsidian-community/obsidian-style-settings), [Material colour](https://codelabs.developers.google.com/visualize-dynamic-color?linkId=8208212), [Liquid Glass toggle](https://www.macrumors.com/2025/10/20/ios-26-1-liquid-glass-toggle/), [ConcentricRectangle](https://developer.apple.com/documentation/swiftui/concentricrectangle.md), [acrylic](https://learn.microsoft.com/en-us/windows/apps/design/style/acrylic), [KDE on theme trust](https://planet.kde.org/david-edmundson-2024-03-20-trusting-content-on-the-kde-store). Some were read as search extracts, not in full (Reaper, Blender, Bitwig, FL, Material, Vivaldi's forum).

## Behaviour

### The idea in one paragraph
A theme is a text file of lines such as `strip.corners: 6`. Your changes to a theme are a second, small file of the same lines. Every control writes one of those lines, and every line shows on a control. The page, the inspector, search, the code's checks and the reference are all made from **one table** (the register), so they can't disagree.

### The Look panel, three depths
One panel, **Look**, docked like any other (View ▸ Look; DRAFT: right side, 370 px). Settings ▸ Appearance shows the same component. It sits beside the app so you see what you change.

**As built (6.1):** `src/ui/LookPage`, Themes and Adjust; `ThemeManager` opens `.look` files and keeps your changes. Where it differs, or waits:
- ***Start a new one*** stands under the pictures; *Install a theme…* took the folder's place with 6.4. *Delete* shows for a theme of your own. *Load a font file…* is at the foot of the font list (*Fonts*).
- **The mode belongs to each theme's changes,** but isn't one: it doesn't count as "changed", stays when you drop changes, and isn't written into a theme you save.
- **The drawing cost is worked out from what the theme asks for** (a moving background, glass, effects, shadows, glow), not measured: a measured word would jump about as you play.
- **Readability is said, not fixed:** the old *Fix* wrote JSON over the theme. The foot names the panel and the ratio.
- **A change is worked out for the window and all eleven panels in about 32 ms** (optimised build, 2026-12-27; 100 before copies stopped going through JSON text), so a slider moves about 30 times a second. A thread for each panel was slower.
- **Old `.json` themes are read as lines in memory.** *Save* writes a `.look` beside the `.json`, which stays and is then left out of the list.
- **The panel is a zone of its own** (`Zone::look`), Graphite without effects in the mode you're in. In Settings it sits on a card of its own.

- **Three rows of Adjust unfold in place** (Stephen, 2026-12-27: the ten were "maybe overly simplified"): *Corners* into panels, cards and buttons; *Depth* into the shape of the same three and where the light comes from; *Font* into titles, lists, buttons and numbers. Closed, it's still ten rows. What a row opens is its `more` in the register, and which are open is remembered.
- **Beside the page** (compared at one size in Graphite, Porcelain and Lava, 2026-12-29): joined choices with the chosen one filled, handles on the sliders, an arrow on lists, the same row height. **Still different, on purpose:** the panel is drawn in Graphite's own colours, light with a light theme, so its accent is teal, not the page's blue; words sit on the containers' word line, 8 px in from the boxes, where the page has one line; the accent you have is a square like the others; *Movement* says in words why it's off; *Save as…* also works with nothing changed, which makes a copy; "changed" stands beside a theme's name in small letters.
- **Everything, as built (6.2):** `src/ui/LookEverything`, made of the same `LookRow` as Adjust; `StyleMenu` finds the part under the mouse and picks. Where it says more than the design:
  - **The list of parts is the tree's top** (28 kinds and things of their own); a part's page ends with the ones that follow it, so 90-odd parts are never one list. Its *Change* row is the way back up.
  - **Search** shows parts called that first, then settings with a line of their own in the theme or your changes, the window's, and those whose part you named as well ("strip glow"). At most 40 rows. In Lava *glow* matches 160 and lists 16. The code is `look::find`, tested to find every setting by its plain name.
  - **Only in Mixer** starts on when you've already changed that part in that panel alone, since those lines beat the wider ones.
  - **A button that's on** gives *Buttons that are on*, a track's empty lane *Track lanes*.
  - ***Pick a part*** washes and names what's under the mouse in every window of the app, in the look of *Drop places*. The wheel still scrolls; the Look panel stays usable; nothing else hears the click.
- **A panel you ask for that has no room docked floats** (docking.md): on a small window *Style…* would otherwise open a folded Look panel.
- **Settings, Appearance, *Open beside the song*** closes Settings and docks the panel.

It is **always drawn plain** (Graphite's colours, dark or light with the mode, no effects), so a theme that went wrong can't hide its own repair. Menus stay plain too (decisions.md 2026-12-03).

| Depth | What's there | Controls today | New |
| --- | --- | --- | --- |
| **1. Themes** | Mode (Dark, Light, System) and a picture of each theme, drawn live from it. *Install a theme…*, *Start a new one* | the gallery, at the top of an 89-row page | **2** |
| **2. Adjust** | Accent, Background, Contrast (Soft, Normal, High), Corners, Depth, Glass, Movement, Text size, Font, Spacing (Compact, Normal, Roomy). Then up to four the theme offers itself | the same 89 rows, some hidden until they apply | **10**, and up to 4 of the theme's |
| **3. Everything** | A search box, *Pick a part*, 10 window-wide settings and the list of parts | 32 rows for a surface, on a separate tab | **6** for a surface, 17 finer ones behind a button |

How today's were counted (AppearancePage.cpp, 2026-12-26): 77 rows in `buildSettings` with its loops written out, and 12 effect rows; `materialBlock` makes 32. New: the page's own register, 11 + 10 window settings, 17 surfaces of 23 properties and 6 other things with 14 between them, 426 in all. The app will have more parts than the page, not more controls to look at.

**The ten, and what each writes.** Each always does something, on every theme. One that can't is greyed and says why (*Movement* on a theme where nothing moves).

| Control | Line | What it reaches |
| --- | --- | --- |
| Accent | `accent` | Everything that names it: buttons that are on, selection, rings, glows |
| Background | `background` | Behind the panels. Lights a theme draws there stay |
| Contrast | `contrast` | Quiet text and outlines move towards or away from the text colour |
| Corners | `corners` | The panels; everything inside is worked out from it (*Containers*). 0 is square everywhere |
| Depth | `depth` | Every shadow, lit edge and inner shading. 0 is flat |
| Glass | `glass` | How see-through panels are. 0 is solid |
| Movement | `movement` | Moving backgrounds. 0 is still |
| Text size, Font | `text.size`, `text.font` | All text; numbers and titles can have fonts of their own at depth 3 |
| Spacing | `spacing` | Padding, gaps between controls, row heights |

**Clicking a part.** *Pick a part*, then click: things light up under the mouse, and the panel shows the one you clicked. Right-click ▸ *Style…* does the same. It shows:
- **what you're changing**, widest at the end: *Mixer strips*, *Cards*, *Everything*. The narrowest is chosen;
- a tick, **Only in Mixer**, off at first;
- its six main settings: Fill, Corners, Outline, Shape (Flat, Raised, Soft, Sunk, Bevel), Glow, Text. A thing that isn't a surface has only its own few (a clip: Strength, Corners, Outline, Waveform);
- **17 finer settings** behind a button.

**Search** matches the plain name, the code name and other likely words ("radius", "transparent", "decal"). It lists what is really set, and says how many more just follow those: *glow* finds 52 settings and shows 6.

**Every row, everywhere, is the same row:** a dot when you've changed it, an arrow back to the theme's own, and its code name under it while the code is open.

**The foot** always shows the drawing cost and what drives it, whether text is readable, and *Undo*, *Drop changes*, *Save as…*.
- **Undo** steps through changes to the look, one step for a drag. Ctrl+Z does it while the Look panel has the focus; it is never mixed with the song's undo.
- **Your changes stay until you save or drop them,** for each theme, and now across restarts too (kept in `changes/<theme>.look`). Themes that come with the app are never written to.
- **Save as…** makes a theme of your own from the theme and your changes. **Save** puts changes into a theme that is yours.

### Fonts
Decided 2026-12-27 (decisions.md); which ones, and which theme has which, is DRAFT.
- **Eleven families come with the app,** all under the Open Font License, unchanged from their makers, each with its `OFL.txt` beside it in `resources/fonts/` (Git LFS): Atkinson Hyperlegible, Barlow, Chakra Petch, IBM Plex Mono, IBM Plex Sans, Inter, JetBrains Mono, Space Grotesk, Varela Round, VT323, Zilla Slab. Varela Round and VT323 have one weight, so their headings aren't stronger.
- **The themes' own:** Graphite IBM Plex Sans and Plex Mono; Calm Atkinson Hyperlegible; Console 70 Barlow; Lava and Signal Space Grotesk; Orbit Chakra Petch; Porcelain Varela Round; Terminal IBM Plex Mono. Numbers in Lava and Signal are JetBrains Mono: a font for numbers needs digits of one width, or a running position shivers. Of the eleven, that's Varela Round, both Plexes, JetBrains Mono and VT323. None needs a font of Windows' any more, so they look the same on the Mac.
- **The list** (`src/ui/FontList`) is a popover beside the row: every font there is, each name in itself, with a search. *With the app*, *Loaded by you*, *Only on this computer* (a song or theme on another computer won't have those). A click tries a font and leaves the list open; closing it makes one step for Undo. *Load a font file…* copies the file into the fonts folder.
- **Later:** Google Fonts from inside the app.

### The shipped themes
Retuned 2026-12-29 (6.5), each judged on the arrangement, mixer, notes and devices before and after. All of it **DRAFT**. Three rules, with the exceptions named:
- **One accent.** It says what's on, selected or yours to move. Panels don't each bring their own. (Lava's Devices are orange; Terminal's screens use the phosphor where its case uses dark green.)
- **A clip is its track's colour,** filled enough to tell tracks apart from across the room, with its notes or waveform in near-white or near-black on it. (Orbit's stay faint, 14 %, with a coloured edge: it's a theme of lines.)
- **What's on is filled,** with writing that reads on it.

| Theme | What it is now |
| --- | --- |
| Graphite | Plain and docked, teal. Clips were coloured by type; now each is its track's |
| Calm | Graphite with larger letters and soft colours, clips at half strength |
| Porcelain | One pale clay with soft shadows, a blue accent and five coloured tracks (was all greys). Dark mode is the same clay, dark; it was glass over lights, which was another theme |
| Lava | Glass over slow light, magenta throughout, orange in Devices only (was a colour a panel). Screens are darker, so notes stand out. Its light mode is its own |
| Signal | Black and round, one lime (was an accent a panel), and only the position lit |
| Orbit | Black and square with thin lines. Panels are solid with a faint light in two corners; floating ones let the notes under them through |
| Console 70 | Cream hardware, orange, and tracks in orange, teal, mustard, brown and olive |
| Terminal | Grey case with dark green on it, phosphor green on the screens only |

Every theme passes in both modes, on every panel: text at the readability limits, the accent at 2.5:1, play, record and warning at 3:1 (`ShippedLookTest`). Known: Orbit's first track, near-white, almost vanishes when Orbit is turned to light.

### The code
**Code** opens beside the Look panel: *Your changes* (editable) and the theme itself (read-only if it came with the app). It is live both ways: a control writes its line and the line lights up; a line you type moves the control. Any editor works too: files reload when saved.

**The language.** UTF-8 text, extension `.look` (DRAFT name). One statement a line; `//` starts a comment. Comments, order and spacing are kept when a control changes a line.

```
theme "Night Bus" from Graphite
by "Sam"   version 1.2   licence "CC BY 4.0"

let rain  = #5B8CFF                                  // a name of your own
let shine = 60%  control "Shine" 0%..100%            // also a slider on Adjust

accent:  rain
corners: 14
glass:   30%

card.fill: mix(accent, #0B0D12, 88%)                 // a colour worked out from others
button {                                             // the same as button.corners, button.glow
  corners: corners / 2
  glow:    shine * 40%
}
in mixer { strip.fill: darker(card.fill, 20%) }      // only in one panel
when light { background: #EEF1F6 }                   // only in light mode
```

| Statement | Means |
| --- | --- |
| `theme "Name" from Parent` | First line. No `from`: from Graphite. Your-changes files have no such line |
| `by`, `version`, `licence` | Shown when someone installs it |
| `let name = value` | A name. It can't be a setting's name. Your changes may set a theme's name again, and keep its slider |
| `… control "Label" lo..hi` | Puts that name on *Adjust*. The first four show; more are a problem |
| `setting: value` | Any key in the register |
| `thing { … }` | Shorthand for a shared beginning |
| `in panel { … }` | Only in that panel, or in several: `in tracks, notes { … }` |
| `when dark { … }`, `when light { … }` | Only in that mode. `in` and `when` can hold each other |

**Values:** `12` (px, or degrees), `45%`, `#RGB`, `#RRGGBB`, `"a font"`, a choice's word, a name, another setting's key, a list with commas. `a@30%` fades a colour. `+ - * /` and brackets work on numbers. `auto` lets the app work it out (text), `none` removes, `round` is a fully round corner. A block may sit on one line.

**Functions, all of them:** `mix(a, b, 30%)`, `lighter(c, 10%)`, `darker(c, 10%)`, `readable(c)` (dark or light, whichever reads on c), `min`, `max`, `nest(r)` (the corner that fits inside the holder's), `gradient(angle, a, b, …)`, `radial(x, y, a, b, …)` (from a point outwards), `light(x, y, size, colour)` (a background light), `spread(hue, span, saturation, lightness, count)` (track colours round the wheel), `mark("file.svg")` (a corner mark of your own). `inset` is the container's padding, `backdrop` the colour behind the thing being drawn. A fill can be a colour with lights on it: `#140F1C, light(20%, 30%, 90%, accent@55%)`. No loops, no conditions, no reading files, the clock or the song: that is M20's language.

**Setting names inside a block** are looked up from the top: in `button { corners: corners / 2 }` the second `corners` is the window's.

**Which line wins.** Your changes beat the theme, at any width. Within each, the narrowest wins, in this order: the part in this panel, the part anywhere, its kind in this panel, its kind anywhere, and so on out to `all`. The later of two equal lines wins, and a `when` line beats one without. A child theme's line replaces its parent's line with the same key and panel.

**Problems** name the line and what to do, in plain words, and never stop the rest. The bad line is skipped, and the next line that would have applied stands in:
- `Line 5: There is no colour called "magent". Did you mean "magenta"?`
- `Line 6: There is no setting called "strip.fil". Did you mean "strip.fill"?`
- `Line 9: Corners goes from 0 to 32`
- `Line 12: This value is worked out from itself`

While you type, the last good value of a half-written line stays on screen (300 ms after the last key it counts as finished). Completion offers keys, names and choices from the register; hovering a key shows its plain name, range and default.

**The reference** is a group of the Guide, *Writing a look*, made from the register each time the Guide is (`look::reference`), so it's never stale.

**As built (6.3):** `src/ui/LookCode`, on JUCE's code editor; what it offers and says is `src/ui/theme/LookWords.cpp`, tested without a window.
- ***Code*** stands beside the tabs (and is the action `look.code`). It opens under the controls, or beside them once the panel is wide enough for both; drag its header to move it, the line between to size it. Open or not, where and how big is kept.
- **Under the controls,** the two lines on cost and readability make room for it.
- **Nothing typed is lost or misplaced:** `ThemeManager` holds it until it's worn, and wears it first when a control, Undo, Drop changes, Save or another theme comes sooner.
- **What you type** is one step of the look's Undo for a run of keys, and Ctrl/Cmd+Z in *Your changes* is that undo. In a theme's own text it is the text's.
- **A theme of yours** is written to its file as you type, so *Undo* at the foot doesn't reach it. Its name stays: *Save as* gives another. A theme from before `.look` files is read-only until it's saved.
- **What it offers:** arrows choose, Enter or Tab takes, Esc closes, Ctrl+Space asks. It opens on a letter or after a colon.
- **DRAFT looks,** in the panel's own plain colours: keys in the accent, texts and colours in the warning colour, numbers in Play's green; a line with a problem washed red, the line a control just wrote washed in the accent for a second and a half. Text style `code`: the numbers' font, small, never in capitals.

### The register
One table in code (`src/ui/theme/Register`), one row a property: key, plain name, type, range or choices, other words to find it by, what it costs, and which things have it. Everything above is made from it. **Adding something to the look is adding a row.** The page's own register is the starting list (`PAGE`, `WINDOW`, `SURFACE_MAIN`, `SURFACE_FINE`, `OWN`, `THINGS` in its script); its key names are the design, DRAFT.

**As built (5.4):** `Register.{h,cpp}` is the table, `Look.{h,cpp}` reads, edits and works out the language, `LookPaint.cpp` turns a look into what the drawing reads (`paint`) and an old JSON theme into lines (`fromOld`). The eight shipped themes are in `resources/themes/look/`; Graphite's has a value for every setting. The app opens these since 6.1. The old JSON of the eight stays as data: a theme of yours from before may rest on one, and the tests hold the two to the same look.

Where the build differs from the design:
- **Rare settings.** About 30 window settings and 11 for surfaces are found by search or in code only (`Tier::rare`), such as `edge.side`, `marks.size` and `cables.sag`. Today's themes use them. The counts in the table of depths are without these.
- **Shape has a sixth word, `pressed`** (a bevel turned inwards), which Terminal is made of.
- **Who follows whom,** where today's look needed it: `tab.on` follows `field`; `rack` and `chain` follow `panel`; `scene` follows `button`; `cap` and `insert` (*Mixer inserts*, `mixer/strip/insert`, mixer.md) follow `button`; `header.on` is a colour of its own. There is no `tab`, since tabs that aren't open are plain words.
- **A theme without a `when` for the other mode** has its greys turned over, as before, but a lit edge now stays lit. The old way turned highlights black. Piano keys stay white and black. The accent and the play, record and warning colours are moved towards white or black where they'd be under 3:1 on the panel they're on, also an accent you picked yourself (the swatch shows your pick). A part that names the accent for itself isn't moved yet, such as Signal's playhead, curves and meters (14-look.md). A theme with its own `when` for that mode is taken at its word.
- **A theme from another that has both modes,** and says nothing of its own for one, has only its own greys turned over there.
- **`let` stands outside the `{ }`:** a name is the same everywhere. A second `let` with the same name replaces the first.
- **Limits, since a file can come from anyone:** 60 brackets or names inside each other, and 1,000 characters for one mixed colour. Past those it's a problem on that line, like any other.
- **`light` and `dark`** are values for text and waveforms: near-white or near-black ink on whatever is under them.

**Things are a tree.** A part follows its kind until it's told otherwise, which is what keeps 100-odd parts from being 100 pages.

| Kind | Parts under it (today's element, where the name changes) |
| --- | --- |
| `panel` | the panels: `transport`, `browser`, `tracks` (the arrangement), `notes`, `audio`, `session`, `beat`, `mixer`, `devices`, `guide`, `settings`, `status`; `float`, `popout` |
| `card` | `header` and `header.on` (track headers), `strip`, `device`, `rack`, `chain`, `section` (Settings), `properties`, `scene` |
| `button` | `button.on`, `menu`, `tab`, `tab.on`, `source`, `icon` buttons |
| `field` | `ruler`, `lanes`, `velocity`, `cell.empty`, `slider`, `fader`, `switch` |
| `screen` | `position`, `device.screen` |
| `knob` | `cap` (fader caps) |
| Not surfaces | `clip` (and under it `take`, `cell`, `sound`), `note` (`note.ghost`, `note.written`), `keys`, `mark`, `meter` (`strip.meter`, `header.meter`, and since the device kit `device.meter`), `playhead` (`cell.progress`), `grid`, `selection` (`range`, `adjusted`), `curve` (automation and lanes), `marker`, `timeline.section`, `tempo`, `ring` (knob rings, modulation), `scrollbar`, `drop`, `icon`, `list`, `cable` |

- `notes`, `audio`, `session` and `guide` are panels of their own since 6.1; before, they borrowed the arrangement's zone or the browser's.
- The rest of `Elements.cpp` moves over one for one: step 5.4 ends with a table of old name → new key, tested to have no gap.
- Today's 64 colour roles become keys of the thing they colour (`clip.name`, `grid.color`, `note.key.black`), or are dropped where `auto` does their job.
- Pixel sizes that no theme changes today (window sizes, tool step widths) aren't look: they go to a plain constants table and leave theme files.

### Containers: one rule for corners, padding, headers and shadows
Every box that holds something follows one rule (built in 5.1: `containerInset`, `nest` and `roomRound` in `theme/Material.{h,cpp}`, `wordInset` and `runToEdge` in `src/ui/Container.{h,cpp}`; functions any component's paint and layout ask, not a base class, so nothing had to change what it inherits): panels, floats, pop-outs, cards, strips, device cards, properties, section cards, dialogs, tab strips. Views place children in the rectangle it gives them; they never paint a background, round a corner, inset by a constant or draw a shadow.

*R* is a container's radius, *d* a child's distance from its edge, *P* is 8 px × spacing (0.75, 1, 1.3). All DRAFT numbers.

1. **Corners share a centre.** A box in a container's corner has radius `R − d` at that corner, square when that is 0 or less. A control there (button, tab, field) may be rounder, never squarer. `nest(r)` is this rule in the code: 0 stays 0; docked panels (gap 0) pass `r` through; else at least 3. So one number, `corners`, rounds the window, and no theme has to list radii that agree.
2. **Inset** = the largest of `P`, `0.29 × min(R, 40) + outline`, what corner marks need, and `padding`. At 0.29 R a square box's corner just clears the curve.
3. **Two lines, not many.** Boxes start at the inset. Words start at the inset plus a card's own inset. A panel's title, a card's title and a status line all sit on the word line; tabs, buttons and cards on the box line. Right edges mirror this.
4. **The header** is the container's: height = inset + control height. A tab is a button (`tab`, `tab.on`) on the box line; there is no strip running into the corner's curve. One panel alone has a title, not a tab. A card's own header (*Properties*, *Adjustments*) is a tint across the card inside its outline, with a line where it ends: it has no outline, corners or marks of its own (`paintHeader`).
5. **What runs to the edge is cut by the shape.** Lanes, rulers, pictures, lists and scrolled content call `runToEdge (child)` once; they're cut to the inner shape of the box round them (its radius less the distance in), and only the R × R corner squares pay for it, so a plain scroll stays cheap. Scrolled content keeps the inset as its end margin.
6. **Shadows have room, or are smaller.** A shadow or glow reaches at most as far as the space before something could cut it: between panels 2 × the gap; inside a container its inset. The mask fades to nothing by there. The container draws its children's shadows itself, cut to its own round shape, never to its rectangle; the window draws the panels', over its whole area, so nothing cuts those at all.
7. **Nothing behind a corner but what's behind.** No component that sits in a container is opaque or fills its bounds. Outside the curve you see the holder's surface, then the background.
8. **Whole pixels.** Edges land on physical pixels, at 100, 125, 150 and 200 %.
9. **Docked panels** (gap 0) are square and share one line. At any gap above 0 they round.
10. **Text is readable by default:** `text: auto` is the theme's text colour where it reads at 4.5:1 on that fill as it is really seen (through glass, on its background), else near-black or white. It covers selected, on and pressed states, so ask 4 and Porcelain's dark-on-dark can't return one state at a time.

A check that can't be fooled by looking: *Tests*, "corners".

### Cost: what effects may cost, and keeping up
**Limits,** on Stephen's PC, optimised build, 150 %, the demo song, measured as session 1 did (14-look.md, the baseline). A shipped theme that misses one isn't done. Measured since 5.5: 14-look.md lists them.

| | Limit | Worst before 5.2 |
| --- | --- | --- |
| Playing, a frame on average | 4 ms | Signal 17.6, Terminal 14.7, Lava 7.6, Porcelain 4.1 |
| Whole window once | 12 ms | Terminal 23.2, Signal 20.4, Lava 12.2 |
| 1,000 notes on screen | 14 ms, and at most 1.5 × Graphite | Signal **144.8**, Terminal 25.1 |
| Idle, nothing moving | 5 % of a core | Terminal 33, Calm and Signal 12, Graphite, Orbit 8 |
| Idle, moving background | **15 % of a core** | Lava **109** |

**What each effect may cost,** on top of the same theme without it (whole window):

| Effect | At most | How it stays there |
| --- | --- | --- |
| Shadows, lit edges, inner shading | 1 ms, nothing when still | One small picture for each radius, shadow and glow, stretched in nine parts and drawn without a mask or a clip, so resizing makes no new ones |
| Glass | 1.5 ms, only when the background or a panel moves | Blurred once for the window at low resolution; panels show a slice. **Only panels, floats and pop-outs are glass**; what's in them is a tint |
| Moving background | 12 % of a core | The field is small (about 160 px wide) and stretched. It's looked at 15 times a second and drawn when some part of it is over 2 levels of 255 from what's on screen: about 6 times a second in Lava, since a whole window costs the same however little changed. Panels' contents, and all of their surface that lies over the glass, are kept as pictures and laid over it, not drawn again |
| Glow | 1 ms | Buttons, screens, playhead, curves: the mask again. **Things that come in hundreds (notes, clips, steps, rows) share one picture,** stretched to each. (They were also to drop their glow above 300 on screen; sharing made that unneeded, and glow that comes and goes as you scroll would be seen) |
| Scanlines | 0.3 ms | One overlay |
| Pixels, dither | 1 ms | On pictures (screens, knobs, meters) only, never a whole panel |
| Bloom, screen tint | 2 ms | Only on what changed. In the register as `effects.*` |

**The change that makes it possible** is number 2 in 14-look.md's list, the largest gain there: **each panel's content is a picture of its own** where something moves behind it or an effect covers it, redrawn only where it changes. A frame is then: the background's step, a slice of blur per panel, and the pictures. What moves in a panel (playhead, meters, recording) repaints its strip of the picture. About 15 MB a layer at 2560 × 1440. A panel out of sight holds none.

**Keeping up.** A computer that can't draws less, in steps, and says so:

| Step | What goes |
| --- | --- |
| Full | nothing |
| Still | the background stands still |
| Plain glass | glass is a tint, without blur |
| Flat | no shadows, glow, scanlines, pixels or bloom |

- **Down one step** when, for 3 s, frames average over 10 ms all the while (ten or more of them: one window opening isn't slowness), or drawing takes more than 25 % of a core with nothing playing. The first 3 s of a theme don't count, while its pictures are made. **At once to Still** when the sound drops out while playing, or the audio load passes 80 %. On battery saver, or with the system's *transparency off*, start at the step that honours it. With the system's *reduce motion*, backgrounds always stand still, *Full* chosen or not, and nothing is said.
- **Up one step** after 60 s under half those limits. A step that had to be left twice isn't tried again until the app restarts or another theme is picked, so it can't flicker between two.
- **A step that would change nothing** in this theme is passed over, and nothing is said.
- "Drawing" is the time the windows' frames take on the message thread; what the graphics driver does after that isn't seen.
- **It says so:** the status bar shows *Fewer effects*; a click says which, why, and offers *Full anyway* (kept until quit) and the setting. The setting is Settings ▸ Appearance ▸ Effects: *Keep up by itself* (default), or always one of the four.
- **Your theme isn't changed** by any of this, and the Look panel's sliders keep their values.
- **As built (5.5):** `KeepingUp.{h,cpp}` in `src/ui/theme/` has the rules (`KeepingUp`, told made-up times in `tests/KeepingUpTest.cpp`) and what each step leaves out of a resolved theme (`leaveOut`), so every view draws a step as it draws any theme. `ThemeManager` asks twice a second. Checks and screenshots draw in full.
- **If the app dies soon after a theme was picked** (a marker file is written before the change and removed after 20 s of drawing), it opens next time in Graphite with a line saying so and a button in the status bar, *Try Lava again*. A theme can crash the app once, never every time. This doesn't explain Lava's crash on the Mac, which wasn't looked into; that drawing code goes.

**The word at the foot** (Light, Medium, Heavy) comes from the register's costs before anything has been drawn, then from the measured frame: under 40 % of the limit, under 100 %, over.

### Packs
A **pack** is a zip, `.lookpack` (DRAFT name; `.zip` opens too): one or more `.look` files, `fonts/` (`.ttf`, `.otf`), `marks/` (`.svg`), `pack.txt` (name, by, version, licence, about: a line about it) and any licence files. No pictures, no code. A `.look` by itself is read as a pack of one. `src/ui/theme/Pack` reads and writes them; `ThemeManager` offers and installs.

- **Three ways in:** *Install a theme…* in *Themes* (action `look.install`), or dropping a pack or a `.look` on the main window where no panel takes the file. *Open the folder* made room for it and is an action (`look.folder`).
- **The sheet** takes the place of the pictures in *Themes*, so the app stays usable beside it. It shows who by, version, licence; a card for each theme with its picture, cost, whether text reads everywhere, and each line that won't work here (five, then how many more); its fonts by name, and what was left out. *Install* (or *Replace*), *Try it* and *Cancel* stand in the foot; a click on a card tries that theme.
- **While it's on offer** the pack is unpacked in `themes/trying/`, where its themes can be worn like any other. *Cancel*, or closing the app, brings back what you wore and deletes it, with whatever you changed while trying. A theme being tried can't be saved as one of yours. If the app crashes meanwhile, the next start tidies up and wears what you had.
- ***Install*** moves it to `themes/packs/<pack>/`.
- **Its names are its own:** a theme in a pack rests on another in that pack or on one of the app's, never on one of yours with the same name; one whose name is taken is *Deep (2)* from then on. A font this computer already has stays the computer's.
- **A newer version** (the same pack name) says which one you have; the button is *Replace*, which is the asking. The old one goes to the bin. Your changes stay, and lines of yours that no longer fit are listed.
- **A pack's theme is read-only:** *Save as…* makes one of yours that rests on it. *Delete* takes the whole pack, after naming what goes with it.
- **Share…** (on any theme but the app's, with your changes in it; action `look.share`) writes one. Themes of others it rests on go along as files of their own, so nothing is lost in folding them together; it says so, and to check their licence. It takes the fonts and marks it uses, and warns when a font's file says it may not be passed on, is only on this computer, or is a kind a pack can't hold. No dates and nothing about you or this computer go in; *By* is what you type.

| When | What happens |
| --- | --- |
| Some lines don't work (a typo, or a newer app's setting) | Installs. They're listed by theme and line, and skipped |
| A theme's parent isn't there | It uses Graphite as its parent, and says so |
| A font or a mark can't be read | It's left out and named; the main font, or no mark, stands in |
| Not a zip, no `.look` in it, or a file cut short | Nothing is installed, and it says which of these |
| Anything else in it | Not unpacked, and named: *3 files that aren't part of a theme were left out* |
| Any path that climbs out of the folder or names a drive, over 50 MB unpacked, over 500 files, over 24 themes, a `.look` over 256 KB | Refused, before anything is written |
| It says it's smaller than it is | Only as much as it says is ever unpacked |

A theme from a stranger is read by our parser and nothing else. SVG marks give their shapes only: links, scripts, style sheets and pictures in them are ignored, and one with over 1,000 tags is refused. A mark's path stays inside the themes folder, for every theme. Fonts are the one part another program reads (the system's font code), so the sheet names them.

### Files that exist already
- **Old themes open unchanged.** `.json` themes (formats 1 and 2) are read by today's resolver, then written out as lines: each material property, part key, zone and variant becomes its key above. Saving writes a `.look` beside the `.json`, which stays.
- `adjust` is worked into the values, as *Save as* bakes a look today. `radius`, `shadow`, `space`, `text` become `corners`, `depth`, `spacing`, `text.size` where nothing is lost.
- Stock looks (Flat, Soft, Hardware…) are baked in the same way.
- What has no home (`flip`'s derived mode aside, which stays) is listed as a problem, not dropped silently.
- A workspace, song or setting that names a theme still finds it by name.
- **Colours you saved** (`colours.json`) stay as they are, in the colour picker.

### What is kept
| From | Kept |
| --- | --- |
| theme.md | Themes as files, live reload, `extends` (now `from`), a bad value never breaking the rest, bundled fonts, UI scale as an app setting, vector only and crisp at any scaling |
| theme-engine.md | Materials' look (fill, outline, edge, shadow, inner, glow, sheen, grain, marks), one light direction, freeform backgrounds, your edits beating the theme, parts and tiers, both modes on every theme (derived where a theme has one), the colour picker and library, plain menus, lines that keep contrast, icons a theme can redraw, the readability check |
| theme-adoption.md | `ThemeText` as the only way to draw text, one background across windows, the audit of every preset and screen |
| Not built, still wanted | Hide any element, tie a look to a live signal, visualisers as elements (14.5). The format has room: `thing.show: no`, and a signal's name where a number goes |

### What is thrown away
- The Settings, Style and Code tabs; the 89-row page; hints under most rows.
- JSON as what people write. `adjust` as a second set of numbers over the first.
- *Look* chips (the seven stock looks). A theme is that; *Shape* does it for one thing.
- Global border and decal pickers, edge width, inner shading and glow multipliers, *Panel colours* (three ways), *Round everything*, Detail and its four followers: each is a line on *Everything*, or gone.
- The *On* chips aiming each effect at kinds of things: set the effect on the thing.
- The track-colour range editor (five sliders): `spread()` in code, sets of colours in the picker.
- `Panel::insetsFor`, `concentricRadius`, `cornerPadding`, `clipToShape` and `paintOutsideLayers` as things views call.

## Connections
| Shared system | Answer |
| --- | --- |
| Named actions | Built: `view.look`, `look.undo`, `look.drop`, `look.saveAs`, `look.next`, `look.previous`, `look.pick`, `look.code`, `look.install`, `look.share`, `look.folder`. `look.use:<name>` for each theme, so a theme can sit on a key, waits: the action list is fixed when the app starts, and themes aren't. *Style…* stays one item in the right-click menu |
| App settings | `graphics.theme`, `graphics.effects` (Auto, Full, Still, Plain glass, Flat). The mode is the theme's line, except *System*, which reads the OS |
| Styles | This is that system. A new visual adds a part or a register row in the same commit; the reviewer checks |
| Held keys | Ctrl on a slider is fine, as everywhere |
| Undo | Its own list, while the Look panel has the focus. Never in the song's |
| Saving | Outside songs: `%APPDATA%\WorldsWorstDAW\themes\` and `changes\` (the Mac's own place on macOS). Songs and workspaces never hold a look. Files written with `writeWhole` |
| Focus and selection | *Pick a part* takes the next click only, and Escape ends it. It never selects or plays what's clicked |
| Parameters, automation, modulation | Not parameters. 14.5 may let a signal drive one |
| Properties portal | Look isn't a portal: it's about the app, not the selection. Its rows are drawn by `PortalRows` where they match |
| Parts inside a panel | *Code* is an inner part of Look (`InnerDock`): it docks right, below, or folds, and is remembered |
| In-app guide | *Look*: written in step 6.1; the reference page comes from the register |
| Mac | Everything here on both. Glass, masks and pictures are ours, not the system's; only *reduce motion*, *transparency off*, battery saver and system dark mode are asked in `src/platform/` |
| Routing, song timeline, clips, notes, racks, recording and the rest | Doesn't touch them |

Drawing never waits on or locks the audio thread. The audio load it steps down for is a number the engine already publishes.

## Not covered
- A real scripting language, custom painters, shaders (M20 and the parking lot).
- Hiding parts, live signals, placed visualisers (14.5).
- Pictures in themes. Asked of Stephen below; the format could take `picture("file.png")` as a background only.
- A place to browse other people's themes. Files are enough for two users.
- Browsing and downloading Google Fonts from inside the app: wanted, a later step (decisions.md 2026-12-27).
- Why Lava crashed on the Mac.

## Tests
**Automated**
- *Parser and resolver:* every statement, value and function; every message above; the winning order, one case for each pair of neighbours; a loop is caught; a control's write keeps comments, order and blocks; write then read gives the same file.
- *Register:* each key has a plain name, a range and a cost; every part's drawing reads its keys (a part set to a loud colour changes pixels); search finds each key by its plain name; the reference file matches.
- *Old files:* every shipped theme and a folder of old ones resolve to the same values before and after conversion, within a rounding.
- *Corners* (session 5, and the reason ask 4 can't come back). For each theme, mode, gap (0, 6, 14), `corners` (0, 5, 16, 28) and scaling (100, 125, 150, 200 %), draw each container kind and each panel:
  1. **behind:** drawn again with its content filled magenta, no pixel outside the inner shape changes;
  2. **no cuts:** outside the shape, no straight run of 12 px or more where neighbours differ by over 2 levels, unless the background itself has one there;
  3. **concentric:** a corner child's radius is `R − d` to within half a pixel;
  4. **lines:** first words and first boxes are on their lines, to the pixel.

  *What 5.1's test draws:* two panels side by side, a card with something flush in it and a row of buttons, in every theme and mode at all four scalings, and in Porcelain and Lava (the largest shadows) at every gap and corner size at 150 %; the curves' numbers in every combination. The words' line is held to 2.5 px, since a letter starts a little inside its own space, and a cut is a jump of over 3 levels, one of them the rounding of stacked shadows. A card's header strip is drawn too: it may not touch the card's outline or show a side of its own. Floats, pop-outs, strips and device cards use the same functions but aren't drawn by the test yet; they were looked at in the pictures.
- *Source rules:* no `fillAll`, no fill of a component's whole bounds, no `reduceClipRegion` with a rounded path and no shadow call outside `Container` and the painter.
- *Packs:* each row of the table above, with a zip that climbs out of its folder and one that unpacks to a gigabyte.
- *Keeping up:* fed made-up frame times, it steps down and up at the times above and doesn't flicker.
- *Going round every theme* with a song playing, on both systems in CI (`--check-themes`, exists).
- *Cost:* the audit measures the limits table and fails over a limit by 20 % on this PC. CI only checks the counts (masks made, pictures redrawn), as its machines are slow in their own way.

**Playtest (Stephen):** make Lava calmer in under a minute without help. Click a mixer strip and change only strips. Type a wrong colour and see if the message helps. Install a pack. Leave Lava open for an hour on the MacBook, on battery.

## Steps
Each is a commit that leaves the app working.

**Session 5** (engine first; the old page keeps working through the old files' reader)
- [x] 5.1 **Container and shadows** (built 2026-12-26)**:** the rule everywhere, `Panel::insetsFor` and its friends gone, the corner tests (`tests/ContainerTest.cpp`) and source rules.
- [x] 5.2 **Panels as pictures; masks in nine parts; the small background field; glass only on panels** (built 2026-12-26)**.** A panel keeps a picture only where it gains: glass, a moving background, or an effect on the whole panel. Before and after: 14-look.md "Health check".
- [x] 5.3 **Repeated things** (built 2026-12-26)**:** shared glow (Signal's 145 ms is 10; the 300 limit wasn't needed). Terminal's 33 % idle was its bloom, which drew the whole panel again for each frame; it now works only on what changed, 4.7 %.
- [x] 5.4 **The language** (built 2026-12-26)**:** parser, register, resolver, old files read, the eight shipped themes rewritten as `.look`, looking the same (`tests/LookTest.cpp`, both modes, every panel). The app switches to them in 6.1; see "The register", "As built".
- [x] 5.5 **Keeping up,** with the crash marker (built 2026-12-26). Lava idles at 5 to 7 % of a core, so it keeps moving.

**Session 6**
- [x] 6.1 **The Look panel** (built 2026-12-27)**:** the app opens `.look` themes (`ThemeManager`), *Notes*, *Audio*, *Session* and *Guide* take their own zones (AppSession.h, Main.cpp), and components ask for the surfaces that are now their own (headers, ruler, the open tab: `material (role, "arrangement/header")`); Themes and Adjust, themes' own controls, the foot, changes kept across restarts. Stephen's five notes on it, 2026-12-29: rows that unfold, fonts, drawn as the page is, the button in Settings, roomier card headers.
- [x] 6.2 **Everything** (built 2026-12-29)**:** search, *Pick a part*, the inspector, and *Style…* back in right-click menus.
- [x] 6.3 **Code** (built 2026-12-29)**:** live editor, problems, completion, the reference.
- [x] 6.4 **Packs** (built 2026-12-29)**:** `tests/PackTest.cpp`; pictures in group `packs`.
- [x] 6.5 **Themes retuned** (built 2026-12-29, "The shipped themes")**,** Porcelain with colour (decided 2026-12-23). The retune adds no drawing cost, but Lava and Terminal still miss 4 ms while playing (5.4 and 5.5), and Lava and Orbit in Notes (6.0 and 4.1): 14-look.md, "After 6.5". `docs/systems/README.md`'s Styles row points here and the three old specs are marked as history. So does CLAUDE.md's "Every new visual is a style".
