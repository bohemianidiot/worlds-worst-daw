#include "Look.h"
#include "JsonNames.h"
#include "Elements.h"
#include "BinaryData.h"

// What the settings of a look come to for the drawing, and how an old theme's JSON becomes settings. The two directions
// sit together because they must agree: a register row's `path` says where its value lands and where it's read from.

namespace wwd::look
{
namespace
{
using K = Value::Kind;

juce::var object() { return juce::var (new juce::DynamicObject()); }
void put (juce::var& o, const juce::Identifier& key, const juce::var& value) { o.getDynamicObject()->setProperty (key, value); }

/** The measures no theme changes: sizes, spaces, the small corners of controls. */
const juce::var& measures()
{
    static const auto json = juce::JSON::parse (juce::String::fromUTF8 (BinaryData::measures_json, BinaryData::measures_jsonSize));
    return json;
}

const char* kindOf (MaterialRole r)
{
    switch (r)
    {
        case MaterialRole::panel:  return "panel";
        case MaterialRole::card:   return "card";
        case MaterialRole::raised: return "button";
        case MaterialRole::active: return "button.on";
        case MaterialRole::inset:  return "field";
        case MaterialRole::knob:   return "knob";
        case MaterialRole::screen: return "screen";
    }
    return "panel";
}

/** The language writes amounts as 40%, the drawing's files as 0.4. */
juce::String withoutPercents (const juce::String& e)
{
    juce::String out, digits;
    for (int i = 0; i < e.length(); ++i)
    {
        if (juce::CharacterFunctions::isDigit (e[i]) || e[i] == '.')
        {
            digits += e[i];
            continue;
        }
        if (e[i] == '%')
            out += juce::String (digits.getDoubleValue() / 100.0, 4);
        else
            out += digits + juce::String::charToString (e[i]);
        digits.clear();
        if (e[i] == '#')   // a colour's digits aren't a number
        {
            while (i + 1 < e.length() && juce::CharacterFunctions::getHexDigitValue (e[i + 1]) >= 0)
                out += juce::String::charToString (e[++i]);
        }
    }
    return out + digits;
}

juce::String hexText (juce::Colour c)
{
    return "#" + juce::String::toHexString ((int) (c.getARGB() & 0xffffff)).paddedLeft ('0', 6)
           + (c.isOpaque() ? juce::String() : juce::String::toHexString ((int) c.getAlpha()).paddedLeft ('0', 2));
}

juce::String colourText (const Value& v)
{
    if (v.kind != K::colour)
        return "#00000000";   // none
    return v.text.isNotEmpty() ? withoutPercents (v.text) : hexText (v.colour);
}

juce::String faded (const Value& v, double k) { return k >= 1.0 ? colourText (v) : colourText (v) + "@" + juce::String (k, 4); }

class Painter
{
public:
    explicit Painter (const Look& l) : look (l) {}

    juce::var zone (const juce::String& panelName)
    {
        panel = panelName;
        auto T = themeJson::clone (measures());
        put (T, "name"_id, look.name());
        put (T, "mode"_id, look.isDark() ? "dark" : "light");
        themeJson::set (T, "window/titleBar", look.isDark() ? "dark" : "light");

        // Rows with a place of their own.
        for (const auto& row : rows())
            if (row.setting->path != nullptr && ! juce::String (row.setting->path).startsWith ("./") && row.key != "mode")
                if (const auto v = look.get (row, panel))
                    if (const auto json = plain (*row.setting, *v); ! json.isVoid())
                        themeJson::set (T, row.setting->path, json);

        const auto number = [&] (const char* key, double fallback)
        {
            const auto v = look.window (key, panel);
            return v && v->kind == K::number ? v->number : fallback;
        };
        const auto depth = number ("depth", 1.0);
        for (auto* k : { "shadow", "inner", "edge" })
            themeJson::set (T, juce::String ("adjust/") + k, depth);
        const auto spacing = look.window ("spacing").value_or (Value()).text;
        themeJson::set (T, "adjust/space", spacing == "compact" ? 0.75 : spacing == "roomy" ? 1.3 : 1.0);
        background (T);
        contrast (T);

        auto materials = object();
        for (auto role : materialRoles)
        {
            const auto* thing = findThing (kindOf (role));
            if (role == MaterialRole::panel)
                thing = findThing (panel.isEmpty() ? juce::String ("status") : panel);
            put (materials, roleKey (role), surface (*thing, role == MaterialRole::active, role == MaterialRole::panel));
        }
        put (T, "materials"_id, materials);

        // The colours a few things take from a surface.
        const auto fillOf = [&] (const char* kind) { return mainFill (*findThing (kind)); };
        const auto own = mainFill (*findThing (panel.isEmpty() ? juce::String ("status") : panel));
        for (const auto& [role, colour] : { std::pair { "surface", own }, { "surface.window", own }, { "surface.strip", own }, { "surface.card", fillOf ("card") },
                                            { "surface.control", fillOf ("button") }, { "surface.field", fillOf ("field") } })
            themeJson::set (T, juce::String ("roles/") + role, hexText (colour));
        // Colours that say something were picked for the mode the theme was made in: in the other they still have to be seen.
        if (! look.isNative())
            if (const auto behind = look.window ("background", panel))
                for (const juce::String telling : { "accent", "play", "record", "warning" })
                    if (const auto c = look.window (telling, panel))
                        themeJson::set (T, findRow (telling)->setting->path, hexText (standOut (c->colour, over (own, behind->colour), 3.0)));
        if (const auto edge = look.get (*findThing ("card"), "outline.color", panel))
            themeJson::set (T, "roles/edge", hexText (edge->colour));

        parts (T);
        return T;
    }

private:
    const Look& look;
    juce::String panel;

    juce::Colour mainFill (const Thing& t) const
    {
        const auto v = look.get (t, "fill", panel);
        if (! v.has_value() || (v->kind == K::word))
            return juce::Colours::transparentBlack;
        return (v->items.empty() ? *v : v->items.front()).colour;
    }

