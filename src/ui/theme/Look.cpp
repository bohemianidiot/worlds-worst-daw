#include "Look.h"
#include "engine/WholeFile.h"

namespace wwd::look
{
const juce::StringArray& functions()
{
    static const juce::StringArray list { "mix", "lighter", "darker", "readable", "min", "max", "nest", "gradient", "radial", "light", "spread", "mark" };
    return list;
}

namespace
{
constexpr size_t longestLine = 2000;   // DRAFT; a file can come from anyone, and reading a line takes longer the longer it is
struct Wrong { juce::String text; };   // thrown inside this file only: a value that can't be worked out

/** Words with a meaning already: a name can't be one. */
bool isTaken (const juce::String& word)
{
    static const juce::StringArray words { "backdrop", "inset", "transparent", "auto", "none", "round", "dark", "light", "yes", "no" };
    return words.contains (word) || functions().contains (word) || findRow (word) != nullptr;
}

juce::String hint (const juce::String& word, const juce::StringArray& words)
{
    const auto n = nearest (word, words);
    return n.isNotEmpty() ? ". Did you mean \"" + n + "\"?" : juce::String();
}

juce::StringArray allKeys()
{
    juce::StringArray out;
    for (const auto& r : rows())
        out.add (r.key);
    return out;
}

bool isWord (juce::juce_wchar c) { return juce::CharacterFunctions::isLetterOrDigit (c) || c == '.' || c == '_'; }

//==============================================================================
/** Reads the text in order, a statement at a time. Offsets are in characters. */
class Reader
{
public:
    explicit Reader (Sheet& s) : sheet (s), chars (s.text.toUTF32(), (size_t) s.text.length()) {}

    void run()
    {
        while (skipToStatement())
            statement();
        sheet.open = (int) blocks.size();
        sheet.inside = prefix();
        if (! blocks.empty())
            bad ("A { is never closed", blocks.back().line);
    }

private:
    struct Block { juce::String prefix, panel, when; int line; };
    Sheet& sheet;
    std::basic_string_view<juce::CharPointer_UTF32::CharType> chars;
    size_t at = 0;
    int line = 1;
    std::vector<Block> blocks;

    void bad (const juce::String& text, int onLine = 0) { sheet.problems.push_back ({ onLine > 0 ? onLine : line, text }); }
    bool comment() const { return at + 1 < chars.size() && chars[at] == '/' && chars[at + 1] == '/'; }
    void toLineEnd() { while (at < chars.size() && chars[at] != '\n') ++at; }

    bool skipToStatement()
    {
        while (at < chars.size())
        {
            if (comment())
                toLineEnd();
            else if (chars[at] == '\n')
            {
                ++line;
                ++at;
            }
            else if (juce::CharacterFunctions::isWhitespace ((juce::juce_wchar) chars[at]) || chars[at] == 0xfeff)
                ++at;
            else
                return true;
        }
        return false;
    }

    void statement()
    {
        if (chars[at] == '}')
        {
            ++at;
            if (blocks.empty()) bad ("This } closes nothing");
            else                blocks.pop_back();
            return;
        }
        // To the end of the line, a comment, or a brace outside quotes.
        const auto start = at;
        for (bool quoted = false; at < chars.size() && chars[at] != '\n'; ++at)
        {
            if (chars[at] == '"')
                quoted = ! quoted;
            if (! quoted && (chars[at] == '{' || chars[at] == '}' || comment()))
                break;
        }
        auto end = at;
        while (end > start && juce::CharacterFunctions::isWhitespace ((juce::juce_wchar) chars[end - 1]))
            --end;
        if (end - start > longestLine)
            return bad ("This line is too long: " + juce::String (longestLine) + " characters at most");
        const juce::String text (juce::CharPointer_UTF32 (chars.data() + start), end - start);
        if (at < chars.size() && chars[at] == '{')
        {
            ++at;
            open (text);
        }
        else if (text.startsWith ("let ") || text.startsWith ("theme ") || text.startsWith ("by ")
                 || text.startsWith ("version ") || text.startsWith ("licence "))
            declaration (text, (int) start);
        else
            setting (text, (int) start, (int) end);
    }

    void open (const juce::String& text)
    {
        Block b { {}, {}, {}, line };
        if (text.startsWith ("in "))
        {
            b.panel = text.substring (3).removeCharacters (" ");   // "tracks,notes"
            juce::StringArray keys;
            for (const auto& p : panels())
                keys.add (p.key);
            for (const auto& name : juce::StringArray::fromTokens (b.panel + (b.panel.isEmpty() ? " " : ""), ",", {}))
                if (name.trim().isEmpty())
                    bad ("\"in\" needs a panel: in mixer { }, or several with commas between them");
                else if (! keys.contains (name))
                    bad ("There is no panel called \"" + name + "\"" + hint (name, keys));
        }
        else if (text.startsWith ("when "))
        {
            b.when = text.substring (5).trim();
            if (b.when != "dark" && b.when != "light")
                bad ("\"when\" takes dark or light");
        }
        else
        {
            b.prefix = text + ".";
            const auto whole = prefix() + b.prefix;
            if (std::none_of (rows().begin(), rows().end(), [&] (const Row& r) { return r.key.startsWith (whole); }))
            {
                juce::StringArray keys;
                for (const auto& t : things())
                    keys.add (t.key);
                bad ("Nothing is called \"" + text + "\"" + hint (text, keys));
            }
        }
        if (text == "in" || (text.startsWith ("in ") && b.panel.isEmpty()))
            b.panel = "?";   // nowhere, not everywhere
        blocks.push_back (b);
    }

    juce::String prefix() const
    {
        juce::String out;
        for (const auto& b : blocks)
            out += b.prefix;
        return out;
    }

