#include "ui/StyleMenu.h"
#include "ui/theme/Look.h"
#include "ui/theme/Elements.h"
#include "ui/theme/ThemeManager.h"

namespace
{
using namespace wwd::look;

/** One shipped theme: its .look file can be read everywhere, in both modes; and its JSON from before, which a theme of
    yours may rest on, still looks as it did once it's lines. */
class ShippedLookTest final : public juce::UnitTest
{
public:
    explicit ShippedLookTest (const juce::String& theme) : juce::UnitTest ("Theme " + theme + " as a look", "WorldsWorstDAW"), name (theme) {}

    void runTest() override
    {
        std::vector<wwd::ThemeFile> chain { wwd::ThemeManager::graphiteFile() };
        for (const auto& p : wwd::ThemeManager::presets())
            if (p.name == name)
                chain.push_back (p);
        const auto sheet = [&] (const juce::String& n)
        {
            for (const auto& s : shipped())
                if (s.name == n)
                    return read (s.text);
            return Sheet();
        };

        beginTest (name + " has no problems and can be read, dark and light");
        for (const juce::String mode : { "dark", "light" })
        {
            std::vector<Sheet> sheets { sheet ("Graphite") };
            if (name != "Graphite")
                sheets.push_back (sheet (name));
            sheets.push_back (read ("mode: " + mode));
            sheets.back().mine = true;
            const Look look (std::move (sheets));
            expect (look.isDark() == (mode == "dark"));
            for (const auto& list : look.problems())
                for (const auto& p : list)
                    expect (false, mode + ": " + p.shown());
            const auto painted = paint (look);
            const auto resolved = wwd::resolveMerged (painted.window, painted.zones);
            expect (resolved.problems.isEmpty(), resolved.problems.joinIntoString ("; "));
            const auto text = wwd::readability (resolved);
            expect (text.passes(), mode + ": text at " + juce::String (text.ratio, 2) + " in " + wwd::zoneKey (text.zone));
            for (size_t i = 0; i < wwd::themedZones.size(); ++i)
            {
                const auto& t = resolved.zones[i];
                const auto panel = wwd::over (t.roles.surface, t.background.base);
                const auto say = [&] (const juce::String& what, juce::Colour c, double least)
                {
                    const auto ratio = wwd::contrastRatio (wwd::over (c, panel), panel);
                    expect (ratio >= least, mode + ", " + wwd::zoneKey (wwd::themedZones[i]) + ": " + what + " at " + juce::String (ratio, 2));
                };
                say ("accent", t.roles.accent, 2.5);
                say ("warning", t.roles.stateWarning, 3.0);
                say ("play", t.roles.statePlay, 3.0);
                say ("record", t.roles.stateRecord, 3.0);
            }
        }

        beginTest (name + " from before .look files looks as it did");
        juce::StringArray problems;
        const auto text = fromOld (chain, {}, name == "Graphite" ? "Mine" : name, sheet ("Graphite"), problems);
        expect (problems.isEmpty(), problems.joinIntoString ("; "));

        const auto usual = wwd::resolveTheme (chain).theme.dark;
        for (const juce::String mode : { "dark", "light" })
        {
            auto draft = juce::var (new juce::DynamicObject());
            const auto other = usual != (mode == "dark");
            const auto own = chain.back().json["variants"][mode.toRawUTF8()].getDynamicObject() != nullptr;
            std::vector<Sheet> sheets { sheet ("Graphite"), read (text) };
            if (other)
            {
                draft.getDynamicObject()->setProperty ("variant", mode);
                sheets.push_back (read ("mode: " + mode));
                sheets.back().mine = true;
            }
            const Look look (std::move (sheets));
            expect (look.isDark() == (mode == "dark"));
            expect (look.isNative() == (! other || own));
            for (const auto& list : look.problems())
                for (const auto& p : list)
                    expect (false, p.shown());
            const auto painted = paint (look);
            const auto after = wwd::resolveMerged (painted.window, painted.zones);
            expect (after.problems.isEmpty(), after.problems.joinIntoString ("; "));
            if (other && ! own)
                continue;   // a mode it wasn't made for is worked out anew ("The other mode")
            const auto before = wwd::resolveTheme (chain, draft);
            const auto say = [&] (const juce::String& where, const juce::StringArray& list)
            { expect (list.isEmpty(), mode + ", " + where + ": " + list.joinIntoString ("; ")); };
            say ("window", differences (before.theme, after.theme));
            for (size_t i = 0; i < wwd::themedZones.size(); ++i)
                say (wwd::zoneKey (wwd::themedZones[i]), differences (before.zones[i], after.zones[i]));
        }
    }

private:
    const juce::String name;

