#include "InsertList.h"
#include "RackHead.h"
#include "engine/Beat.h"
#include "engine/Bounce.h"
#include "engine/RackChains.h"
#include "engine/Sampler.h"
#include "theme/Elements.h"
#include "theme/ThemeText.h"

namespace wwd
{
InsertList::InsertList (te::Track& t, const InsertHost& h) : track (t), host (h)
{
    tagElement (*this, "mixer/strip/insert");
    songChanged();
}

int InsertList::rowHeight (const Theme& t) { return t.size.row - t.space.s; }

bool InsertList::songChanged()
{
    std::vector<Row> now;
    const auto sounds = isBeatTrack (track) ? rowsOf (track) : juce::Array<SamplerPlugin*>();
    std::vector<Rack> open;
    for (auto* plugin : deviceChain (track))
    {
        const auto around = racksAround (*plugin);
        auto hidden = false;
        for (size_t depth = 0; depth < around.size() && ! hidden; ++depth)
        {
            const auto& rack = around[depth];
            if (std::find (open.begin(), open.end(), rack) == open.end())
            {
                const auto inside = devicesIn (track, rack);
                now.push_back ({ inside.getFirst(), inside.getLast(), rack, rack.name(), (int) depth, isRackOn (track, rack) });
                open.push_back (rack);
            }
            hidden = rack.isFolded();
        }
        if (hidden)
            continue;
        const auto isSound = sounds.contains (dynamic_cast<SamplerPlugin*> (plugin));
        if (isSound && ! now.empty() && now.back().sounds)   // the beat's sounds are one row
        {
            now.back().last = plugin;
            continue;
        }
        now.push_back ({ plugin, plugin, {}, isSound ? juce::String (sounds.size()) + (sounds.size() == 1 ? " sound" : " sounds") : plugin->getName(),
                         (int) around.size(), plugin->isEnabled(), plugin->isMissing(), isSound });
    }
    const auto isNowFrozen = isFrozen (track);
    if (now == rows && isNowFrozen == frozen)
        return false;
    const auto resized = now.size() != rows.size();
    rows = std::move (now);
    frozen = isNowFrozen;
    repaint();
    return resized;
}

//==============================================================================
int InsertList::rowAt (int y) const
{
    const auto row = y / rowHeight (ThemeLookAndFeel::theme (*this));
    return y >= 0 && row < count() ? row : -1;
}

juce::Rectangle<int> InsertList::boundsOf (int row) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto height = rowHeight (t);
    return juce::Rectangle<int> (0, row * height, getWidth(), height - t.line).withTrimmedLeft (std::min (rows[(size_t) row].depth * t.space.s, getWidth() / 3));
}

juce::Rectangle<int> InsertList::lightOf (int row) const
{
    const auto area = boundsOf (row);
    return area.withWidth (area.getHeight() - ThemeLookAndFeel::theme (*this).space.xs);
}

void InsertList::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto& material = t.material (MaterialRole::raised, "mixer/strip/insert");
    for (int i = 0; i < count(); ++i)
    {
        const auto& row = rows[(size_t) i];
        auto area = boundsOf (i);
        if (! g.getClipBounds().intersects (area))
            continue;
        paintMaterial (g, area.toFloat(), material, { t, this }, (float) t.radius.s);

        const auto lit = row.on && ! frozen && ! row.missing;
        if (const auto light = lightOf (i).toFloat(); ! frozen && ! row.sounds)
        {
            const auto dot = juce::Rectangle<float> ((float) t.space.s, (float) t.space.s).withCentre (light.getCentre());
            g.setColour (lit ? t.roles.accent : t.roles.textFaint);
            lit ? g.fillEllipse (dot) : g.drawEllipse (dot.reduced ((float) t.line / 2), (float) t.line);
        }
        area.removeFromLeft (frozen || row.sounds ? t.space.xs : lightOf (i).getWidth());
        if (row.rack)
            paintChevron (g, t, area.removeFromRight (t.space.m + t.space.xs).toFloat().getCentre(), row.rack.isFolded() ? Chevron::right : Chevron::down);
        g.setColour (row.missing ? t.roles.stateWarning : textColour (t, material, lit ? t.roles.textPrimary : t.roles.textMuted));
        ThemeText::draw (g, t, TextStyle::small, row.name, area.toFloat(), juce::Justification::centredLeft);
    }
    if (lineAt.has_value())
    {
        g.setColour (t.roles.accent);
        g.fillRect (0, juce::jlimit (0, std::max (0, getHeight() - 2 * t.line), *lineAt - t.line), getWidth(), 2 * t.line);
    }
}

