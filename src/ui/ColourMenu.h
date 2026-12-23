#pragma once

#include "engine/Clips.h"
#include "engine/Mixer.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The theme's track colours as a menu, the one in use ticked (-1: none): a track's and a clip's colour are chosen here. */
inline juce::PopupMenu colourMenu (const Theme& t, int current, std::function<void (int)> choose)
{
    juce::PopupMenu menu;
    for (int i = 0; i < (int) t.trackPalette.size(); ++i)
    {
        juce::PopupMenu::Item item ("Colour " + juce::String (i + 1));
        item.setColour (t.trackPalette[(size_t) i]).setTicked (current >= 0 && t.wrapTrackColour (current) == i).setAction ([choose, i] { choose (i); });
        menu.addItem (std::move (item));
    }
    return menu;
}

/** Whether a clip (or its notes) is drawn in a track colour: its own if one was picked, else its track's if that was, else
    its track's where the theme colours clips that way. Otherwise it has the theme's clip colour. */
inline bool usesTrackColour (const Parts::Clip& part, te::Track* track) { return part.trackColour || (track != nullptr && hasPickedColour (*track)); }
inline bool usesTrackColour (const Parts::Clip& part, const te::Clip& clip) { return ownColour (clip) >= 0 || usesTrackColour (part, clip.getTrack()); }

inline juce::Colour clipColour (const Theme& t, const Parts::Clip& part, te::Clip& clip)
{
    return usesTrackColour (part, clip) ? t.trackColour (colourIndex (clip))
         : dynamic_cast<te::MidiClip*> (&clip) != nullptr ? t.roles.clipMidiFill : t.roles.clipFill;
}
} // namespace wwd
