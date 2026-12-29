#include "LookPage.h"
#include "AskForName.h"
#include "LookCode.h"
#include "LookEverything.h"

namespace wwd
{
using lookParts::Segments, lookParts::ellipsis;

namespace
{
constexpr const char* lastTab = "look.tab";
constexpr const char* openRows = "look.open";
constexpr const char* codePlace = "look.code";   // "open right 0.4"
const juce::StringArray tabNames { "themes", "adjust", "everything" };   // as kept in the settings

/** What each theme that comes with the app is like (DRAFT words). */
juce::String noteFor (const juce::String& theme)
{
    static const std::map<juce::String, const char*> notes {
        { "Graphite", "Calm and docked. The lightest to draw." },
        { "Calm", "Larger letters, soft colours, easy to read." },
        { "Console 70", "Warm grey hardware with orange keys." },
        { "Lava", "Glass over slow coloured light." },
        { "Orbit", "Black and square, with thin bright lines." },
        { "Porcelain", "Soft and light, one material, coloured tracks." },
        { "Signal", "Black and round, with one loud lime." },
        { "Terminal", "Beige plastic and a green screen." } };
    const auto found = notes.find (theme);
    return found != notes.end() ? found->second : "Yours.";
}

juce::Colour fillOf (const Material& m)
{
    return m.fill.kind == Fill::Kind::glass ? m.glass.tint.approx() : m.fill.main().withMultipliedAlpha (m.opacity);
}

/** The app in miniature, in a theme's own colours and corners: its background and lights, the bar on top, then three
    tracks and their clips. */
void paintPicture (juce::Graphics& g, juce::Rectangle<float> r, float radius, const Theme& p)
{
    juce::Graphics::ScopedSaveState state (g);
    clipToShape (g, r, radius);
    const auto& b = p.background;
    g.setColour (b.base.withAlpha (1.0f));
    if (b.kind == Background::Kind::gradient && b.stops.size() >= 2)
        g.setGradientFill (juce::ColourGradient (b.stops.front().colour, r.getTopLeft(), b.stops.back().colour, r.getBottomRight(), false));
    g.fillRect (r);
    if (b.kind == Background::Kind::freeform)
        for (const auto& l : b.lights)
        {
            const juce::Point<float> c { r.getX() + l.x * r.getWidth(), r.getY() + l.y * r.getHeight() };
            g.setGradientFill (juce::ColourGradient (l.colour.withMultipliedAlpha (l.a), c, l.colour.withAlpha (0.0f), c.translated (l.r * r.getWidth(), 0), true));
            g.fillRect (r);
        }

    const auto scale = r.getWidth() / 640.0f;   // of a small window
    const auto box = [&] (juce::Rectangle<float> area, juce::Colour fill, float corner, bool outlined)
    {
        corner = std::min (corner, area.getHeight() / 2);
        g.setColour (fill);
        g.fillRoundedRectangle (area, corner);
        if (outlined)
        {
            g.setColour (p.roles.edge);
            g.drawRoundedRectangle (area.reduced ((float) p.line / 2), corner, (float) p.line);
        }
    };
    const auto& panel = p.material (MaterialRole::panel);
    const auto corner = panel.radius * scale * 1.5f;
    const auto gap = std::max (1.0f, (float) p.gap * scale * 1.5f);
    auto area = r.reduced (p.gap > 0 ? gap : 0.0f);
    auto bar = area.removeFromTop (r.getHeight() * 0.15f);
    area.removeFromTop (gap);
    box (bar, fillOf (panel), corner, panel.stroke.has_value());
    box (area, fillOf (panel), corner, panel.stroke.has_value());

    bar = bar.reduced (r.getWidth() * 0.04f, bar.getHeight() * 0.28f);
    box (bar.removeFromLeft (r.getWidth() * 0.11f), p.roles.accent, p.material (MaterialRole::active).radius * scale * 1.5f, false);

    area = area.reduced (r.getWidth() * 0.04f, r.getHeight() * 0.07f);
    const auto lane = area.getHeight() / 3;
    for (int i = 0; i < 3; ++i)
    {
        auto row = area.removeFromTop (lane).reduced (0, lane * 0.12f);
        const auto& card = p.material (MaterialRole::card);
        box (row.removeFromLeft (r.getWidth() * 0.24f), fillOf (card), card.radius * scale * 1.5f, card.stroke.has_value());
        if (! p.trackPalette.empty())
            box (row.withTrimmedLeft (r.getWidth() * (0.04f + 0.1f * (float) i)).withWidth (r.getWidth() * (i == 1 ? 0.32f : 0.38f)),
                 p.trackPalette[(size_t) i % p.trackPalette.size()], p.parts.clip.radius * scale * 1.5f, false);
    }
}
} // namespace

//==============================================================================
/** A theme's picture, its name and a line on it. */
class LookPage::ThemeCard final : public juce::Button
{
public:
    ThemeCard (LookPage& p, const juce::String& theme) : Button (theme), page (p), note (noteFor (theme)) { setTooltip (note); }

