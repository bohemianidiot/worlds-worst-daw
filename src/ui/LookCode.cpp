#include "LookCode.h"
#include "Panel.h"

namespace wwd
{
namespace
{
constexpr int litFor = 1500;   // ms (DRAFT)
constexpr int offersShown = 8, problemsShown = 4;

/** Comments, texts, numbers and colours, the language's own words, and what stands before a colon. */
class Words final : public juce::CodeTokeniser
{
public:
    enum Kind { plain, comment, text, number, statement, key };

    int readNextToken (juce::CodeDocument::Iterator& i) override
    {
        i.skipWhitespace();
        const auto c = i.peekNextChar();
        if (c == '/')
        {
            i.skip();
            if (i.peekNextChar() != '/')
                return plain;
            i.skipToEndOfLine();
            return comment;
        }
        if (c == '"')
        {
            i.skip();
            for (auto next = i.peekNextChar(); next != 0 && next != '\n' && next != '\r'; next = i.peekNextChar())
            {
                i.skip();
                if (next == '"')
                    break;
            }
            return text;
        }
        const auto inWord = [&i] { const auto n = i.peekNextChar(); return juce::CharacterFunctions::isLetterOrDigit (n) || n == '.' || n == '_'; };
        if (c == '#')
        {
            i.skip();
            while (inWord())
                i.skip();
            return text;
        }
        if (juce::CharacterFunctions::isDigit (c))
        {
            while (inWord() || i.peekNextChar() == '%')
                i.skip();
            return number;
        }
        if (! inWord())
        {
            i.skip();
            return plain;
        }
        juce::String word;
        while (inWord())
            word += i.nextChar();
        for (const auto* w : { "theme", "from", "by", "version", "licence", "let", "control", "in", "when" })
            if (word == w)
                return statement;
        auto ahead = i;
        ahead.skipWhitespace();
        const auto next = ahead.peekNextChar();
        return next == ':' || next == '{' ? key : plain;
    }

    juce::CodeEditorComponent::ColourScheme getDefaultColourScheme() override { return {}; }

