#include "RackHead.h"
#include "AppearanceControls.h"
#include "StyleMenu.h"
#include "engine/Presets.h"
#include "engine/Song.h"
#include "theme/Material.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
const juce::String devicePrefix ("device:"), rackPrefix ("rack:");
juce::String ellipsis (const char* text) { return juce::String (text) + juce::String (juce::CharPointer_UTF8 ("\xe2\x80\xa6")); }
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

//==============================================================================
class RackHead::Fold final : public juce::Button
{
public:
    explicit Fold (const Rack& r) : juce::Button ("Fold"), rack (r)
    {
        setTooltip ("Fold the rack to its macros, or open it");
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
    tagElement (*this, "devices/rack");
    setTooltip ("Drag to move the rack; right-click to rename, save or unpack it");
    on.setTooltip ("All of the rack's devices on / off");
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
    ThemeLookAndFeel::setTextStyle (name, TextStyle::label);
    ThemeLookAndFeel::setTextStyle (count, TextStyle::small);
    count.setJustificationType (juce::Justification::centredLeft);
    for (auto* label : { &name, &count })
        label->setInterceptsMouseClicks (false, false);
    for (auto* c : std::initializer_list<juce::Component*> { fold.get(), &on, &name, &add, &count })
    {
        c->setWantsKeyboardFocus (false);
        addAndMakeVisible (c);
    }
    add.setVisible (dynamic_cast<te::AudioTrack*> (track.get()) != nullptr);   // Main has no macros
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
    if (now != macros || names != macroNames)
    {
        macros = now;
        macroNames = names;
        knobs.clear();
        for (const auto& macro : macros)
        {
            macro.controls();   // has it say its value as it does on its card
            addAndMakeVisible (*knobs.emplace_back (std::make_unique<Knob> (*macro.macro, macro.name())));
        }
        changed = true;
    }
    for (auto& knob : knobs)
        knob->refresh();
    on.setToggleState (isRackOn (*track, rack), juce::dontSendNotification);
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
    const auto header = t.size.toggle + t.size.switchWidth + t.space.s + juce::roundToInt (ThemeText::width (t, TextStyle::label, rack.name())) + t.space.m;
    const auto rows = rowsIn (height);
    const auto counted = count.getText().isEmpty() ? 0 : juce::roundToInt (ThemeText::width (t, TextStyle::small, count.getText())) + t.space.m;
    const auto foot = add.isVisible() ? t.size.button * 5 / 4 + t.space.s + counted : counted;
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
    name.setBounds (header);
    area.removeFromTop (t.space.xs);
    auto foot = area.removeFromBottom (t.size.row);
    if (add.isVisible())
        add.setBounds (foot.removeFromLeft (std::min (foot.getWidth(), t.size.button * 5 / 4)).withTrimmedRight (t.space.s));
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
    if (e.mods.isPopupMenu())
        showMenu();
}

void RackHead::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || ! e.mouseWasDraggedSinceMouseDown())
        return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this); container != nullptr && ! container->isDragAndDropActive())
        container->startDragging (DeviceDrag::of (rack), this);
}

void RackHead::showMenu()
{
    const auto step = [t = track, r = rack] (void (*change) (te::Track&, const Rack&))
    {
        return [t, id = r.id(), change]
        {
            if (const auto found = findRack (*t, id))
            {
                t->edit.getUndoManager().beginNewTransaction();
                change (*t, found);
            }
        };
    };
    const juce::Component::SafePointer<RackHead> safe (this);
    juce::PopupMenu menu;
    menu.addItem (ellipsis ("Rename"), [safe] { if (safe != nullptr) safe->rename(); });
    menu.addItem (ellipsis ("Save as preset"), [safe] { if (safe != nullptr) safe->save(); });
    menu.addItem (rack.isFolded() ? "Unfold" : "Fold", [r = rack] { setFolded (r, ! r.isFolded()); });
    menu.addSeparator();
    menu.addItem ("Put in another rack", step ([] (te::Track& t, const Rack& r) { wrapRack (t, r); }));
    menu.addItem ("Unpack (keep the devices)", step (&unpackRack));
    menu.addItem ("Remove with its devices", step (&removeRack));
    styleMenu::show (std::move (menu));
}

void RackHead::rename()
{
    appearance::askForName ("Name the rack", rack.name(), [t = te::makeSafeRef (*track), id = rack.id()] (const juce::String& wanted)
    {
        if (auto* owner = t.get(); owner != nullptr && wanted.isNotEmpty())
            if (const auto found = findRack (*owner, id))
            {
                owner->edit.getUndoManager().beginNewTransaction();
                renameRack (*owner, found, wanted);
            }
    });
}

void RackHead::save()
{
    appearance::askForName ("Name the preset", rack.name(), [t = te::makeSafeRef (*track), id = rack.id(), notice = onNotice] (const juce::String& wanted)
    {
        auto* owner = t.get();
        if (owner == nullptr)
            return;
        if (const auto found = findRack (*owner, id))
        {
            juce::String problem;
            const auto file = savePreset (devicesIn (*owner, found), PresetFolders (owner->edit.engine).mine.getChildFile ("Racks"), wanted, problem);
            if (notice != nullptr)
                notice (problem.isEmpty() ? "Saved " + file.getFileNameWithoutExtension() + " in My presets" : problem);
        }
    });
}
} // namespace wwd
