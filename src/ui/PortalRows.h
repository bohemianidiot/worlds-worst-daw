#pragma once

#include "engine/Settings.h"
#include "engine/TimeValue.h"
#include "Portal.h"

namespace wwd
{
/** Rows for a Properties panel, from the values they show (properties-portal.md "Rows"). Any window's portal uses these. */

PortalRow rowOf (PortalRow::Kind, const juce::String& id, const juce::String& label, const juce::String& tip);
PortalRow toggleRow (const juce::String& id, const juce::String& label, const juce::String& tip, std::function<bool()> get, std::function<void (bool)> set);
PortalRow choiceRow (const juce::String& id, const juce::String& label, const juce::String& tip, juce::StringArray options,
                     std::function<int()> get, std::function<void (int)> set);
/** A chooser drawn as a row of icon buttons (2 to 6 choices a drawing can tell apart); `names` are their tooltips. */
PortalRow iconRow (const juce::String& id, const juce::String& label, const juce::String& tip, juce::StringArray names, std::function<Icon (int)> icon,
                   std::function<int()> get, std::function<void (int)> set);
/** An icon row with what each icon does, for its tooltip. */
PortalRow withTips (PortalRow, juce::StringArray tips);
/** A slider row without its track: for a value whose number is the point. */
PortalRow asNumber (PortalRow);
/** An app setting's row (settings.md): its name, help, choices and limits are its declaration's. */
PortalRow settingRow (AppPropertyStorage*, const SettingInfo&, const juce::String& id);
PortalRow percentRow (const juce::String& id, const juce::String& label, const juce::String& tip, double highest, double neutral,
                      std::function<double()> get, std::function<void (double)> set);
/** A MIDI note by name, a number: drags by semitones; "F#3" or 54 can be typed. */
PortalRow pitchRow (const juce::String& id, const juce::String& label, const juce::String& tip, int neutral,
                    std::function<int()> get, std::function<void (int)> set);
PortalRow fieldRow (const juce::String& id, const juce::String& label, const juce::String& tip, std::function<juce::String()> get, std::function<void (const juce::String&)> set);

/** One unit a length can be in, and its slider's travel in that unit. */
struct TimeTravel { TimeUnit unit; double min, max; };
/** A length in any of `travels`' units, switched by the button after it. Note values and grid steps slide by halving and
    doubling, milliseconds and percentages evenly; any length can be typed, in any of the units. Zero (when the travel
    holds it) reads `zero`; a travel that starts below zero takes negative lengths. `format` words the others (empty: the
    number, as the unit reads beside it). */
PortalRow timeRow (const juce::String& id, const juce::String& label, const juce::String& tip, std::function<TimeValue()> get, std::function<void (TimeValue)> set,
                   std::vector<TimeTravel> travels, std::function<TimeScale()> scale, const juce::String& zero = {},
                   std::function<juce::String (TimeValue)> format = {});
/** A length as its slider's position, and back (0 is 0; note values and grid steps a whole number per halving). */
double timeToSlider (TimeValue);
TimeValue timeFromSlider (double position, TimeUnit);
/** "±20 ms". */
juce::String eitherWay (TimeValue);

/** The scales as a chooser lists them: the usual ones, then the modes under *Modal*; `order` holds each item's index in scales(). */
struct ScaleList { juce::StringArray names; std::vector<int> order; int itemOf (int scale) const; };
ScaleList scaleList();

/** Shares a line with the row before it (`previousId`), half a width each, while both show. */
PortalRow beside (PortalRow row, const juce::String& previousId);

/** Shown while `shown` holds; indented under the row above when it's that row's option. */
PortalRow when (PortalRow row, std::function<bool()> shown, int indent = 1);
} // namespace wwd