    /** A setting's value as the drawing's files write it; void where it has none (`none`, `auto`). */
    static juce::var plain (const Setting& s, const Value& v)
    {
        const auto path = juce::String (s.path);
        switch (s.type)
        {
            case Type::colour:  return v.kind == K::colour ? juce::var (colourText (v)) : v.text == "none" ? juce::var ("#00000000") : juce::var();
            case Type::line:    return v.kind == K::colour ? colourText (v) : v.text == "auto" ? juce::String ("ink") : "ink." + v.text;
            case Type::yesNo:   return v.text == "yes";
            case Type::font:
            case Type::text:    return v.kind == K::text ? juce::var (v.text) : juce::var();
            case Type::colours:
            {
                juce::Array<juce::var> list;
                for (const auto& c : v.items)
                    list.add (colourText (c));
                if (v.items.empty())
                    list.add (colourText (v));
                return list;
            }
            case Type::choice:
                if (path.endsWith ("/lines"))
                    return juce::StringArray::fromTokens (s.choices, "|", {}).indexOf (v.text);
                return v.text == "own" ? juce::String ("role") : v.text;
            default:
                return v.kind == K::number ? juce::var (v.number) : juce::var();
        }
    }

    void background (juce::var& T) const
    {
        const auto lights = look.window ("background.lights", panel);
        const auto gradient = look.window ("background.gradient", panel);
        juce::Array<juce::var> list;
        if (lights.has_value() && lights->kind != K::word)
            for (const auto& l : lights->kind == K::list ? lights->items : std::vector<Value> { *lights })
            {
                auto o = object();
                put (o, "x"_id, l.x);
                put (o, "y"_id, l.y);
                put (o, "r"_id, l.size);
                put (o, "color"_id, hexText (l.items[0].colour.withAlpha (1.0f)));
                put (o, "a"_id, l.items[0].colour.getFloatAlpha());
                list.add (o);
            }
        if (gradient.has_value() && gradient->kind == K::gradient)
        {
            juce::Array<juce::var> stops;
            for (size_t i = 0; i < gradient->items.size(); ++i)
            {
                auto o = object();
                put (o, "color"_id, hexText (gradient->items[i].colour));
                put (o, "at"_id, (double) i / (double) (gradient->items.size() - 1));
                stops.add (o);
            }
            themeJson::set (T, "background/gradient/angle", gradient->x);
            themeJson::set (T, "background/gradient/stops", stops);
        }
        const auto freeform = ! list.isEmpty();
        if (freeform)
            themeJson::set (T, "background/lights", list);
        themeJson::set (T, "background/kind", freeform ? "freeform" : gradient && gradient->kind == K::gradient ? "gradient" : "solid");
    }

    /** Quiet text and thin lines, nearer the text's colour or further from it. */
    double contrastAmount() const
    {
        const auto word = look.window ("contrast", panel).value_or (Value()).text;
        return word == "high" ? 0.4 : word == "soft" ? -0.25 : 0.0;
    }
    juce::Colour contrasted (juce::Colour c) const
    {
        const auto k = contrastAmount();
        if (k == 0.0)
            return c;
        const auto text = look.window ("text.color", panel).value_or (Value()).colour;
        return k > 0.0 ? c.interpolatedWith (text.withAlpha (std::max (c.getFloatAlpha(), 0.5f)), (float) k) : c.withMultipliedAlpha ((float) (1.0 + k));
    }
    void contrast (juce::var& T) const
    {
        for (const auto& [key, role] : { std::pair { "text.quiet", "text.muted" }, { "text.faint", "text.faint" }, { "line", "divider" } })
            if (const auto v = look.window (key, panel); v && v->kind == K::colour && contrastAmount() != 0.0)
                themeJson::set (T, juce::String ("roles/") + role, hexText (contrasted (v->colour)));
    }

    juce::var fill (const Value& v) const
    {
        const auto list = [] (const std::vector<Value>& items)
        {
            juce::Array<juce::var> out;
            for (const auto& i : items)
                out.add (colourText (i));
            return out;
        };
        auto o = object();
        switch (v.kind)
        {
            case K::colour:
                return colourText (v);
            case K::gradient:
                put (o, "linear"_id, list (v.items));
                put (o, "angle"_id, v.x);
                return o;
            case K::radial:
                put (o, "radial"_id, list (v.items));
                put (o, "at"_id, juce::String (v.x * 100.0) + "% " + juce::String (v.y * 100.0) + "%");
                return o;
            case K::list:   // a colour with lights on it
            {
                juce::Array<juce::var> blobs;
                for (const auto& l : v.items)
                    if (l.kind == K::light)
                    {
                        auto b = object();
                        put (b, "x"_id, l.x);
                        put (b, "y"_id, l.y);
                        put (b, "r"_id, l.size);
                        put (b, "a"_id, l.items[0].colour.getFloatAlpha());
                        put (b, "color"_id, hexText (l.items[0].colour.withAlpha (1.0f)));
                        blobs.add (b);
                    }
                put (o, "mesh"_id, blobs);
                put (o, "base"_id, colourText (v.items[0]));
                return o;
            }
            default: return "none";
        }
    }

