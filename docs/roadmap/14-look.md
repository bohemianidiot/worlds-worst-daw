# M14 — The look

**Status:** in progress (14.2 and parts of 14.3, 14.4 and 14.6 built 2026-12-23) · **Needs:** [M11](11-every-piece.md) (every device kind exists to design for), [M12](12-tracking.md) (headers carry groups, colours and meters), [M13](13-modulation.md) (knobs carry modulation) · **Feeds:** every device built after it uses the kit · **Checkpoint 5** after this milestone.

**Goal, in plain words:** one visual pass instead of four. Device panels, the device UI kit, an icon system, the track and lane headers and the Graphics revisit (the theme engine was built fast, ahead of most of the app) happen together, once the app has most of its parts, so they share one visual language and nothing gets redesigned twice. Was old Milestone 10 plus the Graphics revisit.

**Pillars:** 1, 3, 9.

## Steps
- [ ] 14.0 ★ **Design session before speccing** (Stephen, 2026-12-09): how each device's visualiser looks, which parameters it shows, how stock devices connect through macros, an icon system; panels shouldn't be a flood of dials and labels. Start from [prototypes/device-looks/](../../prototypes/device-looks/index.html) (2026-12-23, DRAFT; double-click it): the direction Stephen chose that day, drawn for the Synth, Saturator, EQ, Compressor, Delay and a rack. **Chosen:** one picture per device, with a few numbers under it; one main dial instead where a device has a single control you always reach for; which one follows what well-loved plugins do (table with the research on the page, DRAFT). The Synth shows its main settings beside the picture, which follows the part you touch, and **pops out into a window with every control**. No colour per kind of device. Dropped: a row of small pictures, and designing for a taller panel (it still resizes). The older `prototypes/device-panel/` has the folding tiles and the meters between devices.
- [ ] 14.1 **Device panel redesign and device UI kit** (was 10.1): curves, meters, waveforms, plain names, icons, modulation rings; cards and panels paint through one surface-painting call by role (card, raised, inset, knob, screen) on theme materials; the theme's cable tokens get drawn.
- [x] 14.2 *(built 2026-12-23, to playtest: faces for every effect but Pitch, and for the Synth and Wavetable; the EQ's analyser; dragging on faces)* **Faces for every stock device** (was 10.2): EQ analyser, compressor defaults that don't pump, and faces for M11's stand-ins. Already built early: the EQ curve with draggable bands, the compressor's transfer curve and gain-reduction bar, the limiter's gain-reduction history (devices.md "Faces").
- [ ] 14.3 *(built 2026-12-23 but for icons beyond the track, mixer and beat buttons)* **Icons and headers:** an icon system for the whole app; track and lane headers redesigned (crowded R M S I A, the lane's parameter drop-down plus "+", Main's row).
- [ ] 14.4 **Graphics revisit** (★ Stephen, 2026-12-09): audit how the theme engine works, rethink its options, go through each preset's details; rounded corners as layout rather than clipping; tabs, menus, selection contrast, fonts; profile what feels slow in real use. Inputs: Backlog below, theme-adoption.md section 7 "What's left". Steps get split when it's planned.
- [ ] 14.5 **Everything on screen is open:** hide or reduce any element, pick an element to style by clicking it, bind visual properties to live signals (level, MIDI, macro, beat), place visualisers as elements (theme-engine.md "Where this goes").
- [ ] 14.6 *(begun 2026-12-23: curves, drop places, floating panels and loop repeats are in the Style tab)* **Style drift cleared:** every visual listed under "Style drift" below becomes a named style in the Style tab.

## Backlog
- *Designed 2026-12-17 ([properties-portal.md](../systems/properties-portal.md)); built in M9 as 9.12–9.15; left for M14: panel scale, tab and row icons.* **The properties portal** (Stephen, 2026-12-17; extends the operations panel as a properties panel): every window gets one side panel: a top zone of that window's settings and toggles, a responsive zone for the tool in hand or the selection (pen shape, step width, split modes), then its fold-out sections. The tool row's right-hand buttons (Groove, Other clips, the clip's name) move into it, so the tool row, the portal and the lane stack are each draggable, dockable sub-panels with headers; the panel's ... menu keeps container things (pop out, collapse, maximise, scale). Design first. See [handoffs/m9-playtest-2-feedback.md](../handoffs/m9-playtest-2-feedback.md) item 15. *Change of mind, L.*
- **Style drift:** the Notes ruler's playhead flag has no style of its own (colour from the playhead role, size from space tokens). *S.*
- *Fixed 2026-12-23: tabs are drawn in their own panel's colours.* **Console 70: the open panel tab's name is unreadable** (the *Notes* tab in a dark panel's header: dark text on dark; seen in 9.13's screenshots). Titles and tool icons had the same fault, fixed in 9.13 with `buttonInk`. *Bug, S.*
- **Style drift (the Properties panel, 9.12a, 9.16 and 9.17):** drawn from roles with no element of their own: a title's eye, reset and ••• marks, a dragged adjustment's landing line, the panel header's Properties button, the ring round the row that has the keys. Give them elements (and space/size tokens) in the visual pass. *S.*
- **Notes panel visual assets** (Stephen, 2026-12-17, playtest 3): *(built 2026-12-23: a line where each note begins, Style tab, Note, Start line)* **note edges**: two pieces of a split note look like one note because the divider is too faint on the greyish note colour; notes need an edge stroke or a start marker (learn from other DAWs' graphics); the **muddy note colour** (see colour parenting); a better **blade icon** for Split (first one drawn in 9.11 f rework, DRAFT); the **fold chevron as a theme setting** (below). *Taste, M.*
- *(The bug is fixed 2026-12-23: a picked colour now wins in every theme, tracks.md "Colour"; the accent and "generate from range" questions remain.)* **Colour parenting is unclear and track colours do nothing** (Stephen, 2026-12-17): Graphite shows a muddy brown for tracks, clips and notes whatever he picks; the accent doesn't reach them; "generate from range" and the extra gradient picker aren't understood. Find what overwrites the track colour (a bug), then give one visible inheritance (where each colour comes from). *Bug + design, L.* Also: update all icons and make the icon set customisable.
Devices and panels:
- **More of a picture for every instrument and effect** (Stephen, 2026-12-23): he wants devices to be more visual than knobs and a small screen in the end; today's faces are fine for now. The device page he expects is Live's: a chain of cards in the Devices panel. *Spec gap, L.* → 14.1–14.2, with 14.0's design session.
- **Stock devices feel bare** (mixer.md, 2026-12-02): EQ curve and analyser, GR meter and transfer curve, limiter meters, plain names, compressor defaults, named presets. *Spec gap, L.* → 14.1–14.2.
- **Device panel redesign**: direction in decisions.md (faces, tiles, signal flow); try `prototypes/device-panel/index.html`. *Change of mind, L.* → 14.1.
- **Devices and Mixer turned on their side** when their panel is tall and thin: devices stacked, strips as rows. Devices first. *Spec gap, M.*
- **A collapsed Devices panel as a strip of icons** for its chain. Nice-to-have. *Spec gap, S.*
- **A learn mode shows it's on and what it acts on** (2026-12-14): while a card's + or Automate a control waits, the device gets a 5–10% fill of the highlight colour and a brighter, saturated outline, both a named style. *Spec gap, S.*

- *Designed as the properties portal (9.12–9.15).* **The operations panel as a properties panel** (Stephen, 2026-12-17): its hierarchy is confusing today (section headers, the Groove picker and the sliders all look alike). He pictures Illustrator's Properties panel: open by default, each section with an icon, folding, showing what fits what you're looking at; and a right-hand panel like it that any view can open for its own tools and settings. Design it once as a shared side panel, here with the visual pass. *Change of mind, M–L.* → 14.3 or a step of its own.

- **Panel scale** (Stephen, 2026-12-17, playtest 2 item 15: "scale of the container" in the panel's ... menu): a per-panel zoom of its contents. *Spec gap, M.*
- *Built 2026-12-23: Settings ▸ Appearance ▸ Icons.* **Chevron style as a graphic setting** (Stephen, 2026-12-17): the fold chevron reads too fat; he'd prefer a solid triangle. Make the fold mark (chevron or solid triangle, weight) a customisable graphic setting of the theme, not a constant of `paintChevron`. *Taste, S.*

Headers, lanes and colours:
- *Redesigned 2026-12-23, to look at: icons, recording controls apart from mute and solo, automation beside the name, a drop-down mark on a lane's parameter.* **Track and lane header design** (automation playtest #12): R M S I A crowded, A unclear; the lane's parameter button doesn't read as a drop-down; a drop-down plus "+" confuses (he likes both switching a lane and many open); letters as icons aren't acceptable. *Change of mind, M.* → 14.3.
- *Built 2026-12-23: pinned to the bottom, with a meter; View menu to let it scroll.* **Main's row in the arrangement** feels odd and short; maybe a colour, or pinned to the bottom as the Main strip sits at the mixer's edge (#5). *Spec gap, M.* → 14.3.
- *Built 2026-12-23: Style tab, Track, *Automation lines*.* **Lanes take their track's colour** (2026-12-14; overrules the neutral lane tint as default, which he still likes): with a setting to use the highlight colour for monochrome looks. *Taste, S.*
- *Begun 2026-12-23 (theme-engine.md "Icons"): track, mixer and beat buttons; a theme can redraw them.* **An icon system**, so not everything is spelled out in words. *Spec gap, M.* → 14.3.
- *There already: Style tab, Section, *Corners* 0.* **Square section corners** as an option. *Taste, S.*
- *Built 2026-12-23, to look at: Style tab, Track, *Mark*: a bar, a dot or a wash.* **Something more intentional than the track colour side bar**, which clashes with rounded corners in Lava and Porcelain. *Taste, M.*
- *Fixed 2026-12-23: their names have a line under each and read in the muted text colour.* **The Sections, Markers and Tempo rows read as an empty box with stray lines** in most presets; Graphite's row lines are better. *Taste, S–M.*
- *Built: *Colour* in the right-click menu of clips, sections, markers, scenes and cells; tracks.md for tracks.* **Quick right-click recolour** for tracks, sections and anything else with a colour. *Spec gap, S.*
- **Tempo and metre icons.** *Taste, S.*

Theme engine and graphics:
- **Rethink rounded corners, not patch them:** a rounded container lays its content out inside what its radius leaves free; clips still run past a panel's edge near corners, and the track list's cut doesn't follow the container's edge. On Lava, headers and tabs don't line up with corners and the main workspace shows a dark square at its corners. *Change of mind, M.*
- **Tabs:** the tab strip starts where the panel's corner curve ends; how tabs look (shape, weight, the selected one); Console 70 and Terminal show dark-on-dark selected tab text; a panel with one tab drops the tab look (keep it). *S each.*
- **Menus: contrast, not solid.** 9.0 made menus opaque on every look; a look should be able to have see-through menus where they stay readable (a Style setting, default solid). A `menu` material with a readability check if a theme ever needs its own menu look. *Spec gap, S.*
- *Fixed 2026-12-23: the outline moves towards white or black until it reads 3:1, tested on every preset.* **Selection must stand out** (Lava's purple selection vanishes on its background): strong contrast, checked by the readability guard. *Bug, S.*
- **Better fonts**, defaults and custom choices; **a pixel font for pixel looks** (Press Start 2P is available; does the Pixel look use it for headings? Stephen's call). *M, S.*
- *Toned down 2026-12-23, to look at.* **Lava's arrangement gradient is too wild**: subtler gradients in nearby hues. *S.* **Lava's frame cost** is over budget (9–10.6 ms against 8); a smaller background field fixes it but changes the look. *Stephen's call, S.*
- *Toned down 2026-12-23 in Lava, Orbit and Signal, to look at.* **The outer glow is too much** in Lava and Sunrise Glass (Stephen, 2026-12-17, "a little out of control"), and probably in other presets: tone the outer glow down across every preset that uses it, checked preset by preset on screen, not only the two named. *Taste, S.*
- **Glass on floats falls back on both glass looks** (2.7–3.2 ms against a 2 ms share): allow 4 ms, refresh only on layout change or stop, or cache panel surfaces. *Stephen's call, M.*
- **The toolbar's drag handle** looks off: too big, odd against rounded corners, crowded. *S.*
- **Repeat lines on looped clips** get cluttered; and is a right-click the best way to loop a clip (Live's Loop button, FL's always-looping patterns, Logic's loop handle)? *Spec gap, S.* clips.md.
- **The grid's Auto/grid button** isn't loved; a design pass per window decides its tools and buttons. *M.*
- **More decals**, edge marks, labels, a decal library. *Spec gap, M.*
- *Built 2026-12-23, DRAFT, to look at.* **A Calm preset**: Atkinson Hyperlegible, high contrast, Detail Bare, no motion. *Taste, S.*
- **Shipped workspace presets are a first draft**; revisit which ship once real use shows which get used. *S.*
- **Teaching Ctrl-to-dock:** maybe a *Dock back* icon in a float's header. *S.* **The float shadow as a slider** on the Appearance page. *S.* **The pop-out's 4 px border** still to be judged.
- **Settings is slow to open on the Mac** (vault R-019): profile a real slow case rather than patching blind. *S.*
- **Pick an element to style by clicking it** (vault R-011): styling shouldn't depend on someone having built a slider for it. → 14.5.
- **Everything on screen is open** (fourth theme playtest): hide any element, bind any visual property to a live signal, place visualisers as elements. Hiding: M; signal bindings: L; visualisers: M. → 14.5.

### Style drift (visuals not yet in the Style tab; CLAUDE.md "Every new visual is a style") → 14.6
- **Notes panel proportions (9.6, 9.5):** the selection box's stretch tabs are 3 × `edgeGrab` with a corner of one line width (NoteSelection.cpp); the pen readout is `rulerStep` × 3 wide where a point's readout is × 2.
- **Notes panel lanes (8.3):** a beat clip's lane names and dividers use `text.muted` and `divider` directly.
- **Notes panel keyboard (8.3):** the Sampler's root-key strip (`notes.root`, `space.xs` wide) isn't a Style element.
- **The EQ picture** (2026-12-23): the analyser's shade (30% of the ink), fall, 3 dB/octave tilt and −80 to 0 dB range, and the response's fill (18% of the ink), ±18 dB range, curve width (two thirds of a knob arc) and handle size (`space.m`) are constants in DeviceFace.cpp and Spectrum.h. A dot mark on a track is three times the mark's width.
- **Pop-out window border** (4 px): not a style.
- **The Notes tool icons'** stroke (1.5 lines) in NotesView.
- **Beat view (9.0b):** a row's note name in `text.muted`, the drag line in `accent`: roles, not elements.
- **Automation mode dot (9.2):** `state.record` and `knobArc` directly.
- **Notes panel (8.1):** black-key width (60%), when C labels show (rows ≥ 8 px), smallest row (4 px) and note (2 px), velocity stalk width: constants in NotesView.cpp.

## Open questions
- **14.0, left to work out in the spec:** how Keys and the MIDI effects look; which devices besides the Synth and Wavetable pop out; whether every device uses the theme's one accent (drawn so in `prototypes/device-looks/`, DRAFT; Stephen, 2026-12-23: not sure yet).
- **Porcelain takes on colour** (decided by Stephen, 2026-12-23): modulation shows in colour there, and the theme needn't stay monochrome. Today its track colours are greys and sources take theirs from them, so they can't be told apart. *Bug + taste, S.* → 14.1, 14.4.
- Lava's frame cost, glass on floats and the pixel font are Stephen's calls (above).
