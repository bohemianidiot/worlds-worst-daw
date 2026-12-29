#include "RackHead.h"
#include "engine/Mixer.h"
#include "theme/Material.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/Elements.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
const juce::String devicePrefix ("device:"), rackPrefix ("rack:");
} // namespace

juce::var DeviceDrag::of (te::Plugin& plugin)   { return devicePrefix + plugin.itemID.toString(); }
juce::var DeviceDrag::of (const Rack& rack)     { return rackPrefix + rack.id(); }

juce::Array<te::Plugin*> DeviceDrag::devicesIn (te::Track& track, const juce::var& drag, Rack& rack)
{
    const auto text = drag.toString();
    if (text.startsWith (rackPrefix))
    {
        rack = findRack (track, text.fromFirstOccurrenceOf (":", false, false));
        return rack ? wwd::devicesIn (track, rack) : juce::Array<te::Plugin*>();
    }
    if (text.startsWith (devicePrefix))
        for (auto* plugin : deviceChain (track))
            if (devicePrefix + plugin->itemID.toString() == text)
                return { plugin };
    return {};
}

te::Track* DeviceDrag::trackOf (te::Edit& edit, const juce::var& drag)
{
    const auto text = drag.toString();
    if (! text.startsWith (rackPrefix) && ! text.startsWith (devicePrefix))
        return nullptr;
    juce::Array<te::Track*> tracks { &mainTrack (edit) };
    tracks.addArray (te::getAudioTracks (edit));
    for (auto* track : tracks)
        if (Rack rack; ! devicesIn (*track, drag, rack).isEmpty())
            return track;
    return nullptr;
}

//==============================================================================
class RackHead::Fold final : public juce::Button
{
public:
    explicit Fold (const Rack& r) : juce::Button ("Fold"), rack (r)
    {
        setTooltip (isChain (r) ? "Fold the chain to its level, or open it" : "Fold the rack to its macros, or open it");
        setWantsKeyboardFocus (false);
        onClick = [this] { setFolded (rack, ! rack.isFolded()); };
    }

private:
    const Rack rack;
    void paintButton (juce::Graphics& g, bool, bool) override
    {
        paintChevron (g, ThemeLookAndFeel::theme (*this), getLocalBounds().toFloat().getCentre(), rack.isFolded() ? Chevron::right : Chevron::down);
    }
};

RackHead::RackHead (te::Track& t, const Rack& r) : track (&t), rack (r), fold (std::make_unique<Fold> (r))
{
    tagElement (*this, isChain (r) ? "devices/chain" : "devices/rack");
    const auto chain = isChain (rack);
    setTooltip (chain ? "One of the rack's chains: each hears what comes into the rack, and they're added up. Drag to put it before or after another"
                      : "Drag to move the rack; right-click to rename, save or unpack it");
    on.setTooltip (chain ? "Lets this chain be heard" : "All of the rack's devices on / off");
    on.onClick = [this]
    {
        track->edit.getUndoManager().beginNewTransaction();
        setRackOn (*track, rack, on.getToggleState());
    };
    add.setTooltip ("A knob here that turns any of the rack's knobs: add it, then right-click those and choose Modulate");
    add.onClick = [this]
    {
        track->edit.getUndoManager().beginNewTransaction();
        if (const auto macro = addMacro (*track, rack))
            setShownSource (*track, macro.id());   // its card says what to do next
    };
    addSide.setTooltip ("Another chain beside what's here: both hear the same sound, and they're added up");
    addSide.onClick = [this]
    {
        track->edit.getUndoManager().beginNewTransaction();
        addChain (*track, rack);
    };
    solo.setTooltip ("Hear only this chain, and others soloed, of the rack's");
    solo.onClick = [this]
    {
        track->edit.getUndoManager().beginNewTransaction();
        if (auto* strip = stripOf (*track, rack))
            setValue (*strip->solo, baseValue (*strip->solo) >= 0.5f ? 0.0f : 1.0f);
    };
    ThemeLookAndFeel::setTextStyle (name, TextStyle::label);
    ThemeLookAndFeel::setTextStyle (count, TextStyle::small);
    count.setJustificationType (juce::Justification::centredLeft);
    for (auto* label : { &name, &count })
        label->setInterceptsMouseClicks (false, false);
    for (auto* c : std::initializer_list<juce::Component*> { fold.get(), &on, &name, &solo, &add, &addSide, &count })
    {
        c->setWantsKeyboardFocus (false);
        addAndMakeVisible (c);
    }
    solo.setVisible (chain);
    addSide.setVisible (! chain);
    refresh();
    lookAndFeelChanged();
}

