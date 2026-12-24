#pragma once

#include "PortalRows.h"
#include "engine/AudioEngine.h"

namespace wwd
{
/** Rows for the same value of several things at once: clips, tracks (properties-portal.md "Other windows"). A row shows
    the first one's value, or "mixed" when they differ; typing or choosing sets them all; a drag moves each by as much from
    where it was. Each change is one undo step. `Thing` keeps itself alive (te::Clip::Ptr), as one can go mid-drag. */
template <typename Thing>
struct SeveralRows
{
    te::Edit& edit;
    std::function<std::vector<Thing>()> things;
    std::function<void()> changed = [] {};   // after each change

    using Get = std::function<double (const Thing&)>;
    using Set = std::function<void (const Thing&, double)>;

    PortalRow number (const juce::String& id, const juce::String& label, const juce::String& tip, juce::Range<double> travel, double step, double neutral, Get get, Set set) const
    {
        auto row = rowOf (PortalRow::Kind::number, id, label, tip);
        row.min = travel.getStart();
        row.max = travel.getEnd();
        row.step = step;
        row.neutral = neutral;
        row.get = first (get, neutral);
        row.set = setAll (set);
        return together (std::move (row), get, set, [travel] (double v) { return travel.clipValue (v); });
    }

    PortalRow toggle (const juce::String& id, const juce::String& label, const juce::String& tip, std::function<bool (const Thing&)> get, std::function<void (const Thing&, bool)> set) const
    {
        auto row = rowOf (PortalRow::Kind::toggle, id, label, tip);
        row.get = shared ([get] (const Thing& t) { return get (t) ? 1.0 : 0.0; }, 0.0);
        row.set = setAll ([set] (const Thing& t, double v) { set (t, v > 0.5); });
        row.dragStarted = undoStep();
        return row;
    }

    PortalRow choice (const juce::String& id, const juce::String& label, const juce::String& tip, juce::StringArray options, std::function<int (const Thing&)> get, std::function<void (const Thing&, int)> set) const
    {
        auto row = rowOf (PortalRow::Kind::choice, id, label, tip);
        row.options = [options] { return options; };
        row.get = shared ([get] (const Thing& t) { return (double) get (t); }, -1.0);
        row.set = setAll ([set] (const Thing& t, double v) { set (t, juce::roundToInt (v)); });
        row.unset = "mixed";
        row.dragStarted = undoStep();
        return row;
    }

    PortalRow name (const juce::String& id, const juce::String& tip, std::function<juce::String (const Thing&)> get, std::function<void (const Thing&, const juce::String&)> set) const
    {
        return fieldRow (id, "Name", tip, [things = things, get]
        {
            const auto all = things();
            for (const auto& t : all)
                if (get (t) != get (all.front()))
                    return juce::String ("mixed");
            return all.empty() ? juce::String() : get (all.front());
        },
        [things = things, set, begin = undoStep(), changed = changed] (const juce::String& typed)
        {
            if (typed.trim().isEmpty())
                return;
            begin();
            for (const auto& t : things())
                set (t, typed.trim());
            changed();
        });
    }

    /** A number row's drag: each thing from where it was, `kept` holding it to what's possible. */
    PortalRow together (PortalRow row, Get get, Set set, std::function<double (double)> kept) const
    {
        const auto from = std::make_shared<std::vector<std::pair<Thing, double>>>();
        row.mixed = [things = things, get]
        {
            const auto all = things();
            return std::any_of (all.begin(), all.end(), [&] (const Thing& t) { return std::abs (get (t) - get (all.front())) > 1.0e-3; });
        };
        row.dragStarted = [things = things, get, from, begin = undoStep()]
        {
            begin();
            from->clear();
            for (const auto& t : things())
                from->push_back ({ t, get (t) });
        };
        row.shift = [from, set, kept, changed = changed] (double by)
        {
            for (const auto& [t, was] : *from)
                set (t, kept (was + by));
            changed();
        };
        row.dragEnded = [from] { from->clear(); };
        return row;
    }

    /** What the first has, or `none` with nothing there. */
    std::function<double()> first (Get get, double none) const
    {
        return [things = things, get, none] { const auto all = things(); return all.empty() ? none : get (all.front()); };
    }
    /** What they all have; -1 when they differ. */
    std::function<double()> shared (Get get, double none) const
    {
        return [things = things, get, none]
        {
            const auto all = things();
            for (const auto& t : all)
                if (! juce::exactlyEqual (get (t), get (all.front())))
                    return -1.0;
            return all.empty() ? none : get (all.front());
        };
    }
    std::function<void (double)> setAll (Set set) const
    {
        return [things = things, set, changed = changed] (double v)
        {
            for (const auto& t : things())
                set (t, v);
            changed();
        };
    }
    std::function<void()> undoStep() const { return [&e = edit] { e.getUndoManager().beginNewTransaction(); }; }
};
} // namespace wwd
