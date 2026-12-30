#include "DeviceLayout.h"
#include "engine/Effects.h"
#include "engine/Instruments.h"
#include "engine/MidiEffects.h"
#include "engine/MixDevices.h"
#include "engine/Sampler.h"
#include "engine/UtilityPlugin.h"
#include "engine/Vocoder.h"
#include "engine/Wavetable.h"
#include "theme/ThemeText.h"

namespace wwd
{
CardPlan planCard (int height, int pictureWidth, int gap, const std::function<int (int, bool)>& controlsWidth, int least)
{
    CardPlan plan;
    if (pictureWidth == 0 || height <= pictureWidth)
    {
        const auto left = pictureWidth > 0 ? pictureWidth + gap : 0;
        const auto controls = controlsWidth (height, false);
        plan.width = left + controls;
        plan.picture = { 0, 0, pictureWidth, height };
        plan.controls = { left, 0, controls, height };
        return plan;
    }
    plan.tall = true;
    plan.width = std::max ({ least, pictureWidth, controlsWidth (height - height / 2 - gap, true) });
    plan.picture = { 0, 0, plan.width, std::min (height / 2, tallestPicture (plan.width)) };
    plan.controls = { 0, plan.picture.getBottom() + gap, plan.width, height - plan.picture.getBottom() - gap };
    return plan;
}

std::vector<Knob*> DeviceLayout::made() const
{
    std::vector<Knob*> all;
    for (auto& knob : knobs)
        if (knob != nullptr)
            all.push_back (knob.getComponent());
    return all;
}

Knob* DeviceLayout::knobFor (const te::AutomatableParameter::Ptr& param) const
{
    for (auto& knob : knobs)
        if (knob != nullptr && &knob->getParameter() == param.get())
            return knob.getComponent();
    return nullptr;
}

std::unique_ptr<Knob> DeviceLayout::keep (std::unique_ptr<Knob> knob)
{
    knobs.erase (std::remove (knobs.begin(), knobs.end(), nullptr), knobs.end());
    knobs.push_back (knob.get());
    return knob;
}

std::unique_ptr<Knob> DeviceLayout::levelFader (te::AutomatableParameter& param, const juce::String& label)
{
    auto fader = std::make_unique<Knob> (param, label, ControlForm::fader);
    fader->setMeter (std::make_unique<LevelMeter> ([device = te::makeSafeRef (dynamic_cast<StockPlugin&> (*param.getPlugin()))] (int side)
                                                   { return device != nullptr ? device->levelOut.takePeak (side) : 0.0f; }, "devices/meter"));
    return fader;
}

namespace
{
/** The curve over its bands: low, one row for the band picked; tall, a column for each. Its level at the right end. */
class EqLayout final : public DeviceLayout
{
public:
    EqLayout (EqPlugin& p, DeviceFace& f) : eq (p), face (f), metering (p.levelOut)
    {
        const char* icons[] = { "highPass", "lowShelf", "bell", "bell", "highShelf", "lowPass" };
        for (size_t i = 0; i < eq.bands.size(); ++i)
        {
            auto& button = *buttons.emplace_back (std::make_unique<PictureButton> (eq.sectionOf (*eq.bands[i].on), icons[i]));
            button.onClick = [this, i] { face.pickHandle ((int) i); };
            addAndMakeVisible (button);
        }
        face.onPick = [this] { if (onRearrange != nullptr) onRearrange(); };
        face.pickHandle (1);   // the first that's on in a new EQ
    }
    ~EqLayout() override { face.onPick = nullptr; }

    std::unique_ptr<Knob> makeKnob (te::AutomatableParameter& param, const juce::String& label) override
    {
        if (&param == eq.output.get())
            return stepping (levelFader (param, label));
        const auto usual = usualForm (param);
        return stepping (std::make_unique<Knob> (param, label, usual == ControlForm::dial ? ControlForm::number : usual));
    }

    int widthFor (int) const override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return bandsWidth (t) + t.space.m + t.size.knobCell;
    }

    void place (juce::Rectangle<int> area) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto put = [&] (const te::AutomatableParameter::Ptr& p, juce::Rectangle<int> where, bool shown = true)
        {
            if (auto* knob = p != nullptr ? knobFor (p) : nullptr)
            {
                knob->setBounds (where);
                knob->setVisible (shown);
            }
        };

