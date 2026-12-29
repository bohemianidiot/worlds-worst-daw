#include "TestEngine.h"
#include "engine/Devices.h"
#include "engine/Effects.h"
#include "engine/Instruments.h"
#include "engine/MixDevices.h"
#include "engine/Modulation.h"
#include "engine/Song.h"
#include "engine/Tracks.h"
#include "ui/DeviceLayout.h"
#include "ui/theme/ThemeLookAndFeel.h"
#include "ui/theme/ThemeManager.h"

namespace te = wwd::te;
using wwd::ControlForm;

namespace
{
juce::MouseEvent mouse (juce::Component& c, juce::Point<float> at, juce::Point<float> from, bool dragged, int clicks = 1)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, from, now, clicks, dragged };
}

void drag (juce::Component& c, juce::Point<float> from, juce::Point<float> to)
{
    c.mouseDown (mouse (c, from, from, false));
    c.mouseDrag (mouse (c, to, from, true));
    c.mouseUp (mouse (c, to, from, true));
}

void click (juce::Component& c, juce::Point<float> at)
{
    c.mouseDown (mouse (c, at, at, false));
    c.mouseUp (mouse (c, at, at, false));
}

template <typename Type>
Type* childOf (juce::Component& c)
{
    for (auto* child : c.getChildren())
        if (auto* found = dynamic_cast<Type*> (child))
            return found;
    return nullptr;
}
} // namespace

/** The kit a device's card is made of (device-kit.md). */
class DeviceKitTest final : public juce::UnitTest
{
public:
    DeviceKitTest() : UnitTest ("Device kit: the forms of controls, handles, layouts", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        wwd::ThemeLookAndFeel lookAndFeel;
        lookAndFeel.apply (wwd::ThemeManager::graphite());
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Kit").getChildFile ("Kit.wwdsong"));
            auto& track = *te::getAudioTracks (song.getEdit())[0];
            const auto create = [&] (const char* type)
            {
                auto plugin = song.getEdit().getPluginCache().createNewPlugin (type, {});
                track.pluginList.insertPlugin (plugin, 0, nullptr);
                return plugin;
            };
            forms (create);
            clicks (song.getEdit(), create);
            fields (song.getEdit(), create);
            handles (song.getEdit(), create);
            plans();
            eqLayout (create);
        }
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

private:
    template <typename Create>
    void forms (const Create& create)
    {
        beginTest ("Each setting gets the form that fits it");
        auto synthPlugin = create (wwd::SynthPlugin::xmlTypeName), filterPlugin = create (wwd::FilterPlugin::xmlTypeName), delayPlugin = create (wwd::DelayPlugin::xmlTypeName),
             eqPlugin = create (wwd::EqPlugin::xmlTypeName);
        auto& filter = dynamic_cast<wwd::FilterPlugin&> (*filterPlugin);
        auto& delay = dynamic_cast<wwd::DelayPlugin&> (*delayPlugin);
        auto& eq = dynamic_cast<wwd::EqPlugin&> (*eqPlugin);
        expect (wwd::usualForm (*filter.cutoff) == ControlForm::dial);
        expect (wwd::usualForm (*filter.mode) == ControlForm::pictures);
        expect (wwd::usualForm (*delay.pingPong) == ControlForm::onOff);
        expect (wwd::usualForm (*delay.sync) == ControlForm::twoWay);
        expect (wwd::usualForm (*delay.note) == ControlForm::list);
        expect (wwd::usualForm (*eq.bands[0].q) == ControlForm::twoWay);
        expect (wwd::twoWayWords (*eq.bands[0].q) == juce::StringArray ({ "12", "24" }), "the unit they share is left out");
        int waves = 0, steppers = 0;
        for (auto* p : synthPlugin->getAutomatableParameters())
        {
            waves += wwd::usualForm (*p) == ControlForm::pictures && wwd::choicesOf (*p).contains ("Saw") ? 1 : 0;
            steppers += wwd::usualForm (*p) == ControlForm::stepper ? 1 : 0;
        }
        expectGreaterOrEqual (waves, 2, "both oscillators' waves");
        expectGreaterThan (steppers, 0, "octaves and copies");

        juce::Component drawn;
        for (const auto& device : wwd::stockDevices())
        {
            auto plugin = create (device.type);
            for (auto* p : plugin->getAutomatableParameters())
            {
                const auto form = wwd::usualForm (*p);
                const auto choices = wwd::choicesOf (*p);
                const auto name = plugin->getName() + ", " + p->getParameterName();
                expect (! wwd::hasTwoStates (*p) || form == ControlForm::onOff || form == ControlForm::twoWay, name);
                for (const auto* drawnOne : { "Saw", "Notch", "Low pass", "Low 12" })
                    expect (! choices.contains (drawnOne) || form == ControlForm::pictures, name + ": every one of them has a picture");
            }
        }
        for (auto* p : synthPlugin->getAutomatableParameters())
            for (const auto& choice : wwd::choicesOf (*p))
                if (const auto picture = wwd::pictureOf (choice); picture.isNotEmpty())
                    expect (! wwd::iconNamed (wwd::ThemeLookAndFeel::theme (drawn), picture).line.isEmpty(), choice);
    }