    juce::var surface (const Thing& thing, bool on, bool canBeGlass) const
    {
        const auto value = [&] (const char* key) { return look.get (thing, key, panel, on).value_or (Value()); };
        const auto number = [&] (const char* key, double fallback = 0) { const auto v = value (key); return v.kind == K::number ? v.number : fallback; };
        const auto word = [&] (const char* key) { const auto v = value (key); return v.kind == K::word ? v.text : juce::String(); };

        auto m = object();
        const auto opacity = number ("opacity", 1.0), blur = number ("blur");
        const auto f = value ("fill");
        if (canBeGlass && opacity < 0.999 && blur > 0.0)
        {
            put (m, "fill"_id, "glass");
            auto glass = object();
            put (glass, "blur"_id, blur);
            put (glass, "tint"_id, faded (f.items.empty() ? f : f.items.front(), opacity));
            put (glass, "reflection"_id, number ("sheen"));
            put (glass, "saturate"_id, number ("blur.colour", 1.0));
            put (m, "glass"_id, glass);
        }
        else
        {
            put (m, "fill"_id, f.kind == K::colour ? juce::var (faded (f, opacity)) : fill (f));
            if (f.kind != K::colour)
                put (m, "opacity"_id, opacity);
            put (m, "reflection"_id, number ("sheen"));
        }

        put (m, "stroke"_id, juce::var());
        if (const auto width = number ("outline"); width > 0.0)
        {
            auto s = object();
            const auto c = value ("outline.color");
            put (s, "width"_id, width);
            put (s, "color"_id, c.text.isEmpty() && c.kind == K::colour ? hexText (contrasted (c.colour)) : colourText (c));
            put (s, "style"_id, word ("outline.style"));
            put (s, "length"_id, number ("outline.length", 8.0));
            put (m, "stroke"_id, s);
        }

        const auto shape = word ("shape");
        auto depth = object();
        put (depth, "size"_id, number ("shadow.size"));
        put (depth, "offset"_id, number ("shadow.distance"));
        for (auto* key : { "color", "dark" })
            put (depth, key, colourText (value ("shadow.color")));
        put (depth, "light"_id, colourText (value ("shadow.lit")));
        put (depth, "kind"_id, shape == "raised" ? "drop" : shape == "soft" ? "soft" : shape == "sunk" ? "inset" : shape == "bevel" ? "bevel" : "bevelIn");
        const auto outside = shape == "raised" || shape == "soft", inside = shape == "sunk" || shape == "bevel" || shape == "pressed";
        put (m, "shadow"_id, outside ? depth : juce::var());
        put (m, "inner"_id, inside ? depth : juce::var());

        put (m, "edge"_id, juce::var());
        const auto lit = number ("edge.light"), dark = number ("edge.dark");
        if (lit > 0.0 || dark > 0.0)
        {
            auto e = object();
            const auto below = word ("edge.side") == "below";
            if (lit > 0.0)  put (e, below ? "bottom" : "top", faded (value ("edge.light.color"), lit));
            if (dark > 0.0) put (e, below ? "top" : "bottom", faded (value ("edge.dark.color"), dark));
            put (e, "width"_id, number ("edge.width", 1.0));
            put (e, "soft"_id, number ("edge.soft"));
            put (m, "edge"_id, e);
        }

        put (m, "glow"_id, juce::var());
        if (const auto strength = number ("glow"); strength > 0.0)
        {
            auto g = object();
            put (g, "size"_id, number ("glow.size", 12.0));
            put (g, "color"_id, colourText (value ("glow.color")));
            put (g, "strength"_id, strength);
            put (m, "glow"_id, g);
        }

        put (m, "decals"_id, juce::var());
        if (const auto marks = value ("marks"); marks.text.isNotEmpty() && marks.text != "none")
        {
            auto d = object();
            put (d, "kind"_id, marks.kind == K::mark ? juce::String ("path") : marks.text);
            if (marks.kind == K::mark)
                put (d, "path"_id, "file:" + marks.text);
            put (d, "size"_id, number ("marks.size", 8.0));
            put (d, "width"_id, number ("marks.width", 1.0));
            put (d, "inset"_id, number ("marks.inset"));
            put (d, "color"_id, colourText (value ("marks.color")));
            put (m, "decals"_id, d);
        }

        put (m, "grain"_id, number ("grain"));
        put (m, "padding"_id, number ("padding"));
        const auto text = value ("text");
        put (m, "text"_id, text.kind == K::colour ? juce::var (colourText (text)) : text.text == "dark" || text.text == "light" ? juce::var ("ink." + text.text) : juce::var());
        const auto corners = value ("corners");
        put (m, "radius"_id, corners.nested ? juce::var ("nest") : juce::var (corners.number));
        put (m, "shape"_id, word ("pixels") == "yes" ? "pixel" : "round");
        return m;
    }

    void parts (juce::var& T) const
    {
        auto P = isMap (T["parts"_id]) ? T["parts"_id] : object();
        auto E = object();
        for (const auto& thing : things())
        {
            const auto styled = look.styled (thing, panel);
            // Its own settings, as the part each of its names is drawn from.
            auto own = object();
            for (const auto& s : thing.own)
                if (juce::String (s.path).startsWith ("./"))
                    if (const auto v = look.get (thing, s.key, panel))
                        if (const auto json = plain (s, *v); ! json.isVoid())
                            themeJson::set (own, juce::String (s.path).substring (2), json);
            if (auto mark = own["mark"_id]; isMap (mark))
                put (mark, "show"_id, mark["shape"_id] != "none");
            for (const juce::String name : thing.elements)
            {
                if (name.startsWith ("parts:"))
                {
                    auto part = isMap (P[name.substring (6).toRawUTF8()]) ? P[name.substring (6).toRawUTF8()] : object();
                    for (const auto& p : own.getDynamicObject()->getProperties())
                        put (part, p.name.toString(), p.value);
                    put (P, name.substring (6), part);
                    continue;
                }
                const auto* info = findElement (name);
                if (info == nullptr)
                    continue;
                if (thing.surface && info->role.has_value())
                {
                    if (! styled || thing.parent == nullptr || juce::String (thing.parent) == "all" || ! name.containsChar ('/'))
                        continue;   // a kind, or a panel: the panel's own materials say it
                    put (E, name, surface (thing, false, false));
                    if (info->role == MaterialRole::raised)
                        put (E, name + "@active", surface (thing, true, false));
                    continue;
                }
                auto element = isMap (E[name.toRawUTF8()]) ? E[name.toRawUTF8()] : object();
                for (const auto& p : own.getDynamicObject()->getProperties())
                    put (element, p.name.toString(), p.value);
                if (thing.surface && styled)
                    put (element, "surface"_id, surface (thing, false, false));
                put (E, name, element);
            }
        }
        put (T, "parts"_id, P);
        put (T, "elements"_id, E);
    }

    static bool isMap (const juce::var& v) { return v.getDynamicObject() != nullptr; }
};
} // namespace

Paint paint (const Look& look)
{
    Painter painter (look);
    Paint out;
    out.window = painter.zone ({});
    for (size_t i = 0; i < themedZones.size(); ++i)
        out.zones[i] = painter.zone (panelKey (themedZones[i]));
    return out;
}

juce::var paint (const Look& look, const juce::String& panel) { return Painter (look).zone (panel); }

const std::vector<Sheet>& shipped()
{
    static const auto list = []
    {
        std::vector<Sheet> out;
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
            if (juce::String (BinaryData::originalFilenames[i]).endsWith (".look"))
            {
                int size = 0;
                const auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
                out.push_back (read (juce::String::fromUTF8 (data, size)));
            }
        std::sort (out.begin(), out.end(), [] (const Sheet& a, const Sheet& b)
                   { return std::pair (a.name != "Graphite", a.name) < std::pair (b.name != "Graphite", b.name); });
        return out;
    }();
    return list;
}

//==============================================================================
// Themes from before `.look` files

namespace
{
/** One mode of an old theme, read back as settings. */
class Reading
{
public:
    Reading (const std::vector<ThemeFile>& chain, const juce::var& draft, juce::StringArray& problems)
        : old (mergeOld (asWritten (chain), draft)), resolved (resolveTheme (chain, draft))
    {
        problems.addArray (resolved.problems);
        dark = resolved.theme.dark;
        for (auto* key : { "adjust/glow", "adjust/inner", "post/on" })
            if (const auto v = themeJson::get (old.window, key); ! v.isVoid() && v != juce::var (1))
                problems.add (juce::String (key).replaceCharacter ('/', '.') + " has no place in a .look file; set it on each thing instead");
    }

