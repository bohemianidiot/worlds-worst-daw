#pragma once

#include "Knob.h"
#include "DeviceFace.h"
#include "engine/Modulation.h"

namespace wwd
{
/** The track's modulation sources down the left of the Devices panel (docs/systems/modulation.md), then Main's, which
    reach the whole song: a chip each, with its colour, name and live level, and + Modulation under them. Drag a chip onto a knob and it moves that knob; click
    it for its card. It stays put while the cards scroll, so any knob can be reached. */
class ModulationRail final : public juce::Component
{
public:
    ModulationRail();
    ~ModulationRail() override;

    /** Follows the track's sources (polled). True if there are now more or fewer. */
    bool refresh (te::Track*);
    bool isEmpty() const { return chips.empty(); }
    int widthNeeded() const;
    /** The source outlined as picked: its id, or "". */
    juce::String picked;
    std::function<void (const ModSource&)> onPick, onMenu;   // a press on its chip; a right-click, after it's picked

    void resized() override;
    void lookAndFeelChanged() override;

private:
    class Chip;
    te::Track::Ptr track;
    juce::Viewport viewport;
    juce::Component list;
    std::vector<std::unique_ptr<Chip>> chips;
    juce::Label wholeSong;   // over Main's
    juce::TextButton add { "+ Modulation" };
};

/** The kinds of source, for a menu, and those for the whole song; picking one adds it to the track or to Main, shows its
    card, and then calls `made`. `forNotes`: for a note amount, which no Follower can move. */
juce::PopupMenu newSourceMenu (te::Track&, std::function<void (const ModSource&)> made = {}, bool forNotes = false);
/** Why not. */
constexpr const char* notForNotes = "Hears sound, which comes after the notes";

/** The shown source's card, before the devices': its picture (a pattern to draw for Steps, its level over time for the
    others), its controls, and everything it moves with how much. */
class SourceCard final : public juce::Component
{
public:
    explicit SourceCard (const ModSource&);
    ~SourceCard() override;

    const ModSource& getSource() const { return source; }
    /** Polled. True if what it moves changed (so its size may). */
    bool refresh();
    int widthNeeded (int height) const;
    std::vector<Knob*> getKnobs() const;

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;

private:
    class Target;
    struct Moves;
    std::vector<Moves> allItMoves() const;
    ModSource source;
    juce::Label name, hint;
    juce::TextButton remove { juce::String (juce::CharPointer_UTF8 ("\xc3\x97")) };
    std::unique_ptr<DeviceFace> face;
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::Viewport viewport;
    juce::Component list;
    std::vector<std::unique_ptr<Target>> targets;
    int polls = 0;   // finding what it moves looks at every control in the song: a few times a second is enough

    int inset() const;
    int rowsIn (int height) const;
    int cellHeight() const;
    int faceWidth() const;
    int targetsWidth() const;
};
} // namespace wwd
