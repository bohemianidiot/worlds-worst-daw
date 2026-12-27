#pragma once

#include "Fonts.h"
#include <array>
#include <map>
#include <memory>
#include <variant>

namespace wwd
{
/** A part of the window with a theme of its own (theme-engine.md "Zones"). `window` is the chrome around them
    (menu bar, status strip) and the theme every zone starts from. */
enum class Zone { window, transport, browser, arrangement, mixer, devices, beat, settings, notes, audio, session, guide };
constexpr std::array<Zone, 11> themedZones { Zone::transport, Zone::browser, Zone::arrangement, Zone::mixer, Zone::devices, Zone::beat,
                                             Zone::settings, Zone::notes, Zone::audio, Zone::session, Zone::guide };
/** The zone whose settings a newer one took before it had its own (old theme files name only those). */
Zone oldZone (Zone);
const char* zoneKey (Zone);     // "transport", ...; "" for the window
juce::String zoneLabel (Zone);  // "Transport", "Tracks", ...

/** How a kind of surface is painted. Components ask for a material by role, never for a colour. */
enum class MaterialRole { panel, card, raised, active, inset, knob, screen };
constexpr std::array<MaterialRole, 7> materialRoles { MaterialRole::panel, MaterialRole::card, MaterialRole::raised,
                                                      MaterialRole::active, MaterialRole::inset, MaterialRole::knob,
                                                      MaterialRole::screen };
const char* roleKey (MaterialRole);   // "panel", ...

/** A colour that may depend on what's painted under it (`backdrop`). Most are fixed. */
class ThemeColour
{
public:
    struct Expr;

    ThemeColour() = default;
    ThemeColour (juce::Colour c) : fixed (c) {}
    ThemeColour (std::shared_ptr<const Expr> e, juce::Colour approx) : fixed (approx), expr (std::move (e)) {}

    /** The colour over `backdrop` (the background colour under the thing being painted). */
    juce::Colour at (juce::Colour backdrop) const;
    /** The colour over the theme's own background base: for previews and checks. */
    juce::Colour approx() const { return fixed; }
    bool usesBackdrop() const   { return expr != nullptr; }
    bool operator== (const ThemeColour& o) const { return fixed == o.fixed && (expr == nullptr) == (o.expr == nullptr); }

private:
    juce::Colour fixed;
    std::shared_ptr<const Expr> expr;
};

/** A colour for lines drawn on a surface: a fixed colour (drawn as ink where it would vanish), or ink. */
struct LineColour
{
    enum class Kind { fixed, ink, inkLight, inkDark } kind = Kind::ink;
    juce::Colour colour;
    float alpha = 0.85f;   // ink's alpha
    bool operator== (const LineColour&) const = default;
};

struct Fill
{
    enum class Kind { none, solid, linear, radial, mesh, glass } kind = Kind::none;
    std::vector<ThemeColour> colours;   // solid: one; linear and radial: two or more, evenly spaced
    float angle = 180.0f;               // linear, degrees as in CSS (180 = downwards)
    juce::Point<float> at { 0.5f, 0.5f };   // radial centre, as fractions of the box

    struct Blob
    {
        float x = 0.5f, y = 0.5f, r = 0.5f, a = 1.0f;
        ThemeColour colour;
    };
    std::vector<Blob> mesh;
    ThemeColour base;   // mesh

    /** About what colour it is: the first colour, or the mesh's base. */
    juce::Colour main() const;
};

struct Material
{
    Fill fill;
    float opacity = 1.0f;

    struct Glass { float blur = 20.0f, reflection = 0.0f, saturate = 1.0f; ThemeColour tint; } glass;
    float reflection = 0.0f;

    struct Stroke { float width = 1.0f; ThemeColour colour; bool corners = false; float length = 8.0f; };
    std::optional<Stroke> stroke;

    /** The lit and shaded inner edges. `strength` is the Edge light setting (or a boost). */
    struct Edge { std::optional<ThemeColour> top, bottom; float width = 1.0f, soft = 0.0f, strength = 1.0f; };
    std::optional<Edge> edge;

    /** Outside (drop, soft) or inside (inset, bevel, bevelIn) the shape. `strength` includes the Shadows or
        Inner shading setting. */
    struct Depth
    {
        enum class Kind { drop, soft, inset, bevel, bevelIn } kind = Kind::drop;
        float size = 8.0f, offset = 3.0f, strength = 1.0f;
        ThemeColour colour, light, dark;
        bool operator== (const Depth&) const = default;
    };
    std::optional<Depth> shadow, inner;

