#include "SongWatcher.h"
#include "engine/CellRecorder.h"
#include "engine/LoudnessMeter.h"
#include "engine/Mixer.h"

namespace wwd
{
SongWatcher::SongWatcher (te::Edit& e) : edit (e)
{
    edit.state.addListener (this);
    startTimerHz (60);   // the display's rate, so playheads move smoothly
}

SongWatcher::~SongWatcher()
{
    edit.state.removeListener (this);
}

void SongWatcher::add (Listener& listener)
{
    listeners.add (&listener);
}

void SongWatcher::remove (Listener& listener)
{
    listeners.remove (&listener);
}

void SongWatcher::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& id)
{
    if (! tree.hasType (te::IDs::TRANSPORT) || id == te::IDs::looping || id == te::IDs::loopPoint1 || id == te::IDs::loopPoint2)
        triggerAsyncUpdate();
}

void SongWatcher::handleAsyncUpdate()
{
    listeners.call ([] (Listener& l) { l.songChanged(); });
}

bool SongWatcher::lookAtDrives()
{
    drivesTurned = drives.changed() || drivesTurned;
    if (! drivesTurned || isAnythingRecording (edit))   // a take isn't disturbed: it's heard once that has ended
        return false;
    drivesTurned = false;
    edit.restartPlayback();
    triggerAsyncUpdate();
    return true;
}

void SongWatcher::timerCallback()
{
    if (++ticks % 6 == 0)   // ten times a second (DRAFT)
        lookAtDrives();
    if (auto* loudness = loudnessOf (edit))
        loudness->update();   // the song's own measurement, kept whichever panels show
    listeners.call ([] (Listener& l) { l.frame(); });
}
} // namespace wwd
