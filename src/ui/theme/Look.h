#pragma once

#include "Register.h"

namespace wwd::look
{
struct Problem
{
    int line = 0;
    juce::String text;
    juce::String shown() const { return "Line " + juce::String (line) + ": " + text; }
};

/** One `name: value` in a `.look` file, and where its value sits in the text. */
struct Line
{
    int line = 0;
    juce::String key, value;
    juce::String panel;    // "" anywhere
    juce::String when;     // "", "dark" or "light"
    int first = 0, start = 0, end = 0;   // the line's first character; its value's
    bool shared = false;   // written once for several panels: `in tracks, notes { }`
};

/** `let name = value`, with a slider on Adjust if it has a label. */
struct Name
{
    int line = 0;
    juce::String name, value, label, low, high;
    int start = 0, end = 0;
};

/** A `.look` file as read (graphics.md "The code"). Reading never fails: what can't be read is a problem and is skipped. */
struct Sheet
{
    juce::String text;
    juce::String name, from, by, version, licence;
    juce::String marksIn;  // where its corner marks are in the themes folder, ending in "/": a pack's own place. "": beside it
    std::vector<Line> lines;
    std::vector<Name> names;
    std::vector<Problem> problems;
    bool mine = false;     // your changes, which beat the theme
    int open = 0;          // blocks never closed
    juce::String inside;   // what a key written at the very end would start with: "button." inside button { }

    const Name* findName (const juce::String&) const;
    bool hasWhen (const juce::String& mode) const;
};
Sheet read (const juce::String& text);

/** `text` with the line that decides this setting changed in place, or one added; comments, order and blocks stay.
    `mode` ("dark" or "light") is the one you're looking at: its `when` line is the one that decides, if there is one. */
juce::String withLine (const juce::String& text, const juce::String& key, const juce::String& panel, const juce::String& value, const juce::String& mode);
/** `text` with nothing said about this setting there, in that mode. Other panels of a shared line keep theirs. */
juce::String withoutLine (const juce::String& text, const juce::String& key, const juce::String& panel, const juce::String& mode);
/** The same for a name's value. */
juce::String withName (const juce::String& text, const juce::String& name, const juce::String& value);
juce::String withoutName (const juce::String& text, const juce::String& name);

/** A value worked out. A colour that depends on what's behind it (`backdrop`) keeps its expression. */
struct Value
{
    enum class Kind { number, colour, word, text, list, gradient, radial, light, mark } kind = Kind::word;
    double number = 0;
    bool nested = false;        // nest(): the drawing works it out exactly
    juce::Colour colour;
    juce::String text;          // a word, a text, a mark's file, or a backdrop colour's expression
    std::vector<Value> items;   // a list's; a gradient's or radial's colours; a light's colour
    double x = 0, y = 0, size = 0;

    bool operator== (const Value&) const = default;
};

/** The settings of a theme (root first) under your changes, worked out for any panel. */
class Look
{
public:
    /** `system`: what the computer's mode is, for `mode: system`. */
    explicit Look (std::vector<Sheet> sheets, bool systemIsDark = true);

    Look (Look&&) = default;   // its tables point into its sheets, so it moves but isn't copied
    Look (const Look&) = delete;

    bool isDark() const { return dark; }
    /** Whether the theme was made for this mode; if not, its greys are turned over. */
    bool isNative() const;
    juce::String name() const;

    /** A window setting's value, in a panel or anywhere (""). */
    std::optional<Value> window (const juce::String& key, const juce::String& panel = {}) const;
    /** A thing's setting: the narrowest line that applies. `on`: while a button is on. */
    std::optional<Value> get (const Thing&, const juce::String& setting, const juce::String& panel = {}, bool on = false) const;
    std::optional<Value> get (const Row&, const juce::String& panel = {}) const;

    /** What `value` would come to as this setting's line in the theme; none if it can't be one. */
    std::optional<Value> trial (const juce::String& key, const juce::String& value, const juce::String& panel) const;

    /** The line that decides it, or nullptr; `mineOnly`, only if it's one of yours for exactly this. */
    const Line* lineFor (const juce::String& key, const juce::String& panel, bool mineOnly) const;
    /** Whether anything is set for `thing` itself, in this panel or anywhere. */
    bool styled (const Thing& thing, const juce::String& panel) const;

