#pragma once

#include "Actions.h"
#include "Panel.h"
#include "theme/ThemeManager.h"

namespace wwd
{
/** The Look panel's content (docs/systems/graphics.md "The Look panel"), docked like any other panel and in Settings ▸
    Appearance: Themes (the mode and a picture of each theme), Adjust (ten controls, then the theme's own), and a foot
    with the drawing cost, whether text is readable, and Undo, Drop changes and Save. Always drawn plain, so a theme that
    went wrong can't hide its repair. Undo with the keys steps back through the look while this has the focus. */
class LookPage final : public juce::Component,
                       public ActionScope,
                       public MinimumContent,
                       private juce::ChangeListener,
                       private juce::Timer
{
public:
    enum class Tab { themes, adjust };

    /** `framed`: on a surface of its own, among things that wear the theme (Settings). */
    explicit LookPage (ThemeManager&, bool framed = false);
    ~LookPage() override;

    void show (Tab);
    void saveAs();
    /** Opens or folds a row of Adjust that has more behind it, by its key ("corners"). */
    void unfold (const juce::String& key, bool open);

    juce::Point<int> minimumContent() const override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override { resized(); repaint(); }

    /** One setting's row: a dot when you've changed it, its name, its control, and an arrow back to the theme's own. */
    class Row;

private:
    class Gallery;
    class Adjust;
    class ThemeCard;
    class Segments;

    ThemeManager& themes;
    const bool framed;
    std::unique_ptr<Segments> tabs;
    juce::Viewport view;
    std::unique_ptr<Gallery> gallery;
    std::unique_ptr<Adjust> adjust;
    juce::TextButton undo { "Undo" }, drop { "Drop changes" }, save { "Save" }, saveNew;
    juce::String cost, readable;
    bool measured = false;                       // cost and readable are the look's as it is now
    juce::Rectangle<int> footText;

    std::map<juce::String, Theme> pictures;      // each theme's window, for its picture
    juce::StringArray named, wanted;             // the list they're for; those still to make
    const Theme* pictureOf (const juce::String& theme);   // nullptr: it's being made

    juce::Rectangle<int> inside() const;
    std::vector<juce::TextButton*> footButtons();
    void say (const juce::String& problem);
    void refresh();
    void measure();
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LookPage)
};
} // namespace wwd
