#include "MapSpot.h"
#include "engine/Automation.h"

namespace wwd
{
void paintLearning (juce::Graphics& g, const Theme& t, juce::Rectangle<float> area, float radius)
{
    const auto& part = t.partsOf ("devices/learning").clip;
    area = area.reduced (part.outline / 2.0f);
    g.setColour (t.roles.accent.withAlpha (part.fill));
    g.fillRoundedRectangle (area, radius);
    g.setColour (t.roles.accent);
    g.drawRoundedRectangle (area, radius, part.outline);
}

MapSpot::MapSpot (te::AutomatableParameter& p)
    : MapSpot ([param = te::AutomatableParameter::Ptr (&p)] { return &param->getEdit(); },
               [param = te::AutomatableParameter::Ptr (&p)] (const ModSource& source) { return canModulate (source, *param); },
               [param = te::AutomatableParameter::Ptr (&p)] (ControlLearn& learn, const ModSource&, bool another) { learn.choose (*param, another); })
{
}

MapSpot::MapSpot (std::function<te::Edit*()> e, std::function<bool (const ModSource&)> t, std::function<void (ControlLearn&, const ModSource&, bool)> c)
    : edit (std::move (e)), takes (std::move (t)), chosen (std::move (c))
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip ("Click to connect. Shift-click to connect and go on to another; Esc cancels.");
    setVisible (false);
}

ModSource MapSpot::waiting() const
{
    auto* song = edit();
    auto* learn = song != nullptr ? ControlLearn::of (*song) : nullptr;
    if (learn == nullptr || learn->mapping().isEmpty())
        return {};
    const auto source = findSource (*song, learn->mapping());
    return source && takes (source) ? source : ModSource();
}

void MapSpot::refresh()
{
    const auto lit = bool (waiting());
    if (lit != isVisible())
    {
        setVisible (lit);
        toFront (false);
    }
}

bool MapSpot::choose (bool another)
{
    const auto source = waiting();
    if (! source)
        return false;
    const juce::Component::SafePointer<MapSpot> safe (this);
    const auto connect = chosen;   // connecting can take this one's control away
    connect (*ControlLearn::of (*edit()), source, another);
    if (safe != nullptr)
        refresh();
    return true;
}

void MapSpot::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    paintLearning (g, t, getLocalBounds().toFloat(), (float) t.radius.s);
}

void MapSpot::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        choose (e.mods.isShiftDown());
}

namespace
{
/** Hosted plugins' controls a source can take. Ours connect by a click instead: a move must not. */
juce::Array<te::AutomatableParameter*> hostedFor (const ModSource& source)
{
    juce::Array<te::AutomatableParameter*> hosted;
    for (auto* param : laneControls (source.edit()))
        if (auto* plugin = param->getPlugin(); plugin != nullptr && isHosted (*plugin) && canModulate (source, *param))
            hosted.add (param);
    return hosted;
}
} // namespace

void mapNewPlugins (te::Edit& edit)
{
    if (auto* learn = ControlLearn::of (edit); learn != nullptr && learn->mapping().isNotEmpty())
        if (const auto source = findSource (edit, learn->mapping()))
            learn->watch (hostedFor (source));
}

void startMapping (const ModSource& source, std::function<void (const ModSource&, te::AutomatableParameter&)> connected)
{
    auto* learn = ControlLearn::of (source.edit());
    if (learn == nullptr)
        return;
    learn->start (ControlLearn::mapTo + source.id(), hostedFor (source), [id = source.id(), connected = std::move (connected)] (te::AutomatableParameter& param)
    {
        const auto from = findSource (param.getEdit(), id);
        if (! from || ! canModulate (from, param))
            return;
        param.getEdit().getUndoManager().beginNewTransaction();
        if (auto* plugin = param.getPlugin(); plugin != nullptr && isHosted (*plugin) && ! isPinned (param))
            setPinned (param, true);   // on its card, so its ring shows
        const auto moving = modulationsOf (param);
        if (std::none_of (moving.begin(), moving.end(), [&from] (auto& m) { return m.source == from; }))
            modulate (from, param);
        if (connected != nullptr)
            connected (from, param);
    });
}
} // namespace wwd