    juce::String first (juce::String Block::* member) const
    {
        for (const auto& b : blocks)
            if ((b.*member).isNotEmpty())
                return b.*member;
        return {};
    }

    static juce::String quotedAfter (const juce::String& text, const juce::String& word)
    {
        const auto i = text.indexOf (word);
        return i < 0 ? juce::String() : text.substring (i).fromFirstOccurrenceOf ("\"", false, false).upToFirstOccurrenceOf ("\"", false, false);
    }

    void declaration (const juce::String& text, int start)
    {
        if (text.startsWith ("theme "))
        {
            sheet.name = quotedAfter (text, "theme");
            const auto rest = text.fromFirstOccurrenceOf ("\"", false, false).fromFirstOccurrenceOf ("\"", false, false).trim();
            if (rest.startsWith ("from"))
                sheet.from = rest.substring (4).trim().unquoted();
            if (sheet.name.isEmpty())
                bad ("A theme's name goes in quotes: theme \"Night Bus\"");
            return;
        }
        if (! text.startsWith ("let "))
        {
            sheet.by = text.startsWith ("by ") ? quotedAfter (text, "by") : sheet.by;
            if (const auto l = quotedAfter (text, "licence"); l.isNotEmpty())
                sheet.licence = l;
            if (text.contains ("version "))
                sheet.version = text.fromFirstOccurrenceOf ("version ", false, false).trim().upToFirstOccurrenceOf (" ", false, false);
            return;
        }
        Name n;
        n.line = line;
        const auto equals = text.indexOfChar ('=');
        n.name = text.substring (4, equals < 0 ? text.length() : equals).trim();
        if (equals < 0 || n.name.isEmpty() || ! n.name.containsOnly ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_"))
            return bad ("A name is written: let rain = #5B8CFF");
        if (isTaken (n.name))
            return bad ("\"" + n.name + "\" is already the name of a setting; pick another");
        if (! blocks.empty())
            return bad ("A name is the same everywhere: put this line outside the { }");
        auto from = equals + 1, to = text.length();
        if (const auto control = text.indexOf (" control "); control > 0)
        {
            to = control;
            n.label = quotedAfter (text, " control ");
            const auto range = text.fromLastOccurrenceOf ("\"", false, false).trim();
            n.low = range.upToFirstOccurrenceOf ("..", false, false).trim();
            n.high = range.fromFirstOccurrenceOf ("..", false, false).trim();
            if (n.label.isEmpty() || n.low.isEmpty() || n.high.isEmpty())
                bad ("A slider is written: control \"Heat\" 0%..100%");
        }
        while (from < to && text[from] == ' ') ++from;
        while (to > from && text[to - 1] == ' ') --to;
        n.value = text.substring (from, to);
        n.start = start + from;
        n.end = start + to;
        sheet.names.push_back (n);
    }

    void setting (const juce::String& text, int start, int end)
    {
        const auto colon = text.indexOfChar (':');
        if (colon <= 0)
            return bad ("This line isn't \"name: value\"");
        const auto key = prefix() + text.substring (0, colon).trim();
        // Settings a theme from before 2026-12-29 can hold, and that draw nothing now: a selection's glow blurred it.
        static const juce::StringArray gone { "selection.glow", "range.glow", "adjusted.glow", "pitch.line.glow", "lane.dot.glow", "changed.glow" };
        if (gone.contains (key))
            return;
        if (findRow (key) == nullptr)
            return bad ("There is no setting called \"" + key + "\"" + hint (key, allKeys()));
        auto from = colon + 1;
        while (from < text.length() && text[from] == ' ')
            ++from;
        if (from >= text.length())
            return bad ("\"" + key + "\" has no value");
        const auto where = first (&Block::panel);
        auto in = juce::StringArray::fromTokens (where, ",", {});
        in.removeEmptyStrings();
        in.removeDuplicates (false);
        if (where.isEmpty())
            in.add ({});
        for (const auto& panel : in)
            sheet.lines.push_back ({ line, key, text.substring (from), panel, first (&Block::when), start, start + from, end, in.size() > 1 });
    }
};
} // namespace

const Name* Sheet::findName (const juce::String& n) const
{
    for (auto candidate = names.rbegin(); candidate != names.rend(); ++candidate)   // the later of two wins
        if (candidate->name == n)
            return &*candidate;
    return nullptr;
}

bool Sheet::hasWhen (const juce::String& mode) const
{
    return std::any_of (lines.begin(), lines.end(), [&] (const Line& l) { return l.when == mode; });
}

Sheet read (const juce::String& text)
{
    Sheet s;
    s.text = text;
    Reader (s).run();
    return s;
}

//==============================================================================
namespace
{
/** The line in `s` that decides this setting there: one for this mode before one for both, the later of two. */
const Line* ownLine (const Sheet& s, const juce::String& key, const juce::String& panel, const juce::String& mode)
{
    for (const auto& when : { mode, juce::String() })
        for (auto l = s.lines.rbegin(); l != s.lines.rend(); ++l)
            if (l->key == key && l->panel == panel && l->when == when)
                return &*l;
    return nullptr;
}

/** `text` with a line at the end, outside any block, whatever was left open. */
juce::String added (const juce::String& text, const Sheet& s, const juce::String& panels, const juce::String& when, const juce::String& line)
{
    auto out = text + (text.isEmpty() || text.endsWithChar ('\n') ? "" : "\n") + juce::String::repeatedString ("}\n", s.open);
    auto block = panels.isEmpty() ? line : "in " + panels + " { " + line + " }";
    if (when.isNotEmpty())
        block = "when " + when + " { " + block + " }";
    return out + block + "\n";
}

/** `text` without these characters, nor the block or the line of text they leave with nothing in it. */
juce::String cut (const juce::String& text, int from, int to)
{
    auto before = text.substring (0, from), after = text.substring (to);
    while (before.trimEnd().endsWithChar ('{') && ! before.fromLastOccurrenceOf ("\n", false, false).trim().isEmpty() && after.trimStart().startsWithChar ('}')
           && ! after.upToFirstOccurrenceOf ("}", false, false).containsChar ('\n'))
    {
        const auto opening = before.trimEnd().dropLastCharacters (1);
        const auto start = std::max ({ opening.lastIndexOfChar ('\n'), opening.lastIndexOfChar ('{'), opening.lastIndexOfChar ('}') }) + 1;
        before = opening.substring (0, start);
        after = after.trimStart().substring (1);
    }
    const auto rest = after.upToFirstOccurrenceOf ("\n", false, false).trim();
    const auto lineStart = before.lastIndexOfChar ('\n') + 1;
    if (before.substring (lineStart).trim().isEmpty() && (rest.isEmpty() || rest.startsWith ("//")))   // its own comment goes too
        return before.substring (0, lineStart) + after.fromFirstOccurrenceOf ("\n", false, false);
    return before + after;
}
} // namespace

juce::String withLine (const juce::String& text, const juce::String& key, const juce::String& panel, const juce::String& value, const juce::String& mode)
{
    const auto s = read (text);
    const auto* l = ownLine (s, key, panel, mode);
    if (l != nullptr && ! l->shared)
        return text.substring (0, l->start) + value + text.substring (l->end);
    return added (text, s, panel, l != nullptr ? l->when : juce::String(), key + ": " + value);
}

juce::String withoutLine (const juce::String& text, const juce::String& key, const juce::String& panel, const juce::String& mode)
{
    auto out = text;
    for (;;)
    {
        const auto s = read (out);
        const auto* l = ownLine (s, key, panel, mode);
        if (l == nullptr)
            return out;
        juce::StringArray others;
        for (const auto& o : s.lines)
            if (l->shared && o.first == l->first && o.panel != panel)
                others.add (o.panel);
        const auto kept = *l;
        out = cut (out, kept.first, kept.end);
        if (! others.isEmpty())
            out = added (out, read (out), others.joinIntoString (", "), kept.when, key + ": " + kept.value);
    }
}

juce::String withName (const juce::String& text, const juce::String& name, const juce::String& value)
{
    const auto s = read (text);
    if (const auto* n = s.findName (name))
        return text.substring (0, n->start) + value + text.substring (n->end);
    return added (text, s, {}, {}, "let " + name + " = " + value);
}

juce::String withoutName (const juce::String& text, const juce::String& name)
{
    auto lines = juce::StringArray::fromLines (text);
    const auto s = read (text);
    for (auto n = s.names.rbegin(); n != s.names.rend(); ++n)
        if (n->name == name)
            lines.remove (n->line - 1);
    return lines.joinIntoString ("\n");
}

//==============================================================================
namespace
{
juce::Colour mixed (juce::Colour a, juce::Colour b, double t)
{
    const auto f = [t] (float x, float y) { return x + (y - x) * (float) t; };
    return juce::Colour::fromFloatRGBA (f (a.getFloatRed(), b.getFloatRed()), f (a.getFloatGreen(), b.getFloatGreen()),
                                        f (a.getFloatBlue(), b.getFloatBlue()), f (a.getFloatAlpha(), b.getFloatAlpha()));
}

/** The other mode's grey: near-neutral colours have their lightness turned over, hue kept. */
juce::Colour turned (juce::Colour c, double alpha)
{
    const auto high = std::max ({ c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue() });
    const auto low = std::min ({ c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue() });
    if (high - low > 0.15f || c.getFloatAlpha() * alpha < 0.5)
        return c;
    const auto k = 1.0f - (high + low);
    const auto f = [k] (float v) { return juce::jlimit (0.0f, 1.0f, v + k); };
    return juce::Colour::fromFloatRGBA (f (c.getFloatRed()), f (c.getFloatGreen()), f (c.getFloatBlue()), c.getFloatAlpha());
}

Value number (double n) { Value v; v.kind = Value::Kind::number; v.number = n; return v; }
Value colour (juce::Colour c, const juce::String& expression = {}) { Value v; v.kind = Value::Kind::colour; v.colour = c; v.text = expression; return v; }

juce::String trimmed (double n, int places)
{
    auto t = juce::String (n, places);
    if (t.containsChar ('.'))
        t = t.trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
    return t == "-0" ? "0" : t;
}
} // namespace

juce::String amount (juce::Colour c)
{
    const auto whole = juce::roundToInt (c.getFloatAlpha() * 100.0f);
    return std::abs (whole * 2.55 - c.getAlpha()) < 0.75 ? juce::String (whole) + "%" : trimmed (c.getFloatAlpha() * 100.0, 1) + "%";
}

juce::String written (juce::Colour c)
{
    return "#" + juce::String::toHexString ((int) (c.getARGB() & 0xffffff)).paddedLeft ('0', 6).toUpperCase()
           + (c.isOpaque() ? juce::String() : "@" + amount (c));
}

juce::String written (const Value& v, Type type)
{
    using K = Value::Kind;
    const auto percent = [] (double n) { return trimmed (n * 100.0, 1) + "%"; };
    const auto list = [&] (const std::vector<Value>& items)
    {
        juce::StringArray parts;
        for (const auto& i : items)
            parts.add (written (i, type));
        return parts.joinIntoString (", ");
    };
    switch (v.kind)
    {
        case K::number:   return type == Type::percent ? percent (v.number) : v.number >= 999 ? "round" : v.nested ? "nest(corners)" : trimmed (v.number, 2);
        case K::colour:   return v.text.isNotEmpty() ? v.text : written (v.colour);
        case K::word:     return v.text;
        case K::text:     return "\"" + v.text + "\"";
        case K::list:     return list (v.items);
        case K::gradient: return "gradient(" + trimmed (v.x, 1) + ", " + list (v.items) + ")";
        case K::radial:   return "radial(" + percent (v.x) + ", " + percent (v.y) + ", " + list (v.items) + ")";
        case K::light:    return "light(" + percent (v.x) + ", " + percent (v.y) + ", " + percent (v.size) + ", " + list (v.items) + ")";
        case K::mark:     return "mark(\"" + v.text + "\")";
    }
    return {};
}

//==============================================================================
/** Works out one value: + - * /, brackets, @, functions and names. */
class Evaluator
{
public:
    Evaluator (const juce::String& s, const Look& l, const juce::String& p, int sheetIndex)
        : source (s), look (l), panel (p), turning (sheetIndex >= 0 && l.turned[(size_t) sheetIndex]),
          marksIn (sheetIndex >= 0 ? l.sheets[(size_t) sheetIndex].marksIn : juce::String()) {}