    int heightFor (int width) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return pictureHeight (width) + 2 * t.space.s + t.size.row + (int) std::ceil (words (width).getHeight());
    }

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().toFloat();
        const auto radius = (float) t.radius.l;
        if (getToggleState() || over || hasKeyboardFocus (false))
        {
            g.setColour (getToggleState() ? t.roles.accent : hasKeyboardFocus (false) ? t.roles.focus : t.roles.edge);
            g.drawRoundedRectangle (area.reduced ((float) t.line), radius, (float) t.line * (getToggleState() ? 2.0f : 1.0f));
        }
        auto in = area.reduced ((float) t.space.s);
        const auto picture = in.removeFromTop ((float) pictureHeight (getWidth()));
        const auto inner = nest (radius, (float) t.space.s);
        if (const auto* theme = page.pictureOf (getName()))
            paintPicture (g, picture, inner, *theme);
        g.setColour (t.roles.edge);
        g.drawRoundedRectangle (picture, inner, (float) t.line);

        const auto name = in.removeFromTop ((float) t.size.row);
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::strong, getName(), name, juce::Justification::centredLeft);
        if (page.themes.hasChanges (getName()))
        {
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::small, "changed", name.withTrimmedLeft (ThemeText::width (t, TextStyle::strong, getName()) + (float) t.space.s),
                             juce::Justification::centredLeft);
        }
        words (getWidth()).draw (g, in);
    }

private:
    LookPage& page;
    const juce::String note;

    int pictureHeight (int width) const { return (width - 2 * ThemeLookAndFeel::theme (*this).space.s) * 3 / 5; }
    juce::TextLayout words (int width) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return ThemeText::wrapped (t, TextStyle::small, note, (float) std::max (1, width - 2 * t.space.s), t.roles.textMuted);
    }
};