    struct Glow
    {
        float size = 12.0f, strength = 0.0f, k = 1.0f;   // k: the Glow setting
        ThemeColour colour;
        bool operator== (const Glow&) const = default;
    };
    std::optional<Glow> glow;

    struct Decals { juce::String kind; juce::Path path; float size = 8.0f, width = 1.0f, inset = 0.0f; ThemeColour colour; };
    std::optional<Decals> decals;

    float grain = 0.0f;
    float padding = 0.0f;             // space kept inside before content, at least (a screen panel matching decalled ones)
    std::optional<LineColour> text;   // text and drawings inside it (a screen's, a lit button's)
    float radius = 0.0f;
    bool fullyRound = false;          // radius 999
    bool nested = false;              // radius "nest": fits inside its panel's corner (graphics.md "Containers", 1)
    bool pixel = false;               // shape: pixel
};

/** A small drawing in a unit square: lines, stroked, and solid parts, filled, in one ink. */
struct Icon
{
    Icon() = default;
    Icon (juce::Path lines) : line (std::move (lines)) {}
    juce::Path line, solid;
    float weight = 1.0f;   // the lines' thickness, against the other icons'
};

/** Things that aren't surfaces but carry style (theme-engine.md "parts"), with the Detail level already applied. */
struct Parts
{
    struct Clip
    {
        bool trackColour = true;   // false: the clip.fill / clip.midiFill roles
        float fill = 0.38f;        // alpha of the track colour
        LineColour wave;
        float radius = 3.0f, outline = 0.0f, glow = 0.0f;
        float repeat = 0.6f;       // a looped MIDI clip's notes after the first time round: their lines' strength (DRAFT)
        float start = 0.0f;        // notes: a line down where each begins, in the wave's colour
    } clip;

    struct Track
    {
        /** `wash`: how strong the colour is at the edge it washes in from (a DRAFT default). */
        struct Mark
        {
            enum class Shape { bar, dot, wash } shape = Shape::bar;
            bool show = true, trackColour = true;
            float width = 3.0f, radius = 0.0f, inset = 0.0f, glow = 0.0f, wash = 0.35f;
        } mark;
        float lane = 0.0f;
        bool laneColour = true;   // its automation lanes in its colour; false: all in automation.line
    } track;

    struct Meter { float width = 6.0f, radius = 0.0f, glow = 0.0f; int ticks = 0; } meter;
    struct Playhead { float width = 1.0f, glow = 0.0f; } playhead;
    /** A curve segment's bend handle (midi-tools.md "Curves"): a diamond in automation.point, `size` px across (0:
        size.fadeHandle), with a glow. */
    struct Handle { float size = 0.0f, glow = 0.0f; } handle;
    /** A curve's line (`width` in `line`s), its points (`point` px across; 0: size.fadeHandle), the colour under it
        (`fill`, 0 none) and its glow. */
    struct Curve { float width = 1.5f, point = 0.0f, fill = 0.0f, glow = 0.0f; } curve;
    /** Where something dragged can land (docking.md): places outlined `faint`, the one under the pointer filled `lit`,
        the landing place washed `wash` and outlined `width` `line`s thick. Unset colour: the accent. */
    struct Drop { float faint = 0.35f, lit = 0.5f, wash = 0.25f, width = 2.0f; std::optional<juce::Colour> colour; } drop;
    struct KnobArc { bool show = true; float width = 3.0f; } knobArc;
    /** Icons: how heavy their lines are (in `line`s), whether track buttons show their letters instead, and the mark on
        folds and drop-downs: a chevron or a solid triangle, how big against its usual size (DRAFT defaults). */
    struct Icons { float weight = 1.5f; bool letters = false, triangles = true; float foldSize = 1.0f; } icon;
    /** A panel's slim header strip, track headers and the corner above them (DRAFT defaults: today's Graphite). */
    struct Header { MaterialRole material = MaterialRole::card; bool divider = true; } header;
    struct Ruler { MaterialRole material = MaterialRole::inset; bool ticks = true; } ruler;
    /** The outline around the selected track, strip or row, on that thing's own shape. Unset colour: the accent. */
    struct Selection { float width = 1.0f, glow = 0.0f; std::optional<juce::Colour> colour; } selection;
    /** Width 0: size.scrollbar. A negative radius: fully round. Unset colour: edge (text.faint while hovered). */
    struct Scrollbar { float width = 0.0f, radius = -1.0f; std::optional<juce::Colour> colour; } scrollbar;
    /** Fader and slider grooves: their material, and a width (0: size.sliderTrack). Caps follow the material's radius. */
    struct Fader { MaterialRole track = MaterialRole::inset; float width = 0.0f; } fader;
    /** A floating panel: its outline (unset colour: edge) and a drop shadow, `darkness` 0 for none (DRAFT defaults). */
    struct Float { std::optional<juce::Colour> outline; float shadow = 8.0f, offset = 2.0f, darkness = 0.3f; } floating;
    /** A panel's header tabs (docking.md "Panel tabs", DRAFT look): the selected tab sits in a box of the `back`
        material, with its outline or without (`outline`); the others are quiet words. While the panel has focus, an
        accent line `focus` px tall runs along the box's foot (0: none). */
    struct Tab { MaterialRole back = MaterialRole::inset; bool outline = true; float focus = 2.0f; } tab;
    int gridLines = 2;       // 0 none, 1 bars, 2 the editing grid, 3 at least eighths, 4 at least sixteenths
    int screenGrid = 0;      // divisions over device screens
    bool screenGuides = true;
    bool listDividers = false;
};

struct Background
{
    enum class Kind { solid, gradient, freeform } kind = Kind::solid;
    juce::Colour base;
    struct Stop { juce::Colour colour; float at = 0.0f; };
    float gradientAngle = 180.0f;
    std::vector<Stop> stops;
    struct Light { float x = 0.5f, y = 0.5f, r = 0.5f, a = 0.5f; juce::Colour colour; bool isLight = false; };
    std::vector<Light> lights;
    float spread = 0.25f, grain = 0.0f, motion = 0.0f;
    bool still = false;   // its lights stay where they are for now (KeepingUp.h)
};

/** The image pass (theme-engine.md "Post effects"). */
struct PostSpec
{
    enum class Kind { lit, screens, clips, meters, controls, panels, background };
    enum class Effect { pixel, dither, tint, bloom, scanlines };

