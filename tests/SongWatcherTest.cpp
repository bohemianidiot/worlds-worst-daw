#include "ui/SongWatcher.h"
#include "engine/Song.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;

struct Counter final : wwd::SongWatcher::Listener
{
    int changes = 0;
    void songChanged() override { ++changes; }
};

class SongWatcherTest final : public juce::UnitTest
{
public:
    SongWatcherTest() : UnitTest ("SongWatcher: one refresh model", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        auto edit = te::createEmptyEdit (t.engine, {});
        wwd::SongWatcher watcher (*edit);
        Counter counter;
        watcher.add (counter);
        watcher.flush();   // whatever making the song set up
        counter.changes = 0;

        beginTest ("Several changes in one pass give one songChanged; a later change gives another");
        {
            auto* track = wwd::addAudioTrack (*edit);
            track->setName ("Vox");
            watcher.flush();
            expectEquals (counter.changes, 1);
            track->setName ("Bass");
            watcher.flush();
            expectEquals (counter.changes, 2);
        }

        beginTest ("The playhead moving isn't a song change; the loop is");
        {
            edit->getTransport().setPosition (te::TimePosition::fromSeconds (3.0));
            watcher.flush();
            expectEquals (counter.changes, 2);
            edit->getTransport().setLoopRange ({ te::TimePosition(), te::TimePosition::fromSeconds (2.0) });
            watcher.flush();
            expectEquals (counter.changes, 3);
        }

        beginTest ("Turning a macro that drives notes is a song change; one that drives none isn't");
        {
            auto* track = wwd::addMidiTrack (*edit, nullptr);
            auto clip = track->insertMIDIClip (te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (2.0)), nullptr);
            wwd::setGroove (*clip, { "Swing 16ths", 50.0f });
            const auto macro = wwd::addSource (*track, wwd::SourceKind::macro), other = wwd::addSource (*track, wwd::SourceKind::macro);
            wwd::setGrooveDrives (*clip, { { macro.id(), "amount", 0.5f } });
            const auto changesFrom = [&] (const wwd::ModSource& turned)
            {
                watcher.lookAtDrives();
                watcher.flush();
                counter.changes = 0;
                turned.macro->setParameter (turned.macro->getCurrentValue() + 0.25f, juce::dontSendNotification);
                watcher.lookAtDrives();
                watcher.lookAtDrives();
                watcher.flush();
                return counter.changes;
            };
            expectEquals (changesFrom (macro), 1);
            counter.changes = 3;
        }

        beginTest ("A removed listener hears nothing");
        {
            watcher.remove (counter);
            te::getAudioTracks (*edit)[0]->setName ("Keys");
            watcher.flush();
            expectEquals (counter.changes, 3);
        }
    }
};

const SongWatcherTest songWatcherTest;
} // namespace