class LookPage::Gallery final : public juce::Component
{
public:
    explicit Gallery (LookPage& p) : page (p), mode (p.themes, look::rows().front())
    {
        jassert (look::rows().front().key == "mode");
        startNew.onClick = [this]
        {
            askForName ("Name your theme", "My theme", [safe = juce::Component::SafePointer (&page)] (const juce::String& name)
            {
                if (safe != nullptr)
                    safe->say (safe->themes.newTheme (name));
            });
        };
        openFolder.setTooltip ("Theme files put there show up here");
        openFolder.onClick = [this]
        {
            page.themes.getThemesFolder().createDirectory();
            page.themes.getThemesFolder().startAsProcess();
        };
        remove.onClick = [this]
        {
            const auto name = page.themes.getSelectedTheme();
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Delete theme",
                                                "Delete your theme \"" + name + "\"? Its file goes to the bin.", "Delete", "Cancel", nullptr,
                                                juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer (&page), name] (int result)
            {
                if (safe != nullptr && result == 1 && safe->themes.getSelectedTheme() == name)
                    safe->themes.deleteSelected();
            }));
        };
        addAndMakeVisible (mode);
        for (auto* b : { &startNew, &openFolder, &remove })
            addChildComponent (b);
        startNew.setVisible (true);
        openFolder.setVisible (true);
    }

    void refresh()
    {
        mode.refresh();
        const auto& names = page.themes.themeNames();
        if (names != shown)
        {
            shown = names;
            cards.clear();
            for (const auto& n : names)
            {
                auto* c = cards.add (new ThemeCard (page, n));
                c->onClick = [this, n]
                {
                    if (n != page.themes.getSelectedTheme())
                        page.themes.selectTheme (n);
                };
                addAndMakeVisible (c);
            }
        }
        for (auto* c : cards)
        {
            c->setToggleState (c->getName() == page.themes.getSelectedTheme(), juce::dontSendNotification);
            c->repaint();
        }
        remove.setVisible (page.themes.isOwn (page.themes.getSelectedTheme()));
        remove.setButtonText ("Delete " + page.themes.getSelectedTheme());
        layout (getWidth());
    }

    /** Lays it out `width` wide, and sets its height. */
    void layout (int width)
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        mode.setBounds (0, 0, width, mode.height());
        int y = mode.height() + t.space.s;
        const auto perRow = std::max (2, width / (t.size.caption * 4 / 3));
        const auto each = (width - t.space.s * (perRow - 1)) / perRow;
        for (int i = 0; i < cards.size(); i += perRow)
        {
            int height = 0;
            for (int j = i; j < std::min (i + perRow, cards.size()); ++j)
                height = std::max (height, cards[j]->heightFor (each));
            for (int j = i; j < std::min (i + perRow, cards.size()); ++j)
                cards[j]->setBounds ((j - i) * (each + t.space.s), y, each, height);
            y += height + t.space.s;
        }
        y += t.space.s;
        int x = 0;
        for (auto* b : { &startNew, &openFolder, &remove })
            if (b->isVisible())
            {
                const auto w = std::min (width, ThemeText::fitWidth (t, TextStyle::button, b->getButtonText()));
                if (x > 0 && x + w > width)
                {
                    x = 0;
                    y += t.size.row + t.space.s;
                }
                b->setBounds (x, y, w, t.size.row);
                x += w + t.space.s;
            }
        setSize (width, y + t.size.row + t.space.m);
    }

private:
    LookPage& page;
    LookRow mode;
    juce::StringArray shown;
    juce::OwnedArray<ThemeCard> cards;
    juce::TextButton startNew { "Start a new one" }, openFolder { "Open the folder" }, remove;
};

//==============================================================================
class LookPage::Adjust final : public juce::Component
{
public:
    Adjust (ThemeManager& tm, std::function<void()> pickPart) : themes (tm)
    {
        part.setTooltip ("Then click anything in the app to change only that");
        part.onClick = std::move (pickPart);
        addAndMakeVisible (part);
        const auto open = juce::StringArray::fromTokens (themes.getStorage().getPortalState (openRows), " ", {});
        for (const auto& r : look::rows())
            if (r.thing == nullptr && r.setting->tier == look::Tier::page && r.key != "mode")
            {
                auto* group = groups.add (new Group { r.key, std::make_unique<LookRow> (themes, r), {}, open.contains (r.key) });
                addAndMakeVisible (*group->row);
                if (r.setting->more == nullptr)
                    continue;
                for (const auto& behind : juce::StringArray::fromTokens (r.setting->more, "|", {}))
                {
                    auto* row = group->more.add (new LookRow (themes, *look::findRow (behind.fromFirstOccurrenceOf ("=", false, false)), {},
                                                          behind.upToFirstOccurrenceOf ("=", false, false)));
                    row->setIndent (true);
                    addChildComponent (row);
                }
                group->row->unfolds ([this, group] { unfold (*group, ! group->open); });
            }
    }

    /** Opens or folds a row that has more behind it, by its key ("corners"). */
    void unfold (const juce::String& key, bool open)
    {
        for (auto* g : groups)
            if (g->key == key)
                unfold (*g, open);
    }