        const auto row = t.size.row, gap = t.space.xxs, picked = face.getPickedHandle();
        const auto table = 4 * row + 3 * gap;
        const auto tall = area.getHeight() >= table + t.space.s + 5 * row;   // the picture keeps five rows' height
        if (tall)
            area.setHeight (std::min (area.getHeight(), tallestPicture (bandsWidth (t)) + t.space.s + table));
        put (eq.output, area.removeFromRight (t.size.knobCell));
        area.removeFromRight (t.space.m);
        auto under = area.removeFromBottom (tall ? table : row);
        area.removeFromBottom (t.space.s);
        face.setBounds (area);

        const auto column = (under.getWidth() + gap) / (int) eq.bands.size();
        for (size_t i = 0; i < eq.bands.size(); ++i)
        {
            const auto& band = eq.bands[i];
            auto line = tall ? under.withX (under.getX() + (int) i * column).withWidth (column - gap) : under;
            const auto next = [&]
            {
                const auto spot = line.withHeight (row);
                line.removeFromTop (row + gap);
                return spot;
            };
            if (tall)
            {
                auto head = next();
                buttons[i]->setBounds (head.removeFromLeft (row));
                put (band.on, head);
                put (band.frequency, next());
                put (EqPlugin::isCut (i) ? band.q : band.gain, next());
                if (! EqPlugin::isCut (i))
                    put (band.q, next());
                continue;
            }
            const auto shown = (int) i == picked;
            buttons[i]->setBounds (line.getX() + (int) i * (row + gap), line.getY(), row, row);
            line.removeFromLeft ((int) eq.bands.size() * (row + gap) + t.space.s);
            put (band.on, line.removeFromLeft (t.size.switchWidth), shown);
            line.removeFromLeft (t.space.s);
            const auto field = [&]
            {
                const auto spot = line.removeFromLeft (t.size.knobCell);
                line.removeFromLeft (gap);
                return spot;
            };
            put (band.frequency, field(), shown);
            if (! EqPlugin::isCut (i))
                put (band.gain, field(), shown);
            put (band.q, field(), shown);
        }
        refresh();
    }

    void refresh() override
    {
        for (size_t i = 0; i < buttons.size(); ++i)
        {
            buttons[i]->setToggleState ((int) i == face.getPickedHandle(), juce::dontSendNotification);
            buttons[i]->setFaint (baseNormalised (*eq.bands[i].on) < 0.5f);
        }
    }

private:
    EqPlugin& eq;
    DeviceFace& face;
    LevelTap::Watch metering;
    std::vector<std::unique_ptr<PictureButton>> buttons;

    /** With the keys, past the last control shown is the next band's first, and before the first the previous one's last. */
    std::unique_ptr<Knob> stepping (std::unique_ptr<Knob> knob)
    {
        knob->onPastEnd = [this] (int way)
        {
            const auto next = face.getPickedHandle() + way;
            const auto all = made();
            const auto allShown = std::all_of (all.begin(), all.end(), [] (auto* k) { return k->isVisible(); });
            if (allShown || ! juce::isPositiveAndBelow (next, (int) eq.bands.size()))
                return;
            face.pickHandle (next);
            Knob* to = nullptr;
            for (auto* k : all)
                if (k->isVisible() && (to == nullptr || (way < 0 && &k->getParameter() != eq.output.get())))
                    to = k;
            if (to != nullptr)
                to->takeKeys();
        };
        return keep (std::move (knob));
    }

    /** The wider of the two arrangements, so pulling the panel taller doesn't push the cards after it about. */
    int bandsWidth (const Theme& t) const
    {
        const auto bands = (int) eq.bands.size();
        return std::max (bands * (t.size.knobCell + t.space.xxs),
                         bands * (t.size.row + t.space.xxs) + 2 * t.space.s + t.size.switchWidth + 3 * (t.size.knobCell + t.space.xxs));
    }
};

//==============================================================================
/** One control in a block: how it looks, its name there (none: the device's own), and how many cells it's across. */
struct Item
{
    te::AutomatableParameter::Ptr param;
    std::optional<ControlForm> form {};
    juce::String label {};
    int across = 1;
};

/** Controls that belong together: laid in rows `across` cells wide, and in columns of those where there's no height. */
struct Block
{
    juce::String title;   // a click on it folds the block; none: it's always open
    int across = 1;
    std::vector<Item> items;
    bool grid = false;    // every control in a cell of one height, as in a device's own groups
};

