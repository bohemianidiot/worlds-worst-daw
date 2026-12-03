#pragma once

#include "Fonts.h"
#include <map>
#include <variant>

namespace wwd
{
/** How a rectangle is filled: a vertical gradient with a 1 px inner line at the top and bottom.
    Raised controls draw white-at-`highlight` on top and black-at-`shade` below; inset ones the reverse. */
struct Surface
{
    juce::Colour top, bottom;
    float highlight = 0.0f, shade = 0.0f;
};

enum class TitleBar { dark, light };

/** What a piece of text is, which picks its font, weight and size. */
enum class TextStyle
{
    body,      // controls, labels, menus
    small,     // status strip, units
    label,     // section captions
    title,     // section headings (strong)
    strong,    // the Play label
    readout    // numbers that change while you watch (fixed-width)
};

/** Every value the UI draws with. Components read these members only (see docs/systems/theme.md).
    Lengths are logical px. Adding a token means one member here and one row in the token table (Theme.cpp). */
struct Theme
{
    juce::String name;
    TitleBar titleBar = TitleBar::dark;

    /** Named base colours, in file order. Nothing draws from them directly. */
    std::vector<std::pair<juce::String, juce::Colour>> palette;

    /** Colour tokens spelled as a palette name, by JSON path. They follow that palette entry when it changes. */
    std::map<juce::String, juce::String> paletteRefs;

    struct Roles
    {
        juce::Colour surfaceWindow, surfaceStrip, surfacePanel, surfaceField, surfaceHighlight, divider, edge,
            textPrimary, textMuted, textFaint, textDisabled, accent, accentDeep, accentOn, focus,
            statePlay, stateRecord, stateWarning, meterOk, meterHot, meterClip, meterPeakHold, switchKnob,
            playhead, clipFill, clipMidiFill, clipWave, clipName, clipFade, clipGain, trackLane, trackAudio, trackMidi, grid, gridBar, selectionBox, rulerLoop, rulerLoopOff,
            beatStepOff, beatStepOn, beatStepShade, beatStepPlaying, beatValue, beatWave, beatClipDot,
            browserBg, browserFolder, browserSound, browserPath, browserWave, browserPosition;
    } roles;

    /** Track colours, in the order new tracks take them (`roles.track.palette`, hex colours only). A resolved theme
        always has at least one. */
    std::vector<juce::Colour> trackPalette;

    /** A track's palette index wrapped onto the palette (any int, a hand-edited negative one included). */
    int wrapTrackColour (int index) const { const auto n = (int) trackPalette.size(); return ((index % n) + n) % n; }
    juce::Colour trackColour (int index) const { return trackPalette[(size_t) wrapTrackColour (index)]; }

    struct Surfaces
    {
        Surface raised, raisedHover, pressed, inset, strip;
    } surfaces;

    struct Type
    {
        struct { FontFamily ui, readout; } fonts;
        struct { float small = 0, body = 0, label = 0, title = 0; } sizes;
    } type;

    struct { int xxs = 0, xs = 0, s = 0, m = 0, l = 0, xl = 0, xxl = 0; } space;
    struct { int s = 0, m = 0, l = 0; } radius;
    int line = 1;

    struct
    {
        int row = 0, strip = 0, caption = 0, button = 0, field = 0, fieldWide = 0,
            sliderTrack = 0, sliderThumb = 0, switchWidth = 0, scrollbar = 0,
            settingsWidth = 0, settingsHeight = 0, windowWidth = 0, windowHeight = 0, windowMinWidth = 0, windowMinHeight = 0,
            track = 0, trackHeader = 0, typeStripe = 0, ruler = 0, rulerStep = 0, toggle = 0, edgeGrab = 0, fadeHandle = 0, gridStep = 0, pixelsPerSecond = 0,
            devicePanel = 0, knob = 0, knobCell = 0, knobArc = 0, stripWidth = 0, stripWidthMin = 0, stripWidthMax = 0, fader = 0, meter = 0,
            beatStep = 0, beatStepGap = 0, beatRowName = 0, beatRow = 0,
            browserWidth = 0, browserWidthMin = 0, browserWidthMax = 0, browserRow = 0, browserResult = 0, browserIndent = 0, browserPreview = 0;
    } size;

    juce::Font font (TextStyle) const;
};

struct ResolvedTheme
{
    Theme theme;
    juce::StringArray problems;   // "roles.accent "#3FC1C" isn't a colour", ...
};

/** Applies a parsed theme file on top of `parent`'s resolved values. Each key that validates replaces the parent's
    value; each one that doesn't is a problem and keeps the parent's. `extends` is the caller's business: pass the
    resolved parent (a default-constructed Theme for a shipped theme, which defines every key). */
ResolvedTheme resolveTheme (const juce::var& json, const Theme& parent);

/** The theme as a file with every key spelled out, in the token table's order. Colours that name a palette entry
    keep the name. */
juce::var themeToJson (const Theme&);

/** Token paths (as problems spell them) that `json` leaves out. A shipped theme must have none. */
juce::StringArray missingTokens (const juce::var& json);

/** True if every token and the palette match. The name isn't compared. */
bool sameTokens (Theme, Theme);

/** WCAG 2 contrast ratio between two opaque colours: 1 (equal) to 21 (black on white). */
double contrastRatio (juce::Colour, juce::Colour);
} // namespace wwd