    void refresh()
    {
        const auto theme = themes.getSelectedTheme();
        juce::StringArray offers { theme };
        auto controls = themes.getLook().controls();
        controls.resize (std::min (controls.size(), (size_t) 4));
        for (const auto& c : controls)
            offers.addArray ({ c.name.name, c.name.label, c.name.low, c.name.high });
        if (offers != offered)
        {
            offered = offers;
            own.clear();
            themes.hold (false);   // one may have gone from under a drag
            for (const auto& c : controls)
                addAndMakeVisible (own.add (new LookRow (themes, c)));
        }
        for (auto* g : groups)
        {
            g->row->refresh();
            bool behind = false;
            for (auto* r : g->more)
                if (g->open)
                    r->refresh();
                else
                    behind = behind || r->isChanged();
            g->row->setChangedBehind (behind);
        }
        for (auto* r : own)
            r->refresh();
        layout (getWidth());
    }

    void layout (int width)
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        int y = 0;
        const auto place = [&] (LookRow& r)
        {
            r.setBounds (0, y, width, r.height());
            y += r.height();
        };
        for (auto* g : groups)
        {
            place (*g->row);
            if (! g->more.isEmpty())
                g->row->setOpen (g->open);
            for (auto* r : g->more)
            {
                r->setVisible (g->open);
                if (g->open)
                    place (*r);
            }
        }
        heading = {};
        if (! own.isEmpty())
        {
            y += t.space.m;
            heading = { t.space.m, y, width - t.space.m, t.size.row };
            y += t.size.row + t.space.xs;
            for (auto* r : own)
                place (*r);
        }
        y += t.space.m;
        part.setBounds (0, y, std::min (width, ThemeText::fitWidth (t, TextStyle::button, part.getButtonText())), t.size.row);
        setSize (width, part.getBottom() + t.space.m);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        if (heading.isEmpty())
            return;
        const auto& t = ThemeLookAndFeel::theme (*this);
        g.setColour (t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::strong, themes.getSelectedTheme() + "'s own", heading.toFloat(), juce::Justification::centredLeft);
    }

private:
    struct Group
    {
        juce::String key;
        std::unique_ptr<LookRow> row;
        juce::OwnedArray<LookRow> more;   // what its setting's `more` names
        bool open = false;
    };

    ThemeManager& themes;
    juce::OwnedArray<Group> groups;
    juce::OwnedArray<LookRow> own;
    juce::TextButton part { "Change one part" + ellipsis };
    juce::StringArray offered;   // what `own` was made for
    juce::Rectangle<int> heading;

    void unfold (Group& group, bool open)
    {
        group.open = open;
        juce::StringArray now;
        for (const auto* g : groups)
            if (g->open)
                now.add (g->key);
        themes.getStorage().setPortalState (openRows, now.joinIntoString (" "));
        refresh();
    }
};

