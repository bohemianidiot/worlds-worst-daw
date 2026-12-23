#include "engine/Song.h"
#include "engine/Tracks.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
using namespace wwd;

class TracksTest final : public juce::UnitTest
{
public:
    TracksTest() : UnitTest ("Tracks: groups, order, solo-safe", "WorldsWorstDAW") {}

    void runTest() override
    {
        test::TestEngine t;
        Song song (t.engine, t.folder.getChildFile ("Songs/T/T.wwdsong"));
        auto& edit = song.getEdit();
        while (te::getAudioTracks (edit).size() < 4)
            addAudioTrack (edit);
        const auto all = te::getAudioTracks (edit);
        auto *a = all[0], *b = all[1], *c = all[2], *d = all[3];
        a->setName ("a"); b->setName ("b"); c->setName ("c"); d->setName ("d");
        const auto order = [&edit]
        {
            juce::StringArray names;
            for (auto* track : te::getAudioTracks (edit))
                names.add (track->getName());
            return names.joinIntoString (" ").replace ("Group ", "G");
        };

        beginTest ("Grouping puts the tracks under a new bus that they play into");
        edit.getUndoManager().beginNewTransaction();
        auto* group = groupTracks (edit, { b, d });
        expectEquals (order(), juce::String ("a G1 b d c"));
        expect (outputOf (*b) == group && outputOf (*d) == group && outputOf (*c) == nullptr);
        expect (groupOf (*b) == group && groupDepth (*b) == 1 && isBus (*group));

        beginTest ("A group in a group plays on into it, and folding hides everything inside");
        edit.getUndoManager().beginNewTransaction();
        auto* inner = groupTracks (edit, { d });
        expectEquals (order(), juce::String ("a G1 b G2 d c"));
        expect (outputOf (*inner) == group && outputOf (*d) == inner);
        setFolded (*group, true);
        expect (isHiddenByFold (*d) && isHiddenByFold (*b) && ! isHiddenByFold (*group) && ! isHiddenByFold (*c));
        setFolded (*group, false);

        beginTest ("Undo takes it back");
        undo (edit);
        expectEquals (order(), juce::String ("a G1 b d c"));
        expect (outputOf (*d) == group && groupOf (*d) == group);

        beginTest ("Moving a group takes its tracks; leaving it sends a track to Main");
        moveTracks (edit, { group }, a, nullptr);
        expectEquals (order(), juce::String ("G1 b d a c"));
        moveTracks (edit, { b }, nullptr, nullptr);
        expectEquals (order(), juce::String ("G1 d a c b"));
        expect (groupOf (*b) == nullptr && outputOf (*b) == nullptr);
        moveTracks (edit, { c }, d, group);
        expectEquals (order(), juce::String ("G1 c d a b"));
        expect (outputOf (*c) == group);

        beginTest ("A group can't go into itself");
        moveTracks (edit, { group }, d, group);
        expectEquals (order(), juce::String ("G1 c d a b"));

        beginTest ("Up and down pass a whole group");
        nudgeTracks (edit, { a }, -1);
        expectEquals (order(), juce::String ("a G1 c d b"));
        nudgeTracks (edit, { a }, 1);
        expectEquals (order(), juce::String ("G1 c d a b"));
        nudgeTracks (edit, { c }, 1);
        expectEquals (order(), juce::String ("G1 d c a b"));

        beginTest ("Soloing a group plays its tracks; a solo-safe track is never silenced");
        toggleSolo (*group);
        setSoloSafe (*b, true);
        auto heard = heardBySolo (edit);
        expect (heard.contains (c) && heard.contains (d) && heard.contains (b) && ! heard.contains (a));
        toggleSolo (*group);

        beginTest ("Ungrouping, or deleting the group, keeps its tracks");
        edit.getUndoManager().beginNewTransaction();
        ungroup (*group);
        expectEquals (order(), juce::String ("d c a b"));
        expect (outputOf (*d) == nullptr && groupOf (*d) == nullptr);
        undo (edit);
        expectEquals (order(), juce::String ("G1 d c a b"));
        group = groupOf (*d);
        expect (group != nullptr && outputOf (*d) == group);
        if (group != nullptr)
        {
            deleteTrack (*group);
            expectEquals (order(), juce::String ("d c a b"));
            expect (outputOf (*d) == nullptr && groupOf (*d) == nullptr);
        }
    }
};

TracksTest tracksTest;
} // namespace
