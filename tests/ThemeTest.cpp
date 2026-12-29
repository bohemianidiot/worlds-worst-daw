#include "ui/Panel.h"
#include "ui/theme/Icons.h"
#include "TestEngine.h"
#include "ui/theme/ThemeManager.h"
#include "ui/theme/Material.h"
#include "ui/theme/RenderCaches.h"
#include "ui/theme/PostEffect.h"
#include "ui/theme/ThemeLookAndFeel.h"
#include "ui/theme/TrackMark.h"
#include "BinaryData.h"
#include <set>

namespace
{
using wwd::contrastRatio;
using wwd::MaterialRole;
using wwd::Zone;

juce::var parse (const char* json) { return juce::JSON::parse (juce::String (json)); }

/** Graphite with a user file (or a draft) over it, as the app resolves a user theme. */
wwd::ResolvedTheme overGraphite (const char* json, const char* draft = nullptr)
{
    return wwd::resolveTheme ({ wwd::ThemeManager::graphiteFile(), { "test", parse (json), false } },
                              draft != nullptr ? parse (draft) : juce::var());
}

bool close (juce::Colour a, juce::Colour b, int tolerance = 1)
{
    return std::abs (a.getRed() - b.getRed()) <= tolerance && std::abs (a.getGreen() - b.getGreen()) <= tolerance
           && std::abs (a.getBlue() - b.getBlue()) <= tolerance && std::abs (a.getAlpha() - b.getAlpha()) <= tolerance;
}

class ShippedThemeTest final : public juce::UnitTest
{
public:
    ShippedThemeTest() : UnitTest ("Theme: shipped theme is complete", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("graphite.json defines every token, and every value is valid");
        const auto json = juce::JSON::parse (juce::String::fromUTF8 (BinaryData::graphite_json, BinaryData::graphite_jsonSize));
        expect (json.isObject());
        expectEquals (wwd::missingTokens (json).joinIntoString (", "), juce::String());

        const auto resolved = wwd::ThemeManager::graphite();
        expectEquals (resolved.problems.joinIntoString (", "), juce::String());
        expectEquals (resolved.theme.name, juce::String ("Graphite"));
        expectEquals (resolved.theme.type.fonts.ui.name, juce::String ("IBM Plex Sans"));
        expect (resolved.theme.type.fonts.readout.regular != nullptr && resolved.theme.type.fonts.readout.strong != nullptr);
        expect (resolved.theme.roles.accent == juce::Colour (0xff3fc1c9));   // via the palette entry "accent"

        beginTest ("Every stock look resolves over Graphite with zero problems");
        for (const auto& look : wwd::lookNames())
        {
            const auto r = overGraphite ((R"({ "adjust": { "look": ")" + look + R"(" } })").toRawUTF8());
            expectEquals (r.problems.joinIntoString (", "), juce::String(), look);
        }
    }
};

class FormatOneTest final : public juce::UnitTest
{
public:
    FormatOneTest() : UnitTest ("Theme: format 1 still loads", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("Graphite v1 and Graphite v2 resolve to equal paint");
        const auto v1 = wwd::resolveTheme ({ { "Graphite", juce::JSON::parse (juce::File (WWD_TEST_DATA).getChildFile ("graphite-v1.json")), true } });
        const auto v2 = wwd::resolveTheme ({ wwd::ThemeManager::graphiteFile() });
        expectEquals (v1.problems.joinIntoString (", "), juce::String());
        expect (wwd::sameTokens (v1.theme, v2.theme));

        const auto sameFill = [&] (const wwd::Material& a, const wwd::Material& b, const juce::String& what)
        {
            expect (a.fill.kind == b.fill.kind, what);
            expectEquals ((int) a.fill.colours.size(), (int) b.fill.colours.size(), what);
            for (size_t i = 0; i < std::min (a.fill.colours.size(), b.fill.colours.size()); ++i)
                expect (a.fill.colours[i].approx() == b.fill.colours[i].approx(), what);
            expect (a.edge.has_value() == b.edge.has_value(), what);
            if (a.edge && b.edge)
            {
                expect (a.edge->top.has_value() == b.edge->top.has_value() && a.edge->bottom.has_value() == b.edge->bottom.has_value(), what);
                if (a.edge->top && b.edge->top)
                    expect (close (a.edge->top->approx(), b.edge->top->approx()), what + " edge top");
                if (a.edge->bottom && b.edge->bottom)
                    expect (close (a.edge->bottom->approx(), b.edge->bottom->approx()), what + " edge bottom");
            }
        };
        for (auto role : { MaterialRole::raised, MaterialRole::active, MaterialRole::inset, MaterialRole::knob })
            sameFill (v1.theme.material (role), v2.theme.material (role), wwd::roleKey (role));
        sameFill (v1.zone (Zone::transport).material (MaterialRole::panel), v2.zone (Zone::transport).material (MaterialRole::panel), "transport panel");
    }
};

class ContrastTest final : public juce::UnitTest
{
public:
    ContrastTest() : UnitTest ("Theme: Graphite text contrast (WCAG)", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("contrastRatio");
        expectWithinAbsoluteError (contrastRatio (juce::Colours::black, juce::Colours::white), 21.0, 1e-9);
        expectWithinAbsoluteError (contrastRatio (juce::Colour (0xff3fc1c9), juce::Colour (0xff3fc1c9)), 1.0, 1e-9);

        const auto t = wwd::ThemeManager::graphite().theme;
        const auto& r = t.roles;
        const auto ends = [&] (MaterialRole role)
        {
            std::vector<juce::Colour> out;
            for (const auto& c : t.material (role).fill.colours)
                out.push_back (c.approx());
            return out;
        };

        const auto check = [&] (const juce::String& token, juce::Colour text, std::vector<juce::Colour> backgrounds, double minimum)
        {
            for (auto background : backgrounds)
                expect (contrastRatio (text, background) >= minimum,
                        token + " on " + background.toDisplayString (false) + ": "
                            + juce::String (contrastRatio (text, background), 2) + " < " + juce::String (minimum));
        };

        beginTest ("Main and secondary text: 4.5:1");
        std::vector surfaces { r.surfaceWindow, r.surfaceStrip, r.surfacePanel, r.surfaceField };
        for (auto role : { MaterialRole::raised, MaterialRole::inset })
            for (auto c : ends (role))
                surfaces.push_back (c);
        check ("text.primary", r.textPrimary, surfaces, 4.5);
        check ("text.muted", r.textMuted, surfaces, 4.5);

        beginTest ("Accent, play and warning: 4.5:1");
        check ("accent", r.accent, ends (MaterialRole::raised), 4.5);
        check ("state.play", r.statePlay, ends (MaterialRole::raised), 4.5);
        check ("accent.on", r.accentOn, { r.accent }, 4.5);
        check ("state.warning", r.stateWarning, { r.surfaceStrip }, 4.5);

        beginTest ("Faint text: 3:1");
        auto faint = ends (MaterialRole::raised);
        for (auto c : ends (MaterialRole::inset))
            faint.push_back (c);
        faint.push_back (r.surfacePanel);
        check ("text.faint", r.textFaint, faint, 3.0);
    }
};

class ValidationTest final : public juce::UnitTest
{
public:
    ValidationTest() : UnitTest ("Theme: validation and colours", "WorldsWorstDAW") {}

