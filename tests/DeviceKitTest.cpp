#include "TestEngine.h"
#include "engine/Devices.h"
#include "engine/Effects.h"
#include "engine/Instruments.h"
#include "engine/MidiEffects.h"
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
juce::MouseEvent mouse (juce::Component& c, juce::Point<float> at, juce::Point<float> from, bool dragged, int clicks = 1,
                        juce::ModifierKeys mods = juce::ModifierKeys::leftButtonModifier)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), at, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, from, now, clicks, dragged };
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
            everyCard (create);
            pictures (song.getEdit(), create);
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
        for (auto* p : plugin->getAutomatableParameters())   // also where the dial's middle isn't the range's
            if (const auto usual = p->getDefaultValue())
            {
                wwd::Knob any (*p);
                expectWithinAbsoluteError ((float) childOf<wwd::Dial> (any)->getDoubleClickReturnValue(), p->valueRange.convertTo0to1 (*usual), 0.001f, p->getParameterName());
            }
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
        const auto turn = [&] (juce::Component& on, juce::Point<float> where)
        {
            for (int i = 0; i < 3; ++i)   // as a touchpad sends them
                on.mouseWheelMove (mouse (on, where, where, false, 1, {}), wheel);   // no button held
        };
        turn (c, at);
        expectGreaterThan (bell.q->getCurrentValue(), q);
        wwd::undo (edit);
        expectWithinAbsoluteError (bell.q->getCurrentValue(), q, 0.001f, "one undo goes back to before the turn");
        turn (c, at);
        const auto once = bell.q->getCurrentValue();
        c.mouseExit (mouse (c, at, at, false));
        turn (c, at);
        wwd::undo (edit);
        expectWithinAbsoluteError (bell.q->getCurrentValue(), once, 0.001f, "a second visit is a second step");

        wwd::Knob knob (*eq.output);
        knob.setBounds (0, 0, 68, 90);
        juce::Component& dial = *childOf<wwd::Dial> (knob);
        const auto level = eq.output->getCurrentValue();
        turn (dial, dial.getLocalBounds().toFloat().getCentre());
        expectGreaterThan (eq.output->getCurrentValue(), level);
        wwd::undo (edit);
        expectWithinAbsoluteError (eq.output->getCurrentValue(), level, 0.001f, "a knob's too");
        c.mouseDoubleClick (mouse (c, at, at, false, 2));
        expect (! eq.isOn (2));
        const auto cut = face->centreOf (face->getHandles()[0]);
        drag (c, cut, cut.translated (30.0f, -40.0f));
        expectWithinAbsoluteError (face->centreOf (face->getHandles()[0]).y, cut.y, 0.01f, "a cut has no gain to drag");
    }

    void plans()
    {
        beginTest ("A card: the picture beside the controls while it's low, over them in sensible proportions when it's tall");
        const auto controls = [] (int height, bool) { const auto rows = std::max (1, height / 68); return (12 + rows - 1) / rows * 68; };   // twelve knobs
        const auto low = wwd::planCard (140, 204, 8, controls);
        expect (low.picture == juce::Rectangle<int> (0, 0, 204, 140));
        expectEquals (low.controls.getX(), 212);
        expectEquals (low.width, 212 + 6 * 68);
        expect (! low.tall);
        for (const auto height : { 205, 300, 600, 1000 })
        {
            const auto tall = wwd::planCard (height, 204, 8, controls);
            expect (tall.tall);
            expect (tall.picture.getHeight() <= height / 2 && tall.picture.getHeight() * 5 <= tall.picture.getWidth() * 3, juce::String (height));
            expect (tall.controls.getY() >= tall.picture.getBottom() && tall.controls.getBottom() == height);
            expect (controls (tall.controls.getHeight(), true) <= tall.width);
        }
        expectEquals (wwd::planCard (600, 204, 8, controls, 900).picture.getWidth(), 900, "a card that's wider anyway: the picture fills it");
        const auto bare = wwd::planCard (600, 0, 8, controls);
        expect (! bare.tall && bare.controls == juce::Rectangle<int> (0, 0, 2 * 68, 600), "no picture: the controls have it all");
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
            layout->place (area);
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
        layout->onRearrange = [&] { layout->place (area); };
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

    template <typename Create>
    void everyCard (const Create& create)
    {
        beginTest ("Every stock device's card, low and tall: nothing over anything else or out of the card, and every control in it");
        std::set<juce::String> seen;
        for (const auto& device : wwd::stockDevices())
        {
            auto plugin = create (device.type);
            auto& stock = dynamic_cast<wwd::StockPlugin&> (*plugin);
            seen.insert (stock.getName());
            juce::Component card;
            auto face = wwd::DeviceFace::forPlugin (*plugin);
            if (face != nullptr)
                card.addAndMakeVisible (*face);
            auto layout = wwd::DeviceLayout::forPlugin (*plugin, face.get());
            card.addAndMakeVisible (*layout, 0);
            std::vector<std::unique_ptr<wwd::Knob>> knobs;
            for (auto* p : wwd::shownParameters (*plugin))
            {
                if (stock.sectionOf (*p).isNotEmpty())
                    stock.setSectionFolded (stock.sectionOf (*p), false);
                if (stock.isInUse (*p))
                    card.addAndMakeVisible (*knobs.emplace_back (layout->makeKnob (*p, stock.labelOf (*p))));
            }
            if (stock.getName() == "EQ")   // one band at a time: its own test
                continue;
            for (const auto height : { 120, 162, 320, 700 })
            {
                const auto name = stock.getName() + " at " + juce::String (height);
                const juce::Rectangle<int> area (8, 30, layout->widthFor (height), height);
                layout->place (area);
                std::vector<juce::Rectangle<int>> taken;
                if (face != nullptr)
                    taken.push_back (face->getBounds());
                for (auto& k : knobs)
                {
                    expect (k->isVisible(), name + ": " + k->getParameter().getParameterName());
                    taken.push_back (k->getBounds());
                }
                for (auto* title : layout->getChildren())
                    if (title->isVisible())
                        taken.push_back (title->getBounds());
                for (size_t i = 0; i < taken.size(); ++i)
                {
                    expect (area.contains (taken[i]) && ! taken[i].isEmpty(), name + ": " + taken[i].toString() + " in " + area.toString());
                    for (size_t j = i + 1; j < taken.size(); ++j)
                        expect (! taken[i].intersects (taken[j]), name + ": " + taken[i].toString() + " over " + taken[j].toString());
                }
            }
            layout.reset();
        }
        for (const auto* name : { "Compressor", "Filter", "Delay", "Saturator", "Tremolo", "Synth", "Chord" })
            expect (seen.count (name) == 1, juce::String (name) + " was looked at");
    }

    template <typename Create>
    void pictures (te::Edit& edit, const Create& create)
    {
        beginTest ("The pictures' handles stay under the mouse, and a drag is one undo step");
        const auto pull = [&] (te::Plugin& plugin, size_t handle, juce::Point<float> by, bool across, bool up)
        {
            auto face = wwd::DeviceFace::forPlugin (plugin);
            face->setSize (400, 200);
            const auto name = plugin.getName() + ", handle " + juce::String ((int) handle);
            expectGreaterThan ((int) face->getHandles().size(), (int) handle, name);
            const auto at = face->centreOf (face->getHandles()[handle]);
            edit.getUndoManager().beginNewTransaction();
            drag (*face, at, at + by);
            const auto now = face->centreOf (face->getHandles()[handle]);
            expectWithinAbsoluteError (now.x, at.x + (across ? by.x : 0.0f), 1.5f, name);
            expectWithinAbsoluteError (now.y, at.y + (up ? by.y : 0.0f), 1.5f, name);
            wwd::undo (edit);
            const auto back = face->centreOf (face->getHandles()[handle]);
            expectWithinAbsoluteError (back.x, at.x, 0.5f, name);
            expectWithinAbsoluteError (back.y, at.y, 0.5f, name);
        };
        auto compressor = create (wwd::CompressorPlugin::xmlTypeName), filter = create (wwd::FilterPlugin::xmlTypeName), delayPlugin = create (wwd::DelayPlugin::xmlTypeName),
             tremolo = create (wwd::TremoloPlugin::xmlTypeName), synth = create (wwd::SynthPlugin::xmlTypeName), chordPlugin = create (wwd::ChordPlugin::xmlTypeName);
        auto limiter = create (wwd::LimiterPlugin::xmlTypeName), gate = create (wwd::GatePlugin::xmlTypeName), reverb = create (wwd::ReverbPlugin::xmlTypeName);
        pull (*limiter, 0, { 10.0f, 20.0f }, false, true);
        pull (*gate, 0, { 10.0f, 30.0f }, false, true);
        pull (*gate, 1, { 0.0f, -30.0f }, false, true);
        pull (*reverb, 0, { 30.0f, -10.0f }, true, true);
        pull (*compressor, 0, { 10.0f, 30.0f }, false, true);
        pull (*filter, 0, { 40.0f, -10.0f }, true, true);
        pull (*tremolo, 0, { 20.0f, 20.0f }, true, true);
        pull (*synth, 0, { 25.0f, 10.0f }, true, false);
        pull (*synth, 1, { 15.0f, 30.0f }, true, true);
        pull (*synth, 2, { -20.0f, -10.0f }, true, true);
        auto& delay = dynamic_cast<wwd::DelayPlugin&> (*delayPlugin);
        delay.sync->setParameter (0.0f, juce::sendNotification);
        pull (delay, 0, { 30.0f, 20.0f }, true, true);
        pull (delay, 1, { 0.0f, -20.0f }, false, true);
        delay.pingPong->setParameter (1.0f, juce::sendNotification);
        pull (delay, 1, { 0.0f, 10.0f }, false, true);
        delay.pingPong->setParameter (0.0f, juce::sendNotification);
        delay.sync->setParameter (1.0f, juce::sendNotification);
        {
            auto face = wwd::DeviceFace::forPlugin (delay);
            face->setSize (400, 200);
            const auto at = face->centreOf (face->getHandles()[0]);
            const auto before = delay.note->getCurrentValue();
            drag (*face, at, at.translated (60.0f, 0.0f));
            expectGreaterThan (delay.note->getCurrentValue(), before, "in the song's time it takes the nearest note");
        }

        beginTest ("The Arpeggiator's order, which its picture and its notes share; Scale: a click on a key makes it the home note");
        const auto order = [] (int style) { juce::String all; for (int i = 0; i < 6; ++i) all << wwd::ArpPlugin::placeOf (style, i, 4); return all; };
        expectEquals (order (wwd::ArpPlugin::up), juce::String ("012301"));
        expectEquals (order (wwd::ArpPlugin::down), juce::String ("321032"));
        expectEquals (order (wwd::ArpPlugin::upDown), juce::String ("012321"));
        expectEquals (wwd::ArpPlugin::placeOf (wwd::ArpPlugin::upDown, 5, 1), 0, "one note");
        {
            auto scalePlugin = create (wwd::ScalePlugin::xmlTypeName);
            auto& scale = dynamic_cast<wwd::ScalePlugin&> (*scalePlugin);
            auto keys = wwd::DeviceFace::forPlugin (scale);
            keys->setSize (320, 100);
            edit.getUndoManager().beginNewTransaction();
            click (*keys, { 320.0f * 8.5f / 15.0f, 86.0f });   // the second octave's D
            expectEquals (juce::roundToInt (scale.root->getCurrentValue()), 2);
            wwd::undo (edit);
            expectEquals (juce::roundToInt (scale.root->getCurrentValue()), 0);
        }

        beginTest ("Chord: a click on a key adds it or takes it out, one undo step");
        auto& chord = dynamic_cast<wwd::ChordPlugin&> (*chordPlugin);   // Major: 0, 4, 7
        auto face = wwd::DeviceFace::forPlugin (chord);
        face->setSize (320, 100);
        const auto white = [&] (float n) { return juce::Point<float> ((float) face->getWidth() * (n + 0.5f) / 15.0f, (float) face->getHeight() - 14.0f); };   // two octaves and a C
        const auto notes = [&]
        {
            const auto all = chord.notes();
            juce::StringArray out;
            for (size_t i = 0; i < all.count; ++i)
                out.add (juce::String (all.steps[i]));
            return out.joinIntoString (" ");
        };
        expectEquals (notes(), juce::String ("0 4 7"));
        edit.getUndoManager().beginNewTransaction();
        click (*face, white (6.0f));   // B
        expectEquals (notes(), juce::String ("0 4 7 11"));
        expectEquals (juce::roundToInt (chord.chord->getCurrentValue()), 0, "now your own");
        click (*face, white (2.0f));   // E
        expectEquals (notes(), juce::String ("0 7 11"));
        wwd::undo (edit);
        expectEquals (notes(), juce::String ("0 4 7 11"));
        wwd::undo (edit);
        expectEquals (notes(), juce::String ("0 4 7"));
        expectEquals (juce::roundToInt (chord.chord->getCurrentValue()), 3);
        click (*face, white (0.0f));
        expectEquals (notes(), juce::String ("0 4 7"), "the key you play is always there");
        chord.inversion->setParameter (2.0f, juce::sendNotification);
        expectEquals (notes(), juce::String ("7 12 16"));
        click (*face, white (2.0f));   // the E that Inversion had moved up
        expectEquals (notes(), juce::String ("0 4 7 16"), "a click lights the key it's on, whatever Inversion was");
        click (*face, white (9.0f));   // the high E
        expectEquals (notes(), juce::String ("0 4 7"));
    }
};
const DeviceKitTest deviceKitTest;
