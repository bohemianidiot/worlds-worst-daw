#include "GuideView.h"
#include "Panel.h"
#include "engine/AudioEngine.h"
#include "theme/Look.h"
#include "theme/Material.h"
#include "theme/ThemeText.h"
#include <BinaryData.h>

namespace wwd
{
namespace
{
constexpr const char* element = "browser/guide";
constexpr const char* stateName = "guide.open";   // the open sections' titles, a line each

/** A section's title: a button, lit while its section is open. */
class Heading final : public juce::TextButton
{
public:
    explicit Heading (const juce::String& title) : juce::TextButton (title) { setClickingTogglesState (true); }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        getLookAndFeel().drawButtonBackground (g, *this, findColour (buttonColourId), over, down);
        const auto ink = ThemeLookAndFeel::buttonInk (*this);
        paintChevron (g, t, { (float) t.space.m + (float) t.space.xs, (float) getHeight() / 2.0f },
                      getToggleState() ? Chevron::down : Chevron::right, ink);
        g.setColour (ink);
        ThemeText::draw (g, t, TextStyle::button, getButtonText(),
                         getLocalBounds().withTrimmedLeft (2 * t.space.m + t.space.xs).toFloat(), juce::Justification::centredLeft);
    }
};
} // namespace

class GuideView::Column final : public juce::Component
{
public:
    Column (const Actions& a, AppPropertyStorage& s)
        : actions (a), storage (s),
          sections (parseGuide (juce::String::fromUTF8 (BinaryData::guide_md, BinaryData::guide_mdSize) + "\n" + look::reference()))
    {
        const auto stored = storage.getPortalState (stateName);
        const auto open = juce::StringArray::fromLines (stored);
        for (size_t i = 0; i < sections.size(); ++i)
        {
            auto* heading = headings.add (new Heading (sections[i].title));
            // The first time, the first section is open.
            heading->setToggleState (stored.isEmpty() ? i == 0 : open.contains (sections[i].title), juce::dontSendNotification);
            heading->onClick = [this]
            {
                save();
                setSize (getWidth(), layOut (getWidth()));
                repaint();
            };
            addAndMakeVisible (heading);
        }
    }

    /** Places everything for `width`; returns the height it takes. */
    int layOut (int width)
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto pad = containerInset (t, t.material (MaterialRole::card, element));
        texts.clear();
        cards.clear();
        int y = t.space.s;
        juce::String group;
        for (size_t i = 0; i < sections.size(); ++i)
        {
            const auto& section = sections[i];
            if (section.group != group)
            {
                group = section.group;
                y += t.space.s;
                add (t, TextStyle::title, group, t.space.s, y, width - 2 * t.space.s, t.roles.textPrimary);
                y += t.space.s;
            }
            auto* heading = headings[(int) i];
            heading->setBounds (t.space.s, y, std::max (0, width - 2 * t.space.s), t.size.row);
            y += t.size.row + t.space.xs;
            if (! heading->getToggleState())
                continue;
            const auto top = y;
            y += pad;
            for (const auto& line : section.lines)
            {
                const auto text = expand (line);
                // A bullet's or a step's mark stands to the left of its text, which wraps under itself.
                const auto bullet = text.startsWith ("- ");
                const auto step = text.upToFirstOccurrenceOf (" ", false, false);
                const auto marked = bullet || (step.endsWithChar ('.') && step.dropLastCharacters (1).containsOnly ("0123456789")
                                               && step.length() > 1);
                const auto indent = marked ? 2 * t.space.m : 0;
                const auto x = t.space.s + pad;
                const auto w = width - 2 * x;
                if (marked)
                {
                    auto markY = y;
                    add (t, TextStyle::body, bullet ? juce::String::charToString (0x2022) : step, x, markY, indent, t.roles.textMuted);
                }
                add (t, TextStyle::body, marked ? text.fromFirstOccurrenceOf (" ", false, false) : text,
                     x + indent, y, w - indent, t.roles.textPrimary);
                y += t.space.s;
            }
            y += pad - t.space.s;
            cards.push_back ({ t.space.s, top, width - 2 * t.space.s, y - top });
            y += t.space.s;
        }
        return y + t.space.s;
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        for (const auto& card : cards)
            paintMaterial (g, card.toFloat(), t.material (MaterialRole::card, element), { t, this });
        for (const auto& [layout, area] : texts)
            layout.draw (g, area);
    }

private:
    const Actions& actions;
    AppPropertyStorage& storage;
    std::vector<GuideSection> sections;
    juce::OwnedArray<Heading> headings;
    std::vector<std::pair<juce::TextLayout, juce::Rectangle<float>>> texts;
    std::vector<juce::Rectangle<int>> cards;

    void add (const Theme& t, TextStyle style, const juce::String& text, int x, int& y, int width, juce::Colour colour)
    {
        auto layout = ThemeText::wrapped (t, style, text, (float) std::max (1, width), colour);
        const auto height = juce::roundToInt (std::ceil (layout.getHeight()));
        texts.emplace_back (std::move (layout), juce::Rectangle<int> (x, y, width, height).toFloat());
        y += height;
    }

    juce::String expand (const juce::String& line) const
    {
        return expandGuideText (line, [this] (const juce::String& id) -> std::optional<GuideAction>
        {
            const auto* info = findAction (id);
            if (info == nullptr)
                return std::nullopt;
            return GuideAction { info->name, actions.shortcutOf != nullptr ? actions.shortcutOf (id) : juce::String() };
        },
       #if JUCE_MAC
            true);
       #else
            false);
       #endif
    }

    void save()
    {
        juce::StringArray open;
        for (size_t i = 0; i < sections.size(); ++i)
            if (headings[(int) i]->getToggleState())
                open.add (sections[i].title);
        // "-": everything closed, which is not the same as never chosen.
        storage.setPortalState (stateName, open.isEmpty() ? juce::String ("-") : open.joinIntoString ("\n"));
    }
};

GuideView::GuideView (const Actions& actions, AppPropertyStorage& storage)
    : column (std::make_unique<Column> (actions, storage))
{
    tagElement (*this, element);
    viewport.setViewedComponent (column.get(), false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
}

GuideView::~GuideView() = default;

void GuideView::resized()
{
    viewport.setBounds (getLocalBounds());
    const auto width = std::max (0, getWidth() - viewport.getScrollBarThickness());
    column->setSize (width, column->layOut (width));
    column->repaint();
}
} // namespace wwd