    Value run()
    {
        auto v = sum();
        if (peek() == ',')
        {
            Value list;
            list.kind = K::list;
            list.items.push_back (v);
            while (take (','))
                list.items.push_back (sum());
            for (const auto& i : list.items)
                if (i.kind == K::list)
                    throw Wrong { "A list can't hold another list" };
            v = list;
        }
        if (peek() != 0)
            throw Wrong { "\"" + source.substring (at).trim() + "\" isn't expected here" };
        return v;
    }

    bool turning;   // greys written in this value are for the other mode (off for track colours)

private:
    using K = Value::Kind;
    const juce::String source;
    const Look& look;
    const juce::String panel;
    const juce::String marksIn;
    int at = 0;

    juce::juce_wchar peek()
    {
        while (at < source.length() && juce::CharacterFunctions::isWhitespace (source[at]))
            ++at;
        return at < source.length() ? source[at] : 0;
    }
    bool take (juce::juce_wchar c)
    {
        if (peek() != c)
            return false;
        ++at;
        return true;
    }
    void close() { if (! take (')')) throw Wrong { "A ) is missing" }; }

    static double num (const Value& v, const char* what)
    {
        if (v.kind != K::number)
            throw Wrong { juce::String (what) + " needs numbers" };
        return v.number;
    }