    void runTest() override
    {
        const auto graphite = wwd::resolveTheme ({ wwd::ThemeManager::graphiteFile() }).theme;

        beginTest ("A bad hex is a problem and keeps the parent's value");
        {
            const auto r = overGraphite (R"({ "roles": { "accent": "#3FC1C", "edge": "#112233" } })");
            expectEquals (r.problems.joinIntoString ("|"), juce::String ("roles.accent \"#3FC1C\" isn't a colour"));
            expect (r.theme.roles.accent == graphite.roles.accent);
            expect (r.theme.roles.edge == juce::Colour (0xff112233));
        }

        beginTest ("A theme draws icons its own way: stroked, or filled; a wrong path or name is a problem");
        {
            const auto r = overGraphite (R"({ "icons": { "mute": "M0 0 L16 16", "solo": "fill:M0 0 L16 0 L16 16 Z", "takes": "zzz", "mutt": "M0 0 L16 16" } })");
            expectEquals (r.problems.size(), 2);
            expect (r.problems.joinIntoString ("|").contains ("icons.takes") && r.problems.joinIntoString ("|").contains ("icons.mutt"));
            expect (wwd::iconNamed (r.theme, "mute").line.getBounds() == juce::Rectangle<float> (1.0f, 1.0f));
            expect (wwd::iconNamed (r.theme, "solo").line.isEmpty() && ! wwd::iconNamed (r.theme, "solo").solid.isEmpty());
            for (const auto& name : wwd::iconNames())
            {
                const auto icon = wwd::iconNamed (graphite, name);
                const auto box = icon.line.getBounds().getUnion (icon.solid.getBounds());
                expect (! box.isEmpty() && juce::Rectangle<float> (1.0f, 1.0f).contains (box), name);
            }
        }

        beginTest ("A selection stands out in every zone of every preset");
        for (const auto& preset : wwd::ThemeManager::presets())
        {
            const auto r = wwd::resolveTheme ({ wwd::ThemeManager::graphiteFile(), preset });
            for (auto zone : wwd::themedZones)
            {
                const auto& t = r.zone (zone);
                const auto under = wwd::over (t.roles.surface, t.background.base);
                const auto ratio = wwd::contrastRatio (wwd::over (t.parts.selection.colour.value_or (wwd::selectionColour (t)), under), under);
                expect (ratio >= 3.0, preset.name + ", " + wwd::zoneKey (zone) + ": " + juce::String (ratio, 2));
            }
        }

        beginTest ("An out-of-range number is a problem");
        {
            const auto r = overGraphite (R"({ "space": { "m": 65 }, "materials": { "raised": { "opacity": 1.5 } }, "line": "x" })");
            expectEquals (r.problems.size(), 3);
            expectEquals (r.problems[0], juce::String::fromUTF8 ("space.m \"65\" is out of range (0\xe2\x80\x93" "64)"));
            expectEquals (r.problems[1], juce::String::fromUTF8 ("materials.raised.opacity \"1.5\" is out of range (0\xe2\x80\x93" "1)"));
            expect (r.problems[2].endsWith ("isn't a number"));
            expectEquals (r.theme.space.m, graphite.space.m);
            expectEquals (r.theme.material (MaterialRole::raised).opacity, 1.0f);
        }

        beginTest ("An unknown key is a problem");
        {
            const auto r = overGraphite (R"({ "roles": { "acent": "#FF0000" }, "sise": { "row": 20 } })");
            expectEquals (r.problems.joinIntoString ("|"),
                          juce::String ("roles.acent \"#FF0000\" isn't a known key|sise.row \"20\" isn't a known key"));
            expect (wwd::sameTokens (r.theme, graphite));
        }

        beginTest ("A role may name another role; a loop is a problem");
        {
            expect (overGraphite (R"({ "roles": { "focus": "accent" } })").theme.roles.focus == graphite.roles.accent);
            const auto r = overGraphite (R"({ "roles": { "focus": "focus" } })");
            expect (r.problems.size() == 1 && r.problems[0].startsWith ("roles.focus"));
            expect (r.theme.roles.focus == graphite.roles.focus);
        }

        beginTest ("mix and @");
        {
            const auto r = overGraphite (R"J({ "roles": { "focus": "mix(#000000, #FFFFFF, 0.5)", "edge": "#FF0000@0.5" } })J");
            expect (r.problems.isEmpty());
            expect (close (r.theme.roles.focus, juce::Colour (0xff808080)));
            expect (close (r.theme.roles.edge, juce::Colour (0x80ff0000)));
        }

        beginTest ("backdrop outside a material is a problem; inside one it's fine");
        {
            expectEquals (overGraphite (R"({ "roles": { "edge": "backdrop" } })").problems.size(), 1);
            const auto r = overGraphite (R"J({ "materials": { "card": { "fill": "mix(backdrop, #FFFFFF, 0.5)" } } })J");
            expect (r.problems.isEmpty());
            expect (r.theme.material (MaterialRole::card).fill.colours.front().usesBackdrop());
        }

        beginTest ("A selection's glow in an older theme is read without a word (it isn't drawn any more), and the rest of its look is kept");
        {
            const auto r = overGraphite (R"({ "parts": { "selection": { "glow": 8, "width": 2 } }, "elements": { "arrangement/range": { "glow": 8 } } })");
            expectEquals (r.problems.joinIntoString ("|"), juce::String());
            expectEquals (r.theme.parts.selection.width, 2.0f);
        }

        beginTest ("An unknown font is a problem");
        {
            const auto r = overGraphite (R"({ "type": { "fonts": { "ui": "No Such Font 123" } } })");
            expectEquals (r.problems.joinIntoString ("|"),
                          juce::String ("type.fonts.ui \"No Such Font 123\" isn't an installed font"));
            expectEquals (r.theme.type.fonts.ui.name, juce::String ("Inter"));
        }

        beginTest ("Colours named by palette follow a palette change");
        {
            const auto r = overGraphite (R"({ "palette": { "accent": "#FF0000" } })");
            expect (r.problems.isEmpty());
            expect (r.theme.roles.accent == juce::Colour (0xffff0000));
            // Graphite's accent shades follow, so no teal is left behind (focus, highlight, switches, the loop).
            expect (close (r.theme.roles.accentDeep, juce::Colour (0xffb80000)));
            expect (close (r.theme.roles.focus, juce::Colour (0xff7d0000)));
            expect (close (r.theme.roles.rulerLoop, r.theme.roles.focus) && close (r.theme.roles.surfaceHighlight, r.theme.roles.focus));
        }
    }
};

class MergingTest final : public juce::UnitTest
{
public:
    MergingTest() : UnitTest ("Theme: merging, zones and adjust", "WorldsWorstDAW") {}

    void runTest() override
    {
        const auto graphite = wwd::ThemeManager::graphite();

        beginTest ("Merging: null clears a stroke, radial replaces linear, unset keeps, arrays replace");
        {
            const auto r = overGraphite (R"({ "materials": { "raised": { "stroke": null, "fill": { "radial": ["#FF0000", "#00FF00"] } } }, "tracks": ["#FF0000"] })");
            expect (r.problems.isEmpty());
            const auto& m = r.theme.material (MaterialRole::raised);
            expect (! m.stroke.has_value());
            expect (m.fill.kind == wwd::Fill::Kind::radial);
            expect (m.edge.has_value());   // not named, so the parent's
            expectEquals ((int) r.theme.trackPalette.size(), 1);
        }

        beginTest ("Zones: a zone's palette changes a derived role there only");
        {
            const auto r = overGraphite (R"J({ "roles": { "accent.deep": "mix(accent, #000000, 0.5)" }, "zones": { "mixer": { "palette": { "accent": "#FF0000" } } } })J");
            expect (r.problems.isEmpty());
            expect (close (r.zone (Zone::mixer).roles.accentDeep, juce::Colour (0xff800000)));
            expect (r.zone (Zone::arrangement).roles.accent == graphite.theme.roles.accent);
        }

        beginTest ("Zones: zoneColours false drops a preset's zone palettes; your own still wins");
        {
            const auto preset = juce::JSON::parse (R"({ "zones": { "mixer": { "palette": { "accent": "#FF0000" } } } })");
            const auto chain = [&] (const char* mine)
            {
                return wwd::resolveTheme ({ wwd::ThemeManager::graphiteFile(), { "preset", preset, true },
                                            { "mine", juce::JSON::parse (mine), false } });
            };
            expect (chain ("{}").zone (Zone::mixer).roles.accent == juce::Colour (0xffff0000));
            const auto off = chain (R"({ "adjust": { "zoneColours": false } })");
            expect (off.problems.isEmpty());
            expect (off.zone (Zone::mixer).roles.accent == graphite.theme.roles.accent);
            const auto own = chain (R"({ "adjust": { "zoneColours": false }, "zones": { "mixer": { "palette": { "accent": "#00FF00" } } } })");
            expect (own.zone (Zone::mixer).roles.accent == juce::Colour (0xff00ff00));
        }

        beginTest ("Zones: zone colours from tracks, a zone look under the zone's edits, background is window-wide");
        {
            const auto tracks = overGraphite (R"({ "adjust": { "zoneColours": "tracks" } })");
            for (size_t i = 0; i < wwd::themedZones.size(); ++i)   // Notes, Audio, Session and Guide show their old zone's (6.1)
            {
                const auto shown = std::find (wwd::themedZones.begin(), wwd::themedZones.end(), wwd::oldZone (wwd::themedZones[i]));
                expect (tracks.zone (wwd::themedZones[i]).roles.accent == tracks.theme.trackColour ((int) (shown - wwd::themedZones.begin())));
            }

            const auto look = overGraphite (R"({ "zones": { "devices": { "adjust": { "look": "flat" }, "materials": { "card": { "radius": 2 } } } } })");
            expect (look.problems.isEmpty());
            expectEquals (look.zone (Zone::devices).material (MaterialRole::card).radius, 2.0f);
            expect (! look.zone (Zone::devices).material (MaterialRole::active).edge.has_value());   // flat's, not Graphite's

            const auto bg = overGraphite (R"({ "zones": { "mixer": { "background": { "base": "#FF0000" } } } })");
            expectEquals (bg.problems.size(), 1);
        }

        beginTest ("Zones: window post reaches every zone, a zone's replaces it, null restores it");
        {
            const auto r = overGraphite (R"({ "post": { "dither": 0.5 }, "zones": { "mixer": { "post": { "bloom": 0.3 } } } })");
            expectEquals (r.zone (Zone::arrangement).post.dither, 0.5f);
            expectEquals (r.zone (Zone::mixer).post.bloom, 0.3f);
            expectEquals (r.zone (Zone::mixer).post.dither, 0.0f);
            const auto restored = overGraphite (R"({ "post": { "dither": 0.5 }, "zones": { "mixer": { "post": { "bloom": 0.3 } } } })",
                                                R"({ "zones": { "mixer": { "post": null } } })");
            expectEquals (restored.zone (Zone::mixer).post.dither, 0.5f);
            expectEquals (restored.zone (Zone::mixer).post.bloom, 0.0f);
        }

        beginTest ("A track's mark is a bar unless a theme says dot or wash, and only a dot moves the name");
        {
            using Shape = wwd::Parts::Track::Mark::Shape;
            const auto markOf = [&] (const char* json) { const auto r = overGraphite (json); expect (r.problems.isEmpty()); return r.theme.parts.track.mark; };
            const auto bar = markOf ("{}"), dot = markOf (R"({ "parts": { "track": { "mark": { "shape": "dot" } } } })"),
                       wash = markOf (R"({ "parts": { "track": { "mark": { "shape": "wash", "wash": 0.5 } } } })");
            expect (bar.shape == Shape::bar && dot.shape == Shape::dot && wash.shape == Shape::wash);
            expectEquals (wash.wash, 0.5f);
            const auto t = overGraphite ("{}").theme;
            expect (wwd::trackMarkRoom (t, bar) == 0 && wwd::trackMarkRoom (t, wash) == 0 && wwd::trackMarkRoom (t, dot) > 0);
        }

        beginTest ("Curves, drop places and floats are elements of their own: an edit to one reaches only it");
        {
            const auto r = overGraphite (R"({ "elements": { "window/drop": { "wash": 0.5, "color": "#FF0000" },
                                                            "arrangement/automation": { "width": 3, "fill": 0.2 } } })");
            expect (r.problems.isEmpty(), r.problems.joinIntoString ("; "));
            expectEquals (r.theme.partsOf ("window/drop").drop.wash, 0.5f);
            expect (r.theme.partsOf ("window/drop").drop.colour == juce::Colour (0xffff0000));
            expectEquals (r.theme.parts.drop.wash, 0.25f);
            expectEquals (r.zone (Zone::arrangement).partsOf ("arrangement/automation").curve.width, 3.0f);
            expectEquals (r.zone (Zone::arrangement).parts.curve.width, 1.5f);
        }

        beginTest ("Automation lanes take their track's colour unless the theme says highlight");
        {
            expect (graphite.theme.partsOf ("arrangement/track").track.laneColour);
            const auto r = overGraphite (R"({ "parts": { "track": { "laneColour": "highlight" } } })");
            expect (r.problems.isEmpty(), r.problems.joinIntoString ("; "));
            expect (! r.zone (Zone::arrangement).partsOf ("arrangement/track").track.laneColour);
        }

        beginTest ("Parts: a hidden mark; a repeatable track range; a clip edit reaches every zone");
        {
            const auto r = overGraphite (R"({ "parts": { "track": { "mark": { "show": false } }, "clip": { "fill": 0.6 } },
                                             "trackRange": { "hue": 10, "span": 200, "sat": 0.6, "light": 0.5, "count": 5, "shuffle": 7 } })");
            expect (r.problems.isEmpty());
            expect (! r.zone (Zone::arrangement).parts.track.mark.show);
            expectEquals (r.zone (Zone::arrangement).parts.clip.fill, 0.6f);
            expectEquals ((int) r.theme.trackPalette.size(), 5);
            expect (overGraphite (R"({ "trackRange": { "hue": 10, "span": 200, "sat": 0.6, "light": 0.5, "count": 5, "shuffle": 7 } })").theme.trackPalette
                    == r.theme.trackPalette);
        }

        beginTest ("Detail: 0 hides grid, ticks and dividers; a part's own key wins");
        {
            const auto r = overGraphite (R"({ "adjust": { "detail": 0 }, "parts": { "meter": { "ticks": 12 } } })");
            const auto& p = r.theme.parts;
            expectEquals (p.gridLines, 0);
            expectEquals (p.screenGrid, 0);
            expect (! p.screenGuides && ! p.listDividers);
            expectEquals (p.meter.ticks, 12);
        }

        beginTest ("Adjust: radius, shadow, inner, vibrance, glow boost");
        {
            const auto r = overGraphite (R"({ "adjust": { "radius": 2, "vibrance": 0 }, "roles": { "edge": "#555555" } })");
            expectEquals (r.theme.material (MaterialRole::raised).radius, 10.0f);
            expect (r.theme.material (MaterialRole::knob).fullyRound);
            const auto accent = r.theme.roles.accent;
            expect (accent.getRed() == accent.getGreen() && accent.getGreen() == accent.getBlue());
            expect (r.theme.roles.edge == juce::Colour (0xff555555));   // greys are unchanged

            const auto depth = overGraphite (R"({ "materials": { "card": { "shadow": { "kind": "drop" }, "inner": { "kind": "inset" } } }, "adjust": { "shadow": 0 } })");
            expect (! depth.theme.material (MaterialRole::card).shadow.has_value());
            expect (depth.theme.material (MaterialRole::card).inner.has_value());

            const auto glow = overGraphite (R"({ "adjust": { "glow": 1.5 } })");
            const auto& g = glow.theme.material (MaterialRole::screen).glow;
            expect (g.has_value() && std::abs (g->k - 0.5f) < 1e-4f);
        }

        beginTest ("Wells: Graphite's lane is a tint that gives its colour over the zone's surface");
        {
            const auto& t = graphite.zone (Zone::arrangement);
            expect (! t.roles.trackLane.isOpaque());
            expect (close (wwd::over (t.roles.trackLane, t.roles.surface), juce::Colour (0xff16171a)));
            const auto mine = overGraphite (R"({ "roles": { "track.lane": "#203040" } })");
            expect (mine.zone (Zone::arrangement).roles.trackLane == juce::Colour (0xff203040));
        }

        beginTest ("Light and Dark: flip inverts greys, keeps colours, and resolves cleanly");
        {
            const auto r = overGraphite (R"({ "adjust": { "flip": true } })");
            expect (r.problems.isEmpty());
            expect (! r.theme.dark);
            expect (r.theme.roles.surface.getPerceivedBrightness() > 0.8f);
            expect (r.theme.roles.accent == graphite.theme.roles.accent);
            expect (r.theme.trackPalette == graphite.theme.trackPalette);
            expect (contrastRatio (r.theme.roles.textPrimary, r.theme.roles.surface) >= 4.5);
        }

        beginTest ("Light and Dark: a user theme's flip applies under its own edits");
        {
            const auto r = overGraphite (R"({ "adjust": { "flip": true }, "roles": { "surface.window": "#102030" } })");
            expect (r.problems.isEmpty());
            expect (! r.theme.dark);
            expect (r.theme.roles.surfaceWindow == juce::Colour (0xff102030));
        }
    }
};

class PaintRulesTest final : public juce::UnitTest
{
public:
    PaintRulesTest() : UnitTest ("Theme: ink and corners", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("Ink: dark on a bright clip, light on a dark one; a fixed line that vanishes becomes ink");
        const wwd::LineColour ink;
        expect (wwd::lineColour (ink, juce::Colour (0xffff9a1a)).getPerceivedBrightness() < 0.4f);
        expect (wwd::lineColour (ink, juce::Colour (0xff2a2c31)).getPerceivedBrightness() > 0.6f);
        const wwd::LineColour same { wwd::LineColour::Kind::fixed, juce::Colour (0xff5f8fb0) };
        expect (wwd::lineColour (same, juce::Colour (0xff5f8fb0)) != juce::Colour (0xff5f8fb0));

        beginTest ("Floats: outlined in edge with a shadow, both parts.float; the Shadows setting reaches it; a material's padding");
        {
            const auto plain = overGraphite ("{}");
            const auto outline = wwd::panelMaterial (plain.theme, true).stroke;
            expect (outline.has_value() && outline->colour.approx() == plain.theme.roles.edge);
            expect (plain.theme.parts.floating.darkness > 0.0f);

            const auto r = overGraphite (R"({ "parts": { "float": { "outline": "#FF0000", "shadow": 4, "darkness": 0.5 } },
                                             "materials": { "panel": { "padding": 14 } } })");
            expect (r.problems.isEmpty());
            expect (wwd::panelMaterial (r.theme, true).stroke->colour.approx() == juce::Colour (0xffff0000));
            expectEquals (r.theme.parts.floating.shadow, 4.0f);
            expectEquals (r.theme.parts.floating.darkness, 0.5f);
            expectEquals (r.theme.material (MaterialRole::panel).padding, 14.0f);
            expectEquals (overGraphite (R"({ "adjust": { "shadow": 0 } })").theme.parts.floating.darkness, 0.0f);
        }

        beginTest ("Pixels: snapInside never reaches past a mid-pixel edge, where snap may");
        {
            juce::Image image (juce::Image::ARGB, 30, 30, true, juce::SoftwareImageType());
            juce::Graphics g (image);
            g.addTransform (juce::AffineTransform::scale (1.5f));
            const wwd::PixelGrid grid (g, nullptr);
            const juce::Rectangle<float> box (0.0f, 0.0f, 10.0f, 9.0f);   // its bottom at 13.5 physical pixels
            expect (grid.snap (box).getBottom() > box.getBottom());
            expectWithinAbsoluteError (grid.snapInside (box).getBottom(), 13.0f / 1.5f, 1e-4f);
            expectWithinAbsoluteError (grid.snapInside (box).getRight(), 10.0f, 1e-4f);
            expectWithinAbsoluteError (grid.snapInside (box.translated (0.5f, 0.5f)).getX(), 1.0f / 1.5f, 1e-4f);
        }

        beginTest ("Corners: fully round, concentric, padding");
        wwd::Material round;
        round.fullyRound = true;
        expectEquals (wwd::materialRadius (round, { 40.0f, 40.0f }), 20.0f);
        expectEquals (wwd::materialRadius (round, { 100.0f, 60.0f }), 16.0f);
        expectEquals (wwd::nest (20.0f, 8.0f), 12.0f);
        expectEquals (wwd::nest (9.0f, 8.0f), 3.0f);   // never sharper than 3
        expectEquals (wwd::nest (0.0f, 8.0f), 0.0f);   // but square stays square

        beginTest ("Pixel shape: a round control is a stepped circle even when the material's corners are square");
        {
            const auto r = overGraphite (R"({ "materials": { "knob": { "fill": "#FF0000", "radius": 0, "shape": "pixel", "inner": null, "shadow": null, "stroke": null, "edge": null } } })");
            expect (r.problems.isEmpty());
            const auto& knob = r.theme.material (MaterialRole::knob);
            const auto paint = [&] (float radius)
            {
                juce::Image out (juce::Image::ARGB, 16, 16, true, juce::SoftwareImageType());
                juce::Graphics g (out);
                wwd::paintMaterial (g, { 16.0f, 16.0f }, knob, { r.theme }, radius);
                return out;
            };
            const auto circle = paint (8.0f);   // a knob cap asks for a circle
            expect (circle.getPixelAt (0, 0).isTransparent() && circle.getPixelAt (8, 8) == juce::Colour (0xffff0000));
            expect (! paint (0.0f).getPixelAt (0, 0).isTransparent());   // a square box stays square
        }
    }
};

/** A ThemeManager on a temporary settings folder, so its themes folder is temporary too. */
struct TempSettings
{
    juce::File folder = wwd::test::scratchFolder ("theme-test");
    wwd::AppPropertyStorage storage { folder };
    juce::File themes = folder.getChildFile ("themes");

    TempSettings() { themes.createDirectory(); }
    ~TempSettings() { folder.deleteRecursively(); }

    void write (const juce::String& file, const juce::String& json) { themes.getChildFile (file).replaceWithText (json); }
};

class UserThemeTest final : public juce::UnitTest
{
public:
    UserThemeTest() : UnitTest ("Theme: user themes", "WorldsWorstDAW") {}

    void runTest() override
    {
        const auto graphite = wwd::resolveTheme ({ wwd::ThemeManager::graphiteFile() }).theme;

        beginTest ("Partial override changes only that key");
        {
            const auto r = overGraphite (R"({ "extends": "Graphite", "roles": { "accent": "#FF0000" } })");
            expect (r.problems.isEmpty());
            auto expected = graphite;
            expected.roles.accent = juce::Colour (0xffff0000);
            expect (wwd::sameTokens (r.theme, expected));
        }

        beginTest ("Extends chain: A extends B extends Graphite");
        {
            TempSettings s;
            s.write ("a.json", R"({ "name": "A", "extends": "B", "roles": { "accent": "#FF0000" } })");
            s.write ("b.json", R"({ "name": "B", "roles": { "edge": "#00FF00", "accent": "#0000FF" } })");
            s.storage.setThemeName ("A");
            wwd::ThemeManager manager (s.storage);
            expectEquals (manager.takeNotice(), juce::String());
            expect (manager.getTheme().roles.accent == juce::Colour (0xffff0000));
            expect (manager.getTheme().roles.edge == juce::Colour (0xff00ff00));
            expectEquals (manager.getTheme().roles.focus.toString(), graphite.roles.focus.toString());
            expect (manager.getResolved().zone (Zone::mixer).roles.accent == juce::Colour (0xffff0000));
        }

        beginTest ("Extends cycle: a problem, and the theme extends Graphite");
        {
            TempSettings s;
            s.write ("a.json", R"({ "name": "A", "extends": "B", "roles": { "accent": "#FF0000" } })");
            s.write ("b.json", R"({ "name": "B", "extends": "A", "roles": { "edge": "#00FF00" } })");
            for (auto selected : { "A", "B" })
            {
                s.storage.setThemeName (selected);
                wwd::ThemeManager manager (s.storage);
                expect (manager.takeNotice().contains ("makes a loop"));
                expect (manager.getTheme().roles.edge == (juce::String (selected) == "B" ? juce::Colour (0xff00ff00) : graphite.roles.edge));
                expect (manager.getTheme().roles.accent == (juce::String (selected) == "A" ? juce::Colour (0xffff0000) : graphite.roles.accent));
            }
        }

        beginTest ("Unreadable reload keeps the theme, with one notice");
        {
            TempSettings s;
            s.write ("x.json", R"({ "name": "x", "roles": { "accent": "#FF0000" } })");
            s.storage.setThemeName ("x");
            wwd::ThemeManager manager (s.storage);
            const auto before = manager.getTheme();

            juce::StringArray notices;
            manager.onNotice = [&] (const juce::String& n) { notices.add (n); };
            s.write ("x.json", R"({"name": "x", "roles": {)");
            manager.reload();

            expect (wwd::sameTokens (manager.getTheme(), before));
            expectEquals (notices.size(), 1);
            expect (notices[0].contains ("Keeping the current look"));
            s.themes.getChildFile ("x.json").deleteFile();   // an editor that saves by delete-then-rename
            manager.reload();
            expect (wwd::sameTokens (manager.getTheme(), before));
            expect (notices[1].contains ("Keeping the current look"));

            s.write ("x.json", R"({ "name": "x", "roles": { "accent": "#00FF00" } })");
            manager.reload();
            expect (manager.getTheme().roles.accent == juce::Colour (0xff00ff00));
        }

        beginTest ("A missing selected theme uses Graphite and keeps the preference");
        {
            TempSettings s;
            s.storage.setThemeName ("Gone");
            wwd::ThemeManager manager (s.storage);
            expect (manager.takeNotice().contains ("isn't in the themes folder"));
            expect (wwd::sameTokens (manager.getTheme(), wwd::ThemeManager::graphite().theme));
            expectEquals (s.storage.getThemeName(), juce::String ("Gone"));
        }

        changes();
        saving();

        presets();   // its own frame: resolved themes are large, and run() holds many

        beginTest ("Readability guard and rendering cost");
        {
            expect (wwd::readability (wwd::ThemeManager::graphite()).passes());
            const auto cost = wwd::renderingCost (wwd::ThemeManager::graphite());
            expectEquals (cost.level, juce::String ("Light"));

            // Glass over a very light background: the text fails, and it says what costs.
            const auto light = overGraphite (R"({ "adjust": { "look": "glass" }, "background": { "kind": "solid", "base": "#F4F4F4" } })");
            expect (! wwd::readability (light).passes());
            expect (wwd::renderingCost (light).drivers.contains ("glass"));
        }

        beginTest ("Repeated names get a number in the list");
        {
            TempSettings s;
            s.write ("a.json", R"({ "name": "Mine" })");
            s.write ("b.json", R"({ "name": "Mine" })");
            s.write ("c.json", R"({ "name": "Graphite" })");
            wwd::ThemeManager manager (s.storage);
            expectEquals (manager.themeNames().joinIntoString ("|"), juce::String ("Graphite|Calm|Console 70|Lava|Orbit|Porcelain|Signal|Terminal|Mine|Mine (2)|Graphite (2)"));
        }
    }

private:
    void changes()
    {
        beginTest ("Your changes: kept for each theme across a restart, undone a step at a time, dropped");
        TempSettings s;
        {
            wwd::ThemeManager manager (s.storage);
            const auto accent = manager.getTheme().roles.accent;
            const auto corner = manager.getTheme().material (MaterialRole::panel).radius;
            manager.set ("mode", "light");
            expect (! manager.hasChanges ("Graphite"), "the mode is how you wear it, not a change");
            manager.hold (true);
            for (const auto* v : { "3", "9", "14" })
                manager.set ("corners", v);
            manager.hold (false);
            manager.set ("accent", "#FF0000");
            manager.reload();
            expect (manager.hasChanges ("Graphite") && ! manager.hasChanges ("Lava"));
            expect (! manager.getLook().isDark());
            expect (manager.getTheme().roles.accent == juce::Colour (0xffff0000));
            expectEquals (manager.getTheme().material (MaterialRole::panel).radius, 14.0f);
            expect (manager.getResolved().zone (Zone::mixer).roles.accent == juce::Colour (0xffff0000));
            manager.undo();
            manager.reload();
            expect (manager.getTheme().roles.accent != juce::Colour (0xffff0000));
            manager.undo();   // the drag, whole
            manager.reload();
            expectEquals (manager.getTheme().material (MaterialRole::panel).radius, corner);
            expect (! manager.hasChanges ("Graphite"));

            manager.set ("accent", "#00FF00");
            manager.clear ("accent");
            manager.reload();
            expect (! manager.hasChanges ("Graphite"));
            manager.set ("mode", "dark");
            manager.reload();
            expect (manager.getTheme().roles.accent == accent);

            manager.set ("accent", "#00FF00");
            manager.selectTheme ("Lava");
            manager.set ("glass", "70%");
        }
        {
            wwd::ThemeManager manager (s.storage);
            expectEquals (manager.getSelectedTheme(), juce::String ("Lava"));
            expect (manager.hasChanges ("Lava") && manager.hasChanges ("Graphite"));
            expectWithinAbsoluteError (manager.getLook().window ("glass")->number, 0.7, 1e-6);
            expect (manager.lookOf ("Graphite").window ("accent")->colour == juce::Colour (0xff00ff00));
            manager.dropChanges();
            manager.reload();
            expect (! manager.hasChanges ("Lava") && manager.hasChanges ("Graphite"));
            manager.undo();
            expect (manager.hasChanges ("Lava"), "dropping them is a step too");
        }
    }

    void code()
    {
        beginTest ("The code: your changes and a theme of yours can be written as text; the app's own can't");
        using Source = wwd::ThemeManager::Source;
        TempSettings s;
        wwd::ThemeManager manager (s.storage);
        manager.writeText (Source::changes, "// mine\naccent: #FF0000\ncorners: 7px of\n");
        manager.reload();
        expect (manager.getTheme().roles.accent == juce::Colour (0xffff0000), "a line that works does, beside one that doesn't");
        expectEquals ((int) manager.problemsIn (Source::changes).size(), 1);
        expectEquals (manager.problemsIn (Source::changes).front().line, 3);
        expect (manager.problemsIn (Source::theme).empty());
        manager.set ("accent", "#00FF00");
        expect (manager.textOf (Source::changes).startsWith ("// mine\naccent: #00FF00\n"), "a control changes its own line");
        manager.undo();
        manager.undo();
        expect (manager.textOf (Source::changes).isEmpty(), "typing is a step for Undo");
        (void) manager.takeNotice();
        manager.writeText (Source::theme, "accent: #FF0000");
        expect (! manager.canWriteTheme() && manager.takeNotice().contains ("Save as"));

        manager.typeText (Source::changes, "accent: #0000FF\n");
        manager.set ("corners", "3");
        expect (manager.textOf (Source::changes).startsWith ("accent: #0000FF\n") && manager.textOf (Source::changes).contains ("corners: 3"), "a control moved before it was worn");
        manager.undo();
        manager.undo();
        manager.typeText (Source::changes, "accent: #0000FF\n");
        manager.selectTheme ("Lava");
        expect (! manager.hasChanges ("Lava") && manager.hasChanges ("Graphite"), "it's the theme's it was typed for");
        manager.selectTheme ("Graphite");
        manager.typeText (Source::changes, "accent: #00FFFF\n");
        manager.dropChanges();
        expect (manager.textOf (Source::changes).isEmpty() && ! manager.isTyping());
        expect (manager.textOf (Source::theme).contains ("theme \"Graphite\""));

        expectEquals (manager.saveAs ("Mine"), juce::String());
        expect (manager.canWriteTheme());
        manager.writeText (Source::theme, "theme \"Other\" from Graphite\ncorners: 11\n");
        manager.reload();
        expectEquals (manager.getSelectedTheme(), juce::String ("Mine"));
        expectEquals (manager.textOf (Source::theme), juce::String ("theme \"Mine\" from Graphite\ncorners: 11\n"), "its name stays");
        expectEquals (manager.getTheme().material (MaterialRole::panel).radius, 11.0f);
        manager.writeText (Source::theme, "theme \"Mine\" from Lava\n");
        expectEquals (manager.textOf (Source::theme), juce::String ("theme \"Mine\" from Lava\n"));
        expect (manager.getTheme().gap > 0, "resting on another theme now");
    }

    void saving()
    {
        code();

        beginTest ("Save as, Save, Delete and a new theme");
        TempSettings s;
        wwd::ThemeManager manager (s.storage);
        manager.set ("accent", "#FF0000");
        manager.set ("card.corners", "9");
        expect (manager.save().contains ("Save as"));   // the app's own are never written
        expect (manager.saveAs ("Graphite").isNotEmpty());
        expectEquals (manager.saveAs ("Mine"), juce::String());
        expect (manager.saveAs ("mine").contains ("already a theme"));   // the same file
        expectEquals (manager.getSelectedTheme(), juce::String ("Mine"));
        expect (manager.isOwn ("Mine") && ! manager.hasChanges ("Graphite") && ! manager.hasChanges ("Mine"));

        const auto file = s.themes.getChildFile ("Mine.look");
        const auto sheet = wwd::look::read (file.loadFileAsString());
        expect (sheet.problems.empty());
        expectEquals (sheet.name, juce::String ("Mine"));
        expectEquals (sheet.from, juce::String ("Graphite"));
        expect (manager.getResolved().problems.isEmpty());
        expect (manager.getTheme().roles.accent == juce::Colour (0xffff0000));
        expectEquals (manager.getTheme().material (MaterialRole::card).radius, 9.0f);

        manager.set ("accent", "#00FF00");
        expectEquals (manager.save(), juce::String());
        expect (! manager.hasChanges ("Mine"));
        expect (manager.getTheme().roles.accent == juce::Colour (0xff00ff00) && file.loadFileAsString().contains ("#00FF00"));

        manager.deleteSelected();
        expect (! file.existsAsFile());
        expectEquals (manager.getSelectedTheme(), juce::String ("Graphite"));

        // A theme that can't be written keeps your changes, and says so.
        const auto inTheWay = s.themes.getChildFile ("Full.look");
        expect (inTheWay.getChildFile ("something").createDirectory().wasOk(), "as a full disk is");
        manager.set ("accent", "#FF0000");
        expect (manager.saveAs ("Full").contains ("couldn't be saved"));
        expect (manager.hasChanges ("Graphite") && manager.getSelectedTheme() == "Graphite");
        expect (inTheWay.deleteRecursively());
        manager.dropChanges();

        expectEquals (manager.newTheme ("Plain"), juce::String());
        expectEquals (manager.getSelectedTheme(), juce::String ("Plain"));
        expect (manager.getResolved().problems.isEmpty());

        beginTest ("A theme from before .look files opens as it looked, and saving leaves its file alone");
        const juce::String old = R"({ "name": "Old", "extends": "Lava", "roles": { "accent": "#12AB34" }, "materials": { "card": { "radius": 3 } }, "layout": { "gap": 5 } })";
        s.write ("old.json", old);
        manager.rescan();
        manager.selectTheme ("Old");
        const auto lava = std::find_if (wwd::ThemeManager::presets().begin(), wwd::ThemeManager::presets().end(), [] (const auto& p) { return p.name == "Lava"; });
        const auto before = wwd::resolveTheme ({ wwd::ThemeManager::graphiteFile(), *lava, { "Old", juce::JSON::parse (old), false } });
        const auto& now = manager.getResolved();
        expect (now.problems.isEmpty(), now.problems.joinIntoString ("; "));
        expect (now.theme.roles.accent == juce::Colour (0xff12ab34) && now.theme.roles.textPrimary == before.theme.roles.textPrimary);
        expectEquals (now.theme.gap, 5);
        expectEquals (now.theme.material (MaterialRole::card).radius, before.theme.material (MaterialRole::card).radius);
        expect (now.theme.trackPalette == before.theme.trackPalette && now.theme.background.lights.size() == before.theme.background.lights.size());
        manager.set ("corners", "2");
        expectEquals (manager.save(), juce::String());
        expectEquals (s.themes.getChildFile ("old.json").loadFileAsString(), old);
        expect (s.themes.getChildFile ("old.look").existsAsFile());
        expectEquals (manager.themeNames().joinIntoString ("|").fromFirstOccurrenceOf ("Terminal|", false, false), juce::String ("Old|Plain"), "one theme, not two");
        manager.reload();
        expect (manager.getTheme().roles.accent == juce::Colour (0xff12ab34));
        expectEquals (manager.getTheme().material (MaterialRole::panel).radius, 2.0f);

        // Another old theme that rests on it still finds its look, though it was saved since; and one on a new theme.
        s.write ("child.json", R"({ "name": "Child", "extends": "Old", "layout": { "gap": 9 } })");
        s.write ("grandchild.json", R"({ "name": "On Plain", "extends": "Plain", "layout": { "gap": 9 } })");
        manager.rescan();
        manager.selectTheme ("Child");
        expect (manager.getTheme().roles.accent == juce::Colour (0xff12ab34) && manager.getTheme().gap == 9);
        manager.selectTheme ("On Plain");
        expectEquals (manager.getTheme().gap, 9);
        expect (manager.getLook().problems().back().empty());

        beginTest ("The 1.4 Font preference becomes one of your changes, once");
        TempSettings f;
        f.storage.setFontChoice ("Atkinson Hyperlegible");
        wwd::ThemeManager fonts (f.storage);
        expectEquals (f.storage.getFontChoice(), juce::String ("theme"));
        expect (fonts.hasChanges ("Graphite"));
        expectEquals (fonts.getTheme().type.fonts.ui.name, juce::String ("Atkinson Hyperlegible"));
    }

    void presets()
    {
        beginTest ("Every shipped preset resolves cleanly and reads well, in both modes");
        {
            std::vector<std::pair<juce::String, std::vector<wwd::ThemeFile>>> chains { { "Graphite", { wwd::ThemeManager::graphiteFile() } } };
            for (const auto& preset : wwd::ThemeManager::presets())
                chains.push_back ({ preset.name, { wwd::ThemeManager::graphiteFile(), preset } });
            expectEquals ((int) chains.size(), 8);
            for (const auto& [name, chain] : chains)
                for (const juce::String mode : { "dark", "light" })
                {
                    // The mode a preset doesn't have: its own variant, else flipped (the Mode control's rule).
                    const auto& own = chain.back().json;
                    juce::var draft = juce::JSON::parse ("{}");
                    if (own["mode"].toString().isNotEmpty() ? own["mode"].toString() != mode : mode != "dark")
                        draft = juce::JSON::parse (own["variants"][mode.toRawUTF8()].isObject() ? "{ \"variant\": \"" + mode + "\" }"
                                                                                                 : juce::String (R"({ "adjust": { "flip": true } })"));
                    const auto r = wwd::resolveTheme (chain, draft);
                    expect (r.problems.isEmpty(), name + " " + mode + ": " + r.problems.joinIntoString ("; "));
                    const auto read = wwd::readability (r);
                    expect (read.passes(), name + " " + mode + ": text " + juce::String (read.ratio, 2) + ":1 on " + wwd::zoneLabel (read.zone));

                    // Menus, tooltips and alerts are opaque on every look (theme-engine.md "Menus are plain").
                    wwd::ThemeLookAndFeel lookAndFeel;
                    lookAndFeel.apply (r);
                    for (const int id : { (int) juce::PopupMenu::backgroundColourId, (int) juce::TooltipWindow::backgroundColourId,
                                           (int) juce::AlertWindow::backgroundColourId })
                        expect (lookAndFeel.findColour (id).isOpaque(), name + " " + mode + ": a menu colour is see-through");
                }
            const auto& presets = wwd::ThemeManager::presets();
            const auto orbitFile = std::find_if (presets.begin(), presets.end(), [] (const auto& p) { return p.name == "Orbit"; });
            expect (orbitFile != presets.end());
            const auto orbit = wwd::resolveTheme ({ wwd::ThemeManager::graphiteFile(), *orbitFile });
            expect (orbit.theme.cables.style == wwd::Cables::Style::curve && orbit.theme.cables.colours.size() == 4);
            expect (wwd::ThemeManager::graphite().theme.cables.style == wwd::Cables::Style::none);

            // Variants aren't inherited: Orbit has no light of its own, so it flips; Graphite's light isn't taken.
            const auto orbitLight = wwd::resolveTheme ({ wwd::ThemeManager::graphiteFile(), *orbitFile }, juce::JSON::parse (R"({ "variant": "light" })"));
            expect (! orbitLight.problems.isEmpty());
            expect (orbitLight.theme.roles.accent == orbit.theme.roles.accent);
            const auto flipped = wwd::resolveTheme ({ wwd::ThemeManager::graphiteFile(), *orbitFile }, juce::JSON::parse (R"({ "adjust": { "flip": true } })"));
            expect (flipped.theme.trackPalette == orbit.theme.trackPalette);   // track colours stay under the flip
        }
    }
};

class AppearancePreferencesTest final : public juce::UnitTest
{
public:
    AppearancePreferencesTest() : UnitTest ("Theme: preferences round trip", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("Theme, UI scale and font survive a restart; scale is clamped");
        const auto folder = wwd::test::scratchFolder ("appearance-test");
        {
            wwd::AppPropertyStorage storage (folder);
            expectEquals (storage.getThemeName(), juce::String ("Graphite"));
            expectEquals (storage.get (wwd::settings::uiScale), 1.0f);
            expectEquals (storage.getFontChoice(), juce::String ("theme"));

            storage.setThemeName ("Graphite copy");
            storage.set (wwd::settings::uiScale, 3.0f);
            storage.setFontChoice ("Atkinson Hyperlegible");
            storage.flushSettingsToDisk();
        }

        wwd::AppPropertyStorage reloaded (folder);
        expectEquals (reloaded.getThemeName(), juce::String ("Graphite copy"));
        expectEquals (reloaded.get (wwd::settings::uiScale), 2.0f);
        expectEquals (reloaded.getFontChoice(), juce::String ("Atkinson Hyperlegible"));

        reloaded.set (wwd::settings::uiScale, 0.1f);
        expectEquals (reloaded.get (wwd::settings::uiScale), 0.75f);
        expect (folder.deleteRecursively());
    }
};

class RenderingTest final : public juce::UnitTest
{
public:
    RenderingTest() : UnitTest ("Theme: caches and light", "WorldsWorstDAW") {}

    static juce::Image paint (const wwd::Theme& t, const wwd::Material& m, const juce::Component* c)
    {
        juce::Image image (juce::Image::ARGB, 80, 60, true, juce::SoftwareImageType());
        juce::Graphics g (image);
        wwd::paintMaterial (g, { 20, 15, 40, 30 }, m, { t, c });
        return image;
    }

    static bool same (const juce::Image& a, const juce::Image& b)
    {
        for (int y = 0; y < a.getHeight(); ++y)
            for (int x = 0; x < a.getWidth(); ++x)
                if (a.getPixelAt (x, y) != b.getPixelAt (x, y))
                    return false;
        return true;
    }

    void runTest() override
    {
        beginTest ("Caches: the same shape painted twice makes one shadow mask; a theme change empties them");
        {
            const auto r = overGraphite (R"({ "materials": { "card": { "shadow": { "kind": "drop", "size": 8, "color": "#000000@0.5" } } } })");
            expect (r.problems.isEmpty());
            const auto& card = r.theme.material (MaterialRole::card);
            wwd::RenderCaches::clear();
            const auto first = paint (r.theme, card, nullptr);
            paint (r.theme, card, nullptr);
            expectEquals ((int) wwd::RenderCaches::size(), 3);   // the mask, the shadow made from it, and the finished surface on its second use
            expect (first.getPixelAt (40, 47).getAlpha() > 0);   // the shadow, below the shape (light from above)

            // Edge and bevel bands share the cache, never a shadow mask's entry, and one shape makes one band.
            const auto& band = wwd::RenderCaches::band (40, 20, 4.0f, 1.0f, { 0.0f, 1.5f });
            expect (&band == &wwd::RenderCaches::band (40, 20, 4.0f, 1.0f, { 0.0f, 1.5f }));
            expectEquals ((int) wwd::RenderCaches::size(), 4);
            expect (&band.image != &wwd::RenderCaches::mask (40, 20, 4.0f, 1.0f, false).image);

            TempSettings s;
            wwd::ThemeManager manager (s.storage);
            manager.reload();
            expectEquals ((int) wwd::RenderCaches::size(), 0);
        }

        beginTest ("Glow: every size past its corners shares one picture");
        {
            wwd::RenderCaches::clear();
            juce::Image image (juce::Image::ARGB, 1200, 200, true, juce::SoftwareImageType());
            juce::Graphics g (image);
            const auto draw = [&] (int width) { wwd::paintGlow (g, { 40.0f, 40.0f, (float) width, 100.0f }, 4.0f, juce::Colours::red, 8.0f); };
            draw (200);
            const auto one = wwd::RenderCaches::size();
            for (int width = 201; width < 1000; width += 7)
                draw (width);
            expectEquals ((int) wwd::RenderCaches::size(), (int) one);
            // Stretched, it's what the glow drawn whole would be: even along its side, the same at both ends (but for rounding).
            g.setColour (juce::Colours::transparentBlack);
            image.clear (image.getBounds());
            draw (600);
            const auto side = image.getPixelAt (300, 36);
            expect (side.getAlpha() > 20);
            expect (side == image.getPixelAt (200, 36) && side == image.getPixelAt (500, 36));
            for (int x = 0; x < 60; ++x)
                expect (std::abs (image.getPixelAt (25 + x, 36).getAlpha() - image.getPixelAt (654 - x, 36).getAlpha()) <= 1, "at " + juce::String (x));
            wwd::RenderCaches::clear();
        }

        beginTest ("Grain in a panel's picture: kept from its second use, and the same pixels");
        {
            wwd::RenderCaches::clear();
            const auto theme = overGraphite ("{}").theme;
            auto m = theme.material (wwd::MaterialRole::panel);
            m.grain = 0.3f;
            const auto painted = [&] (wwd::SurfaceLayers layers)
            {
                juce::Image image (juce::Image::ARGB, 120, 80, true, juce::SoftwareImageType());
                juce::Graphics g (image);
                g.addTransform (juce::AffineTransform::scale (1.5f));
                wwd::PaintContext ctx { theme };
                ctx.layers = layers;
                ctx.bare = true;
                wwd::paintMaterial (g, { 4.0f, 4.0f, 60.0f, 40.0f }, m, ctx);
                return image;
            };
            const auto live = painted (wwd::SurfaceLayers::overGlass);
            const auto before = wwd::RenderCaches::size();
            painted (wwd::SurfaceLayers::overGlass);
            const auto kept = painted (wwd::SurfaceLayers::overGlass);
            expectEquals ((int) wwd::RenderCaches::size(), (int) before + 1);
            auto off = 0;
            for (int y = 0; y < live.getHeight(); ++y)
                for (int x = 0; x < live.getWidth(); ++x)
                {
                    const auto p = live.getPixelAt (x, y), q = kept.getPixelAt (x, y);
                    off = std::max ({ off, std::abs (p.getRed() - q.getRed()), std::abs (p.getGreen() - q.getGreen()),
                                      std::abs (p.getBlue() - q.getBlue()), std::abs (p.getAlpha() - q.getAlpha()) });
                }
            expectLessOrEqual (off, 1);
            wwd::RenderCaches::clear();
        }

        beginTest ("Surface cache: the key is what's drawn, relative to the surface, not where it sits");
        {
            const auto key = [] (juce::Point<float> at, juce::Colour colour)
            {
                return wwd::RenderCaches::drawingKey (juce::AffineTransform::translation (-at).scaled (1.5f), [=] (juce::Graphics& g)
                {
                    g.setColour (colour);
                    g.fillRoundedRectangle (juce::Rectangle<float> (40.0f, 20.0f).withPosition (at), 4.0f);
                });
            };
            expect (key ({ 10, 10 }, juce::Colours::red) == key ({ 210, 90 }, juce::Colours::red));
            expect (key ({ 10, 10 }, juce::Colours::red) != key ({ 10, 10 }, juce::Colours::blue));

            // A band drawn through its mask (a clip, then a fill of it) keys alike wherever it sits too.
            const auto& band = wwd::RenderCaches::band (60, 30, 4.0f, 1.0f, { 0.0f, 1.5f });
            const auto banded = [&] (juce::Point<float> at)
            {
                return wwd::RenderCaches::drawingKey (juce::AffineTransform::translation (-at).scaled (1.5f), [&] (juce::Graphics& g)
                {
                    g.setColour (juce::Colours::white);
                    g.drawImageTransformed (band.image, juce::AffineTransform::scale (1.0f / 1.5f).translated (at), true);
                });
            };
            expect (banded ({ 10, 10 }) == banded ({ 210, 90 }));

            // Drawn from the cache, a surface is the same pixels as drawn directly, edges included, at 150% in a
            // component at an odd logical position (its area then starts a third of a logical pixel off).
            const auto area = juce::Rectangle<float> (-1.0f / 3.0f, -1.0f / 3.0f, 80.0f, 40.0f);
            const auto shot = [&]
            {
                juce::Image out (juce::Image::ARGB, 300, 300, true, juce::NativeImageType());
                juce::Graphics g (out);
                g.addTransform (juce::AffineTransform::scale (1.5f));
                g.setOrigin ({ 61, 61 });
                wwd::RenderCaches::paintSurface (g, area, 1.5f, [&] (juce::Graphics& s)
                {
                    s.setColour (juce::Colours::white);
                    s.drawRect (area, 4.0f / 3.0f);   // two physical pixels wide
                });
                return out;
            };
            wwd::RenderCaches::clear();
            const auto direct = shot();
            shot();   // second use: now cached
            const auto cached = shot();
            int worst = 0;
            for (int y = 0; y < 300; ++y)
                for (int x = 0; x < 300; ++x)
                    worst = std::max (worst, std::abs ((int) direct.getPixelAt (x, y).getAlpha() - (int) cached.getPixelAt (x, y).getAlpha()));
            expectEquals (worst, 0);
            expectEquals ((int) cached.getPixelAt (95, 91).getAlpha(), 255);   // the top edge's first row
        }

        beginTest ("Light point: a freeform point at the top-left gives the same paint as light.angle pointing there");
        {
            const auto pointed = overGraphite (R"({ "light": { "angle": -45 }, "materials": { "card": { "edge": { "top": "#FFFFFF", "width": 2 } } } })");
            const auto field = overGraphite (R"({ "background": { "kind": "freeform", "base": "#121315",
                "lights": [ { "x": 0, "y": 0, "r": 0.5, "a": 0.5, "color": "#FF0000", "light": true } ] },
                "materials": { "card": { "edge": { "top": "#FFFFFF", "width": 2 } } } })");
            expect (field.problems.isEmpty());

            juce::Component window;
            window.setSize (1000, 1000);
            wwd::Backdrop backdrop (window);
            backdrop.setBackground (field.theme.background, {});
            expect (backdrop.lightAngle().has_value());
            expectWithinAbsoluteError (backdrop.lightAngle().value_or (0.0f), -45.0f, 0.01f);
            expect (same (paint (field.theme, field.theme.material (MaterialRole::card), &window),
                          paint (pointed.theme, pointed.theme.material (MaterialRole::card), nullptr)));

            // Moving the point re-lights the scene.
            auto moved = field.theme.background;
            moved.lights.front().x = 1.0f;
            backdrop.setBackground (moved, {});
            expectWithinAbsoluteError (backdrop.lightAngle().value_or (0.0f), 45.0f, 0.01f);
            for (auto zone : { Zone::mixer, Zone::devices })
                expect (! same (paint (field.zone (zone), field.zone (zone).material (MaterialRole::card), &window),
                                paint (pointed.zone (zone), pointed.zone (zone).material (MaterialRole::card), nullptr)));
        }
    }
};

class PostEffectTest final : public juce::UnitTest
{
public:
    PostEffectTest() : UnitTest ("Theme: post effects", "WorldsWorstDAW") {}

    static juce::Image image (int w, int h)
    {
        return juce::Image (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
    }

    void runTest() override
    {
        beginTest ("Clip names read at 4.5:1 on any fill: their own colour where it does, else ink");
        for (auto text : { juce::Colour (0xffffffff), juce::Colour (0xff101010), juce::Colour (0xffc8ff3c) })
            for (int hue = 0; hue < 12; ++hue)
                for (auto brightness : { 0.15f, 0.5f, 0.95f })
                {
                    const auto fill = juce::Colour::fromHSV ((float) hue / 12.0f, 0.8f, brightness, 1.0f);
                    expectGreaterOrEqual (wwd::contrastRatio (wwd::textOn (text, fill), fill), 4.5);
                }
        expectEquals (wwd::textOn (juce::Colour (0xffffffff), juce::Colour (0xff101010)).toString(), juce::String ("ffffffff"));

        beginTest ("Pixel effect: block averages, thin lines survive");
        {
            auto known = image (8, 8);
            for (int y = 0; y < 8; ++y)
                for (int x = 0; x < 8; ++x)
                    known.setPixelAt (x, y, juce::Colour::greyLevel ((x % 2) == 0 ? 0.0f : 1.0f));
            wwd::Post::pixelate (known, 2);
            for (int y = 0; y < 8; ++y)
                for (int x = 0; x < 8; ++x)
                    expect (close (known.getPixelAt (x, y), juce::Colour::greyLevel (0.5f)));

            auto line = image (8, 8);
            for (int x = 0; x < 8; ++x)
                line.setPixelAt (x, 3, juce::Colours::white);   // half of each 2×2 block on rows 2-3
            wwd::Post::pixelate (line, 2);
            expect (line.getPixelAt (0, 2) == juce::Colours::white && line.getPixelAt (0, 3) == juce::Colours::white);
            expect (line.getPixelAt (0, 1).isTransparent() && line.getPixelAt (0, 4).isTransparent());

            auto dot = image (8, 8);
            dot.setPixelAt (5, 5, juce::Colours::white);        // one pixel of a 2×2 block: exactly a quarter
            wwd::Post::pixelate (dot, 2);
            expect (dot.getPixelAt (4, 4) == juce::Colours::white && dot.getPixelAt (5, 5) == juce::Colours::white);
        }

        beginTest ("Blur: a hard edge becomes an even ramp, the same on every row");
        {
            juce::Image edge (juce::Image::SingleChannel, 40, 6, true, juce::SoftwareImageType());
            edge.clear ({ 20, 6 }, juce::Colours::white);
            wwd::RenderCaches::blur (edge, 3.0f);
            const auto at = [&] (int x, int y) { return (int) edge.getPixelAt (x, y).getAlpha(); };
            bool ramp = at (0, 0) == 255 && at (39, 0) == 0, rowsSame = true;
            for (int x = 1; x < 40; ++x)
                ramp = ramp && at (x, 0) <= at (x - 1, 0);
            for (int y = 1; y < 6; ++y)
                for (int x = 0; x < 40; ++x)
                    rowsSame = rowsSame && at (x, y) == at (x, 0);
            expect (ramp && rowsSame);
            expect (at (15, 0) > 200 && at (24, 0) < 55 && std::abs (at (19, 0) + at (20, 0) - 255) <= 6);   // mirrored about the edge
        }

        beginTest ("Whole-panel scanlines: one overlay that follows its panel, gone when they're off");
        {
            juce::Component panel;
            panel.setBounds (0, 0, 50, 40);
            wwd::PostSpec post;
            post.scanlines = 0.5f;
            wwd::PanelScanlines::update (panel, post);
            wwd::PanelScanlines::update (panel, post);
            expectEquals (panel.getNumChildComponents(), 1);
            panel.setSize (80, 60);
            expect (panel.getChildComponent (0)->getBounds() == panel.getLocalBounds());
            bool clicks = true, childClicks = true;
            panel.getChildComponent (0)->getInterceptsMouseClicks (clicks, childClicks);
            expect (! clicks && ! childClicks);
            post.scanlines = 0.0f;
            wwd::PanelScanlines::update (panel, post);
            expectEquals (panel.getNumChildComponents(), 0);
        }

        beginTest ("Pixel layer: a partial repaint gives the same blocks as a full one");
        {
            // A knob track (controls) at an odd place in its window, painted whole, then with a clip one pixel in.
            wwd::ThemeLookAndFeel lookAndFeel;
            lookAndFeel.apply (overGraphite (R"({ "post": { "pixel": 3 } })"));
            juce::Component window, control;
            window.setLookAndFeel (&lookAndFeel);
            window.setBounds (0, 0, 40, 40);
            window.addChildComponent (control);
            control.setBounds (5, 7, 30, 30);

            const auto paint = [&] (juce::Rectangle<int> clip)
            {
                auto out = image (30, 30);
                juce::Graphics g (out);
                g.reduceClipRegion (clip);
                wwd::paintArt (g, control, wwd::Post::Kind::controls, control.getLocalBounds().toFloat(), [] (juce::Graphics& art)
                {
                    for (int y = 0; y < 30; ++y)
                        for (int x = 0; x < 30; ++x)
                        {
                            art.setColour (juce::Colour ((juce::uint8) (x * 8), (juce::uint8) (y * 8), 128));
                            art.fillRect (x, y, 1, 1);
                        }
                });
                return out;
            };
            const auto whole = paint ({ 30, 30 }), part = paint ({ 4, 5, 20, 20 });
            bool same = true;
            for (int y = 5; y < 25; ++y)
                for (int x = 4; x < 24; ++x)
                    same = same && whole.getPixelAt (x, y) == part.getPixelAt (x, y);
            expect (same);
            // Blocks start at the control's top-left.
            expect (whole.getPixelAt (0, 0) == whole.getPixelAt (0, 2) && whole.getPixelAt (0, 2) != whole.getPixelAt (0, 3));
            window.setLookAndFeel (nullptr);
        }

        beginTest ("Dither: a flat colour stays flat; a gradient gets few levels; mono is grey");
        {
            auto flat = image (8, 8);
            flat.clear (flat.getBounds(), juce::Colours::black);
            wwd::Post::dither (flat, 1.0f, false, 1);
            expect (flat.getPixelAt (3, 3) == juce::Colours::black);

            auto ramp = image (64, 4);
            for (int x = 0; x < 64; ++x)
                for (int y = 0; y < 4; ++y)
                    ramp.setPixelAt (x, y, juce::Colour::fromFloatRGBA ((float) x / 63.0f, 0.2f, 0.7f, 1.0f));
            wwd::Post::dither (ramp, 1.0f, true, 1);
            std::set<juce::uint8> levels;
            for (int x = 0; x < 64; ++x)
            {
                const auto p = ramp.getPixelAt (x, 1);
                expect (p.getRed() == p.getGreen() && p.getGreen() == p.getBlue());
                levels.insert (p.getRed());
            }
            expectEquals ((int) levels.size(), 2);   // full dither: two levels
        }

        beginTest ("Effects by kind: an effect on whole panels isn't doubled on artwork; text kinds never pixelate");
        {
            const auto r = overGraphite (R"({ "post": { "pixel": 3, "tint": "#33FF66", "scanlines": 0.4,
                                                       "on": { "scanlines": ["clips", "screens"], "tint": ["panels", "clips"] } } })");
            expect (r.problems.isEmpty());
            const auto& post = r.theme.post;
            using K = wwd::PostSpec::Kind;
            using E = wwd::PostSpec::Effect;
            const auto clips = wwd::Post::effectsOn (post, K::clips);
            expect (std::count (clips.begin(), clips.end(), E::pixel) == 1);
            expect (std::count (clips.begin(), clips.end(), E::scanlines) == 1);
            expect (std::count (clips.begin(), clips.end(), E::tint) == 0);   // tint is on the whole panel already
            const auto panels = wwd::Post::effectsOn (post, K::panels);
            expect (std::count (panels.begin(), panels.end(), E::tint) == 1);
            expect (std::count (panels.begin(), panels.end(), E::pixel) == 0);
            expect (std::count (panels.begin(), panels.end(), E::scanlines) == 0);
            expect (wwd::Post::effectsOn (post, K::lit).empty());
        }

        beginTest ("A whole-panel effect draws the panel at its own size at 150%");
        {
            struct White final : juce::Component
            {
                void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::white); }
            } white;
            wwd::ThemeLookAndFeel look;
            juce::LookAndFeel::setDefaultLookAndFeel (&look);
            look.apply (overGraphite (R"({ "post": { "tint": "#33FF66", "scanlines": 0.3 } })"));
            expect (look.getPanelEffect().any());
            {
                wwd::Panel panel (Zone::mixer, {}, white);
                panel.setBounds (0, 0, 80, 40);
                juce::Component window;
                window.addAndMakeVisible (panel);
                window.setSize (80, 40);
                const auto shot = window.createComponentSnapshot (window.getLocalBounds(), true, 1.5f);
                expect (shot.getWidth() == 120 && shot.getHeight() == 60);
                const auto end = shot.getPixelAt (106, 46);   // near the content's far corner: it was drawn at 1 / 1.5 of its size
                expect (end.getGreen() > 150 && end.getRed() < 100, end.toString());
            }
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        }

        beginTest ("A panel's picture: only what changed is drawn again");
        {
            struct Content final : juce::Component
            {
                void paint (juce::Graphics& g) override { ++paints; clip = g.getClipBounds(); g.fillAll (juce::Colours::white); }
                int paints = 0;
                juce::Rectangle<int> clip;
            } content;
            wwd::ThemeLookAndFeel look;
            juce::LookAndFeel::setDefaultLookAndFeel (&look);
            look.apply (overGraphite (R"({ "materials": { "panel": { "fill": "glass" } } })"));   // what makes a picture worth keeping
            {
                wwd::Panel panel (Zone::mixer, {}, content);
                panel.setBounds (0, 0, 400, 200);
                juce::Component window;
                window.addAndMakeVisible (panel);
                window.setSize (400, 200);
                const auto draw = [&] { return window.createComponentSnapshot (window.getLocalBounds()); };
                draw();
                expectEquals (content.paints, 1);
                window.repaint();   // as a moving background does
                draw();
                expectEquals (content.paints, 1);
                content.repaint (50, 0, 6, content.getHeight());   // as a playhead does
                draw();
                expectEquals (content.paints, 2);
                expect (content.clip.getWidth() <= 8, content.clip.toString());
            }
            {
                // A shape's shadow is drawn by what holds it, one frame later: by then the picture is as if all were drawn again.
                struct Card final : juce::Component
                {
                    void paint (juce::Graphics& g) override
                    {
                        const auto& t = wwd::ThemeLookAndFeel::theme (*this);
                        wwd::paintMaterial (g, getLocalBounds().toFloat(), t.material (MaterialRole::card), { t, this });
                    }
                } card;
                juce::Component holder;
                holder.addAndMakeVisible (card);
                card.setBounds (60, 40, 120, 60);
                look.apply (overGraphite (R"({ "materials": { "panel": { "fill": "glass" }, "card": { "fill": "#808080", "shadow": { "kind": "drop", "size": 8, "color": "#000000@0.9" } } } })"));
                wwd::Panel panel (Zone::mixer, {}, holder);
                panel.setBounds (0, 0, 400, 200);
                juce::Component window;
                window.addAndMakeVisible (panel);
                window.setSize (400, 200);
                window.createComponentSnapshot (window.getLocalBounds());
                const auto first = window.createComponentSnapshot (window.getLocalBounds());
                card.repaint(); holder.repaint(); panel.repaint();
                const auto again = window.createComponentSnapshot (window.getLocalBounds());
                int different = 0;
                for (int y = 0; y < first.getHeight(); ++y)
                    for (int x = 0; x < first.getWidth(); ++x)
                        different += first.getPixelAt (x, y) != again.getPixelAt (x, y) ? 1 : 0;
                expectEquals (different, 0);
                const auto below = window.getLocalPoint (&card, juce::Point<int> (60, 64));
                expect (first.getPixelAt (below.x, below.y) != first.getPixelAt (10, 190), "no shadow");
            }
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        }
    }
};

const ShippedThemeTest shippedThemeTest;
const FormatOneTest formatOneTest;
const UserThemeTest userThemeTest;
const AppearancePreferencesTest appearancePreferencesTest;
const ContrastTest contrastTest;
const ValidationTest validationTest;
const MergingTest mergingTest;
const PaintRulesTest paintRulesTest;
const RenderingTest renderingTest;
const PostEffectTest postEffectTest;
} // namespace