juce::String InsertList::getTooltip()
{
    const auto at = rowAt (getMouseXYRelative().y);
    if (at < 0)
        return frozen ? "The track is frozen, so its devices rest" : "Click to add a device";
    const auto& row = rows[(size_t) at];
    if (row.sounds)
        return "The beat's sounds: click to see them in Devices";
    if (row.missing)
        return row.name + " isn't on this computer, so it does nothing here. Its settings are kept";
    if (frozen)
        return row.name + ": the track is frozen, so its devices rest. Unfreeze it to change them";
    if (lightOf (at).contains (getMouseXYRelative()))
        return row.on ? "On: click to switch it off" : "Off: click to switch it on";
    return row.name + ". Click to open, drag to move, Alt-drag to copy, to another track too";
}

//==============================================================================
void InsertList::mouseDown (const juce::MouseEvent& e)
{
    if (const auto at = rowAt (e.y); at >= 0 && e.mods.isPopupMenu() && ! rows[(size_t) at].sounds)
    {
        const auto row = rows[(size_t) at];
        host.menu (track, row.rack ? nullptr : row.first.get(), row.rack);
    }
}

void InsertList::mouseDrag (const juce::MouseEvent& e)
{
    const auto at = rowAt (e.getMouseDownY());
    if (at < 0 || e.mods.isPopupMenu() || ! e.mouseWasDraggedSinceMouseDown())
        return;
    const auto& row = rows[(size_t) at];
    if (row.sounds || isChain (row.rack) || frozen)
        return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this); container != nullptr && ! container->isDragAndDropActive())
        container->startDragging (row.rack ? DeviceDrag::of (row.rack) : DeviceDrag::of (*row.first), this,
                                  juce::ScaledImage (createComponentSnapshot (boundsOf (at), true, 2.0f), 2.0));
}

void InsertList::mouseUp (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.mouseWasDraggedSinceMouseDown())
        return;
    const auto at = rowAt (e.y);
    if (at < 0)
        return frozen ? void() : host.add (track, *this);
    const auto row = rows[(size_t) at];   // a click can change the rows
    if (row.rack && e.x >= boundsOf (at).getRight() - 2 * ThemeLookAndFeel::theme (*this).space.m)
        return setFolded (row.rack, ! row.rack.isFolded());
    if (! frozen && ! row.sounds && lightOf (at).contains (e.getPosition()))
    {
        if (! row.rack)
            return setDeviceOn (*row.first, ! row.on);
        track.edit.getUndoManager().beginNewTransaction();
        return setRackOn (track, row.rack, ! row.on);
    }
    host.open (track, row.rack ? nullptr : row.first.get(), row.rack);
}

//==============================================================================
/** Over a row's upper half, before it, beside it; over its lower half, after it, or into a rack that's open. Below them all,
    last and in no rack. */
InsertList::Landing InsertList::landingAt (int y) const
{
    const auto height = rowHeight (ThemeLookAndFeel::theme (*this));
    const auto at = rowAt (y);
    if (at < 0)
        return { {}, count() * height };
    const auto& row = rows[(size_t) at];
    const auto beside = row.rack ? row.rack.parent() : rackOf (*row.first).id();
    if (y < at * height + height / 2)
        return { { row.first.get(), beside }, at * height };
    if (row.rack && ! row.rack.isFolded())
        return { { row.first.get(), row.rack.id() }, (at + 1) * height };
    const auto chain = deviceChain (track);
    return { { chain[chain.indexOf (row.last.get()) + 1], beside }, (at + 1) * height };
}

std::optional<InsertList::Landing> InsertList::landingOf (const juce::var& drag, int y) const
{
    auto* from = DeviceDrag::trackOf (track.edit, drag);
    if (from == nullptr)
        return {};
    Rack rack;
    const auto moving = DeviceDrag::devicesIn (*from, drag, rack);
    const auto landing = landingAt (y);
    return canPlaceDevices (*from, moving, rack, track, landing.place, DeviceDrag::copies()) ? std::optional (landing) : std::nullopt;
}

bool InsertList::dragOver (const juce::var& drag, int y)
{
    const auto landing = landingOf (drag, y);
    const auto line = landing.has_value() ? std::optional (landing->y) : std::nullopt;
    if (std::exchange (lineAt, line) != line)
        repaint();
    return landing.has_value();
}

void InsertList::dragGone()
{
    if (std::exchange (lineAt, std::nullopt).has_value())
        repaint();
}

void InsertList::drop (const juce::var& drag, int y)
{
    dragGone();
    const auto landing = landingOf (drag, y);
    if (! landing.has_value())
        return;
    auto& from = *DeviceDrag::trackOf (track.edit, drag);
    Rack rack;
    const auto moving = DeviceDrag::devicesIn (from, drag, rack);
    track.edit.getUndoManager().beginNewTransaction();
    placeDevices (from, moving, rack, track, landing->place, DeviceDrag::copies());
}
} // namespace wwd