/** A device's own arrangement (device-kit.md "Every stock device"). Controls it doesn't name follow in the device's own
    groups, so none can be left out. */
struct Arrangement
{
    te::AutomatableParameter::Ptr main;    // large, first
    std::vector<Block> blocks;
    te::AutomatableParameter::Ptr level;   // a fader with a meter, last
    int picture = 3;   // how many cells wide it is beside the controls
    size_t before = 0; // how many blocks come before it there
};

class BlockLayout final : public DeviceLayout
{
public:
    BlockLayout (te::Plugin& p, DeviceFace* f, Arrangement a) : plugin (p), face (f), arrangement (std::move (a))
    {
        if (arrangement.level != nullptr)
            metering.emplace (stock()->levelOut);
    }

    std::unique_ptr<Knob> makeKnob (te::AutomatableParameter& param, const juce::String& label) override
    {
        if (&param == arrangement.level.get())
            return keep (levelFader (param, label));
        for (const auto& block : arrangement.blocks)
            for (const auto& item : block.items)
                if (item.param.get() == &param)
                    return keep (std::make_unique<Knob> (param, item.label.isNotEmpty() ? item.label : label, item.form));
        return keep (std::make_unique<Knob> (param, label));
    }

    int widthFor (int height) const override
    {
        const auto level = knobFor (arrangement.level) != nullptr ? theme().space.m + theme().size.knobCell : 0;
        return plan (height, blocks()).width + level;
    }

    void place (juce::Rectangle<int> area) override
    {
        const auto& t = theme();
        const auto all = blocks();
        for (auto& [name, title] : titles)
            title->setVisible (false);

        auto* level = knobFor (arrangement.level);
        auto levelArea = level != nullptr ? area.removeFromRight (t.size.knobCell) : juce::Rectangle<int>();
        if (level != nullptr)
            area.removeFromRight (t.space.m);

        const auto planned = plan (area.getHeight(), all, area.getWidth());
        const auto height = planned.controls.getHeight();
        const juce::Point<int> from (area.getX(), area.getY() + planned.controls.getY());
        auto bottom = from.y;
        if (auto* main = knobFor (arrangement.main))
        {
            main->setBounds (from.x, from.y, mainCells * t.size.knobCell, std::min (height, mainCells * cellHeight()));
            bottom = main->getBottom();
        }

        const auto spots = spotsFor (all, height, planned.tall);
        const auto before = std::min (arrangement.before, all.size());
        const auto beside = face != nullptr && ! planned.tall;
        const auto pictureWidth = beside ? planned.picture.getWidth() + t.space.m : 0;   // what follows it starts after it
        for (size_t i = 0; i < all.size(); ++i)
        {
            const auto spot = spots[i] + from.translated (i >= before ? pictureWidth : 0, 0);
            lay (all[i], height, spot.getPosition());
            if (all[i].title.isNotEmpty())
                titleOf (all[i]).setBounds (spot.withHeight (line()));
            bottom = std::max (bottom, spot.getBottom());
        }
        if (beside)
            face->setBounds (planned.picture + area.getPosition().translated (before < all.size() ? spots[before].getX() : spots.empty() ? mainWidth() : spots.back().getRight() + t.space.m, 0));
        else if (face != nullptr)
            face->setBounds (planned.picture + area.getPosition());
        if (level != nullptr)   // as far down as the controls go
            level->setBounds (planned.tall ? levelArea.withBottom (bottom) : levelArea);
    }

private:
    static constexpr int mainCells = 2;   // the main dial is this many cells across and down (DRAFT)
    te::Plugin& plugin;
    DeviceFace* face;
    const Arrangement arrangement;
    std::optional<LevelTap::Watch> metering;
    std::map<juce::String, std::unique_ptr<GroupTitle>> titles;

    const Theme& theme() const { return ThemeLookAndFeel::theme (*this); }
    StockPlugin* stock() const { return dynamic_cast<StockPlugin*> (&plugin); }
    bool isFolded (const Block& b) const { return b.title.isNotEmpty() && stock()->isSectionFolded (b.title); }
    int line() const { return theme().size.row - theme().space.s; }
    /** A dial with its name above it and its value below. */
    int cellHeight() const { return theme().size.knob + 2 * line(); }
    int mainWidth() const { return knobFor (arrangement.main) != nullptr ? mainCells * theme().size.knobCell + theme().space.m : 0; }

