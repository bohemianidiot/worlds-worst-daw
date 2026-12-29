#include "LookEverything.h"
#include "LookRow.h"

namespace wwd
{
namespace
{
constexpr size_t mostFound = 40;   // a longer list isn't read

std::vector<const look::Thing*> followersOf (const look::Thing* kind)
{
    std::vector<const look::Thing*> out;
    for (const auto& t : look::things())
        if (! t.code && (kind == nullptr ? t.parent == nullptr : t.parent != nullptr && juce::String (t.parent) == kind->key))
            out.push_back (&t);
    return out;
}
} // namespace

LookEverything::LookEverything (ThemeManager& tm) : themes (tm)
{
    pick.setTooltip ("Then click anything in the app. Esc stops");
    pick.onClick = [this] { if (onPick != nullptr) onPick(); };
    addAndMakeVisible (pick);
    build();
}

LookEverything::~LookEverything() = default;

void LookEverything::showPart (const StyleTarget& target)
{
    words = {};
    first = shown = target.thing;
    panel = target.panel;
    // What you've already set for it in this panel alone beats what you'd set for it everywhere, so that's what's shown.
    only = first != nullptr && std::any_of (look::rows().begin(), look::rows().end(), [this] (const look::Row& r)
        { return r.thing == first && themes.getLook().lineFor (r.key, panel, true) != nullptr; });
    build();
}

void LookEverything::find (const juce::String& typed)
{
    if (const auto wanted = typed.trim(); std::exchange (words, wanted) != wanted)
        build();
}

void LookEverything::setPicking (bool on)
{
    pick.setButtonText (on ? "Click any part of the app" : "Pick a part");
    pick.setToggleState (on, juce::dontSendNotification);
    layout (getWidth());
}

void LookEverything::choose (const look::Thing* thing)
{
    // From a button that goes with the page it's on.
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer (this), thing]
    {
        if (safe == nullptr)
            return;
        safe->words = {};
        safe->first = safe->shown = thing;
        safe->panel = {};
        safe->only = false;
        safe->build();
    });
}

void LookEverything::build()
{
    themes.hold (false);   // a slider may go from under a drag
    blocks.clear();
    made.clear();
    if (words.isNotEmpty())
        buildFound();
    else if (shown != nullptr)
        buildPart();
    else
        buildList();
    pick.setVisible (words.isEmpty());
    layout (getWidth());
    if (onChange != nullptr)
        onChange();
}

void LookEverything::buildList()
{
    addNote ("Or right-click a part of the app and choose Style.");
    addHeading ("The whole window");
    for (const auto& r : look::rows())
        if (r.thing == nullptr && r.setting->tier == look::Tier::main)
            addRow (r);
    addHeading ("Parts");
    addParts (followersOf (nullptr));
}

void LookEverything::buildPart()
{
    const auto rebuild = [safe = juce::Component::SafePointer (this)]
    {
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->build(); });
    };
    addHeading ("Change");
    addButton (std::make_unique<juce::TextButton> (juce::String (juce::CharPointer_UTF8 ("\xe2\x80\xb9 All parts"))), [this] { choose (nullptr); });
    for (const auto* t = first; t != nullptr; t = t->parent != nullptr ? look::findThing (t->parent) : nullptr)
        addButton (std::make_unique<juce::TextButton> (juce::String (t->label)), [this, t, rebuild] { shown = t; rebuild(); }).setToggleState (t == shown, juce::dontSendNotification);

    if (const auto* where = look::findThing (panel); where != nullptr && where != shown)
    {
        blocks.emplace_back();
        addButton (std::make_unique<juce::ToggleButton> ("Only in " + juce::String (where->label)), [this, rebuild] { only = ! only; rebuild(); })
            .setToggleState (only, juce::dontSendNotification);
    }

    const auto addTier = [this] (look::Tier tier)
    {
        for (const auto& r : look::rows())
            if (r.thing == shown && r.setting->tier == tier)
                addRow (r, only ? panel : juce::String());
    };
    addTier (look::Tier::main);
    const auto count = std::count_if (look::rows().begin(), look::rows().end(), [this] (const look::Row& r) { return r.thing == shown && r.setting->tier == look::Tier::fine; });
    if (count > 0)
    {
        blocks.emplace_back();
        addButton (std::make_unique<juce::TextButton> (finer ? juce::String ("Hide finer settings") : juce::String (count) + (count == 1 ? " finer setting" : " finer settings")),
                   [this, safe = juce::Component::SafePointer (this)]
        {
            finer = ! finer;
            juce::MessageManager::callAsync ([safe]
            {
                if (safe == nullptr)
                    return;
                const auto tell = std::exchange (safe->onChange, nullptr);   // it opens where it is
                safe->build();
                safe->onChange = tell;
            });
        });
        if (finer)
            addTier (look::Tier::fine);
    }
    if (const auto followers = followersOf (shown); ! followers.empty())
    {
        addHeading ("Follow this, until they have their own");
        addParts (followers);
    }
}