    int pixel = 0;   // 0, or a block size of 2-8
    float dither = 0.0f, scanlines = 0.0f, bloom = 0.0f;
    bool ditherMono = false;
    std::optional<juce::Colour> bloomColour, tint;
    std::map<Effect, std::vector<Kind>> on;   // unset effects take their defaults (aims())

    bool active (Effect) const;
    std::vector<Kind> aims (Effect) const;
    bool aimsAt (Effect e, Kind k) const;
    bool any() const;
};

const char* kindKey (PostSpec::Kind);   // "lit", "screens", ... as theme files spell them

struct Cables
{
    enum class Style { none, curve, straight } style = Style::none;
    float width = 2.0f, glow = 0.0f, sag = 30.0f;
    std::vector<juce::Colour> colours;
};

enum class TitleBar { dark, light };

/** What a piece of text is, which picks its font slot, weight and size. */
enum class TextStyle
{
    body,      // controls, labels, menus (main text)
    small,     // status strip, units (main text)
    label,     // section captions (main text)
    title,     // headings: panel, device and track names (strong)
    strong,    // the Play label
    readout,   // numbers that change while you watch (fixed-width)
    list,      // lists and files (the browser)
    button     // buttons and tabs
};

/** Every value the UI draws with, resolved for one zone. Components read these members only (see docs/systems/theme.md
    and theme-engine.md). Lengths are logical px. */
struct Theme
{
    juce::String name;
    Zone zone = Zone::window;
    bool dark = true;
    TitleBar titleBar = TitleBar::dark;

    /** Named base colours, resolved. Nothing draws from them directly. */
    std::vector<std::pair<juce::String, juce::Colour>> palette;

    struct Roles
    {
        juce::Colour surface, surfaceCard, surfaceControl,
            surfaceWindow, surfaceStrip, surfacePanel, surfaceField, surfaceHighlight, divider, edge,
            textPrimary, textMuted, textFaint, textDisabled, accent, accentDeep, accentOn, focus,
            statePlay, stateRecord, stateWarning, meterOk, meterHot, meterClip, meterPeakHold, switchKnob, knobTrack,
            playhead, clipFill, clipMidiFill, clipWave, clipName, clipFade, clipGain, trackLane, trackAudio, trackMidi, grid, gridBar, selectionBox, rulerLoop, rulerLoopOff,
            beatStepOff, beatStepOn, beatStepShade, beatStepPlaying, beatValue, beatWave, beatClipDot,
            automationLine, automationPoint, automationOff,
            notesRowBlack, notesRowScale, notesRowRoot, notesOutside, notesKey, notesKeyBlack, notesRoot,
            browserFolder, browserSound, browserPath, browserWave, browserPosition;
    } roles;

