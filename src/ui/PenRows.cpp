#include "PenRows.h"
#include "DragFeel.h"
#include "PortalIcons.h"

namespace wwd
{
namespace
{
const char* penActionOf (PenShape shape)
{
    switch (shape)
    {
        case PenShape::free:     return "notes.penFree";
        case PenShape::line:     return "notes.penLine";
        case PenShape::sine:     return "notes.penSine";
        case PenShape::triangle: return "notes.penTriangle";
        case PenShape::square:   return "notes.penSquare";
        case PenShape::random:   return "notes.penRandom";
    }
    return "notes.penFree";
}

int indexOf (PenShape shape)
{
    const auto& all = penShapes();
    return (int) (std::find_if (all.begin(), all.end(), [shape] (const auto& p) { return p.first == shape; }) - all.begin());
}
} // namespace

PortalRow lengthRow (const juce::String& id, const juce::String& label, const juce::String& tip, TimeValue& value, const std::vector<TimeUnit>& units,
                     std::function<TimeScale()> scale, std::function<void()> changed)
{
    using Options = NoteToolOptions;
    std::vector<TimeTravel> travels;
    for (const auto u : units)
        travels.push_back (u == TimeUnit::milliseconds ? TimeTravel { u, 5.0, 2000.0 }
                         : u == TimeUnit::gridSteps    ? TimeTravel { u, Options::penStepsMin, Options::penStepsMax }
                                                       : TimeTravel { u, Options::penNoteMin, Options::penNoteMax });
    return asNumber (timeRow (id, label, tip, [&value] { return value; }, [&value, changed = std::move (changed)] (TimeValue v) { value = v; changed(); }, std::move (travels), std::move (scale)));
}

std::vector<PortalRow> penRows (const juce::String& id, ToolOptions& tools, Actions& actions, ActionScope& scope, std::function<TimeScale()> scale,
                                const juce::String& alsoFor, std::function<bool()> alsoStep)
{
    juce::StringArray names;
    for (const auto& [shape, name] : penShapes())
        names.add (name);
    return { iconRow (id + ".pen", "Pen shape", "What the Draw tool draws in lanes. Shift+P cycles the shapes", names,
                      [] (int i) { return portalIcons::pen (penShapes()[(size_t) i].first); }, [&tools] { return indexOf (tools.options.pen); },
                      [&actions, &scope] (int i) { actions.run (penActionOf (penShapes()[(size_t) i].first), &scope); }),
             when (lengthRow (id + ".step", "Step width", "How wide each step is, for the Sine, Triangle, Square and Random pens" + (alsoFor.isNotEmpty() ? " and " + alsoFor : juce::String())
                                  + "; the wheel while drawing in a lane changes it too",
                              tools.options.penStep, { TimeUnit::gridSteps, TimeUnit::noteValue }, std::move (scale), [&tools] { tools.changed(); }),
                   [&tools, alsoStep = std::move (alsoStep)] { return penUsesStep (tools.options.pen) || alsoStep(); }, 0) };
}

void handlePens (ActionScope& scope, ToolOptions& tools, std::function<bool()> enabled)
{
    const auto choose = [&tools] (PenShape shape)
    {
        tools.options.pen = shape;
        tools.changed();
    };
    for (const auto& [shape, name] : penShapes())
        scope.handle (penActionOf (shape), [choose, shape = shape] { choose (shape); }, enabled, [&tools, shape = shape] { return tools.options.pen == shape; });
    scope.handle ("notes.nextPen", [choose, &tools] { choose (penShapes()[(size_t) (indexOf (tools.options.pen) + 1) % penShapes().size()].first); }, enabled);
}
} // namespace wwd