    template <typename Create>
    void clicks (te::Edit& edit, const Create& create)
    {
        beginTest ("A click on a two-way's other half takes it, on the same half does nothing; pictures in a row are each a click");
        auto delayPlugin = create (wwd::DelayPlugin::xmlTypeName), filterPlugin = create (wwd::FilterPlugin::xmlTypeName);
        auto& sync = *dynamic_cast<wwd::DelayPlugin&> (*delayPlugin).sync;
        auto& mode = *dynamic_cast<wwd::FilterPlugin&> (*filterPlugin).mode;
        sync.setNormalisedParameter (0.0f, juce::sendNotification);
        edit.getUndoManager().clearUndoHistory();
        wwd::Knob timing (sync);
        timing.setBounds (0, 0, 120, 68);
        auto& halves = *childOf<wwd::ChoiceButton> (timing);
        expect (halves.showsAll());
        const auto middle = (float) halves.getHeight() / 2.0f, right = (float) halves.getWidth() - 6.0f;
        click (halves, { 6.0f, middle });
        expect (wwd::baseNormalised (sync) < 0.5f && ! edit.getUndoManager().canUndo());
        click (halves, { right, middle });
        expect (wwd::baseNormalised (sync) >= 0.5f);
        wwd::undo (edit);
        expect (wwd::baseNormalised (sync) < 0.5f, "one undo step");
        expect (timing.keyPressed (juce::KeyPress (juce::KeyPress::returnKey)));
        expect (wwd::baseNormalised (sync) >= 0.5f, "Enter flips it");

        wwd::Knob type (mode);
        type.setBounds (0, 0, 160, 68);
        auto& row = *childOf<wwd::ChoiceButton> (type);
        expect (row.showsAll());
        click (row, { (float) row.getWidth() * 0.6f, middle });
        expectEquals (juce::roundToInt (mode.getCurrentValue()), 2, "the third of four");
        type.setBounds (0, 0, 68, 68);
        expect (row.showsOnePicture(), "no room for four");
    }

