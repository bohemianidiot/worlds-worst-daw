#pragma once

#include "Knob.h"
#include "engine/Racks.h"

namespace wwd
{
/** What the Devices panel's drags carry: a device, or a whole rack (docs/systems/racks.md). */
struct DeviceDrag
{
    static juce::var of (te::Plugin&);
    static juce::var of (const Rack&);
    /** The devices it carries, from this track; none for another drag. `rack` is the rack, if it's a whole one. */
    static juce::Array<te::Plugin*> devicesIn (te::Track&, const juce::var& drag, Rack& rack);
};

/** The start of a rack in the Devices panel, before its devices: fold, on/off, its name, + Macro, and its macros' knobs.
    Dragging it moves the rack; right-click for the rest. The panel draws the surface it and its devices stand on. */
class RackHead final : public juce::Component,
                       public juce::SettableTooltipClient
{
public:
    RackHead (te::Track&, const Rack&);
    ~RackHead() override;

    std::function<void (const juce::String&)> onNotice;

    const Rack& getRack() const { return rack; }
    /** Polled. True if its width may have changed. */
    bool refresh();
    int widthFor (int height) const;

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
    juce::TextButton add { "+ Macro" };
    std::vector<ModSource> macros;
    std::vector<juce::String> macroNames;
    std::vector<std::unique_ptr<Knob>> knobs;

    int rowsIn (int height) const;
    int cellHeight() const;
    void showMenu();
    void rename();
    void save();
};
} // namespace wwd