    /** The arrangement's, then what it doesn't name by the device's own groups. */
    std::vector<Block> blocks() const
    {
        auto all = arrangement.blocks;
        const auto named = [this] (const te::AutomatableParameter& p)
        {
            return &p == arrangement.main.get() || &p == arrangement.level.get()
                   || std::any_of (arrangement.blocks.begin(), arrangement.blocks.end(), [&] (auto& b)
                                   { return std::any_of (b.items.begin(), b.items.end(), [&] (auto& i) { return i.param.get() == &p; }); });
        };
        const auto own = all.size();
        for (auto* knob : made())
        {
            auto& param = knob->getParameter();
            if (named (param))
                continue;
            const auto title = stock() != nullptr ? stock()->sectionOf (param) : juce::String();
            if (all.size() == own || all.back().title != title)
                all.push_back ({ title, stock() != nullptr ? stock()->rowLengthOf (title) : 1, {}, true });
            all.back().items.push_back ({ &param });
        }
        return all;
    }

    CardPlan plan (int height, const std::vector<Block>& all, int least = 0) const
    {
        const auto& t = theme();
        return planCard (height, face != nullptr ? arrangement.picture * t.size.knobCell : 0, t.space.m, [&] (int room, bool tall)
        {
            auto right = mainWidth() - t.space.m;
            for (const auto& spot : spotsFor (all, room, tall))
                right = std::max (right, spot.getRight());
            return std::max (0, right);
        }, least);
    }

    /** Where each block goes, after the main dial: side by side, and in a tall card one under another while there's room. */
    std::vector<juce::Rectangle<int>> spotsFor (const std::vector<Block>& all, int height, bool tall) const
    {
        const auto gap = theme().space.m;
        std::vector<juce::Rectangle<int>> spots;
        auto x = mainWidth(), right = x;
        for (const auto& block : all)
        {
            const auto size = lay (block, height);
            const auto below = spots.empty() ? 0 : spots.back().getBottom() + gap;
            const auto under = tall && ! spots.empty() && below + size.getHeight() <= height;
            if (! under && ! spots.empty())
                x = right + gap;
            spots.push_back (size.withPosition (x, under ? below : 0));
            right = std::max (right, spots.back().getRight());
        }
        return spots;
    }

    /** A block in rows, going on beside itself where the height runs out: its size, and its controls placed if it's told where. */
    juce::Rectangle<int> lay (const Block& block, int height, std::optional<juce::Point<int>> at = {}) const
    {
        const auto& t = theme();
        const auto titleSpace = block.title.isEmpty() ? 0 : line();
        const auto folded = isFolded (block);
        struct Row { std::vector<std::pair<Knob*, int>> knobs; int cells = 0, height = 0; };
        std::vector<Row> rows;
        auto across = block.across;
        for (const auto& item : block.items)
            if (auto* knob = knobFor (item.param))
                across = std::max (across, cellsOf (*knob, item));
        for (const auto& item : block.items)
        {
            auto* knob = knobFor (item.param);
            if (knob == nullptr)   // the other of a pair is in use
                continue;
            if (at.has_value())
                knob->setVisible (! folded);
            const auto cells = cellsOf (*knob, item);
            if (rows.empty() || rows.back().cells + cells > across)
                rows.emplace_back();
            auto& row = rows.back();
            row.knobs.push_back ({ knob, cells });
            row.cells += cells;
            // A field needs less height than a dial.
            row.height = std::max (row.height, block.grid || knob->getForm() == ControlForm::dial ? cellHeight() : t.size.row + line());
        }

        auto x = 0, y = 0, deepest = 0;
        for (const auto& row : rows)
        {
            if (folded)
                break;
            if (y > 0 && y + row.height > height - titleSpace)
            {
                x += across * t.size.knobCell;
                y = 0;
            }
            auto left = x;
            for (const auto& [knob, cells] : row.knobs)
            {
                if (at.has_value())
                    knob->setBounds (juce::Rectangle<int> (left, titleSpace + y, cells * t.size.knobCell, row.height) + *at);
                left += cells * t.size.knobCell;
            }
            y += row.height;
            deepest = std::max (deepest, y);
        }
        const auto named = block.title.isEmpty() ? 0 : juce::roundToInt (ThemeText::width (t, TextStyle::label, block.title)) + t.space.l + t.space.m;
        return { std::max (folded || rows.empty() ? 0 : x + across * t.size.knobCell, named), titleSpace + deepest };
    }

