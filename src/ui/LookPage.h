#pragma once

#include "Actions.h"
#include "InnerDock.h"
#include "LookRow.h"
#include "Panel.h"
#include "SearchField.h"
#include "StyleMenu.h"
#include "theme/ThemeManager.h"

namespace wwd
{
class LookCode;
class LookEverything;

/** The Look panel's content (docs/systems/graphics.md "The Look panel"), docked like any other panel and in Settings ▸
    Appearance: Themes (the mode and a picture of each theme), Adjust (ten controls, then the theme's own), Everything (any
    setting, by search, by part, or by clicking the part), and a foot
    with the drawing cost, whether text is readable, and Undo, Drop changes and Save. Always drawn plain, so a theme that
    went wrong can't hide its repair. Undo with the keys steps back through the look while this has the focus. */
class LookPage final : public juce::Component,
                       public ActionScope,
                       public MinimumContent,
                       public ShowsCode,
                       private juce::ChangeListener,
                       private juce::Timer
{
public:
    enum class Tab { themes, adjust, everything };

    /** `framed`: on a surface of its own, among things that wear the theme (Settings). */
    explicit LookPage (ThemeManager&, bool framed = false);
    ~LookPage() override;

    void show (Tab);
    void saveAs();
    /** Asks for a pack or a theme file, then shows what's in it, to try and to install. */
    void installTheme();
    void offerPack (const juce::File&);
    /** Asks who it's by and where to, then writes the theme you see as a pack. */
    void share();
    /** Opens or folds a row of Adjust that has more behind it, by its key ("corners"). */
    void unfold (const juce::String& key, bool open);
    /** Everything, at this part. */
    void showPart (const StyleTarget&);
    /** Everything, with the settings that answer to `words`. */
    void find (const juce::String& words);
    /** The next click anywhere in the app shows that part here; a second call, or Esc, ends it. */
    void pickPart();
    /** The look as text, beside the controls or under them. */
    void showCode (bool);
    bool isCodeShown() const override { return codeOpen; }
    LookCode& getCode() { return *code; }

    juce::Point<int> minimumContent() const override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override { resized(); repaint(); }

private:
    class Gallery;
    class Adjust;
    class ThemeCard;
    class OfferSheet;

    ThemeManager& themes;
    const bool framed;
    std::unique_ptr<lookParts::Segments> tabs;
    SearchField search { "Find any setting" };
    juce::Viewport view;
    std::unique_ptr<Gallery> gallery;
    std::unique_ptr<OfferSheet> sheet;           // a pack on offer, in the place of the themes
    std::unique_ptr<Adjust> adjust;
    std::unique_ptr<LookEverything> everything;
    std::unique_ptr<LookCode> code;
    juce::TextButton codeButton { "Code" };
    PartEdge codeEdge;
    InnerDock codeDock;
    bool codeOpen = false;
    std::optional<DockSide> codeSide;            // right or bottom; not said: beside the controls where there's room
    double codeShare = 0.4;                     // of the panel (DRAFT)
    DockSide sideOfCode() const;
    juce::Rectangle<int> codeArea (DockSide) const;
    void keepCode();
    juce::TextButton undo { "Undo" }, drop { "Drop changes" }, save { "Save" }, saveNew;
    juce::TextButton keep, tryIt { "Try it" }, decline { "Cancel" };   // the foot while a pack is on offer
    std::shared_ptr<juce::FileChooser> chooser;
    bool isOffering() const { return sheet != nullptr && tab == Tab::themes; }
    Tab tab = Tab::themes;
    juce::String cost, readable;
    bool measured = false;                       // cost and readable are the look's as it is now
    juce::Rectangle<int> footText;

    std::map<juce::String, Theme> pictures;      // each theme's window, for its picture
    int offerShown = 0;                          // the offer `sheet` is of
    juce::StringArray named, wanted;             // the list they're for; those still to make
    const Theme* pictureOf (const juce::String& theme);   // nullptr: it's being made

    juce::Rectangle<int> inside() const;
    std::vector<juce::TextButton*> footButtons();
    void showFoot();
    void say (const juce::String& problem);
    void refresh();
    void measure();
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LookPage)
};
} // namespace wwd
