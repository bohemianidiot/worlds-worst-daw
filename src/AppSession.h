#pragma once

#include "DemoSong.h"
#include "engine/MidiEffects.h"
#include "engine/FollowActions.h"
#include "engine/Racks.h"
#include "engine/AudioEngine.h"
#include "engine/AppSettings.h"
#include "engine/Automation.h"
#include "engine/Bounce.h"
#include "engine/Devices.h"
#include "engine/SongPiece.h"
#include "engine/Export.h"
#include "engine/Groove.h"
#include "engine/Browser.h"
#include "engine/Preview.h"
#include "engine/MidiLearn.h"
#include "engine/Onsets.h"
#include "engine/PluginScanner.h"
#include "engine/Song.h"
#include "engine/Transport.h"
#include "engine/UtilityPlugin.h"
#include "engine/WholeFile.h"
#include "ui/ArrangementView.h"
#include "engine/Timeline.h"
#include "ui/CommandPalette.h"
#include "ui/ComputerKeyboard.h"
#include "engine/Clips.h"
#include "engine/Controllers.h"
#include "ui/AudioView.h"
#include "ui/AskForName.h"
#include "ui/BeatView.h"
#include "ui/BrowserPanel.h"
#include "ui/GuideView.h"
#include "ui/DevicePanel.h"
#include "ui/NotesView.h"
#include "engine/MidiFiles.h"
#include "ui/MapSpot.h"
#include "ui/MixerView.h"
#include "ui/SessionView.h"
#include "ui/PluginWindow.h"
#include "ui/RoutingMatrix.h"
#include "ui/SettingsPage.h"
#include "ui/StatusBar.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/RenderCaches.h"
#include "ui/FrameTimeOverlay.h"
#include "ui/theme/Material.h"
#include "ui/TransportBar.h"
#include "ui/DockHost.h"
#include "ui/WorkspaceBar.h"
#include "ui/theme/ThemeManager.h"
#include <iostream>


/** What main() and the screenshot mode share: the open song and its panels, and timed steps. */

/** Everything that belongs to the open song. Replaced as a whole when another song opens. */
struct Session
{
    Session (wwd::te::Engine& engine, wwd::AppPropertyStorage& storage, const juce::File& file, wwd::Actions& actions,
             wwd::SongPiece& clipboard)
        : song (engine, file), toolOptions (&storage), transport (song.getEdit(), storage, song.getRecorder()), transportBar (song.getEdit(), transport, watcher, actions),
          arrangement (song.getEdit(), storage, selection, watcher, actions, clipboard, toolOptions),
          grid (song.getEdit(), storage, selection, watcher, actions, clipboard), mixer (song.getEdit(), storage, selection, watcher, actions),
          beat (song, storage, selection, watcher, actions), notes (song.getEdit(), selection, watcher, actions, toolOptions), audio (song.getEdit(), storage, selection, watcher, actions),
          devicePanel (selection, watcher, song.getControlLearn(), actions, clipboard)
    {
        selection.selectTrack (wwd::te::getAudioTracks (song.getEdit()).getFirst());
        transportPanel.setName ("Transport");   // no header, but drops name it (DRAFT title)
        beat.onRowSelected = [this] (wwd::te::Plugin* sampler) { devicePanel.highlight (sampler); };
    }

    wwd::Song song;
    wwd::SongWatcher watcher { song.getEdit() };   // how every view hears about the song
    wwd::MidiLearn midiLearn { song.getEdit() };
    wwd::ToolOptions toolOptions;   // one set for every window with tools
    wwd::Transport transport;
    wwd::TransportBar transportBar;
    wwd::Selection selection { song.getEdit(), watcher };   // one for every view, owned by none of them
    wwd::ArrangementView arrangement;
    wwd::SessionView grid;
    wwd::MixerView mixer;
    wwd::BeatView beat;
    wwd::NotesView notes;
    wwd::AudioView audio;
    wwd::BeatClock beatClock { song.getEdit() };
    bool offeredRate = false;   // once a song (time-and-pitch.md, 15.3)
    wwd::DevicePanel devicePanel;
    // Each in its zone's panel (DRAFT titles; the transport has none).
    wwd::Panel transportPanel { wwd::Zone::transport, {}, transportBar };
    wwd::Panel arrangementPanel { wwd::Zone::arrangement, "Arrangement", arrangement };
    wwd::Panel gridPanel { wwd::Zone::session, "Session", grid };
    wwd::Panel mixerPanel { wwd::Zone::mixer, "Mixer", mixer };
    wwd::Panel beatPanel { wwd::Zone::beat, "Beat", beat };
    wwd::Panel audioPanel { wwd::Zone::audio, "Audio", audio };
    wwd::Panel notesPanel { wwd::Zone::notes, "Notes", notes };
    wwd::Panel devicesPanel { wwd::Zone::devices, "Devices", devicePanel };
    wwd::RoutingMatrix routing { song.getEdit(), watcher };
    wwd::Panel routingPanel { wwd::Zone::mixer, "Routing", routing };   // opens floating (View > Routing)
};

inline void runSteps (std::shared_ptr<std::vector<std::function<void()>>> steps, size_t i, int eachMs)
{
    juce::Timer::callAfterDelay (eachMs, [steps, i, eachMs]
    {
        (*steps)[i]();
        if (i + 1 < steps->size())
            runSteps (steps, i + 1, eachMs);
    });
}