    /** Past what a number holds, the next sum isn't a number at all, and that passes every range check. */
    static Value finite (double n)
    {
        if (! std::isfinite (n))
            throw Wrong { "This number is too big" };
        return number (n);
    }

    Value sum()
    {
        auto v = product();
        for (;;)
        {
            if (take ('+'))      v = finite (num (v, "+") + num (product(), "+"));
            else if (take ('-')) v = finite (num (v, "-") - num (product(), "-"));
            else                 return v;
        }
    }

    Value product()
    {
        auto v = factor();
        for (;;)
        {
            if (take ('*'))
                v = finite (num (v, "*") * num (factor(), "*"));
            else if (take ('/'))
            {
                const auto by = num (factor(), "/");
                if (by == 0.0)
                    throw Wrong { "Nothing can be divided by 0" };
                v = finite (num (v, "/") / by);
            }
            else
                return v;
        }
    }

    Value factor()
    {
        auto v = atom();
        while (take ('@'))
        {
            const auto k = num (atom(), "@");
            if (v.kind != K::colour)
                throw Wrong { "@ fades a colour, and this isn't one" };
            v = colour (v.colour.withAlpha (juce::jlimit (0.0f, 1.0f, v.colour.getFloatAlpha() * (float) k)),
                        v.text.isNotEmpty() ? v.text + "@" + trimmed (k * 100.0, 2) + "%" : juce::String());
        }
        return v;
    }

    double readNumber()
    {
        const auto start = at;
        while (at < source.length() && (juce::CharacterFunctions::isDigit (source[at]) || (source[at] == '.' && source[at + 1] != '.')))
            ++at;
        const auto n = finite (source.substring (start, at).getDoubleValue()).number;
        if (at < source.length() && source[at] == '%')
        {
            ++at;
            return n / 100.0;
        }
        if (source.substring (at, at + 2) == "px")
            at += 2;
        return n;
    }

    Value atom()
    {
        // A file can come from anyone: brackets and names inside each other stop here, not at the end of the stack.
        const juce::ScopedValueSetter<int> deeper (look.depth, look.depth + 1);
        if (look.depth > 60)
            throw Wrong { "Too many brackets or names inside each other" };
        const auto c = peek();
        if (c == 0)
            throw Wrong { "The value stops too early" };
        if (take ('('))
        {
            const auto v = sum();
            close();
            return v;
        }
        if (take ('-'))
            return number (-num (atom(), "-"));
        if (juce::CharacterFunctions::isDigit (c) || c == '.')
            return number (readNumber());
        if (take ('"'))
        {
            const auto end = source.indexOfChar (at, '"');
            if (end < 0)
                throw Wrong { "A \" is missing" };
            Value v;
            v.kind = K::text;
            v.text = source.substring (at, end);
            at = end + 1;
            return v;
        }
        if (c == '#')
            return hex();
        if (! juce::CharacterFunctions::isLetter (c))
            throw Wrong { "\"" + juce::String::charToString (c) + "\" isn't expected here" };
        const auto start = at;
        while (at < source.length() && isWord (source[at]))
            ++at;
        const auto word = source.substring (start, at);
        return take ('(') ? call (word) : look.name (word, panel);
    }

