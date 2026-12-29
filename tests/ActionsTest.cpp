#include "ui/Shortcuts.h"
#include <regex>

namespace
{
class ActionsTest final : public juce::UnitTest
{
public:
    ActionsTest() : UnitTest ("Named actions: the list, who runs them, the palette's search", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("Every action is listed once, with a category.name id, a name, a category and keys no other action has");
        {
            std::set<juce::String> ids;
            std::map<juce::String, juce::String> keyOwner;
            const std::regex shape (R"(^[a-z]+\.[A-Za-z0-9]+$)");
            for (const auto& a : wwd::allActions())
            {
                expect (ids.insert (a.id).second, "listed twice: " + a.id);
                expect (std::regex_match (a.id.toStdString(), shape), "id shape: " + a.id);
                expect (a.name.isNotEmpty() && a.category.isNotEmpty() && a.description.isNotEmpty(), "unnamed: " + a.id);
                expect (wwd::findAction (a.id) == &a);
                for (const auto& key : a.keys)
                {
                    const auto text = key.getTextDescription();
                    const auto [owner, isNew] = keyOwner.emplace (text, a.id);
                    expect (isNew, text + " is both " + owner->second + " and " + a.id);
                }
            }
            expect (wwd::findAction ("no.suchAction") == nullptr);
        }

        beginTest ("A shortcut can be changed, taken from another action, given back and kept in text (the shortcut editor)");
        {
            const auto ctrl = juce::ModifierKeys::commandModifier;
            const juce::KeyPress d ('d', ctrl, 0), k ('k', ctrl, 0), del (juce::KeyPress::deleteKey);
            wwd::Shortcuts keys;
            expectEquals (keys.ownerOf (d), juce::String ("edit.duplicate"));
            expect (keys.toText().isEmpty());

            expect (keys.assign ("edit.split", k, true).isEmpty(), "a free key");
            expectEquals (keys.keysOf ("edit.split").size(), 2);
            expectEquals (keys.assign ("clip.newChanceRoll", d, false), juce::String ("edit.duplicate"));
            expect (keys.keysOf ("edit.duplicate").isEmpty() && keys.ownerOf (d) == "clip.newChanceRoll");
            keys.removeKey ("edit.delete", del);
            expectEquals (keys.keysOf ("edit.delete").size(), 1);
            expect (keys.assign ("edit.split", juce::KeyPress (juce::KeyPress::escapeKey), false).isEmpty());
            expectEquals (keys.keysOf ("edit.split").size(), 2, "Esc can't be a shortcut");

            wwd::Shortcuts again;
            again.fromText (keys.toText());
            for (const auto& a : wwd::allActions())
                expect (again.keysOf (a.id) == keys.keysOf (a.id), a.id);
            const auto key = "<KEY key=\"" + d.getTextDescription() + "\"/></ACTION>";   // "command + D" on the Mac
            again.fromText ("<SHORTCUTS><ACTION name=\"no.suchAction\">" + key + "<ACTION name=\"edit.split\">" + key + "</SHORTCUTS>");
            expectEquals (again.ownerOf (d), juce::String ("edit.split"));
            expect (again.keysOf ("edit.duplicate").isEmpty(), "a key runs one action");

            keys.reset ("edit.duplicate");
            expect (keys.ownerOf (d) == "edit.duplicate" && keys.keysOf ("clip.newChanceRoll").isEmpty());
            keys.resetAll();
            expect (! keys.anyChanged() && keys.toText().isEmpty());

            // Every default comes back from text as itself.
            for (const auto& a : wwd::allActions())
                for (const auto& key : a.keys)
                    expect (juce::KeyPress::createFromDescription (key.getTextDescription()) == key, key.getTextDescription());
        }

        beginTest ("An action runs the focused scope's handler when it has one, else the app's; with neither it's disabled");
        {
            wwd::ActionScope app, panel, empty;
            wwd::ActionScope* focused = nullptr;
            wwd::Actions actions (app);
            actions.focused = [&focused] { return focused; };
            juce::String ran;
            app.handle ("edit.quantize", [&ran] { ran = "app"; });
            panel.handle ("edit.quantize", [&ran] { ran = "panel"; });
            panel.handle ("edit.delete", [&ran] { ran = "panel delete"; });

            expect (actions.run ("edit.quantize"));
            expectEquals (ran, juce::String ("app"));
            focused = &panel;
            expect (actions.run ("edit.quantize"));
            expectEquals (ran, juce::String ("panel"));
            focused = &empty;
            expect (actions.run ("edit.quantize"));
            expectEquals (ran, juce::String ("app"));

            ran.clear();
            expect (! actions.isEnabled ("edit.delete"));
            expect (! actions.run ("edit.delete"));
            expect (ran.isEmpty());
            focused = nullptr;
            expect (! actions.isEnabled ("edit.delete"), "no focused panel: Delete has no handler");
            expect (actions.run ("edit.delete", &panel), "a scope given explicitly (a view's own menu) runs its own");
            expectEquals (ran, juce::String ("panel delete"));
        }

        beginTest ("The app can forward an action to a panel: with no check of its own it can always run, with no panel it can't");
        {
            wwd::ActionScope app, panel;
            const wwd::ActionScope* there = nullptr;
            wwd::Actions actions (app);
            juce::String ran;
            bool can = false;
            panel.handle ("session.addScene", [&ran] { ran << "scene"; });
            panel.handle ("session.launchCell", [&ran] { ran << "cell"; }, [&can] { return can; }, [] { return true; });
            for (auto* id : { "session.addScene", "session.launchCell", "session.stopTrack" })
                app.forward (id, [&there] { return there; }, [&ran] { ran << "shown "; });
            expect (! actions.run ("session.addScene") && ! actions.isTicked ("session.launchCell"), "no panel");
            there = &panel;
            expect (actions.run ("session.addScene"));
            expectEquals (ran, juce::String ("shown scene"));
            expect (! actions.isTicked ("session.addScene") && actions.isTicked ("session.launchCell"));
            expect (! actions.isEnabled ("session.launchCell") && ! actions.isEnabled ("session.stopTrack"));
            can = true;
            expect (actions.isEnabled ("session.launchCell"));
        }

        beginTest ("A disabled handler doesn't run; ticks and names come from the handler; runs are remembered, newest first");
        {
            wwd::ActionScope app;
            wwd::Actions actions (app);
            bool can = false, on = true;
            int runs = 0;
            app.handle ("transport.loop", [&runs] { ++runs; }, [&can] { return can; }, [&on] { return on; });
            app.handle ("workspace.1", [] {}).name = [] { return juce::String ("Mixing"); };
            expect (! actions.run ("transport.loop"));
            expectEquals (runs, 0);
            can = true;
            expect (actions.run ("transport.loop"));
            expectEquals (runs, 1);
            expect (actions.isTicked ("transport.loop"));
            expectEquals (actions.nameOf ("workspace.1"), juce::String ("Mixing"));
            expectEquals (actions.nameOf ("transport.loop"), juce::String ("Loop"));
            actions.run ("workspace.1");
            expectEquals (actions.recent.joinIntoString (" "), juce::String ("workspace.1 transport.loop"));
            actions.run ("transport.loop");
            expectEquals (actions.recent.joinIntoString (" "), juce::String ("transport.loop workspace.1"));
        }

        beginTest ("The palette ranks a name's start, then a word's start, then text anywhere, then letters in order");
        {
            const auto ids = [] (const std::vector<const wwd::ActionInfo*>& found)
            {
                juce::StringArray out;
                for (const auto* a : found)
                    out.add (a->id);
                return out;
            };
            auto found = ids (wwd::searchActions ("dup", {}));
            expectEquals (found[0], juce::String ("edit.duplicate"));

            found = ids (wwd::searchActions ("start", {}));   // "Go to start": a word starts with it
            expect (found.contains ("transport.goToStart"));

            found = ids (wwd::searchActions ("delete", {}));
            expectEquals (found[0], juce::String ("edit.delete"));   // its name starts with it
            expect (found.indexOf ("track.delete") > 0);             // so does "Delete track", after it by name

            // "pa", all four tiers: Paste starts with it; Command palette has a word that does; "workspace" holds it;
            // Repeat clips has its letters in order.
            found = ids (wwd::searchActions ("pa", {}));
            expect (found.indexOf ("edit.paste") < found.indexOf ("view.palette"), "name start before word start");
            expect (found.indexOf ("view.palette") < found.indexOf ("workspace.savePreset"), "word start before text inside");
            expect (found.indexOf ("workspace.savePreset") < found.indexOf ("clip.loop"), "text inside before letters in order");
            expect (found.indexOf ("clip.loop") >= 0);

            found = ids (wwd::searchActions ("qrn", {}));   // Quantize Recorded Notes, by its letters
            expect (found.contains ("notes.quantizeInput"));

            expect (wwd::searchActions ("zzzxq", {}).empty(), "nothing matches");

            // Ties go to the recently used: both names start with "loop".
            found = ids (wwd::searchActions ("loop", { "clip.loopPlayback" }));
            expectEquals (found[0], juce::String ("clip.loopPlayback"));
            found = ids (wwd::searchActions ("loop", { "transport.loop" }));
            expectEquals (found[0], juce::String ("transport.loop"));

            found = ids (wwd::searchActions ({}, { "file.save" }));
            expectEquals (found[0], juce::String ("file.save"));
            expectEquals (found.size(), (int) wwd::allActions().size());
        }
    }
};

static ActionsTest actionsTest;
} // namespace
