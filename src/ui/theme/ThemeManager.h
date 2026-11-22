#pragma once

#include "ThemeLookAndFeel.h"

namespace wwd
{
/** Owns the current theme and the app-wide ThemeLookAndFeel. Create it before any window and destroy it after
    the last one. */
class ThemeManager final
{
public:
    /** Registers the bundled fonts, resolves Graphite and makes the LookAndFeel JUCE's default. */
    ThemeManager();
    ~ThemeManager();

    const Theme& getTheme() const { return lookAndFeel.getTheme(); }

    /** The shipped Graphite theme, resolved from the embedded file. */
    static ResolvedTheme graphite();

private:
    ThemeLookAndFeel lookAndFeel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThemeManager)
};
} // namespace wwd