    /** DRAFT colours. */
    static juce::CodeEditorComponent::ColourScheme colours (const Theme& t)
    {
        juce::CodeEditorComponent::ColourScheme s;
        s.set ("Plain", t.roles.textPrimary);
        s.set ("Comment", t.roles.textMuted);
        s.set ("Text", t.roles.stateWarning);
        s.set ("Number", t.roles.statePlay);
        s.set ("Statement", t.roles.textMuted.interpolatedWith (t.roles.accent, 0.5f));
        s.set ("Key", t.roles.accent);
        return s;
    }
};
} // namespace

//======================================================================================================================
class LookCode::Editor final : public juce::CodeEditorComponent,
                               public juce::TooltipClient
{
public:
    Editor (LookCode& o) : CodeEditorComponent (o.document, o.words.get()), owner (o)
    {
        setTabSize (2, true);
        setLineNumbersShown (true);
    }

    std::set<int> bad;   // lines with a problem, from 0

    bool keyPressed (const juce::KeyPress& k) override;
    void insertTextAtCaret (const juce::String& text) override
    {
        CodeEditorComponent::insertTextAtCaret (text);
        owner.offer (false);
    }
    void focusLost (FocusChangeType type) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void editorViewportPositionChanged() override;

    /** The word under the mouse, in plain words. */
    juce::String getTooltip() override
    {
        const auto at = getPositionAt (getMouseXYRelative().x, getMouseXYRelative().y);
        const auto line = at.getLineText();
        const auto isIn = [&line] (int i) { const auto c = line[i]; return juce::CharacterFunctions::isLetterOrDigit (c) || c == '.' || c == '_'; };
        auto from = at.getIndexInLine(), to = from;
        while (from > 0 && isIn (from - 1))
            --from;
        while (to < line.length() && isIn (to))
            ++to;
        const auto word = line.substring (from, to);
        if (word.isEmpty() || line.substring (0, from).contains ("//"))
            return {};
        // Before its colon it's this block's: "corners" inside button { }.
        const auto isKey = line.substring (to).trimStart().startsWithChar (':');
        const auto inside = isKey ? look::read (owner.document.getAllContent().substring (0, at.getPosition() - at.getIndexInLine() + from)).inside : juce::String();
        if (const auto* row = look::findRow (inside + word))
            return look::explain (*row);
        if (const auto* thing = look::findThing (word))
            return thing->label;
        return {};
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto wash = [&] (int line, juce::Colour colour)
        {
            if (line < 0 || line >= owner.document.getNumLines())
                return;
            const auto row = getCharacterBounds ({ owner.document, line, 0 });
            g.setColour (colour.withAlpha (0.2f));
            g.fillRect (row.withLeft (0).withRight (getWidth()));
        };
        for (const auto line : bad)
            wash (line, t.roles.stateRecord);
        wash (owner.litLine, t.roles.accent);
    }

private:
    LookCode& owner;
};

//======================================================================================================================
/** What could be typed here, under the caret. The keys stay in the text. */
class LookCode::Offers final : public juce::Component,
                               private juce::ListBoxModel
{
public:
    explicit Offers (LookCode& o) : owner (o)
    {
        list.setModel (this);
        list.setWantsKeyboardFocus (false);
        list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        setWantsKeyboardFocus (false);
        addAndMakeVisible (list);
    }
    ~Offers() override { list.setModel (nullptr); }

    look::Completions now;

    void show (look::Completions found)
    {
        now = std::move (found);
        list.updateContent();
        list.selectRow (0);
        const auto& t = ThemeLookAndFeel::theme (*this);
        list.setRowHeight (t.size.row);
        auto& text = *owner.editor;
        const auto caret = owner.getLocalArea (&text, text.getCharacterBounds ({ owner.document, now.from }));
        const auto room = text.getBounds();
        const auto wanted = std::min ((int) now.items.size(), offersShown) * t.size.row + 2 * t.line;
        const auto width = std::min (room.getWidth(), t.size.caption * 3);
        // Under the line or over it, never on it; past the text's own area where there's no room in it.
        const auto under = owner.getHeight() - caret.getBottom(), over = caret.getY();
        const auto below = wanted <= under || under >= over;
        const auto height = std::min (wanted, below ? under : over);
        setBounds (std::min (caret.getX(), room.getRight() - width), below ? caret.getBottom() : caret.getY() - height, width, height);
        setVisible (true);
        toFront (false);
        repaint();
    }

    void step (int by)
    {
        const auto n = (int) now.items.size();
        list.selectRow ((list.getSelectedRow() + by + n) % n);
    }

    void take()
    {
        const auto row = std::max (0, list.getSelectedRow());
        setVisible (false);
        if (row >= (int) now.items.size())
            return;
        auto& text = *owner.editor;
        text.selectRegion ({ owner.document, now.from }, text.getCaretPos());
        text.insertTextAtCaret (now.items[(size_t) row].insert);
    }

    void resized() override { list.setBounds (getLocalBounds().reduced (ThemeLookAndFeel::theme (*this).line)); }
    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        paintMaterial (g, getLocalBounds().toFloat(), t.material (MaterialRole::raised), { t, this });
    }

private:
    LookCode& owner;
    juce::ListBox list;

    int getNumRows() override { return (int) now.items.size(); }
    void listBoxItemClicked (int, const juce::MouseEvent&) override { take(); }
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        if (! juce::isPositiveAndBelow (row, (int) now.items.size()))
            return;
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto& item = now.items[(size_t) row];
        if (selected)
            paintRowHighlight (g, t, juce::Rectangle<int> (width, height).toFloat());
        auto area = juce::Rectangle<int> (width, height).reduced (t.space.s, 0).toFloat();
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::code, item.shown, area, juce::Justification::centredLeft);
        area.removeFromLeft (ThemeText::width (t, TextStyle::code, item.shown) + (float) t.space.m);
        g.setColour (t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::small, item.note, area, juce::Justification::centredRight);
    }
};

//======================================================================================================================
/** The lines that don't work, each a click away, or a word that all do. */
class LookCode::Problems final : public juce::Component,
                                 private juce::ListBoxModel
{
public:
    explicit Problems (LookCode& o) : owner (o)
    {
        list.setModel (this);
        list.setTitle ("Lines with a problem");
        list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (list);
    }
    ~Problems() override { list.setModel (nullptr); }

    std::vector<look::Problem> found;
    juce::String note;

    void refresh()
    {
        list.updateContent();
        list.setVisible (! found.empty());
        list.repaint();
        repaint();
    }
    int height() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return std::min ((int) found.size(), problemsShown) * t.size.row + t.size.row + t.space.xs;
    }
    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        list.setRowHeight (t.size.row);
        list.setBounds (getLocalBounds().withTrimmedTop (t.space.xs).withTrimmedBottom (t.size.row));
    }
    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        g.setColour (t.roles.divider);
        g.fillRect (getLocalBounds().withHeight (t.line));
        g.setColour (t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::small, note, getLocalBounds().removeFromBottom (t.size.row).toFloat(), juce::Justification::centredLeft);
    }