    Value hex()
    {
        const auto start = at++;
        while (at < source.length() && juce::CharacterFunctions::getHexDigitValue (source[at]) >= 0)
            ++at;
        auto digits = source.substring (start + 1, at);
        if (digits.length() == 3)
            digits = juce::String::repeatedString (digits.substring (0, 1), 2) + juce::String::repeatedString (digits.substring (1, 2), 2)
                     + juce::String::repeatedString (digits.substring (2, 3), 2);
        if (digits.length() != 6 && digits.length() != 8)
            throw Wrong { "\"" + source.substring (start, at) + "\" isn't a colour, such as #3FC1C9" };
        const auto alpha = digits.length() == 8 ? digits.substring (6).getHexValue32() / 255.0f : 1.0f;
        auto c = juce::Colour ((juce::uint32) digits.substring (0, 6).getHexValue32() | 0xff000000u).withAlpha (alpha);
        if (turning)
        {
            // How see-through it ends up counts: a faint line stays as it is.
            const auto here = at;
            auto k = 1.0;
            if (take ('@') && juce::CharacterFunctions::isDigit (peek()))
                k = readNumber();
            at = here;
            c = turned (c, k);
        }
        return colour (c);
    }

    /** What a colour worked out from `backdrop` is written as. */
    static juce::String expression (const Value& v) { if (v.text.length() > 1000) throw Wrong { "This colour is mixed too many times" }; return v.text.isNotEmpty() ? v.text : written (v.colour); }

    static Value mix (const Value& a, const Value& b, double t)
    {
        if (a.kind != K::colour || b.kind != K::colour)
            throw Wrong { "mix needs two colours and an amount: mix(accent, #000000, 30%)" };
        if (t < 0.0 || t > 1.0)
            throw Wrong { "mix's amount goes from 0% to 100%" };
        const auto behind = a.text.isNotEmpty() || b.text.isNotEmpty();
        return colour (mixed (a.colour, b.colour, t),
                       behind ? "mix(" + expression (a) + ", " + expression (b) + ", " + trimmed (t * 100.0, 2) + "%)" : juce::String());
    }