    template <typename Create>
    void fields (te::Edit& edit, const Create& create)
    {
        beginTest ("A stepper's ends step by one and stop at the range; a drag moves whole steps, one undo step");
        auto plugin = create (wwd::PitchPlugin::xmlTypeName);
        te::AutomatableParameter::Ptr steps;
        for (auto* p : plugin->getAutomatableParameters())
            if (steps == nullptr && wwd::usualForm (*p) == ControlForm::stepper)
                steps = p;
        expect (steps != nullptr);
        if (steps == nullptr)
            return;
        const auto before = steps->getCurrentValue();
        wwd::Knob knob (*steps);
        knob.setBounds (0, 0, 80, 68);
        auto& dial = *childOf<wwd::Dial> (knob);
        const auto middle = (float) dial.getHeight() / 2.0f;
        click (dial, { (float) dial.getWidth() - 4.0f, middle });
        expectWithinAbsoluteError (steps->getCurrentValue(), before + 1.0f, 0.001f);
        click (dial, { 4.0f, middle });
        expectWithinAbsoluteError (steps->getCurrentValue(), before, 0.001f);
        edit.getUndoManager().beginNewTransaction();
        const auto centre = (float) dial.getWidth() / 2.0f;
        drag (dial, { centre, middle }, { centre, middle - 40.0f });
        expectGreaterThan (steps->getCurrentValue(), before);
        expectWithinAbsoluteError (steps->getCurrentValue(), std::round (steps->getCurrentValue()), 0.001f);
        wwd::undo (edit);
        expectWithinAbsoluteError (steps->getCurrentValue(), before, 0.001f);
        steps->setParameter (steps->getValueRange().getEnd(), juce::sendNotification);
        knob.refresh();
        click (dial, { (float) dial.getWidth() - 4.0f, middle });
        expectWithinAbsoluteError (steps->getCurrentValue(), steps->getValueRange().getEnd(), 0.001f);

        beginTest ("A number and a fader are dragged like a dial, and a press alone moves neither");
        auto eqPlugin = create (wwd::EqPlugin::xmlTypeName);
        auto& eq = dynamic_cast<wwd::EqPlugin&> (*eqPlugin);
        for (const auto form : { ControlForm::number, ControlForm::fader })
        {
            auto& param = *eq.output;
            param.setParameter (0.0f, juce::sendNotification);
            wwd::Knob control (param, {}, form);
            control.setBounds (0, 0, 68, form == ControlForm::number ? 24 : 160);
            auto& part = *childOf<wwd::Dial> (control);
            const juce::Point<float> at ((float) part.getWidth() / 2.0f, (float) part.getHeight() * 0.75f);
            click (part, at);
            expectWithinAbsoluteError (param.getCurrentValue(), 0.0f, 0.001f);
            drag (part, at, at.translated (0.0f, -30.0f));
            expectGreaterThan (param.getCurrentValue(), 0.5f);
        }
    }

    template <typename Create>
    void handles (te::Edit& edit, const Create& create)
    {
        beginTest ("A handle: a press picks it, a drag turns both its settings as one undo step, the wheel and a double-click theirs");
        auto plugin = create (wwd::EqPlugin::xmlTypeName);
        auto& eq = dynamic_cast<wwd::EqPlugin&> (*plugin);
        auto face = wwd::DeviceFace::forPlugin (*plugin);
        face->setSize (400, 160);
        expectEquals ((int) face->getHandles().size(), 6);
        juce::Component& c = *face;
        auto& bell = eq.bands[2];
        const auto frequency = bell.frequency->getCurrentValue(), q = bell.q->getCurrentValue();
        const auto at = face->centreOf (face->getHandles()[2]);
        int picks = 0;
        face->onPick = [&] { ++picks; };
        edit.getUndoManager().beginNewTransaction();
        drag (c, at, at.translated (20.0f, -30.0f));
        expectEquals (face->getPickedHandle(), 2);
        expectEquals (picks, 1);
        expectGreaterThan (bell.frequency->getCurrentValue(), frequency);
        expectGreaterThan (bell.gain->getCurrentValue(), 1.0f);
        const auto now = face->centreOf (face->getHandles()[2]);
        expectWithinAbsoluteError (now.x, at.x + 20.0f, 0.5f, "it stays under the mouse");
        expectWithinAbsoluteError (now.y, at.y - 30.0f, 0.5f);
        wwd::undo (edit);
        expectWithinAbsoluteError (bell.frequency->getCurrentValue(), frequency, 0.5f);
        expectWithinAbsoluteError (bell.gain->getCurrentValue(), 0.0f, 0.001f);

        juce::MouseWheelDetails wheel {};
        wheel.deltaY = 0.2f;
        c.mouseWheelMove (mouse (c, at, at, false), wheel);
        expectGreaterThan (bell.q->getCurrentValue(), q);
        c.mouseDoubleClick (mouse (c, at, at, false, 2));
        expect (! eq.isOn (2));
        const auto cut = face->centreOf (face->getHandles()[0]);
        drag (c, cut, cut.translated (30.0f, -40.0f));
        expectWithinAbsoluteError (face->centreOf (face->getHandles()[0]).y, cut.y, 0.01f, "a cut has no gain to drag");
    }