    /** A choice whose words are too long for one cell takes two. */
    int cellsOf (Knob& knob, const Item& item) const { return std::max (item.across, knob.widthNeeded() > theme().size.knobCell ? 2 : 1); }

    GroupTitle& titleOf (const Block& block)
    {
        auto& title = titles[block.title];
        if (title == nullptr)
        {
            title = std::make_unique<GroupTitle> (block.title);
            title->onClick = [this, name = block.title]
            {
                stock()->setSectionFolded (name, ! stock()->isSectionFolded (name));
                if (onRearrange != nullptr)
                    onRearrange();
            };
            addChildComponent (*title);
        }
        title->setVisible (true);
        title->setFolded (isFolded (block));
        return *title;
    }
};

//==============================================================================
// The tables: what device-kit.md "Every stock device" plans, one device after another. All DRAFT.
constexpr auto number = ControlForm::number;

Arrangement arrange (CompressorPlugin& c)
{
    return { nullptr, { { {}, 2, { { c.threshold, number }, { c.ratio, number }, { c.attack, number }, { c.release, number }, { c.knee, number }, { c.mix, number } } } }, c.makeup, 4 };
}

Arrangement arrange (LimiterPlugin& l)
{
    return { nullptr, { { {}, 1, { { l.ceiling, number }, { l.release, number } } } }, l.boost, 4 };
}

Arrangement arrange (GatePlugin& g)
{
    return { nullptr, { { {}, 2, { { g.threshold, number }, { g.range, number }, { g.attack, number }, { g.holdTime, number }, { g.release, number }, { g.mix } } } }, nullptr, 4 };
}

Arrangement arrange (ReverbPlugin& r)
{
    return { nullptr, { { {}, 2, { { r.space, {}, {}, 2 }, { r.size, number }, { r.decay, number }, { r.preDelay, number }, { r.mix } } },
                        { {}, 2, { { r.early, number }, { r.width, number }, { r.damping, number }, { r.lowDecay, number }, { r.lowCut, number }, { r.highCut, number } } },
                        { {}, 2, { { r.movement, number }, { r.duck, number }, { r.shimmer, number }, { r.hold } } } } };
}

/** Depth first, its sweep beside it. */
Arrangement arrange (ChorusPlugin& c)
{
    return { c.depth, { { {}, 2, { { c.mode, {}, {}, 2 }, { c.voices }, { c.mix } } },
                        { {}, 2, { { c.sync, {}, {}, 2 }, { c.speed, number }, { c.note }, { c.feedback, number }, { c.width, number }, { c.keepLows, number } } } } };
}

/** Depth first, its sweep beside it. */
Arrangement arrange (PhaserPlugin& p)
{
    return { p.depth, { { {}, 2, { { p.stages }, { p.mix }, { p.centre, number }, { p.feedback, number } } },
                        { {}, 2, { { p.sync, {}, {}, 2 }, { p.speed, number }, { p.note }, { p.width, number } } } } };
}

Arrangement arrange (CrusherPlugin& c)
{
    return { nullptr, { { {}, 2, { { c.sampleRate, number }, { c.bits, number }, { c.jitter }, { c.mix } } } }, nullptr, 4 };
}

/** The semitones are what you reach for: large, first. */
Arrangement arrange (PitchPlugin& p)
{
    return { p.semitones, { { {}, 2, { { p.cents }, { p.mix }, { p.detune, number }, { p.feedback, number }, { p.window, number } } } } };
}

Arrangement arrange (UtilityPlugin& u)
{
    return { nullptr, { { {}, 2, { { u.pan }, { u.width } } }, { {}, 1, { { u.invertL }, { u.invertR } } } }, u.gain };
}

Arrangement arrange (FilterPlugin& f)
{
    return { nullptr, { { {}, 2, { { f.mode, {}, {}, 2 }, { f.cutoff, number }, { f.resonance, number }, { f.drive }, { f.mix } } },
                        { {}, 2, { { f.sync }, { f.note }, { f.speed, number }, { f.amount }, { f.follow } } } } };
}

