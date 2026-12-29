#include "DeviceLayout.h"
#include "engine/MixDevices.h"

namespace wwd
{
CardPlan planCard (int height, int pictureWidth, int gap, int titles, int row, const std::function<int (int)>& controlsWidth)
{
    CardPlan plan;
    const auto rowsIn = [&] (int room) { return std::max (1, (room - titles) / row); };
    if (pictureWidth == 0 || height <= pictureWidth)
    {
        const auto left = pictureWidth > 0 ? pictureWidth + gap : 0;
        plan.rows = rowsIn (height);
        const auto controls = controlsWidth (plan.rows);
        plan.width = left + controls;
        plan.picture = { 0, 0, pictureWidth, height };
        plan.controls = { left, 0, controls, height };
        return plan;
    }
    plan.rows = rowsIn (height - height / 2 - gap);
    plan.width = std::max (pictureWidth, controlsWidth (plan.rows));
    plan.picture = { 0, 0, plan.width, std::min (height / 2, tallestPicture (plan.width)) };
    plan.controls = { 0, plan.picture.getBottom() + gap, plan.width, height - plan.picture.getBottom() - gap };
    return plan;
}

namespace
{
/** The curve over its bands: low, one row for the band picked; tall, a column for each. Its level at the right end. */
class EqLayout final : public DeviceLayout
{
public:
    EqLayout (EqPlugin& p, DeviceFace& f) : eq (p), face (f)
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
        {
            auto fader = std::make_unique<Knob> (param, label, ControlForm::fader);
            fader->setMeter (std::make_unique<LevelMeter> ([device = te::makeSafeRef (eq)] (int side) { return device != nullptr ? device->heard.takePeak (side) : 0.0f; }, "devices/meter"));
            return keep (std::move (fader));
        }
        const auto usual = usualForm (param);
        return keep (std::make_unique<Knob> (param, label, usual == ControlForm::dial ? ControlForm::number : usual));
    }

    int widthFor (int) const override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return bandsWidth (t) + t.space.m + t.size.knobCell;
    }

    void place (juce::Rectangle<int> area, const std::vector<std::unique_ptr<Knob>>& knobs) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto knobFor = [&] (const te::AutomatableParameter::Ptr& p) -> Knob*
        {
            for (auto& knob : knobs)
                if (&knob->getParameter() == p.get())
                    return knob.get();
            return nullptr;
        };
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
    std::vector<std::unique_ptr<PictureButton>> buttons;
    std::vector<juce::Component::SafePointer<Knob>> made;   // in order

    /** With the keys, past the last control shown is the next band's first, and before the first the previous one's last. */
    std::unique_ptr<Knob> keep (std::unique_ptr<Knob> knob)
    {
        made.erase (std::remove (made.begin(), made.end(), nullptr), made.end());
        made.push_back (knob.get());
        knob->onPastEnd = [this] (int way)
        {
            const auto next = face.getPickedHandle() + way;
            const auto allShown = std::all_of (made.begin(), made.end(), [] (auto& k) { return k == nullptr || k->isVisible(); });
            if (allShown || ! juce::isPositiveAndBelow (next, (int) eq.bands.size()))
                return;
            face.pickHandle (next);
            Knob* to = nullptr;
            for (auto& k : made)
                if (k != nullptr && k->isVisible() && (to == nullptr || (way < 0 && &k->getParameter() != eq.output.get())))
                    to = k.getComponent();
            if (to != nullptr)
                to->takeKeys();
        };
        return knob;
    }

    /** The wider of the two arrangements, so pulling the panel taller doesn't push the cards after it about. */
    int bandsWidth (const Theme& t) const
    {
        const auto bands = (int) eq.bands.size();
        return std::max (bands * (t.size.knobCell + t.space.xxs),
                         bands * (t.size.row + t.space.xxs) + 2 * t.space.s + t.size.switchWidth + 3 * (t.size.knobCell + t.space.xxs));
    }
};
} // namespace

std::unique_ptr<DeviceLayout> DeviceLayout::forPlugin (te::Plugin& plugin, DeviceFace* face)
{
    if (auto* eq = dynamic_cast<EqPlugin*> (&plugin); eq != nullptr && face != nullptr)
        return std::make_unique<EqLayout> (*eq, *face);
    return nullptr;
}
} // namespace wwd