RackHead::~RackHead() = default;

bool RackHead::refresh()
{
    const auto now = macrosOf (*track, rack);
    std::vector<juce::String> names;
    for (const auto& macro : now)
        names.push_back (macro.name());
    auto changed = false;
    auto* strip = isChain (rack) ? stripOf (*track, rack) : nullptr;
    if (now != macros || names != macroNames || strip != shownStrip.get())
    {
        shownStrip = strip;
        macros = now;
        macroNames = names;
        knobs.clear();
        if (strip != nullptr)
            for (auto* param : { strip->level.get(), strip->pan.get() })
                addAndMakeVisible (*knobs.emplace_back (std::make_unique<Knob> (*param, juce::String())));
        for (const auto& macro : macros)
            addAndMakeVisible (*knobs.emplace_back (std::make_unique<Knob> (*macro.controls().front().param, macro.name())));
        changed = true;
    }
    for (auto& knob : knobs)
        knob->refresh();
    on.setToggleState (isRackOn (*track, rack), juce::dontSendNotification);
    if (strip != nullptr)
        solo.setToggleState (baseValue (*strip->solo) >= 0.5f, juce::dontSendNotification);
    addSide.setEnabled (canAddChain (*track, rack));
    const auto devices = devicesIn (*track, rack).size();
    const auto counted = rack.isFolded() ? juce::String (devices) + (devices == 1 ? " device" : " devices") : juce::String();
    if (name.getText() != rack.name() || count.getText() != counted)
    {
        name.setText (rack.name(), juce::dontSendNotification);
        count.setText (counted, juce::dontSendNotification);
        changed = true;
    }
    if (changed)
        resized();
    return changed;
}

std::vector<Knob*> RackHead::getKnobs() const
{
    std::vector<Knob*> all;
    for (auto& knob : knobs)
        all.push_back (knob.get());
    return all;
}

int RackHead::cellHeight() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return t.size.knob + 2 * (t.size.row - t.space.s);   // a device card's knob
}

int RackHead::rowsIn (int height) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return std::max (1, (height - 2 * t.space.m - 2 * t.size.row - t.space.xs) / cellHeight());
}

int RackHead::widthFor (int height) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto header = t.size.toggle + t.size.switchWidth + t.space.s + juce::roundToInt (ThemeText::width (t, TextStyle::label, rack.name())) + t.space.m
                      + (solo.isVisible() ? t.size.toggle + t.space.s : 0);
    const auto rows = rowsIn (height);
    const auto counted = count.getText().isEmpty() ? 0 : juce::roundToInt (ThemeText::width (t, TextStyle::small, count.getText())) + t.space.m;
    const auto foot = (addSide.isVisible() ? 2 : 1) * (t.size.button * 5 / 4 + t.space.s) + counted;
    return 2 * t.space.m + std::max ({ header, foot, ((int) knobs.size() + rows - 1) / rows * t.size.knobCell });
}

void RackHead::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds().reduced (t.space.m);
    auto header = area.removeFromTop (t.size.row);
    fold->setBounds (header.removeFromLeft (t.size.toggle));
    on.setBounds (header.removeFromLeft (t.size.switchWidth));
    header.removeFromLeft (t.space.s);
    if (solo.isVisible())
        solo.setBounds (header.removeFromRight (t.size.toggle));
    name.setBounds (header);
    area.removeFromTop (t.space.xs);
    auto foot = area.removeFromBottom (t.size.row);
    for (auto* button : { &add, &addSide })
        if (button->isVisible())
        {
            button->setBounds (foot.removeFromLeft (std::min (foot.getWidth(), t.size.button * 5 / 4)));
            foot.removeFromLeft (t.space.s);
        }
    count.setBounds (foot);
    const auto rows = rowsIn (getHeight());
    for (int i = 0; i < (int) knobs.size(); ++i)
        knobs[(size_t) i]->setBounds (area.getX() + i / rows * t.size.knobCell, area.getY() + i % rows * cellHeight(), t.size.knobCell, cellHeight());
}

void RackHead::lookAndFeelChanged()
{
    const auto& r = ThemeLookAndFeel::theme (*this).roles;
    name.setColour (juce::Label::textColourId, r.textPrimary);
    count.setColour (juce::Label::textColourId, r.textMuted);
    resized();
}

void RackHead::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && onMenu != nullptr)
        onMenu();
}

void RackHead::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || ! e.mouseWasDraggedSinceMouseDown())
        return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this); container != nullptr && ! container->isDragAndDropActive())
        container->startDragging (DeviceDrag::of (rack), this);
}
} // namespace wwd
