#pragma once

#include "engine/SongPiece.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** What the mixer's inserts ask of the Devices panel. A rack is given with no plugin. */
struct InsertHost
{
    std::function<void (te::Track&, te::Plugin*, const Rack&)> open, menu;
    std::function<void (te::Track&, juce::Component& from)> add;   // the + Device menu
};

/** A strip's inserts (docs/systems/mixer.md "Inserts"): a slim row for each device of the track, racks as rows with their
    devices set in under them. Click opens one, its light switches it, dragging moves it (Alt copies), to other strips and
    the Devices panel too. The strip takes the drops, and asks here where one would land. */
class InsertList final : public juce::Component,
                         public juce::TooltipClient
{
public:
    InsertList (te::Track&, const InsertHost&);

    /** Reads the track's devices again. True if there are more or fewer rows. */
    bool songChanged();
    int count() const { return (int) rows.size(); }
    static int rowHeight (const Theme&);

    /** Whether what's dragged could land on this track at all, and where at this height. A line shows it until dragGone(). */
    bool dragOver (const juce::var& drag, int y);
    void dragGone();
    void drop (const juce::var& drag, int y);

    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    juce::String getTooltip() override;

private:
    struct Row
    {
        te::Plugin::Ptr first, last;   // the device; a rack's or a beat track's rows', from first to last
        Rack rack;                     // a rack's own row
        juce::String name;
        int depth = 0;
        bool on = true, missing = false, sounds = false;
        bool operator== (const Row&) const = default;
    };
    struct Landing { DevicePlace place; int y = 0; };

    te::Track& track;
    const InsertHost& host;
    std::vector<Row> rows;
    bool frozen = false;
    std::optional<int> lineAt;

    int rowAt (int y) const;
    juce::Rectangle<int> boundsOf (int row) const;
    juce::Rectangle<int> lightOf (int row) const;
    Landing landingAt (int y) const;
    std::optional<Landing> landingOf (const juce::var& drag, int y) const;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InsertList)
};
} // namespace wwd