//==============================================================================
LookPage::LookPage (ThemeManager& tm, bool onItsOwn)
    : themes (tm), framed (onItsOwn), tabs (std::make_unique<Segments> (juce::StringArray { "Themes", "Adjust", "Everything" }, [this] (int i) { show ((Tab) i); })),
      saveNew ("Save as" + ellipsis)
{
    ThemeLookAndFeel::setZone (*this, Zone::look);
    gallery = std::make_unique<Gallery> (*this);
    adjust = std::make_unique<Adjust> (themes, [this] { pickPart(); });
    everything = std::make_unique<LookEverything> (themes);
    everything->onPick = [this] { pickPart(); };
    everything->onChange = [this]
    {
        if (! search.isEmpty() && ! everything->isSearching())
            search.setText ({}, false);
        resized();
        view.setViewPosition (0, 0);
    };
    search.onTextChange = [this] { everything->find (search.getText()); };
    view.setScrollBarsShown (true, false);
    code = std::make_unique<LookCode> (themes);
    code->onClose = [this] { showCode (false); };
    code->onDrag = [this] (const juce::MouseEvent& e)
    {
        codeDock.drag (e, [this]
        {
            return std::vector<InnerDock::Place> { { DockSide::right, codeArea (DockSide::right), "Beside the controls" },
                                                   { DockSide::bottom, codeArea (DockSide::bottom), "Under the controls" } };
        });
    };
    code->onDrop = [this]
    {
        if (const auto side = codeDock.drop())
        {
            codeSide = side;
            keepCode();
            resized();
        }
    };
    codeEdge.onDrag = [this] (int at)
    {
        const auto area = inside();
        const auto isRight = sideOfCode() == DockSide::right;
        codeShare = juce::jlimit (0.15, 0.85, isRight ? (double) (area.getRight() - at) / std::max (1, area.getWidth())
                                                      : (double) (area.getBottom() - at) / std::max (1, area.getHeight()));
        keepCode();
        resized();
    };
    const auto kept = juce::StringArray::fromTokens (themes.getStorage().getPortalState (codePlace), " ", {});
    codeOpen = kept[0] == "open";
    if (kept[1] == "right" || kept[1] == "bottom")
        codeSide = kept[1] == "right" ? DockSide::right : DockSide::bottom;
    if (const auto share = kept[2].getDoubleValue(); share > 0)
        codeShare = juce::jlimit (0.15, 0.85, share);
    codeButton.setTooltip ("The look as text, to read and write");
    codeButton.onClick = [this] { showCode (! codeOpen); };
    undo.onClick = [this] { themes.undo(); };
    drop.setTooltip ("Back to the theme as it was. Undo brings them back");
    drop.onClick = [this] { themes.dropChanges(); };
    save.setTooltip ("Puts your changes into this theme of yours");
    save.onClick = [this] { say (themes.save()); };
    saveNew.setTooltip ("A theme of your own, from this one and your changes");
    saveNew.onClick = [this] { saveAs(); };
    for (auto* c : std::initializer_list<juce::Component*> { tabs.get(), &search, &view, &undo, &drop, &save, &saveNew, &codeButton, code.get(), &codeEdge })
        addAndMakeVisible (c);
    addChildComponent (codeDock);
    handle ("edit.undo", [this] { themes.undo(); }, [this] { return themes.canUndo(); });
    handle ("edit.redo", [] {}, [] { return false; });   // the song's stays out of here
    themes.addChangeListener (this);
    show ((Tab) std::max (0, tabNames.indexOf (themes.getStorage().getPortalState (lastTab))));
    refresh();
}

LookPage::~LookPage()
{
    themes.removeChangeListener (this);
    view.setViewedComponent (nullptr, false);
    setLookAndFeel (nullptr);
}

void LookPage::show (Tab tab)
{
    tabs->set ((int) tab);
    themes.getStorage().setPortalState (lastTab, tab == Tab::themes ? juce::String() : tabNames[(int) tab]);
    juce::Component* const pages[] { gallery.get(), adjust.get(), everything.get() };
    view.setViewedComponent (pages[(int) tab], false);
    search.setVisible (tab == Tab::everything);
    resized();
}

void LookPage::unfold (const juce::String& key, bool open) { adjust->unfold (key, open); }

void LookPage::showPart (const StyleTarget& target)
{
    show (Tab::everything);
    everything->showPart (target);
}

void LookPage::find (const juce::String& words)
{
    show (Tab::everything);
    search.setText (words, false);
    everything->find (words);
}

void LookPage::pickPart()
{
    if (styleMenu::stopPicking())
        return;
    show (Tab::everything);
    everything->setPicking (true);
    styleMenu::pick ([safe = juce::Component::SafePointer (this)] (const StyleTarget& target)
    {
        if (safe == nullptr)
            return;
        safe->everything->setPicking (false);
        if (target.thing != nullptr)
            safe->showPart (target);
    });
}

void LookPage::showCode (bool show)
{
    codeOpen = show;
    keepCode();
    refresh();
}

