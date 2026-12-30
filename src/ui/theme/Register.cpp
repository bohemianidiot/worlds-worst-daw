#include "Register.h"

#include <unordered_map>

namespace wwd::look
{
// The one table (graphics.md "The register"). Adding something to the look is adding a row here. Names are DRAFT.
const std::vector<Setting>& windowSettings()
{
    using T = Type;
    static const std::vector<Setting> list {
        { "mode", "Mode", T::choice, 0, 0, "dark|light|system", "night day", Tier::page, "mode" },
        { "accent", "Accent", T::colour, 0, 0, nullptr, "highlight main colour", Tier::page, "roles/accent" },
        { "background", "Background", T::colour, 0, 0, nullptr, "behind wallpaper", Tier::page, "background/base" },
        { "contrast", "Contrast", T::choice, 0, 0, "soft|normal|high", "readable accessibility text", Tier::page },
        { "corners", "Corners", T::number, 0, 28, nullptr, "round square radius", Tier::page, nullptr, 0,
          "Panels=panel.corners|Cards=card.corners|Buttons=button.corners" },
        { "depth", "Depth", T::percent, 0, 2, nullptr, "shadow flat raised light 3d", Tier::page, nullptr, 1,
          "Panels=panel.shape|Cards=card.shape|Buttons=button.shape|Light from=light.angle" },
        { "glass", "Glass", T::percent, 0, 0.9, nullptr, "transparent see-through blur opacity", Tier::page, nullptr, 2 },
        { "movement", "Movement", T::percent, 0, 1, nullptr, "motion animate still", Tier::page, "background/motion", 3 },
        { "text.size", "Text size", T::percent, 0.8, 1.5, nullptr, "font bigger smaller", Tier::page, "adjust/text" },
        { "text.font", "Font", T::font, 0, 0, nullptr, "typeface letters", Tier::page, "type/fonts/ui", 0,
          "Titles=text.titles|Lists=text.lists|Buttons=text.buttons|Numbers=text.numbers" },
        { "spacing", "Spacing", T::choice, 0, 0, "compact|normal|roomy", "density padding", Tier::page },

        { "gap", "Gap between panels", T::number, 0, 24, nullptr, "space float dock", Tier::main, "layout/gap" },
        { "colour", "Colour strength", T::percent, 0, 1.5, nullptr, "saturation intensity vibrance grey", Tier::main, "adjust/vibrance" },
        { "text.color", "Text", T::colour, 0, 0, nullptr, "font colour", Tier::main, "roles/text.primary" },
        { "text.quiet", "Quiet text", T::colour, 0, 0, nullptr, "muted labels", Tier::main, "roles/text.muted" },
        { "text.numbers", "Font for numbers", T::font, 0, 0, nullptr, "readout clock", Tier::main, "type/fonts/readout" },
        { "text.titles", "Font for titles", T::font, 0, 0, nullptr, "heading", Tier::main, "type/fonts/head" },
        { "light.angle", "Light from", T::number, -180, 180, nullptr, "direction shadow", Tier::main, "light/angle" },
        { "tracks", "Track colours", T::colours, 0, 0, nullptr, "palette clips", Tier::main, "tracks" },
        { "background.lights", "Background lights", T::lights, 0, 0, nullptr, "lava blobs gradient", Tier::main },
        { "effects.scanlines", "Scanlines", T::percent, 0, 1, nullptr, "crt screen retro", Tier::main, "post/scanlines", 1 },

        { "text.faint", "Faint text", T::colour, 0, 0, nullptr, "hint units", Tier::rare, "roles/text.faint" },
        { "text.off", "Text that's off", T::colour, 0, 0, nullptr, "disabled", Tier::rare, "roles/text.disabled" },
        { "text.lists", "Font for lists", T::font, 0, 0, nullptr, "browser files", Tier::rare, "type/fonts/list" },
        { "text.buttons", "Font for buttons", T::font, 0, 0, nullptr, "tabs", Tier::rare, "type/fonts/button" },
        { "text.case", "Capitals", T::choice, 0, 0, "none|uppercase|lowercase", "letters", Tier::rare, "type/case" },
        { "text.tracking", "Letter spacing", T::percent, -0.1, 0.5, nullptr, "kerning", Tier::rare, "type/tracking" },
        { "accent.deep", "Deep accent", T::colour, 0, 0, nullptr, "outline on", Tier::rare, "roles/accent.deep" },
        { "accent.on", "Text on the accent", T::colour, 0, 0, nullptr, "label", Tier::rare, "roles/accent.on" },
        { "focus", "Focus outline", T::colour, 0, 0, nullptr, "keyboard", Tier::rare, "roles/focus" },
        { "play", "Playing", T::colour, 0, 0, nullptr, "green state", Tier::rare, "roles/state.play" },
        { "record", "Recording", T::colour, 0, 0, nullptr, "red state", Tier::rare, "roles/state.record" },
        { "warning", "Warning", T::colour, 0, 0, nullptr, "amber state", Tier::rare, "roles/state.warning" },
        { "divider", "Thin lines", T::colour, 0, 0, nullptr, "line", Tier::rare, "roles/divider" },
        { "menu.fill", "Menus", T::colour, 0, 0, nullptr, "popup", Tier::rare, "roles/surface.panel" },
        { "background.gradient", "Background gradient", T::fill, 0, 0, nullptr, "colour", Tier::rare },
        { "background.grain", "Background grain", T::percent, 0, 1, nullptr, "noise", Tier::rare, "background/grain" },
        { "background.spread", "How far lights wander", T::percent, 0.05, 0.9, nullptr, "movement", Tier::rare, "background/spread" },
        { "effects.pixels", "Pixels", T::number, 0, 8, nullptr, "8-bit blocky", Tier::rare, "post/pixel", 2 },
        { "effects.dither", "Dither", T::percent, 0, 1, nullptr, "retro dots", Tier::rare, "post/dither", 2 },
        { "effects.dither.mono", "Dither in one colour", T::yesNo, 0, 0, nullptr, "retro", Tier::rare, "post/ditherMono" },
        { "effects.bloom", "Bloom", T::percent, 0, 1, nullptr, "glow haze", Tier::rare, "post/bloom", 3 },
        { "effects.bloom.color", "Bloom colour", T::colour, 0, 0, nullptr, "glow", Tier::rare, "post/bloomColor" },
        { "effects.tint", "Screen tint", T::colour, 0, 0, nullptr, "one colour monochrome", Tier::rare, "post/tint", 2 },
        { "cables.style", "Cables", T::choice, 0, 0, "none|curve|straight", "wires patch", Tier::rare, "cables/style" },
        { "cables.width", "Cable width", T::number, 0, 8, nullptr, "wires", Tier::rare, "cables/width" },
        { "cables.colors", "Cable colours", T::colours, 0, 0, nullptr, "wires", Tier::rare, "cables/colors" },
        { "cables.glow", "Cable glow", T::percent, 0, 1, nullptr, "wires", Tier::rare, "cables/glow" },
        { "cables.sag", "Cable sag", T::number, 0, 120, nullptr, "wires droop", Tier::rare, "cables/sag" },
    };
    return list;
}

const std::vector<Setting>& surfaceSettings()
{
    using T = Type;
    static const std::vector<Setting> list {
        { "fill", "Fill", T::fill, 0, 0, nullptr, "colour background gradient", Tier::main },
        { "corners", "Corners", T::corner, 0, 32, nullptr, "round square radius", Tier::main },
        { "outline", "Outline", T::number, 0, 4, nullptr, "border stroke line", Tier::main },
        { "shape", "Shape", T::choice, 0, 0, "flat|raised|soft|sunk|bevel|pressed", "shadow depth 3d", Tier::main, nullptr, 1 },
        { "glow", "Glow", T::percent, 0, 1, nullptr, "bloom light neon", Tier::main, nullptr, 1 },
        { "text", "Text", T::line, 0, 0, nullptr, "label", Tier::main },

        { "opacity", "Opacity", T::percent, 0, 1, nullptr, "see-through transparent" },
        { "blur", "Blur behind", T::number, 0, 64, nullptr, "glass frosted", Tier::fine, nullptr, 2 },
        { "sheen", "Sheen", T::percent, 0, 1, nullptr, "reflection gloss" },
        { "grain", "Grain", T::percent, 0, 1, nullptr, "noise texture" },
        { "padding", "Padding", T::number, 0, 48, nullptr, "inset space inside" },
        { "outline.color", "Outline colour", T::colour, 0, 0, nullptr, "border" },
        { "shadow.size", "Shadow size", T::number, 0, 64, nullptr, "blur" },
        { "shadow.distance", "Shadow distance", T::number, -32, 32, nullptr, "offset" },
        { "shadow.color", "Shadow colour", T::colour, 0, 0, nullptr, "dark side" },
        { "shadow.lit", "Lit side", T::colour, 0, 0, nullptr, "soft highlight" },
        { "edge.light", "Lit edge", T::percent, 0, 1, nullptr, "highlight line" },
        { "edge.dark", "Dark edge", T::percent, 0, 1, nullptr, "shade line" },
        { "edge.width", "Edge width", T::number, 1, 8, nullptr, "bevel" },
        { "glow.size", "Glow size", T::number, 0, 64, nullptr, "bloom" },
        { "glow.color", "Glow colour", T::colour, 0, 0, nullptr, "bloom" },
        { "marks", "Corner marks", T::marks, 0, 0, "none|brackets|dots|crosses|screws|squares|diamonds|ticks|notches", "decal" },
        { "marks.color", "Mark colour", T::colour, 0, 0, nullptr, "decal" },

        { "marks.size", "Mark size", T::number, 2, 48, nullptr, "decal", Tier::rare },
        { "marks.width", "Mark line width", T::number, 0, 8, nullptr, "decal", Tier::rare },
        { "marks.inset", "Mark distance from the corner", T::number, -24, 24, nullptr, "decal", Tier::rare },
        { "outline.style", "Outline drawn", T::choice, 0, 0, "full|corners", "border", Tier::rare },
        { "outline.length", "Corner outline length", T::number, 0, 64, nullptr, "border", Tier::rare },
        { "edge.side", "Lit from", T::choice, 0, 0, "above|below", "highlight pressed", Tier::rare },
        { "edge.soft", "Edge softness", T::number, 0, 12, nullptr, "highlight", Tier::rare },
        { "edge.light.color", "Lit edge colour", T::colour, 0, 0, nullptr, "highlight", Tier::rare },
        { "edge.dark.color", "Dark edge colour", T::colour, 0, 0, nullptr, "shade", Tier::rare },
        { "blur.colour", "Colour strength behind", T::percent, 0.5, 2, nullptr, "glass saturation", Tier::rare },
        { "pixels", "Stepped corners", T::yesNo, 0, 0, nullptr, "8-bit retro", Tier::rare },
    };
    return list;
}

const std::vector<Thing>& things()
{
    using T = Type;
    const auto main = Tier::main;
    static const Setting divider { "divider", "Dividing line", T::yesNo, 0, 0, nullptr, "line", Tier::rare, "./divider" };
    static const std::vector<Setting> clipRows {
        { "opacity", "Strength", T::percent, 0, 1, nullptr, "fill colour", main, "./fill" },
        { "corners", "Corners", T::number, 0, 32, nullptr, "round", main, "./radius" },
        { "outline", "Outline", T::number, 0, 4, nullptr, "border", main, "./outline" },
        { "wave", "Waveform", T::line, 0, 0, nullptr, "line notes", main, "./wave" },
        { "glow", "Glow", T::number, 0, 32, nullptr, "neon", main, "./glow", 1 },
        { "start", "Line where it starts", T::number, 0, 4, nullptr, "note", Tier::fine, "./start" },
        { "repeat", "Repeats", T::percent, 0, 1, nullptr, "loop", Tier::fine, "./repeat" },
        { "muted", "Muted clip", T::percent, 0, 1, nullptr, "faint silent off", Tier::fine, "./muted" },
    };
    static const std::vector<Setting> lineRows {
        { "width", "Width", T::number, 0, 6, nullptr, "thick", main, "./width" },
        { "glow", "Glow", T::number, 0, 24, nullptr, "neon", main, "./glow", 1 },
    };
    static const std::vector<Setting> meterRows {
        { "width", "Width", T::number, 1, 16, nullptr, "thick", main, "./width" },
        { "corners", "Corners", T::number, 0, 8, nullptr, "round", main, "./radius" },
        { "glow", "Glow", T::number, 0, 16, nullptr, "neon", main, "./glow", 1 },
        { "ticks", "Ticks", T::number, 0, 24, nullptr, "scale", main, "./ticks" },
    };
    static const std::vector<Setting> handleRows {
        { "size", "Size", T::number, 0, 24, nullptr, "point", main, "./size" },
        { "glow", "Glow", T::number, 0, 24, nullptr, "neon", main, "./glow", 1 },
    };
    static const std::vector<Setting> ringRows {
        { "show", "Shown", T::yesNo, 0, 0, nullptr, "value", main, "./show" },
        { "width", "Width", T::number, 1, 8, nullptr, "thick", main, "./width" },
    };
    static const std::vector<Setting> selectionRows {
        { "color", "Colour", T::colour, 0, 0, nullptr, "selected outline", main, "./color" },
        { "width", "Width", T::number, 0, 6, nullptr, "selected", main, "./width" },
    };
    const auto with = [] (std::vector<Setting> rows, std::initializer_list<Setting> more)
    {
        rows.insert (rows.end(), more);
        return rows;
    };

    static const std::vector<Thing> list {
        { "all", "Everything", nullptr, true, {}, {} },

        { "panel", "Panels", "all", true, {}, {} },
        { "status", "Window bars", "panel", true, {}, { "window" }, "menu status" },
        { "transport", "Transport", "panel", true, {}, { "transport" }, "play" },
        { "browser", "Sounds", "panel", true, {}, { "browser" }, "files" },
        { "tracks", "Arrangement", "panel", true, {}, { "arrangement" }, "timeline" },
        { "notes", "Notes", "panel", true, {}, {}, "piano roll" },
        { "audio", "Audio", "panel", true, {}, {}, "warp" },
        { "session", "Session", "panel", true, {}, {}, "cells scenes" },
        { "beat", "Beat", "panel", true, {}, { "beat" }, "steps" },
        { "mixer", "Mixer", "panel", true, {}, { "mixer" }, "routing" },
        { "devices", "Devices", "panel", true, {}, { "devices" }, "plugins" },
        { "guide", "Guide", "panel", true, {}, {}, "help" },
        { "settings", "Settings", "panel", true, {}, { "settings" }, "options" },
        { "rack", "Racks", "panel", true, {}, { "devices/rack" } },
        { "chain", "Rack chains", "panel", true, {}, { "devices/chain" } },

        { "card", "Cards", "all", true, {}, {}, "box section" },
        { "header", "Track headers", "card", true, { divider }, { "parts:header", "arrangement/header" }, "name" },
        { "head", "Session columns", "card", true, { divider }, { "arrangement/session/head" } },
        { "tools", "Tool rows", "card", true, { divider }, { "arrangement/notes/tools", "arrangement/audio/tools" }, "pen notes audio" },
        { "keyboard", "Piano keys' strip", "card", true, { divider }, { "arrangement/notes/keys" } },
        { "strip", "Mixer strips", "card", true, {}, { "mixer/strip" }, "channel" },
        { "device", "Devices' cards", "card", true, {}, { "devices/card" }, "plugin effect" },
        { "section", "Settings sections", "card", true, {}, { "settings/section" } },
        { "topic", "Guide cards", "card", true, {}, { "browser/guide" }, "help" },
        { "properties", "Properties", "card", true, {}, { "arrangement/notes/portal" }, "inspector" },

        { "button", "Buttons", "all", true, {}, { "window/button", "window/menu", "window/workspace-drawing" }, "drop-down" },
        { "button.on", "Buttons that are on", "button", true, {}, {}, "active lit" },
        { "scene", "Scenes", "button", true, {}, { "arrangement/session/scene" }, "session" },
        { "source", "Modulation sources", "button", true, {}, { "devices/source" }, "lfo" },
        { "back", "Back to arrangement", "button", true, {}, { "arrangement/back" } },
        { "properties.button", "Properties buttons", "button", true, {}, { "arrangement/notes/portal/icon" } },
        { "insert", "Mixer inserts", "button", true, {}, { "mixer/strip/insert" }, "device plugin effect" },
        { "cap", "Fader caps", "button", true, {}, { "mixer/strip/fader" }, "volume" },

        { "field", "Fields", "all", true, {}, { "window/field", "window/slider", "window/switch" }, "box entry number" },
        { "tab.on", "The open tab", "field", true, { { "line", "Line while it has the focus", T::number, 0, 6, nullptr, "focus", Tier::fine, "./focus" } }, { "window/tab", "arrangement/notes/portal/tab" }, "selected" },
        { "ruler", "Ruler", "field", true, { { "ticks", "Ticks", T::yesNo, 0, 0, nullptr, "lines", Tier::rare, "./ticks" } }, { "arrangement/ruler" }, "time bars" },
        { "velocity", "Velocity lane", "field", true, {}, { "arrangement/notes/velocity" }, "notes" },
        { "cell.empty", "Empty cells", "field", true, {}, { "arrangement/session/empty" }, "session" },
        { "cell.recording", "Cells being recorded", "field", true, {}, { "arrangement/session/recording" }, "session" },
        { "properties.field", "Properties fields", "field", true, {}, { "arrangement/notes/portal/field" } },
        { "properties.check", "Properties check boxes", "field", true, {}, { "arrangement/notes/portal/check" } },

        { "screen", "Screens", "all", true, { { "grid", "Lines over a screen", T::number, 0, 12, nullptr, "divisions", Tier::rare, "parts/screen/grid" },
                                                { "guides", "Guides on a screen", T::yesNo, 0, 0, nullptr, "zero", Tier::rare, "parts/screen/guides" } }, {}, "display" },
        { "position", "Position display", "screen", true, {}, { "transport/position" }, "clock time" },
        { "device.screen", "Device screens", "screen", true, {}, { "devices/screen" }, "picture" },

        { "knob", "Knobs", "all", true, {}, { "window/knob" }, "dial" },

        { "clip", "Clips", nullptr, false, with (clipRows, {
            { "color", "Coloured by", T::choice, 0, 0, "track|own", "track", Tier::fine, "./colour" },
            { "audio", "Audio clips", T::colour, 0, 0, nullptr, "colour", Tier::rare, "roles/clip.fill" },
            { "midi", "MIDI clips", T::colour, 0, 0, nullptr, "colour", Tier::rare, "roles/clip.midiFill" },
            { "lines", "Waveforms outside clips", T::colour, 0, 0, nullptr, "sound", Tier::rare, "roles/clip.wave" },
            { "name", "Clip names", T::colour, 0, 0, nullptr, "text", Tier::rare, "roles/clip.name" },
            { "fade", "Fades", T::colour, 0, 0, nullptr, "curve", Tier::rare, "roles/clip.fade" },
            { "gain", "Gain line", T::colour, 0, 0, nullptr, "volume", Tier::rare, "roles/clip.gain" } }), { "parts:clip", "arrangement/clip" }, "audio midi region" },
        { "take", "Takes", "clip", false, clipRows, { "arrangement/take" }, "comp" },
        { "cell", "Cells", "clip", false, clipRows, { "arrangement/session/cell" }, "session" },
        { "sound", "The sound up close", "clip", false, clipRows, { "arrangement/audio/sound" }, "audio wave" },
        { "note", "Notes", "clip", false, clipRows, { "arrangement/notes/note" }, "midi piano roll" },
        { "note.ghost", "Notes of other clips", "clip", false, clipRows, { "arrangement/notes/ghost" }, "ghost" },
        { "note.written", "Where a note was written", "clip", false, clipRows, { "arrangement/notes/written" }, "adjustment" },
        { "marker", "Markers", "clip", false, clipRows, { "arrangement/marker" }, "song place" },
        { "marker.line", "Marker lines", "clip", false, clipRows, { "arrangement/markerLine" } },
        { "timeline.section", "Song sections", "clip", false, clipRows, { "arrangement/section" }, "verse chorus" },
        { "timeline.shade", "Section shading", "clip", false, clipRows, { "arrangement/sectionShade" }, "verse chorus" },
        { "tempo", "Tempo tags", "clip", false, clipRows, { "arrangement/tempo" }, "bpm" },
        { "learning", "Learn mode", "clip", false, clipRows, { "devices/learning" }, "midi map" },

        { "lanes", "Track lanes", nullptr, false, {
            { "fill", "Fill", T::colour, 0, 0, nullptr, "colour background", main, "roles/track.lane" },
            { "tint", "Track's colour in it", T::percent, 0, 0.4, nullptr, "wash", main, "./lane" } }, { "parts:track", "arrangement/track" }, "arrangement" },
        { "mark", "Track marks", nullptr, false, {
            { "style", "Shape", T::choice, 0, 0, "bar|dot|wash|none", "track colour stripe", main, "./mark/shape" },
            { "width", "Width", T::number, 0, 12, nullptr, "track", main, "./mark/width" },
            { "corners", "Corners", T::number, 0, 8, nullptr, "round", Tier::fine, "./mark/radius" },
            { "inset", "Distance in", T::number, 0, 24, nullptr, "", Tier::fine, "./mark/inset" },
            { "glow", "Glow", T::number, 0, 24, nullptr, "neon", Tier::fine, "./mark/glow", 1 },
            { "wash", "Wash strength", T::percent, 0, 1, nullptr, "", Tier::fine, "./mark/wash" },
            { "color", "Coloured by", T::choice, 0, 0, "track|type", "", Tier::fine, "./mark/colour" },
            { "audio", "Audio tracks", T::colour, 0, 0, nullptr, "type", Tier::rare, "roles/track.audio" },
            { "midi", "MIDI tracks", T::colour, 0, 0, nullptr, "type", Tier::rare, "roles/track.midi" } }, { "parts:track", "arrangement/track" }, "colour" },
        { "grid", "Grid", nullptr, false, {
            { "lines", "Lines", T::choice, 0, 0, "none|bars|beats|eighths|sixteenths", "arrangement", main, "./lines" },
            { "color", "Colour", T::colour, 0, 0, nullptr, "", main, "roles/grid" },
            { "bars", "Bar lines", T::colour, 0, 0, nullptr, "", main, "roles/grid.bar" } }, { "parts:grid", "arrangement/grid" }, "beat bar" },
        { "loop", "Loop", nullptr, false, {
            { "color", "Colour", T::colour, 0, 0, nullptr, "ruler", main, "roles/ruler.loop" },
            { "off", "While it's off", T::colour, 0, 0, nullptr, "ruler", main, "roles/ruler.loopOff" } }, {}, "cycle" },
        { "playhead", "Playhead", nullptr, false, with (lineRows, { { "color", "Colour", T::colour, 0, 0, nullptr, "cursor line", main, "roles/playhead" } }),
          { "parts:playhead", "arrangement/playhead" }, "cursor" },
        { "cell.progress", "How far a cell has played", "playhead", false, lineRows, { "arrangement/session/progress" }, "session" },
        { "meter", "Meters", nullptr, false, with (meterRows, {
            { "color", "Colour", T::colour, 0, 0, nullptr, "level", main, "roles/meter.ok" },
            { "hot", "Loud", T::colour, 0, 0, nullptr, "level peak", main, "roles/meter.hot" },
            { "clip", "Too loud", T::colour, 0, 0, nullptr, "clipping red", Tier::fine, "roles/meter.clip" },
            { "peak", "Peak line", T::colour, 0, 0, nullptr, "hold", Tier::fine, "roles/meter.peakHold" } }), { "parts:meter" }, "level volume" },
        { "strip.meter", "Mixer meters", "meter", false, meterRows, { "mixer/strip/meter" } },
        { "device.meter", "Device meters", "meter", false, meterRows, { "devices/meter" }, "output" },
        { "header.meter", "Track header meters", "meter", false, meterRows, { "arrangement/header/meter" } },
        { "selection", "Selection", nullptr, false, with (selectionRows, {
            { "box", "Drag box", T::colour, 0, 0, nullptr, "marquee", Tier::fine, "roles/selection.box" } }), { "parts:selection" }, "selected" },
        { "header.on", "The selected track", nullptr, false, { { "fill", "Fill", T::colour, 0, 0, nullptr, "highlight row", main, "roles/surface.highlight" } }, {}, "list row" },
        { "range", "Time range", "selection", false, selectionRows, { "arrangement/range", "arrangement/notes/range" }, "span" },
        { "adjusted", "Notes of an adjustment", "selection", false, selectionRows, { "arrangement/notes/adjusted" } },
        { "pitch.line", "Pitch line on a note", "selection", false, selectionRows, { "arrangement/notes/pitchLine" }, "bend" },
        { "lane.dot", "Lane data dot", "selection", false, selectionRows, { "arrangement/notes/laneData" } },
        { "changed", "Changed settings", "selection", false, selectionRows, { "settings/changed" } },
        { "curve", "Automation", nullptr, false, {
            { "color", "Colour", T::colour, 0, 0, nullptr, "line", main, "roles/automation.line" },
            { "width", "Width", T::number, 0.5, 6, nullptr, "line", main, "./width" },
            { "point", "Point size", T::number, 0, 24, nullptr, "dot", main, "./point" },
            { "under", "Colour under it", T::percent, 0, 1, nullptr, "fill", main, "./fill" },
            { "glow", "Glow", T::number, 0, 24, nullptr, "neon", main, "./glow", 1 },
            { "points", "Points", T::colour, 0, 0, nullptr, "dot", Tier::fine, "roles/automation.point" },
            { "off", "While it's off", T::colour, 0, 0, nullptr, "", Tier::fine, "roles/automation.off" },
            { "by", "Coloured by", T::choice, 0, 0, "track|highlight", "", Tier::fine, "parts/track/laneColour" } }, { "parts:curve", "arrangement/automation" }, "lane line" },
        { "bend", "Bend handles", nullptr, false, handleRows, { "parts:handle", "arrangement/automation/handle" }, "curve" },
        { "warp", "Warp markers", "bend", false, handleRows, { "arrangement/audio/marker" }, "audio time" },
        { "ring", "Knob rings", nullptr, false, with (ringRows, { { "track", "Behind the ring", T::colour, 0, 0, nullptr, "groove", main, "roles/knob.track" } }), { "parts:knobArc" }, "arc value" },
        { "ring.modulation", "Modulation rings", "ring", false, ringRows, { "devices/modulation" }, "lfo" },
        { "ring.amount", "Modulated amounts", "ring", false, ringRows, { "arrangement/notes/portal/modulation" }, "lfo" },
        { "icon", "Icons", nullptr, false, {
            { "weight", "Line weight", T::number, 0.5, 4, nullptr, "thick", main, "./weight" },
            { "letters", "Letters on track buttons", T::yesNo, 0, 0, nullptr, "m s r", main, "./letters" },
            { "fold", "Fold mark", T::choice, 0, 0, "triangle|chevron", "arrow", main, "./fold" },
            { "fold.size", "Fold mark size", T::percent, 0.5, 2, nullptr, "arrow", main, "./foldSize" } }, { "parts:icon", "window/icon" }, "picture symbol" },
        { "scrollbar", "Scroll bars", nullptr, false, {
            { "width", "Width", T::number, 0, 24, nullptr, "thick", main, "./width" },
            { "corners", "Corners", T::number, -1, 12, nullptr, "round", main, "./radius" },
            { "color", "Colour", T::colour, 0, 0, nullptr, "", main, "./color" } }, { "parts:scrollbar", "window/scrollbar" }, "slider" },
        { "groove", "Fader grooves", nullptr, false, { { "width", "Width", T::number, 0, 24, nullptr, "slider thick", main, "./width" } }, { "parts:fader" }, "slider" },
        { "float", "Floating panels", nullptr, false, {
            { "outline.color", "Outline", T::colour, 0, 0, nullptr, "border", main, "./outline" },
            { "shadow.size", "Shadow size", T::number, 0, 48, nullptr, "", main, "./shadow", 1 },
            { "shadow.distance", "Shadow distance", T::number, 0, 24, nullptr, "offset", main, "./offset" },
            { "shadow", "Shadow strength", T::percent, 0, 1, nullptr, "dark", main, "./darkness" } }, { "parts:float", "window/float" }, "window" },
        { "drop", "Drop places", nullptr, false, {
            { "color", "Colour", T::colour, 0, 0, nullptr, "", main, "./color" },
            { "faint", "Every place", T::percent, 0, 1, nullptr, "outline", main, "./faint" },
            { "lit", "Under the mouse", T::percent, 0, 1, nullptr, "fill", main, "./lit" },
            { "wash", "Where it lands", T::percent, 0, 1, nullptr, "fill", main, "./wash" },
            { "width", "Outline", T::number, 0, 8, nullptr, "line", main, "./width" } }, { "parts:drop", "window/drop" }, "drag dock" },
        { "list", "Sound list", nullptr, false, {
            { "dividers", "Dividing lines", T::yesNo, 0, 0, nullptr, "rows", main, "./dividers" },
            { "folder", "Folders", T::colour, 0, 0, nullptr, "browser", main, "roles/browser.folder" },
            { "sound", "Sounds", T::colour, 0, 0, nullptr, "browser file", main, "roles/browser.sound" },
            { "path", "Where it is", T::colour, 0, 0, nullptr, "browser path", main, "roles/browser.path" },
            { "wave", "Waveform", T::colour, 0, 0, nullptr, "browser preview", main, "roles/browser.wave" },
            { "position", "Playing position", T::colour, 0, 0, nullptr, "browser preview", main, "roles/browser.position" } }, { "parts:list", "browser/list" }, "browser rows" },
        { "step", "Beat steps", nullptr, false, {
            { "on", "On", T::colour, 0, 0, nullptr, "hit", main, "roles/beat.stepOn" },
            { "off", "Off", T::colour, 0, 0, nullptr, "empty", main, "roles/beat.stepOff" },
            { "shade", "Every other beat", T::colour, 0, 0, nullptr, "group", main, "roles/beat.stepShade" },
            { "playing", "Playing now", T::colour, 0, 0, nullptr, "", main, "roles/beat.stepPlaying" },
            { "value", "Value bars", T::colour, 0, 0, nullptr, "velocity", main, "roles/beat.value" },
            { "wave", "Waveform", T::colour, 0, 0, nullptr, "sample", main, "roles/beat.wave" },
            { "dot", "Clip dots", T::colour, 0, 0, nullptr, "", Tier::fine, "roles/beat.clipDot" } }, {}, "sequencer" },
        { "keys", "Piano keys", nullptr, false, {
            { "white", "White keys", T::colour, 0, 0, nullptr, "keyboard", main, "roles/notes.key" },
            { "black", "Black keys", T::colour, 0, 0, nullptr, "keyboard", main, "roles/notes.keyBlack" },
            { "root", "The root", T::colour, 0, 0, nullptr, "scale", main, "roles/notes.root" },
            { "rows", "Rows of black keys", T::colour, 0, 0, nullptr, "lanes", main, "roles/notes.rowBlack" },
            { "scale", "Rows in the scale", T::colour, 0, 0, nullptr, "lanes", main, "roles/notes.rowScale" },
            { "root.rows", "Rows of the root", T::colour, 0, 0, nullptr, "lanes", main, "roles/notes.rowRoot" },
            { "outside", "Outside the clip", T::colour, 0, 0, nullptr, "dark", Tier::fine, "roles/notes.outside" } }, {}, "piano roll" },
        { "switch", "Switches", nullptr, false, { { "knob", "The part that slides", T::colour, 0, 0, nullptr, "toggle", main, "roles/switch.knob" } }, {}, "toggle" },
        { "block", "Properties titles", nullptr, false, { divider }, { "arrangement/notes/portal/block" }, "", true },
    };
    return list;
}

const std::vector<Row>& rows()
{
    static const auto list = []
    {
        std::vector<Row> out;
        for (const auto& s : windowSettings())
            out.push_back ({ s.key, nullptr, &s });
        for (const auto& t : things())
        {
            if (t.surface)
                for (const auto& s : surfaceSettings())
                    out.push_back ({ juce::String (t.key) + "." + s.key, &t, &s });
            for (const auto& s : t.own)
                out.push_back ({ juce::String (t.key) + "." + s.key, &t, &s });
        }
        return out;
    }();
    return list;
}

const Row* findRow (const juce::String& key)
{
    static const auto index = []
    {
        std::unordered_map<juce::String, const Row*> out;
        for (const auto& r : rows())
        {
            jassert (! out.contains (r.key));   // two settings with one name
            out[r.key] = &r;
        }
        return out;
    }();
    const auto found = index.find (key);
    return found != index.end() ? found->second : nullptr;
}

const Thing* findThing (const juce::String& key)
{
    for (const auto& t : things())
        if (key == t.key)
            return &t;
    return nullptr;
}

const std::vector<PanelName>& panels()
{
    static const std::vector<PanelName> list {
        { "transport", Zone::transport }, { "browser", Zone::browser }, { "tracks", Zone::arrangement }, { "notes", Zone::notes },
        { "audio", Zone::audio }, { "session", Zone::session }, { "mixer", Zone::mixer }, { "devices", Zone::devices },
        { "beat", Zone::beat }, { "guide", Zone::guide }, { "settings", Zone::settings }, { "status", Zone::window } };
    return list;
}

const char* panelKey (Zone z)
{
    for (const auto& p : panels())
        if (p.zone == z)
            return p.key;
    return "status";
}

juce::String nearest (const juce::String& word, const juce::StringArray& words)
{
    juce::String best;
    int bestDistance = 99;
    for (const auto& w : words)
    {
        std::vector<int> row ((size_t) w.length() + 1);
        std::iota (row.begin(), row.end(), 0);
        for (int i = 1; i <= word.length(); ++i)
        {
            auto diagonal = std::exchange (row[0], i);
            for (int j = 1; j <= w.length(); ++j)
            {
                const auto next = std::min ({ row[(size_t) j] + 1, row[(size_t) j - 1] + 1, diagonal + (word[i - 1] == w[j - 1] ? 0 : 1) });
                diagonal = std::exchange (row[(size_t) j], next);
            }
        }
        if (row.back() < bestDistance)
        {
            bestDistance = row.back();
            best = w;
        }
    }
    return bestDistance <= std::max (2, word.length() / 3) ? best : juce::String();
}
} // namespace wwd::look