Arrangement arrange (DelayPlugin& d)
{
    return { nullptr, { { {}, 2, { { d.sync }, { d.note }, { d.time, number }, { d.pingPong }, { d.wobble, number }, { d.lowCut, number }, { d.highCut, number } } },
                        { {}, 1, { { d.feedback }, { d.mix } } } }, nullptr, 4 };
}

Arrangement arrange (SaturatorPlugin& s)
{
    return { s.drive, { { {}, 2, { { s.kind, {}, {}, 2 }, { s.tone }, { s.mix } } } }, s.output };
}

Arrangement arrange (TremoloPlugin& p)
{
    return { nullptr, { { {}, 2, { { p.sync }, { p.note }, { p.speed, number }, { p.depth, number }, { p.shape, number }, { p.stereo }, { p.mix } } } } };
}

/** In the order the sound goes: the oscillators, the volume's envelope and its picture, the filter, what moves it. */
Arrangement arrange (SynthPlugin& s)
{
    return { nullptr,
             { { "Oscillator 1", 2, { { s.wave1, {}, "Wave", 2 }, { s.octave1, {}, "Octave" }, { s.level1, {}, "Level" } } },
               { "Oscillator 2", 3, { { s.wave2, {}, "Wave", 2 }, { s.pulse, number }, { s.pitch2, ControlForm::stepper, "Pitch" }, { s.fine2, {}, "Fine" }, { s.level2, {}, "Level" } } },
               { "Extra", 1, { { s.sub, number }, { s.noise, number } } },
               { "Unison", 1, { { s.unison }, { s.detune, number }, { s.spread, number } } },
               { "Volume", 2, { { s.attack, number }, { s.decay, number }, { s.sustain, number }, { s.release, number }, { s.velocity, number } } },
               { "Filter", 3, { { s.filterType, {}, {}, 2 }, { s.drive, number }, { s.cutoff }, { s.resonance }, { s.filterKeys } } },
               { "Filter envelope", 2, { { s.filterAttack, number }, { s.filterDecay, number }, { s.filterSustain, number }, { s.filterRelease, number }, { s.filterEnv, number, "Amount" } } },
               { "LFO", 4, { { s.lfoWave, {}, {}, 2 }, { s.lfoSync }, { s.lfoNote }, { s.lfoSpeed, number }, { s.lfoPitch }, { s.lfoCutoff }, { s.lfoLevel } } },
               { "Playing", 1, { { s.mono }, { s.glide, number } } } },
             s.volume, 3, 4 };
}

Arrangement arrange (ChordPlugin& c)
{
    return { nullptr, { { {}, 2, { { c.chord, {}, {}, 2 }, { c.inversion }, { c.strum, number }, { c.softer, number, {}, 2 } } },
                        { "Your own", 2, { { c.added[0] }, { c.added[1] }, { c.added[2] }, { c.added[3] } } } }, nullptr, 4 };
}

Arrangement arrange (ScalePlugin& s)
{
    return { nullptr, { { {}, 2, { { s.root }, { s.transpose }, { s.scale, {}, {}, 2 }, { s.others, {}, {}, 2 } } } }, nullptr, 4 };
}

Arrangement arrange (ArpPlugin& a)
{
    return { nullptr, { { {}, 2, { { a.style, {}, {}, 2 }, { a.step }, { a.octaves }, { a.gate, number }, { a.hold } } },
                        { {}, 1, { { a.swing, number }, { a.accent, number }, { a.chance, number } } } }, nullptr, 4 };
}

/** Chance first: how often a note plays at all. */
Arrangement arrange (RandomiserPlugin& r)
{
    return { r.chance, { { {}, 2, { { r.velocity }, { r.late } } }, { {}, 1, { { r.pitchChance, number }, { r.pitchRange }, { r.pitchStep } } } } };
}

Arrangement arrange (NoteEchoPlugin& e)
{
    return { nullptr, { { {}, 2, { { e.sync }, { e.note }, { e.time, number }, { e.repeats }, { e.pitch }, { e.fade, number }, { e.gate, number } } } } };
}

Arrangement arrange (VocoderPlugin& v)
{
    return { nullptr, { { {}, 2, { { v.formant }, { v.mix }, { v.bands }, { v.consonants, number }, { v.attack, number }, { v.release, number } } },
                        { "Own sound", 1, { { v.note, number }, { v.chord }, { v.noise, number } } } }, v.output, 4 };
}