private:
    LookCode& owner;
    juce::ListBox list;

    int getNumRows() override { return (int) found.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool) override
    {
        if (! juce::isPositiveAndBelow (row, (int) found.size()))
            return;
        const auto& t = ThemeLookAndFeel::theme (*this);
        g.setColour (t.roles.stateRecord.interpolatedWith (t.roles.textPrimary, 0.5f));
        ThemeText::draw (g, t, TextStyle::small, found[(size_t) row].shown(), juce::Rectangle<int> (width, height).toFloat(), juce::Justification::centredLeft);
    }
    juce::String getTooltipForRow (int row) override { return juce::isPositiveAndBelow (row, (int) found.size()) ? found[(size_t) row].text : juce::String(); }
    void go (int row)
    {
        if (! juce::isPositiveAndBelow (row, (int) found.size()))
            return;
        const auto line = found[(size_t) row].line - 1;
        auto& text = *owner.editor;
        text.selectRegion ({ owner.document, line, 0 }, { owner.document, line, owner.document.getLine (line).trimEnd().length() });
        text.grabKeyboardFocus();
    }
    void listBoxItemClicked (int row, const juce::MouseEvent&) override { go (row); }
    void returnKeyPressed (int row) override { go (row); }
};

//======================================================================================================================
bool LookCode::Editor::keyPressed (const juce::KeyPress& k)
{
    auto& list = *owner.offers;
    if (owner.source == Source::changes && k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0))
    {
        list.setVisible (false);
        owner.themes.undo();   // one undo for the look, whichever way it was changed
        return true;
    }
    if (list.isVisible())
    {
        if (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey)
            list.step (k == juce::KeyPress::upKey ? -1 : 1);
        else if (k == juce::KeyPress::returnKey || k == juce::KeyPress::tabKey)
            list.take();
        else if (k == juce::KeyPress::escapeKey)
            list.setVisible (false);
        else
        {
            const auto wasDeleting = k == juce::KeyPress::backspaceKey;
            list.setVisible (false);
            const auto used = CodeEditorComponent::keyPressed (k);
            if (wasDeleting)
                owner.offer (false);
            return used;
        }
        return true;
    }
    if (k == juce::KeyPress (juce::KeyPress::spaceKey, juce::ModifierKeys::ctrlModifier, 0))
    {
        owner.offer (true);
        return true;
    }
    if (k == juce::KeyPress::escapeKey)
        return false;   // the app's
    return CodeEditorComponent::keyPressed (k);
}

void LookCode::Editor::focusLost (FocusChangeType type)
{
    CodeEditorComponent::focusLost (type);
    owner.offers->setVisible (false);
    owner.themes.wearTyped();
}

void LookCode::Editor::mouseDown (const juce::MouseEvent& e)
{
    owner.offers->setVisible (false);
    CodeEditorComponent::mouseDown (e);
}

void LookCode::Editor::editorViewportPositionChanged()
{
    if (owner.offers != nullptr)
        owner.offers->setVisible (false);
    repaint();
}

//======================================================================================================================
LookCode::LookCode (ThemeManager& tm) : themes (tm), words (std::make_unique<Words>())
{
    document.setNewLineCharacters ("\n");
    editor = std::make_unique<Editor> (*this);
    offers = std::make_unique<Offers> (*this);
    problems = std::make_unique<Problems> (*this);
    close.setTooltip ("Close the code");
    close.setTitle ("Close the code");
    close.onClick = [this] { onClose(); };
    for (auto* c : std::initializer_list<juce::Component*> { &close, editor.get(), problems.get() })
        addAndMakeVisible (c);
    addChildComponent (*offers);
    document.addListener (this);
    show (Source::changes);
}

LookCode::~LookCode()
{
    document.removeListener (this);
}

void LookCode::show (Source s)
{
    themes.wearTyped();
    source = s;
    litLine = -1;
    offers->setVisible (false);
    const auto theme = themes.getSelectedTheme();
    if (std::exchange (tabsFor, theme) != theme || tabs == nullptr)
    {
        // From a click on one of them, they go once it's over.
        juce::MessageManager::callAsync ([old = std::shared_ptr<juce::Component> (std::move (tabs))] {});
        tabs = std::make_unique<lookParts::Segments> (juce::StringArray { "Your changes", theme }, [this] (int i) { show (i == 0 ? Source::changes : Source::theme); });
        addAndMakeVisible (*tabs);
    }
    tabs->set (s == Source::changes ? 0 : 1);
    put (themes.textOf (s), false);
    document.clearUndoHistory();
    refresh();
}

