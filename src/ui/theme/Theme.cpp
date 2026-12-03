#include "Theme.h"

namespace wwd
{
namespace
{
using Field = std::variant<juce::Colour*, float*, int*, FontFamily*, TitleBar*, std::vector<juce::Colour>*>;

/** One token: its JSON path ('/' between objects, so role names can contain dots), its valid range
    for numbers, and the Theme member it fills. */
struct Token
{
    const char* path;
    double min, max;
    Field (*field) (Theme&);
};

#define WWD_TOKEN(path, member, min, max) Token { path, min, max, [] (Theme& t) -> Field { return &t.member; } }
#define WWD_COLOUR(path, member)          WWD_TOKEN (path, member, 0, 0)
#define WWD_SURFACE(name, member)                                   \
    WWD_COLOUR ("surfaces/" name "/top", surfaces.member.top),       \
    WWD_COLOUR ("surfaces/" name "/bottom", surfaces.member.bottom), \
    WWD_TOKEN ("surfaces/" name "/highlight", surfaces.member.highlight, 0, 1), \
    WWD_TOKEN ("surfaces/" name "/shade", surfaces.member.shade, 0, 1)

// In the spec's order, which is also the order Duplicate writes.
const Token tokens[] = {
    WWD_TOKEN ("window/titleBar", titleBar, 0, 0),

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
    WWD_TOKEN ("roles/track.palette", trackPalette, 0, 0),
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
    WWD_COLOUR ("roles/browser.bg", roles.browserBg),
    WWD_COLOUR ("roles/browser.folder", roles.browserFolder),
    WWD_COLOUR ("roles/browser.sound", roles.browserSound),
    WWD_COLOUR ("roles/browser.path", roles.browserPath),
    WWD_COLOUR ("roles/browser.wave", roles.browserWave),
    WWD_COLOUR ("roles/browser.position", roles.browserPosition),

    WWD_SURFACE ("raised", raised),
    WWD_SURFACE ("raisedHover", raisedHover),
    WWD_SURFACE ("pressed", pressed),
    WWD_SURFACE ("inset", inset),
    WWD_SURFACE ("strip", strip),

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
    WWD_TOKEN ("size/strip", size.strip, 0, 4000),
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
    WWD_TOKEN ("size/window.width", size.windowWidth, 0, 4000),
    WWD_TOKEN ("size/window.height", size.windowHeight, 0, 4000),
    WWD_TOKEN ("size/window.minWidth", size.windowMinWidth, 0, 4000),
    WWD_TOKEN ("size/window.minHeight", size.windowMinHeight, 0, 4000),
    WWD_TOKEN ("size/track", size.track, 0, 4000),
    WWD_TOKEN ("size/trackHeader", size.trackHeader, 0, 4000),
    WWD_TOKEN ("size/typeStripe", size.typeStripe, 0, 4000),
    WWD_TOKEN ("size/ruler", size.ruler, 0, 4000),
    WWD_TOKEN ("size/rulerStep", size.rulerStep, 0, 4000),
    WWD_TOKEN ("size/toggle", size.toggle, 0, 4000),
    WWD_TOKEN ("size/edgeGrab", size.edgeGrab, 0, 4000),
    WWD_TOKEN ("size/fadeHandle", size.fadeHandle, 0, 4000),
    WWD_TOKEN ("size/gridStep", size.gridStep, 0, 4000),
    WWD_TOKEN ("size/pixelsPerSecond", size.pixelsPerSecond, 0, 4000),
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
    WWD_TOKEN ("size/browser.width", size.browserWidth, 0, 4000),
    WWD_TOKEN ("size/browser.widthMin", size.browserWidthMin, 0, 4000),
    WWD_TOKEN ("size/browser.widthMax", size.browserWidthMax, 0, 4000),
    WWD_TOKEN ("size/browser.row", size.browserRow, 0, 4000),
    WWD_TOKEN ("size/browser.result", size.browserResult, 0, 4000),
    WWD_TOKEN ("size/browser.indent", size.browserIndent, 0, 4000),
    WWD_TOKEN ("size/browser.preview", size.browserPreview, 0, 4000),
};

#undef WWD_SURFACE
#undef WWD_COLOUR
#undef WWD_TOKEN

template <class... F> struct Overloads : F... { using F::operator()...; };

juce::String displayPath (const juce::String& path) { return path.replaceCharacter ('/', '.'); }

const Token* findToken (const juce::String& path)
{
    for (const auto& token : tokens)
        if (path == token.path)
            return &token;
    return nullptr;
}

/** "#RRGGBB" or "#RRGGBBAA". */
std::optional<juce::Colour> parseHex (const juce::var& value)
{
    const auto text = value.toString();
    if (! value.isString() || ! text.startsWithChar ('#') || (text.length() != 7 && text.length() != 9)
        || ! text.substring (1).containsOnly ("0123456789abcdefABCDEF"))
        return std::nullopt;

    const auto byte = [&] (int i) { return (juce::uint8) text.substring (1 + 2 * i, 3 + 2 * i).getHexValue32(); };
    return juce::Colour (byte (0), byte (1), byte (2), text.length() == 9 ? byte (3) : (juce::uint8) 255);
}

juce::Colour* findPaletteEntry (Theme& t, const juce::String& name)
{
    for (auto& [entryName, colour] : t.palette)
        if (entryName == name)
            return &colour;
    return nullptr;
}

/** Every non-object value in the file, with its '/' path, in file order. */
void collectLeaves (const juce::var& value, const juce::String& path, std::vector<std::pair<juce::String, juce::var>>& out)
{
    if (auto* object = value.getDynamicObject())
    {
        for (const auto& property : object->getProperties())
        {
            const auto key = property.name.toString();
            collectLeaves (property.value, path.isEmpty() ? key : path + "/" + key, out);
        }
    }
    else
    {
        out.emplace_back (path, value);
    }
}

const juce::var* findLeaf (const juce::var& json, const juce::String& path)
{
    const auto* value = &json;
    for (const auto& key : juce::StringArray::fromTokens (path, "/", {}))
    {
        auto* object = value->getDynamicObject();
        value = object != nullptr ? object->getProperties().getVarPointer (key) : nullptr;
        if (value == nullptr)
            return nullptr;
    }
    return value;
}

juce::String quoted (const juce::var& value)
{
    return "\"" + (value.isObject() || value.isArray() ? juce::JSON::toString (value, true) : value.toString()) + "\"";
}
} // namespace

juce::Font Theme::font (TextStyle style) const
{
    switch (style)
    {
        case TextStyle::small:   return makeFont (type.fonts.ui, type.sizes.small);
        case TextStyle::label:   return makeFont (type.fonts.ui, type.sizes.label);
        case TextStyle::title:   return makeFont (type.fonts.ui, type.sizes.title, true);
        case TextStyle::strong:  return makeFont (type.fonts.ui, type.sizes.body, true);
        case TextStyle::readout: return makeFont (type.fonts.readout, type.sizes.body);
        case TextStyle::body:    break;
    }
    return makeFont (type.fonts.ui, type.sizes.body);
}

ResolvedTheme resolveTheme (const juce::var& json, const Theme& parent)
{
    ResolvedTheme result { parent, {} };
    auto& theme = result.theme;
    auto& problems = result.problems;

    std::vector<std::pair<juce::String, juce::var>> leaves;
    collectLeaves (json, {}, leaves);

    // The palette first, so a role may name an entry the file defines further down.
    std::stable_partition (leaves.begin(), leaves.end(), [] (const auto& leaf) { return leaf.first.startsWith ("palette/"); });

    for (const auto& [path, value] : leaves)
    {
        const auto problem = [&, &path = path, &value = value] (const juce::String& what)
        {
            problems.add (displayPath (path) + " " + quoted (value) + " " + what);
        };

        if (path == "name")
        {
            theme.name = value.toString();
            continue;
        }

        if (path == "extends")
            continue;

        if (path.startsWith ("palette/"))
        {
            const auto name = path.fromFirstOccurrenceOf ("/", false, false);
            if (const auto colour = parseHex (value))
            {
                if (auto* existing = findPaletteEntry (theme, name))
                    *existing = *colour;
                else
                    theme.palette.emplace_back (name, *colour);
            }
            else
            {
                problem ("isn't a colour");
            }
            continue;
        }

        const auto* token = findToken (path);
        if (token == nullptr)
        {
            problem ("isn't a known key");
            continue;
        }

        const auto range = "is out of range (" + juce::String ((int) token->min) + juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93"))
                           + juce::String ((int) token->max) + ")";

        const auto number = [&] () -> std::optional<double>
        {
            if (! (value.isInt() || value.isInt64() || value.isDouble()))
            {
                problem ("isn't a number");
                return std::nullopt;
            }
            if ((double) value < token->min || (double) value > token->max)
            {
                problem (range);
                return std::nullopt;
            }
            return (double) value;
        };

        std::visit (Overloads {
            [&, &path = path, &value = value] (juce::Colour* colour)
            {
                if (findPaletteEntry (theme, value.toString()) != nullptr)
                {
                    theme.paletteRefs[path] = value.toString();   // resolved below, once the palette is complete
                }
                else if (const auto hex = parseHex (value))
                {
                    *colour = *hex;
                    theme.paletteRefs.erase (path);
                }
                else
                {
                    problem ("isn't a colour");
                }
            },
            [&] (float* f) { if (auto n = number()) *f = (float) *n; },
            [&] (int* i)   { if (auto n = number()) *i = juce::roundToInt (*n); },
            [&, &value = value] (FontFamily* family)
            {
                if (auto found = fonts::find (value.toString()); found && value.isString())
                    *family = *found;
                else
                    problem ("isn't an installed font");
            },
            [&, &value = value] (TitleBar* titleBar)
            {
                if (value == "dark" || value == "light")
                    *titleBar = value == "dark" ? TitleBar::dark : TitleBar::light;
                else
                    problem ("isn't \"dark\" or \"light\"");
            },
            [&, &value = value] (std::vector<juce::Colour>* colours)
            {
                std::vector<juce::Colour> parsed;
                if (auto* array = value.getArray())
                    for (const auto& item : *array)
                        if (const auto hex = parseHex (item))
                            parsed.push_back (*hex);
                if (parsed.empty() || (int) parsed.size() != value.size())
                    problem ("isn't a list of colours");
                else
                    *colours = std::move (parsed);
            } }, token->field (theme));
    }

    // Colours spelled as palette names follow the palette, including entries this file changed.
    for (const auto& [path, name] : theme.paletteRefs)
        if (const auto* colour = findPaletteEntry (theme, name))
            *std::get<juce::Colour*> (findToken (path)->field (theme)) = *colour;

    return result;
}

juce::var themeToJson (const Theme& source)
{
    auto theme = source;   // the token accessors take a mutable Theme
    juce::var root (new juce::DynamicObject());
    root.getDynamicObject()->setProperty ("name", theme.name);

    const auto set = [&] (const juce::String& path, const juce::var& value)
    {
        auto* object = root.getDynamicObject();
        const auto keys = juce::StringArray::fromTokens (path, "/", {});
        for (int i = 0; i < keys.size() - 1; ++i)
        {
            if (! object->hasProperty (keys[i]))
                object->setProperty (keys[i], new juce::DynamicObject());
            object = object->getProperty (keys[i]).getDynamicObject();
        }
        object->setProperty (keys[keys.size() - 1], value);
    };

    const auto hex = [] (juce::Colour c)
    {
        return "#" + juce::String::toHexString ((int) (c.getARGB() & 0xffffff)).paddedLeft ('0', 6).toUpperCase()
               + (c.isOpaque() ? juce::String() : juce::String::toHexString ((int) c.getAlpha()).paddedLeft ('0', 2).toUpperCase());
    };

    for (const auto& token : tokens)
    {
        const juce::String path (token.path);

        if (path.startsWith ("roles/") && ! root.hasProperty ("palette"))   // the palette goes just before the roles
            for (const auto& [name, colour] : theme.palette)
                set ("palette/" + name, hex (colour));

        set (path, std::visit (Overloads {
            [&] (juce::Colour* c) -> juce::var
            {
                const auto ref = theme.paletteRefs.find (path);
                return ref != theme.paletteRefs.end() ? juce::var (ref->second) : juce::var (hex (*c));
            },
            [] (float* f) -> juce::var      { return *f; },
            [] (int* i) -> juce::var        { return *i; },
            [] (FontFamily* f) -> juce::var { return f->name; },
            [] (TitleBar* b) -> juce::var   { return *b == TitleBar::dark ? "dark" : "light"; },
            [&] (std::vector<juce::Colour>* colours) -> juce::var   // needs `hex`
            {
                juce::Array<juce::var> list;
                for (auto c : *colours)
                    list.add (hex (c));
                return list;
            } }, token.field (theme)));
    }

    return root;
}

juce::StringArray missingTokens (const juce::var& json)
{
    juce::StringArray missing;
    for (const auto& token : tokens)
        if (findLeaf (json, token.path) == nullptr)
            missing.add (displayPath (token.path));
    return missing;
}

bool sameTokens (Theme a, Theme b)
{
    if (a.palette != b.palette || a.paletteRefs != b.paletteRefs)
        return false;

    for (const auto& token : tokens)
    {
        const auto fa = token.field (a);
        const auto fb = token.field (b);

        const bool same = std::visit (Overloads {
            [&] (FontFamily* f) { return f->name == std::get<FontFamily*> (fb)->name; },
            [&] (auto* v)       { return *v == *std::get<std::remove_reference_t<decltype (v)>> (fb); } }, fa);

        if (! same)
            return false;
    }
    return true;
}

double contrastRatio (juce::Colour a, juce::Colour b)
{
    const auto luminance = [] (juce::Colour c)
    {
        const auto linear = [] (juce::uint8 channel)
        {
            const auto v = channel / 255.0;
            return v <= 0.04045 ? v / 12.92 : std::pow ((v + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * linear (c.getRed()) + 0.7152 * linear (c.getGreen()) + 0.0722 * linear (c.getBlue());
    };

    const auto la = luminance (a), lb = luminance (b);
    return (std::max (la, lb) + 0.05) / (std::min (la, lb) + 0.05);
}
} // namespace wwd