void LookPage::keepCode()
{
    const auto side = ! codeSide.has_value() ? "auto" : *codeSide == DockSide::right ? "right" : "bottom";
    themes.getStorage().setPortalState (codePlace, juce::String (codeOpen ? "open " : "closed ") + side + " " + juce::String (codeShare, 3));
}

/** Where it is: where you put it, or beside the controls once both have the width they need. */
DockSide LookPage::sideOfCode() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return codeSide.value_or (inside().getWidth() >= t.size.caption * 6 ? DockSide::right : DockSide::bottom);
}

juce::Rectangle<int> LookPage::codeArea (DockSide side) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = inside();
    if (side == DockSide::right)
        return area.removeFromRight (std::max (std::min (t.size.caption * 3 / 2, area.getWidth() / 2), std::min (juce::roundToInt (area.getWidth() * codeShare), area.getWidth() - 2 * t.size.caption)));
    return area.removeFromBottom (std::max (std::min (t.size.row * 5, area.getHeight() / 2), std::min (juce::roundToInt (area.getHeight() * codeShare), area.getHeight() - 9 * t.size.row)));
}

void LookPage::saveAs()
{
    const auto from = themes.getSelectedTheme();
    askForName ("Name your theme", themes.isOwn (from) ? from + " 2" : from + " (mine)", [safe = juce::Component::SafePointer (this)] (const juce::String& name)
    {
        if (safe != nullptr)
            safe->say (safe->themes.saveAs (name));
    });
}

void LookPage::say (const juce::String& problem)
{
    if (problem.isNotEmpty() && themes.onNotice != nullptr)
        themes.onNotice (problem);
}

void LookPage::refresh()
{
    if (named != themes.themeNames())
    {
        named = themes.themeNames();
        pictures.clear();
    }
    pictures.insert_or_assign (themes.getSelectedTheme(), themes.getResolved().theme);
    gallery->refresh();
    adjust->refresh();
    everything->refresh();
    codeButton.setToggleState (codeOpen, juce::dontSendNotification);
    if (codeOpen)
        code->refresh();
    undo.setEnabled (themes.canUndo());
    const auto changed = themes.hasChanges (themes.getSelectedTheme());
    for (auto* b : { &drop, &save })
        b->setEnabled (changed);
    save.setVisible (themes.isOwn (themes.getSelectedTheme()));
    measured = false;
    stopTimer();   // painting asks again: a drag is measured when it rests
    resized();
    repaint (footText);
}

const Theme* LookPage::pictureOf (const juce::String& theme)
{
    if (const auto found = pictures.find (theme); found != pictures.end())
        return &found->second;
    wanted.addIfNotAlreadyThere (theme);
    if (! isTimerRunning())
        startTimer (20);
    return nullptr;
}

void LookPage::measure()
{
    measured = true;
    const auto& look = themes.getResolved();
    const auto drawing = renderingCost (look);
    cost = "Drawing cost: " + drawing.level + (drawing.drivers.isEmpty() ? juce::String() : " (" + drawing.drivers.joinIntoString (", ") + ")");
    const auto text = readability (look);
    readable = text.passes() ? juce::String ("Text is readable everywhere.")
                             : "Hard to read in " + juce::String (zoneLabel (text.zone)) + " (" + juce::String (text.ratio, 1) + " to 1; 4.5 reads well).";
    repaint (footText);
}

/** What was put off until it shows: the foot's words, once a drag lets go of the machine, then a picture at a time. */
void LookPage::timerCallback()
{
    stopTimer();
    if (! isShowing())
        return;   // painting asks again
    if (! measured)
        measure();
    else if (! wanted.isEmpty())
    {
        const auto theme = wanted[0];
        wanted.remove (0);
        if (named.contains (theme))
        {
            pictures.insert_or_assign (theme, resolveZone (look::paint (themes.lookOf (theme), {}), Zone::window));
            gallery->repaint();
        }
    }
    if (! wanted.isEmpty())
        startTimer (20);
}

juce::Rectangle<int> LookPage::inside() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return framed ? getLocalBounds().reduced (containerInset (t, t.material (MaterialRole::card))) : getLocalBounds();
}