void LookEverything::buildFound()
{
    const auto found = look::find (themes.getLook(), words);
    if (found.matches == 0 && found.things.empty())
        return addNote ("No setting answers to that. Try a plain word: glow, line, round, text.");   // DRAFT
    if (! found.things.empty() && found.things.size() <= mostFound)
    {
        addHeading ("Parts");
        addParts (found.things);
    }
    const auto count = std::min (found.rows.size(), mostFound);
    const auto follow = found.matches - (int) found.rows.size();
    addNote (juce::String (found.matches) + (found.matches == 1 ? " setting matches." : " settings match.")
             + (count < found.rows.size() ? " These are the first " + juce::String (count) + "; another word narrows them." : juce::String())
             + (follow > 0 ? " " + juce::String (follow) + (follow == 1 ? " follows" : " follow") + " others; pick a part to give it its own." : juce::String()));
    const look::Thing* last = nullptr;
    for (size_t i = 0; i < count; ++i)
    {
        const auto& r = *found.rows[i];
        if (i == 0 || r.thing != last)
            addHeading (r.thing == nullptr ? juce::String ("The whole window") : juce::String (r.thing->label));
        last = r.thing;
        addRow (r);
        for (const auto& p : look::panels())   // and where you've set it for one panel alone
            if (*p.key != 0 && themes.getLook().lineFor (r.key, p.key, true) != nullptr)
            {
                addHeading ((r.thing == nullptr ? juce::String() : juce::String (r.thing->label) + ", ") + "only in " + look::findThing (p.key)->label);
                addRow (r, p.key);
                last = nullptr;
            }
    }
}

void LookEverything::addRow (const look::Row& r, const juce::String& inPanel)
{
    auto row = std::make_unique<LookRow> (themes, r, inPanel);
    blocks.push_back ({ {}, {}, row.get(), {}, {} });
    addAndMakeVisible (*row);
    made.push_back (std::move (row));
}

void LookEverything::addParts (const std::vector<const look::Thing*>& parts)
{
    blocks.emplace_back();
    for (const auto* t : parts)
        addButton (std::make_unique<juce::TextButton> (juce::String (t->label)), [this, t] { choose (t); });
}

/** Beside the last ones, or on a line of its own after a row or a note. */
juce::Button& LookEverything::addButton (std::unique_ptr<juce::Button> b, std::function<void()> onClick)
{
    if (blocks.empty() || blocks.back().row != nullptr || blocks.back().heading.isNotEmpty() || blocks.back().note.isNotEmpty())
        blocks.emplace_back();
    b->onClick = std::move (onClick);
    addAndMakeVisible (*b);
    blocks.back().buttons.push_back (b.get());
    made.push_back (std::move (b));
    return *blocks.back().buttons.back();
}

void LookEverything::refresh()
{
    for (auto& b : blocks)
        if (b.row != nullptr)
            b.row->refresh();
    layout (getWidth());
}

void LookEverything::layout (int width)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    int y = 0;
    if (pick.isVisible())
    {
        pick.setBounds (0, 0, std::min (width, ThemeText::fitWidth (t, TextStyle::button, pick.getButtonText())), t.size.row);
        y = t.size.row + t.space.s;
    }
    int column = 0;
    for (const auto& b : blocks)
        if (b.row != nullptr)
            column = std::max (column, std::min (b.row->nameWidth(), width * 9 / 20));
    for (auto& b : blocks)
    {
        const auto top = y;
        if (b.row != nullptr)
        {
            b.row->setNameColumn (column);
            b.row->setBounds (0, y, width, b.row->height());
            y += b.row->height();
        }
        else if (b.heading.isNotEmpty())
            y += t.space.s + t.size.row;
        else if (b.note.isNotEmpty())
            y += (int) std::ceil (ThemeText::wrapped (t, TextStyle::small, b.note, (float) std::max (1, width - t.space.m), t.roles.textMuted).getHeight()) + t.space.s;
        else
        {
            int x = 0;
            for (auto* button : b.buttons)
            {
                const auto tick = dynamic_cast<juce::ToggleButton*> (button) != nullptr;
                const auto w = std::min (width, tick ? width : ThemeText::fitWidth (t, TextStyle::button, button->getButtonText()));
                if (x > 0 && x + w > width)
                {
                    x = 0;
                    y += t.size.row + t.space.xs;
                }
                button->setBounds (x, y, w, t.size.row);
                x += w + t.space.xs;
            }
            y += t.size.row + t.space.s;
        }
        b.area = { 0, top, width, y - top };
    }
    setSize (width, y + t.space.m);
    repaint();
}

void LookEverything::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    g.setColour (t.roles.textMuted);
    for (const auto& b : blocks)
        if (b.heading.isNotEmpty())
            ThemeText::draw (g, t, TextStyle::strong, b.heading, b.area.withTrimmedTop (t.space.s).withTrimmedLeft (t.space.m).toFloat(), juce::Justification::centredLeft);
        else if (b.note.isNotEmpty())
            ThemeText::wrapped (t, TextStyle::small, b.note, (float) (getWidth() - t.space.m), t.roles.textMuted).draw (g, b.area.withTrimmedLeft (t.space.m).toFloat());
}
} // namespace wwd
