#pragma once

#include "Theme.h"

namespace wwd
{
/** Converts logical positions to whole physical pixels, so 1 px lines never smear across two at 125% or 150%.
    Snapping works in top-level window coordinates, where a physical pixel boundary is a whole multiple of 1 / scale. */
struct PixelGrid
{
    PixelGrid (juce::Graphics&, const juce::Component*);

    float x (float v) const { return std::round ((v + origin.x) * scale) / scale - origin.x; }
    float y (float v) const { return std::round ((v + origin.y) * scale) / scale - origin.y; }
    juce::Rectangle<float> snap (juce::Rectangle<float>) const;
    /** Snapped onto whole physical pixels inside it: what of `r` is never clipped away. */
    juce::Rectangle<float> snapInside (juce::Rectangle<float>) const;
    /** A line `logical` px wide, at least one physical pixel. */
    float line (float logical) const { return std::max (1.0f, std::round (logical * scale)) / scale; }

    float scale;
    juce::Point<float> origin;
};

/** What paintMaterial needs besides the material (theme-engine.md "Painting a material"). */
/** Which part of a surface to paint: a panel kept as a picture paints only its glass at each frame (graphics.md "Cost"). */
enum class SurfaceLayers { all, glass, overGlass };

struct PaintContext
{
    const Theme& theme;
    const juce::Component* component = nullptr;   // for pixel snapping and concentric corners
    bool hover = false;                           // the fill lifts slightly towards the text colour
    std::optional<juce::Colour> outline;          // replaces the stroke's colour (focus); transparent hides the stroke
    std::optional<ThemeColour> fill;              // replaces the fill's colour (a switch knob, a track-coloured mark)
    bool bare = false;                            // what it holds, shadows included, is painted apart (a panel's picture)
    SurfaceLayers layers = SurfaceLayers::all;
};

/** Paints a material into `area` (local to the context's component): shadow and glow, fill, reflection, grain, inner
    shading, edge light, stroke and decals, in that order. `radius` replaces the material's own (a v1 radius token, a
    switch track's pill). Every surface in the app is painted by this.
    A material painted across the context component's whole bounds hands its shadow and glow to the parent, which
    paints them outside it (JUCE clips a component to its bounds); that surface then paints its own children's. */
void paintMaterial (juce::Graphics&, juce::Rectangle<float> area, const Material&, const PaintContext&,
                    std::optional<float> radius = {});

/** The shadows and glows of what a surface holds, cut to its own shape: paintMaterial does it unless the surface is `bare`. */
void paintHeldShadows (juce::Graphics&, const juce::Component& host, juce::Rectangle<float> shape, float radius);

/** Paints the shadows and glows of `host`'s children that paint a material across their bounds.
    Surfaces painted by paintMaterial do this themselves; a container that paints no surface calls it in paint(). */
void paintOutsideLayers (juce::Graphics&, const juce::Component& host);

/** The opaque colour a material shows over `under`: its fill (a glass's tint, a gradient's first colour) at its opacity. */
juce::Colour shownOver (const Material&, juce::Colour under);
/** The zone's panel material as panels paint it: without corners or outline while docked (gap 0); a float always has
    an outline (`parts.float`'s, else `edge`), so it stands out from the panels under it. */
Material panelMaterial (const Theme&, bool floating = false);
/** A zone's container: panelMaterial, painted bare (docked panels are divided by paintDivider). */
void paintPanel (juce::Graphics&, const juce::Component&, const Theme&, juce::Rectangle<float> area, bool floating = false,
                 SurfaceLayers = SurfaceLayers::all);

/** A floating panel's drop shadow (`parts.float`) around `shape`, a float of `c`'s parent painted from `c`: what
    paints over the docked panels under the float. Nothing where its darkness is 0. */
void paintFloatShadow (juce::Graphics&, const juce::Component& c, const Theme&, juce::Rectangle<float> shape);
/** How far it reaches outside the shape. */
int floatShadowReach (const Theme&);

/** A `line`-thick divider (none when panels float, `gap` > 0) along the top or bottom of `area` (or its left or right side), snapped to physical pixels. */
enum class Side { top, bottom, left, right };
void paintDivider (juce::Graphics&, const juce::Component&, const Theme&, juce::Rectangle<float> area, Side);

/** The `header` part (theme-adoption.md): its material across `area`, and its divider along `side` if it has one.
    `element` picks an element's own parts and material ("arrangement/track"). */
void paintHeader (juce::Graphics&, const juce::Component&, const Theme&, juce::Rectangle<float> area,
                  const juce::String& element, Side divider = Side::bottom);

/** The `ruler` part's material across `area`. */
void paintRuler (juce::Graphics&, const juce::Component&, const Theme&, juce::Rectangle<float> area, const juce::String& element);

/** A soft glow of `colour` around a rounded rectangle, `glow` px wide (a part's `glow` key: marks, clips, selection). */
void paintGlow (juce::Graphics&, juce::Rectangle<float> shape, float radius, juce::Colour, float glow);

/** The fold mark, a small triangle or chevron as the theme's `icon` part has it (down: open, right: folded) in `text.faint`, centred on `centre`; the combo boxes', drop-downs',
    folds' and section headers' mark (the one painter). */
enum class Chevron { down, right };
void paintChevron (juce::Graphics&, const Theme&, juce::Point<float> centre, Chevron, std::optional<juce::Colour> = {});   // textFaint by default
/** The `selection` part: an outline just inside `area`, on the selected thing's own shape (`radius`). */
void paintSelection (juce::Graphics&, const Theme&, juce::Rectangle<float> area, float radius, const juce::String& element = {}, std::optional<juce::Colour> usual = {});

/** A highlighted list row (the browser, folder lists, font menus). */
void paintRowHighlight (juce::Graphics&, const Theme&, juce::Rectangle<float> area);

/** The radius a material actually gets in a box: fully round is half the short side up to 48 px and 16 px above,
    never more than half the short side. */
float materialRadius (const Material&, juce::Rectangle<float> box, std::optional<float> radius = {});

/** Clips `g` to a rounded rectangle: content drawn edge to edge inside a rounded shape (a track's mark) keeps to its corners. */
void clipToShape (juce::Graphics&, juce::Rectangle<float> shape, float radius);

/** The corner of a box that sits `inset` px inside a holder's (graphics.md "Containers", 1): both curves share a centre.
    Square inside a square holder, else never tighter than 3 px. */
float nest (float holderRadius, float inset);

/** How far in what a container holds starts (graphics.md "Containers", 2): clear of its corners, outline, inner shading
    and corner marks, and its own `padding`; never under space.m. */
int containerInset (const Theme&, const Material&);

/** Whether `area` reaches into one of the corner squares of a rounded `shape`: the only places a round cut shows. */
bool touchesCorner (juce::Rectangle<float> area, juce::Rectangle<float> shape, float radius);

/** The box `c` sits in: the nearest component round it that paints a surface, in `c`'s own coordinates. */
struct Surround { juce::Rectangle<float> area; float radius = 0.0f, outline = 0.0f; };
std::optional<Surround> surfaceRound (const juce::Component& c);

/** Says `c` cuts what it holds off at its edges, as a scrolling view does, so shadows inside it stop there too. */
void cutsItsContent (juce::Component& c);

/** The colour of text and lines inside a material: its `text`, else `fallback` where that reads on the material as it
    shows over a panel, else black or white; a colour other than the theme's own text keeps its hue and is moved until
    it reads at 3:1 (graphics.md "Containers", 10). */
juce::Colour textColour (const Theme&, const Material&, juce::Colour fallback);
} // namespace wwd