    /** What differs between two themes in what components draw with, in words. */
    static juce::StringArray differences (const wwd::Theme& a, const wwd::Theme& b)
    {
        juce::StringArray out;
        const auto colour = [&] (const juce::String& what, juce::Colour x, juce::Colour y)
        {
            const auto far = [] (int p, int q) { return std::abs (p - q) > 3; };
            if (far (x.getAlpha(), y.getAlpha()) || (x.getAlpha() > 3 && (far (x.getRed(), y.getRed()) || far (x.getGreen(), y.getGreen()) || far (x.getBlue(), y.getBlue()))))
                out.add (what + " " + x.toString() + " -> " + y.toString());
        };
        const auto number = [&] (const juce::String& what, float x, float y, float room = 0.02f)
        {
            if (std::abs (x - y) > room)
                out.add (what + " " + juce::String (x, 3) + " -> " + juce::String (y, 3));
        };
        const auto surface = [&] (const juce::String& n, const wwd::Material& x, const wwd::Material& y)
        {
            number (n + " fill kind", (float) x.fill.kind, (float) y.fill.kind);
            colour (n + " fill", x.fill.main(), y.fill.main());
            if (x.fill.colours.size() > 1 && y.fill.colours.size() > 1)
                colour (n + " fill end", x.fill.colours.back().approx(), y.fill.colours.back().approx());
            colour (n + " tint", x.fill.kind == wwd::Fill::Kind::glass ? x.glass.tint.approx() : juce::Colour(), y.fill.kind == wwd::Fill::Kind::glass ? y.glass.tint.approx() : juce::Colour());
            number (n + " opacity", x.opacity, y.opacity);
            number (n + " outline", x.stroke ? x.stroke->width : 0.0f, y.stroke ? y.stroke->width : 0.0f);
            if (x.stroke && y.stroke)
                colour (n + " outline colour", x.stroke->colour.approx(), y.stroke->colour.approx());
            const auto depth = [&] (const char* which, const std::optional<wwd::Material::Depth>& p, const std::optional<wwd::Material::Depth>& q)
            {
                number (n + which, p ? (float) p->kind + 1 : 0.0f, q ? (float) q->kind + 1 : 0.0f);
                if (p && q)
                {
                    number (n + which + " size", p->size, q->size);
                    using D = wwd::Material::Depth::Kind;
                    const auto first = [] (const wwd::Material::Depth& d) { return (d.kind == D::drop ? d.colour : d.dark).approx().withMultipliedAlpha (d.strength); };
                    colour (n + which + " colour", first (*p), first (*q));
                }
            };
            depth (" shadow", x.shadow, y.shadow);
            depth (" inner", x.inner, y.inner);
            number (n + " glow", x.glow ? x.glow->strength * x.glow->k : 0.0f, y.glow ? y.glow->strength * y.glow->k : 0.0f);
            number (n + " marks", x.decals ? x.decals->size : 0.0f, y.decals ? y.decals->size : 0.0f);
            number (n + " corners", x.fullyRound ? 99.0f : x.radius, y.fullyRound ? 99.0f : y.radius, 1.01f);
            number (n + " grain", x.grain, y.grain);
            number (n + " sheen", x.fill.kind == wwd::Fill::Kind::glass ? x.glass.reflection : x.reflection, y.fill.kind == wwd::Fill::Kind::glass ? y.glass.reflection : y.reflection);
            number (n + " padding", x.padding, y.padding);
            const auto text = [] (const wwd::Material& m) { return m.text ? (float) m.text->kind + 1 : 0.0f; };
            number (n + " text", text (x), text (y));
            if (x.text && y.text)
                colour (n + " text colour", x.text->colour, y.text->colour);
            const auto side = [] (const wwd::Material& m, bool top)
            { const auto c = m.edge ? (top ? m.edge->top : m.edge->bottom) : std::nullopt; return c ? c->approx() : juce::Colour(); };
            colour (n + " top edge", side (x, true), side (y, true));
            colour (n + " bottom edge", side (x, false), side (y, false));
        };
        for (auto role : wwd::materialRoles)
            surface (wwd::roleKey (role), a.material (role), b.material (role));
#define ROLE(r) colour (#r, a.roles.r, b.roles.r)
        ROLE (textPrimary); ROLE (textMuted); ROLE (textFaint); ROLE (textDisabled); ROLE (accent); ROLE (accentDeep); ROLE (accentOn); ROLE (focus);
        ROLE (statePlay); ROLE (stateRecord); ROLE (stateWarning); ROLE (meterOk); ROLE (meterHot); ROLE (meterClip); ROLE (meterPeakHold); ROLE (switchKnob);
        ROLE (knobTrack); ROLE (playhead); ROLE (clipFill); ROLE (clipMidiFill); ROLE (clipWave); ROLE (clipName); ROLE (clipFade); ROLE (clipGain); ROLE (trackLane);
        ROLE (trackAudio); ROLE (trackMidi); ROLE (grid); ROLE (gridBar); ROLE (selectionBox); ROLE (rulerLoop); ROLE (rulerLoopOff); ROLE (beatStepOff);
        ROLE (beatStepOn); ROLE (beatStepShade); ROLE (beatValue); ROLE (beatWave); ROLE (automationLine); ROLE (automationPoint); ROLE (automationOff);
        ROLE (notesRowBlack); ROLE (notesRowScale); ROLE (notesRowRoot); ROLE (notesOutside); ROLE (notesKey); ROLE (notesKeyBlack); ROLE (notesRoot);
        ROLE (browserFolder); ROLE (browserSound); ROLE (browserWave); ROLE (divider); ROLE (surfacePanel); ROLE (surfaceHighlight);
        // surface, card, control, field, window and edge aren't compared: they now come from the surface itself
#undef ROLE
        const auto part = [&] (const juce::String& n, const wwd::Parts& p, const wwd::Parts& q)
        {
            number (n + " clip fill", p.clip.fill, q.clip.fill);           number (n + " clip corners", p.clip.radius, q.clip.radius);
            number (n + " clip outline", p.clip.outline, q.clip.outline);  number (n + " clip glow", p.clip.glow, q.clip.glow);
            number (n + " clip start", p.clip.start, q.clip.start);        number (n + " clip by track", p.clip.trackColour, q.clip.trackColour);
            number (n + " clip wave", (float) p.clip.wave.kind, (float) q.clip.wave.kind);
            number (n + " mark", (float) p.track.mark.shape, (float) q.track.mark.shape); number (n + " mark width", p.track.mark.width, q.track.mark.width);
            number (n + " mark by track", p.track.mark.trackColour, q.track.mark.trackColour);
            number (n + " mark glow", p.track.mark.glow, q.track.mark.glow);
            number (n + " meter", p.meter.width, q.meter.width);           number (n + " ticks", (float) p.meter.ticks, (float) q.meter.ticks);
            number (n + " meter glow", p.meter.glow, q.meter.glow);        number (n + " playhead", p.playhead.width, q.playhead.width);
            number (n + " playhead glow", p.playhead.glow, q.playhead.glow); number (n + " ring", p.knobArc.width, q.knobArc.width);
            number (n + " icon", p.icon.weight, q.icon.weight);
            number (n + " grid lines", (float) p.gridLines, (float) q.gridLines); number (n + " guides", p.screenGuides, q.screenGuides);
            number (n + " divider", p.header.divider, q.header.divider);   number (n + " float", p.floating.darkness, q.floating.darkness);
        };
        part ("parts", a.parts, b.parts);
        for (const auto& [name, p] : a.elementParts)
            if (b.elementParts.contains (name))
                part (name, p, b.elementParts.at (name));
        for (const auto& [name, m] : a.elementMaterials)
            surface (name, m, b.elementMaterials.contains (name) ? b.elementMaterials.at (name) : b.material (wwd::findElement (name.upToFirstOccurrenceOf ("@", false, false))->role.value_or (wwd::MaterialRole::card)));
        number ("gap", (float) a.gap, (float) b.gap);
        number ("text size", a.type.sizes.body, b.type.sizes.body, 0.1f);
        number ("background", (float) a.background.kind, (float) b.background.kind);
        colour ("background base", a.background.base, b.background.base);
        number ("movement", a.background.motion, b.background.motion);
        number ("lights", (float) a.background.lights.size(), (float) b.background.lights.size());
        number ("scanlines", a.post.scanlines, b.post.scanlines);
        number ("bloom", a.post.bloom, b.post.bloom);
        number ("cables", (float) a.cables.style, (float) b.cables.style);
        if (a.trackPalette != b.trackPalette) out.add ("track colours");
        // Not the fonts: they've been chosen anew since (graphics.md "Fonts").
        return out;
    }
};

ShippedLookTest graphiteLook { "Graphite" }, calmLook { "Calm" }, consoleLook { "Console 70" }, lavaLook { "Lava" }, orbitLook { "Orbit" },
    porcelainLook { "Porcelain" }, signalLook { "Signal" }, terminalLook { "Terminal" };

//==============================================================================
class LookTest final : public juce::UnitTest
{
public:
    LookTest() : juce::UnitTest ("Theme language", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("Every font that comes with the app can be read, under the name themes use, and has its licence beside it");
        for (const auto& name : wwd::fonts::choices().bundled)
        {
            const auto family = wwd::fonts::find (name);
            expect (family.has_value() && family->regular != nullptr && family->strong != nullptr, name);
            if (family.has_value() && family->regular != nullptr)
                expect (family->regular->getName().startsWith (name), name + ", not " + family->regular->getName());
            expect (juce::File (WWD_SOURCE_DIR).getSiblingFile ("resources/fonts/" + name.removeCharacters (" ") + "/OFL.txt").existsAsFile(), name);
        }

        beginTest ("What a row of Adjust opens is rows of the register");
        int behind = 0;
        for (const auto& s : windowSettings())
            if (s.more != nullptr)
                for (const auto& one : juce::StringArray::fromTokens (s.more, "|", {}))
                {
                    expect (findRow (one.fromFirstOccurrenceOf ("=", false, false)) != nullptr && one.indexOfChar ('=') > 0, one);
                    ++behind;
                }
        expectEquals (behind, 11);

        beginTest ("The register: every setting has a plain name, a range and a place of its own");
        std::set<juce::String> keys;
        const auto graphite = look ({});
        for (const auto& r : rows())
        {
            expect (keys.insert (r.key).second, r.key + " is there twice");
            expect (juce::String (r.setting->label).isNotEmpty(), r.key);
            const auto ranged = r.setting->type == Type::number || r.setting->type == Type::percent || r.setting->type == Type::corner;
            expect (! ranged || r.setting->max > r.setting->min, r.key + " has no range");
            expect (graphite.get (r).has_value(), r.key + " has no value in Graphite");
        }

        beginTest ("Every element a click can land on is a part of the language, of its own panel's kind");
        for (const auto& e : wwd::allElements())
            expect (wwd::styleMenu::thingOf (e) != nullptr, e.name);
        const auto named = [] (const char* element) { return juce::String (wwd::styleMenu::thingOf (*wwd::findElement (element))->key); };
        expectEquals (named ("mixer/strip"), juce::String ("strip"));
        expectEquals (named ("notes/button"), juce::String ("button"));
        expectEquals (named ("arrangement"), juce::String ("tracks"));
        expectEquals (named ("arrangement/track"), juce::String ("lanes"));

        beginTest ("Search finds every setting by its plain name, and lists what is set rather than what follows it");
        for (const auto& r : rows())
        {
            const auto name = (r.thing != nullptr ? juce::String (r.thing->label) + " " : juce::String()) + r.setting->label;
            const auto hits = find (graphite, name).rows;
            expect (std::find (hits.begin(), hits.end(), &r) != hits.end(), name + " isn't found");
        }
        const auto glow = find (graphite, "glow");
        expect (glow.matches > 80 && glow.rows.size() < 20, juce::String (glow.matches) + " match, " + juce::String ((int) glow.rows.size()) + " shown");
        expect (find (graphite, "radius").matches > 0 && find (graphite, "transparent").matches > 0);
        expect (find (graphite, "strips").things.front() == findThing ("strip"));
        expect (find (graphite, "  ").matches == 0 && find (graphite, "zzz").matches == 0);

        beginTest ("Values: numbers, colours, functions, names");
        is ("corners: (4 + 2) * 2 - 24 / 4", "corners", "6");
        is ("corners: min(20, max(3, 8))", "corners", "8");
        is ("glass: 30%", "glass", "30%");
        is ("accent: #F80", "accent", "#FF8800");
        is ("accent: #FF0000@50%", "accent", "#FF0000@50%");
        is ("accent: mix(#000000, #FFFFFF, 50%)", "accent", "#808080");
        is ("accent: lighter(#000000, 100%)", "accent", "#FFFFFF");
        is ("accent: darker(#FFFFFF, 100%)", "accent", "#000000");
        is ("accent: readable(#FFFFFF)", "accent", "#101114");
        is ("let rain = #5B8CFF\naccent: rain", "accent", "#5B8CFF");
        is ("accent: #112233\ncard.fill: accent", "card.fill", "#112233");
        is ("corners: 12\nbutton.corners: corners / 2", "button.corners", "6");
        is ("corners: 12\nbutton { corners: corners / 2 }", "button.corners", "6");
        is ("knob.corners: round", "knob.corners", "round");
        is ("card.fill: gradient(180, #FFFFFF, #000000)", "card.fill", "gradient(180, #FFFFFF, #000000)");
        is ("card.fill: radial(35%, 30%, #FFFFFF, #000000)", "card.fill", "radial(35%, 30%, #FFFFFF, #000000)");
        is ("background.lights: light(20%, 30%, 50%, #FF0000@50%)", "background.lights", "light(20%, 30%, 50%, #FF0000@50%)");
        is ("card.fill: mix(backdrop, #FFFFFF, 60%)@40%", "card.fill", "mix(backdrop, #FFFFFF, 60%)@40%");
        is ("marks: 1\ncard.marks: mark(\"a.svg\")", "card.marks", "mark(\"a.svg\")");
        is ("padding: 1\ncard.padding: inset", "card.padding", "8");
        expectEquals ((int) look ("tracks: spread(0, 300, 75%, 60%, 8)").window ("tracks")->items.size(), 8);

        beginTest ("Which line wins");
        // Narrowest first; each beats the one after it, whichever is written first.
        const juce::StringArray order { "in mixer { strip.fill: # }", "strip.fill: #", "in mixer { card.fill: # }", "card.fill: #", "in mixer { all.fill: # }", "all.fill: #" };
        for (int i = 0; i + 1 < order.size(); ++i)
            for (const auto flip : { false, true })
            {
                const auto a = order[i].replace ("#", "#111111"), b = order[i + 1].replace ("#", "#222222");
                auto sheets = theme ({});
                sheets.push_back (read (flip ? b + "\n" + a : a + "\n" + b));
                sheets.back().mine = true;
                expectEquals (written (*Look (std::move (sheets)).get (*findThing ("strip"), "fill", "mixer"), Type::fill), juce::String ("#111111"), order[i]);
            }
        is ("card.fill: #111111\ncard.fill: #222222", "card.fill", "#222222");
        is ("when dark { card.fill: #111111 }\ncard.fill: #222222", "card.fill", "#111111");
        is ("when light { card.fill: #111111 }\ncard.fill: #222222", "card.fill", "#222222");
        {
            auto sheets = theme ("in mixer { strip.fill: #111111 }");
            sheets.push_back (read ("all.fill: #222222"));
            sheets.back().mine = true;
            expectEquals (written (*Look (std::move (sheets)).get (*findThing ("strip"), "fill", "mixer"), Type::fill), juce::String ("#222222"), "yours beats the theme at any width");
        }
        expectEquals (written (*look ("in tracks, notes { card.fill: #111111 }").get (*findThing ("card"), "fill", "notes"), Type::fill), juce::String ("#111111"));
        expectEquals (written (*look ("button.fill: #111111\nsource.corners: 2").get (*findThing ("source"), "corners", {}, true), Type::corner), juce::String ("2"));

        beginTest ("An older theme's glow on a selection is read without a word");
        expect (look ("selection.glow: 8\nrange { glow: 4 }").problems().back().empty());

        beginTest ("Problems say the line and what to do, and the rest goes on");
        says ("accent: magent\nlet magenta = #FF00FF", 2, "There is no colour called \"magent\". Did you mean \"magenta\"?");
        says ("strip.fil: #111111", 2, "There is no setting called \"strip.fil\". Did you mean \"strip.fill\"?");
        says ("card.corners: 90", 2, "Corners goes from 0 to 32");
        says ("let a = b\nlet b = a\ncorners: a", 2, "This value is worked out from itself");
        says ("corners: corners", 2, "This value is worked out from itself");
        says ("accent = #111111", 2, "This line isn't \"name: value\"");
        says ("in mixr { card.fill: #111111 }", 2, "There is no panel called \"mixr\". Did you mean \"mixer\"?");
        says ("card {", 2, "A { is never closed");
        says ("}", 2, "This } closes nothing");
        says ("accent: mx(#FFFFFF, #000000, 3%)", 2, "There is no \"mx()\". Did you mean \"mix\"?");
        says ("card.shape: rased", 2, "Shape is one of: flat, raised, soft, sunk, bevel, pressed");
        says ("let accent = 3", 2, "\"accent\" is already the name of a setting; pick another");
        says ("card { let a = 3 }", 2, "A name is the same everywhere: put this line outside the { }");
        says ("in mixer, { card.fill: #111111 }", 2, "\"in\" needs a panel: in mixer { }, or several with commas between them");
        is ("card.fill: #111111\nin { card.fill: #222222 }", "card.fill", "#111111");
        expect (look ("mode: drak").isDark());
        expect (look ("mode: light\nmode: drak").isDark() == false);
        expect (! look ("accent: " + juce::String::repeatedString ("(", 100000)).problems().back().empty());
        {
            juce::String doubling = "let a0 = mix(backdrop, #FFFFFF, 50%)\n";
            for (int i = 1; i < 50; ++i)
                doubling << "let a" << i << " = mix(a" << (i - 1) << ", a" << (i - 1) << ", 50%)\n";
            expect (! look (doubling + "card.fill: a49").problems().back().empty());
        }
        {
            auto sheets = theme ("let heat = 60% control \"Heat\" 0%..100%\nbutton.glow: heat");
            sheets.push_back (read ("let heat = nonsense"));
            sheets.back().mine = true;
            expectWithinAbsoluteError (Look (std::move (sheets)).get (*findThing ("button"), "glow")->number, 0.6, 0.001);
        }
        {
            juce::String chain;   // each name in both themes, and the last can't be read: every one is tried once
            for (int i = 1; i < 45; ++i)
                chain << "let n" << i << " = n" << (i + 1) << "\n";
            chain << "let n45 = nonsense";
            auto sheets = theme (chain);
            sheets.push_back (read (chain + "\ncorners: n1"));
            expect (! Look (std::move (sheets)).problems().back().empty());
        }
        {
            juce::String big = "let a0 = 1000000000\n";
            for (int i = 1; i < 8; ++i)
                big << "let a" << i << " = a" << (i - 1) << " * a" << (i - 1) << "\n";
            says (big + "corners: a7 - a7", 7, "This number is too big");
        }
        expect (! look ("corners: " + juce::String::repeatedString ("1", 5000)).problems().back().empty());
        says ("corners: 4 / 0", 2, "Nothing can be divided by 0");
        is ("card.corners: 4\nstrip.corners: 99", "strip.corners", "4");   // the next line that applies stands in
        is ("nonsense\ncard.corners: 4", "card.corners", "4");

        beginTest ("A name with a slider");
        {
            const auto l = look ("let heat = 60% control \"Heat\" 0%..100%\nbutton.glow: heat * 50%");
            expectEquals ((int) l.controls().size(), 1);
            expectEquals (l.controls()[0].name.label, juce::String ("Heat"));
            expectWithinAbsoluteError (l.controls()[0].value, 0.6, 0.001);
            expectWithinAbsoluteError (l.get (*findThing ("button"), "glow")->number, 0.3, 0.001);
        }

        beginTest ("The other mode: greys turn over, colours and faint lines stay");
        {
            auto sheets = theme ("mode: dark\ncard.fill: #202020\naccent: #FF3D9A\ncard.outline.color: #FFFFFF@10%");
            sheets.push_back (read ("mode: light\nbutton.fill: #303030"));
            sheets.back().mine = true;
            const Look l (std::move (sheets));
            expect (! l.isDark() && ! l.isNative());
            const auto text = [&] (const char* key) { return written (*l.get (*findRow (key)), Type::colour); };
            expectEquals (text ("card.fill"), juce::String ("#DFDFDF"));
            expectEquals (text ("accent"), juce::String ("#FF3D9A"));
            expectEquals (text ("card.outline.color"), juce::String ("#FFFFFF@10%"));
            expectEquals (text ("button.fill"), juce::String ("#303030"), "yours is what you said");
            expectEquals (text ("keys.white"), juce::String ("#D9DBDF"), "white keys stay white");
        }
        {   // a pale accent or warning is made to show on white
            auto sheets = theme ("mode: dark\nbackground: #000000\naccent: #C6FF3D\nwarning: #E3B341");
            sheets.push_back (read ("mode: light"));
            sheets.back().mine = true;
            const Look l (std::move (sheets));
            const auto painted = paint (l);
            const auto t = wwd::resolveMerged (painted.window, painted.zones).theme;
            for (auto c : { t.roles.accent, t.roles.stateWarning })
                expect (wwd::contrastRatio (c, wwd::over (t.roles.surface, t.background.base)) >= 3.0, c.toString());
        }
        {   // on top of a theme made for both modes, only the child's greys turn
            std::vector<Sheet> sheets { shipped().front(), read ("theme \"Child\" from Graphite\ncard.fill: #202020"), read ("mode: light") };
            sheets.back().mine = true;
            const Look l (std::move (sheets));
            expect (! l.isDark());
            expectEquals (written (*l.get (*findRow ("card.fill")), Type::colour), juce::String ("#DFDFDF"));
        }

        beginTest ("Changing a line keeps everything else");
        const juce::String file = "// mine\naccent: #111111   // the main one\ncard {\n  fill: #222222\n  corners: 4\n}\nin mixer { strip.fill: #333333 }\n";
        expectEquals (withLine (file, "accent", {}, "#ABCDEF", "dark"), file.replace ("#111111", "#ABCDEF"));
        expectEquals (withLine (file, "card.corners", {}, "9", "dark"), file.replace ("corners: 4", "corners: 9"));
        expectEquals (withLine (file, "strip.fill", "mixer", "#ABCDEF", "dark"), file.replace ("#333333", "#ABCDEF"));
        expectEquals (withLine (file, "strip.fill", {}, "#ABCDEF", "dark"), file + "strip.fill: #ABCDEF\n");
        expectEquals (withLine ("accent: #111111", "strip.fill", "mixer", "#ABCDEF", "dark"), juce::String ("accent: #111111\nin mixer { strip.fill: #ABCDEF }\n"));
        expectEquals (withoutLine (file, "strip.fill", "mixer", "dark"), file.replace ("in mixer { strip.fill: #333333 }\n", ""));
        expectEquals (withoutLine (file, "card.corners", {}, "dark"), file.replace ("  corners: 4\n", ""));
        expectEquals (withoutLine (withLine (file, "gap", {}, "4", "dark"), "gap", {}, "dark"), file);
        const juce::String both = "in tracks, notes { card.fill: #111111 }\n";   // one panel's change leaves the other's
        expectEquals (withLine (both, "card.fill", "notes", "#222222", "dark"), both + "in notes { card.fill: #222222 }\n");
        expectEquals (withName ("let heat = 60% control \"Heat\" 0%..100%", "heat", "20%"), juce::String ("let heat = 20% control \"Heat\" 0%..100%"));
        expectEquals (withoutLine (both, "card.fill", "notes", "dark"), juce::String ("in tracks { card.fill: #111111 }\n"));
        // What's left still says what it said.
        const auto left = [&] (const juce::String& text, const char* key, const char* gone, const char* stays)
        {
            const auto after = read (withoutLine (text, key, {}, "dark"));
            expect (after.problems.empty(), text);
            const auto has = [&] (const juce::String& k) { return std::any_of (after.lines.begin(), after.lines.end(), [&] (const Line& l) { return l.key == k; }); };
            expect (! has (gone) && has (stays), text + " became " + after.text);
        };
        left ("card { fill: #111111 } button { fill: #222222 }", "card.fill", "card.fill", "button.fill");
        left ("card { fill: #111111 } button { fill: #222222 }", "button.fill", "button.fill", "card.fill");
        left ("card { corners: 4 } accent: #111111", "card.corners", "card.corners", "accent");
        left ("card { corners: 4 } accent: #111111", "accent", "accent", "card.corners");
        // The line for the mode you're looking at is the one that decides, so it's the one that changes.
        const juce::String modes = "when light { accent: #111111 }\naccent: #222222\n";
        expectEquals (withLine (modes, "accent", {}, "#ABCDEF", "light"), modes.replace ("#111111", "#ABCDEF"));
        expectEquals (withLine (modes, "accent", {}, "#ABCDEF", "dark"), modes.replace ("#222222", "#ABCDEF"));
        // A block left open doesn't swallow the new line.
        const auto open = read (withLine ("card {\n  corners: 4", "accent", {}, "#ABCDEF", "dark"));
        expect (open.problems.empty() && open.lines.back().key == "accent", open.text);

beginTest ("The code offers what can stand at the caret");
        const auto offers = [] (const juce::String& before, const juce::String& rest = {})
        {
            const auto l = look ("let heat = 40%\n");
            juce::StringArray out;
            for (const auto& i : complete (l, before + rest, before.length()).items)
                out.add (i.insert);
            return out;
        };
        expect (offers ("cor").contains ("corners: "));
        expect (offers ("str").contains ("strip."));
        expect (offers ("strip.cor") == juce::StringArray { "strip.corners: " }, offers ("strip.cor").joinIntoString ("|"));
        expect (offers ("button {\n  glo", "\n}\n").contains ("glow: "), "in a block, without the part's name");
        expect (! offers ("button {\n  glo", "\n}\n").contains ("button.glow: "));
        expect (offers ("in mix").contains ("mixer"));
        expect (offers ("strip.corners: ").contains ("round"));
        expect (offers ("glass: he").contains ("heat"), "a name of the theme's");
        expect (offers ("strip.shape: ra").contains ("raised"));
        expect (offers ("strip.fill: mi").contains ("mix ("));
        expect (offers ("// cor").isEmpty());
        expect (offers ("text.font: \"In").isEmpty());
        for (const auto& r : rows())
            if (r.thing == nullptr)
                expect (offers (r.key.dropLastCharacters (1)).contains (r.key + ": "), r.key);

        beginTest ("The code says what a setting is, and the guide lists every one");
        expect (explain (*findRow ("strip.corners")).startsWith ("Mixer strips, Corners: "), explain (*findRow ("strip.corners")));
        expect (explain (*findRow ("strip.corners")).contains ("or round"));
        const auto all = reference();
        expect (! all.containsAnyOf ("{}"), "braces are the guide's own");
        for (const auto& setting : windowSettings())
            expect (all.contains ("- " + juce::String (setting.key) + ": "), setting.key);
        for (const auto& t : things())
            expect (all.contains (juce::String ("- ") + t.key + ": ") || all.contains (juce::String ("- ") + t.key + "."), t.key);

        beginTest ("The first line, who made it, and odd text");
        const auto s = read ("theme \"Night Bus\" from Graphite\nby \"Sam\"   version 1.2   licence \"CC BY 4.0\"\n");
        expectEquals (s.name + "|" + s.from + "|" + s.by + "|" + s.version + "|" + s.licence, juce::String ("Night Bus|Graphite|Sam|1.2|CC BY 4.0"));
        expect (s.problems.empty());
        auto random = getRandom();   // nothing typed can hang or crash it
        for (int i = 0; i < 200; ++i)
        {
            juce::String text;
            for (int n = random.nextInt (60); --n >= 0;)
                text += juce::StringArray { "accent", ":", " ", "{", "}", "(", ")", "#12", "mix", ",", "@", "%", "\"", "\n", "in ", "when ", "let ", "=", "9", "-", "/", "card." }[random.nextInt (22)];
            const Look l (theme (text));
            l.problems();
            l.get (*findRow ("card.fill"));
        }
        expect (true);
    }

private:
    static std::vector<Sheet> theme (const juce::String& lines)
    {
        std::vector<Sheet> out { shipped().front() };
        out.push_back (read ("theme \"Test\" from Graphite\n" + lines));
        return out;
    }
    static Look look (const juce::String& lines) { return Look (theme (lines)); }

    void is (const juce::String& lines, const char* key, const juce::String& expected)
    {
        const auto* row = findRow (key);
        const auto v = look (lines).get (*row);
        expectEquals (v ? written (*v, row->setting->type) : juce::String ("nothing"), expected, lines);
    }

    void says (const juce::String& lines, int line, const juce::String& expected)
    {
        juce::StringArray all;
        const auto l = look (lines);
        const auto problems = l.problems();
        for (const auto& p : problems.back())
            all.add (p.shown());
        expect (all.contains ("Line " + juce::String (line) + ": " + expected) || all.contains ("Line " + juce::String (line + 1) + ": " + expected),
                lines + " said: " + all.joinIntoString (" / "));
    }
};

LookTest lookTest;
} // namespace