    bool dark = true;

    /** Every setting an old theme has a value for, in a panel ("" the window), as the language writes it. */
    std::map<juce::String, juce::String> settings (const juce::String& panel, const std::map<juce::String, juce::String>& lets) const
    {
        const auto index = indexOf (panel);
        const Source from { index < 0 ? old.window : old.zones[(size_t) index], index < 0 ? resolved.theme : resolved.zones[(size_t) index], lets };
        std::map<juce::String, juce::String> out;
        window (from, out);

        for (auto role : materialRoles)
        {
            const auto isPanel = role == MaterialRole::panel;
            surface (from, isPanel && panel.isNotEmpty() ? panel : juce::String (kindOf (role)), from.theme.materials[(size_t) role],
                     from.T["materials"][roleKey (role)], isPanel, out);
        }
        if (panel.isEmpty())
        {
            const auto& p = from.theme.materials[(size_t) MaterialRole::panel];
            out["corners"] = number (std::min (28.0f, p.fullyRound ? 28.0f : p.radius));
            out["glass"] = p.fill.kind == Fill::Kind::glass ? number (100 - amount (p.glass.tint.approx()).getDoubleValue()) + "%" : juce::String ("0%");
            out.erase ("panel.opacity");
            out.erase ("panel.corners");
        }
        parts (from, panel, out);
        return out;
    }

    /** Palette colours worth a name of their own: not the accent, not a panel's. */
    std::map<juce::String, juce::String> names() const
    {
        std::map<juce::String, juce::String> out;
        if (auto* p = old.window["palette"].getDynamicObject())
            for (const auto& c : p->getProperties())
                if (const auto n = c.name.toString(); n.length() > 2 && n != "accent" && n != "field" && read ("let " + n + " = 1").problems.empty())
                    if (const auto colour = colourValue (old.window, n))
                        out[n] = written (*colour);
        return out;
    }

private:
    /** Corner marks from a file stay the file's name, not the drawing in it. */
    static std::vector<ThemeFile> asWritten (std::vector<ThemeFile> chain)
    {
        for (auto& file : chain)
            file.folder = juce::File();
        return chain;
    }

    struct Source { const juce::var& T; const Theme& theme; const std::map<juce::String, juce::String>& lets; };
    MergedTheme old;
    ResolvedTheme resolved;

    static int indexOf (const juce::String& panel)
    {
        for (size_t i = 0; i < themedZones.size(); ++i)
            if (panel == panelKey (themedZones[i]))
                return (int) i;
        return -1;
    }

    static juce::String number (double n) { Value v; v.kind = K::number; v.number = n; return written (v, Type::number); }
    static juce::String percent (double n) { Value v; v.kind = K::number; v.number = n; return written (v, Type::percent); }

    /** An old colour as the language says it: its names kept where there's a setting or a `let` for them, so that what
        followed the accent still does. `key` is the setting being written, which can't follow itself. */
    static juce::String translated (const Source& s, const juce::String& text, const juce::String& key, int depth = 0)
    {
        juce::String out;
        for (int i = 0; i < text.length() && depth < 12;)
        {
            if (text[i] == '#')
            {
                auto end = i + 1;
                while (end < text.length() && juce::CharacterFunctions::getHexDigitValue (text[end]) >= 0)
                    ++end;
                const auto digits = text.substring (i + 1, end);
                out += "#" + digits.substring (0, 6).toUpperCase();
                if (digits.length() == 8)
                    out += "@" + amount (juce::Colours::black.withAlpha ((juce::uint8) digits.substring (6).getHexValue32()));
                i = end;
            }
            else if (juce::CharacterFunctions::isLetter (text[i]))
            {
                auto end = i;
                while (end < text.length() && (juce::CharacterFunctions::isLetterOrDigit (text[end]) || juce::String ("._-").containsChar (text[end])))
                    ++end;
                const auto word = text.substring (i, end);
                i = end;
                if (word == "mix" || word == "backdrop")
                    out += word;
                else
                    out += name (s, word, key, depth);
            }
            else if (juce::CharacterFunctions::isDigit (text[i]))
            {
                auto end = i;
                while (end < text.length() && (juce::CharacterFunctions::isDigit (text[end]) || text[end] == '.'))
                    ++end;
                out += percent (text.substring (i, end).getDoubleValue());   // every number in a colour is an amount
                i = end;
            }
            else
                out += juce::String::charToString (text[i++]);
        }
        return out;
    }

    static juce::String name (const Source& s, const juce::String& word, const juce::String& key, int depth)
    {
        const auto in = [&] (const char* table) -> juce::var
        {
            auto* o = s.T[table].getDynamicObject();
            return o != nullptr ? o->getProperty (word) : juce::var();
        };
        const auto palette = in ("palette"), role = in ("roles");
        // The accent setting is the role; a theme that changed only the role left what names the palette's as it was.
        if (word == "accent" && key != "accent")
            if (const auto of = colourValue (s.T, "accent"); ! of.has_value() || close (*of, s.theme.roles.accent))
                return "accent";
        if (palette.isString())
        {
            const auto value = translated (s, palette.toString(), key, depth + 1);
            if (const auto let = s.lets.find (word); let != s.lets.end() && let->second == value)
                return word;
            return value;
        }
        if (role.isString())
        {
            for (const auto& row : rows())
                if (row.setting->path != nullptr && juce::String ("roles/") + word == row.setting->path && row.key != key && depth < 1
                    && (row.thing == nullptr))
                    return row.key;
            return translated (s, role.toString(), key, depth + 1);
        }
        return "#000000";
    }

    /** `raw` if it's a colour and comes to `is`; else that colour itself. */
    static juce::String colour (const Source& s, const juce::var& raw, const ThemeColour& is, const juce::String& key)
    {
        if (raw.isString())
            if (const auto comes = colourValue (s.T, raw); comes.has_value() && (raw.toString().contains ("backdrop") || close (*comes, is.approx())))
                return translated (s, raw.toString(), key);
        return written (is.approx());
    }