void LookCode::refresh()
{
    if (tabsFor != themes.getSelectedTheme())
        return show (Source::changes);   // another theme's
    if (! themes.isTyping())
    {
        put (themes.textOf (source), source == Source::changes);
        if (source == Source::changes)
            document.clearUndoHistory();   // the look's own undo has it
    }
    const auto canWrite = source == Source::changes || themes.canWriteTheme();
    editor->setReadOnly (! canWrite);
    problems->found = themes.problemsIn (source);
    problems->note = ! problems->found.empty() ? "Lines with a problem are skipped."
                     : ! canWrite ? "Read-only. Save as makes one you can change."
                     : "Every line works.";   // DRAFT wording
    editor->bad.clear();
    for (const auto& p : problems->found)
        editor->bad.insert (p.line - 1);
    problems->refresh();
    editor->repaint();
    resized();
}

/** The text as it is now, touching only what differs, so the caret stays; the first line that does lights up. */
void LookCode::put (const juce::String& text, bool light)
{
    const auto was = document.getAllContent();
    if (was == text)
        return;
    const auto a = was.toUTF32(), b = text.toUTF32();
    const auto wasLength = was.length(), length = text.length(), shorter = std::min (wasLength, length);
    int same = 0, end = 0;   // at its start, and at its end
    while (same < shorter && a[same] == b[same])
        ++same;
    while (end < shorter - same && a[wasLength - 1 - end] == b[length - 1 - end])
        ++end;
    {
        const juce::ScopedValueSetter<bool> notKeys (putting, true);
        document.replaceSection (same, wasLength - end, text.substring (same, length - end));
    }
    if (! light || editor->hasKeyboardFocus (true))
        return;
    litLine = juce::CodeDocument::Position (document, same).getLineNumber();
    editor->scrollToKeepLinesOnScreen ({ litLine, litLine + 1 });
    editor->repaint();
    startTimer (litFor);
}

void LookCode::press (const juce::KeyPress& key) { ((juce::Component&) *editor).keyPressed (key); }

void LookCode::typed()
{
    if (! putting)
        themes.typeText (source, document.getAllContent());
}

void LookCode::timerCallback()
{
    stopTimer();
    litLine = -1;
    editor->repaint();
}

void LookCode::offer (bool asked)
{
    const auto caret = editor->getCaretPos().getPosition();
    const auto text = document.getAllContent();
    auto found = editor->isReadOnly() ? look::Completions() : look::complete (themes.getLook(), text, caret);
    const auto word = text.substring (found.from, caret);
    const auto before = text.substring (0, caret).trimEnd();
    const auto wants = asked || word.isNotEmpty() || (before.endsWithChar (':') && ! text.substring (before.length(), caret).containsChar ('\n'));
    if (! wants || found.items.empty() || std::any_of (found.items.begin(), found.items.end(), [&] (const auto& i) { return i.insert == word; }))
        offers->setVisible (false);
    else
        offers->show (std::move (found));
}

void LookCode::lookAndFeelChanged()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    editor->setFont (t.font (TextStyle::code));
    editor->setColourScheme (Words::colours (t));
    editor->setColour (juce::CodeEditorComponent::backgroundColourId, t.roles.surfaceField);
    editor->setColour (juce::CodeEditorComponent::highlightColourId, t.roles.surfaceHighlight);
    editor->setColour (juce::CodeEditorComponent::defaultTextColourId, t.roles.textPrimary);
    editor->setColour (juce::CodeEditorComponent::lineNumberBackgroundId, t.roles.surfaceField);
    editor->setColour (juce::CodeEditorComponent::lineNumberTextId, t.roles.textMuted);
    editor->setColour (juce::CaretComponent::caretColourId, t.roles.textPrimary);
    editor->setScrollbarThickness (t.size.scrollbar);
    resized();
}

void LookCode::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds();
    if (area.isEmpty())
        return;
    auto header = area.removeFromTop (t.size.row + t.space.xs);
    grip = header.removeFromLeft (t.space.m);
    close.setBounds (header.removeFromRight (t.size.row).withSizeKeepingCentre (t.size.row, t.size.row));
    header.removeFromRight (t.space.xs);
    if (tabs != nullptr)
        tabs->setBounds (header);
    area.removeFromTop (t.space.s);
    problems->setBounds (area.removeFromBottom (std::min (area.getHeight() / 2, problems->height())));
    area.removeFromBottom (t.space.xs);
    editor->setBounds (area);
}

void LookCode::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    paintGrip (g, t, grip.toFloat(), t.roles.textFaint);
}
} // namespace wwd
