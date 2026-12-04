#pragma once

#include "theme/ThemeManager.h"

namespace wwd::appearance
{
/** One setting on the Appearance page: how to read it, how to write it, its own undo history (up to 20 steps; a drag
    or a run of picks within 0.7 s is one) and its reset, which learns the lines it writes by running its setter once
    without writing (theme-engine.md "Every setting row"). */
class Setting
{
public:
    using Get = std::function<juce::var()>;
    using Set = std::function<void (const juce::var&)>;

    Setting (ThemeManager&, Get, Set);

    juce::var get() const { return getter(); }
    void set (const juce::var&);
    void undo();
    void reset();
    bool canUndo() const          { return ! history.empty(); }
    juce::var undoValue() const   { return history.empty() ? juce::var() : history.back(); }
    double lastEdit() const       { return last; }

private:
    ThemeManager& themes;
    Get getter;
    Set setter;
    std::vector<juce::var> history;
    std::set<juce::String> paths;
    double last = 0;

    void run (const juce::var&, bool dry);
};

/** A control that reads its value back from the theme on refresh(). */
class Control : public juce::Component
{
public:
    explicit Control (ThemeManager& tm) : themes (tm) {}
    virtual void refresh() = 0;
    /** The settings it and its child controls write, for its row's Undo and Reset. */
    std::vector<Setting*> settings();
    /** Height for a width, if it isn't one row. */
    virtual int heightFor (int width) const;
    /** Whether right-clicks are its own (otherwise its row shows Undo and Reset). */
    virtual bool takesRightClicks() const { return false; }

protected:
    ThemeManager& themes;
    Setting& setting (Setting::Get, Setting::Set);
    const Theme& theme() const;

private:
    std::vector<std::unique_ptr<Setting>> owned;
};

/** A button that ignores right-clicks (they open the row's menu). */
class Press : public juce::TextButton
{
public:
    using juce::TextButton::TextButton;
    void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) TextButton::mouseDown (e); }
    void mouseUp (const juce::MouseEvent& e) override   { if (! e.mods.isPopupMenu()) TextButton::mouseUp (e); }
};

/** Segmented buttons: one value of several. */
class Choice final : public Control
{
public:
    using Options = std::vector<std::pair<juce::var, juce::String>>;
    Choice (ThemeManager&, Options, Setting::Get, Setting::Set);
    void refresh() override;
    void resized() override;
    int heightFor (int width) const override;

private:
    Options options;
    Setting& value;
    juce::OwnedArray<Press> buttons;
    std::vector<juce::Rectangle<int>> place (int width) const;
};

/** Several kinds on or off, as a list of keys. */
class Chips final : public Control
{
public:
    Chips (ThemeManager&, Choice::Options, Setting::Get, Setting::Set);
    void refresh() override;
    void resized() override;
    int heightFor (int width) const override;

private:
    Choice::Options options;
    Setting& value;
    juce::OwnedArray<Press> buttons;
    std::vector<juce::Rectangle<int>> place (int width) const;
};

/** A number on a bar with its value written beside it. */
class Number final : public Control
{
public:
    Number (ThemeManager&, double min, double max, double step, std::function<juce::String (double)> format,
            Setting::Get, Setting::Set);
    void refresh() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    double min, max, step, shown = 0;
    std::function<juce::String (double)> format;
    Setting& value;
    juce::Rectangle<float> track() const;
};

class Switch final : public Control
{
public:
    Switch (ThemeManager&, Setting::Get, Setting::Set);
    void refresh() override;
    void resized() override { button.setBounds (getLocalBounds().withWidth (theme().size.switchWidth)); }

private:
    Setting& value;
    struct Toggle final : public juce::ToggleButton
    {
        void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) ToggleButton::mouseDown (e); }
        void mouseUp (const juce::MouseEvent& e) override   { if (! e.mods.isPopupMenu()) ToggleButton::mouseUp (e); }
    } button;
};

/** A colour swatch that opens the picker, what the colour is called, and optional named choices ("Theme"). */
class ColourField final : public Control
{
public:
    ColourField (ThemeManager&, Choice::Options extras, Setting::Get, Setting::Set);
    void refresh() override;
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    Setting& value;
    Press swatch;
    juce::Label name;
    juce::OwnedArray<Press> extras;
    Choice::Options extraValues;
};

/** Plain buttons that do something; no setting of their own. */
class Actions final : public Control
{
public:
    Actions (ThemeManager&, std::vector<std::pair<juce::String, std::function<void()>>>);
    void refresh() override {}
    void resized() override;

private:
    juce::OwnedArray<Press> buttons;
};

/** The colour a theme value draws as: names, expressions and ink resolved in the selected theme. */
juce::Colour colourOf (const ThemeManager&, const juce::var&);
/** A number from a var, or `fallback`. */
double numberOr (const juce::var&, double fallback);
juce::String percent (double);
juce::String pixels (double);
/** Asks for a name, then runs `then` with it (not on Cancel). */
void askForName (const juce::String& title, const juce::String& suggestion, std::function<void (juce::String)> then);
} // namespace wwd::appearance