    void plans()
    {
        beginTest ("A card: the picture beside the controls while it's low, over them in sensible proportions when it's tall");
        const auto controls = [] (int rows) { return (12 + rows - 1) / rows * 68; };   // twelve knobs
        const auto low = wwd::planCard (140, 204, 8, 18, 68, controls);
        expect (low.picture == juce::Rectangle<int> (0, 0, 204, 140));
        expectEquals (low.controls.getX(), 212);
        expectEquals (low.width, 212 + 12 * 68);
        for (const auto height : { 205, 300, 600, 1000 })
        {
            const auto tall = wwd::planCard (height, 204, 8, 18, 68, controls);
            expect (tall.picture.getHeight() <= height / 2 && tall.picture.getHeight() * 5 <= tall.picture.getWidth() * 3, juce::String (height));
            expect (tall.controls.getY() >= tall.picture.getBottom() && tall.controls.getBottom() == height);
            expect (18 + tall.rows * 68 <= tall.controls.getHeight(), "every row fits");
            expect (controls (tall.rows) <= tall.width);
        }
        expectEquals (wwd::planCard (600, 0, 8, 0, 68, controls).rows, 8, "no picture: the controls have it all");
    }

    template <typename Create>
    void eqLayout (const Create& create)
    {
        beginTest ("The EQ's card: the picked band's controls when it's low, every band's when it's tall, nothing over anything else");
        auto plugin = create (wwd::EqPlugin::xmlTypeName);
        auto& eq = dynamic_cast<wwd::EqPlugin&> (*plugin);
        juce::Component card;
        auto face = wwd::DeviceFace::forPlugin (*plugin);
        auto layout = wwd::DeviceLayout::forPlugin (*plugin, face.get());
        expect (layout != nullptr);
        std::vector<std::unique_ptr<wwd::Knob>> knobs;
        for (auto* p : wwd::shownParameters (*plugin))
            card.addAndMakeVisible (*knobs.emplace_back (layout->makeKnob (*p, {})));
        const auto shown = [&]
        {
            std::vector<wwd::Knob*> all;
            for (auto& k : knobs)
                if (k->isVisible())
                    all.push_back (k.get());
            return all;
        };
        for (const auto height : { 120, 140, 240, 600 })
        {
            const juce::Rectangle<int> area (8, 30, layout->widthFor (height), height);
            layout->place (area, knobs);
            expectEquals ((int) shown().size(), height < 200 ? 5 : (int) knobs.size(), juce::String (height));
            std::vector<juce::Rectangle<int>> taken { face->getBounds() };
            for (auto* k : shown())
                taken.push_back (k->getBounds());
            for (auto* button : layout->getChildren())
                taken.push_back (button->getBounds());
            for (size_t i = 0; i < taken.size(); ++i)
            {
                expect (area.contains (taken[i]) && ! taken[i].isEmpty(), juce::String (height));
                for (size_t j = i + 1; j < taken.size(); ++j)
                    expect (! taken[i].intersects (taken[j]), juce::String (height));
            }
        }

        // Low again: each band's button brings its controls.
        const juce::Rectangle<int> area (0, 0, layout->widthFor (140), 140);
        layout->onRearrange = [&] { layout->place (area, knobs); };
        std::set<te::AutomatableParameter*> reached;
        for (int band = 0; band < 6; ++band)
        {
            dynamic_cast<juce::Button&> (*layout->getChildComponent (band)).onClick();
            expectEquals (face->getPickedHandle(), band);
            for (auto* k : shown())
                reached.insert (&k->getParameter());
        }
        expectEquals ((int) reached.size(), (int) knobs.size(), "nothing is out of reach");
        expect (shown().front()->keyPressed (juce::KeyPress (juce::KeyPress::leftKey)));
        expectEquals (face->getPickedHandle(), 4, "nor from the keys: before a band's first control is the band before");
        expect (shown().back()->keyPressed (juce::KeyPress (juce::KeyPress::rightKey)));
        expectEquals (face->getPickedHandle(), 5);
        expect (reached.count (eq.output.get()) == 1);
        layout.reset();   // before the picture it holds
    }
};
const DeviceKitTest deviceKitTest;
