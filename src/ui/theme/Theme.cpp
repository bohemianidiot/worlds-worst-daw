#include "Theme.h"
#include "Material.h"
#include "Icons.h"
#include "Elements.h"
#include "BinaryData.h"

namespace wwd
{
//==============================================================================
// Names

const char* zoneKey (Zone z)
{
    switch (z)
    {
        case Zone::transport:   return "transport";
        case Zone::browser:     return "browser";
        case Zone::arrangement: return "arrangement";
        case Zone::mixer:       return "mixer";
        case Zone::devices:     return "devices";
        case Zone::beat:        return "beat";
        case Zone::settings:    return "settings";
        case Zone::notes:       return "notes";
        case Zone::audio:       return "audio";
        case Zone::session:     return "session";
        case Zone::guide:       return "guide";
        case Zone::window:      break;
    }
    return "";
}

juce::String zoneLabel (Zone z)
{
    switch (z)
    {
        case Zone::transport:   return "Transport";
        case Zone::browser:     return "Browser";
        case Zone::arrangement: return "Tracks";
        case Zone::mixer:       return "Mixer";
        case Zone::devices:     return "Devices";
        case Zone::beat:        return "Beat";
        case Zone::settings:    return "Settings";
        case Zone::notes:       return "Notes";
        case Zone::audio:       return "Audio";
        case Zone::session:     return "Session";
        case Zone::guide:       return "Guide";
        case Zone::window:      break;
    }
    return "Window";
}

Zone oldZone (Zone z)
{
    switch (z)
    {
        case Zone::notes:
        case Zone::audio:
        case Zone::session: return Zone::arrangement;
        case Zone::guide:   return Zone::browser;
        default:            return z;
    }
}

const char* roleKey (MaterialRole r)
{
    constexpr const char* keys[] { "panel", "card", "raised", "active", "inset", "knob", "screen" };
    return keys[(size_t) r];
}

//==============================================================================
// Colours

struct ThemeColour::Expr
{
    enum class Op { constant, backdrop, mix, alpha } op = Op::constant;
    juce::Colour c;
    std::shared_ptr<const Expr> a, b;
    float t = 0.0f;
};

namespace
{
/** A JSON object (JUCE's isObject() is true for arrays too). */
bool isObj (const juce::var& v) { return v.getDynamicObject() != nullptr; }

juce::Colour mixColours (juce::Colour a, juce::Colour b, float t)
{
    const auto lerp = [t] (float x, float y) { return x + (y - x) * t; };
    return juce::Colour::fromFloatRGBA (lerp (a.getFloatRed(), b.getFloatRed()), lerp (a.getFloatGreen(), b.getFloatGreen()),
                                        lerp (a.getFloatBlue(), b.getFloatBlue()), lerp (a.getFloatAlpha(), b.getFloatAlpha()));
}

juce::Colour evaluate (const ThemeColour::Expr& e, juce::Colour backdrop)
{
    using Op = ThemeColour::Expr::Op;
    switch (e.op)
    {
        case Op::backdrop: return backdrop.withAlpha (1.0f);
        case Op::mix:      return mixColours (evaluate (*e.a, backdrop), evaluate (*e.b, backdrop), e.t);
        case Op::alpha:
        {
            const auto c = evaluate (*e.a, backdrop);
            return c.withAlpha (juce::jlimit (0.0f, 1.0f, c.getFloatAlpha() * e.t));
        }
        case Op::constant: break;
    }
    return e.c;
}

/** Scales saturation around the colour's lightness (Intensity): greys are unaffected. */
juce::Colour saturate (juce::Colour c, float k)
{
    if (k == 1.0f)
        return c;
    const auto r = c.getFloatRed(), g = c.getFloatGreen(), b = c.getFloatBlue();
    const auto l = (std::max ({ r, g, b }) + std::min ({ r, g, b })) / 2.0f;
    const auto f = [&] (float v) { return juce::jlimit (0.0f, 1.0f, l + (v - l) * k); };
    return juce::Colour::fromFloatRGBA (f (r), f (g), f (b), c.getFloatAlpha());
}

/** "#RRGGBB" or "#RRGGBBAA". */
std::optional<juce::Colour> parseHex (const juce::String& text)
{
    if (! text.startsWithChar ('#') || (text.length() != 7 && text.length() != 9)
        || ! text.substring (1).containsOnly ("0123456789abcdefABCDEF"))
        return std::nullopt;

    const auto byte = [&] (int i) { return (juce::uint8) text.substring (1 + 2 * i, 3 + 2 * i).getHexValue32(); };
    return juce::Colour (byte (0), byte (1), byte (2), text.length() == 9 ? byte (3) : (juce::uint8) 255);
}

juce::String hexOf (juce::Colour c)
{
    return "#" + juce::String::toHexString ((int) (c.getARGB() & 0xffffff)).paddedLeft ('0', 6).toUpperCase()
           + (c.isOpaque() ? juce::String() : juce::String::toHexString ((int) c.getAlpha()).paddedLeft ('0', 2).toUpperCase());
}

/** Plain names for the roles, as colour fields show them (DRAFT wording). The Code tab keeps the keys. */
const std::pair<const char*, const char*> rolePlainNames[] = {
    { "surface", "Control surface" }, { "surface.card", "Card" }, { "surface.control", "Control" }, { "surface.window", "Window" },
    { "surface.strip", "Strip" }, { "surface.panel", "Panel" }, { "surface.field", "Field" }, { "surface.highlight", "Highlight" },
    { "divider", "Divider" }, { "edge", "Edge" }, { "text.primary", "Text" }, { "text.muted", "Quiet text" },
    { "text.faint", "Faint text" }, { "text.disabled", "Disabled text" }, { "accent", "Accent" }, { "accent.deep", "Deep accent" },
    { "accent.on", "Text on accent" }, { "focus", "Focus" }, { "state.play", "Play" }, { "state.record", "Record" },
    { "state.warning", "Warning" }, { "meter.ok", "Meter" }, { "meter.hot", "Hot meter" }, { "meter.clip", "Clipping" },
    { "meter.peakHold", "Meter peak" }, { "switch.knob", "Switch knob" }, { "knob.track", "Knob ring" }, { "playhead", "Playhead" },
    { "clip.fill", "Audio clip" }, { "clip.midiFill", "MIDI clip" }, { "clip.wave", "Waveform" }, { "clip.name", "Clip name" },
    { "clip.fade", "Fade" }, { "clip.gain", "Gain line" }, { "track.lane", "Lane" }, { "track.audio", "Audio track" },
    { "track.midi", "MIDI track" }, { "grid", "Grid" }, { "grid.bar", "Bar line" }, { "selection.box", "Selection box" },
    { "ruler.loop", "Loop" }, { "ruler.loopOff", "Loop (off)" }, { "beat.stepOff", "Step off" }, { "beat.stepOn", "Step on" },
    { "beat.stepShade", "Step shade" }, { "beat.stepPlaying", "Playing step" }, { "beat.value", "Step value" },
    { "beat.wave", "Beat waveform" }, { "beat.clipDot", "Beat dot" },
    { "automation.line", "Automation line" }, { "automation.point", "Selected automation point" }, { "automation.off", "Automation off" }, { "notes.rowBlack", "Black-key row" },
    { "notes.rowScale", "Scale row" }, { "notes.rowRoot", "Root row" }, { "notes.outside", "Outside the clip" },
    { "notes.key", "White key" }, { "notes.keyBlack", "Black key" }, { "notes.root", "Root key mark" }, { "browser.folder", "Folder" }, { "browser.sound", "Sound" },
    { "browser.path", "Path" }, { "browser.wave", "Browser waveform" }, { "browser.position", "Preview position" },
};

int topLevelAt (const juce::String&);
} // namespace

juce::String colourName (const juce::String& value)
{
    if (value.isEmpty())
        return {};
    const auto at = topLevelAt (value);   // as the parser reads it: an alpha inside a mix is the mix's own
    const auto base = (at < 0 ? value : value.substring (0, at)).trim();
    const auto alpha = at < 0 ? juce::String() : " at " + juce::String (juce::roundToInt (value.substring (at + 1).getFloatValue() * 100)) + "%";
    if (base.startsWith ("#"))
        return base.toUpperCase() + alpha;
    if (base == "ink")
        return "Ink (light or dark)" + alpha;
    if (base == "inkLight" || base == "inkDark")
        return (base == "inkLight" ? "Light ink" : "Dark ink") + alpha;
    if (base.contains ("("))
        return "Theme: A mix" + alpha;
    for (const auto& [key, name] : rolePlainNames)
        if (base == key)
            return juce::String ("Theme: ") + name + alpha;
    if (base.length() >= 2 && base[0] == 'n' && base.substring (1).containsOnly ("0123456789"))
        return "Theme: Neutral " + base.substring (1) + alpha;
    // A palette entry's own name, in words: "deepBlue" is "Deep blue". (Role keys have dots and are all in the table.)
    juce::String words;
    for (auto c : base)
        words << (juce::CharacterFunctions::isUpperCase (c) && words.isNotEmpty() ? juce::String (" ") + juce::String::charToString (juce::CharacterFunctions::toLowerCase (c))
                                                                                  : juce::String::charToString (c));
    return "Theme: " + words.substring (0, 1).toUpperCase() + words.substring (1) + alpha;
}

namespace
{
/** The arguments of "mix(a, b, t)", split at top-level commas. */
juce::StringArray splitArgs (const juce::String& s)
{
    juce::StringArray out;
    int depth = 0;
    juce::String current;
    for (auto ch : s)
    {
        if (ch == '(') ++depth;
        if (ch == ')') --depth;
        if (ch == ',' && depth == 0)
        {
            out.add (current.trim());
            current.clear();
        }
        else
        {
            current += ch;
        }
    }
    out.add (current.trim());
    return out;
}

/** The last '@' outside parentheses, or -1. */
int topLevelAt (const juce::String& s)
{
    int depth = 0, found = -1;
    for (int i = 0; i < s.length(); ++i)
    {
        if (s[i] == '(') ++depth;
        if (s[i] == ')') --depth;
        if (s[i] == '@' && depth == 0)
            found = i;
    }
    return found;
}

bool isNumber (const juce::String& s)
{
    return s.isNotEmpty() && s.containsOnly ("0123456789.") && s.indexOfChar ('.') == s.lastIndexOfChar ('.');
}

/** Where colour names are looked up, and what a colour may use. */
struct Scope
{
    const juce::var* palette = nullptr;
    const juce::var* roles = nullptr;
    float vibrance = 1.0f;
    juce::Colour backdrop;   // approximate: the background's base
    bool allowBackdrop = false;
};

using ExprPtr = std::shared_ptr<const ThemeColour::Expr>;

ExprPtr constant (juce::Colour c)
{
    auto e = std::make_shared<ThemeColour::Expr>();
    e->c = c;
    return e;
}

bool hasBackdrop (const ThemeColour::Expr& e)
{
    return e.op == ThemeColour::Expr::Op::backdrop || (e.a != nullptr && hasBackdrop (*e.a)) || (e.b != nullptr && hasBackdrop (*e.b));
}

/** Parses a colour expression. Sets `problem` (the end of a problem sentence) and returns nullptr when it isn't one. */
ExprPtr parseExpr (const juce::String& raw, const Scope& scope, int depth, juce::String& problem)
{
    const auto text = raw.trim();
    if (depth > 10)
    {
        problem = "refers to itself, or names more than 10 colours in a row";
        return nullptr;
    }
    if (text == "none" || text == "transparent")
        return constant (juce::Colours::transparentBlack);
    if (text == "backdrop")
    {
        if (! scope.allowBackdrop)
        {
            problem = "only works inside a material";
            return nullptr;
        }
        auto e = std::make_shared<ThemeColour::Expr>();
        e->op = ThemeColour::Expr::Op::backdrop;
        return e;
    }
    if (text.startsWith ("ink"))
    {
        problem = "uses ink, which only works for lines (clip waves, screen text)";
        return nullptr;
    }

    if (const auto at = topLevelAt (text); at > 0)
    {
        const auto k = text.substring (at + 1).trim();
        if (! isNumber (k))
        {
            problem = "isn't a colour";
            return nullptr;
        }
        auto inner = parseExpr (text.substring (0, at), scope, depth + 1, problem);
        if (inner == nullptr)
            return nullptr;
        auto e = std::make_shared<ThemeColour::Expr>();
        e->op = ThemeColour::Expr::Op::alpha;
        e->a = inner;
        e->t = k.getFloatValue();
        return e;
    }

    if (text.startsWith ("mix(") && text.endsWithChar (')'))
    {
        const auto args = splitArgs (text.substring (4, text.length() - 1));
        if (args.size() != 3 || ! isNumber (args[2]) || args[2].getFloatValue() > 1.0f)
        {
            problem = "isn't a colour (mix needs two colours and an amount from 0 to 1)";
            return nullptr;
        }
        auto a = parseExpr (args[0], scope, depth + 1, problem);
        auto b = a != nullptr ? parseExpr (args[1], scope, depth + 1, problem) : nullptr;
        if (b == nullptr)
            return nullptr;
        auto e = std::make_shared<ThemeColour::Expr>();
        e->op = ThemeColour::Expr::Op::mix;
        e->a = a;
        e->b = b;
        e->t = args[2].getFloatValue();
        return e;
    }

    if (text.startsWithChar ('#'))
    {
        if (const auto hex = parseHex (text))
            return constant (saturate (*hex, scope.vibrance));
        problem = "isn't a colour";
        return nullptr;
    }

    for (const auto* table : { scope.palette, scope.roles })
        if (table != nullptr)
            if (const auto* value = table->getDynamicObject() != nullptr ? table->getDynamicObject()->getProperties().getVarPointer (text) : nullptr;
                value != nullptr && value->isString())
                return parseExpr (value->toString(), scope, depth + 1, problem);

    problem = "isn't a colour";
    return nullptr;
}

std::optional<ThemeColour> parseColour (const juce::var& value, const Scope& scope, juce::String& problem)
{
    if (! value.isString())
    {
        problem = "isn't a colour";
        return std::nullopt;
    }
    const auto e = parseExpr (value.toString(), scope, 0, problem);
    if (e == nullptr)
        return std::nullopt;
    const auto approx = evaluate (*e, scope.backdrop);
    return hasBackdrop (*e) ? ThemeColour (e, approx) : ThemeColour (approx);
}

std::optional<LineColour> parseLine (const juce::var& value, const Scope& scope, juce::String& problem)
{
    const auto text = value.toString().trim();
    if (text.startsWith ("ink"))
    {
        LineColour lc;
        auto name = text.upToFirstOccurrenceOf ("@", false, false);
        if (name == "ink.light")     lc.kind = LineColour::Kind::inkLight;
        else if (name == "ink.dark") lc.kind = LineColour::Kind::inkDark;
        else if (name != "ink")
        {
            problem = "isn't ink, ink.light, ink.dark or a colour";
            return std::nullopt;
        }
        if (text.containsChar ('@'))
        {
            const auto a = text.fromFirstOccurrenceOf ("@", false, false);
            if (! isNumber (a) || a.getFloatValue() > 1.0f)
            {
                problem = "isn't ink, ink.light, ink.dark or a colour";
                return std::nullopt;
            }
            lc.alpha = a.getFloatValue();
        }
        return lc;
    }
    if (const auto c = parseColour (value, scope, problem))
        return LineColour { LineColour::Kind::fixed, c->approx(), 1.0f };
    return std::nullopt;
}

double relativeLuminance (juce::Colour c)
{
    const auto linear = [] (juce::uint8 channel)
    {
        const auto v = channel / 255.0;
        return v <= 0.04045 ? v / 12.92 : std::pow ((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear (c.getRed()) + 0.7152 * linear (c.getGreen()) + 0.0722 * linear (c.getBlue());
}
} // namespace

juce::Colour ThemeColour::at (juce::Colour backdrop) const
{
    return expr != nullptr ? evaluate (*expr, backdrop) : fixed;
}

double contrastRatio (juce::Colour a, juce::Colour b)
{
    const auto la = relativeLuminance (a), lb = relativeLuminance (b);
    return (std::max (la, lb) + 0.05) / (std::min (la, lb) + 0.05);
}

juce::Colour over (juce::Colour top, juce::Colour under)
{
    return mixColours (under.withAlpha (1.0f), top.withAlpha (1.0f), top.getFloatAlpha());
}

juce::Colour lineColour (const LineColour& lc, juce::Colour surface, std::optional<bool> light)
{
    const auto ink = [&] (float alpha, bool isLight)
    {
        return mixColours (surface.withAlpha (1.0f), isLight ? juce::Colours::white : juce::Colours::black, 0.8f).withAlpha (alpha);
    };
    const auto lightHere = light.value_or (relativeLuminance (surface) < 0.18);

    switch (lc.kind)
    {
        case LineColour::Kind::ink:      return ink (lc.alpha, lightHere);
        case LineColour::Kind::inkLight: return ink (lc.alpha, true);
        case LineColour::Kind::inkDark:  return ink (lc.alpha, false);
        case LineColour::Kind::fixed:    break;
    }
    return contrastRatio (over (lc.colour, surface), surface.withAlpha (1.0f)) < 1.3
               ? ink (std::max (lc.colour.getFloatAlpha(), 0.6f), lightHere)
               : lc.colour;
}

juce::Colour standOut (juce::Colour colour, juce::Colour surface, double ratio)
{
    const auto opaque = surface.withAlpha (1.0f);
    const auto to = relativeLuminance (opaque) < 0.18 ? juce::Colours::white : juce::Colours::black;
    auto c = colour;
    for (float k = 0.1f; contrastRatio (over (c, opaque), opaque) < ratio && k <= 1.0f; k += 0.1f)
        c = mixColours (colour, to, k);
    return c;
}

juce::Colour selectionColour (const Theme& t)
{
    return standOut (t.roles.accent, over (t.roles.surface, t.background.base));
}

juce::Colour textOn (juce::Colour text, juce::Colour surface)
{
    const auto opaque = surface.withAlpha (1.0f);
    if (contrastRatio (over (text, opaque), opaque) >= 4.5)
        return text;
    return contrastRatio (juce::Colours::white, opaque) >= contrastRatio (juce::Colours::black, opaque) ? juce::Colours::white : juce::Colours::black;
}

juce::Colour Fill::main() const
{
    if (kind == Kind::mesh)
        return base.approx();
    return colours.empty() ? juce::Colours::transparentBlack : colours.front().approx();
}

//==============================================================================
// Post effects

const char* kindKey (PostSpec::Kind k)
{
    constexpr const char* keys[] { "lit", "screens", "clips", "meters", "controls", "panels", "background" };
    return keys[(size_t) k];
}

namespace
{
const char* effectKey (PostSpec::Effect e)
{
    constexpr const char* keys[] { "pixel", "dither", "tint", "bloom", "scanlines" };
    return keys[(size_t) e];
}

using PK = PostSpec::Kind;
using PE = PostSpec::Effect;

/** Which kinds each effect can take, and where it goes when the theme doesn't say. */
const std::map<PE, std::vector<PK>> effectCan {
    { PE::pixel,     { PK::screens, PK::clips, PK::meters, PK::controls, PK::background } },
    { PE::dither,    { PK::screens, PK::clips, PK::meters, PK::controls, PK::background } },
    { PE::bloom,     { PK::lit, PK::screens, PK::clips, PK::meters, PK::panels } },
    { PE::tint,      { PK::screens, PK::clips, PK::meters, PK::panels } },
    { PE::scanlines, { PK::screens, PK::clips, PK::meters, PK::controls, PK::panels } },
};
const std::map<PE, std::vector<PK>> effectDefault {
    { PE::pixel,     { PK::screens, PK::clips, PK::meters, PK::controls } },
    { PE::dither,    { PK::screens, PK::clips, PK::meters, PK::controls, PK::background } },
    { PE::bloom,     { PK::lit, PK::screens, PK::clips, PK::meters } },
    { PE::tint,      { PK::panels } },
    { PE::scanlines, { PK::panels } },
};
} // namespace

bool PostSpec::active (Effect e) const
{
    switch (e)
    {
        case Effect::pixel:     return pixel > 1;
        case Effect::dither:    return dither > 0.0f;
        case Effect::tint:      return tint.has_value();
        case Effect::bloom:     return bloom > 0.0f;
        case Effect::scanlines: return scanlines > 0.0f;
    }
    return false;
}

std::vector<PostSpec::Kind> PostSpec::aims (Effect e) const
{
    const auto found = on.find (e);
    return found != on.end() ? found->second : effectDefault.at (e);
}

bool PostSpec::aimsAt (Effect e, Kind k) const
{
    const auto list = aims (e);
    return active (e) && std::find (list.begin(), list.end(), k) != list.end();
}

bool PostSpec::any() const
{
    for (auto e : { Effect::pixel, Effect::dither, Effect::tint, Effect::bloom, Effect::scanlines })
        if (active (e))
            return true;
    return false;
}

//==============================================================================
// The token table: every v1 token, each with its JSON path and range. A shipped root theme defines all of them.

namespace
{
using Field = std::variant<juce::Colour*, float*, int*, FontFamily*, TitleBar*>;

struct Token
{
    const char* path;
    double min, max;
    Field (*field) (Theme&);
};

#define WWD_TOKEN(path, member, min, max) Token { path, min, max, [] (Theme& t) -> Field { return &t.member; } }
#define WWD_COLOUR(path, member)          WWD_TOKEN (path, member, 0, 0)

const Token tokens[] = {
    WWD_TOKEN ("window/titleBar", titleBar, 0, 0),

    WWD_COLOUR ("roles/surface", roles.surface),
    WWD_COLOUR ("roles/surface.card", roles.surfaceCard),
    WWD_COLOUR ("roles/surface.control", roles.surfaceControl),
    WWD_COLOUR ("roles/surface.window", roles.surfaceWindow),
    WWD_COLOUR ("roles/surface.strip", roles.surfaceStrip),
    WWD_COLOUR ("roles/surface.panel", roles.surfacePanel),
    WWD_COLOUR ("roles/surface.field", roles.surfaceField),
    WWD_COLOUR ("roles/surface.highlight", roles.surfaceHighlight),
    WWD_COLOUR ("roles/divider", roles.divider),
    WWD_COLOUR ("roles/edge", roles.edge),
    WWD_COLOUR ("roles/text.primary", roles.textPrimary),
    WWD_COLOUR ("roles/text.muted", roles.textMuted),
    WWD_COLOUR ("roles/text.faint", roles.textFaint),
    WWD_COLOUR ("roles/text.disabled", roles.textDisabled),
    WWD_COLOUR ("roles/accent", roles.accent),
    WWD_COLOUR ("roles/accent.deep", roles.accentDeep),
    WWD_COLOUR ("roles/accent.on", roles.accentOn),
    WWD_COLOUR ("roles/focus", roles.focus),
    WWD_COLOUR ("roles/state.play", roles.statePlay),
    WWD_COLOUR ("roles/state.record", roles.stateRecord),
    WWD_COLOUR ("roles/state.warning", roles.stateWarning),
    WWD_COLOUR ("roles/meter.ok", roles.meterOk),
    WWD_COLOUR ("roles/meter.hot", roles.meterHot),
    WWD_COLOUR ("roles/meter.clip", roles.meterClip),
    WWD_COLOUR ("roles/meter.peakHold", roles.meterPeakHold),
    WWD_COLOUR ("roles/switch.knob", roles.switchKnob),
    WWD_COLOUR ("roles/knob.track", roles.knobTrack),
    WWD_COLOUR ("roles/playhead", roles.playhead),
    WWD_COLOUR ("roles/clip.fill", roles.clipFill),
    WWD_COLOUR ("roles/clip.midiFill", roles.clipMidiFill),
    WWD_COLOUR ("roles/clip.wave", roles.clipWave),
    WWD_COLOUR ("roles/clip.name", roles.clipName),
    WWD_COLOUR ("roles/clip.fade", roles.clipFade),
    WWD_COLOUR ("roles/clip.gain", roles.clipGain),
    WWD_COLOUR ("roles/track.lane", roles.trackLane),
    WWD_COLOUR ("roles/track.audio", roles.trackAudio),
    WWD_COLOUR ("roles/track.midi", roles.trackMidi),
    WWD_COLOUR ("roles/grid", roles.grid),
    WWD_COLOUR ("roles/grid.bar", roles.gridBar),
    WWD_COLOUR ("roles/selection.box", roles.selectionBox),
    WWD_COLOUR ("roles/ruler.loop", roles.rulerLoop),
    WWD_COLOUR ("roles/ruler.loopOff", roles.rulerLoopOff),
    WWD_COLOUR ("roles/beat.stepOff", roles.beatStepOff),
    WWD_COLOUR ("roles/beat.stepOn", roles.beatStepOn),
    WWD_COLOUR ("roles/beat.stepShade", roles.beatStepShade),
    WWD_COLOUR ("roles/beat.stepPlaying", roles.beatStepPlaying),
    WWD_COLOUR ("roles/beat.value", roles.beatValue),
    WWD_COLOUR ("roles/beat.wave", roles.beatWave),
    WWD_COLOUR ("roles/beat.clipDot", roles.beatClipDot),
    WWD_COLOUR ("roles/automation.line", roles.automationLine),
    WWD_COLOUR ("roles/automation.point", roles.automationPoint),
    WWD_COLOUR ("roles/automation.off", roles.automationOff),
    WWD_COLOUR ("roles/notes.rowBlack", roles.notesRowBlack),
    WWD_COLOUR ("roles/notes.rowScale", roles.notesRowScale),
    WWD_COLOUR ("roles/notes.rowRoot", roles.notesRowRoot),
    WWD_COLOUR ("roles/notes.outside", roles.notesOutside),
    WWD_COLOUR ("roles/notes.key", roles.notesKey),
    WWD_COLOUR ("roles/notes.keyBlack", roles.notesKeyBlack),
    WWD_COLOUR ("roles/notes.root", roles.notesRoot),
    WWD_COLOUR ("roles/browser.folder", roles.browserFolder),
    WWD_COLOUR ("roles/browser.sound", roles.browserSound),
    WWD_COLOUR ("roles/browser.path", roles.browserPath),
    WWD_COLOUR ("roles/browser.wave", roles.browserWave),
    WWD_COLOUR ("roles/browser.position", roles.browserPosition),

    WWD_TOKEN ("type/fonts/ui", type.fonts.ui, 0, 0),
    WWD_TOKEN ("type/fonts/readout", type.fonts.readout, 0, 0),
    WWD_TOKEN ("type/sizes/small", type.sizes.small, 8, 48),
    WWD_TOKEN ("type/sizes/body", type.sizes.body, 8, 48),
    WWD_TOKEN ("type/sizes/label", type.sizes.label, 8, 48),
    WWD_TOKEN ("type/sizes/title", type.sizes.title, 8, 48),

    WWD_TOKEN ("space/xxs", space.xxs, 0, 64),
    WWD_TOKEN ("space/xs", space.xs, 0, 64),
    WWD_TOKEN ("space/s", space.s, 0, 64),
    WWD_TOKEN ("space/m", space.m, 0, 64),
    WWD_TOKEN ("space/l", space.l, 0, 64),
    WWD_TOKEN ("space/xl", space.xl, 0, 64),
    WWD_TOKEN ("space/xxl", space.xxl, 0, 64),

    WWD_TOKEN ("radius/s", radius.s, 0, 64),
    WWD_TOKEN ("radius/m", radius.m, 0, 64),
    WWD_TOKEN ("radius/l", radius.l, 0, 64),

    WWD_TOKEN ("line", line, 1, 4),

    WWD_TOKEN ("size/row", size.row, 0, 4000),
    WWD_TOKEN ("size/caption", size.caption, 0, 4000),
    WWD_TOKEN ("size/button", size.button, 0, 4000),
    WWD_TOKEN ("size/field", size.field, 0, 4000),
    WWD_TOKEN ("size/fieldWide", size.fieldWide, 0, 4000),
    WWD_TOKEN ("size/slider.track", size.sliderTrack, 0, 4000),
    WWD_TOKEN ("size/slider.thumb", size.sliderThumb, 0, 4000),
    WWD_TOKEN ("size/switch.width", size.switchWidth, 0, 4000),
    WWD_TOKEN ("size/scrollbar", size.scrollbar, 0, 4000),
    WWD_TOKEN ("size/settings.width", size.settingsWidth, 0, 4000),
    WWD_TOKEN ("size/settings.height", size.settingsHeight, 0, 4000),
    WWD_TOKEN ("size/settings.list", size.settingsList, 0, 4000),
    WWD_TOKEN ("size/window.width", size.windowWidth, 0, 4000),
    WWD_TOKEN ("size/window.height", size.windowHeight, 0, 4000),
    WWD_TOKEN ("size/window.minWidth", size.windowMinWidth, 0, 4000),
    WWD_TOKEN ("size/window.minHeight", size.windowMinHeight, 0, 4000),
    WWD_TOKEN ("size/track", size.track, 0, 4000),
    WWD_TOKEN ("size/trackHeader", size.trackHeader, 0, 4000),
    WWD_TOKEN ("size/typeStripe", size.typeStripe, 0, 4000),
    WWD_TOKEN ("size/ruler", size.ruler, 0, 4000),
    WWD_TOKEN ("size/rulerRow", size.rulerRow, 0, 4000),
    WWD_TOKEN ("size/rulerStep", size.rulerStep, 0, 4000),
    WWD_TOKEN ("size/toggle", size.toggle, 0, 4000),
    WWD_TOKEN ("size/edgeGrab", size.edgeGrab, 0, 4000),
    WWD_TOKEN ("size/fadeHandle", size.fadeHandle, 0, 4000),
    WWD_TOKEN ("size/gridStep", size.gridStep, 0, 4000),
    WWD_TOKEN ("size/pixelsPerSecond", size.pixelsPerSecond, 0, 4000),
    WWD_TOKEN ("size/automationLane", size.automationLane, 0, 4000),
    WWD_TOKEN ("size/devicePanel", size.devicePanel, 0, 4000),
    WWD_TOKEN ("size/knob", size.knob, 0, 4000),
    WWD_TOKEN ("size/knobCell", size.knobCell, 0, 4000),
    WWD_TOKEN ("size/knobArc", size.knobArc, 0, 4000),
    WWD_TOKEN ("size/strip.width", size.stripWidth, 0, 4000),
    WWD_TOKEN ("size/strip.widthMin", size.stripWidthMin, 0, 4000),
    WWD_TOKEN ("size/strip.widthMax", size.stripWidthMax, 0, 4000),
    WWD_TOKEN ("size/fader", size.fader, 0, 4000),
    WWD_TOKEN ("size/meter", size.meter, 0, 4000),
    WWD_TOKEN ("size/beat.step", size.beatStep, 0, 4000),
    WWD_TOKEN ("size/beat.stepGap", size.beatStepGap, 0, 4000),
    WWD_TOKEN ("size/beat.rowName", size.beatRowName, 0, 4000),
    WWD_TOKEN ("size/beat.row", size.beatRow, 0, 4000),
    WWD_TOKEN ("size/notes.row", size.notesRow, 0, 4000),
    WWD_TOKEN ("size/notes.keys", size.notesKeys, 0, 4000),
    WWD_TOKEN ("size/notes.velocity", size.notesVelocity, 0, 4000),
    WWD_TOKEN ("size/notes.toolbar", size.notesToolbar, 0, 4000),
    WWD_TOKEN ("size/notes.lane", size.notesLane, 0, 4000),
    WWD_TOKEN ("size/notes.laneHeaderMax", size.notesLaneHeaderMax, 0, 4000),
    WWD_TOKEN ("size/portal", size.portal, 0, 4000),
    WWD_TOKEN ("size/portal.row", size.portalRow, 0, 4000),
    WWD_TOKEN ("size/portal.header", size.portalHeader, 0, 4000),
    WWD_TOKEN ("size/portal.min", size.portalMin, 0, 4000),
    WWD_TOKEN ("size/portal.pad", size.portalPad, 0, 4000),
    WWD_TOKEN ("size/portal.field", size.portalField, 0, 4000),
    WWD_TOKEN ("size/portal.icon", size.portalIcon, 0, 4000),
    WWD_TOKEN ("size/browser.width", size.browserWidth, 0, 4000),
    WWD_TOKEN ("size/browser.widthMin", size.browserWidthMin, 0, 4000),
    WWD_TOKEN ("size/browser.widthMax", size.browserWidthMax, 0, 4000),
    WWD_TOKEN ("size/browser.row", size.browserRow, 0, 4000),
    WWD_TOKEN ("size/browser.result", size.browserResult, 0, 4000),
    WWD_TOKEN ("size/browser.indent", size.browserIndent, 0, 4000),
    WWD_TOKEN ("size/browser.preview", size.browserPreview, 0, 4000),
};

#undef WWD_COLOUR
#undef WWD_TOKEN

template <class... F> struct Overloads : F... { using F::operator()...; };

const Token* findToken (const juce::String& path)
{
    for (const auto& token : tokens)
        if (path == token.path)
            return &token;
    return nullptr;
}

/** Paths in problems; checking joins keys with a unit separator, since element names hold '/'. */
juce::String displayPath (const juce::String& path) { return path.replaceCharacter ('/', '.').replaceCharacter ('', '.'); }

juce::String quoted (const juce::var& value)
{
    return "\"" + (isObj (value) || value.isArray() ? juce::JSON::toString (value, true) : value.toString()) + "\"";
}

juce::String dash() { return juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93")); }

juce::String rangeText (double min, double max)
{
    const auto n = [] (double v) { return v == std::floor (v) ? juce::String ((int) v) : juce::String (v); };
    return "is out of range (" + n (min) + dash() + n (max) + ")";
}

//==============================================================================
// Reading and writing vars by '/' path

const juce::var* findPath (const juce::var& root, const juce::String& path)
{
    const auto* value = &root;
    for (const auto& key : juce::StringArray::fromTokens (path, "/", {}))
    {
        auto* object = value->getDynamicObject();
        value = object != nullptr ? object->getProperties().getVarPointer (key) : nullptr;
        if (value == nullptr)
            return nullptr;
    }
    return value;
}

juce::var get (const juce::var& root, const juce::String& path)
{
    const auto* v = findPath (root, path);
    return v != nullptr ? *v : juce::var();
}

juce::DynamicObject* objectAt (juce::var& root, const juce::StringArray& keys, int count)
{
    if (! isObj (root))
        root = new juce::DynamicObject();
    auto* object = root.getDynamicObject();
    for (int i = 0; i < count; ++i)
    {
        auto* next = object->getProperties().getVarPointer (keys[i]);
        if (next == nullptr || ! isObj (*next))
        {
            object->setProperty (keys[i], new juce::DynamicObject());
            next = object->getProperties().getVarPointer (keys[i]);
        }
        object = next->getDynamicObject();
    }
    return object;
}

void setPath (juce::var& root, const juce::String& path, const juce::var& value)
{
    const auto keys = juce::StringArray::fromTokens (path, "/", {});
    objectAt (root, keys, keys.size() - 1)->setProperty (keys[keys.size() - 1], value);
}

void removePath (juce::var& root, const juce::String& path)
{
    const auto* parent = path.containsChar ('/') ? findPath (root, path.upToLastOccurrenceOf ("/", false, false)) : &root;
    if (auto* object = parent != nullptr ? parent->getDynamicObject() : nullptr)
        object->removeProperty (path.fromLastOccurrenceOf ("/", false, false));
}

juce::var clone (const juce::var& v)
{
    return isObj (v) || v.isArray() ? juce::JSON::parse (juce::JSON::toString (v, true)) : v;
}

juce::var emptyObject() { return juce::var (new juce::DynamicObject()); }

/** `b` over `a` (theme-engine.md "Merging"): objects merge key by key, anything else replaces, null removes, and
    materials merge per property with each property replacing whole. */
juce::var merge (const juce::var& a, const juce::var& b, bool keepNulls = false);

juce::var mergeMaterials (const juce::var& a, const juce::var& b)
{
    if (! isObj (b))
        return clone (b);
    auto out = isObj (a) ? clone (a) : emptyObject();
    for (const auto& m : b.getDynamicObject()->getProperties())
    {
        if (m.value.isVoid())
        {
            out.getDynamicObject()->removeProperty (m.name);
            continue;
        }
        if (! isObj (m.value))
        {
            out.getDynamicObject()->setProperty (m.name, clone (m.value));
            continue;
        }
        auto material = isObj (out[m.name]) ? out[m.name] : emptyObject();
        for (const auto& p : m.value.getDynamicObject()->getProperties())
        {
            if (p.value.isVoid())
                material.getDynamicObject()->setProperty (p.name, juce::var());   // kept as null: "no stroke" beats the parent
            else
                material.getDynamicObject()->setProperty (p.name, clone (p.value));
        }
        out.getDynamicObject()->setProperty (m.name, material);
    }
    return out;
}

/** `keepNulls` merges two layers of edits: a null stays, so it still removes the value when the edits meet the theme. */
juce::var merge (const juce::var& a, const juce::var& b, bool keepNulls)
{
    if (! isObj (b))
        return clone (b);
    auto out = isObj (a) ? clone (a) : emptyObject();
    for (const auto& p : b.getDynamicObject()->getProperties())
    {
        if (p.value.isVoid() && keepNulls)
            out.getDynamicObject()->setProperty (p.name, juce::var());
        else if (p.value.isVoid())
            out.getDynamicObject()->removeProperty (p.name);
        else if (p.name.toString() == "materials")
            out.getDynamicObject()->setProperty (p.name, mergeMaterials (out[p.name], p.value));
        else
            out.getDynamicObject()->setProperty (p.name, merge (out[p.name], p.value, keepNulls));
    }
    return out;
}

juce::var without (const juce::var& v, std::initializer_list<const char*> keys)
{
    auto out = clone (v);
    if (auto* o = out.getDynamicObject())
        for (auto* k : keys)
            o->removeProperty (k);
    return out;
}

//==============================================================================
// Shipped data: stock looks and the boost table

juce::var resourceJson (const char* name)
{
    int size = 0;
    const auto* data = BinaryData::getNamedResource (name, size);
    return data != nullptr ? juce::JSON::parse (juce::String::fromUTF8 (data, size)) : juce::var();
}

const juce::StringArray& looks()
{
    static const juce::StringArray names { "flat", "outline", "soft", "glass", "hardware", "pixel", "screen" };
    return names;
}

juce::var lookJson (const juce::String& name)
{
    return resourceJson ((name + "_json").toRawUTF8());
}

const juce::var& boosts()
{
    static const auto table = resourceJson ("boosts_json");
    return table;
}

//==============================================================================
// Checking a file against what keys mean (each bad key is a problem and is left out)

enum class Kind { colour, line, hex, number, integer, boolean, text, choice, font, fill, colourList, stops, lights,
                  effectKinds, stringList, nullOrObject, zoneColours, radius, pixel };

struct Key
{
    const char* path;   // '*' matches one segment
    Kind kind;
    double min = 0, max = 0;
    const char* choices = nullptr;   // "a|b|c"
};

const char* decalKinds = "brackets|dots|crosses|screws|squares|diamonds|ticks|notches|path";
const char* materialChoices = "panel|card|raised|active|inset|knob|screen";   // as roleKey spells them

const Key materialKeys[] = {
    { "fill", Kind::fill }, { "opacity", Kind::number, 0, 1 },
    { "glass/blur", Kind::number, 0, 64 }, { "glass/tint", Kind::colour }, { "glass/reflection", Kind::number, 0, 1 },
    { "glass/saturate", Kind::number, 0.5, 2 }, { "reflection", Kind::number, 0, 1 },
    { "stroke/width", Kind::number, 0, 4 }, { "stroke/color", Kind::colour }, { "stroke/style", Kind::choice, 0, 0, "full|corners" },
    { "stroke/length", Kind::number, 0, 64 },
    { "edge/top", Kind::colour }, { "edge/bottom", Kind::colour }, { "edge/width", Kind::number, 1, 8 }, { "edge/soft", Kind::number, 0, 12 },
    { "shadow/kind", Kind::choice, 0, 0, "drop|soft" }, { "shadow/size", Kind::number, 0, 64 }, { "shadow/offset", Kind::number, -32, 32 },
    { "shadow/strength", Kind::number, 0, 2 }, { "shadow/color", Kind::colour }, { "shadow/light", Kind::colour }, { "shadow/dark", Kind::colour },
    { "inner/kind", Kind::choice, 0, 0, "inset|bevel|bevelIn" }, { "inner/size", Kind::number, 0, 64 }, { "inner/offset", Kind::number, -32, 32 },
    { "inner/strength", Kind::number, 0, 2 }, { "inner/color", Kind::colour }, { "inner/light", Kind::colour }, { "inner/dark", Kind::colour },
    { "glow/size", Kind::number, 0, 64 }, { "glow/color", Kind::colour }, { "glow/strength", Kind::number, 0, 1 },
    { "decals/kind", Kind::choice, 0, 0, decalKinds }, { "decals/path", Kind::text }, { "decals/size", Kind::number, 2, 48 },
    { "decals/width", Kind::number, 0, 8 }, { "decals/color", Kind::colour }, { "decals/inset", Kind::number, -24, 24 },
    { "grain", Kind::number, 0, 1 }, { "padding", Kind::number, 0, 48 }, { "text", Kind::line }, { "radius", Kind::radius, 0, 64 }, { "shape", Kind::choice, 0, 0, "round|pixel" },
};

const Key partKeys[] = {
    { "clip/colour", Kind::choice, 0, 0, "track|role" }, { "clip/fill", Kind::number, 0, 1 }, { "clip/wave", Kind::line },
    { "clip/radius", Kind::number, 0, 32 }, { "clip/outline", Kind::number, 0, 4 }, { "clip/start", Kind::number, 0, 4 }, { "clip/repeat", Kind::number, 0, 1 }, { "clip/glow", Kind::number, 0, 32 },
    { "track/mark/show", Kind::boolean }, { "track/mark/shape", Kind::choice, 0, 0, "bar|dot|wash" }, { "track/mark/wash", Kind::number, 0, 1 }, { "track/mark/colour", Kind::choice, 0, 0, "track|type" }, { "track/mark/width", Kind::number, 0, 12 },
    { "track/mark/radius", Kind::number, 0, 8 }, { "track/mark/inset", Kind::number, 0, 24 }, { "track/mark/glow", Kind::number, 0, 24 },
    { "track/lane", Kind::number, 0, 0.4 }, { "track/laneColour", Kind::choice, 0, 0, "track|highlight" },
    { "meter/width", Kind::number, 1, 16 }, { "meter/radius", Kind::number, 0, 8 }, { "meter/glow", Kind::number, 0, 16 },
    { "meter/ticks", Kind::integer, 0, 24 },
    { "playhead/width", Kind::number, 1, 6 }, { "playhead/glow", Kind::number, 0, 24 },
    { "curve/width", Kind::number, 0.5, 6 }, { "curve/point", Kind::number, 0, 24 }, { "curve/fill", Kind::number, 0, 1 }, { "curve/glow", Kind::number, 0, 24 },
    { "drop/faint", Kind::number, 0, 1 }, { "drop/lit", Kind::number, 0, 1 }, { "drop/wash", Kind::number, 0, 1 }, { "drop/width", Kind::number, 0, 8 }, { "drop/color", Kind::colour },
    { "handle/size", Kind::number, 0, 24 }, { "handle/glow", Kind::number, 0, 24 },
    { "icon/weight", Kind::number, 0.5, 4 }, { "icon/letters", Kind::boolean }, { "icon/fold", Kind::choice, 0, 0, "triangle|chevron" },
    { "icon/foldSize", Kind::number, 0.5, 2 },
    { "knobArc/show", Kind::boolean }, { "knobArc/width", Kind::number, 1, 8 },
    { "grid/lines", Kind::integer, 0, 4 }, { "screen/grid", Kind::integer, 0, 12 }, { "screen/guides", Kind::boolean },
    { "list/dividers", Kind::boolean },
    { "header/material", Kind::choice, 0, 0, materialChoices }, { "header/divider", Kind::boolean },
    { "ruler/material", Kind::choice, 0, 0, materialChoices }, { "ruler/ticks", Kind::boolean },
    { "selection/width", Kind::number, 0, 6 }, { "selection/color", Kind::colour }, { "selection/glow", Kind::number, 0, 24 },
    { "scrollbar/width", Kind::number, 0, 24 }, { "scrollbar/radius", Kind::number, -1, 12 }, { "scrollbar/color", Kind::colour },
    { "fader/track", Kind::choice, 0, 0, materialChoices }, { "fader/width", Kind::number, 0, 24 },
    { "float/outline", Kind::colour }, { "float/shadow", Kind::number, 0, 48 }, { "float/offset", Kind::number, 0, 24 },
    { "float/darkness", Kind::number, 0, 1 },
    { "tab/back", Kind::choice, 0, 0, materialChoices }, { "tab/outline", Kind::boolean }, { "tab/focus", Kind::number, 0, 6 },
};

const char* fontSlots[] { "ui", "head", "list", "num", "button" };

const Key themeKeys[] = {
    { "name", Kind::text }, { "extends", Kind::text }, { "variant", Kind::text }, { "format", Kind::integer, 1, 2 },
    { "mode", Kind::choice, 0, 0, "dark|light" }, { "window/titleBar", Kind::choice, 0, 0, "dark|light" },
    { "palette/*", Kind::hex },
    { "tracks", Kind::colourList }, { "trackRange", Kind::nullOrObject },
    { "trackRange/hue", Kind::number, 0, 360 }, { "trackRange/span", Kind::number, 0, 360 }, { "trackRange/sat", Kind::number, 0, 1 },
    { "trackRange/light", Kind::number, 0, 1 }, { "trackRange/count", Kind::integer, 2, 12 }, { "trackRange/shuffle", Kind::number, 0, 1e9 },
    { "type/fonts/head", Kind::font }, { "type/fonts/list", Kind::font }, { "type/fonts/button", Kind::font },
    { "type/size", Kind::number, 8, 48 }, { "type/case", Kind::choice, 0, 0, "none|uppercase|lowercase" }, { "type/tracking", Kind::number, -0.1, 0.5 },
    { "light/angle", Kind::number, -360, 360 }, { "layout/gap", Kind::number, 0, 32 },
    { "background/kind", Kind::choice, 0, 0, "solid|gradient|freeform" }, { "background/base", Kind::colour },
    { "background/grain", Kind::number, 0, 1 }, { "background/motion", Kind::number, 0, 1 }, { "background/spread", Kind::number, 0.05, 0.9 },
    { "background/gradient/angle", Kind::number, -360, 360 }, { "background/gradient/stops", Kind::stops }, { "background/lights", Kind::lights },
    { "post/pixel", Kind::pixel, 0, 8 }, { "post/dither", Kind::number, 0, 1 }, { "post/ditherMono", Kind::boolean },
    { "post/scanlines", Kind::number, 0, 1 }, { "post/bloom", Kind::number, 0, 1 }, { "post/bloomColor", Kind::colour }, { "post/tint", Kind::colour },
    { "icons/*", Kind::text },
    { "post/on/*", Kind::effectKinds },
    { "cables/style", Kind::choice, 0, 0, "none|curve|straight" }, { "cables/width", Kind::number, 0, 8 }, { "cables/colors", Kind::colourList },
    { "cables/glow", Kind::number, 0, 1 }, { "cables/sag", Kind::number, 0, 120 },
    { "adjust/look", Kind::choice, 0, 0, "theme|flat|outline|soft|glass|hardware|pixel|screen" },
    { "adjust/radius", Kind::number, 0, 2.5 }, { "adjust/shadow", Kind::number, 0, 2.5 }, { "adjust/inner", Kind::number, 0, 2.5 },
    { "adjust/glow", Kind::number, 0, 2.5 }, { "adjust/blur", Kind::number, 0, 2.5 }, { "adjust/edge", Kind::number, 0, 4 },
    { "adjust/edgeWidth", Kind::number, 1, 6 }, { "adjust/detail", Kind::integer, 0, 4 }, { "adjust/vibrance", Kind::number, 0, 1.6 },
    { "adjust/space", Kind::number, 0.75, 1.3 }, { "adjust/text", Kind::number, 0.6, 1.8 }, { "adjust/flip", Kind::boolean },
    { "adjust/border", Kind::choice, 0, 0, "theme|none|line|corners" }, { "adjust/borderWidth", Kind::number, 0.5, 4 },
    { "adjust/borderColor", Kind::colour }, { "adjust/cornerLength", Kind::number, 4, 40 },
    { "adjust/decals", Kind::choice, 0, 0, "theme|none|brackets|dots|crosses|screws|squares|diamonds|ticks|notches" },
    { "adjust/decalSize", Kind::number, 4, 24 }, { "adjust/decalColor", Kind::colour }, { "adjust/zoneColours", Kind::zoneColours },
    { "adjust/fonts/*", Kind::font }, { "adjust/sizes/*", Kind::number, 0.6, 2.4 }, { "adjust/webFonts", Kind::stringList },
};

bool matches (const juce::String& pattern, const juce::StringArray& path, int count)
{
    const auto parts = juce::StringArray::fromTokens (pattern, "/", {});
    if (parts.size() < count)
        return false;
    for (int i = 0; i < count; ++i)
        if (parts[i] != "*" && parts[i] != path[i])
            return false;
    return true;
}

/** What the schema says about a path: a key exactly there, or keys under it (an object), or nothing. */
struct Lookup
{
    const Key* key = nullptr;
    bool isPrefix = false;
};

Lookup lookUp (const juce::StringArray& path)
{
    Lookup found;
    const auto check = [&] (const Key& key, const juce::String& pattern)
    {
        const auto depth = juce::StringArray::fromTokens (pattern, "/", {}).size();
        if (depth == path.size() && matches (pattern, path, path.size()))
            found.key = &key;
        else if (depth > path.size() && matches (pattern, path, path.size()))
            found.isPrefix = true;
    };

    for (const auto& key : themeKeys)
        check (key, key.path);

    if (path.size() >= 1 && path[0] == "materials")
    {
        if (path.size() == 1)
            found.isPrefix = true;
        else if (std::any_of (materialRoles.begin(), materialRoles.end(), [&] (auto r) { return path[1] == roleKey (r); }))
        {
            if (path.size() == 2)
                found.isPrefix = true;
            for (const auto& key : materialKeys)
                check (key, juce::String ("materials/") + path[1] + "/" + key.path);
        }
    }
    if (path.size() >= 1 && path[0] == "parts")
        for (const auto& key : partKeys)
            check (key, juce::String ("parts/") + key.path);
    if (path.size() >= 1 && path[0] == "surfaces")   // format 1, migrated before checking: anything left is unknown
        return found;

    // Every v1 token (roles, sizes, ...), and the fonts and sizes v2 adds next to them.
    const auto joined = path.joinIntoString ("/");
    if (findToken (joined) != nullptr)
    {
        static const Key token { "", Kind::number };
        found.key = &token;   // the token table checks these itself (tokenProblem)
    }
    for (const auto& token : tokens)
        if (juce::String (token.path).startsWith (joined + "/"))
            found.isPrefix = true;
    return found;
}

struct CheckContext
{
    const juce::var* merged;     // the file over its parent: colour names resolve against it
    juce::StringArray* problems;
    std::vector<juce::String>* bad;   // paths to leave out
};

juce::String choiceText (const char* choices)
{
    auto list = juce::StringArray::fromTokens (choices, "|", {});
    if (list.size() == 1)
        return list[0];
    const auto last = list[list.size() - 1];
    list.remove (list.size() - 1);
    return list.joinIntoString (", ") + " or " + last;
}

bool isFontInstalled (const juce::String& name)
{
    for (const auto& family : juce::StringArray::fromTokens (name, ",", "'\""))
        if (fonts::find (family.trim().unquoted()).has_value())
            return true;
    return false;
}

/** Colour names: the palette (the window's and every zone's) and the roles. */
Scope nameScope (const juce::var& merged, bool inMaterial)
{
    static juce::var names;   // rebuilt per call; message thread only
    names = emptyObject();
    // Each name with its value, so a loop is caught here; zones' names count where the window has none.
    const auto add = [] (const juce::var& table)
    {
        if (auto* o = table.getDynamicObject())
            for (const auto& p : o->getProperties())
                if (! names.getDynamicObject()->hasProperty (p.name))
                    names.getDynamicObject()->setProperty (p.name, p.value.isString() ? p.value : juce::var ("#000000"));
    };
    add (merged["palette"]);
    add (merged["roles"]);
    for (const auto* set : { &merged["zones"], &merged["variants"] })
        if (auto* o = set->getDynamicObject())
            for (const auto& z : o->getProperties())
            {
                add (z.value["palette"]);
                add (z.value["roles"]);
            }
    for (const auto& token : tokens)
        if (juce::String (token.path).startsWith ("roles/"))
            if (! names.getDynamicObject()->hasProperty (juce::String (token.path).substring (6)))
                names.getDynamicObject()->setProperty (juce::String (token.path).substring (6), "#000000");

    Scope scope;
    scope.palette = &names;
    scope.allowBackdrop = inMaterial;
    return scope;
}

juce::String checkKind (const Key& key, const juce::var& value, const juce::var& merged, bool inMaterial)
{
    const auto colourProblem = [&] (const juce::var& v) -> juce::String
    {
        juce::String problem;
        parseColour (v, nameScope (merged, inMaterial), problem);
        return problem;
    };
    const auto isNum = value.isInt() || value.isInt64() || value.isDouble();
    const auto numberProblem = [&]() -> juce::String
    {
        if (! isNum)
            return "isn't a number";
        if ((double) value < key.min || (double) value > key.max)
            return rangeText (key.min, key.max);
        return {};
    };

    switch (key.kind)
    {
        case Kind::colour: return colourProblem (value);
        case Kind::line:
        {
            juce::String problem;
            parseLine (value, nameScope (merged, false), problem);
            return problem;
        }
        case Kind::hex:     return parseHex (value.toString()).has_value() && value.isString() ? juce::String() : "isn't a colour";
        case Kind::number:  return numberProblem();
        case Kind::integer:
            if (auto p = numberProblem(); p.isNotEmpty())
                return p;
            return (double) value == std::floor ((double) value) ? juce::String() : "isn't a whole number";
        case Kind::pixel:
            if (auto p = numberProblem(); p.isNotEmpty())
                return p;
            return (int) value == 1 ? "is 1 (use 0 for off, or 2" + dash() + "8)" : juce::String();
        case Kind::radius:
            if ((isNum && (double) value == 999) || value == "nest")
                return {};
            return numberProblem().isEmpty() ? juce::String() : "isn't a radius (0" + dash() + "64, 999 for fully round, or \"nest\" to fit inside its panel)";
        case Kind::boolean: return value.isBool() ? juce::String() : "isn't true or false";
        case Kind::text:    return value.isString() ? juce::String() : "isn't text";
        case Kind::choice:
            return value.isString() && juce::StringArray::fromTokens (key.choices, "|", {}).contains (value.toString())
                       ? juce::String() : "isn't " + choiceText (key.choices);
        case Kind::font:
            return value.isString() && (value.toString() == "theme" || isFontInstalled (value.toString()))
                       ? juce::String() : "isn't an installed font";
        case Kind::zoneColours:
            return value.isBool() || value.toString() == "tracks" ? juce::String() : "isn't true, false or \"tracks\"";
        case Kind::nullOrObject:
            return value.isVoid() || isObj (value) ? juce::String() : "isn't null or a set of values";
        case Kind::stringList:
            if (auto* a = value.getArray(); a != nullptr && std::all_of (a->begin(), a->end(), [] (const juce::var& v) { return v.isString(); }))
                return {};
            return "isn't a list of names";
        case Kind::colourList:
        {
            auto* a = value.getArray();
            if (a == nullptr || a->isEmpty())
                return "isn't a list of colours";
            for (const auto& c : *a)
                if (colourProblem (c).isNotEmpty())
                    return "isn't a list of colours";
            return {};
        }
        case Kind::stops:
        {
            auto* a = value.getArray();
            if (a == nullptr || a->size() < 2)
                return "isn't a list of at least two stops";
            for (const auto& s : *a)
                if (colourProblem (s["color"]).isNotEmpty() || ! (s["at"].isDouble() || s["at"].isInt()) || (double) s["at"] < 0 || (double) s["at"] > 1)
                    return "isn't a list of stops ({ \"color\", \"at\" 0" + dash() + "1 })";
            return {};
        }
        case Kind::lights:
        {
            auto* a = value.getArray();
            if (a == nullptr)
                return "isn't a list of points";
            int lights = 0;
            for (const auto& l : *a)
            {
                for (auto* k : { "x", "y", "r", "a" })
                    if (l.hasProperty (k) && ! (l[k].isDouble() || l[k].isInt()))
                        return "isn't a list of points ({ \"x\", \"y\", \"r\", \"color\", \"a\" })";
                if (colourProblem (l["color"]).isNotEmpty())
                    return "isn't a list of points ({ \"x\", \"y\", \"r\", \"color\", \"a\" })";
                lights += (bool) l["light"] ? 1 : 0;
            }
            return lights <= 1 ? juce::String() : "has more than one point marked as the light";
        }
        case Kind::effectKinds: break;   // checked by the caller, which knows the effect
        case Kind::fill:
        {
            if (value.isString())
                return value == "glass" || value == "none" ? juce::String() : colourProblem (value);
            if (! isObj (value))
                return "isn't a fill";
            for (auto* list : { "linear", "radial" })
                if (value.hasProperty (list))
                {
                    auto* a = value[list].getArray();
                    if (a == nullptr || a->size() < 2)
                        return "isn't a fill (" + juce::String (list) + " needs two or more colours)";
                    for (const auto& c : *a)
                        if (auto p = colourProblem (c); p.isNotEmpty())
                            return p;
                    return {};
                }
            if (value.hasProperty ("mesh"))
            {
                auto* a = value["mesh"].getArray();
                if (a == nullptr)
                    return "isn't a fill";
                for (const auto& b : *a)
                    if (auto p = colourProblem (b["color"]); p.isNotEmpty())
                        return p;
                return value.hasProperty ("base") ? colourProblem (value["base"]) : juce::String();
            }
            return "isn't a fill";
        }
    }
    return {};
}

/** A Theme to point token fields into when only the field's type matters. */
Theme& scratchTheme()
{
    static Theme t;
    return t;
}

juce::String tokenProblem (const Token& token, const juce::var& value, const juce::var& merged)
{
    return std::visit (Overloads {
        [&] (juce::Colour*) -> juce::String
        {
            juce::String problem;
            parseColour (value, nameScope (merged, false), problem);
            return problem;
        },
        [&] (FontFamily*) -> juce::String { return value.isString() && isFontInstalled (value.toString()) ? juce::String() : "isn't an installed font"; },
        [&] (TitleBar*) -> juce::String   { return value == "dark" || value == "light" ? juce::String() : "isn't \"dark\" or \"light\""; },
        [&] (auto*) -> juce::String
        {
            if (! (value.isInt() || value.isInt64() || value.isDouble()))
                return "isn't a number";
            if ((double) value < token.min || (double) value > token.max)
                return rangeText (token.min, token.max);
            return {};
        } }, token.field (scratchTheme()));
}

void checkValue (const juce::var& value, juce::StringArray path, const juce::String& shown, const CheckContext& ctx, bool inZone);

void checkObject (const juce::var& value, const juce::StringArray& path, const juce::String& shown, const CheckContext& ctx, bool inZone)
{
    for (const auto& p : value.getDynamicObject()->getProperties())
    {
        auto childPath = path;
        childPath.add (p.name.toString());
        checkValue (p.value, childPath, shown.isEmpty() ? p.name.toString() : shown + "" + p.name.toString(), ctx, inZone);
    }
}

void checkValue (const juce::var& value, juce::StringArray path, const juce::String& shown, const CheckContext& ctx, bool inZone)
{
    const auto bad = [&] (const juce::String& what)
    {
        ctx.problems->add (displayPath (shown) + " " + quoted (value) + " " + what);
        ctx.bad->push_back (shown);
    };

    // Zones and variants hold partial themes; elements hold a material or a part.
    if (path.size() >= 2 && (path[0] == "zones" || path[0] == "variants"))
    {
        if (path[0] == "zones" && std::none_of (themedZones.begin(), themedZones.end(), [&] (Zone z) { return oldZone (z) == z && path[1] == zoneKey (z); }))
            return bad ("isn't a known key");
        if (path.size() == 2)
        {
            if (! isObj (value))
                return bad ("isn't a set of values");
            return checkObject (value, {}, shown, ctx, path[0] == "zones");
        }
    }
    if (path.size() >= 1 && (path[0] == "zones" || path[0] == "variants") && path.size() == 1)
    {
        if (! isObj (value))
            return bad ("isn't a set of values");
        return checkObject (value, path, shown, ctx, inZone);
    }

    if (inZone && path.size() >= 1 && (path[0] == "background" || path[0] == "light" || path[0] == "layout"))
    {
        ctx.problems->add (displayPath (shown) + " is window-wide and is ignored in a zone");
        ctx.bad->push_back (shown);
        return;
    }

    if (path.size() >= 1 && path[0] == "elements")
    {
        if (path.size() == 1)
            return isObj (value) ? checkObject (value, path, shown, ctx, inZone) : bad ("isn't a set of values");
        const auto* element = findElement (path[1]);
        if (element == nullptr)
            return bad ("isn't an element");
        auto mapped = path;
        mapped.remove (0);
        mapped.remove (0);
        if (element->role.has_value())
        {
            mapped.insert (0, roleKey (*element->role));
            mapped.insert (0, "materials");
        }
        else
        {
            const auto partPath = juce::StringArray::fromTokens (element->part, "/", {});
            for (int i = partPath.size(); --i >= 0;)
                mapped.insert (0, partPath[i]);
            mapped.insert (0, "parts");
        }
        if (path.size() == 2)
            return isObj (value) ? checkObject (value, mapped, shown, ctx, inZone) : bad ("isn't a set of values");
        path = mapped;
    }

    if (value.isVoid())
        return;   // null removes an inherited value

    const auto found = lookUp (path);
    const auto joined = path.joinIntoString ("/");

    if (found.key != nullptr)
    {
        if (const auto* token = findToken (joined))
        {
            if (auto problem = tokenProblem (*token, value, *ctx.merged); problem.isNotEmpty())
                bad (problem);
            return;
        }
        if (found.key->kind == Kind::effectKinds)
        {
            const auto effect = path[2];
            const std::map<juce::String, PE> effects { { "pixel", PE::pixel }, { "dither", PE::dither }, { "tint", PE::tint },
                                                       { "bloom", PE::bloom }, { "scanlines", PE::scanlines } };
            const auto e = effects.find (effect);
            if (e == effects.end())
                return bad ("isn't a known key");
            juce::StringArray allowed;
            for (auto k : effectCan.at (e->second))
                allowed.add (kindKey (k));
            auto* a = value.getArray();
            if (a == nullptr || ! std::all_of (a->begin(), a->end(), [&] (const juce::var& k) { return allowed.contains (k.toString()); }))
                bad ("isn't a list of " + allowed.joinIntoString (", "));
            return;
        }
        if (found.key->kind == Kind::nullOrObject && isObj (value))
            return checkObject (value, path, shown, ctx, inZone);
        if (auto problem = checkKind (*found.key, value, *ctx.merged, path[0] == "materials"); problem.isNotEmpty())
            bad (problem);
        return;
    }

    if (found.isPrefix && isObj (value))
        return checkObject (value, path, shown, ctx, inZone);

    if (! found.isPrefix && isObj (value))
        return checkObject (value, path, shown, ctx, inZone);   // each unknown leaf, as it's spelled
    bad (found.isPrefix ? "isn't a set of values" : "isn't a known key");
}

/** The file with every key that doesn't check out left out, each one a problem. `parent` is what it merges onto. */
juce::var cleaned (const juce::var& file, const juce::var& parent, juce::StringArray& problems)
{
    if (! isObj (file))
        return emptyObject();
    const auto merged = merge (parent, file);
    std::vector<juce::String> bad;
    checkObject (file, {}, {}, { &merged, &problems, &bad }, false);
    auto out = clone (file);
    for (const auto& path : bad)
    {
        const auto keys = juce::StringArray::fromTokens (path, "", {});
        auto* object = out.getDynamicObject();
        for (int i = 0; object != nullptr && i < keys.size() - 1; ++i)
            object = object->getProperty (keys[i]).getDynamicObject();
        if (object != nullptr)
            object->removeProperty (keys[keys.size() - 1]);
    }
    return out;
}

//==============================================================================
// Format 1 files: migrated as they're read (theme-engine.md "Migration from format 1")

juce::var migrate (const juce::var& file)
{
    if (! isObj (file))
        return file;
    auto out = clone (file);

    if (const auto surfaces = out["surfaces"]; isObj (surfaces))
    {
        const auto alpha = [] (const char* colour, const juce::var& a)
        {
            return (double) a > 0.0 ? juce::var (juce::String (colour) + "@" + juce::String ((double) a)) : juce::var();
        };
        const auto material = [&] (const juce::var& s, bool raised)
        {
            auto m = emptyObject();
            juce::Array<juce::var> ends { s["top"], s["bottom"] };
            auto fill = emptyObject();
            fill.getDynamicObject()->setProperty ("linear", ends);
            m.getDynamicObject()->setProperty ("fill", fill);
            auto edge = emptyObject();
            const auto light = alpha ("#FFFFFF", s["highlight"]), dark = alpha ("#000000", s["shade"]);
            if (! (raised ? light : dark).isVoid()) edge.getDynamicObject()->setProperty ("top", raised ? light : dark);
            if (! (raised ? dark : light).isVoid()) edge.getDynamicObject()->setProperty ("bottom", raised ? dark : light);
            m.getDynamicObject()->setProperty ("edge", edge);
            return m;
        };

        auto materials = isObj (out["materials"]) ? out["materials"] : emptyObject();
        if (isObj (surfaces["raised"]) && get (out, "roles/surface.control").isVoid())
            setPath (out, "roles/surface.control", surfaces["raised"]["top"]);
        if (isObj (surfaces["raised"]))
        {
            materials.getDynamicObject()->setProperty ("raised", material (surfaces["raised"], true));
            materials.getDynamicObject()->setProperty ("knob", material (surfaces["raised"], true));
        }
        if (isObj (surfaces["pressed"])) materials.getDynamicObject()->setProperty ("active", material (surfaces["pressed"], false));
        if (isObj (surfaces["inset"]))
        {
            materials.getDynamicObject()->setProperty ("inset", material (surfaces["inset"], false));
            materials.getDynamicObject()->setProperty ("screen", material (surfaces["inset"], false));   // v1 drew readouts inset
        }
        out.getDynamicObject()->setProperty ("materials", materials);
        if (isObj (surfaces["strip"]))
            setPath (out, "zones/transport/materials/panel", material (surfaces["strip"], true));
        out.getDynamicObject()->removeProperty ("surfaces");   // raisedHover: hover is derived from raised now
    }

    if (const auto palette = get (out, "roles/track.palette"); ! palette.isVoid())
    {
        if (! out.hasProperty ("tracks"))
            out.getDynamicObject()->setProperty ("tracks", palette);
        removePath (out, "roles/track.palette");
    }
    removePath (out, "roles/browser.bg");   // the browser's background is its panel now
    removePath (out, "size/strip");         // the strips are sized by their panels now (11.13)

    for (auto [from, to] : { std::pair { "type/ui", "type/fonts/ui" }, { "type/readout", "type/fonts/readout" },
                             { "type/head", "type/fonts/head" }, { "type/list", "type/fonts/list" }, { "type/button", "type/fonts/button" },
                             { "adjust/font", "adjust/fonts/ui" }, { "adjust/headFont", "adjust/fonts/head" }, { "adjust/headScale", "adjust/sizes/head" } })
        if (const auto v = get (out, from); ! v.isVoid())
        {
            removePath (out, from);
            if (v != "theme" && get (out, to).isVoid())
                setPath (out, to, v);
        }
    return out;
}

//==============================================================================
// Light and Dark, and wells (theme-engine.md)

/** The other mode: every near-neutral colour (chroma ≤ 0.15, alpha ≥ 0.5) has its lightness inverted, keeping hue. */
juce::var flipped (const juce::var& v, const juce::String& key = {})
{
    if (key == "tracks" || key == "name")
        return v;
    if (v.isString())
    {
        const auto text = v.toString();
        const auto at = text.indexOfChar ('@');
        const auto hexPart = at > 0 ? text.substring (0, at) : text;
        const auto alpha = at > 0 ? text.substring (at + 1).getFloatValue() : 1.0f;
        const auto c = parseHex (hexPart);
        if (! c.has_value())
            return v;
        const auto mx = std::max ({ c->getFloatRed(), c->getFloatGreen(), c->getFloatBlue() });
        const auto mn = std::min ({ c->getFloatRed(), c->getFloatGreen(), c->getFloatBlue() });
        if (mx - mn > 0.15f || c->getFloatAlpha() * alpha < 0.5f)
            return v;
        const auto k = 1.0f - (mx + mn);   // lightness L moves to 1 − L
        const auto f = [&] (float x) { return juce::jlimit (0.0f, 1.0f, x + k); };
        const auto flippedColour = juce::Colour::fromFloatRGBA (f (c->getFloatRed()), f (c->getFloatGreen()), f (c->getFloatBlue()), c->getFloatAlpha());
        return hexOf (flippedColour) + (at > 0 ? text.substring (at) : juce::String());
    }
    if (auto* a = v.getArray())
    {
        juce::Array<juce::var> out;
        for (const auto& item : *a)
            out.add (flipped (item));
        return out;
    }
    if (auto* o = v.getDynamicObject())
    {
        auto out = emptyObject();
        for (const auto& p : o->getProperties())
            out.getDynamicObject()->setProperty (p.name, flipped (p.value, p.name.toString()));
        return out;
    }
    return v;
}

constexpr const char* wellRoles[] { "track.lane" };

//==============================================================================
// Resolving one zone's merged file into a Theme

struct AdjustValues
{
    juce::var raw;   // with defaults
    float num (const char* key, float fallback) const
    {
        const auto v = raw[key];
        return v.isDouble() || v.isInt() ? (float) (double) v : fallback;
    }
    juce::String str (const char* key, const char* fallback) const
    {
        return raw[key].isString() ? raw[key].toString() : juce::String (fallback);
    }
};

float number (const juce::var& v, float fallback)
{
    return v.isDouble() || v.isInt() || v.isInt64() ? (float) (double) v : fallback;
}

bool flag (const juce::var& v, bool fallback) { return v.isBool() ? (bool) v : fallback; }

class Finalizer
{
public:
    Finalizer (const juce::var& themeIn, Zone z, const juce::StringArray& userWellsIn, juce::StringArray& problemsIn)
        : T (themeIn), zone (z), userWells (userWellsIn), problems (problemsIn)
    {
        A.raw = isObj (T["adjust"]) ? T["adjust"] : emptyObject();
        scope.palette = &palette;
        scope.roles = &roles;
        palette = isObj (T["palette"]) ? T["palette"] : emptyObject();
        roles = isObj (T["roles"]) ? T["roles"] : emptyObject();
        scope.vibrance = A.num ("vibrance", 1.0f);
    }

    Theme run()
    {
        Theme t;
        t.name = T["name"].toString();
        t.zone = zone;
        t.dark = T["mode"].toString() != "light";

        // Background first: `backdrop` means about its base colour wherever a colour is checked.
        scope.backdrop = colour ("background/base", juce::Colour (0xff121315));
        readTokens (t);
        readWells (t);
        for (const auto& [name, value] : T["palette"].getDynamicObject() != nullptr ? T["palette"].getDynamicObject()->getProperties()
                                                                                   : juce::NamedValueSet())
            t.palette.emplace_back (name.toString(), colour ("palette/" + name.toString(), {}));
        readTracks (t);
        readType (t);
        readScale (t);
        readBackground (t);
        for (auto role : materialRoles)
            t.materials[(size_t) role] = material (materialVar (role, T["materials"][roleKey (role)]), juce::String ("materials/") + roleKey (role));
        t.parts = parts (T["parts"]);
        readElements (t);
        readIcons (t);
        readPost (t);
        readCables (t);
        t.gap = juce::roundToInt (number (get (T, "layout/gap"), 0.0f));
        nestCorners (t);
        return t;
    }

private:
    const juce::var& T;
    Zone zone;
    const juce::StringArray& userWells;
    juce::StringArray& problems;
    AdjustValues A;
    juce::var palette, roles;
    Scope scope;

    void problem (const juce::String& path, const juce::var& value, const juce::String& what)
    {
        problems.addIfNotAlreadyThere ((zone == Zone::window ? juce::String() : "zones." + juce::String (zoneKey (zone)) + ".")
                                       + displayPath (path) + " " + quoted (value) + " " + what);
    }

    juce::Colour colour (const juce::String& path, juce::Colour fallback)
    {
        const auto value = get (T, path);
        if (value.isVoid())
            return fallback;
        return colourOf (value, path, fallback);
    }

    juce::Colour colourOf (const juce::var& value, const juce::String& path, juce::Colour fallback)
    {
        juce::String p;
        if (const auto c = parseColour (value, scope, p))
            return c->approx();
        problem (path, value, p);
        return fallback;
    }

    /** `owner[key]`, or `fallback` when the key isn't there; a bad colour is a problem and reads as nothing. */
    ThemeColour materialColour (const juce::var& owner, const char* key, const char* fallback, const juce::String& path)
    {
        return materialColour (owner.hasProperty (key) ? owner[key] : juce::var (fallback), path).value_or (ThemeColour());
    }

    std::optional<ThemeColour> materialColour (const juce::var& value, const juce::String& path)
    {
        if (value.isVoid())
            return std::nullopt;
        auto s = scope;
        s.allowBackdrop = true;
        juce::String p;
        if (auto c = parseColour (value, s, p))
            return c;
        problem (path, value, p);
        return std::nullopt;
    }

    void readTokens (Theme& t)
    {
        for (const auto& token : tokens)
        {
            const auto value = get (T, token.path);
            if (value.isVoid())
                continue;
            std::visit (Overloads {
                [&] (juce::Colour* c) { *c = colourOf (value, token.path, *c); },
                [&] (float* f)        { *f = number (value, *f); },
                [&] (int* i)          { *i = juce::roundToInt (number (value, (float) *i)); },
                [&] (FontFamily* f)   { if (auto found = findFont (value.toString())) *f = *found; },
                [&] (TitleBar* b)     { *b = value == "light" ? TitleBar::light : TitleBar::dark; } }, token.field (t));
        }
    }

    /** Wells follow their panel: a theme's solid near-neutral lane becomes the black or white tint that gives that
        colour over this zone's `surface`, so under glass or a see-through panel it's see-through too. */
    void readWells (Theme& t)
    {
        const auto tint = [] (juce::Colour c, juce::Colour base)
        {
            const auto avg = [] (juce::Colour x) { return (x.getRed() + x.getGreen() + x.getBlue()) / 3.0f; };
            const auto spread = std::max ({ c.getRed(), c.getGreen(), c.getBlue() }) - std::min ({ c.getRed(), c.getGreen(), c.getBlue() });
            if (! c.isOpaque() || ! base.isOpaque() || spread > 38)
                return c;
            const auto v = avg (c), b = avg (base);
            const auto a = v < b ? 1.0f - v / std::max (1.0f, b) : (v - b) / std::max (1.0f, 255.0f - b);
            return (v < b ? juce::Colours::black : juce::Colours::white).withAlpha (juce::jlimit (0.0f, 1.0f, a));
        };
        if (! userWells.contains ("track.lane"))
            t.roles.trackLane = tint (t.roles.trackLane, t.roles.surface);
    }

    std::optional<FontFamily> findFont (const juce::String& names)
    {
        for (const auto& family : juce::StringArray::fromTokens (names, ",", "'\""))
            if (auto found = fonts::find (family.trim().unquoted()))
                return found;
        return std::nullopt;
    }

    void readTracks (Theme& t)
    {
        const auto range = T["trackRange"];
        if (isObj (range))
        {
            const auto n = juce::jlimit (2, 12, juce::roundToInt (number (range["count"], 6)));
            const auto hue = number (range["hue"], 0), span = number (range["span"], 300);
            const auto sat = number (range["sat"], 0.75f), light = number (range["light"], 0.6f);
            for (int i = 0; i < n; ++i)
            {
                const auto h = std::fmod (hue + span * (n == 1 ? 0.5f : (float) i / (float) (n - 1)), 360.0f);
                t.trackPalette.push_back (juce::Colour::fromHSL (h / 360.0f, sat, light, 1.0f));
            }
            if (const auto seed = number (range["shuffle"], 0); seed > 0)
            {
                juce::Random random ((juce::int64) seed);
                for (int i = n - 1; i > 0; --i)
                    std::swap (t.trackPalette[(size_t) i], t.trackPalette[(size_t) random.nextInt (i + 1)]);
            }
            return;
        }
        if (auto* list = T["tracks"].getArray())
            for (const auto& c : *list)
                t.trackPalette.push_back (colourOf (c, "tracks", juce::Colours::grey));
        if (t.trackPalette.empty())
            t.trackPalette.push_back (t.roles.trackAudio);
    }

    void readType (Theme& t)
    {
        auto& type = t.type;
        // A theme's body size scales the other sizes with it; then the Text setting scales them all.
        auto k = A.num ("text", 1.0f);
        if (const auto size = get (T, "type/size"); ! size.isVoid() && type.sizes.body > 0)
            k *= number (size, type.sizes.body) / type.sizes.body;
        for (auto* size : { &type.sizes.small, &type.sizes.body, &type.sizes.label, &type.sizes.title })
            *size *= k;

        const auto theCase = get (T, "type/case").toString();
        type.uppercase = theCase == "uppercase";
        type.lowercase = theCase == "lowercase";
        type.tracking = number (get (T, "type/tracking"), 0.0f);

        // Your pick wins; else the theme's; headings, lists and buttons follow the main font when neither names one.
        const auto mine = [&] (const char* slot) { const auto v = get (A.raw, juce::String ("fonts/") + slot); return v.isString() && v != "theme" ? v.toString() : juce::String(); };
        const auto themes = [&] (const char* slot) { return get (T, juce::String ("type/fonts/") + slot).toString(); };
        if (auto f = findFont (mine ("ui")); f && mine ("ui").isNotEmpty()) type.fonts.ui = *f;
        if (auto f = findFont (mine ("num")); f && mine ("num").isNotEmpty()) type.fonts.readout = *f;
        const auto follow = [&] (FontFamily& slotFont, const char* slot)
        {
            const auto name = mine (slot).isNotEmpty() ? mine (slot) : themes (slot);
            if (auto f = name.isNotEmpty() ? findFont (name) : std::nullopt)
                slotFont = *f;
            else
                slotFont = type.fonts.ui;
        };
        follow (type.fonts.head, "head");
        follow (type.fonts.list, "list");
        follow (type.fonts.button, "button");

        const auto scale = [&] (const char* slot) { return juce::jlimit (0.6f, 2.4f, number (get (A.raw, juce::String ("sizes/") + slot), 1.0f)); };
        type.scale.ui = scale ("ui");
        type.scale.head = scale ("head");
        type.scale.list = scale ("list");
        type.scale.num = scale ("num");
        type.scale.button = scale ("button");
    }

    void readScale (Theme& t)
    {
        const auto k = A.num ("space", 1.0f);
        if (k == 1.0f || zone == Zone::settings)   // Settings keeps its spacing, so a dense theme can't crush it (DRAFT)
            return;
        for (auto* v : { &t.space.xxs, &t.space.xs, &t.space.s, &t.space.m, &t.space.l, &t.space.xl, &t.space.xxl, &t.size.row, &t.size.track })
            *v = juce::roundToInt ((float) *v * k);
    }

    void readBackground (Theme& t)
    {
        auto& bg = t.background;
        const auto B = T["background"];
        const auto kind = B["kind"].toString();
        bg.kind = kind == "gradient" ? Background::Kind::gradient : kind == "freeform" ? Background::Kind::freeform : Background::Kind::solid;
        bg.base = scope.backdrop.withAlpha (1.0f);
        bg.grain = number (B["grain"], 0.0f);
        bg.motion = number (B["motion"], 0.0f);
        bg.spread = number (B["spread"], 0.25f);
        bg.gradientAngle = number (get (B, "gradient/angle"), 180.0f);
        if (auto* stops = get (B, "gradient/stops").getArray())
            for (const auto& s : *stops)
                bg.stops.push_back ({ colourOf (s["color"], "background/gradient/stops", bg.base), number (s["at"], 0.0f) });
        std::sort (bg.stops.begin(), bg.stops.end(), [] (auto& a, auto& b) { return a.at < b.at; });
        if (bg.stops.size() < 2)
            bg.stops = { { bg.base, 0.0f }, { bg.base, 1.0f } };

        if (auto* lights = B["lights"].getArray(); lights != nullptr && ! lights->isEmpty())
        {
            for (const auto& l : *lights)
                bg.lights.push_back ({ number (l["x"], 0.5f), number (l["y"], 0.5f), number (l["r"], 0.5f), number (l["a"], 0.5f),
                                       colourOf (l["color"], "background/lights", t.roles.accent), (bool) l["light"] });
        }
        else if (bg.kind == Background::Kind::freeform)
        {
            // Freeform with no points: three drawn from the accent.
            const auto a = t.roles.accent;
            bg.lights = { { 0.15f, 0.15f, 0.7f, 0.45f, a },
                          { 0.85f, 0.85f, 0.7f, 0.4f, a.withRotatedHue (0.15f) },
                          { 0.7f, 0.2f, 0.5f, 0.35f, a.withRotatedHue (-0.15f) } };
        }
        t.lightAngle = number (get (T, "light/angle"), 0.0f);
    }

    /** The material as a file value with Borders, Decals and the boosts applied (theme-engine.md "Adjust"). */
    juce::var materialVar (MaterialRole role, const juce::var& own)
    {
        auto m = isObj (own) ? clone (own) : clone (T["materials"]["panel"]);
        if (! isObj (m))
            m = emptyObject();
        auto* o = m.getDynamicObject();

        if (role == MaterialRole::panel || role == MaterialRole::card)
        {
            if (const auto border = A.str ("border", "theme"); border != "theme")
            {
                if (border == "none")
                    o->setProperty ("stroke", juce::var());
                else
                {
                    auto stroke = emptyObject();
                    stroke.getDynamicObject()->setProperty ("width", border == "corners" ? 2 : 1);
                    stroke.getDynamicObject()->setProperty ("color", m["stroke"]["color"].isString() ? m["stroke"]["color"] : juce::var ("edge"));
                    stroke.getDynamicObject()->setProperty ("style", border == "corners" ? "corners" : "full");
                    stroke.getDynamicObject()->setProperty ("length", 12);
                    o->setProperty ("stroke", stroke);
                }
            }
            if (isObj (m["stroke"]))
            {
                auto stroke = clone (m["stroke"]);
                if (A.raw.hasProperty ("borderWidth"))   stroke.getDynamicObject()->setProperty ("width", A.raw["borderWidth"]);
                if (A.raw.hasProperty ("borderColor"))   stroke.getDynamicObject()->setProperty ("color", A.raw["borderColor"]);
                if (A.raw.hasProperty ("cornerLength"))  stroke.getDynamicObject()->setProperty ("length", A.raw["cornerLength"]);
                o->setProperty ("stroke", stroke);
            }
            if (const auto decals = A.str ("decals", "theme"); decals != "theme")
            {
                if (decals == "none")
                    o->setProperty ("decals", juce::var());
                else
                {
                    auto d = emptyObject();
                    d.getDynamicObject()->setProperty ("kind", decals);
                    d.getDynamicObject()->setProperty ("size", decals == "screws" ? 7 : 9);
                    d.getDynamicObject()->setProperty ("width", 1.5);
                    d.getDynamicObject()->setProperty ("color", "text.faint");
                    d.getDynamicObject()->setProperty ("inset", decals == "screws" ? 5 : 3);
                    o->setProperty ("decals", d);
                }
            }
            if (isObj (m["decals"]))
            {
                auto d = clone (m["decals"]);
                if (A.raw.hasProperty ("decalSize"))   d.getDynamicObject()->setProperty ("size", A.raw["decalSize"]);
                if (A.raw.hasProperty ("decalColor"))  d.getDynamicObject()->setProperty ("color", A.raw["decalColor"]);
                o->setProperty ("decals", d);
            }
        }

        // Above 100%, Shadows, Glow and Edge light add their effect where a material has none, so they always do something.
        const auto boost = boosts()[roleKey (role)];
        const auto fillColour = m["fill"].isString() && m["fill"] != "glass" && m["fill"] != "none" ? m["fill"] : juce::var ("accent");
        if (const auto k = A.num ("glow", 1.0f); k > 1.0f && ! (isObj (m["glow"]) && number (m["glow"]["strength"], 0) > 0) && isObj (boost["glow"]))
        {
            auto g = clone (boost["glow"]);
            if (g["color"] == "fill")
                g.getDynamicObject()->setProperty ("color", fillColour);
            g.getDynamicObject()->setProperty ("boost", k - 1.0f);
            o->setProperty ("glow", g);
        }
        if (const auto k = A.num ("shadow", 1.0f); k > 1.0f && ! isObj (m["shadow"]) && isObj (boost["shadow"]))
        {
            auto s = clone (boost["shadow"]);
            s.getDynamicObject()->setProperty ("boost", k - 1.0f);
            o->setProperty ("shadow", s);
        }
        if (const auto k = A.num ("edge", 1.0f); k > 1.0f && ! isObj (m["edge"]) && isObj (boost["edge"]))
        {
            auto e = clone (boost["edge"]);
            e.getDynamicObject()->setProperty ("boost", k - 1.0f);
            o->setProperty ("edge", e);
        }
        return m;
    }

    Fill fill (const juce::var& f, const juce::String& path)
    {
        Fill out;
        const auto list = [&] (const juce::var& a)
        {
            if (auto* arr = a.getArray())
                for (const auto& c : *arr)
                    if (auto tc = materialColour (c, path))
                        out.colours.push_back (*tc);
        };
        if (f.isString())
        {
            if (f == "glass")
                out.kind = Fill::Kind::glass;
            else if (f != "none")
                if (auto c = materialColour (f, path))
                {
                    out.kind = Fill::Kind::solid;
                    out.colours.push_back (*c);
                }
        }
        else if (f.hasProperty ("linear"))
        {
            out.kind = Fill::Kind::linear;
            list (f["linear"]);
            out.angle = number (f["angle"], 180.0f);
        }
        else if (f.hasProperty ("radial"))
        {
            out.kind = Fill::Kind::radial;
            list (f["radial"]);
            const auto at = juce::StringArray::fromTokens (f["at"].toString().removeCharacters ("%"), " ", {});
            if (at.size() == 2)
                out.at = { at[0].getFloatValue() / 100.0f, at[1].getFloatValue() / 100.0f };
        }
        else if (f.hasProperty ("mesh"))
        {
            out.kind = Fill::Kind::mesh;
            out.base = materialColour (f, "base", "surface", path);
            if (auto* blobs = f["mesh"].getArray())
                for (const auto& b : *blobs)
                    out.mesh.push_back ({ number (b["x"], 0.5f), number (b["y"], 0.5f), number (b["r"], 0.5f), number (b["a"], 1.0f),
                                          materialColour (b["color"], path).value_or (ThemeColour()) });
        }
        if ((out.kind == Fill::Kind::linear || out.kind == Fill::Kind::radial) && out.colours.size() < 2)
            out.kind = out.colours.empty() ? Fill::Kind::none : Fill::Kind::solid;
        return out;
    }

    Material material (const juce::var& m, const juce::String& path)
    {
        Material out;
        out.fill = fill (m["fill"], path + "/fill");
        out.opacity = number (m["opacity"], 1.0f);
        if (const auto g = m["glass"]; isObj (g))
        {
            out.glass.blur = number (g["blur"], 20.0f) * A.num ("blur", 1.0f);
            out.glass.reflection = number (g["reflection"], 0.0f);
            out.glass.saturate = number (g["saturate"], 1.0f);
            out.glass.tint = materialColour (g, "tint", "surface@0.5", path + "/glass/tint");
        }
        else
        {
            out.glass.tint = materialColour ("surface@0.5", path).value_or (ThemeColour());
        }
        out.reflection = number (m["reflection"], 0.0f);

        if (const auto s = m["stroke"]; isObj (s) && number (s["width"], 1.0f) > 0.0f)
            out.stroke = Material::Stroke { number (s["width"], 1.0f), materialColour (s, "color", "edge", path),
                                            s["style"] == "corners", number (s["length"], 8.0f) };

        if (const auto e = m["edge"]; isObj (e))
        {
            Material::Edge edge;
            edge.top = materialColour (e["top"], path + "/edge/top");
            edge.bottom = materialColour (e["bottom"], path + "/edge/bottom");
            edge.width = A.raw.hasProperty ("edgeWidth") ? A.num ("edgeWidth", 1.0f) : number (e["width"], 1.0f);
            edge.soft = number (e["soft"], 0.0f);
            edge.strength = e.hasProperty ("boost") ? number (e["boost"], 0.0f) : A.num ("edge", 1.0f);
            if ((edge.top || edge.bottom) && edge.strength > 0.0f)
                out.edge = edge;
        }

        const auto depth = [&] (const juce::var& d, float k, const juce::String& where) -> std::optional<Material::Depth>
        {
            if (! isObj (d) || ! d["kind"].isString())
                return std::nullopt;
            Material::Depth out;
            const auto kind = d["kind"].toString();
            using DK = Material::Depth::Kind;
            out.kind = kind == "soft" ? DK::soft : kind == "inset" ? DK::inset : kind == "bevel" ? DK::bevel : kind == "bevelIn" ? DK::bevelIn : DK::drop;
            out.size = number (d["size"], kind.startsWith ("bevel") ? 2.0f : 8.0f);
            out.offset = number (d["offset"], 3.0f);
            out.strength = d.hasProperty ("boost") ? number (d["boost"], 0.0f) : k * number (d["strength"], 1.0f);
            out.colour = materialColour (d, "color", "#000000@0.4", where);
            out.light = materialColour (d, "light", "#FFFFFF@0.5", where);
            out.dark = materialColour (d, "dark", "#000000@0.45", where);
            if (out.strength <= 0.0f)
                return std::nullopt;
            return out;
        };
        out.shadow = depth (m["shadow"], A.num ("shadow", 1.0f), path + "/shadow");
        out.inner = depth (m["inner"], A.num ("inner", 1.0f), path + "/inner");

        if (const auto g = m["glow"]; isObj (g) && number (g["strength"], 0.0f) > 0.0f)
        {
            Material::Glow glow;
            glow.size = number (g["size"], 12.0f);
            glow.strength = number (g["strength"], 0.0f);
            glow.k = g.hasProperty ("boost") ? number (g["boost"], 0.0f) : A.num ("glow", 1.0f);
            glow.colour = materialColour (g, "color", "accent", path + "/glow/color");
            if (glow.k > 0.0f)
                out.glow = glow;
        }

        if (const auto d = m["decals"]; isObj (d) && d["kind"].isString())
        {
            Material::Decals decals;
            decals.kind = d["kind"].toString();
            decals.size = number (d["size"], 8.0f);
            decals.width = number (d["width"], 1.0f);
            decals.inset = number (d["inset"], 0.0f);
            decals.colour = materialColour (d, "color", "text.faint", path + "/decals/color");
            if (decals.kind == "path")
            {
                const auto data = d["path"].toString();
                decals.path = data.startsWith ("juce:") ? [&] { juce::Path p; p.restoreFromString (data.substring (5)); return p; }()
                                                        : juce::Drawable::parseSVGPath (data);
            }
            out.decals = decals;
        }

        out.grain = number (m["grain"], 0.0f);
        out.padding = number (m["padding"], 0.0f);
        if (! m["text"].isVoid())
        {
            juce::String p;
            if (auto lc = parseLine (m["text"], scope, p))
                out.text = lc;
            else
                problem (path + "/text", m["text"], p);
        }
        const auto radius = number (m["radius"], 0.0f);
        out.fullyRound = radius >= 999.0f;
        out.radius = out.fullyRound ? 0.0f : radius * A.num ("radius", 1.0f);
        out.nested = m["radius"] == "nest";
        out.pixel = m["shape"] == "pixel";
        return out;
    }

    Parts parts (const juce::var& P)
    {
        Parts out;
        const auto clip = P["clip"];
        out.clip.trackColour = clip["colour"] != "role";
        out.clip.fill = number (clip["fill"], out.clip.fill);
        if (! clip["wave"].isVoid())
        {
            juce::String p;
            if (auto lc = parseLine (clip["wave"], scope, p))
                out.clip.wave = *lc;
            else
                problem ("parts/clip/wave", clip["wave"], p);
        }
        out.clip.radius = number (clip["radius"], out.clip.radius) * A.num ("radius", 1.0f);
        out.clip.outline = number (clip["outline"], 0.0f);
        out.clip.start = number (clip["start"], 0.0f);
        out.clip.repeat = number (clip["repeat"], out.clip.repeat);
        out.clip.glow = number (clip["glow"], 0.0f);

        const auto mark = get (P, "track/mark");
        out.track.mark.show = flag (mark["show"], true);
        using Shape = Parts::Track::Mark::Shape;
        out.track.mark.shape = mark["shape"] == "dot" ? Shape::dot : mark["shape"] == "wash" ? Shape::wash : Shape::bar;
        out.track.mark.wash = number (mark["wash"], out.track.mark.wash);
        out.track.mark.trackColour = mark["colour"] != "type";
        out.track.mark.width = number (mark["width"], out.track.mark.width);
        out.track.mark.radius = number (mark["radius"], 0.0f);
        out.track.mark.inset = number (mark["inset"], 0.0f);
        out.track.mark.glow = number (mark["glow"], 0.0f);
        out.track.lane = number (get (P, "track/lane"), 0.0f);
        out.track.laneColour = get (P, "track/laneColour") != "highlight";

        out.meter.width = number (get (P, "meter/width"), out.meter.width);
        out.meter.radius = number (get (P, "meter/radius"), 0.0f);
        out.meter.glow = number (get (P, "meter/glow"), 0.0f);
        out.playhead.width = number (get (P, "playhead/width"), 1.0f);
        out.playhead.glow = number (get (P, "playhead/glow"), 0.0f);
        out.handle.size = number (get (P, "handle/size"), 0.0f);
        out.handle.glow = number (get (P, "handle/glow"), 0.0f);
        out.icon = { number (get (P, "icon/weight"), out.icon.weight), flag (get (P, "icon/letters"), false), get (P, "icon/fold") != "chevron",
                     number (get (P, "icon/foldSize"), 1.0f) };
        out.knobArc.show = flag (get (P, "knobArc/show"), true);
        out.knobArc.width = number (get (P, "knobArc/width"), out.knobArc.width);

        const auto role = [&] (const juce::var& v, MaterialRole fallback)
        {
            for (auto r : materialRoles)
                if (v.toString() == roleKey (r))
                    return r;
            return fallback;
        };
        const auto colour = [&] (const char* path) -> std::optional<juce::Colour>
        {
            juce::String p;
            if (get (P, path).isVoid())
                return {};
            if (const auto c = parseColour (get (P, path), scope, p))
                return c->approx();
            problem (juce::String ("parts/") + path, get (P, path), p);   // and it stays unset
            return {};
        };
        out.header = { role (get (P, "header/material"), out.header.material), flag (get (P, "header/divider"), true) };
        out.ruler = { role (get (P, "ruler/material"), out.ruler.material), flag (get (P, "ruler/ticks"), true) };
        out.selection = { number (get (P, "selection/width"), 1.0f), number (get (P, "selection/glow"), 0.0f), colour ("selection/color") };
        out.scrollbar = { number (get (P, "scrollbar/width"), 0.0f), number (get (P, "scrollbar/radius"), -1.0f), colour ("scrollbar/color") };
        out.fader = { role (get (P, "fader/track"), out.fader.track), number (get (P, "fader/width"), 0.0f) };
        out.tab = { role (get (P, "tab/back"), out.tab.back), flag (get (P, "tab/outline"), true), number (get (P, "tab/focus"), out.tab.focus) };
        out.curve = { number (get (P, "curve/width"), out.curve.width), number (get (P, "curve/point"), 0.0f), number (get (P, "curve/fill"), 0.0f), number (get (P, "curve/glow"), 0.0f) };
        out.drop = { number (get (P, "drop/faint"), out.drop.faint), number (get (P, "drop/lit"), out.drop.lit), number (get (P, "drop/wash"), out.drop.wash),
                     number (get (P, "drop/width"), out.drop.width), colour ("drop/color") };
        // The float's shadow follows the Shadows setting, as every other shadow does.
        out.floating = { colour ("float/outline"), number (get (P, "float/shadow"), out.floating.shadow),
                         number (get (P, "float/offset"), out.floating.offset),
                         juce::jlimit (0.0f, 1.0f, number (get (P, "float/darkness"), out.floating.darkness) * A.num ("shadow", 1.0f)) };

        // Detail: Bare, Clean, Normal, Detailed, Cockpit. A part's own key wins.
        struct Level { int grid, ticks, screen; bool dividers; };
        constexpr Level levels[] { { 0, 0, 0, false }, { 1, 0, 0, false }, { 2, 0, 0, false }, { 3, 6, 4, true }, { 4, 12, 8, true } };
        const auto detail = juce::jlimit (0, 4, juce::roundToInt (A.num ("detail", 2.0f)));
        const auto& level = levels[detail];
        out.gridLines = juce::roundToInt (number (get (P, "grid/lines"), (float) level.grid));
        out.meter.ticks = juce::roundToInt (number (get (P, "meter/ticks"), (float) level.ticks));
        out.screenGrid = juce::roundToInt (number (get (P, "screen/grid"), (float) level.screen));
        out.screenGuides = flag (get (P, "screen/guides"), detail >= 2);
        out.listDividers = flag (get (P, "list/dividers"), level.dividers);
        return out;
    }

    /** Corners worked out from the panel's. Docked panels (gap 0) are square themselves and pass their corner on. */
    static void nestCorners (Theme& t)
    {
        const auto& panel = t.material (MaterialRole::panel);
        const auto holder = panel.fullyRound ? 40.0f : panel.radius;
        t.nestedCorner = t.gap > 0 ? nest (holder, (float) containerInset (t, panel)) : holder;
        for (auto& m : t.materials)
            if (m.nested)
                m.radius = t.nestedCorner;
        for (auto& [name, m] : t.elementMaterials)
            if (m.nested)
                m.radius = t.nestedCorner;
    }

    void readElements (Theme& t)
    {
        const auto E = T["elements"];
        if (! isObj (E))
            return;
        for (const auto& e : E.getDynamicObject()->getProperties())
        {
            if (e.name.toString().endsWith ("@active"))   // a part's own look while it's on (look::paint)
            {
                t.elementMaterials[e.name.toString()] = material (e.value, "elements/" + e.name.toString());
                continue;
            }
            const auto* element = findElement (e.name.toString());
            if (element == nullptr || ! isObj (e.value))
                continue;
            if (element->role.has_value())
            {
                const auto role = *element->role;
                const auto apply = [&] (MaterialRole r, const juce::String& key)
                {
                    auto wrapped = emptyObject();
                    wrapped.getDynamicObject()->setProperty ("m", isObj (T["materials"][roleKey (r)]) ? T["materials"][roleKey (r)] : T["materials"]["panel"]);
                    auto over = emptyObject();
                    over.getDynamicObject()->setProperty ("m", e.value);
                    auto m = mergeMaterials (wrapped, over)["m"];
                    t.elementMaterials[key] = material (materialVar (r, m), "elements/" + e.name.toString());
                };
                apply (role, e.name.toString());
                if (role == MaterialRole::raised && ! E.hasProperty ((e.name.toString() + "@active").toRawUTF8()))
                    apply (MaterialRole::active, e.name.toString() + "@active");
            }
            else
            {
                auto partVar = clone (T["parts"]);
                if (! isObj (partVar))
                    partVar = emptyObject();
                partVar.getDynamicObject()->setProperty (element->part, merge (partVar[element->part], e.value));
                t.elementParts[e.name.toString()] = parts (partVar);
                if (isObj (e.value["surface"]))   // a header, a ruler, the open tab: a surface of its own (look::paint)
                    t.elementMaterials[e.name.toString()] = material (e.value["surface"], "elements/" + e.name.toString());
            }
        }
    }

    /** `icons`: a theme's own drawings, SVG path data in a 16-unit box. */
    void readIcons (Theme& t)
    {
        const auto own = T["icons"];
        if (! isObj (own))
            return;
        for (const auto& i : own.getDynamicObject()->getProperties())
        {
            const auto text = i.value.toString();
            const auto filled = text.startsWith ("fill:");
            auto path = juce::Drawable::parseSVGPath (filled ? text.substring (5) : text);
            path.applyTransform (juce::AffineTransform::scale (1.0f / 16.0f));
            if (path.isEmpty())
            {
                if (zone == Zone::window)   // the same drawings in every panel: said once
                    problem ("icons/" + i.name.toString(), i.value, "isn't an SVG path");
                continue;
            }
            if (! iconNames().contains (i.name.toString()))
            {
                if (zone == Zone::window)   // the same drawings in every panel: said once
                    problem ("icons/" + i.name.toString(), i.value, "isn't for an icon there is");
                continue;
            }
            Icon icon;
            (filled ? icon.solid : icon.line) = path;
            t.icons[i.name.toString()] = icon;
        }
    }

    void readPost (Theme& t)
    {
        const auto P = T["post"];
        auto& post = t.post;
        post.pixel = juce::roundToInt (number (P["pixel"], 0.0f));
        post.dither = number (P["dither"], 0.0f);
        post.ditherMono = P["ditherMono"].isBool() && (bool) P["ditherMono"];
        post.scanlines = number (P["scanlines"], 0.0f);
        post.bloom = number (P["bloom"], 0.0f);
        if (P["bloomColor"].isString())
            post.bloomColour = colourOf (P["bloomColor"], "post/bloomColor", juce::Colours::white);
        if (P["tint"].isString())
            post.tint = colourOf (P["tint"], "post/tint", juce::Colours::white);
        if (auto* on = P["on"].getDynamicObject())
            for (const auto& e : on->getProperties())
                for (auto effect : { PE::pixel, PE::dither, PE::tint, PE::bloom, PE::scanlines })
                    if (e.name.toString() == effectKey (effect))
                    {
                        std::vector<PK> kinds;
                        if (auto* list = e.value.getArray())
                            for (const auto& k : *list)
                                for (auto kind : effectCan.at (effect))
                                    if (k.toString() == kindKey (kind))
                                        kinds.push_back (kind);
                        post.on[effect] = kinds;
                    }
    }

    void readCables (Theme& t)
    {
        const auto C = T["cables"];
        const auto style = C["style"].toString();
        t.cables.style = style == "curve" ? Cables::Style::curve : style == "straight" ? Cables::Style::straight : Cables::Style::none;
        t.cables.width = number (C["width"], 2.0f);
        t.cables.glow = number (C["glow"], 0.0f);
        t.cables.sag = number (C["sag"], 30.0f);
        if (auto* colours = C["colors"].getArray())
            for (const auto& c : *colours)
                t.cables.colours.push_back (colourOf (c, "cables/colors", t.roles.accent));
        if (t.cables.colours.empty())
            t.cables.colours.push_back (t.roles.accent);
    }
};

//==============================================================================
// Looks and decal files

void applyLook (juce::var& T, const juce::String& name, juce::StringArray& problems)
{
    const auto look = lookJson (name);
    if (! isObj (look))
    {
        problems.addIfNotAlreadyThere ("adjust.look \"" + name + "\" isn't a look");
        return;
    }
    // A look replaces whole materials.
    auto materials = isObj (T["materials"]) ? clone (T["materials"]) : emptyObject();
    if (auto* m = look["materials"].getDynamicObject())
        for (const auto& p : m->getProperties())
            materials.getDynamicObject()->setProperty (p.name, clone (p.value));
    T.getDynamicObject()->setProperty ("materials", materials);
    if (isObj (look["roles"]))
        T.getDynamicObject()->setProperty ("roles", merge (T["roles"], look["roles"]));
    if (isObj (look["post"]))
        T.getDynamicObject()->setProperty ("post", merge (T["post"], look["post"]));
}

/** `"path": "file:corner.svg"` decals, read from beside the theme and kept as path data. */
void loadDecalFiles (juce::var& v, const juce::File& folder, juce::StringArray& problems, const juce::String& path = {})
{
    if (auto* o = v.getDynamicObject())
    {
        for (auto& p : o->getProperties())
        {
            const auto childPath = path.isEmpty() ? p.name.toString() : path + "/" + p.name.toString();
            if (p.name.toString() == "path" && p.value.toString().startsWith ("file:"))
            {
                const auto file = folder.getChildFile (p.value.toString().substring (5).trim());
                auto drawable = file.existsAsFile() ? juce::Drawable::createFromSVGFile (file) : nullptr;
                if (drawable == nullptr)
                {
                    problems.add (displayPath (childPath) + " " + quoted (p.value) + " isn't an SVG file beside the theme");
                    o->setProperty (p.name, "");
                    continue;
                }
                auto outline = drawable->getOutlineAsPath();
                const auto box = drawable->getDrawableBounds();
                outline.applyTransform (juce::AffineTransform::fromTargetPoints (box.getTopLeft(), {}, box.getTopRight(), { 16.0f, 0.0f },
                                                                                 box.getBottomLeft(), { 0.0f, 16.0f }));
                o->setProperty (p.name, "juce:" + outline.toString());
            }
            else
            {
                loadDecalFiles (*o->getProperties().getVarPointer (p.name), folder, problems, childPath);
            }
        }
    }
}
} // namespace

//==============================================================================

const Material& Theme::material (MaterialRole role, const juce::String& element) const
{
    if (element.isNotEmpty())
        if (const auto found = elementMaterials.find (role == MaterialRole::active ? element + "@active" : element); found != elementMaterials.end())
            return found->second;
    return materials[(size_t) role];
}

const Parts& Theme::partsOf (const juce::String& element) const
{
    const auto found = elementParts.find (element);
    return found != elementParts.end() ? found->second : parts;
}

juce::Font Theme::font (TextStyle style) const
{
    const auto make = [&] (const FontFamily& f, float size, float k, bool strong)
    {
        auto font = makeFont (f, size * k, strong);
        return type.tracking != 0.0f ? font.withExtraKerningFactor (type.tracking) : font;
    };
    switch (style)
    {
        case TextStyle::small:   return make (type.fonts.ui, type.sizes.small, type.scale.ui, false);
        case TextStyle::label:   return make (type.fonts.ui, type.sizes.label, type.scale.ui, false);
        case TextStyle::title:   return make (type.fonts.head, type.sizes.title, type.scale.head, true);
        case TextStyle::strong:  return make (type.fonts.ui, type.sizes.body, type.scale.ui, true);
        case TextStyle::readout: return make (type.fonts.readout, type.sizes.body, type.scale.num, false);
        case TextStyle::list:    return make (type.fonts.list, type.sizes.body, type.scale.list, false);
        case TextStyle::button:  return make (type.fonts.button, type.sizes.body, type.scale.button, false);
        case TextStyle::body:    break;
    }
    return make (type.fonts.ui, type.sizes.body, type.scale.ui, false);
}

const Theme& ResolvedTheme::zone (Zone z) const
{
    for (size_t i = 0; i < themedZones.size(); ++i)
        if (themedZones[i] == z)
            return zones[i];
    return theme;
}

juce::StringArray lookNames()
{
    return looks();
}

namespace
{
struct OldMerge : MergedTheme { juce::StringArray wells; std::array<juce::StringArray, themedZones.size()> zoneWells; juce::var merged; };

OldMerge mergeChain (const std::vector<ThemeFile>& chain, const juce::var& draftIn)
{
    OldMerge result;
    auto& problems = result.problems;

    // 1. The presets (shipped files), root first; each merges onto its parent, whose variants are dropped. The user's
    //    files gather with the draft into one overlay: your edits, re-applied in every zone.
    juce::var base = emptyObject(), userFiles = emptyObject(), userVariant;
    for (const auto& file : chain)
    {
        auto json = migrate (file.json);
        if (&file == &chain.front())
            for (auto [role, fallback] : { std::pair { "surface", "surface.strip" }, { "surface.card", "surface.panel" },
                                           { "surface.control", "surface.panel" }, { "knob.track", "surface.field" } })
                if (get (json, juce::String ("roles/") + role).isVoid())   // format 1 roots: the new roles from the old
                    setPath (json, juce::String ("roles/") + role, fallback);
        if (file.folder != juce::File())
            loadDecalFiles (json, file.folder, problems);
        if (file.shipped)
        {
            auto parent = without (base, { "variants" });
            base = merge (parent, cleaned (json, parent, problems));
        }
        else
        {
            const auto merged = merge (base, userFiles);
            userFiles = merge (userFiles, cleaned (without (json, { "extends" }), merged, problems), true);
        }
    }
    const auto draft = migrate (draftIn);
    auto u = merge (userFiles, cleaned (draft, merge (base, userFiles), problems), true);
    u = without (u, { "extends", "name" });

    // 2. The variant (Light or Dark) the theme declares, if you picked one.
    const auto variant = u["variant"].toString();
    if (variant.isNotEmpty())
    {
        if (const auto v = get (base, "variants/" + variant); isObj (v))
            base = merge (base, v);
        else
            problems.add ("variant \"" + variant + "\" isn't a mode this theme has");
    }
    u = without (u, { "variant" });
    base = without (base, { "variants" });

    // Light and Dark on every theme: the theme's own values flip before the look and your edits.
    const auto flip = get (u, "adjust/flip");
    if (flip.isBool() ? (bool) flip : get (base, "adjust/flip").isBool() && (bool) get (base, "adjust/flip"))
    {
        auto name = base["name"];
        base = flipped (base);
        base.getDynamicObject()->setProperty ("mode", base["mode"] == "light" ? "dark" : "light");
        setPath (base, "window/titleBar", get (base, "window/titleBar") == "light" ? "dark" : "light");
        base.getDynamicObject()->setProperty ("name", name);
    }

    // 3. The look, then your edits.
    const auto look = get (u, "adjust/look").isString() ? get (u, "adjust/look").toString() : get (base, "adjust/look").toString();
    if (look.isNotEmpty() && look != "theme")
        applyLook (base, look, problems);
    const auto presetZones = isObj (base["zones"]) ? clone (base["zones"]) : emptyObject();
    auto T = merge (base, u);

    juce::StringArray userWells;
    for (auto* w : wellRoles)   // a lane you changed (a whole theme saved as yours repeats the preset's: not a change)
        if (const auto mine = get (u, juce::String ("roles/") + w); ! mine.isVoid() && mine != get (base, juce::String ("roles/") + w))
            userWells.add (w);

    const auto windowTheme = without (T, { "zones", "variants" });
    result.merged = without (T, { "variants" });
    result.window = windowTheme;
    result.wells = userWells;

    // 4. Each zone: the window theme, the zone's look, the preset's zone, your window-wide edits again, your zone edits.
    const auto userWindow = without (u, { "zones", "post", "palette", "adjust", "background", "light", "layout", "trackRange" });
    const auto userZones = isObj (u["zones"]) ? u["zones"] : emptyObject();
    const auto zoneColours = get (T, "adjust/zoneColours");
    const auto tracks = zoneColours.toString() == "tracks" ? Finalizer (windowTheme, Zone::window, userWells, problems).run().trackPalette
                                                           : std::vector<juce::Colour>();

    for (size_t i = 0; i < themedZones.size(); ++i)
    {
        const auto key = zoneKey (oldZone (themedZones[i]));
        auto pz = clone (presetZones[key]);
        auto uz = clone (userZones[key]);
        if (! isObj (pz)) pz = emptyObject();
        if (! isObj (uz)) uz = emptyObject();

        if (zoneColours.isBool() && ! (bool) zoneColours)
            pz.getDynamicObject()->removeProperty ("palette");
        if (zoneColours.toString() == "tracks")
            setPath (pz, "roles/accent", hexOf (tracks[i % tracks.size()]));
        // "post": null on your zone means "same as the window", even where the preset gave the zone its own.
        if (uz.hasProperty ("post") && uz["post"].isVoid())
        {
            pz.getDynamicObject()->removeProperty ("post");
            uz.getDynamicObject()->removeProperty ("post");
        }

        auto z = windowTheme;
        const auto zoneLook = get (uz, "adjust/look").isString() ? get (uz, "adjust/look").toString() : get (pz, "adjust/look").toString();
        if (zoneLook.isNotEmpty() && zoneLook != "theme" && zoneLook != look)
            applyLook (z, zoneLook, problems);
        z = merge (merge (merge (z, pz), userWindow), uz);
        // A zone's own post effects replace the window's rather than adding to them.
        if (const auto zonePost = isObj (uz["post"]) ? uz["post"] : pz["post"]; isObj (zonePost))
            z.getDynamicObject()->setProperty ("post", zonePost);

        juce::StringArray zoneWells = userWells;
        for (auto* w : wellRoles)
            if (! get (uz, juce::String ("roles/") + w).isVoid())
                zoneWells.add (w);
        result.zones[i] = z;
        result.zoneWells[i] = zoneWells;
    }
    return result;
}
} // namespace

MergedTheme mergeOld (const std::vector<ThemeFile>& chain, const juce::var& draft) { return mergeChain (chain, draft); }

ResolvedTheme resolveTheme (const std::vector<ThemeFile>& chain, const juce::var& draft)
{
    const auto old = mergeChain (chain, draft);
    ResolvedTheme result;
    result.merged = old.merged;
    result.problems = old.problems;
    result.theme = Finalizer (old.window, Zone::window, old.wells, result.problems).run();
    for (size_t i = 0; i < themedZones.size(); ++i)
        if (const auto same = std::find (themedZones.begin(), themedZones.end(), oldZone (themedZones[i])); *same != themedZones[i])
        {
            result.zones[i] = result.zones[(size_t) (same - themedZones.begin())];   // before it, so already made
            result.zones[i].zone = themedZones[i];
        }
        else
            result.zones[i] = Finalizer (old.zones[i], themedZones[i], old.zoneWells[i], result.problems).run();
    return result;
}

ResolvedTheme resolveMerged (const juce::var& window, const std::array<juce::var, themedZones.size()>& zones)
{
    const juce::StringArray literal { "track.lane" };   // a lane's colour is what the theme says it is
    ResolvedTheme result;
    result.merged = window;
    result.theme = Finalizer (window, Zone::window, literal, result.problems).run();
    for (size_t i = 0; i < themedZones.size(); ++i)
        result.zones[i] = Finalizer (zones[i], themedZones[i], literal, result.problems).run();
    return result;
}

juce::StringArray missingTokens (const juce::var& json)
{
    juce::StringArray missing;
    for (const auto& token : tokens)
        if (findPath (json, token.path) == nullptr)
            missing.add (displayPath (token.path));
    return missing;
}

bool sameTokens (const Theme& a, const Theme& b)
{
    auto& ma = const_cast<Theme&> (a);
    auto& mb = const_cast<Theme&> (b);
    for (const auto& token : tokens)
    {
        const auto fa = token.field (ma);
        const auto fb = token.field (mb);
        const bool same = std::visit (Overloads {
            [&] (FontFamily* f) { return f->name == std::get<FontFamily*> (fb)->name; },
            [&] (auto* v)       { return *v == *std::get<std::remove_reference_t<decltype (v)>> (fb); } }, fa);
        if (! same)
            return false;
    }
    return a.palette == b.palette && a.trackPalette == b.trackPalette;
}
//==============================================================================
// The Appearance page's view of theme JSON

namespace themeJson
{
juce::var get (const juce::var& root, const juce::String& path) { return wwd::get (root, path); }
void set (juce::var& root, const juce::String& path, const juce::var& value) { setPath (root, path, value); }

void remove (juce::var& root, const juce::String& path)
{
    removePath (root, path);
    for (auto parent = path.upToLastOccurrenceOf ("/", false, false); parent.isNotEmpty();
         parent = parent.upToLastOccurrenceOf ("/", false, false))
    {
        const auto* p = findPath (root, parent);
        if (p == nullptr || ! isObj (*p) || p->getDynamicObject()->getProperties().size() > 0)
            break;
        removePath (root, parent);
        if (! parent.contains ("/"))
            break;
    }
}

juce::var clone (const juce::var& v) { return wwd::clone (v); }
juce::var merge (const juce::var& under, const juce::var& over) { return wwd::merge (under, over, true); }
bool same (const juce::var& a, const juce::var& b) { return juce::JSON::toString (a, true) == juce::JSON::toString (b, true); }
} // namespace themeJson

std::optional<juce::Colour> colourValue (const juce::var& merged, const juce::var& value)
{
    juce::String problem;
    const auto line = parseLine (value, nameScope (merged, true), problem);
    if (! line.has_value() || problem.isNotEmpty())
        return std::nullopt;
    if (line->kind == LineColour::Kind::fixed)
        return line->colour;
    return lineColour (*line, colourValue (merged, get (merged, "roles/surface")).value_or (juce::Colours::black));
}

juce::var bakeDraft (const std::vector<ThemeFile>& chain, const juce::var& draft)
{
    auto u = isObj (draft) ? clone (draft) : emptyObject();
    juce::var out = emptyObject(), variants;
    for (const auto& file : chain)
        if (file.shipped)
            variants = file.json["variants"];   // the last preset's own; a parent's are dropped

    if (const auto variant = u["variant"].toString(); variant.isNotEmpty() && isObj (variants[variant.toRawUTF8()]))
    {
        out = clone (variants[variant.toRawUTF8()]);
        u.getDynamicObject()->removeProperty ("variant");
    }

    if (const auto look = get (u, "adjust/look"); look.isString() && look != "theme")
    {
        const auto L = lookJson (look.toString());
        out.getDynamicObject()->setProperty ("materials", mergeMaterials (mergeMaterials (out["materials"], L["materials"]), u["materials"]));
        u.getDynamicObject()->removeProperty ("materials");
        for (auto* key : { "roles", "post" })
            if (isObj (L[key]))
            {
                out.getDynamicObject()->setProperty (key, merge (merge (out[key], L[key]), u[key], true));
                u.getDynamicObject()->removeProperty (key);
            }
        setPath (u, "adjust/look", "theme");
    }
    return merge (out, u, true);
}

//==============================================================================
// Readability guard and rendering cost

namespace
{
/** The darkest and lightest colours the background shows (its base, gradient stops, and each point over the base). */
std::pair<juce::Colour, juce::Colour> backdropExtremes (const Background& b)
{
    std::vector<juce::Colour> samples;
    if (b.kind == Background::Kind::gradient)
        for (const auto& stop : b.stops)
            samples.push_back (stop.colour);
    else
        samples.push_back (b.base);
    if (b.kind == Background::Kind::freeform)
        for (const auto& l : b.lights)
            samples.push_back (over (l.colour.withMultipliedAlpha (l.a), b.base.withAlpha (1.0f)));
    if (samples.empty())
        samples.push_back (b.base);
    const auto lum = [] (juce::Colour c) { return relativeLuminance (c.withAlpha (1.0f)); };
    const auto [lo, hi] = std::minmax_element (samples.begin(), samples.end(), [&] (auto x, auto y) { return lum (x) < lum (y); });
    return { lo->withAlpha (1.0f), hi->withAlpha (1.0f) };
}

/** The opaque colours a material can show under text: each end of its fill, over each colour under it. */
std::vector<juce::Colour> surfacesOf (const Material& m, const std::vector<juce::Colour>& under)
{
    std::vector<juce::Colour> fills;
    if (m.fill.kind == Fill::Kind::glass)
        fills.push_back (m.glass.tint.approx());
    else if (m.fill.kind == Fill::Kind::mesh)
        fills.push_back (m.fill.base.approx());
    else
        for (const auto& c : m.fill.colours)
            fills.push_back (c.approx());

    std::vector<juce::Colour> out;
    for (auto fill : fills)
        for (auto u : under)
            out.push_back (over (fill.withMultipliedAlpha (m.opacity), u));
    return out;
}

struct TextCheck
{
    Zone zone;
    juce::Colour surface;
    std::optional<MaterialRole> ownText;   // the material's own text colour, not the text roles
    juce::String element;                  // the element whose material that is, if any
};

/** Text sits on panels (over the background) and on cards, screens and lit buttons (over the panel). */
std::vector<TextCheck> textChecks (const ResolvedTheme& r)
{
    std::vector<TextCheck> checks;
    for (size_t i = 0; i < themedZones.size(); ++i)
    {
        if (oldZone (themedZones[i]) != themedZones[i])
            continue;   // a copy, until the Look panel gives it lines of its own (6.1)
        const auto& t = r.zones[i];
        const auto [dark, light] = backdropExtremes (t.background);
        const auto panels = surfacesOf (t.material (MaterialRole::panel), { dark, light });
        // Text sits on panels and cards, on screens and lit things that have their own text colour, and on headers in
        // whatever material their part picks (in that material's own text colour if it has one, else the text roles).
        std::vector<std::pair<MaterialRole, juce::String>> surfaces { { MaterialRole::panel, {} }, { MaterialRole::card, {} } };
        for (auto role : { MaterialRole::screen, MaterialRole::active })
            if (t.material (role).text.has_value())
                surfaces.push_back ({ role, {} });
        surfaces.push_back ({ t.parts.header.material, {} });
        if (themedZones[i] == Zone::arrangement)
            surfaces.push_back ({ t.partsOf ("arrangement/header").header.material, "arrangement/header" });
        for (const auto& [role, element] : surfaces)
        {
            const auto& m = t.material (role, element);
            const auto own = m.text.has_value() ? std::optional (role) : std::nullopt;
            for (auto surface : role == MaterialRole::panel ? panels : surfacesOf (m, panels))
                checks.push_back ({ themedZones[i], surface, own, element });
        }
        // Clip names need no check: they're readable by construction (textOn).
    }
    return checks;
}

std::vector<juce::Colour> textsFor (const ResolvedTheme& r, const TextCheck& check)
{
    const auto& t = r.zone (check.zone);
    if (check.ownText.has_value())
        return { lineColour (*t.material (*check.ownText, check.element).text, check.surface) };
    return { t.roles.textPrimary, t.roles.textMuted };
}

bool passes (juce::Colour text, const std::vector<juce::Colour>& surfaces)
{
    return std::all_of (surfaces.begin(), surfaces.end(), [&] (auto s) { return contrastRatio (over (text, s), s) >= 4.5; });
}

/** Moves each text colour towards white or black (whichever its surfaces are further from) just far enough that every
    surface passes. Empty if some text can't pass that way. */
std::optional<std::vector<std::pair<juce::String, juce::var>>> textFix (const ResolvedTheme& r)
{
    std::vector<std::pair<juce::String, juce::var>> edits;
    std::vector<juce::Colour> roleSurfaces;
    std::map<MaterialRole, std::vector<juce::Colour>> ownSurfaces;
    for (const auto& check : textChecks (r))
        if (! check.ownText.has_value())
            roleSurfaces.push_back (check.surface);
        else if (r.zone (check.zone).material (*check.ownText, check.element).text == r.theme.material (*check.ownText).text)
            ownSurfaces[*check.ownText].push_back (check.surface);   // an element's own text edit isn't the role's to fix

    const auto fix = [&] (const juce::String& path, juce::Colour text, const std::vector<juce::Colour>& surfaces)
    {
        if (passes (text, surfaces))
            return true;
        double mean = 0;
        for (auto s : surfaces)
            mean += relativeLuminance (s) / (double) surfaces.size();
        const auto target = mean < 0.18 ? juce::Colours::white : juce::Colours::black;
        for (int step = 1; step <= 20; ++step)
            if (const auto c = text.withAlpha (1.0f).interpolatedWith (target, (float) step / 20.0f); passes (c, surfaces))
            {
                edits.emplace_back (path, hexOf (c));
                return true;
            }
        return false;
    };

    auto ok = fix ("roles/text.primary", r.theme.roles.textPrimary, roleSurfaces)
           && fix ("roles/text.muted", r.theme.roles.textMuted, roleSurfaces);
    for (const auto& [role, surfaces] : ownSurfaces)
        ok = ok && fix (juce::String ("materials/") + roleKey (role) + "/text",
                        lineColour (r.theme.material (role).text.value_or (LineColour {}), surfaces.front()), surfaces);
    return ok ? std::optional (edits) : std::nullopt;
}
} // namespace

Readability readability (const ResolvedTheme& r)
{
    Readability worst;
    for (const auto& check : textChecks (r))
        for (auto text : textsFor (r, check))
            if (const auto ratio = contrastRatio (over (text, check.surface), check.surface); ratio < worst.ratio)
                worst = { ratio, check.zone };
    return worst;
}

std::vector<std::pair<juce::String, juce::var>> readabilityFix (const ResolvedTheme& r)
{
    if (auto edits = textFix (r))
        return *edits;

    // Text alone can't pass on light and dark glass at once: make the window's glass tints less see-through, a step at a
    // time, until it can.
    std::vector<MaterialRole> glass;
    for (auto role : materialRoles)
        if (r.theme.material (role).fill.kind == Fill::Kind::glass)
            glass.push_back (role);
    for (int step = 1; step <= 10 && ! glass.empty(); ++step)
    {
        auto tried = r;
        for (auto* t : [&] { std::vector<Theme*> all { &tried.theme }; for (auto& z : tried.zones) all.push_back (&z); return all; }())
            for (auto role : glass)
                if (auto& m = t->materials[(size_t) role]; m.fill.kind == Fill::Kind::glass)
                {
                    const auto tint = m.glass.tint.approx();
                    m.glass.tint = tint.withAlpha (juce::jmax (tint.getFloatAlpha(), (float) step / 10.0f));
                }
        if (auto edits = textFix (tried))
        {
            const auto lookGlass = [&] (MaterialRole role)
            {
                const auto own = get (r.merged, juce::String ("materials/") + roleKey (role) + "/glass");
                return isObj (own) ? own : get (lookJson (get (r.merged, "adjust/look").toString()), juce::String ("materials/") + roleKey (role) + "/glass");
            };
            for (auto role : glass)
            {
                // The whole glass object (a property replaces whole), its tint's colour kept by name where it has one.
                auto g = isObj (lookGlass (role)) ? clone (lookGlass (role)) : emptyObject();
                const auto was = g["tint"].toString();
                const auto alpha = juce::jmax (r.theme.material (role).glass.tint.approx().getFloatAlpha(), (float) step / 10.0f);
                g.getDynamicObject()->setProperty ("tint", was.contains ("@") ? was.upToLastOccurrenceOf ("@", false, false) + "@" + juce::String (alpha, 2)
                                                                             : hexOf (tried.theme.material (role).glass.tint.approx()));
                edits->emplace_back (juce::String ("materials/") + roleKey (role) + "/glass", g);
            }
            return *edits;
        }
    }
    return {};
}

RenderingCost renderingCost (const ResolvedTheme& r)
{
    float points = 0;
    RenderingCost cost;

    int glass = 0, glows = 0;
    for (size_t i = 0; i < themedZones.size(); ++i)
    {
        if (oldZone (themedZones[i]) != themedZones[i])
            continue;   // a copy, until 6.1
        for (const auto& m : r.zones[i].materials)
        {
            glass += m.fill.kind == Fill::Kind::glass ? 1 : 0;
            glows += m.glow.has_value() && m.glow->strength > 0 ? 1 : 0;
        }
    }
    if (glass > 0)
    {
        cost.drivers.add ("glass on " + juce::String (glass) + (glass > 1 ? " surfaces" : " surface"));
        points += 1 + 0.4f * (float) glass;
    }
    if (r.theme.background.kind == Background::Kind::freeform && r.theme.background.motion > 0)
    {
        cost.drivers.add ("moving background");
        points += 4;
    }

    const auto effects = [] (const PostSpec& p)
    {
        using E = PostSpec::Effect;
        float pts = 0;
        juce::StringArray what;
        if (p.active (E::pixel))     { pts += 1.5f;  what.add ("pixels"); }
        if (p.active (E::dither))    { pts += 1.5f;  what.add ("dither"); }
        if (p.active (E::bloom))     { pts += 2.25f; what.add ("bloom"); }
        if (p.active (E::scanlines)) { pts += 0.3f;  what.add ("scanlines"); }
        return std::pair { pts, what.joinIntoString (" + ") };
    };
    if (const auto [pts, what] = effects (r.theme.post); pts > 0)
    {
        cost.drivers.add (what + " on the whole window");
        points += 2 * pts;
    }
    for (size_t i = 0; i < themedZones.size(); ++i)
    {
        if (oldZone (themedZones[i]) != themedZones[i])
            continue;
        const auto& post = r.zones[i].post;
        const auto [windowPts, windowWhat] = effects (r.theme.post);
        if (const auto [pts, what] = effects (post); pts > 0 && what != windowWhat)
        {
            cost.drivers.add (what + " on " + zoneLabel (themedZones[i]).toLowerCase());
            points += pts;
        }
    }
    if (glows > 0)
    {
        cost.drivers.add ("glow on " + juce::String (glows));
        points += 0.05f * (float) glows;
    }

    cost.level = points < 2 ? "Light" : points < 6 ? "Medium" : "Heavy";
    return cost;
}

} // namespace wwd