    /** Every name with a slider on Adjust, in order, with its value. */
    struct Control { Name name; double value, low, high; bool percent; };
    std::vector<Control> controls() const;

    /** Every name said with `let`, with its value as written. */
    std::vector<std::pair<juce::String, juce::String>> namesSaid() const;

    /** Problems in each sheet, by line; every line is worked out once for this. */
    std::vector<std::vector<Problem>> problems() const;

private:
    friend class Evaluator;
    struct Entry { const Line* line; int sheet; };
    using Layer = std::map<juce::String, Entry>;   // "panel>key"
    std::vector<Sheet> sheets;
    Layer mine, theme;
    std::map<juce::String, std::pair<const Name*, int>> names;
    bool dark = true;
    std::vector<bool> turned;     // by sheet: its greys are for the other mode
    mutable int depth = 0;        // values being worked out inside each other
    using Asked = std::pair<const void*, juce::String>;   // a Line or a Name, and the panel it was worked out for
    mutable std::map<Asked, std::optional<Value>> memo;
    mutable std::map<Asked, juce::String> failed;   // names that can't be worked out, and why: each is tried once
    mutable std::set<Asked> busy;
    mutable std::vector<std::vector<Problem>> found;

    std::optional<Value> readKeys (const juce::StringArray& keys, const juce::String& panel) const;
    std::optional<Value> evaluate (const Entry&, const juce::String& panel) const;
    Value name (const juce::String& word, const juce::String& panel) const;
    void add (int sheet, int line, const juce::String& text) const;
};

/** The settings that answer to `words` (each word in its plain name, its code name or its other words), the best first and
    a thing's together. Only those with a value of their own, the kinds' and those whose thing you named: `matches` counts
    the rest too, which just follow them. `things`: the parts called that. */
struct Found
{
    std::vector<const Row*> rows;
    std::vector<const Thing*> things;
    int matches = 0;
};
Found find (const Look&, const juce::String& words);

/** What a look comes to for the drawing: a theme as resolveTheme's last step reads it, for the window and every zone. */
struct Paint
{
    juce::var window;
    std::array<juce::var, themedZones.size()> zones;
};
Paint paint (const Look&);
/** One panel alone, or the window (""). */
juce::var paint (const Look&, const juce::String& panel);

/** The themes that come with the app, Graphite first, then by name. */
const std::vector<Sheet>& shipped();

/** A theme from before `.look` files (a chain of JSON files, root first), as lines over `parent`: only what differs.
    `problems`: what has no place in the language. */
juce::String fromOld (const std::vector<ThemeFile>& chain, const juce::var& draft, const juce::String& name, const Sheet& parent,
                      juce::StringArray& problems);

/** A theme's own text with your changes made part of it, looking as the two did together. `under`: the themes it rests
    on, root first. The mode you're looking in stays out of it. */
juce::String withChanges (const std::vector<Sheet>& under, const juce::String& own, const Sheet& changes);
/** `text` with this name in its first line; without a first line, it gets one. */
juce::String titled (const juce::String& text, const juce::String& name, const juce::String& from);

/** The functions a value can use. */
const juce::StringArray& functions();

/** What could be typed at `caret`, the likeliest first: keys and parts at a line's start, then names, choices and functions
    after its colon. `from`: where the word being typed starts. */
struct Completions
{
    struct Item { juce::String insert, shown, note; };
    int from = 0;
    std::vector<Item> items;
};
Completions complete (const Look&, const juce::String& text, int caret);
/** A setting in plain words: "Mixer strips, Corners: 0 to 32, or round. In Graphite 3." */
juce::String explain (const Row&);
/** Every setting and part, as sections of the in-app guide. */
juce::String reference();

/** A value as the language writes it: "#3FC1C9", "45%", "raised". */
juce::String written (const Value&, Type);
/** A colour as the language writes it. */
juce::String written (juce::Colour);
/** How much of a colour there is: "40%". */
juce::String amount (juce::Colour);
} // namespace wwd::look
