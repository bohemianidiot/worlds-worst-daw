#pragma once

#include "Elements.h"

namespace wwd
{
/** The app's icons by name (theme-engine.md "Icons"): record, mute, solo, input, automation, takes, bus, loop, star, play,
    stop, punch, overdub, capture, metronome; waves, filter types and an EQ's bands (`pictureOf`, DeviceControls.h). A theme
    can draw any of them its own way (`icons.<name>`, SVG path data in a 16-unit box; "fill:" before it fills it instead
    of stroking it). DRAFT shapes. */
const juce::StringArray& iconNames();
Icon iconNamed (const Theme&, const juce::String& name);

/** An icon drawn into `area`'s middle in the current colour, its lines as heavy as the theme's `icon` part says. */
void paintIcon (juce::Graphics&, const Theme&, const Icon&, juce::Rectangle<float> area);

/** The same for a menu's item. */
std::unique_ptr<juce::Drawable> iconImage (const Theme&, const Icon&, juce::Colour);

/** A small square button with a named icon, or its letter where the theme's `icon` part asks for letters. */
class IconButton : public juce::TextButton,
                   public DrawsElements
{
public:
    IconButton (const char* iconName, const juce::String& letter);
    void setIcon (const char* iconName);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    const char* elementAt (juce::Point<int>) const override { return "window/icon"; }

private:
    juce::String icon;
};
} // namespace wwd