std::vector<juce::TextButton*> LookPage::footButtons()
{
    std::vector<juce::TextButton*> shown;
    for (auto* b : { &undo, &drop, &save, &saveNew })
        if (b->isVisible())
            shown.push_back (b);
    return shown;
}

juce::Point<int> LookPage::minimumContent() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return { t.size.caption * 2, t.size.row * (codeOpen && codeSide != DockSide::right ? 15 : 10) };
}

void LookPage::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (framed)
        paintMaterial (g, getLocalBounds().toFloat(), t.material (MaterialRole::card), { t, this });
    if (footText.isEmpty())
        return;
    g.setColour (t.roles.divider);
    g.fillRect (footText.withHeight (t.line).translated (0, -t.space.s));
    if (! measured && ! isTimerRunning())
        startTimer (150);
    g.setColour (t.roles.textMuted);
    auto words = footText;
    ThemeText::draw (g, t, TextStyle::small, cost, words.removeFromTop (words.getHeight() / 2).toFloat(), juce::Justification::centredLeft);
    ThemeText::draw (g, t, TextStyle::small, readable, words.toFloat(), juce::Justification::centredLeft);
}

void LookPage::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = inside();
    if (area.isEmpty())
        return;
    code->setVisible (codeOpen);
    codeEdge.setVisible (codeOpen);
    codeDock.setBounds (getLocalBounds());
    if (codeOpen)
    {
        const auto side = sideOfCode();
        const auto isRight = side == DockSide::right;
        const auto place = codeArea (side);
        if (isRight)
            area.setRight (place.getX() - t.space.m);
        else
            area.setBottom (place.getY() - t.space.m);
        code->setBounds (place);
        codeEdge.setStacked (! isRight);
        codeEdge.setBounds (isRight ? place.withX (area.getRight()).withWidth (t.space.m) : place.withY (area.getBottom()).withHeight (t.space.m));
        codeEdge.toFront (false);
    }
    auto top = area.removeFromTop (t.size.row + t.space.xs);
    const auto codeWidth = std::min (top.getWidth() / 4, ThemeText::fitWidth (t, TextStyle::button, codeButton.getButtonText()));
    codeButton.setBounds (top.removeFromRight (codeWidth).withSizeKeepingCentre (codeWidth, t.size.row));
    top.removeFromRight (t.space.s);
    tabs->setBounds (top);
    area.removeFromTop (t.space.m);
    if (search.isVisible())
    {
        search.setBounds (area.removeFromTop (t.size.row));
        area.removeFromTop (t.space.m);
    }

    // The foot, from the bottom: the buttons in as many rows as they need, then the two lines.
    std::vector<int> widths;
    const auto buttons = footButtons();
    for (auto* b : buttons)
        widths.push_back (std::min (area.getWidth(), ThemeText::fitWidth (t, TextStyle::button, b->getButtonText())));
    const auto rows = balancedRows (widths, area.getWidth(), t.space.s);
    auto foot = area.removeFromBottom ((int) rows.size() * (t.size.row + t.space.s) - t.space.s);
    size_t next = 0;
    for (const auto count : rows)
    {
        auto line = foot.removeFromTop (t.size.row);
        foot.removeFromTop (t.space.s);
        for (int i = 0; i < count; ++i, ++next)
        {
            buttons[next]->setBounds (line.removeFromLeft (widths[next]));
            line.removeFromLeft (t.space.s);
        }
    }
    area.removeFromBottom (t.space.s);
    footText = {};
    if (! codeOpen || sideOfCode() == DockSide::right)   // under the controls, the code needs its room
        footText = area.removeFromBottom (2 * (t.size.row - t.space.xs));
    area.removeFromBottom (2 * t.space.s);

    view.setBounds (area);
    const auto width = area.getWidth() - view.getScrollBarThickness() - t.space.xs;
    gallery->layout (width);
    adjust->layout (width);
    everything->layout (width);
}
} // namespace wwd