    /** Track colours, in the order new tracks take them. A resolved theme always has at least one. */
    std::vector<juce::Colour> trackPalette;

    /** A track's palette index wrapped onto the palette (any int, a hand-edited negative one included). */
    int wrapTrackColour (int index) const { const auto n = (int) trackPalette.size(); return ((index % n) + n) % n; }
    juce::Colour trackColour (int index) const { return trackPalette[(size_t) wrapTrackColour (index)]; }

    std::array<Material, materialRoles.size()> materials;
    std::map<juce::String, Material> elementMaterials;   // `elements.<name>` on a role, merged over the role's
    Parts parts;
    std::map<juce::String, Icon> icons;                  // the theme's own drawings (Icons.h)
    std::map<juce::String, Parts> elementParts;          // `elements.<name>` on a part

    /** The material for a role, or the one an element of that role has of its own. */
    const Material& material (MaterialRole, const juce::String& element = {}) const;
    const Parts& partsOf (const juce::String& element) const;

    Background background;
    float lightAngle = 0.0f;   // degrees clockwise from up, to where the light comes from
    int gap = 0;               // space between zones; 0 docks them
    float nestedCorner = 0.0f; // what "nest" comes to: a box's corner against its panel's
    PostSpec post;
    Cables cables;

    struct Type
    {
        struct { FontFamily ui, readout, head, list, button; } fonts;
        struct { float ui = 1, head = 1, list = 1, num = 1, button = 1; } scale;   // per slot
        struct { float small = 0, body = 0, label = 0, title = 0; } sizes;
        bool uppercase = false, lowercase = false;
        float tracking = 0.0f;   // em
    } type;

    struct { int xxs = 0, xs = 0, s = 0, m = 0, l = 0, xl = 0, xxl = 0; } space;
    struct { int s = 0, m = 0, l = 0; } radius;
    int line = 1;

    struct
    {
        int row = 0, caption = 0, button = 0, field = 0, fieldWide = 0,
            sliderTrack = 0, sliderThumb = 0, switchWidth = 0, scrollbar = 0,
            settingsWidth = 0, settingsHeight = 0, settingsList = 0, windowWidth = 0, windowHeight = 0, windowMinWidth = 0, windowMinHeight = 0,
            track = 0, trackHeader = 0, typeStripe = 0, ruler = 0, rulerRow = 0, rulerStep = 0, toggle = 0, edgeGrab = 0, fadeHandle = 0, gridStep = 0, pixelsPerSecond = 0, automationLane = 0,
            devicePanel = 0, knob = 0, knobCell = 0, knobArc = 0, stripWidth = 0, stripWidthMin = 0, stripWidthMax = 0, fader = 0, meter = 0,
            beatStep = 0, beatStepGap = 0, beatRowName = 0, beatRow = 0, notesRow = 0, notesKeys = 0, notesVelocity = 0, notesToolbar = 0, notesLane = 0, notesLaneHeaderMax = 0, portal = 0, portalRow = 0, portalHeader = 0, portalMin = 0, portalPad = 0, portalField = 0, portalIcon = 0,
            browserWidth = 0, browserWidthMin = 0, browserWidthMax = 0, browserRow = 0, browserResult = 0, browserIndent = 0, browserPreview = 0;
    } size;

    juce::Font font (TextStyle) const;
};

/** One theme file, as read. `shipped` files are presets; the others are the user's (their edits re-apply in every
    zone, like the draft). */
struct ThemeFile
{
    juce::String name;
    juce::var json;
    bool shipped = false;
    juce::File folder;   // where `file:` decals and fonts live (user themes)
};

/** A theme resolved for the window and every zone. */
struct ResolvedTheme
{
    Theme theme;                                     // the window's
    std::array<Theme, themedZones.size()> zones;     // in themedZones order
    juce::StringArray problems;                      // "roles.accent "#3FC1C" isn't a colour", ...
    juce::var merged;                                // the window theme as one file (no zones or variants)