    Value call (const juce::String& f)
    {
        std::vector<Value> args;
        // A colour mixed into another is an amount of light or dark, not a grey of the theme's: it stays.
        const juce::ScopedValueSetter<bool> keep (turning, turning && f != "mix");
        if (! take (')'))
        {
            do
                args.push_back (sum());
            while (take (','));
            close();
        }
        const auto need = [&] (size_t n, const char* how)
        {
            if (args.size() != n)
                throw Wrong { juce::String (f) + " is written " + how };
        };
        const auto colours = [&] (size_t from)
        {
            for (auto i = from; i < args.size(); ++i)
                if (args[i].kind != K::colour)
                    throw Wrong { f + " needs colours" };
            return std::vector<Value> (args.begin() + (std::ptrdiff_t) from, args.end());
        };
        Value v;
        if (f == "mix")
        {
            need (3, "mix(accent, #000000, 30%)");
            return mix (args[0], args[1], num (args[2], "mix"));
        }
        if (f == "lighter" || f == "darker")
        {
            need (2, f == "lighter" ? "lighter(accent, 10%)" : "darker(accent, 10%)");
            const auto to = (f == "lighter" ? juce::Colours::white : juce::Colours::black).withAlpha (args[0].colour.getAlpha());
            return mix (args[0], colour (to), num (args[1], "The amount"));
        }
        if (f == "readable")
        {
            need (1, "readable(accent)");
            colours (0);
            return colour (textOn (juce::Colour (0xff101114), args[0].colour));
        }
        if (f == "min" || f == "max")
        {
            need (2, "min(4, corners)");
            const auto a = num (args[0], "min and max"), b = num (args[1], "min and max");
            return number (f == "min" ? std::min (a, b) : std::max (a, b));
        }
        if (f == "nest")
        {
            need (1, "nest(corners)");
            const auto r = num (args[0], "nest");
            v = number (r <= 0 ? 0 : std::max (3.0, r - 8.0));
            v.nested = true;
            return v;
        }
        if (f == "gradient")
        {
            if (args.size() < 3)
                throw Wrong { "gradient is written gradient(180, #FFFFFF, #000000)" };
            v.x = num (args[0], "gradient's angle");
            v.items = colours (1);
            v.kind = K::gradient;
            return v;
        }
        if (f == "radial")
        {
            if (args.size() < 4)
                throw Wrong { "radial is written radial(35%, 30%, #FFFFFF, #000000)" };
            v.x = num (args[0], "radial's place");
            v.y = num (args[1], "radial's place");
            v.items = colours (2);
            v.kind = K::radial;
            return v;
        }
        if (f == "light")
        {
            need (4, "light(20%, 30%, 50%, accent)");
            v.x = num (args[0], "light's place");
            v.y = num (args[1], "light's place");
            v.size = num (args[2], "light's size");
            v.items = colours (3);
            v.kind = K::light;
            return v;
        }
        if (f == "spread")
        {
            need (5, "spread(0, 300, 75%, 60%, 8)");
            const auto count = juce::jlimit (2, 24, juce::roundToInt (num (args[4], "spread")));
            v.kind = K::list;
            for (int i = 0; i < count; ++i)
                v.items.push_back (colour (juce::Colour::fromHSL (
                    (float) std::fmod (num (args[0], "spread") + num (args[1], "spread") * i / (count - 1) + 720.0, 360.0) / 360.0f,
                    (float) num (args[2], "spread"), (float) num (args[3], "spread"), 1.0f)));
            return v;
        }
        if (f == "mark")
        {
            need (1, "mark(\"corner.svg\")");
            if (args[0].kind != K::text)
                throw Wrong { "mark is written mark(\"corner.svg\")" };
            v.kind = K::mark;
            v.text = marksIn.isEmpty() ? args[0].text : marksIn + portableName (args[0].text.replaceCharacter ('\\', '/').fromLastOccurrenceOf ("/", false, false));
            return v;
        }
        throw Wrong { "There is no \"" + f + "()\"" + hint (f, functions()) };
    }
};

//==============================================================================
namespace
{
juce::StringArray choicesOf (const Setting& s) { return juce::StringArray::fromTokens (s.choices, "|", {}); }

/** Whether any setting has this word as a choice. */
bool isChoice (const juce::String& word)
{
    static const auto all = []
    {
        std::set<juce::String> out;
        for (const auto& r : rows())
            if (r.setting->choices != nullptr)
                for (const auto& c : choicesOf (*r.setting))
                    out.insert (c);
        return out;
    }();
    return all.contains (word);
}

/** Throws what's wrong with a value for this setting, in plain words. */
void check (const Setting& s, const Value& v, const juce::StringArray& colourNames)
{
    using K = Value::Kind;
    const auto label = juce::String (s.label);
    const auto notColour = [&]
    {
        throw Wrong { v.kind == K::word ? "There is no colour called \"" + v.text + "\"" + hint (v.text, colourNames)
                                        : label + " needs a colour, such as #3FC1C9" };
    };
    const auto allOf = [&] (std::initializer_list<K> kinds)
    {
        return std::all_of (v.items.begin(), v.items.end(), [&] (const Value& i) { return std::find (kinds.begin(), kinds.end(), i.kind) != kinds.end(); });
    };
    const auto isNone = v.kind == K::word && v.text == "none";
    switch (s.type)
    {
        case Type::colour:
            if (v.kind != K::colour && ! isNone && ! (v.kind == K::word && v.text == "auto"))
                notColour();
            break;
        case Type::line:
            if (v.kind != K::colour && ! (v.kind == K::word && (v.text == "auto" || v.text == "dark" || v.text == "light")))
                notColour();
            break;
        case Type::fill:
            if (v.kind == K::list)
            {
                if (v.items[0].kind == K::colour && std::all_of (v.items.begin() + 1, v.items.end(), [] (const Value& i) { return i.kind == K::light; }))
                    break;
                throw Wrong { label + " is one colour, a gradient, or a colour with lights on it" };
            }
            if (juce::String (s.key) == "background.gradient")
            {
                if (v.kind == K::gradient || isNone)
                    break;
                throw Wrong { label + " needs a gradient, such as gradient(160, #EEEFF2, #D8DAE0), or none" };
            }
            if (v.kind != K::colour && v.kind != K::gradient && v.kind != K::radial && ! isNone)
                notColour();
            break;
        case Type::colours:
            if (v.kind != K::colour && ! (v.kind == K::list && allOf ({ K::colour })))
                throw Wrong { label + " needs colours, with commas between them" };
            break;
        case Type::lights:
            if (v.kind != K::light && ! isNone && ! (v.kind == K::list && allOf ({ K::light })))
                throw Wrong { label + " needs lights: light(20%, 30%, 50%, accent), or none" };
            break;
        case Type::number:
        case Type::percent:
        case Type::corner:
        {
            const auto pc = s.type == Type::percent;
            if (s.type == Type::corner && v.kind == K::word && v.text == "round")
                break;
            if (v.kind != K::number)
                throw Wrong { label + " needs a number" + (v.kind == K::word ? ", and \"" + v.text + "\" isn't one" : juce::String()) };
            if (v.number < s.min - 0.0001 || v.number > s.max + 0.0001)
                throw Wrong { label + " goes from " + trimmed (s.min * (pc ? 100 : 1), 1) + (pc ? "%" : "")
                              + " to " + trimmed (s.max * (pc ? 100 : 1), 1) + (pc ? "%" : "") };
            break;
        }
        case Type::choice:
        case Type::marks:
            if (! (v.kind == K::word && choicesOf (s).contains (v.text)) && ! (s.type == Type::marks && v.kind == K::mark))
                throw Wrong { label + " is one of: " + choicesOf (s).joinIntoString (", ") };
            break;
        case Type::yesNo:
            if (v.kind != K::word || (v.text != "yes" && v.text != "no"))
                throw Wrong { label + " is yes or no" };
            break;
        case Type::font:
        case Type::text:
            if (v.kind != K::text && ! (v.kind == K::word && v.text == "auto"))
                throw Wrong { label + " needs a name in quotes" };
            break;
    }
}

juce::String at (const juce::String& panel, const juce::String& key) { return panel + ">" + key; }
} // namespace

Look::Look (std::vector<Sheet> s, bool systemIsDark) : sheets (std::move (s)), found (sheets.size())
{
    // The mode first: the last line that sets it. A theme without it for that mode has its greys turned over.
    juce::String mode = "dark", own = "dark";
    size_t setter = 0;
    for (size_t i = 0; i < sheets.size(); ++i)
        for (const auto& l : sheets[i].lines)
            if (l.key == "mode" && l.panel.isEmpty() && l.when.isEmpty() && juce::StringArray { "dark", "light", "system" }.contains (l.value))
            {
                mode = l.value;
                if (! sheets[i].mine)
                {
                    own = mode;
                    setter = i;
                }
            }
    dark = mode == "system" ? systemIsDark : mode != "light";
    mode = dark ? "dark" : "light";
    auto flip = mode != own && own != "system";
    for (auto i = setter; i < sheets.size() && flip; ++i)
        if (! sheets[i].mine && sheets[i].hasWhen (mode))
            flip = false;
    // A theme on top of one made for both modes, that says nothing of this one, is turned by itself.
    for (size_t i = 0; i < sheets.size(); ++i)
        turned.push_back (! sheets[i].mine && (flip || (i > setter && mode != own && own != "system" && ! sheets[i].hasWhen (mode))));
    const auto lines = flip ? own : mode;   // turned over, a theme's own mode is the one its lines are for

    for (size_t i = 0; i < sheets.size(); ++i)
    {
        auto& layer = sheets[i].mine ? mine : theme;
        for (const auto& when : { juce::String(), sheets[i].mine ? mode : lines })
            for (const auto& l : sheets[i].lines)
                if (l.when == when)
                    layer[at (l.panel, l.key)] = { &l, (int) i };
        for (const auto& n : sheets[i].names)
            names[n.name] = { &n, (int) i };
    }
}

bool Look::isNative() const
{
    for (size_t i = sheets.size(); i-- > 0;)
        if (! sheets[i].mine)
            return ! turned[i];
    return true;
}

juce::String Look::name() const
{
    for (auto s = sheets.rbegin(); s != sheets.rend(); ++s)
        if (s->name.isNotEmpty())
            return s->name;
    return {};
}

void Look::add (int sheet, int line, const juce::String& text) const
{
    auto& list = found[(size_t) sheet];
    if (std::none_of (list.begin(), list.end(), [&] (const Problem& p) { return p.line == line && p.text == text; }))
        list.push_back ({ line, text });
}

Value Look::name (const juce::String& word, const juce::String& panel) const
{
    if (const auto n = names.find (word); n != names.end())
    {
        const Asked id { n->second.first, panel };
        if (const auto done = memo.find (id); done != memo.end() && done->second.has_value())
            return *done->second;
        if (const auto known = failed.find (id); known != failed.end())
            throw Wrong { known->second };
        if (! busy.insert (id).second)
            throw Wrong { "This value is worked out from itself" };
        const juce::ScopeGuard free { [&] { busy.erase (id); } };
        // A theme's name you've given a value that can't be read keeps the theme's.
        const auto [line, from] = n->second;
        try
        {
            const auto v = Evaluator (line->value, *this, panel, from).run();
            if (v.kind == Value::Kind::word && ! isTaken (v.text) && ! isChoice (v.text))
                throw Wrong { "There is no colour called \"" + v.text + "\"" };
            memo[id] = v;
            return v;
        }
        catch (const Wrong& w)
        {
            add (from, line->line, w.text);
            for (int i = from; --i >= 0;)
                if (const auto* older = sheets[(size_t) i].findName (word))
                    try
                    {
                        const auto v = Evaluator (older->value, *this, panel, i).run();
                        memo[id] = v;
                        return v;
                    }
                    catch (const Wrong& also)
                    {
                        failed[id] = also.text;
                        throw;
                    }
            failed[id] = w.text;
            throw;
        }
    }
    if (word == "backdrop")
        return colour (window ("background", panel).value_or (Value()).colour, "backdrop");
    if (word == "inset")
    {
        const auto spacing = window ("spacing").value_or (Value()).text;
        return number (spacing == "compact" ? 6.0 : spacing == "roomy" ? 10.0 : 8.0);
    }
    if (const auto* row = findRow (word))
    {
        const auto v = row->thing != nullptr ? get (*row, panel) : window (word, panel);
        if (v.has_value())
            return *v;
    }
    if (word == "transparent")
        return colour (juce::Colours::transparentBlack);
    Value v;   // a plain word: a choice, or something that isn't a name, which the setting's check says
    v.text = word;
    return v;
}

std::optional<Value> Look::evaluate (const Entry& e, const juce::String& panel) const
{
    const Asked id { e.line, panel };
    if (const auto done = memo.find (id); done != memo.end())
        return done->second;
    std::optional<Value> out;
    if (! busy.insert (id).second)
        throw Wrong { "This value is worked out from itself" };
    const juce::ScopeGuard free { [&] { busy.erase (id); } };
    try
    {
        const auto* row = findRow (e.line->key);
        Evaluator evaluator (e.line->value, *this, panel, e.sheet);
        // Track colours, piano keys, and what an edge is lit or shaded with, are the same in both modes.
        if (row->setting->type == Type::colours || e.line->key == "keys.white" || e.line->key == "keys.black"
            || juce::String (row->setting->key).startsWith ("edge."))
            evaluator.turning = false;
        auto v = evaluator.run();
        juce::StringArray colourNames { "accent", "background", "text.color", "text.quiet", "backdrop" };
        for (const auto& n : names)
            colourNames.add (n.first);
        check (*row->setting, v, colourNames);
        if (v.kind == Value::Kind::word && v.text == "round")
            v = number (999);
        out = v;
    }
    catch (const Wrong& w)
    {
        add (e.sheet, e.line->line, w.text);
    }
    memo[id] = out;
    return out;
}

std::optional<Value> Look::readKeys (const juce::StringArray& keys, const juce::String& panel) const
{
    for (const auto* layer : { &mine, &theme })
        for (const auto& key : keys)
            if (const auto entry = layer->find (key); entry != layer->end())
                if (auto v = evaluate (entry->second, panel))
                    return v;
    return std::nullopt;
}

std::optional<Value> Look::window (const juce::String& key, const juce::String& panel) const
{
    juce::StringArray keys;
    if (panel.isNotEmpty())
        keys.add (at (panel, key));
    keys.add (at ({}, key));
    return readKeys (keys, panel);
}

namespace
{
/** What a thing follows, itself first. A button that's on follows "on" before its own kind. */
std::vector<const Thing*> chainOf (const Thing& thing, bool on)
{
    std::vector<const Thing*> out;
    if (on)
        if (const auto* lit = findThing ("button.on"))
            out.push_back (lit);
    for (const auto* t = &thing; t != nullptr; t = t->parent != nullptr ? findThing (t->parent) : nullptr)
        out.push_back (t);
    return out;
}
} // namespace

std::optional<Value> Look::get (const Thing& thing, const juce::String& setting, const juce::String& panel, bool on) const
{
    juce::StringArray keys;
    for (const auto* t : chainOf (thing, on))
    {
        const auto key = juce::String (t->key) + "." + setting;
        if (findRow (key) == nullptr)
            continue;
        if (panel.isNotEmpty())
            keys.add (at (panel, key));
        keys.add (at ({}, key));
    }
    return readKeys (keys, panel);
}

std::optional<Value> Look::get (const Row& row, const juce::String& panel) const
{
    return row.thing == nullptr ? window (row.key, panel) : get (*row.thing, row.setting->key, panel);
}

std::optional<Value> Look::trial (const juce::String& key, const juce::String& value, const juce::String& panel) const
{
    try
    {
        auto v = Evaluator (value, *this, panel, sheets.empty() ? -1 : (int) sheets.size() - 1).run();
        check (*findRow (key)->setting, v, {});
        return v.kind == Value::Kind::word && v.text == "round" ? number (999) : v;
    }
    catch (const Wrong&)
    {
        return std::nullopt;
    }
}

const Line* Look::lineFor (const juce::String& key, const juce::String& panel, bool mineOnly) const
{
    for (const auto* layer : { &mine, &theme })
    {
        for (const auto& where : { panel, juce::String() })
            if (const auto e = layer->find (at (where, key)); e != layer->end())
                return e->second.line;
            else if (mineOnly)
                break;
        if (mineOnly)
            return nullptr;
    }
    return nullptr;
}

bool Look::styled (const Thing& thing, const juce::String& panel) const
{
    const auto prefix = juce::String (thing.key) + ".";
    for (const auto* layer : { &mine, &theme })
        for (const auto& where : { panel, juce::String() })
            for (auto i = layer->lower_bound (at (where, prefix)); i != layer->end() && i->first.startsWith (at (where, prefix)); ++i)
                if (const auto* row = findRow (i->second.line->key); row != nullptr && row->thing == &thing)
                    return true;
    return false;
}

Found find (const Look& look, const juce::String& typed)
{
    Found out;
    const auto words = juce::StringArray::fromTokens (typed.toLowerCase(), " ", {});
    const auto all = [&] (const juce::String& text) { return std::all_of (words.begin(), words.end(), [&] (auto& w) { return text.containsIgnoreCase (w); }); };
    const auto any = [&] (const juce::String& text) { return std::any_of (words.begin(), words.end(), [&] (auto& w) { return w.isNotEmpty() && text.containsIgnoreCase (w); }); };
    if (typed.trim().isEmpty())
        return out;

    for (const auto& t : things())
        if (! t.code && all (juce::String (t.label) + " " + t.words))
            out.things.push_back (&t);

    std::vector<const Row*> named, others;
    for (const auto& r : rows())
    {
        const auto thing = r.thing != nullptr ? juce::String (r.thing->label) + " " : juce::String();
        const auto own = juce::String (r.setting->label) + " " + r.setting->words;
        if (! all (thing + own + " " + r.key))
            continue;
        ++out.matches;
        const auto set = r.thing == nullptr || r.thing->parent == nullptr
                         || std::any_of (panels().begin(), panels().end(), [&] (const PanelName& p) { return look.lineFor (r.key, p.key, false) != nullptr; });
        if (set || (any (thing) && any (own)))
            (all (thing + r.setting->label) ? named : others).push_back (&r);
    }
    named.insert (named.end(), others.begin(), others.end());
    for (const auto* r : named)   // each thing's together, where its first one is
        if (std::none_of (out.rows.begin(), out.rows.end(), [&] (const Row* seen) { return seen->thing == r->thing; }))
            std::copy_if (named.begin(), named.end(), std::back_inserter (out.rows), [&] (const Row* other) { return other->thing == r->thing; });
    return out;
}

std::vector<Look::Control> Look::controls() const
{
    std::vector<Control> out;
    for (const auto& s : sheets)
        for (const auto& n : s.names)
        {
            // A name said again keeps its place, with the last label it was given.
            if (n.label.isEmpty() || std::any_of (out.begin(), out.end(), [&] (const Control& c) { return c.name.name == n.name; }))
                continue;
            const auto end = [] (const juce::String& t) { return t.getDoubleValue() / (t.endsWithChar ('%') ? 100.0 : 1.0); };
            try
            {
                const auto v = name (n.name, {});
                if (v.kind == Value::Kind::number)
                    out.push_back ({ n, juce::jlimit (end (n.low), std::max (end (n.low), end (n.high)), v.number), end (n.low), end (n.high), n.high.endsWithChar ('%') });
            }
            catch (const Wrong&) {}   // its line says so in problems()
        }
    return out;
}

std::vector<std::pair<juce::String, juce::String>> Look::namesSaid() const
{
    std::vector<std::pair<juce::String, juce::String>> out;
    for (const auto& [name, where] : names)
        out.push_back ({ name, where.first->value });
    return out;
}

std::vector<std::vector<Problem>> Look::problems() const
{
    for (const auto* layer : { &mine, &theme })
        for (const auto& [key, entry] : *layer)
            try { (void) evaluate (entry, entry.line->panel); }
            catch (const Wrong& w) { add (entry.sheet, entry.line->line, w.text); }
    for (const auto& [word, where] : names)
        try { (void) name (word, {}); }
        catch (const Wrong& w) { add (where.second, where.first->line, w.text); }
    auto out = found;
    for (size_t i = 0; i < sheets.size(); ++i)
    {
        out[i].insert (out[i].end(), sheets[i].problems.begin(), sheets[i].problems.end());
        int sliders = 0;
        for (const auto& n : sheets[i].names)
            if (n.label.isNotEmpty() && ++sliders == 5)
                out[i].push_back ({ n.line, "Adjust shows a theme's first four sliders; this is the fifth" });
        std::stable_sort (out[i].begin(), out[i].end(), [] (const Problem& a, const Problem& b) { return a.line < b.line; });
    }
    return out;
}
} // namespace wwd::look