    static bool close (juce::Colour a, juce::Colour b)
    {
        const auto near = [] (int x, int y) { return std::abs (x - y) <= 2; };
        return near (a.getAlpha(), b.getAlpha()) && (a.getAlpha() == 0 || (near (a.getRed(), b.getRed()) && near (a.getGreen(), b.getGreen()) && near (a.getBlue(), b.getBlue())));
    }

    void window (const Source& s, std::map<juce::String, juce::String>& out) const
    {
        const auto& t = s.theme;
        for (const auto& row : rows())
        {
            const auto path = juce::String (row.setting->path);
            if (path.isEmpty() || path.startsWith ("./") || row.key == "mode" || path.startsWith ("parts/"))
                continue;
            const auto raw = themeJson::get (s.T, path);
            if (raw.isVoid())
                continue;
            if (auto text = value (s, *row.setting, raw, row.key); text.isNotEmpty())
                out[row.key] = text;
        }
        out["lanes.fill"] = written (t.roles.trackLane);
        out["text.size"] = percent (t.type.sizes.body / 12.0);
        out["depth"] = percent (themeJson::get (s.T, "adjust/shadow").isVoid() ? 1.0 : (double) themeJson::get (s.T, "adjust/shadow"));
        const auto space = (double) themeJson::get (s.T, "adjust/space");
        out["spacing"] = space > 1.1 ? "roomy" : space > 0.0 && space < 0.9 ? "compact" : "normal";
        for (const auto& [slot, key] : { std::pair { "ui", "text.font" }, { "num", "text.numbers" }, { "head", "text.titles" }, { "list", "text.lists" }, { "button", "text.buttons" } })
            if (const auto f = themeJson::get (s.T, juce::String ("adjust/fonts/") + slot); f.isString() && f != "theme")
                out[key] = f.toString().quoted();

        juce::StringArray lights, stops;
        const auto rawLights = themeJson::get (s.T, "background/lights");
        if (t.background.kind == Background::Kind::freeform)
            for (size_t i = 0; i < t.background.lights.size(); ++i)
            {
                const auto& l = t.background.lights[i];
                const auto raw = rawLights.isArray() ? rawLights[(int) i]["color"] : juce::var();
                lights.add ("light(" + percent (l.x) + ", " + percent (l.y) + ", " + percent (l.r) + ", " + colour (s, raw, l.colour, "background.lights") + "@" + percent (l.a) + ")");
            }
        out["background.lights"] = lights.isEmpty() ? juce::String ("none") : lights.joinIntoString (", ");
        if (t.background.kind == Background::Kind::gradient)
        {
            for (const auto& stop : t.background.stops)
                stops.add (written (stop.colour));
            out["background.gradient"] = "gradient(" + number (t.background.gradientAngle) + ", " + stops.joinIntoString (", ") + ")";
        }
        else
            out["background.gradient"] = "none";
    }

    static juce::String value (const Source& s, const Setting& setting, const juce::var& raw, const juce::String& key)
    {
        switch (setting.type)
        {
            case Type::colour:
                if (const auto c = colourValue (s.T, raw))
                    return translated (s, raw.toString(), key);
                return {};
            case Type::line:
                if (raw.toString().startsWith ("ink"))
                    return raw.toString().contains ("dark") ? "dark" : raw.toString().contains ("light") ? "light" : "auto";
                return colourValue (s.T, raw) ? translated (s, raw.toString(), key) : juce::String();
            case Type::percent: return percent (juce::jlimit (setting.min, setting.max, (double) raw));
            case Type::number:
            case Type::corner:  return number (juce::jlimit (setting.min, setting.max, (double) raw));
            case Type::yesNo:   return (bool) raw ? "yes" : "no";
            case Type::font:
            case Type::text:    return raw.toString().quoted();
            case Type::colours:
            {
                juce::StringArray list;
                if (auto* a = raw.getArray())
                    for (const auto& c : *a)
                        if (colourValue (s.T, c))
                            list.add (translated (s, c.toString(), key));
                return list.joinIntoString (", ");
            }
            case Type::choice:
                if (juce::String (setting.path).endsWith ("/lines"))
                    return juce::StringArray::fromTokens (setting.choices, "|", {})[(int) raw];
                return raw == "role" ? juce::String ("own") : raw.toString();
            default: return {};
        }
    }