/** The part of the sound that plays, its pitch, then its shape over time. */
Arrangement arrange (SamplerPlugin& s)
{
    return { nullptr, { { {}, 3, { { s.noteLength, {}, {}, 3 }, { s.start, number }, { s.end, number }, { s.loopStart, number }, { s.loop }, { s.reverse }, { s.choke } } },
                        { {}, 1, { { s.tune }, { s.fineTune, number }, { s.rootKey, number } } },
                        { {}, 2, { { s.attack, number }, { s.decay, number }, { s.sustain, number }, { s.release, number }, { s.velocity, number }, { s.pan, number } } } }, s.volume, 5 };
}

/** The oscillators beside their picture, then as the sound goes. The links follow as the device groups them. */
Arrangement arrange (WavetablePlugin& w)
{
    Arrangement a { nullptr, {}, w.volume, 4 };
    for (const auto* id : { "A", "B" })
    {
        const auto& osc = w.oscillators[a.blocks.size()];
        a.blocks.push_back ({ juce::String ("Oscillator ") + id, 3, { { osc.table, {}, {}, 2 }, { osc.place, number }, { osc.warp, {}, {}, 2 }, { osc.amount, number },
                                                                     { osc.semitones, ControlForm::stepper }, { osc.fine, number }, { osc.level, number } } });
    }
    a.blocks.push_back ({ "Thickness", 2, { { w.unison }, { w.detune, number }, { w.spread, number }, { w.sub, number }, { w.noise, number } } });
    a.blocks.push_back ({ "Filter", 3, { { w.filterType, {}, {}, 2 }, { w.drive, number }, { w.cutoff }, { w.resonance }, { w.filterKeys } } });
    a.blocks.push_back ({ "Volume", 2, { { w.attack, number }, { w.decay, number }, { w.sustain, number }, { w.release, number }, { w.velocity, number } } });
    a.blocks.push_back ({ "Playing", 1, { { w.mono }, { w.glide, number } } });
    a.blocks.push_back ({ "Envelope 2", 2, { { w.attack2, number }, { w.decay2, number }, { w.sustain2, number }, { w.release2, number } } });
    for (size_t i = 0; i < w.lfos.size(); ++i)
        a.blocks.push_back ({ "LFO " + juce::String (i + 1), 2, { { w.lfos[i].wave, {}, {}, 2 }, { w.lfos[i].sync }, { w.lfos[i].note }, { w.lfos[i].speed, number },
                                                                 { w.lfos[i].restart, {}, {}, 2 }, { w.lfos[i].rise, number } } });
    return a;
}

/** Tone large, then which keyboard it is and how it's struck, and what moves it. */
Arrangement arrange (KeysPlugin& k)
{
    return { k.tone, { { {}, 3, { { k.kind, {}, {}, 3 }, { k.hammer, number }, { k.length, number }, { k.release, number }, { k.velocity, number }, { k.tune, number } } },
                       { "Movement", 1, { { k.tremolo, number }, { k.tremoloSpeed, number }, { k.width, number } } } }, k.volume };
}

/** The table of the device, if it's one of these. */
template <typename... Types>
Arrangement arrangementOf (te::Plugin& plugin)
{
    Arrangement found;
    const auto look = [&] (auto* device)
    {
        if (device != nullptr)
            found = arrange (*device);
    };
    (look (dynamic_cast<Types*> (&plugin)), ...);
    return found;
}
} // namespace

std::unique_ptr<DeviceLayout> DeviceLayout::forPlugin (te::Plugin& plugin, DeviceFace* face)
{
    if (auto* eq = dynamic_cast<EqPlugin*> (&plugin); eq != nullptr && face != nullptr)
        return std::make_unique<EqLayout> (*eq, *face);
    return std::make_unique<BlockLayout> (plugin, face, arrangementOf<CompressorPlugin, LimiterPlugin, GatePlugin, ReverbPlugin, ChorusPlugin, PhaserPlugin, CrusherPlugin, PitchPlugin, UtilityPlugin, FilterPlugin, DelayPlugin, SaturatorPlugin, TremoloPlugin, SynthPlugin, ChordPlugin, ScalePlugin, ArpPlugin, RandomiserPlugin, NoteEchoPlugin, VocoderPlugin, SamplerPlugin, WavetablePlugin, KeysPlugin> (plugin));
}
} // namespace wwd