    const Theme& zone (Zone) const;
};

/** Resolves a chain of theme files, root (Graphite) first, with the unsaved draft on top (theme-engine.md
    "Resolving"). Each bad key is a problem and keeps the value it would have had without it. */
ResolvedTheme resolveTheme (const std::vector<ThemeFile>& chain, const juce::var& draft = {});

/** The last step alone: a theme for the window and each zone, already merged, made into what components draw with.
    `merged` in the result is the window's. (look::paint makes these.) */
ResolvedTheme resolveMerged (const juce::var& window, const std::array<juce::var, themedZones.size()>& zones);

/** An old chain merged for the window and each zone, one mode, its lines still as written ("mix(accent, ...)"). */
struct MergedTheme { juce::var window; std::array<juce::var, themedZones.size()> zones; juce::StringArray problems; };
MergedTheme mergeOld (const std::vector<ThemeFile>& chain, const juce::var& draft = {});

/** The stock looks (`resources/themes/looks`), by name. */
juce::StringArray lookNames();

/** Token paths (as problems spell them) that `json` leaves out. A shipped root theme must have none. */
juce::StringArray missingTokens (const juce::var& json);

/** True if every token in the token table, the palette and the track colours match. Materials, parts and the
    name aren't compared. */
bool sameTokens (const Theme&, const Theme&);

/** WCAG 2 contrast ratio between two opaque colours: 1 (equal) to 21 (black on white). */
double contrastRatio (juce::Colour, juce::Colour);

/** Theme JSON by '/' path ("materials/panel/radius"): what the Appearance page reads and writes. */
namespace themeJson
{
    juce::var get (const juce::var& root, const juce::String& path);
    void set (juce::var& root, const juce::String& path, const juce::var& value);   // makes the objects on the way
    void remove (juce::var& root, const juce::String& path);                         // and any parent left empty
    juce::var clone (const juce::var&);
    /** Two layers of edits, `over` on top: a null in `over` is kept, so it still removes when the edits meet the theme. */
    juce::var merge (const juce::var& under, const juce::var& over);
    bool same (const juce::var&, const juce::var&);
}

/** A colour value as theme files write it ("accent", "#FF000080", "mix(n0, #FFFFFF, 0.2)") in a merged theme; none if
    it isn't one. Ink and backdrop-relative colours come out as they'd look over the theme's own background. */
std::optional<juce::Colour> colourValue (const juce::var& merged, const juce::var& value);

/** A draft as theme-file lines that mean the same on their own (theme-engine.md "Saving"): the chosen variant and any
    picked look baked in, `adjust.look` back to "theme". `chain` is the theme the draft sits on. */
juce::var bakeDraft (const std::vector<ThemeFile>& chain, const juce::var& draft);

/** The readability guard (theme-engine.md "Readability guard"): the worst text contrast over any text-carrying
    material in any zone, glass checked over the background's darkest and lightest points. */
struct Readability
{
    double ratio = 21.0;
    Zone zone = Zone::window;
    bool passes() const { return ratio >= 4.5; }
};
Readability readability (const ResolvedTheme&);
/** Edits ('/' path, value) that make the text pass: text moved towards white or black. Empty if it already passes. */
std::vector<std::pair<juce::String, juce::var>> readabilityFix (const ResolvedTheme&);

/** The Appearance page's Rendering cost line: Light, Medium or Heavy, and what drives it. */
struct RenderingCost
{
    juce::String level;
    juce::StringArray drivers;   // "glass on 6 surfaces", "moving background", ...
};
RenderingCost renderingCost (const ResolvedTheme&);

/** `top` composited over an opaque `under`. */
juce::Colour over (juce::Colour top, juce::Colour under);

/** The colour lines take on `surface` (theme-engine.md "ink"): `light` picks light or dark ink (for a set of clips,
    decided once); unset, it's picked for this surface. A fixed colour is kept unless it falls under 1.3:1. */
juce::Colour lineColour (const LineColour&, juce::Colour surface, std::optional<bool> light = {});

/** `colour`, moved towards white or black only as far as it takes to stand out from `surface` at `ratio`:1. */
juce::Colour standOut (juce::Colour colour, juce::Colour surface, double ratio = 3.0);

/** The colour a selection's outline takes where its style names none: the accent, standing out on the theme's surface. */
juce::Colour selectionColour (const Theme&);

/** Text on a surface that changes under it (a clip in any track colour): `text` where it reads at 4.5:1, else white or
    black, whichever reads better. */
juce::Colour textOn (juce::Colour text, juce::Colour surface);

/** A theme colour value as people read it: "Theme: Magenta" for a palette entry, "Theme: Control surface" for a role,
    the hex for a literal, "at 50%" for an alpha. Never a key like n1. */
juce::String colourName (const juce::String& value);
} // namespace wwd