    static void surface (const Source& s, const juce::String& thing, const Material& m, const juce::var& raw, bool isPanel,
                         std::map<juce::String, juce::String>& out)
    {
        const auto set = [&] (const char* key, const juce::String& text) { out[thing + "." + key] = text; };
        const auto tint = [&] (const char* key, const juce::var& from, const ThemeColour& c) { set (key, colour (s, from, c, thing + "." + key)); };

        const auto f = raw["fill"];
        const auto listed = [&] (const char* key)
        {
            juce::StringArray parts;
            for (size_t i = 0; i < m.fill.colours.size(); ++i)
                parts.add (colour (s, f[key].isArray() ? f[key][(int) i] : juce::var(), m.fill.colours[i], thing + ".fill"));
            return parts.joinIntoString (", ");
        };
        set ("opacity", percent (m.opacity));
        set ("sheen", percent (m.fill.kind == Fill::Kind::glass ? m.glass.reflection : m.reflection));
        switch (m.fill.kind)
        {
            case Fill::Kind::none:   set ("fill", "none"); break;
            case Fill::Kind::solid:  tint ("fill", f, m.fill.colours[0]); break;
            case Fill::Kind::linear: set ("fill", "gradient(" + number (m.fill.angle) + ", " + listed ("linear") + ")"); break;
            case Fill::Kind::radial: set ("fill", "radial(" + percent (m.fill.at.x) + ", " + percent (m.fill.at.y) + ", " + listed ("radial") + ")"); break;
            case Fill::Kind::mesh:
            {
                auto text = colour (s, f["base"], m.fill.base, thing + ".fill");
                for (size_t i = 0; i < m.fill.mesh.size(); ++i)
                {
                    const auto& b = m.fill.mesh[i];
                    text += ", light(" + percent (b.x) + ", " + percent (b.y) + ", " + percent (b.r) + ", "
                            + colour (s, f["mesh"].isArray() ? f["mesh"][(int) i]["color"] : juce::var(), b.colour, thing + ".fill") + "@" + percent (b.a) + ")";
                }
                set ("fill", text);
                break;
            }
            case Fill::Kind::glass:
            {
                const auto c = m.glass.tint.approx();
                if (isPanel)
                {
                    set ("fill", written (c.withAlpha (1.0f)));
                    set ("opacity", amount (c));
                    set ("blur", number (m.glass.blur));
                    set ("blur.colour", percent (m.glass.saturate));
                }
                else
                    tint ("fill", raw["glass"]["tint"], m.glass.tint);
                break;
            }
        }
        set ("corners", m.nested ? "nest(corners)" : m.fullyRound ? "round" : number (std::min (32.0f, m.radius)));
        set ("outline", number (m.stroke ? m.stroke->width : 0.0f));
        if (m.stroke)
        {
            tint ("outline.color", raw["stroke"]["color"], m.stroke->colour);
            set ("outline.style", m.stroke->corners ? "corners" : "full");
            if (m.stroke->corners)
                set ("outline.length", number (m.stroke->length));
        }

        using D = Material::Depth::Kind;
        const auto& depth = m.shadow ? m.shadow : m.inner;
        const auto kind = depth ? std::optional (depth->kind) : std::nullopt;
        set ("shape", ! kind ? "flat" : *kind == D::drop ? "raised" : *kind == D::soft ? "soft" : *kind == D::inset ? "sunk" : *kind == D::bevel ? "bevel" : "pressed");
        if (depth)
        {
            const auto from = raw[m.shadow ? "shadow" : "inner"];
            const auto all = themeJson::get (s.T, m.shadow ? "adjust/shadow" : "adjust/inner");
            const auto k = depth->strength / (all.isVoid() || (double) all <= 0.0 ? 1.0f : (float) (double) all);
            const auto strong = [&] (const char* key, const juce::var& own, const ThemeColour& c)
            {
                if (juce::approximatelyEqual (k, 1.0f)) tint (key, own, c);
                else                                    set (key, written (c.approx().withMultipliedAlpha (k)));
            };
            set ("shadow.size", number (depth->size));
            if (*kind != D::bevel && *kind != D::bevelIn)
                set ("shadow.distance", number (depth->offset));
            strong ("shadow.color", from[*kind == D::drop ? "color" : "dark"], *kind == D::drop ? depth->colour : depth->dark);
            if (*kind != D::drop)
                strong ("shadow.lit", from["light"], depth->light);
        }

        // The edges: which is the lit one says where the light falls.
        const auto brightness = [] (const std::optional<ThemeColour>& c) { return c ? c->approx().getBrightness() : -1.0f; };
        const auto top = m.edge ? m.edge->top : std::nullopt, bottom = m.edge ? m.edge->bottom : std::nullopt;
        const auto below = top ? brightness (top) < 0.4f : brightness (bottom) >= 0.4f;
        const auto& lit = below ? bottom : top;
        const auto& shade = below ? top : bottom;
        if (lit || shade)
            set ("edge.side", below ? "below" : "above");
        const auto edge = [&] (const char* amount, const char* key, const std::optional<ThemeColour>& c, const juce::var& from, juce::Colour usual)
        {
            set (amount, c ? look::amount (c->approx()) : juce::String ("0%"));
            if (! c)
                return;
            const auto text = from.toString();
            const auto strength = text.lastIndexOfChar ('@') > text.lastIndexOfChar (')') ? text.fromLastOccurrenceOf ("@", false, false).getDoubleValue() : 1.0;
            if (c->usesBackdrop() && strength > 0.0)
            {
                set (amount, percent (strength));
                set (key, translated (s, text.upToLastOccurrenceOf ("@", false, false), thing + "." + key));
            }
            else if (! close (c->approx().withAlpha (1.0f), usual))
                set (key, written (c->approx().withAlpha (1.0f)));
        };
        const auto rawEdge = raw["edge"];
        edge ("edge.light", "edge.light.color", lit, rawEdge[below ? "bottom" : "top"], juce::Colours::white);
        edge ("edge.dark", "edge.dark.color", shade, rawEdge[below ? "top" : "bottom"], juce::Colours::black);
        if (m.edge)
        {
            set ("edge.width", number (std::max (1.0f, m.edge->width)));
            set ("edge.soft", number (m.edge->soft));
        }

        set ("glow", percent (m.glow ? std::min (1.0f, m.glow->strength * m.glow->k) : 0.0f));
        if (m.glow)
        {
            set ("glow.size", number (m.glow->size));
            tint ("glow.color", raw["glow"]["color"], m.glow->colour);
        }
        set ("marks", m.decals ? m.decals->kind : juce::String ("none"));
        if (m.decals)
        {
            if (const auto file = raw["decals"]["path"].toString(); m.decals->kind == "path")
                set ("marks", file.startsWith ("file:") ? "mark(" + file.substring (5).trim().quoted() + ")" : juce::String ("none"));
            set ("marks.size", number (m.decals->size));
            set ("marks.width", number (m.decals->width));
            set ("marks.inset", number (m.decals->inset));
            tint ("marks.color", raw["decals"]["color"], m.decals->colour);
        }
        set ("grain", percent (m.grain));
        set ("padding", number (m.padding));
        set ("pixels", m.pixel ? "yes" : "no");
        const auto text = raw["text"];
        set ("text", text.toString().startsWith ("ink.") ? text.toString().substring (4).upToFirstOccurrenceOf ("@", false, false)
                     : m.text && m.text->kind == LineColour::Kind::fixed ? colour (s, text, ThemeColour (m.text->colour), thing + ".text")
                                                                         : juce::String ("auto"));
    }

    void parts (const Source& s, const juce::String& panel, std::map<juce::String, juce::String>& out) const
    {
        const auto& p = s.theme.parts;
        out["clip.opacity"] = percent (p.clip.fill);   // Graphite's own has moved on since
        out["grid.lines"] = juce::StringArray { "none", "bars", "beats", "eighths", "sixteenths" }[p.gridLines];
        out["meter.ticks"] = number (p.meter.ticks);
        out["screen.grid"] = number (p.screenGrid);
        out["screen.guides"] = p.screenGuides ? "yes" : "no";
        out["list.dividers"] = p.listDividers ? "yes" : "no";
        const auto lane = themeJson::get (s.T, "parts/track/laneColour");
        if (lane.isString())
            out["curve.by"] = lane.toString();

        for (const auto& thing : things())
            for (const juce::String name : thing.elements)
            {
                const auto isPart = name.startsWith ("parts:");
                const auto* info = isPart ? nullptr : findElement (name);
                const auto where = isPart ? s.T["parts"][name.substring (6).toRawUTF8()] : s.T["elements"].getDynamicObject() != nullptr
                                                                                             ? s.T["elements"].getDynamicObject()->getProperty (name) : juce::var();
                if (where.getDynamicObject() == nullptr || (! isPart && (info == nullptr || juce::String (zoneKey (info->zone)) != zoneKey (zoneOf (panel)))))
                    continue;
                for (const auto& own : thing.own)
                    if (juce::String (own.path).startsWith ("./"))
                        if (const auto raw = themeJson::get (where, juce::String (own.path).substring (2)); ! raw.isVoid())
                            if (const auto text = value (s, own, raw, juce::String (thing.key) + "." + own.key); text.isNotEmpty())
                                out[juce::String (thing.key) + "." + own.key] = text;
                if (thing.surface && info != nullptr && info->role.has_value())
                    if (const auto m = s.theme.elementMaterials.find (name); m != s.theme.elementMaterials.end())
                        surface (s, thing.key, m->second, where, false, out);
            }
        if (const auto mark = s.T["parts"]["track"]["mark"]["show"]; mark.isBool() && ! (bool) mark)
            out["mark.style"] = "none";
    }

