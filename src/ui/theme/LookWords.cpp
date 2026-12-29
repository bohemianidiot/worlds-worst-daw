#include "Look.h"

// What the code side of a look says and offers, all of it from the register (graphics.md "The code").
namespace wwd::look
{
namespace
{
bool isWord (juce::juce_wchar c) { return juce::CharacterFunctions::isLetterOrDigit (c) || c == '.' || c == '_'; }

juce::String plainName (const Row& r)
{
    return (r.thing != nullptr ? juce::String (r.thing->label) + ", " : juce::String()) + r.setting->label;
}

juce::String rangeOf (const Setting& s)
{
    using T = Type;
    const auto number = [&] (double v) { return s.type == T::percent ? juce::String (juce::roundToInt (v * 100)) + "%" : juce::String (v); };
    switch (s.type)
    {
        case T::number:
        case T::percent: return number (s.min) + " to " + number (s.max);
        case T::corner:  return number (s.min) + " to " + number (s.max) + ", or round";
        case T::choice:
        case T::marks:   return juce::StringArray::fromTokens (s.choices, "|", {}).joinIntoString (", ");
        case T::yesNo:   return "yes or no";
        case T::colour:  return "a colour";
        case T::line:    return "a colour, auto, dark or light";
        case T::fill:    return "a colour, or a gradient";
        case T::colours: return "colours, with commas";
        case T::lights:  return "lights, with commas";
        case T::font:    return "a font's name in quotes";
        case T::text:    break;
    }
    return "text in quotes";
}
} // namespace

Completions complete (const Look& look, const juce::String& text, int caret)
{
    Completions out;
    const auto before = text.substring (0, caret);
    const auto lineStart = before.lastIndexOfChar ('\n') + 1;
    const auto line = before.substring (lineStart);
    if (line.contains ("//") || line.retainCharacters ("\"").length() % 2 != 0)
        return out;
    const auto start = std::max (line.lastIndexOfChar ('{'), line.lastIndexOfChar ('}')) + 1;
    const auto statement = line.substring (start).trimStart();
    out.from = caret;
    while (out.from > lineStart && isWord (before[out.from - 1]))
        --out.from;
    const auto word = before.substring (out.from);

    std::vector<Completions::Item> later;   // those that hold the word, after those that start with it
    const auto offer = [&] (const juce::String& insert, const juce::String& shown, const juce::String& note)
    {
        if (shown.startsWithIgnoreCase (word))
            out.items.push_back ({ insert, shown, note });
        else if (word.length() > 1 && (shown.containsIgnoreCase (word) || note.containsIgnoreCase (word)))
            later.push_back ({ insert, shown, note });
    };

    const auto colon = statement.indexOfChar (':');
    const auto isLet = statement.startsWith ("let ");
    if (colon < 0 && statement.startsWith ("in "))
        for (const auto& p : panels())
            offer (p.key, p.key, findThing (p.key)->label);
    else if (colon < 0 && statement.startsWith ("when "))
        for (const auto* mode : { "dark", "light" })
            offer (mode, mode, {});
    else if (colon < 0 && ! isLet)
    {
        if (statement.trim() != word)
            return out;   // a statement of another kind, or a second word
        const auto inside = read (before.substring (0, lineStart + start)).inside;
        const auto whole = inside + word;
        if (! whole.containsChar ('.'))
            for (const auto& t : things())
                offer (juce::String (t.key) + ".", t.key, t.label);
        for (const auto& r : rows())
            if (r.key.startsWith (inside) && (r.thing == nullptr || whole.containsChar ('.')))
                offer (r.key.substring (inside.length()) + ": ", r.key.substring (inside.length()), plainName (r));
        for (const auto& [w, note] : { std::pair { "in ", "Only in one panel" }, { "when ", "Only in the dark or the light" }, { "let ", "A name of your own" } })
            if (inside.isEmpty())
                offer (w, juce::String (w).trim(), note);
    }
    else if (! isLet || statement.containsChar ('='))
    {
        const auto* row = isLet ? nullptr : findRow (read (before.substring (0, lineStart + start)).inside + statement.substring (0, colon).trim());
        if (! isLet && row == nullptr)
            return out;
        const auto type = row != nullptr ? row->setting->type : Type::fill;
        if (type == Type::font || type == Type::text)
            return out;
        if (row != nullptr && row->setting->choices != nullptr)
            for (const auto& c : juce::StringArray::fromTokens (row->setting->choices, "|", {}))
                offer (c, c, {});
        else if (type == Type::yesNo)
            for (const auto* w : { "yes", "no" })
                offer (w, w, {});
        else
        {
            const auto isNumber = type == Type::number || type == Type::percent || type == Type::corner;
            if (type == Type::line)
                for (const auto* w : { "auto", "dark", "light" })
                    offer (w, w, {});
            if (type == Type::corner)
                offer ("round", "round", {});
            for (const auto& [name, value] : look.namesSaid())
                offer (name, name, value);
            for (const auto& r : rows())
                if (r.thing == nullptr && (row == nullptr || r.key != row->key) && (isNumber ? r.setting->type == Type::number || r.setting->type == Type::percent : r.setting->type == Type::colour))
                    offer (r.key, r.key, r.setting->label);
            for (const auto& f : functions())
                if (isNumber == (f == "min" || f == "max" || f == "nest"))
                    offer (f + " (", f, "Worked out");
        }
    }
    out.items.insert (out.items.end(), later.begin(), later.end());
    return out;
}

juce::String explain (const Row& r)
{
    static const Look graphite { { shipped().front() } };
    const auto usual = graphite.get (r);
    const auto value = usual.has_value() ? written (*usual, r.setting->type) : juce::String();
    return plainName (r) + ": " + rangeOf (*r.setting) + "." + (value.isNotEmpty() && value.length() < 40 ? " In Graphite " + value + "." : juce::String());
}

juce::String reference()
{
    juce::String out ("# Writing a look\n");
    const auto section = [&] (const juce::String& title, const juce::String& says) { out << "\n## " << title << "\n" << says << "\n"; };
    const auto line = [&] (const juce::String& key, const Setting& s) { out << "- " << key << ": " << s.label << ". " << rangeOf (s) << ".\n"; };

    section ("The whole window", "Each is a line of its own, such as corners: 14");
    for (const auto& s : windowSettings())
        line (s.key, s);
    section ("Anything with a surface", "After the part's name and a dot, such as strip.corners: 6");
    for (const auto& s : surfaceSettings())
        line (s.key, s);
    section ("The parts with a surface", "Each follows the one after \"follows\", until it has a line of its own.");
    for (const auto& t : things())
        if (t.surface)
            out << "- " << t.key << ": " << t.label << (t.parent != nullptr ? juce::String (", follows ") + t.parent : juce::String()) << ".\n";
    section ("What some parts have besides", "Written whole, such as clip.wave: dark");
    for (const auto& r : rows())
        if (r.thing != nullptr && std::none_of (surfaceSettings().begin(), surfaceSettings().end(), [&] (const Setting& s) { return &s == r.setting; }))
            out << "- " << r.key << ": " << plainName (r) << ". " << rangeOf (*r.setting) << ".\n";
    section ("Panels", "For lines that hold in one panel only: in, a panel's name, then the lines in curly brackets.");
    for (const auto& p : panels())
        out << "- " << p.key << ": " << findThing (p.key)->label << ".\n";
    return out;
}
} // namespace wwd::look
