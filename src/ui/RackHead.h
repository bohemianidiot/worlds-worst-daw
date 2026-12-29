#pragma once

#include "Knob.h"
#include "engine/RackChains.h"
#include "theme/Icons.h"

namespace wwd
{
/** What the Devices panel's drags carry: a device, or a whole rack (docs/systems/racks.md). */
struct DeviceDrag
{
    static juce::var of (te::Plugin&);
    static juce::var of (const Rack&);
    /** The devices it carries, from this track; none for another drag, or an empty chain. `rack` is the rack, if it's a
        whole one. */
    static juce::Array<te::Plugin*> devicesIn (te::Track&, const juce::var& drag, Rack& rack);
    /** The track of the song it's from; nullptr for another drag. */
    static te::Track* trackOf (te::Edit&, const juce::var& drag);
    /** Alt, as it's let go: a copy. */
    static bool copies() { return juce::ModifierKeys::currentModifiers.isAltDown(); }
};

/** The start of a rack in the Devices panel, before its devices: fold, on/off, its name, + Macro, + Chain, and its macros'
    knobs. A chain's (racks.md) has a solo too, and its Level and Pan before its macros.
    Dragging it moves the rack; right-click for the rest. The panel draws the surface it and its devices stand on. */
class RackHead final : public juce::Component,
                       public juce::SettableTooltipClient
{
public:
    RackHead (te::Track&, const Rack&);
    ~RackHead() override;

    std::function<void()> onMenu;   // a right-click

    const Rack& getRack() const { return rack; }
    /** Polled. True if its width may have changed. */
    bool refresh();
    int widthFor (int height) const;
    std::vector<Knob*> getKnobs() const;

    void resized() override;
    void lookAndFeelChanged() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    class Fold;
    te::Track::Ptr track;
    const Rack rack;
    std::unique_ptr<Fold> fold;
    juce::ToggleButton on;
    juce::Label name, count;
    juce::TextButton add { "+ Macro" }, addSide { "+ Chain" };
    IconButton solo { "solo", "S" };
    std::vector<ModSource> macros;
    te::Plugin::Ptr shownStrip;
    std::vector<juce::String> macroNames;
    std::vector<std::unique_ptr<Knob>> knobs;

    int rowsIn (int height) const;
    int cellHeight() const;
};
} // namespace wwd
