#include "RoutingWindow.h"
#include "theme/ThemeText.h"
#include "engine/Devices.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The grid itself. It polls the song at 10 Hz, so it follows changes made in the strips. */
class RoutingWindow::Matrix final : public juce::Component,
                                    private juce::Timer
{
public:
    explicit Matrix (te::Edit& e) : edit (e) { startTimerHz (10); }

    /** The size that shows every row and column. */
    juce::Point<int> sizeNeeded() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto tracks = te::getAudioTracks (edit);
        int columns = 1;
        for (auto* track : tracks)
            columns += isBus (*track) ? 1 : 0;
        return { t.size.caption + columns * t.size.button + 2 * t.space.l,
                 (tracks.size() + 1) * t.size.row + 2 * t.space.l };
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        paintPanel (g, *this, t, getLocalBounds().toFloat());
        const auto rows = te::getAudioTracks (edit);
        const auto columns = destinations();

        for (int c = 0; c < columns.size(); ++c)
        {
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::small, columns[c] != nullptr ? columns[c]->getName() : juce::String ("Main"),
                             cell (0, c).toFloat(), juce::Justification::centred);
        }

        for (int r = 0; r < rows.size(); ++r)
        {
            auto& row = *rows[r];
            const auto choices = busesFor (row);   // once per row: it walks the routing graph
            const auto rowArea = cell (r + 1, 0).withX (t.space.l).withWidth (t.size.caption);
            g.setColour (t.trackColour (colourIndex (row)));
            g.fillRect (rowArea.withWidth (t.size.typeStripe));
            g.setColour (t.roles.textPrimary);
            ThemeText::draw (g, t, TextStyle::small, row.getName(), rowArea.withTrimmedLeft (t.space.s).toFloat(), juce::Justification::centredLeft);

            for (int c = 0; c < columns.size(); ++c)
            {
                const auto area = cell (r + 1, c).toFloat();
                g.setColour (t.roles.divider);
                g.drawRect (area, (float) t.line);

                auto* bus = columns[c];
                const auto allowed = bus == nullptr || choices.contains (bus);
                const auto dot = juce::Rectangle<float> ((float) t.space.l, (float) t.space.l).withCentre (area.getCentre());
                const auto colour = bus != nullptr ? t.trackColour (colourIndex (*bus)) : t.roles.accent;

                if (outputOf (row) == bus)
                {
                    g.setColour (colour);
                    g.fillEllipse (dot);
                }
                else if (hasSend (row, bus))
                {
                    g.setColour (colour);
                    g.drawEllipse (dot, (float) t.size.knobArc / 2.0f);
                }
                else if (! allowed)
                {
                    g.setColour (t.roles.textDisabled);
                    g.fillRect (juce::Rectangle<float> (dot.getWidth(), (float) t.line).withCentre (area.getCentre()));
                }

                if (keys (row, bus))
                {
                    g.setColour (t.roles.textMuted);
                    ThemeText::draw (g, t, TextStyle::small, "SC", area.reduced ((float) t.space.xxs).toFloat(), juce::Justification::bottomRight);
                }
            }
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        const auto rows = te::getAudioTracks (edit);
        const auto columns = destinations();
        for (int r = 0; r < rows.size(); ++r)
            for (int c = 0; c < columns.size(); ++c)
                if (cell (r + 1, c).contains (e.getPosition()))
                    click (*rows[r], columns[c], e.mods.isPopupMenu());
        repaint();
    }

private:
    te::Edit& edit;

    void timerCallback() override { repaint(); }

    /** Main (nullptr), then every bus. */
    juce::Array<te::AudioTrack*> destinations() const
    {
        juce::Array<te::AudioTrack*> columns { nullptr };
        for (auto* track : te::getAudioTracks (edit))
            if (isBus (*track))
                columns.add (track);
        return columns;
    }

    /** Row 0 is the column captions. */
    juce::Rectangle<int> cell (int row, int column) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return { t.space.l + t.size.caption + column * t.size.button, t.space.l + row * t.size.row, t.size.button, t.size.row };
    }

    static bool hasSend (te::Track& row, te::AudioTrack* bus)
    {
        for (auto* send : sendsOf (row))
            if (busOf (*send) == bus)
                return true;
        return false;
    }

    /** True if `row` keys a device on the column's track (Main: the master track). */
    bool keys (te::Track& row, te::AudioTrack* bus) const
    {
        auto& keyed = bus != nullptr ? static_cast<te::Track&> (*bus) : mainTrack (edit);
        for (auto* plugin : keyed.pluginList)
            if (sidechainOf (*plugin) == &row)
                return true;
        return false;
    }

    void click (te::AudioTrack& row, te::AudioTrack* bus, bool toggleSend)
    {
        if (bus != nullptr && ! busesFor (row).contains (bus))
            return;

        if (! toggleSend)
        {
            if (outputOf (row) != bus)
                setOutput (row, bus);
            return;
        }

        if (bus == nullptr)
            return;   // Main takes outputs only
        for (auto* send : sendsOf (row))
            if (busOf (*send) == bus)
                return removeDevice (*send);
        addSend (row, *bus);
    }
};

//==============================================================================
RoutingWindow::RoutingWindow (te::Edit& edit) : ThemedWindow ("Routing", closeButton)
{
    matrix = std::make_unique<Matrix> (edit);
    setContentNonOwned (matrix.get(), false);
    setResizable (true, false);
    const auto size = matrix->sizeNeeded();
    centreWithSize (size.x, size.y);
    fitToScreen();
}

RoutingWindow::~RoutingWindow()
{
    clearContentComponent();
}

juce::Point<int> RoutingWindow::minimumContentSize() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return { t.size.caption + 2 * t.size.button, 4 * t.size.row };
}
} // namespace wwd
