#include "FontList.h"
#include "SearchField.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
class FontList final : public juce::Component,
                       private juce::ListBoxModel
{
public:
    FontList (ThemeManager& tm, juce::String now, juce::String noneLabel, std::function<void (const juce::String&)> pick)
        : themes (tm), current (std::move (now)), none (std::move (noneLabel)), onPick (std::move (pick))
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        search.onTextChange = [this] { fill(); };
        search.onReturnKey = [this]
        {
            for (const auto& row : rows)
                if (row.kind == Row::font && ! search.isEmpty())
                    return choose (row.text);
        };
        list.setModel (this);
        list.setRowHeight (t.size.row + t.space.xs);
        list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        list.setTitle ("Fonts");
        load.onClick = [this] { loadFile(); };
        for (auto* c : std::initializer_list<juce::Component*> { &search, &list, &load })
            addAndMakeVisible (c);
        themes.hold (true);
        fill();
        setSize (t.size.caption * 5 / 2, t.size.row * 16);
        for (int i = 0; i < (int) rows.size(); ++i)
            if (rows[(size_t) i].kind == Row::font && rows[(size_t) i].text == current)
                list.scrollToEnsureRowIsOnscreen (std::min ((int) rows.size() - 1, i + 3));
    }

    ~FontList() override { themes.hold (false); }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().reduced (t.space.s);
        search.setBounds (area.removeFromTop (t.size.row));
        area.removeFromTop (t.space.s);
        load.setBounds (area.removeFromBottom (t.size.row));
        area.removeFromBottom (t.space.s);
        list.setBounds (area);
    }

private:
    struct Row
    {
        enum Kind { heading, none, font } kind;
        juce::String text;
    };

    /** It has the keys from the start, so it says what it's for even then. */
    ThemeManager& themes;
    juce::String current;
    const juce::String none;
    std::function<void (const juce::String&)> onPick;
    SearchField search { "Find a font" };
    juce::ListBox list;
    juce::TextButton load { juce::String (juce::CharPointer_UTF8 ("Load a font file\xe2\x80\xa6")) };
    std::vector<Row> rows;
    std::map<juce::String, juce::Font> samples;   // as each is first drawn: a computer can have hundreds
    std::shared_ptr<juce::FileChooser> chooser;

    void fill()
    {
        rows.clear();
        const auto wanted = search.getText().trim();
        if (none.isNotEmpty() && wanted.isEmpty())
            rows.push_back ({ Row::none, none });
        const auto choices = fonts::choices();
        const auto add = [&] (const char* heading, const juce::StringArray& names)
        {
            const auto first = rows.size();
            for (const auto& name : names)
                if (name.containsIgnoreCase (wanted))
                    rows.push_back ({ Row::font, name });
            if (rows.size() > first)
                rows.insert (rows.begin() + (std::ptrdiff_t) first, { Row::heading, heading });
        };
        add ("With the app", choices.bundled);
        add ("Loaded by you", choices.loaded);
        add ("Only on this computer", choices.installed);
        if (rows.empty())
            rows.push_back ({ Row::heading, "No font has that in its name" });
        list.updateContent();
        list.deselectAllRows();
        list.repaint();
    }

    void choose (const juce::String& name)
    {
        current = name;
        list.repaint();
        onPick (name);
    }

    juce::Font sample (const juce::String& name)
    {
        if (const auto found = samples.find (name); found != samples.end())
            return found->second;
        const auto size = ThemeLookAndFeel::theme (*this).font (TextStyle::title).getHeightInPoints();
        const auto family = fonts::find (name);
        return samples.emplace (name, family.has_value() ? makeFont (*family, size) : ThemeLookAndFeel::theme (*this).font (TextStyle::body)).first->second;
    }

    int getNumRows() override { return (int) rows.size(); }
    juce::String getNameForRow (int i) override { return juce::isPositiveAndBelow (i, (int) rows.size()) ? rows[(size_t) i].text : juce::String(); }

    void paintListBoxItem (int i, juce::Graphics& g, int width, int height, bool selected) override
    {
        if (! juce::isPositiveAndBelow (i, (int) rows.size()))
            return;
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto& row = rows[(size_t) i];
        const auto area = juce::Rectangle<int> (width, height).toFloat();
        if (row.kind == Row::heading)
        {
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::small, row.text, area.withTrimmedLeft ((float) t.space.s), juce::Justification::centredLeft);
            return;
        }
        if (selected)
            paintRowHighlight (g, t, area);
        const auto words = area.withTrimmedLeft ((float) (2 * t.space.m));
        if (row.kind == Row::none ? current.isEmpty() : row.text == current)
        {
            g.setColour (t.roles.accent);
            const auto d = (float) t.space.s;
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ words.getX() - (float) t.space.m, area.getCentreY() }));
        }
        g.setColour (t.roles.textPrimary);
        if (row.kind == Row::none)
            ThemeText::draw (g, t, TextStyle::body, row.text, words, juce::Justification::centredLeft);
        else
            ThemeText::draw (g, t, sample (row.text), row.text, words, juce::Justification::centredLeft);
    }

    void pickRow (int i)
    {
        if (juce::isPositiveAndBelow (i, (int) rows.size()) && rows[(size_t) i].kind != Row::heading)
            choose (rows[(size_t) i].kind == Row::none ? juce::String() : rows[(size_t) i].text);
    }
    void listBoxItemClicked (int i, const juce::MouseEvent&) override { pickRow (i); }
    void returnKeyPressed (int i) override { pickRow (i); }

    void loadFile()
    {
        chooser = std::make_shared<juce::FileChooser> ("Load a font file", juce::File(), "*.ttf;*.otf;*.woff;*.woff2");
        // It can outlive this popover, which closes when another window comes forward.
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe = juce::Component::SafePointer (this), folder = themes.getFontsFolder(), pick = onPick, kept = chooser] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (! file.existsAsFile())
                return;
            // A copy in the fonts folder beside your themes, registered now and at every start.
            const auto name = fonts::registerFile (file);
            if (name.isNotEmpty() && ! file.isAChildOf (folder))
            {
                auto copy = folder.getChildFile (file.getFileName());
                if (copy.existsAsFile() && ! copy.hasIdenticalContentTo (file))   // another family's Regular.ttf
                    copy = copy.getNonexistentSibling();
                if (! copy.existsAsFile() && ! (folder.createDirectory().wasOk() && file.copyFileTo (copy)))
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Load a font file",   // DRAFT wording
                                                            "\"" + name + "\" works until you close the app, but couldn't be kept: is the disk full?");
            }
            if (name.isEmpty())
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Load a font file",
                                                        "\"" + file.getFileName() + "\" isn't a font this can read.");
            else if (safe != nullptr)
            {
                safe->fill();
                safe->choose (name);
            }
            else
                pick (name);
        });
    }
};
} // namespace

void openFontList (ThemeManager& tm, juce::Component& anchor, const juce::String& current, const juce::String& none,
                   std::function<void (const juce::String&)> onPick)
{
    juce::CallOutBox::launchAsynchronously (std::make_unique<FontList> (tm, current, none, std::move (onPick)), anchor.getScreenBounds(), nullptr);
}
} // namespace wwd