    static Zone zoneOf (const juce::String& panel)
    {
        for (const auto& p : panels())
            if (panel == p.key)
                return p.zone;
        return Zone::window;
    }
};

/** How near two values must be to be the same line. */
bool same (const Value& a, const Value& b)
{
    const auto close = [] (juce::Colour x, juce::Colour y)
    {
        return std::abs (x.getAlpha() - y.getAlpha()) <= 1 && (x.getAlpha() == 0
               || (std::abs (x.getRed() - y.getRed()) <= 1 && std::abs (x.getGreen() - y.getGreen()) <= 1 && std::abs (x.getBlue() - y.getBlue()) <= 1));
    };
    if (a.kind == K::number && b.kind == K::number)
        return std::abs (a.number - b.number) < (a.nested != b.nested ? 0.6 : 0.006);
    if (a.kind != b.kind || a.items.size() != b.items.size())
        return false;
    for (size_t i = 0; i < a.items.size(); ++i)
        if (! same (a.items[i], b.items[i]))
            return false;
    return a.text == b.text && close (a.colour, b.colour) && std::abs (a.x - b.x) + std::abs (a.y - b.y) + std::abs (a.size - b.size) < 0.01;
}

/** `lines` for one place, with the settings of one thing in a block when there are several. */
juce::String block (const std::map<juce::String, juce::String>& lines, const juce::String& indent)
{
    juce::String out;
    juce::String thing;
    std::vector<std::pair<juce::String, juce::String>> group;
    const auto flush = [&]
    {
        if (group.size() == 1)
            out << indent << thing << "." << group[0].first << ": " << group[0].second << "\n";
        else if (! group.empty())
        {
            out << indent << thing << " {\n";
            for (const auto& [key, value] : group)
                out << indent << "  " << key << ": " << value << "\n";
            out << indent << "}\n";
        }
        group.clear();
    };
    for (const auto& row : rows())
        if (const auto l = lines.find (row.key); l != lines.end())
        {
            if (row.thing == nullptr)
            {
                out << indent << row.key << ": " << l->second << "\n";
                continue;
            }
            if (thing != row.thing->key)
                flush();
            thing = row.thing->key;
            group.emplace_back (row.setting->key, l->second);
        }
    flush();
    return out;
}
} // namespace

juce::String fromOld (const std::vector<ThemeFile>& chain, const juce::var& draft, const juce::String& name, const Sheet& parent, juce::StringArray& problems)
{
    std::vector<Reading> modes;
    modes.emplace_back (chain, draft, problems);
    const auto other = modes[0].dark ? "light" : "dark";
    if (draft["variant"].isVoid())
        for (const auto& file : chain)
            if (&file == &chain.back() && file.shipped && file.json["variants"][other].getDynamicObject() != nullptr)
            {
                auto turned = juce::var (new juce::DynamicObject());
                put (turned, "variant"_id, other);
                modes.emplace_back (chain, turned, problems);
            }

    const auto lets = modes[0].names();
    juce::String text = "theme " + name.replaceCharacter ('"', '\'').quoted() + (parent.name.isNotEmpty() && parent.name != name ? " from " + parent.name.quoted() : juce::String()) + "\n\n";
    text << "mode: " << (modes[0].dark ? "dark" : "light") << "\n";
    juce::String body;
    juce::StringArray places { juce::String() };
    for (auto z : themedZones)
        places.add (panelKey (z));

    for (const auto& mode : modes)
    {
        const auto isFirst = &mode == &modes.front();
        const auto when = isFirst ? juce::String() : juce::String ("when ") + other + " {\n";
        juce::String here;   // this mode's lines
        std::vector<std::pair<juce::String, juce::String>> shared;   // panels, and the lines only they have
        for (const auto& place : places)
        {
            // The window, then the kinds, then what follows them: each round only writes what the last left different.
            std::map<juce::String, juce::String> lines;
            const auto wanted = mode.settings (place, lets);
            for (int round = 0; round < 4; ++round)
            {
                juce::String letLines;
                for (const auto& [n, v] : lets)
                    letLines << "let " << n << " = " << v << "\n";
                const auto written = [&] (const juce::String& extra)
                {
                    const auto mine = here + (place.isEmpty() ? extra : "in " + place + " {\n" + extra + "}\n");
                    return text + letLines + body + (isFirst ? mine : when + mine + "}\n");
                };
                std::vector<Sheet> sheets;
                if (parent.text.isNotEmpty())
                    sheets.push_back (parent);
                sheets.push_back (read (written (block (lines, {}))));
                if (! isFirst)
                {
                    sheets.push_back (read (juce::String ("mode: ") + other));
                    sheets.back().mine = true;
                }
                const Look now (std::move (sheets));

                for (const auto& [key, value] : wanted)
                {
                    const auto* row = findRow (key);
                    const auto depth = row == nullptr ? -1 : row->thing == nullptr ? 0 : row->thing->parent == nullptr || juce::String (row->thing->parent) == "all" ? 1 : 2;
                    if (depth < 0 || (round < 3 ? depth != round : lines.contains (key)))
                        continue;
                    // What the line would come to, against what's there without it.
                    std::vector<Sheet> trial;
                    const auto asked = now.trial (key, value, place);
                    const auto has = now.get (*row, place);
                    if (asked.has_value() && ! (has.has_value() && same (*asked, *has)))
                        lines[key] = value;
                }
            }
            if (lines.empty())
                continue;
            // What only one panel has needs no `in`.
            const auto only = [&] (const juce::String& key)
            {
                const auto* thing = findRow (key)->thing;
                return thing != nullptr && (key.startsWith (place + ".") || (! thing->elements.empty() && std::all_of (thing->elements.begin(), thing->elements.end(),
                           [] (const juce::String e) { return e.containsChar ('/') && ! e.startsWith ("window/"); })));
            };
            std::map<juce::String, juce::String> own, inside;
            for (const auto& l : lines)
                (place.isEmpty() || only (l.first) ? own : inside).insert (l);
            here << block (own, {});
            if (inside.empty())
                continue;
            const auto text = block (inside, "  ");
            if (const auto twin = std::find_if (shared.begin(), shared.end(), [&] (auto& p) { return p.second == text; }); twin != shared.end())
                twin->first << ", " << place;
            else
                shared.emplace_back (place, text);
        }
        const auto withPanels = [] (const juce::String& own, const std::vector<std::pair<juce::String, juce::String>>& list)
        {
            auto out = own;
            for (const auto& [names, text] : list)
                out << "in " << names << " {\n" << text << "}\n";
            return out;
        };
        here = withPanels (here, shared);
        if (! isFirst)
            here = "  " + here.trimEnd().replace ("\n", "\n  ") + "\n";
        body << (isFirst ? here : "\n" + when + here + "}\n");
    }
    for (const auto& [n, v] : lets)
        if (const auto* theirs = parent.findName (n); body.containsWholeWord (n) || (theirs != nullptr && theirs->value != v))
            text << "let " << n << " = " << v << "\n";
    return text + "\n" + body;
}

juce::String withChanges (const std::vector<Sheet>& under, const juce::String& own, const Sheet& changes)
{
    auto text = own;
    const auto line = [] (const juce::String& before, const juce::String& key, const juce::String& panel, const juce::String& value, const juce::String& when)
    {
        const auto s = read (before);
        if (when.isEmpty() || std::any_of (s.lines.begin(), s.lines.end(), [&] (const Line& l) { return l.key == key && l.panel == panel && l.when == when; }))
            return withLine (before, key, panel, value, when);
        const auto inside = key + ": " + value;
        return before.trimEnd() + "\nwhen " + when + " { " + (panel.isEmpty() ? inside : "in " + panel + " { " + inside + " }") + " }\n";
    };
    for (const auto& n : changes.names)
        text = withName (text, n.name, n.value);
    for (const auto& l : changes.lines)
        if (l.key != "mode")
            text = line (text, l.key, l.panel, l.value, l.when);

    const auto look = [&] (const juce::String& top, bool withMine, const juce::String& mode)
    {
        auto sheets = under;
        sheets.push_back (read (top));
        if (withMine)
        {
            sheets.push_back (changes);
            sheets.back().mine = true;
        }
        if (mode.isNotEmpty())
        {
            sheets.push_back (read ("mode: " + mode));
            sheets.back().mine = true;
        }
        return Look (std::move (sheets));
    };

    // Your changes beat the theme's lines however narrow those are; in one file the narrowest wins. What that leaves
    // different is written out, widest first, so each line is one the last didn't already settle.
    const auto usual = look (own, false, {}).isDark() ? "dark" : "light";
    for (const juce::String mode : { usual, juce::String (usual) == "dark" ? "light" : "dark" })
    {
        if (mode != usual && ! look (own, false, mode).isNative())
            continue;
        const auto when = mode == usual ? juce::String() : mode;
        const auto before = look (own, true, mode);
        for (int round = 0; round < 3; ++round)
            for (const auto windowOnly : { true, false })
            {
                const auto after = look (text, false, mode);
                std::vector<std::pair<juce::String, juce::String>> blocks;   // panels, and the lines they need
                const auto settle = [&] (const juce::String& place)
                {
                    std::map<juce::String, juce::String> lines;
                    for (const auto& row : rows())
                    {
                        const auto depth = row.thing == nullptr ? 0 : row.thing->parent == nullptr || juce::String (row.thing->parent) == "all" ? 1 : 2;
                        if (depth != round || row.key == "mode")
                            continue;
                        const auto want = before.get (row, place), has = after.get (row, place);
                        if (! want.has_value() || (has.has_value() && same (*want, *has)))
                            continue;
                        const auto* yours = before.lineFor (row.key, place, true);
                        if (yours == nullptr)
                            yours = before.lineFor (row.key, {}, true);
                        const auto value = yours != nullptr ? yours->value : written (*want, row.setting->type);
                        const auto s = read (text);
                        const auto there = [&] (const juce::String& w)
                        { return std::any_of (s.lines.begin(), s.lines.end(), [&] (const Line& l) { return l.key == row.key && l.panel == place && l.when == w; }); };
                        if (there (mode))      text = line (text, row.key, place, value, mode);
                        else if (when.isEmpty() && there ({})) text = line (text, row.key, place, value, {});
                        else                   lines[row.key] = value;
                    }
                    if (lines.empty())
                        return;
                    const auto body = block (lines, place.isEmpty() ? "" : "  ");
                    if (const auto twin = std::find_if (blocks.begin(), blocks.end(), [&] (auto& b) { return b.second == body; }); twin != blocks.end() && place.isNotEmpty())
                        twin->first << ", " << place;
                    else
                        blocks.emplace_back (place, body);
                };
                if (windowOnly)
                    settle ({});
                else
                    for (auto z : themedZones)
                        settle (panelKey (z));
                for (const auto& [places, body] : blocks)
                {
                    const auto here = places.isEmpty() ? body : "in " + places + " {\n" + body + "}\n";
                    text = text.trimEnd() + "\n" + (when.isEmpty() ? here : "when " + when + " {\n" + here + "}\n");
                }
            }
    }
    return text;
}

juce::String titled (const juce::String& text, const juce::String& name, const juce::String& from)
{
    const auto clean = [] (const juce::String& n) { return n.replaceCharacter ('"', '\'').quoted(); };
    auto lines = juce::StringArray::fromLines (text);
    for (auto& l : lines)
        if ((l.trim() + " ").startsWith ("theme "))
        {
            const auto rest = l.fromFirstOccurrenceOf ("\"", false, false).fromFirstOccurrenceOf ("\"", false, false);
            l = "theme " + clean (name) + rest;
            return lines.joinIntoString ("\n");
        }
    return "theme " + clean (name) + (from.isEmpty() ? juce::String() : " from " + clean (from)) + "\n\n" + text;
}
} // namespace wwd::look
