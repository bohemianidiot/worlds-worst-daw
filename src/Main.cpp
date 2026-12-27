#include "DemoSong.h"
#include "engine/MidiEffects.h"
#include "engine/FollowActions.h"
#include "engine/Racks.h"
#include "engine/AudioEngine.h"
#include "engine/AppSettings.h"
#include "engine/Automation.h"
#include "engine/Bounce.h"
#include "engine/Devices.h"
#include "engine/Editing.h"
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
#include "ui/AppearanceControls.h"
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

namespace
{
const juce::String appName { "The World's Worst DAW" };

/** The docking panels (docs/systems/docking.md) that View shows or hides, in the menu's order; each has the action
    `view.<id>`. Sounds is the browser, shown and hidden by its own action (Ctrl+B). */
constexpr const char* viewPanels[] { "arrangement", "session", "mixer", "beat", "notes", "audio", "devices", "transport" };
constexpr const char* songPanels[] { "transport", "arrangement", "session", "mixer", "beat", "notes", "audio", "devices", "routing" };

/** Everything that belongs to the open song. Replaced as a whole when another song opens. */
struct Session
{
    Session (wwd::te::Engine& engine, wwd::AppPropertyStorage& storage, const juce::File& file, wwd::Actions& actions,
             wwd::ClipClipboard& clipboard)
        : song (engine, file), transport (song.getEdit(), storage, song.getRecorder()), transportBar (song.getEdit(), transport, watcher, actions),
          arrangement (song.getEdit(), storage, selection, watcher, actions, clipboard),
          grid (song.getEdit(), storage, selection, watcher, actions, clipboard), mixer (song.getEdit(), storage, selection, watcher, actions),
          beat (song, storage, selection, watcher, actions), notes (song.getEdit(), selection, watcher, actions), audio (song.getEdit(), storage, selection, watcher, actions),
          devicePanel (selection, watcher, song.getControlLearn(), actions)
    {
        selection.selectTrack (wwd::te::getAudioTracks (song.getEdit()).getFirst());
        transportPanel.setName ("Transport");   // no header, but drops name it (DRAFT title)
        beat.onRowSelected = [this] (wwd::te::Plugin* sampler) { devicePanel.highlight (sampler); };
    }

    wwd::Song song;
    wwd::SongWatcher watcher { song.getEdit() };   // how every view hears about the song
    wwd::MidiLearn midiLearn { song.getEdit() };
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
    wwd::Panel gridPanel { wwd::Zone::arrangement, "Session", grid };
    wwd::Panel mixerPanel { wwd::Zone::mixer, "Mixer", mixer };
    wwd::Panel beatPanel { wwd::Zone::beat, "Beat", beat };
    wwd::Panel audioPanel { wwd::Zone::arrangement, "Audio", audio };
    wwd::Panel notesPanel { wwd::Zone::arrangement, "Notes", notes };   // the piano roll draws in the arrangement's zone
    wwd::Panel devicesPanel { wwd::Zone::devices, "Devices", devicePanel };
    wwd::RoutingMatrix routing { song.getEdit(), watcher };
    wwd::Panel routingPanel { wwd::Zone::mixer, "Routing", routing };   // opens floating (View > Routing)
};

// The menu bar on top, the status strip at the bottom, and the docking area between them, which lays out the panels
// as the current workspace says (docs/systems/docking.md). Every command is a named action (docs/systems/actions.md):
// JUCE's command manager holds one command per action, so menus show shortcuts and a later editor can remap them, and
// every command runs through `actions`, the focused panel's handler first, else the app's (`appActions`).
class MainComponent final : public juce::Component,
                            public juce::MenuBarModel,
                            public juce::ApplicationCommandTarget,
                            public juce::DragAndDropContainer,   // the browser's sound drags
                            private juce::ChangeListener,
                            private juce::Timer
{
public:
    /** Opens `song` if it's given, else the unfinished song or a new one. */
    MainComponent (wwd::AudioEngine& e, wwd::ThemeManager& tm, wwd::PluginScanner& ps, const juce::File& song)
        : audioEngine (e), themeManager (tm), pluginScanner (ps), statusBar (e.getDeviceManager()),
          places (e.getStorage(), builtInPlaces (e.getEngine())), preview (&e.getEngine().getDeviceManager()), browser (e.getEngine(), places, preview, e.getStorage()),
          workspaces (e.getStorage().getAppPrefsFolder().getChildFile ("layouts"))
    {
        if (! e.getStorage().get (wwd::settings::keepWorkspaces))
            for (int i = 0; i < (int) workspaces.getTabs().size(); ++i)
                workspaces.reset (i);
        preview.clock = { [this] { return session != nullptr ? wwd::tempoNow (session->song.getEdit()) : 0.0; },
                          [this] { return session != nullptr ? session->beatClock.nextBeatHeard() : -1.0; },
                          [&engine = e.getEngine()] (const juce::File& file) { return wwd::tempoOfFile (engine, file); } };
        audioEngine.getDeviceManager().addAudioCallback (&preview);
        addAndMakeVisible (dockHost);
        dockHost.setPanel ("sounds", &browserPanel);
        dockHost.setPanel ("guide", &guidePanel);
        dockHost.setPanel ("settings", &settingsPanel);
        // Settings and Routing open floating, centred, at their own size, and Esc closes them (docking.md).
        dockHost.floatSize = [this] (const juce::String& id)
        {
            const auto& t = wwd::ThemeLookAndFeel::theme (settings);
            if (id == "settings")
                return juce::Point<int> (settingsPanel.widthFor (t.size.settingsList + t.size.settingsWidth), settingsPanel.heightFor (t.size.settingsHeight));
            if (id == "guide")
                return juce::Point<int> (guidePanel.widthFor (t.size.settingsWidth / 2), guidePanel.heightFor (t.size.settingsHeight));
            if (id == "routing" && session != nullptr)
            {
                const auto size = session->routing.sizeNeeded();
                return juce::Point<int> (session->routingPanel.widthFor (size.x), session->routingPanel.heightFor (size.y));
            }
            return juce::Point<int>();
        };
        dockHost.closeOnEscape = { "settings", "routing" };
        dockHost.floatOnly = { "settings" };
        dockHost.withHome = [this] (const wwd::Layout& layout, const juce::String& id) { return workspaces.withHome (layout, id); };
        workspaceBar.onChanged = [this] { showWorkspace(); };
        dockHost.setLayout (withoutPopUps (workspaces.layout()));
        dockHost.onLayoutChanged = [this]
        {
            workspaces.setLayout (withoutPopUps (dockHost.getLayout()));
            saveWorkspaces.startTimer (1000);   // DRAFT: a second after the last change
            commandManager.commandStatusChanged();   // the View menu's ticks
            updateBrowser();   // the Beat tab chosen, say: sample work
        };
        dockHost.onClosedByUser = [this] (const juce::String& id)
        {
            if (id == "guide")
                showGuide (false);
            if (id == "sounds" && session != nullptr)   // closed by hand: stays closed for this kind of work
                audioEngine.getStorage().setBrowserShown (isSampleWork(), false);
        };
        browser.onNotice = [this] (const juce::String& message) { statusBar.showNotice (message); };
        browser.onLoad = [this] (const juce::File& file)
        {
            if (session == nullptr)
                return;
            if (dockHost.isShowing ("beat") && ! wwd::isPresetFile (file) && ! wwd::isMidiFile (file))
                session->beat.loadSound (file);
            else if (dockHost.isShowing ("arrangement") || wwd::isPresetFile (file))
                session->arrangement.loadSound (file);
        };

        browser.onLoadPart = [this] (const wwd::SongPart& part) { if (session != nullptr) session->arrangement.loadSongPart (part); };
        browser.onOpenSong = [this] (const juce::File& file) { confirmDiscard ([this, file] { open (file); }); };

        pluginScanner.addChangeListener (this);
        addAppActions();
        actions.focused = [this]() -> wwd::ActionScope*
        {
            auto* panel = dockHost.panelFor (dockHost.getFocused());
            return panel != nullptr ? dynamic_cast<wwd::ActionScope*> (&panel->getContent()) : nullptr;
        };
        actions.shortcutOf = [this] (const juce::String& id)
        {
            const auto keys = commandManager.getKeyMappings()->getKeyPressesAssignedToCommand (commandOf (id));
            return keys.isEmpty() ? juce::String() : keys.getFirst().getTextDescriptionWithIcons();
        };
        actions.keysOf = [this] (const juce::String& id)
        {
            return commandManager.getKeyMappings()->getKeyPressesAssignedToCommand (commandOf (id));
        };
        actions.onRun = [this]
        {
            commandManager.commandStatusChanged();
            if (palette.isVisible())
                palette.refresh();
        };
        actions.recent = audioEngine.getStorage().getRecentActions();
        commandManager.registerAllCommandsForTarget (this);
        shortcuts.fromText (audioEngine.getStorage().getShortcuts());
        applyShortcuts();
        shortcutsChanged.onChange = [this] { applyShortcuts(); guide.resized();   // it names keys
                                                audioEngine.getStorage().setShortcuts (shortcuts.toText()); commandManager.commandStatusChanged(); };
        midiMap.fromText (audioEngine.getStorage().getMidiMap());
        midiMap.waits = audioEngine.getStorage().get (wwd::settings::knobsWait);
        midiMapChanged.onChange = [this] { audioEngine.getStorage().setMidiMap (midiMap.toText()); };
        // As a key would: not under a dialog or an open menu. A name being typed is kept first, as a click elsewhere
        // keeps it, so a Delete button never deletes what's being renamed.
        midiMap.onPress = [this] (const juce::String& id)
        {
            if (juce::Component::getCurrentlyModalComponent() != nullptr)
                return;
            palette.close();
            if (dynamic_cast<juce::TextInputTarget*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr)
                juce::Component::unfocusAllComponents();
            actions.run (id);
        };
        statusBar.midiHeard = [this] { return midiMap.heardWithin (200); };
        midiMap.resolve = [this] (const juce::String& id)
        {
            return session != nullptr ? wwd::resolveControl (session->song.getEdit(), session->selection.getTrack(), id) : nullptr;
        };
        commandManager.setFirstCommandTarget (this);
        setApplicationCommandManagerToWatch (&commandManager);
        dockHost.shortcuts = getKeyMappings();
        addChildComponent (palette);

        addAndMakeVisible (menuPanel);
        addAndMakeVisible (statusPanel);
        statusBar.onClick = [this] { openSettings(); settings.showGroup (wwd::settings::audio); };   // it reads the device
        wwd::styleMenu::open = [this] (const wwd::StyleTarget& target)
        {
            openSettings();
            settings.showStyle (target);
        };
        wwd::styleMenu::installFallback();
        statusBar.waitingFor = [this]
        {
            auto* learn = session != nullptr ? &session->song.getControlLearn() : nullptr;
            if (learn == nullptr || learn->mapping().isEmpty())
                return juce::String();
            const auto source = wwd::findSource (session->song.getEdit(), learn->mapping());
            if (! source)   // removed meanwhile
                learn->cancelMapping();
            return source ? source.name() + ": click what it should move. Shift-click for several, Esc cancels" : juce::String();
        };
        dockHost.onEscape = [this] { return session != nullptr && session->song.getControlLearn().cancelMapping(); };
        audioEngine.onNotice = themeManager.onNotice = [this] (const juce::String& message) { statusBar.showNotice (message); };

        if (const auto notice = themeManager.takeNotice(); notice.isNotEmpty())   // a theme problem at startup
            statusBar.showNotice (notice);

        wwd::Song::tidyUntitled (audioEngine.getEngine());
        // A song that wasn't closed properly opens first, recovered (export.md); then what the setting says.
        if (song != juce::File())
            open (song);
        else if (const auto untitled = wwd::Song::findUnfinished (wwd::Song::untitledFolder (audioEngine.getEngine())); untitled != juce::File())
            open (untitled);
        else if (const auto unfinished = wwd::Song::findUnfinished (wwd::Song::defaultFolder()); unfinished != juce::File())
            open (unfinished);
        else if (const auto elsewhere = wwd::Song::findUnfinished (audioEngine.getStorage().getRecentSongs()); elsewhere != juce::File())
            open (elsewhere);
        else if (const auto last = audioEngine.getStorage().get (wwd::settings::opensWith) == wwd::OpensWith::lastSong
                                       ? wwd::Song::firstFree (audioEngine.getStorage().getRecentSongs()) : juce::File(); last != juce::File())
            open (last);
        else
            openNew();
        startTimer (500);   // window title: song name and unsaved marker
    }

    ~MainComponent() override
    {
        workspaces.save();
        audioEngine.getStorage().setRecentActions (actions.recent);
        closeSession();
        audioEngine.getDeviceManager().removeAudioCallback (&preview);
        pluginScanner.removeChangeListener (this);
        uiBehaviour().keys = nullptr;
        uiBehaviour().mainWindow = nullptr;
        audioEngine.onNotice = nullptr;
        themeManager.onNotice = nullptr;
        wwd::styleMenu::open = nullptr;
    }

    juce::KeyListener* getKeyMappings() { return commandManager.getKeyMappings(); }
    juce::KeyListener& getEscapeKey() { return dockHost.escapeKey(); }
    juce::KeyListener& getComputerKeyboard() { return computerKeyboard; }

    /** `--snapshot=<folder>` (with `--settings=<folder>`): on a new song in the folder, builds the demo song, writes
        every workspace, each view (Notes on the demo's chords; and its frame times, frames.txt), then Settings floating over Arrange (General,
        Appearance, the Appearance sheet at full length, the Style tab for a mixer strip), Routing, the Guide, the docking drags,
        a float over the arrangement while playing (frames.txt), a maximised panel and the command palette, as PNGs into
        the folder, then quits. The window fills
        a 1920x1080 screen at the display's scaling for all of these, then every workspace is shot again filling a
        2560x1440 one (`workspace-<name>-2560x1440`), so the shots show the layout people see full screen.
        tools/audit.ps1 runs it for every preset. */
    void snapshot (const juce::File& folder, const juce::StringArray& screens)
    {
        // A screen's pixels, in the window's logical px at the display's scaling (150 % makes 1920x1080 1280x720).
        const auto fillScreen = [this] (int width, int height)
        {
            auto* top = getTopLevelComponent();
            const auto* peer = top->getPeer();
            const auto scale = (peer != nullptr ? peer->getPlatformScaleFactor() : 1.0) * juce::Desktop::getInstance().getGlobalScaleFactor();
            if (auto* window = dynamic_cast<juce::ResizableWindow*> (top))
            {
                window->setResizeLimits (1, 1, 1 << 15, 1 << 15);   // a screen bigger than this one is still a size to shoot
                window->setSize (juce::roundToInt (width / scale), juce::roundToInt (height / scale));
            }
        };
        fillScreen (1920, 1080);

        wwd::buildDemoSong (session->song.getEdit(), folder.getChildFile ("sounds"));
        session->selection.selectTrack (wwd::te::getAudioTracks (session->song.getEdit()).getFirst());

        // At the display's own scaling, so a shot shows what the screen shows (effects included).
        const auto imageOf = [] (juce::Component& c)
        {
            const auto* peer = c.getPeer();
            const auto scale = (peer != nullptr ? (float) peer->getPlatformScaleFactor() : 1.0f) * juce::Desktop::getInstance().getGlobalScaleFactor();
            return std::pair { c.createComponentSnapshot (c.getLocalBounds(), true, scale), scale };
        };
        const auto write = [folder] (const juce::String& name, const juce::Image& image)
        {
            juce::FileOutputStream out (folder.getChildFile (name + ".png"));
            out.setPosition (0);
            out.truncate();
            juce::PNGImageFormat().writeImageToStream (image, out);
        };
        const auto shoot = [imageOf, write] (const juce::String& name, juce::Component& c) { write (name, imageOf (c).first); };

        // One step after another, each shown for a second before its shot (shadows and glows reach their host a frame
        // after a control changes), so a slow frame can't swap a view under a shot.
        auto steps = std::make_shared<std::vector<std::function<void()>>>();
        // `--screens=notes*` (tools/audit.ps1 -Screens): only the steps of the screens named, by group (a group is the
        // screens one set of steps shoots: "settings" is Settings, Appearance and Style; "dock" the three docking
        // shots); every screen when none are named.
        juce::String group;
        const auto add = [&] (std::function<void()> step)
        {
            if (screens.isEmpty() || std::any_of (screens.begin(), screens.end(), [&] (auto& p) { return group.matchesWildcard (p, true); }))
                steps->push_back (std::move (step));
        };
        // Each view is also repainted whole for a second, then played for a second, its paint times written to
        // frames.txt (the budgets in theme-engine.md, measured as View > Show frame time does).
        folder.getChildFile ("frames.txt").replaceWithText ({});
        auto restorePlayback = std::make_shared<std::function<void()>>();
        // Silent: the master and the click (summed after the master) are off while it plays, then put back by
        // `restorePlayback`; track meters read before the master.
        const auto playSilently = [this, restorePlayback]
        {
            auto& edit = session->song.getEdit();
            const auto master = edit.getMasterVolumePlugin()->getVolumeDb();
            const bool click = edit.clickTrackEnabled;
            edit.getMasterVolumePlugin()->setVolumeDb (-100.0f);
            edit.clickTrackEnabled = false;
            session->transport.play();
            *restorePlayback = [&edit, master, click]
            {
                edit.getMasterVolumePlugin()->setVolumeDb (master);
                edit.clickTrackEnabled = click;
            };
        };
        // Every workspace tab (the shipped presets, in a fresh settings folder), then back to the one that was current.
        group = "workspace";
        for (int i = 0; i < (int) workspaces.getTabs().size(); ++i)
        {
            add ([this, i] { workspaces.switchTo (i); showWorkspace(); });
            add ([this, i, shoot] { shoot ("workspace-" + workspaces.getTabs()[(size_t) i].name.toLowerCase(), *getTopLevelComponent()); });
        }
        add ([this, was = workspaces.getCurrent()] { workspaces.switchTo (was); showWorkspace(); });
        // The Beat view edits the demo's drum clip, the Notes panel its chords.
        const auto editFirst = [this] (bool beat)
        {
            for (auto* track : wwd::te::getAudioTracks (session->song.getEdit()))
                for (auto* clip : track->getClips())
                    if (dynamic_cast<wwd::te::MidiClip*> (clip) != nullptr && wwd::isBeatTrack (*track) == beat)
                    {
                        session->selection.selectTrack (track);
                        session->selection.editClip (clip);
                        return;
                    }
        };
        group = "timeline";   // two of four sections selected, their Properties; a marker's
        add ([this]
        {
            auto& edit = session->song.getEdit();
            dockHost.showPanel ("arrangement");
            auto* track = wwd::te::getAudioTracks (edit).getFirst();
            const auto bar = [&edit] (int i) { return edit.tempoSequence.toTime (wwd::te::tempo::BarsAndBeats { i, {} }); };
            for (auto* section : wwd::sections (edit))   // short ones, so several fit the view
                section->removeFromParent();
            const juce::StringArray names { "Intro", "Verse", "Chorus", "Verse" };
            for (int i = 0; i < names.size(); ++i)
                wwd::addSection (edit, wwd::te::TimeRange (bar (i * 2), bar (i * 2 + 2)))->setName (names[i]);
            session->selection.selectTrack (track);
            session->selection.selectSections ({ wwd::sections (edit)[0], wwd::sections (edit)[2] });
        });
        add ([shoot, this] { shoot ("timeline-sections", *getTopLevelComponent()); });
        add ([this] { session->selection.selectTimelineItem (wwd::markers (session->song.getEdit()).back()); });
        add ([shoot, this] { shoot ("timeline-marker", *getTopLevelComponent()); });
        add ([this]
        {
            auto& tempo = session->song.getEdit().tempoSequence;
            session->selection.selectTempoMark ({ true, tempo.getTempo (tempo.getNumTempos() - 1)->getStartBeat().inBeats() });
        });
        add ([shoot, this] { shoot ("timeline-tag", *getTopLevelComponent()); });
        add ([this]
        {
            audioEngine.getStorage().set (wwd::settings::sectionShading, wwd::SectionShading::colours);
            session->selection.selectTimelineItem (nullptr);
            session->transport.jumpTo (session->song.getEdit().tempoSequence.toTime (wwd::te::BeatPosition::fromBeats (6.0)));
        });
        add ([shoot, this] { shoot ("timeline-shading", *getTopLevelComponent()); });
        add ([this] { audioEngine.getStorage().set (wwd::settings::sectionShading, wwd::SectionShading::bands); });
        add ([shoot, this] { shoot ("timeline-bands", *getTopLevelComponent()); });

        group = "devices";   // a chain of ours: MIDI effect, instrument, effect
        add ([this, editFirst] { editFirst (false); dockHost.showPanel ("devices"); });
        add ([shoot, this] { shoot ("devices", *getTopLevelComponent()); });
        add ([this] { actions.run ("automation.learn"); });
        add ([shoot, this] { shoot ("devices-learning", *getTopLevelComponent()); actions.run ("automation.learn"); });
        add ([this] { dockHost.toggleMaximised ("devices"); });
        add ([shoot, this] { shoot ("devices-maximised", *getTopLevelComponent()); dockHost.toggleMaximised ("devices"); });
        add ([this, editFirst]   // a drum row's Sampler, looped, and the browser with the stock sounds
        {
            editFirst (true);
            dockHost.showPanel ("sounds");
            if (const auto rows = wwd::rowsOf (*session->selection.getTrack()); ! rows.isEmpty())
            {
                wwd::setValue (*rows.getLast()->end, 80.0f);
                wwd::setValue (*rows.getLast()->loop, 1.0f);
                wwd::setValue (*rows.getLast()->loopStart, 45.0f);
                session->devicePanel.highlight (rows.getLast());
            }
        });
        add ([shoot, this] { shoot ("devices-sampler", *getTopLevelComponent()); });
        group = "session";   // cells from the demo's clips, two of them launched, two scenes named
        add ([this]
        {
            auto& edit = session->song.getEdit();
            edit.getUndoManager().beginNewTransaction();
            for (auto* track : wwd::te::getAudioTracks (edit))
            {
                int scene = 0;
                for (auto* clip : juce::Array<wwd::te::Clip*> (track->getClips()))
                    wwd::copyToCell (*clip, *track, scene++);
                if (auto* cell = wwd::cellClip (*track, 0))
                    wwd::copyToCell (*cell, *track, 2);
            }
            wwd::setSceneName (edit, 0, "Verse");
            wwd::setSceneName (edit, 2, "Chorus");
            wwd::setSceneColour (edit, 2, 3);
            workspaces.switchTo ((int) workspaces.getTabs().size() - 1);   // the Session preset's
            showWorkspace();
        });
        add ([shoot, this] { shoot ("session-stopped", *getTopLevelComponent()); });
        add ([this, playSilently] { playSilently(); wwd::launchScene (session->song.getEdit(), 0); });
        for (int i = 0; i < 12; ++i)   // into the next bar
            add ([] {});
        add ([shoot, this] { shoot ("session-playing", *getTopLevelComponent()); });
        add ([this]   // a cell being recorded into beside them, and one that leads to the next picked
        {
            auto& edit = session->song.getEdit();
            for (auto* track : wwd::te::getAudioTracks (edit))
                if (wwd::kindOf (*track) == wwd::TrackKind::midi)
                {
                    wwd::setTrackInput (*track, 1);
                    wwd::setArmed (*track, true);
                    session->song.getRecorder().getCells().start (*track, 3, 4);
                    if (auto* cell = wwd::cellClip (*track, 0))
                        wwd::setFollowAction (*cell, wwd::FollowAction::next);
                    while (session->selection.getTrack() != track && session->grid.keyPressed (juce::KeyPress (juce::KeyPress::rightKey))) {}   // into view
                    break;
                }
        });
        for (int i = 0; i < 5; ++i)
            add ([] {});
        add ([shoot, this] { shoot ("session-recording", *getTopLevelComponent()); });
        add ([this, restorePlayback]
        {
            session->transport.stop();
            (*restorePlayback)();
            wwd::backToArrangement (session->song.getEdit());
            workspaces.switchTo (0);
            showWorkspace();
        });
        group = "songs";   // this song in the browser, its first tracks open
        add ([this, editFirst]
        {
            editFirst (true);   // sample work, so the panel stays
            session->song.save();
            dockHost.showPanel ("arrangement");
            dockHost.showPanel ("sounds");
            const auto file = session->song.getFile();
            browser.showInFolder (file, file.getParentDirectory().getParentDirectory());
        });
        add ([this]
        {
            for (auto* child : browser.getChildren())
                if (auto* tree = dynamic_cast<juce::TreeView*> (child); tree != nullptr && tree->getRootItem() != nullptr)
                    for (int i = 0; i < tree->getRootItem()->getNumSubItems(); ++i)
                        if (auto* item = tree->getRootItem()->getSubItem (i); item->isOpen())
                            for (int track = 0; track < std::min (3, item->getNumSubItems()); ++track)
                                item->getSubItem (track)->setOpen (true);
        });
        add ([shoot, this] { shoot ("songs", *getTopLevelComponent()); });
        group = "tracks";
        add ([this, editFirst]   // takes under a MIDI track, a part of the second in use
        {
            editFirst (false);
            dockHost.showPanel ("arrangement");
            auto* track = dynamic_cast<wwd::te::ClipTrack*> (session->selection.getTrack());
            if (track == nullptr || track->getClips().isEmpty())
                return;
            const auto state = track->getClips()[0]->state.createCopy();
            const auto whole = track->getClips()[0]->getEditTimeRange();
            wwd::takes::keep (*track, state);
            const auto second = wwd::takes::keep (*track, state);
            wwd::takes::useAll (*track, wwd::takes::lanesOf (*track)[0]);
            wwd::takes::use (*track, second, { whole.getStart() + whole.getLength() * 0.25, whole.getStart() + whole.getLength() * 0.5 });
            wwd::takes::setShown (*track, true);
            session->selection.selectTake (*track, wwd::takes::idOf (second));
            dockHost.toggleMaximised ("arrangement");
            session->arrangement.scrollToShow (*track);
        });
        add ([shoot, this] { shoot ("takes", *getTopLevelComponent()); dockHost.toggleMaximised ("arrangement"); });
        add ([this]   // a stretch of time over two tracks
        {
            const auto all = wwd::te::getAudioTracks (session->song.getEdit());
            const auto first = all.indexOf (dynamic_cast<wwd::te::AudioTrack*> (session->selection.getTrack()));
            const auto& bars = session->song.getEdit().tempoSequence;
            session->selection.selectRange ({ bars.toTime (wwd::te::BeatPosition::fromBeats (4.0)), bars.toTime (wwd::te::BeatPosition::fromBeats (10.0)) },
                                            { all[first], all[first + 1] }, {});
        });
        add ([shoot, this] { shoot ("range", *getTopLevelComponent()); });
        add ([this]   // an LFO and a pattern, each moving two of the synth's knobs
        {
            auto* track = session->selection.getTrack();
            track->edit.getUndoManager().beginNewTransaction();
            const auto params = wwd::shownParameters (*wwd::deviceChain (*track).getFirst());
            const auto lfo = wwd::addSource (*track, wwd::SourceKind::lfo), steps = wwd::addSource (*track, wwd::SourceKind::steps);
            wwd::addSource (*track, wwd::SourceKind::macro);
            wwd::modulate (lfo, *params[2], 0.3f);
            wwd::modulate (lfo, *params[3], -0.2f);
            wwd::modulate (steps, *params[1], -0.5f);
            wwd::modulate (steps, *params[4], 0.6f);
            wwd::setShownSource (*track, steps.id());
        });
        add ([shoot, this] { shoot ("modulation", *getTopLevelComponent()); });
        add ([this]
        {
            auto* track = session->selection.getTrack();
            wwd::setShownSource (*track, wwd::sourcesOf (*track)[1].id());
        });
        add ([shoot, this] { shoot ("modulation-lfo", *getTopLevelComponent()); });
        add ([this]   // the EQ's and the compressor's screens
        {
            auto* track = session->selection.getTrack();
            wwd::setShownSource (*track, {});
            for (auto* plugin : wwd::deviceChain (*track))
                plugin->deleteFromParent();
            for (const auto* name : { "eq", "compressor" })
                for (const auto& device : wwd::stockDevices())
                    if (juce::String (device.name).equalsIgnoreCase (name))
                        wwd::insertDevice (*track, wwd::createStock (track->edit, device.type));
            for (auto* plugin : wwd::deviceChain (*track))
                for (auto* param : plugin->getAutomatableParameters())
                    if (param->getParameterName().containsIgnoreCase ("gain"))
                        wwd::setValue (*param, param->getParameterName().contains ("2") ? -8.0f : 6.0f);
            auto synth = wwd::createStock (track->edit, "wwdWavetable");   // folded away, so the EQ has something to show
            wwd::insertDevice (*track, synth);
            wwd::setFolded (wwd::makeRack (*track, { synth.get() }), true);
        });
        add ([this, playSilently] { session->transport.jumpTo ({}); playSilently(); });
        add ([shoot, this, restorePlayback]
        {
            shoot ("faces", *getTopLevelComponent());
            session->transport.stop();
            (*restorePlayback)();
        });
        add ([this]   // the Wavetable alone, its links open
        {
            auto* track = session->selection.getTrack();
            for (auto* plugin : wwd::deviceChain (*track))
                plugin->deleteFromParent();
            auto synth = wwd::createStock (track->edit, "wwdWavetable");
            wwd::insertDevice (*track, synth);
            if (auto* stock = dynamic_cast<wwd::StockPlugin*> (synth.get()))
                for (const auto* group : { "Oscillator B", "Thickness", "Filter", "Volume" })
                    stock->setSectionFolded (group, true);
            if (auto* stock = dynamic_cast<wwd::StockPlugin*> (synth.get()))
                stock->setSectionFolded ("Links", false);
        });
        add ([shoot, this] { shoot ("wavetable", *getTopLevelComponent()); });
        add ([this]   // a rack with macros round the two, another inside it, and one folded
        {
            auto* track = session->selection.getTrack();
            for (auto* plugin : wwd::deviceChain (*track))
                plugin->deleteFromParent();
            for (const auto* name : { "Tremolo", "Chorus", "Limiter", "Reverb" })
                for (const auto& device : wwd::stockDevices())
                    if (juce::String (device.name) == name)
                        wwd::insertDevice (*track, wwd::createStock (track->edit, device.type));
            const auto chain = wwd::deviceChain (*track);
            const auto n = chain.size();
            const auto outer = wwd::makeRack (*track, { chain[n - 4], chain[n - 3], chain[n - 2] });
            wwd::makeRack (*track, { chain[n - 3] });
            wwd::addMacro (*track, outer).setName ("Space");
            wwd::addMacro (*track, outer).setName ("Dirt");
            wwd::setFolded (wwd::makeRack (*track, { chain[n - 1] }), true);
            wwd::setShownSource (*track, {});
        });
        add ([shoot, this] { shoot ("racks", *getTopLevelComponent()); });
        add ([this]   // two groups, one inside the other, and two tracks selected
        {
            auto& edit = session->song.getEdit();
            const auto all = wwd::te::getAudioTracks (edit);
            wwd::takes::setShown (*all[0], false);
            edit.getUndoManager().beginNewTransaction();
            auto* outer = wwd::groupTracks (edit, { all[0], all[1], all[2] });
            wwd::groupTracks (edit, { all[1], all[2] });
            wwd::setTrackHeight (*all[1], 44);
            wwd::setSoloSafe (*all[0], true);
            session->selection.selectTrack (outer);
            session->selection.toggleTrack (*all[0]);
        });
        add ([this] { session->arrangement.scrollToShow (*wwd::te::getAudioTracks (session->song.getEdit()).getFirst()); });
        add ([shoot, this] { shoot ("groups", *getTopLevelComponent()); });
        add ([shoot, this]
        {
            dockHost.showPanel ("mixer");
            shoot ("groups-mixer", *getTopLevelComponent());
        });
        for (const auto* view : { "Arrangement", "Mixer", "Beat", "Notes" })
        {
            group = juce::String (view).toLowerCase();
            add ([this, view, editFirst]
            {
                editFirst (juce::String (view) == "Beat");
                dockHost.showPanel (juce::String (view).toLowerCase());
            });
            add ([this, view, shoot]
            {
                shoot (juce::String (view).toLowerCase(), *getTopLevelComponent());
                frameTime.setShown (true);
                repaintEveryFrame.startTimerHz (60);
            });
            add ([this, view, folder, playSilently]
            {
                repaintEveryFrame.stopTimer();
                folder.getChildFile ("frames.txt").appendText (juce::String (view) + ": " + frameTime.report() + "\n");
                // Then a second of playback as it repaints itself (playhead, meters, clock): what a frame costs in use.
                frameTime.setShown (true);   // starts a new count
                playSilently();
            });
            add ([this, view, folder, restorePlayback]
            {
                session->transport.stop();
                (*restorePlayback)();
                folder.getChildFile ("frames.txt").appendText (juce::String (view) + " playing: " + frameTime.report() + "\n");
                frameTime.setShown (false);
            });
        }
        if (screens.contains ("load"))   // only when asked for: what playing costs (the status bar's CPU), and drawing a crowded clip, in frames.txt
        {
            group = "load";
            const auto say = [folder] (const juce::String& line) { folder.getChildFile ("frames.txt").appendText (line + "\n"); };
            const auto measure = [&add, this, say] (const juce::String& what)
            {
                const auto sum = std::make_shared<double>();
                for (int i = 0; i < 8; ++i)
                    add ([this, sum, i] { if (i > 2) *sum += audioEngine.getEngine().getDeviceManager().getCpuUsage() * 20.0; });   // settled first
                add ([say, sum, what] { say ("CPU " + what + ": " + juce::String (*sum, 1) + "%"); });
            };
            add ([this, say]
            {
                if (auto* device = audioEngine.getEngine().getDeviceManager().deviceManager.getCurrentAudioDevice())
                    say (device->getTypeName() + ", " + juce::String (device->getCurrentSampleRate()) + " Hz, " + juce::String (device->getCurrentBufferSizeSamples()) + " samples");
            });
            measure ("stopped");
            add ([playSilently] { playSilently(); });
            measure ("arrangement playing");
            add ([this]
            {
                auto& edit = session->song.getEdit();
                for (auto* track : wwd::te::getAudioTracks (edit))
                    if (auto clips = juce::Array<wwd::te::Clip*> (track->getClips()); ! clips.isEmpty())
                        wwd::copyToCell (*clips[0], *track, 0);
                dockHost.showPanel ("session");
            });
            add ([this] { wwd::launchScene (session->song.getEdit(), 0); });
            measure ("grid playing");
            add ([this, restorePlayback, editFirst]
            {
                session->transport.stop();
                (*restorePlayback)();
                editFirst (false);
                dockHost.showPanel ("notes");
                dockHost.toggleMaximised ("notes");
                auto* clip = dynamic_cast<wwd::te::MidiClip*> (session->selection.getEditedClip());
                wwd::ClipNotes notes (*clip);
                for (int i = 0; i < 1000; ++i)
                    notes.add ({ 0, (double) i / 62.5, 0.2, 48 + i * 7 % 36, 40 + i % 80 });
            });
            for (const auto driven : { false, true })
            {
                if (driven)
                    add ([this, say]
                    {
                        auto* clip = dynamic_cast<wwd::te::MidiClip*> (session->selection.getEditedClip());
                        const auto lfo = wwd::addSource (*clip->getTrack(), wwd::SourceKind::lfo);
                        wwd::setGroove (*clip, { "Swing 16ths", 100.0f });
                        session->notes.getAdjustments().setDrive ("velocity", "add", lfo.id(), 0.25f);
                        const auto from = juce::Time::getMillisecondCounterHiRes();
                        for (int i = 0; i < 10; ++i)
                            wwd::playedNotes (*clip);
                        say ("1,000 notes, swung and driven, worked out: " + juce::String ((juce::Time::getMillisecondCounterHiRes() - from) / 10.0, 1) + " ms");
                    });
                add ([this] { frameTime.setShown (true); repaintEveryFrame.startTimerHz (60); });
                add ([] {});
                add ([this, say, driven]
                {
                    repaintEveryFrame.stopTimer();
                    say (juce::String (driven ? "1,000 notes, swung and driven" : "1,000 notes") + ": " + frameTime.report());
                    frameTime.setShown (false);
                });
            }
        }
        group = "notes-driven";   // sources on note amounts, and where notes play beside where they're written, in the panel at its usual size
        const auto driven = std::make_shared<std::pair<juce::String, juce::String>>();
        add ([this, editFirst, driven]
        {
            editFirst (false);
            dockHost.showPanel ("notes");
            auto* clip = dynamic_cast<wwd::te::MidiClip*> (session->selection.getEditedClip());
            if (clip == nullptr)
                return;
            *driven = { wwd::addSource (*clip->getTrack(), wwd::SourceKind::lfo).id(), wwd::addSource (*clip->getTrack(), wwd::SourceKind::macro).id() };
            auto& tabs = session->notes.getAdjustments();
            tabs.setDrive ("velocity", "add", driven->first, 0.25f);
            tabs.setValue ("humanize", "timing", 0.125);
            tabs.setDrive ("humanize", "timing", driven->second, 0.4f);
            actions.run ("notes.adjustVelocity", &session->notes);
            actions.run ("notes.adjustHumanize", &session->notes);
        });
        add ([this, shoot, driven]
        {
            shoot ("notes-driven", *getTopLevelComponent());
            if (const auto source = wwd::findSource (session->song.getEdit(), driven->second))
                wwd::startMapping (source, {});
        });
        add ([this, shoot, driven]
        {
            shoot ("notes-map", *getTopLevelComponent());
            session->song.getControlLearn().stop();
            session->notes.getAdjustments().setValue ("velocity", "add", 30.0);
            session->notes.showBeats ({ 0.0, 4.0 });   // a bar, close enough to see where each note was written
            if (auto* clip = dynamic_cast<wwd::te::MidiClip*> (session->selection.getEditedClip()))
                wwd::setGroove (*clip, { "Swing 16ths", 100.0f });
        });
        add ([this, shoot, driven]
        {
            shoot ("notes-written", *getTopLevelComponent());
            dockHost.toggleMaximised ("notes");   // the Clip settings, Sources follow among them
            actions.run ("notes.settings", &session->notes);
        });
        add ([this, shoot, driven]
        {
            shoot ("notes-follow", *getTopLevelComponent());
            actions.run ("notes.pointerTool", &session->notes);
            dockHost.toggleMaximised ("notes");
            if (auto* clip = dynamic_cast<wwd::te::MidiClip*> (session->selection.getEditedClip()))
                wwd::setGroove (*clip, {});
            for (const auto& id : { driven->first, driven->second })
                if (const auto source = wwd::findSource (session->song.getEdit(), id))
                    wwd::removeSource (source);
            session->notes.getAdjustments().reset ("velocity");
            session->notes.getAdjustments().reset ("humanize");
        });
        group = "notes-range";
        add ([this, editFirst]   // the Notes panel's tools (midi-tools.md): bar 2 selected in the ruler, the panel maximised
        {                                    // so it's seen at a real working size, not squeezed into the layout
            editFirst (false);
            dockHost.showPanel ("notes");
            dockHost.toggleMaximised ("notes");
            // A groove on the clip (the tool row's Groove button reads it) and its first note muted (drawn hollow).
            if (auto* clip = dynamic_cast<wwd::te::MidiClip*> (session->selection.getEditedClip()))
            {
                wwd::setGroove (*clip, { "Swing 16ths", 55.0f });
                wwd::ClipNotes source (*clip);
                if (auto notes = source.notes(); ! notes.empty())
                    source.change (wwd::muteToggled ({ notes.front() }));
                // Two controller lanes (9.4c): a pitch-bend swoop with a bent segment and a step, and a mod-wheel rise.
                const wwd::ControllerLane bend (*clip, wwd::lanes::pitchBend), mod (*clip, wwd::lanes::modWheel);
                bend.add ({ 0.0, 0.5f, 0.0f, false });
                bend.add ({ 1.0, 0.85f, 0.3f, false });
                bend.add ({ 2.5, 0.2f, 0.0f, true });
                bend.add ({ 4.0, 0.5f, 0.0f, false });
                mod.add ({ 0.0, 0.0f, 0.25f, false });
                mod.add ({ 2.0, 0.8f, 0.0f, false });
                mod.add ({ 2.5, 0.0f, wwd::maxCurve, false });   // the most a line bends (9.8)
                mod.add ({ 6.0, 0.8f, 0.0f, false });
                wwd::setShownLanes (*clip, { wwd::lanes::velocity, wwd::lanes::pitchBend, wwd::lanes::modWheel });
            }
            session->notes.selectTime ({ 4.0, 8.0, true });
        });
        add ([this, shoot]
        {
            shoot ("notes-range", *getTopLevelComponent());
            session->notes.selectAll();   // a note selection: the box round its span, with its stretch handles (9.6)
        });
        add ([this, shoot]
        {
            shoot ("notes-selection", *getTopLevelComponent());
            actions.run ("notes.adjustVelocity", &session->notes);   // Properties, the Velocity tab open
        });
        add ([this, shoot]
        {
            shoot ("notes-properties", *getTopLevelComponent());
            // The adjustment tabs, with the rows that only show for some choices.
            auto& tabs = session->notes.getAdjustments();
            tabs.setValue ("quantize", "grid", 12.0);       // Custom
            tabs.setValue ("quantize", "swing", 55.0);
            actions.run ("notes.adjustQuantize", &session->notes);
        });
        add ([this, shoot]
        {
            shoot ("notes-quantize", *getTopLevelComponent());
            auto& tabs = session->notes.getAdjustments();
            tabs.setValue ("humanize", "timing", 0.125);
            tabs.tabs().front().pointedAt (true);           // its notes lit
            actions.run ("notes.adjustHumanize", &session->notes);
        });
        add ([this, shoot]
        {
            shoot ("notes-humanize", *getTopLevelComponent());
            auto& tabs = session->notes.getAdjustments();
            tabs.reset ("humanize");
            tabs.reset ("quantize");
            tabs.setValue ("velocity", "ramp", 1.0);
            tabs.setValue ("velocity", "accent", 4.0);      // Custom
            actions.run ("notes.adjustVelocity", &session->notes);
        });
        add ([this, shoot]
        {
            shoot ("notes-velocity", *getTopLevelComponent());
            auto& tabs = session->notes.getAdjustments();
            tabs.reset ("velocity");
            tabs.setValue ("length", "gap", -0.0625);
            tabs.setValue ("length", "setAll", 1.0);
            actions.run ("notes.adjustLength", &session->notes);
        });
        add ([this, shoot]
        {
            shoot ("notes-length", *getTopLevelComponent());
            auto& tabs = session->notes.getAdjustments();
            tabs.reset ("length");
            tabs.setValue ("transpose", "scale", 1.0);      // Choose
            tabs.setValue ("transpose", "keepWithin", 1.0);
            actions.run ("notes.adjustTranspose", &session->notes);
        });
        add ([this, shoot]
        {
            shoot ("notes-transpose", *getTopLevelComponent());
            auto& tabs = session->notes.getAdjustments();
            tabs.reset ("transpose");
            tabs.setValue ("reverse", "within", 3.0);       // Each length
            tabs.setValue ("mirror", "around", 4.0);        // A note
            tabs.setValue ("mirror", "on", 1.0);
            actions.run ("notes.adjustReverse", &session->notes);
            actions.run ("notes.adjustMirror", &session->notes);
        });
        add ([this, shoot]
        {
            shoot ("notes-mirror", *getTopLevelComponent());
            session->notes.getAdjustments().reset ("mirror");
            session->notes.getAdjustments().reset ("reverse");
            actions.run ("notes.drawTool", &session->notes);   // Now: each tool's options
        });
        add ([this, shoot]
        {
            shoot ("notes-draw", *getTopLevelComponent());
            actions.run ("notes.splitTool", &session->notes);
        });
        add ([this, shoot]
        {
            shoot ("notes-split", *getTopLevelComponent());
            actions.run ("edit.selectAll", &session->notes);
            actions.run ("notes.lineTool", &session->notes);
            actions.run ("notes.glide", &session->notes);
        });
        add ([this, shoot]
        {
            shoot ("notes-lines", *getTopLevelComponent());
            actions.run ("notes.clearLines", &session->notes);
            actions.run ("notes.pointerTool", &session->notes);
            session->notes.getLanes().setShown ({ wwd::lanes::velocity, wwd::lanes::pitchBend, wwd::lanes::pressure });   // mod wheel hidden: its dot
            session->notes.getLanes().selectLane (wwd::lanes::pitchBend);   // Tool: a lane's options (9.14)
        });
        add ([this, shoot]
        {
            shoot ("notes-lane", *getTopLevelComponent());
            auto song = wwd::notesSettingsOf (session->song.getEdit());   // a scale and recording on, so their rows show
            song.scale = 0;
            song.foldToScale = song.noteNames = song.quantizeInput = true;
            wwd::setNotesSettings (session->song.getEdit(), song);
            actions.run ("notes.settings", &session->notes);
        });
        add ([this, shoot]
        {
            shoot ("notes-settings", *getTopLevelComponent());
            session->notes.setInnerLayout (R"({"tools":"left","lanes":"top","properties":"left"})");   // the parts on their other sides
        });
        add ([this, shoot]
        {
            shoot ("notes-layout", *getTopLevelComponent());
            session->notes.setInnerLayout (R"({"toolsFolded":true,"lanesFolded":true,"propertiesFolded":true})");
        });
        add ([this, shoot]
        {
            shoot ("notes-folded", *getTopLevelComponent());
            session->notes.setInnerLayout ({});
            dockHost.toggleMaximised ("notes");   // docked in the layout: short, so Adjustments must still show (9.5)
        });
        add ([this, shoot]
        {
            shoot ("notes-docked", *getTopLevelComponent());
            actions.run ("view.properties", &session->notes);
        });
        group = "notes-beat";
        add ([this, editFirst]   // the Notes panel on a beat clip: one lane per row
        {
            editFirst (true);
            dockHost.showPanel ("notes");
            session->notes.showProperties (true);
            dockHost.toggleMaximised ("notes");
            session->notes.selectAll();   // Now: the selected notes' Row and Chance, and the beat clip's Row height (9.15)
        });
        add ([this, shoot] { shoot ("notes-beat", *getTopLevelComponent()); });
        group = "settings";
        add ([this] { dockHost.showPanel ("arrangement"); openSettings(); });
        add ([this, shoot] { shoot ("settings", *getTopLevelComponent()); });   // floating over Arrange
        add ([this]
        {
            // Some changed, for their bars and Reset; the shots' settings are a folder of their own.
            auto& s = audioEngine.getStorage();
            s.set (wwd::settings::notesOtherClips, true);
            s.set (wwd::settings::notesFollow, wwd::FollowPlayhead::smooth);
            s.set (wwd::settings::notesBendSnap, 8);
            settings.showGroup (wwd::settings::notes);
        });
        add ([this, shoot] { shoot ("settings-notes", *getTopLevelComponent()); });
        add ([this] { settings.find ("play", false); });
        add ([this, shoot] { shoot ("settings-search", *getTopLevelComponent()); });
        add ([this] { settings.find ({}, true); });
        add ([this, shoot]
        {
            shoot ("settings-changed", *getTopLevelComponent());
            for (const auto* s : { (const wwd::SettingInfo*) &wwd::settings::notesOtherClips, (const wwd::SettingInfo*) &wwd::settings::notesFollow, (const wwd::SettingInfo*) &wwd::settings::notesBendSnap })
                audioEngine.getStorage().reset (*s);
        });
        add ([this] { settings.showGroup (wwd::settings::keys); });
        add ([this, shoot] { shoot ("keys", *getTopLevelComponent()); });
        add ([this] { settings.showGroup (wwd::settings::appearance); });
        add ([this, shoot] { shoot ("appearance", *getTopLevelComponent()); });
        add ([this, shoot]
        {
            // The page's whole sheet, past what the window shows.
            std::function<juce::Component* (juce::Component&)> scrolled = [&scrolled] (juce::Component& c) -> juce::Component*
            {
                if (auto* v = dynamic_cast<juce::Viewport*> (&c); v != nullptr && v->isShowing() && v->getViewedComponent() != nullptr
                         && v->getViewedComponent()->getHeight() > v->getHeight())
                    return v->getViewedComponent();
                for (auto* child : c.getChildren())
                    if (auto* found = scrolled (*child))
                        return found;
                return nullptr;
            };
            if (auto* sheet = scrolled (settings))
                shoot ("appearance-full", *sheet);
        });
        add ([this]
        {
            // The Style tab, as a right-click on the first mixer strip would open it.
            dockHost.showPanel ("mixer");
            auto* top = getTopLevelComponent();
            if (auto* c = top->getComponentAt (top->getWidth() / 12, top->getHeight() / 2))
                wwd::styleMenu::open (wwd::styleMenu::tiersAt (*c, c->getLocalPoint (top, juce::Point<int> (top->getWidth() / 12, top->getHeight() / 2))));
        });
        add ([this, shoot]
        {
            shoot ("style", *getTopLevelComponent());
            dockHost.closePanel ("settings");
            dockHost.showPanel ("routing");
        });
        group = "routing";
        add ([this, shoot]
        {
            shoot ("routing", *getTopLevelComponent());
            dockHost.closePanel ("routing");
        });
        group = "audio";   // the demo's first audio clip, following the tempo, two hits pinned and one moved
        add ([this]
        {
            auto& edit = session->song.getEdit();
            for (auto* track : wwd::te::getAudioTracks (edit))
                for (auto* clip : track->getClips())
                    if (auto* sound = dynamic_cast<wwd::te::WaveAudioClip*> (clip))
                    {
                        edit.getUndoManager().beginNewTransaction();
                        const auto length = sound->getSourceLength().inSeconds();
                        wwd::addWarpMark (*sound, length * 0.3);
                        wwd::moveWarpMark (*sound, wwd::addWarpMark (*sound, length * 0.6), length * 0.68);
                        session->selection.selectClips ({ sound });
                        dockHost.showPanel ("audio");
                        dockHost.toggleMaximised ("audio");
                        return;
                    }
        });
        for (int i = 0; i < 4; ++i)   // its hits are looked for in the background
            add ([] {});
        add ([this, shoot]
        {
            shoot ("audio", *getTopLevelComponent());
            dockHost.toggleMaximised ("audio");
        });
        add ([this, shoot] { shoot ("audio-docked", *getTopLevelComponent()); });
        group = "guide";
        add ([this] { dockHost.showPanel ("guide", wwd::DockSide::right); });
        add ([this, shoot]
        {
            shoot ("guide", *getTopLevelComponent());
            dockHost.closePanel ("guide");
        });
        // Docking by a scripted drag, as a hand would: the Mixer tab onto the bottom of the Arrangement's drop box
        // (the overlay mid-drag, then the result); then the Mixer's header onto the ring around the Arrangement's box,
        // where it floats.
        auto grab = std::make_shared<std::pair<wwd::Panel*, juce::Point<int>>>();   // the panel dragged, and where
        const auto mouse = [grab] (juce::Point<int> to, int phase)   // 0 down, 1 drag, 2 up
        {
            auto& panel = *grab->first;
            const auto at = panel.getLocalPoint (nullptr, to).toFloat();
            const auto down = panel.getLocalPoint (nullptr, grab->second).toFloat();
            const auto now = juce::Time::getCurrentTime();
            const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), at, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                      &panel, &panel, now, down, now, 1, phase != 0);
            if (phase == 0)
                panel.mouseDown (e);
            else if (phase == 1)
                panel.mouseDrag (e);
            else
                panel.mouseUp (e);
        };
        const auto bottomOfBox = [this] { return session->arrangementPanel.getScreenBounds().getRelativePoint (0.5f, 0.75f); };
        group = "dock";
        add ([this, grab, mouse, bottomOfBox]
        {
            dockHost.showPanel ("arrangement");
            auto& panel = session->arrangementPanel;
            *grab = { &panel, panel.localPointToGlobal (panel.tabArea (1).getCentre()) };   // the Mixer's tab
            mouse (grab->second, 0);
            mouse ((grab->second + bottomOfBox()) / 2, 1);
            mouse (bottomOfBox(), 1);
        });
        add ([this, shoot, mouse, bottomOfBox]
        {
            shoot ("dock-dragging", *getTopLevelComponent());
            mouse (bottomOfBox(), 2);
        });
        // Devices dragged into the gap under the transport (shot mid-drag), and let go there: it docks full width.
        const auto underTransport = [this]
        {
            const auto t = session->transportPanel.getScreenBounds();
            return juce::Point<int> (t.getCentreX(), t.getBottom() + 1);
        };
        add ([this, shoot, grab, mouse, underTransport]
        {
            shoot ("dock-dropped", *getTopLevelComponent());
            auto& panel = session->devicesPanel;
            *grab = { &panel, panel.localPointToGlobal (juce::Point<int> (panel.getWidth() / 3, dockHost.dropMargin() * 3 / 4)) };   // its header
            mouse (grab->second, 0);
            mouse ((grab->second + underTransport()) / 2, 1);
            mouse (underTransport(), 1);
        });
        add ([this, shoot, mouse, underTransport]
        {
            shoot ("dock-gap", *getTopLevelComponent());
            mouse (underTransport(), 2);
        });
        group = "floating";
        add ([this, grab, mouse]
        {
            auto& panel = session->mixerPanel;
            *grab = { &panel, panel.localPointToGlobal (juce::Point<int> (panel.getWidth() / 3, dockHost.dropMargin() * 3 / 4)) };   // its header
            const auto target = session->arrangementPanel.getScreenBounds().getRelativePoint (0.08f, 0.5f);
            mouse (grab->second, 0);
            mouse (target, 1);
            mouse (target, 2);
        });
        add ([this, shoot, playSilently]
        {
            shoot ("floating", *getTopLevelComponent());
            // A second of playback with the Mixer floating over the arrangement: what its glass costs (docking.md).
            frameTime.setShown (true);
            playSilently();
        });
        add ([this, folder, restorePlayback]
        {
            session->transport.stop();
            (*restorePlayback)();
            folder.getChildFile ("frames.txt").appendText ("Float over the arrangement playing: " + frameTime.report()
                                                           + (dockHost.glassFellBack() ? " (its glass fell back to the background: a view of the panels under it costs "
                                                                                                + juce::String (dockHost.glassCostMs(), 1) + " ms, over its 2 ms)" : "") + "\n");
            frameTime.setShown (false);
            dockHost.toggleMaximised ("arrangement");
        });
        group = "picked";   // a rack, a source and a knob with the keys, picked in the Devices panel at its full size
        add ([this, editFirst]
        {
            editFirst (false);
            dockHost.showPanel ("devices");
            dockHost.toggleMaximised ("devices");
            auto& track = *session->selection.getTrack();
            juce::Array<wwd::te::Plugin*> held;
            for (const auto* type : { "wwdFilter", "wwdDelay" })
                if (auto* made = wwd::insertDevice (track, wwd::createStock (track.edit, type)))
                    held.add (made);
            const auto rack = wwd::makeRack (track, held);
            wwd::addMacro (track, rack);
            wwd::addSource (track, wwd::SourceKind::lfo);
            session->devicePanel.pickRack (rack);
            actions.run ("device.moveEarlier");
        });
        add ([shoot, this] { shoot ("picked-rack", *getTopLevelComponent()); actions.run ("modulation.next"); actions.run ("modulation.next"); });
        add ([shoot, this] { shoot ("picked-source", *getTopLevelComponent()); actions.run ("device.next"); actions.run ("device.knobs"); });
        add ([shoot, this] { shoot ("picked-knob", *getTopLevelComponent()); dockHost.toggleMaximised ("devices"); });
        group = "mapping";   // Map to... waiting for a click, the panels at their usual sizes; then what it connected
        add ([this, editFirst]
        {
            editFirst (false);
            auto& track = *session->selection.getTrack();
            for (const auto* type : { "wwdFilter", "wwdDelay" })
                wwd::insertDevice (track, wwd::createStock (track.edit, type));
            const auto lfo = wwd::addSource (track, wwd::SourceKind::lfo);
            dockHost.showPanel ("mixer");
            dockHost.showPanel ("devices");
            session->devicePanel.pickSource (lfo);
            actions.run ("modulation.map");
        });
        add ([shoot, this]
        {
            shoot ("mapping", *getTopLevelComponent());
            auto& track = *session->selection.getTrack();
            session->song.getControlLearn().choose (*wwd::shownParameters (*wwd::deviceChain (track).getFirst())[1], false);
        });
        add ([shoot, this] { shoot ("mapping-done", *getTopLevelComponent()); });
        group = "whole-song";   // sources on Main, one moving two tracks, seen from a track and from Main
        add ([this, editFirst]
        {
            editFirst (false);
            dockHost.showPanel ("devices");
            dockHost.toggleMaximised ("devices");
            auto& track = *session->selection.getTrack();
            auto& main = wwd::mainTrack (track.edit);
            wwd::addSource (track, wwd::SourceKind::lfo);
            const auto lfo = wwd::addSource (main, wwd::SourceKind::lfo), macro = wwd::addSource (main, wwd::SourceKind::macro);
            lfo.setName ("Slow sweep");
            for (auto* moved : { wwd::shownParameters (*wwd::deviceChain (track).getFirst())[2], wwd::faderOf (track)->panParam.get() })
                wwd::modulate (lfo, *moved, 0.3f);
            for (auto* other : wwd::te::getAudioTracks (track.edit))
                if (other != &track && wwd::targetsOf (lfo).size() < 4)
                    wwd::modulate (lfo, *wwd::faderOf (*other)->panParam, -0.3f);
            wwd::modulate (macro, *lfo.controls()[3].param, 0.2f);
            wwd::setShownSource (track, lfo.id());
        });
        add ([shoot, this] { shoot ("whole-song", *getTopLevelComponent()); session->selection.selectTrack (&wwd::mainTrack (session->song.getEdit())); });
        add ([shoot, this] { shoot ("whole-song-main", *getTopLevelComponent()); dockHost.toggleMaximised ("devices"); });
        group = "chains";   // a rack with three chains side by side, one empty and soloed; then the others folded
        add ([this]
        {
            session->selection.selectTrack (wwd::addAudioTrack (session->song.getEdit()));
            dockHost.showPanel ("devices");
            dockHost.toggleMaximised ("devices");
            auto& track = *session->selection.getTrack();
            const auto insert = [&] (const char* type) { return wwd::insertDevice (track, wwd::createStock (track.edit, type)); };
            const auto rack = wwd::makeRack (track, { insert (wwd::SaturatorPlugin::xmlTypeName) });
            wwd::renameRack (track, rack, "Thick and wide");
            const auto wide = wwd::addChain (track, rack), dry = wwd::addChain (track, rack);
            for (const char* type : { wwd::ChorusPlugin::xmlTypeName, wwd::UtilityPlugin::xmlTypeName })
                wwd::moveDevices (track, { insert (type) }, nullptr, wide.id());
            wwd::renameRack (track, wwd::chainsOf (track, rack)[0], "Thick");
            wwd::renameRack (track, wide, "Wide");
            wwd::renameRack (track, dry, "Dry");
            wwd::modulate (wwd::addMacro (track, rack), *wwd::stripOf (track, wide)->level, 0.5f);
            wwd::setValue (*wwd::stripOf (track, wide)->level, -8.0f);
            wwd::setValue (*wwd::stripOf (track, dry)->solo, 1.0f);
        });
        add ([shoot, this]
        {
            shoot ("chains", *getTopLevelComponent());
            auto& track = *session->selection.getTrack();
            for (const auto& rack : wwd::racksOf (track))
                wwd::setFolded (rack, wwd::isChain (rack) && ! wwd::devicesIn (track, rack).isEmpty());
        });
        add ([shoot, this] { shoot ("chains-folded", *getTopLevelComponent()); dockHost.toggleMaximised ("devices"); });
        group = "maximised";
        add ([this, shoot]
        {
            session->arrangement.scrollToShow (*session->song.getEdit().getMasterTrack());   // Main's row and its lanes (automation.md)
            shoot ("maximised", *getTopLevelComponent());
            dockHost.toggleMaximised ("arrangement");
        });
        // Each window's Properties beside it, at the panel's full size (properties-portal.md "Other windows"): the Tool tab
        // on what's selected, then Settings.
        const auto properties = [&] (const juce::String& panel, wwd::PropertiesBeside& of, std::function<void()> pick)
        {
            group = "properties-" + panel;
            add ([this, panel, &of, pick]
            {
                dockHost.showPanel (panel);
                dockHost.toggleMaximised (panel);
                pick();
                of.showProperties (true);
            });
            add ([this, shoot, panel, &of]
            {
                shoot ("properties-" + panel, *getTopLevelComponent());
                of.propertiesPanel().setSide (wwd::Portal::Pane::settings);
            });
            add ([this, shoot, panel, &of]
            {
                shoot ("properties-" + panel + "-settings", *getTopLevelComponent());
                of.propertiesPanel().setSide (wwd::Portal::Pane::tool);
                dockHost.toggleMaximised (panel);
            });
        };
        properties ("arrangement", session->arrangement, [this]
        {
            for (auto* track : wwd::te::getAudioTracks (session->song.getEdit()))
                for (auto* clip : track->getClips())
                    if (auto* sound = dynamic_cast<wwd::te::WaveAudioClip*> (clip))
                    {
                        sound->setFadeIn (wwd::te::TimeDuration::fromSeconds (0.25));
                        return session->selection.selectClips ({ sound });
                    }
        });
        properties ("beat", session->beat, [this, editFirst] { editFirst (true); });
        properties ("session", session->grid, [this]
        {
            auto* clip = wwd::cellClip (*wwd::te::getAudioTracks (session->song.getEdit())[0], 0);   // the session group's
            session->selection.selectClips (clip != nullptr ? juce::Array<wwd::te::Clip*> { clip } : juce::Array<wwd::te::Clip*>());
        });
        group = "palette";
        add ([this] { actions.run ("view.palette"); });   // the command palette, open (actions.md)
        add ([this, shoot]
        {
            shoot ("palette", *getTopLevelComponent());
            palette.close();
        });
        group = "workspace";
        add ([fillScreen] { fillScreen (2560, 1440); });
        for (int i = 0; i < (int) workspaces.getTabs().size(); ++i)
        {
            add ([this, i] { workspaces.switchTo (i); showWorkspace(); });
            add ([this, i, shoot] { shoot ("workspace-" + workspaces.getTabs()[(size_t) i].name.toLowerCase() + "-2560x1440", *getTopLevelComponent()); });
        }
        steps->push_back ([] { juce::JUCEApplication::getInstance()->quit(); });
        runSteps (steps, 0, 1000);
    }

    /** `--check-start`: every workspace, every panel, Settings and the palette, each shown for a moment as they'd be by
        hand, and every menu built; then the window is closed as its button closes it. Anything on the way that crashes or waits for an answer
        fails the check (docs/systems/build.md "The app itself"). */
    void checkStart (std::function<void()> onShown)
    {
        auto steps = std::make_shared<std::vector<std::function<void()>>>();
        for (int i = 0; i < (int) workspaces.getTabs().size(); ++i)
            steps->push_back ([this, i] { workspaces.switchTo (i); showWorkspace(); });
        for (int i = 0; i < getMenuBarNames().size(); ++i)
            steps->push_back ([this, i] { getMenuForIndex (i, {}); });
        for (const auto* id : songPanels)
            steps->push_back ([this, id] { dockHost.showPanel (id); });
        for (const auto* id : { "sounds", "guide" })
            steps->push_back ([this, id] { dockHost.showPanel (id); });
        steps->push_back ([this] { openSettings(); });
        steps->push_back ([this] { actions.run ("view.palette"); });
        steps->push_back ([this, onShown]
        {
            palette.close();
            onShown();
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
        });
        runSteps (steps, 0, 100);
    }

    /** `--check-themes`: with the demo song playing, Settings and Routing floating, the Mixer popped out and the window
        full size, then small, it goes round every theme in both modes `rounds` times (`--check-themes=20`; 2 if not
        said), each round in another order, and paints every window twice after each change (what is cached is cached
        on its second painting); then each theme is left to move for a second. The same rules as `--check-start`. */
    void checkThemes (int rounds, std::function<void()> onShown)
    {
        wwd::buildDemoSong (session->song.getEdit(), session->song.getFile().getSiblingFile ("sounds"));
        session->transport.play();
        openSettings();
        settings.showGroup (wwd::settings::appearance);
        dockHost.showPanel ("devices");
        dockHost.showPanel ("mixer");
        dockHost.popOut ("mixer");
        dockHost.showPanel ("routing");

        const auto wear = [this] (const juce::String& theme, bool light)
        {
            themeManager.selectTheme (theme);
            themeManager.edit ("mode", light ? "light" : "dark");   // applied again a moment later, as by hand
            for (int painting = 0; painting < 2; ++painting)
                for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i)
                {
                    auto* window = juce::Desktop::getInstance().getComponent (i);
                    window->repaint();
                    if (auto* peer = window->getPeer())
                        peer->performAnyPendingRepaintsNow();
                }
        };
        const auto themes = themeManager.themeNames();
        juce::Array<int> looks;   // a theme's index twice, and 1 if light
        for (int look = 0; look < themes.size() * 2; ++look)
            looks.add (look);
        juce::Random order (1);   // the same orders every time, so a failure comes back
        auto steps = std::make_shared<std::vector<std::function<void()>>>();
        const auto add = [&] (int look) { steps->push_back ([wear, theme = themes[look / 2], light = look % 2 != 0] { wear (theme, light); }); };
        for (int round = 0; round < rounds; ++round)
        {
            if (round == rounds / 2)
                steps->push_back ([this]
                {
                    if (auto* window = findParentComponentOfClass<juce::ResizableWindow>())
                    {
                        window->setFullScreen (false);
                        window->setSize (1, 1);   // as small as it goes
                    }
                });
            for (int i = looks.size(); --i > 0;)
                looks.swap (i, order.nextInt (i + 1));
            for (const auto look : looks)
                add (look);
        }
        for (const auto look : looks)
        {
            add (look);
            for (int i = 0; i < 50; ++i)
                steps->push_back ([] {});
        }
        steps->push_back ([this, onShown]
        {
            session->transport.stop();
            onShown();
            juce::JUCEApplication::getInstance()->quit();   // the demo song isn't one to keep
        });
        runSteps (steps, 0, 20);
    }

    static void runSteps (std::shared_ptr<std::vector<std::function<void()>>> steps, size_t i, int eachMs)
    {
        juce::Timer::callAfterDelay (eachMs, [steps, i, eachMs]
        {
            (*steps)[i]();
            if (i + 1 < steps->size())
                runSteps (steps, i + 1, eachMs);
        });
    }

    /** Runs `then` once the song's unsaved changes are saved or discarded; never if the user cancels. */
    void confirmDiscard (std::function<void()> then)
    {
        stopRender();   // quitting from outside gets past its window: never save what it set aside
        // A take in progress isn't in the song until recording stops, so stop first (keeping it) and count it.
        const bool wasRecording = session->transport.isRecording();
        if (wasRecording)
            session->transport.stop();
        session->grid.finishJam();   // after the take: a jam waits for it

        if (! wasRecording && ! session->song.hasUnsavedChanges())
        {
            then();
            return;
        }

        const auto options = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                 .withTitle ("Unsaved changes")
                                 .withMessage (session->song.isUntitled() ? juce::String ("This song hasn't been saved yet. Save it? Without saving, it goes, with anything recorded in it.")
                                                                          : "Save changes to \"" + session->song.getName() + "\"?")
                                 .withButton ("Save").withButton ("Don't save").withButton ("Cancel")
                                 .withAssociatedComponent (this);

        juce::AlertWindow::showAsync (options, [this, then] (int result)
        {
            if (result == 1)
                save (then);
            else if (result != 0)
                then();
        });
    }

    /** The first sound that comes in at another sample rate than the interface's: offers to switch the interface to it. */
    void offerRate (const juce::Array<juce::File>& files)
    {
        auto* device = audioEngine.getDeviceManager().getCurrentAudioDevice();
        if (session->offeredRate || ! audioEngine.getStorage().get (wwd::settings::offerSampleRate) || device == nullptr || session->song.getEdit().getTransport().isPlaying())
            return;
        const auto now = device->getCurrentSampleRate();
        const auto rate = wwd::rateToOffer (audioEngine.getEngine(), files, device->getAvailableSampleRates(), now);
        if (rate <= 0.0)
            return;
        session->offeredRate = true;
        const auto name = [] (double r) { return juce::String (r / 1000.0, 1).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + " kHz"; };
        const auto options = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                 .withTitle ("Another sample rate")
                                 .withMessage ("This sound was made at " + name (rate) + " and your interface runs at " + name (now)
                                               + ". It plays at the right pitch either way. Switching gives you the sound exactly as it is.")
                                 .withButton ("Switch to " + name (rate)).withButton ("Don't ask again").withButton ("Keep " + name (now))
                                 .withAssociatedComponent (this);
        juce::AlertWindow::showAsync (options, [this, rate] (int result)
        {
            if (result == 2)
                audioEngine.getStorage().set (wwd::settings::offerSampleRate, false);
            if (result != 1 || session == nullptr)
                return;
            if (session->song.getEdit().getTransport().isPlaying())   // started from a controller while this was up
                return statusBar.showNotice ("Stop first, then change the sample rate in Settings.");
            auto setup = audioEngine.getDeviceManager().getAudioDeviceSetup();
            setup.sampleRate = rate;
            if (const auto error = audioEngine.getDeviceManager().setAudioDeviceSetup (setup, true); error.isNotEmpty())
                statusBar.showNotice (error);
        });
    }

    /** Makes a beat track of an audio clip (beat.md "Slicing a loop"). Its hits are found in the background first. */
    void slice (wwd::te::WaveAudioClip& clip, wwd::SliceBy by)
    {
        const auto file = clip.getOriginalFile();
        const auto cutAt = [safe = juce::Component::SafePointer (this), song = &session->song, id = clip.itemID, file] (const std::vector<double>& cuts)
        {
            if (safe == nullptr || safe->session == nullptr || &safe->session->song != song)
                return;
            auto& edit = song->getEdit();
            auto* found = dynamic_cast<wwd::te::WaveAudioClip*> (wwd::te::findClipForID (edit, id));
            if (found == nullptr || found->getOriginalFile() != file)
                return;
            juce::String problem;
            edit.getUndoManager().beginNewTransaction();
            auto* track = wwd::sliceToBeat (*found, cuts, problem);
            if (problem.isNotEmpty())
                safe->statusBar.showNotice (problem);
            if (track != nullptr && ! track->getClips().isEmpty())
                safe->openClip (*track, track->getClips().getFirst());
        };
        switch (by)
        {
            case wwd::SliceBy::quarters:   return cutAt (wwd::cutsEvery (clip, 1.0));
            case wwd::SliceBy::eighths:    return cutAt (wwd::cutsEvery (clip, 0.5));
            case wwd::SliceBy::sixteenths: return cutAt (wwd::cutsEvery (clip, 0.25));
            case wwd::SliceBy::markers:
            {
                std::vector<double> cuts;
                for (const auto& mark : wwd::warpMarks (clip))
                    cuts.push_back (mark.sound);
                return cutAt (cuts);
            }
            case wwd::SliceBy::hits: break;
        }
        wwd::browserThread().addJob ([file, cutAt, &formats = audioEngine.getEngine().getAudioFileFormatManager().readFormatManager]
        {
            std::vector<double> cuts;
            const std::atomic<bool> stop { false };
            if (const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file)); reader != nullptr)
                cuts = wwd::findOnsets (*reader, stop);
            juce::MessageManager::callAsync ([cuts = std::move (cuts), cutAt] { cutAt (cuts); });
        });
    }

    void resized() override
    {
        const auto& t = wwd::ThemeLookAndFeel::theme (*this);
        // Above 0, `gap` floats the panels on the background as tiles.
        auto area = getLocalBounds().reduced (t.gap);
        const auto textLine = juce::roundToInt (t.font (wwd::TextStyle::body).getHeight()) + 2 * t.space.xxs;   // menu and status
        menuPanel.setBounds (area.removeFromTop (menuPanel.heightFor (textLine)));
        statusPanel.setBounds (area.removeFromBottom (statusPanel.heightFor (textLine)));
        menuPanel.setDividers ({ wwd::Side::bottom });
        statusPanel.setDividers ({ wwd::Side::top });
        dockHost.setBounds (area.reduced (0, t.gap));
        frameTime.setViewArea (dockHost.getBounds());
    }

    void lookAndFeelChanged() override { resized(); }

    // Floating panels (`gap` > 0) cast their shadows and glows on the background.
    void paint (juce::Graphics& g) override { wwd::paintOutsideLayers (g, *this); }
    void paintOverChildren (juce::Graphics& g) override { frameTime.frameDone (g); }

    // MenuBarModel
    juce::StringArray getMenuBarNames() override { return { "File", "Edit", "View", "Options", "Help" }; }

    juce::PopupMenu getMenuForIndex (int index, const juce::String&) override
    {
        juce::PopupMenu menu;
        const auto add = [&] (std::initializer_list<const char*> ids) { for (auto* id : ids) menu.addCommandItem (&commandManager, commandOf (id)); };

        if (index == 0)
        {
            add ({ "file.new", "file.open" });
            const auto recent = recentSongs();
            menu.addSubMenu ("Open recent", recent, recent.getNumItems() > 0);
            menu.addSeparator();
            add ({ "file.save", "file.saveAs" });
            menu.addSeparator();
            add ({ "file.export", "file.importAudio", "file.importMidi", "file.exportMidi" });
        }
        else if (index == 1)
        {
            add ({ "edit.undo", "edit.redo" });
            menu.addSeparator();
            add ({ "edit.cut", "edit.copy", "edit.paste", "edit.duplicate", "edit.delete", "edit.selectAll", "edit.rename" });
            menu.addSeparator();
            add ({ "edit.split", "edit.quantize", "clip.loopPlayback", "clip.loop", "clip.edit" });
            juce::PopupMenu timeline;   // timeline.md: markers, sections, tempo
            for (const auto* id : { "marker.add", "marker.previous", "marker.next", "timeline.rename", "section.add", "section.loop", "section.previous", "section.next",
                                    "section.movesMusic",
                                    "tempo.addChange", "tempo.addSignatureChange" })
                timeline.addCommandItem (&commandManager, commandOf (id));
            menu.addSubMenu ("Timeline", timeline);
        }
        else if (index == 2)
        {
            for (const auto* id : viewPanels)
                menu.addCommandItem (&commandManager, commandOf (juce::String ("view.") + id));
            add ({ "view.sounds" });
            menu.addSeparator();
            add ({ "view.palette", "view.maximise", "view.popOut", "view.closePanel", "view.bringOnScreen", "view.routing", "view.findSound", "view.frameTime" });
            juce::PopupMenu ruler;   // the arrangement ruler's rows (timeline.md)
            for (const auto* id : { "view.rulerSections", "view.rulerMarkers", "view.rulerTempo", "view.markerLines" })
                ruler.addCommandItem (&commandManager, commandOf (id));
            menu.addSubMenu ("Ruler", ruler);
            add ({ "view.pinMain" });
            menu.addSeparator();
            juce::PopupMenu tabs;
            for (int i = 1; i <= std::min (9, (int) workspaces.getTabs().size()); ++i)
                tabs.addCommandItem (&commandManager, commandOf ("workspace." + juce::String (i)));
            tabs.addSeparator();
            for (const auto* id : { "workspace.new", "workspace.reset", "workspace.savePreset", "workspace.close" })
                tabs.addCommandItem (&commandManager, commandOf (id));
            menu.addSubMenu ("Workspaces", tabs);
        }
        else if (index == 3)
            add ({ "options.computerKeyboard", "options.keys", "options.settings" });
        else
            add ({ "help.guide" });

        return menu;
    }

    void menuItemSelected (int, int) override {}

    // ApplicationCommandTarget: one command per action, in the list's order.
    juce::ApplicationCommandTarget* getNextCommandTarget() override { return nullptr; }

    static juce::CommandID commandOf (const juce::String& id)
    {
        const auto& list = wwd::allActions();
        for (size_t i = 0; i < list.size(); ++i)
            if (list[i].id == id)
                return (juce::CommandID) i + 1;
        jassertfalse;   // not in the list
        return 0;
    }

    void getAllCommands (juce::Array<juce::CommandID>& commands) override
    {
        for (size_t i = 0; i < wwd::allActions().size(); ++i)
            commands.add ((juce::CommandID) i + 1);
    }

    void getCommandInfo (juce::CommandID command, juce::ApplicationCommandInfo& info) override
    {
        const auto& a = wwd::allActions()[(size_t) command - 1];
        info.setInfo (actions.nameOf (a.id), a.description, a.category, 0);
        for (const auto& key : a.keys)
            info.addDefaultKeypress (key.getKeyCode(), key.getModifiers());
        info.setActive (actions.isEnabled (a.id));
        info.setTicked (actions.isTicked (a.id));
    }

    bool perform (const InvocationInfo& info) override
    {
        return actions.run (wwd::allActions()[(size_t) info.commandID - 1].id);
    }

private:
    /** What the app itself does for each action, whichever panel has focus; a focused panel's handler for the same
        action comes first (actions.md). Every handler that reads the song runs only while one is open. */
    void addAppActions()
    {
        auto& a = appActions;
        const auto clips = [this] { return session->selection.getClips(); };
        const auto hasClips = [this] { return session != nullptr && ! session->selection.getClips().isEmpty(); };
        const auto edit = [this]() -> wwd::te::Edit& { return session->song.getEdit(); };

        a.handle ("file.new", [this] { confirmDiscard ([this] { openNew(); }); });
        a.handle ("file.open", [this] { confirmDiscard ([this] { chooseSongToOpen(); }); });
        a.handle ("file.openRecent", [this] { wwd::styleMenu::show (recentSongs()); }, [this] { return recentSongs().getNumItems() > 0; });
        a.handle ("file.save", [this] { save(); });
        a.handle ("file.saveAs", [this]
        {
            if (session->transport.isRecording())
                session->transport.stop();
            chooseSaveAs();
        });
        a.handle ("file.export", [this] { showExport(); });
        a.handle ("file.importAudio", [this] { chooseAudioToImport(); });
        a.handle ("file.importMidi", [this] { chooseMidiToImport(); });
        a.handle ("file.exportMidi", [this] { chooseMidiExport (*selectedMidiClip()); }, [this] { return selectedMidiClip() != nullptr; });

        const auto notMidTake = [this, edit] { return session != nullptr && ! wwd::isAnythingRecording (edit()); };
        a.handle ("edit.undo", [edit] { wwd::undo (edit()); }, notMidTake);
        a.handle ("edit.redo", [edit] { wwd::redo (edit()); }, notMidTake);
        // A panel renames what's selected in it; anywhere else, the selected track.
        a.handle ("edit.rename", [this]
        {
            wwd::appearance::askForName ("Rename track", session->selection.getTrack()->getName(),
                                         [track = wwd::te::makeSafeRef (*session->selection.getTrack())] (juce::String name)
            {
                if (track != nullptr)
                    wwd::rename (*track, name);
            });
        }, [this] { return session != nullptr && dynamic_cast<wwd::te::AudioTrack*> (session->selection.getTrack()) != nullptr; });   // not Main
        a.handle ("edit.split", [this, edit]
        {
            if (const auto range = session->selection.getRange(); range.has_value() && ! range->isCursor())
            {
                edit().getUndoManager().beginNewTransaction();
                return wwd::splitAtRange (range->tracks, range->time);
            }
            auto split = session->selection.getClips();
            if (auto* track = dynamic_cast<wwd::te::ClipTrack*> (session->selection.getTrack()); split.isEmpty() && track != nullptr)
                split.addArray (track->getClips());
            edit().getUndoManager().beginNewTransaction();
            split.addArray (wwd::splitClips (split, edit().getTransport().getPosition()));
            session->selection.selectClips (split);
        });
        a.handle ("edit.quantize", [this, edit, clips] { wwd::quantizeClips (edit(), clips(), wwd::NoteAdjustments::quantizeOptions (&audioEngine.getStorage())); }, hasClips);

        a.handle ("clip.edit", [this, clips] { openClip (*clips().getFirst()->getTrack(), clips().getFirst()); },
                  hasClips);
        wwd::handleTimeAndPitch (a, [this]
        {
            juce::Array<wwd::te::AudioClipBase*> found;
            if (session != nullptr)
                for (auto* clip : session->selection.getClips())
                    if (auto* audio = dynamic_cast<wwd::te::AudioClipBase*> (clip))
                        found.add (audio);
            return found;
        });
        wwd::handleSlicing (a, [this]() -> wwd::te::Clip* { return session != nullptr ? session->arrangement.chosenClip() : nullptr; },
                            [this] (wwd::te::WaveAudioClip& clip, wwd::SliceBy by) { slice (clip, by); });
        // All on, unless every one already loops (Live's Ctrl+L on several clips).
        const auto allLoop = [clips, hasClips]
        {
            if (! hasClips())
                return false;
            const auto c = clips();
            return std::all_of (c.begin(), c.end(), [] (auto* clip) { return ! clip->canLoop() || wwd::loops (*clip); });
        };
        a.handle ("clip.loop", [edit, clips, allLoop]
        {
            const auto on = ! allLoop();
            edit().getUndoManager().beginNewTransaction();
            for (auto* clip : clips())
                wwd::setLooping (*clip, on);
        }, hasClips, allLoop);
        const auto toLoop = [this, clips]() -> wwd::te::TimeRange   // the selected time, else what the clips cover
        {
            if (session == nullptr)
                return {};
            if (const auto picked = session->selection.getRange(); picked.has_value() && ! picked->isCursor())
                return picked->time;
            const auto chosen = clips();
            if (chosen.isEmpty())
                return {};
            auto range = chosen.getFirst()->getEditTimeRange();
            for (auto* clip : chosen)
                range = range.getUnionWith (clip->getEditTimeRange());
            return range;
        };
        a.handle ("clip.loopPlayback", [edit, toLoop] { wwd::toggleLoopOver (edit(), toLoop()); }, [this, clips, hasClips]
        {
            const auto picked = session != nullptr ? session->selection.getRange() : std::nullopt;
            return (hasClips() && ! wwd::isCell (*clips().getFirst())) || (picked.has_value() && ! picked->isCursor());
        }, [this, edit, toLoop] { return session != nullptr && wwd::loopsOver (edit(), toLoop()); });
        const auto chanceClips = [this, clips]
        {
            juce::Array<wwd::te::Clip*> found;
            if (session != nullptr)
                for (auto* clip : clips())
                    if (auto* midi = dynamic_cast<wwd::te::MidiClip*> (clip); midi != nullptr && wwd::usesChance (*midi))
                        found.add (clip);
            return found;
        };
        a.handle ("clip.newChanceRoll", [edit, chanceClips]
        {
            edit().getUndoManager().beginNewTransaction();
            for (auto* clip : chanceClips())
                wwd::newChanceRoll (*clip);
        }, [chanceClips] { return ! chanceClips().isEmpty(); });
        // The groove's actions on selected clips (midi-tools.md): extract from the first MIDI clip, commit every grooved one.
        const auto midiClips = [clips]
        {
            juce::Array<wwd::te::MidiClip*> list;
            for (auto* c : clips())
                if (auto* midi = dynamic_cast<wwd::te::MidiClip*> (c))
                    list.add (midi);
            return list;
        };
        const auto allEarly = [midiClips]
        {
            const auto c = midiClips();
            return ! c.isEmpty() && std::all_of (c.begin(), c.end(), [] (auto* clip) { return wwd::playsEarlyNotes (*clip); });
        };
        a.handle ("notes.earlyNotes", [edit, midiClips, allEarly]   // the Notes panel's own is its clip's
        {
            const auto on = ! allEarly();
            edit().getUndoManager().beginNewTransaction();
            for (auto* clip : midiClips())
                wwd::setPlaysEarlyNotes (*clip, on);
        }, [this, midiClips] { return session != nullptr && ! midiClips().isEmpty(); },
           [this, allEarly] { return session != nullptr && allEarly(); });
        a.handle ("notes.extractGroove", [edit, midiClips]
        {
            edit().getUndoManager().beginNewTransaction();
            wwd::extractGroove (*midiClips().getFirst());
        }, [this, midiClips] { return session != nullptr && ! midiClips().isEmpty(); });
        a.handle ("notes.commitGroove", [edit, midiClips]
        {
            edit().getUndoManager().beginNewTransaction();
            for (auto* clip : midiClips())
                if (! wwd::grooveOf (*clip).isOff())
                    wwd::commitGroove (*clip);
        }, [this, midiClips]
        {
            if (session == nullptr)
                return false;
            const auto list = midiClips();
            return std::any_of (list.begin(), list.end(), [] (auto* c) { return ! wwd::grooveOf (*c).isOff(); });
        });

        const auto addTrack = [this, edit] (auto make)
        {
            edit().getUndoManager().beginNewTransaction();
            auto* track = make (edit());
            session->selection.selectTrack (track);
            return track;
        };
        a.handle ("track.newAudio", [addTrack] { addTrack (wwd::addAudioTrack); });
        a.handle ("track.newMidi", [addTrack] { addTrack ([] (wwd::te::Edit& e) { return wwd::addMidiTrack (e, nullptr); }); });
        a.handle ("track.newBeat", [this, addTrack, edit]
        {
            // With one blank bar at the playhead's bar, shown in the Beat view (beat.md; Stephen's 9.0c playtest).
            auto* track = addTrack (wwd::addBeatTrack);
            if (track == nullptr)
                return;
            auto* clip = wwd::addClip (*track, wwd::newClipRange (edit(), edit().getTransport().getPosition()));
            openClip (*track, clip);
        });
        a.handle ("track.newBus", [addTrack] { addTrack (wwd::addBus); });
        // As the arm button's Ctrl-click: added to the armed ones.
        const auto armable = [this]() -> wwd::te::AudioTrack*
        {
            auto* track = session != nullptr ? dynamic_cast<wwd::te::AudioTrack*> (session->selection.getTrack()) : nullptr;
            return track != nullptr && wwd::canArm (*track) ? track : nullptr;
        };
        a.handle ("track.arm", [this, armable]
        {
            wwd::clickArm (*armable(), true);
            session->arrangement.refreshHeaders();
        }, [armable] { return armable() != nullptr; }, [armable] { return armable() != nullptr && wwd::isArmed (*armable()); });
        a.handle ("track.savePreset", [this]
        {
            auto* selected = session->selection.getTrack();
            wwd::appearance::askForName ("Name the preset", wwd::displayName (*selected), [this, ref = wwd::te::makeSafeRef (*selected)] (const juce::String& name)
            {
                auto* track = ref.get();
                if (track == nullptr)   // deleted, or its song closed
                    return;
                juce::String problem;
                const auto folder = wwd::PresetFolders (track->edit.engine).mine.getChildFile (wwd::isBeatTrack (*track) ? "Drum kits" : "Chains");
                const auto file = wwd::savePreset (wwd::deviceChain (*track), folder, name, problem);
                statusBar.showNotice (problem.isEmpty() ? "Saved " + file.getFileNameWithoutExtension() + " in My presets" : problem);
            });
        }, [this] { return session != nullptr && session->selection.getTrack() != nullptr && ! wwd::deviceChain (*session->selection.getTrack()).isEmpty(); });
        const auto effects = [this]   // the selected track's
        {
            juce::Array<wwd::te::Plugin*> found;
            if (auto* track = session != nullptr ? session->selection.getTrack() : nullptr)
                for (auto* plugin : wwd::deviceChain (*track))
                    if (! wwd::isInstrument (*plugin) && ! wwd::isMidiEffect (*plugin))
                        found.add (plugin);
            return found;
        };
        a.handle ("track.rack", [this, effects]
        {
            auto* track = session->selection.getTrack();
            track->edit.getUndoManager().beginNewTransaction();
            wwd::makeRack (*track, effects());
        }, [effects] { return ! effects().isEmpty(); });
        const auto picked = [this, edit]
        {
            auto tracks = session != nullptr ? session->selection.getTracks() : juce::Array<wwd::te::Track*>();
            tracks.removeAllInstancesOf (session != nullptr ? &wwd::mainTrack (edit()) : nullptr);
            return tracks;
        };
        const auto anyPicked = [picked] { return ! picked().isEmpty(); };
        const auto onePicked = [this, picked] { return session != nullptr && picked().contains (session->selection.getTrack()) ? session->selection.getTrack() : nullptr; };
        const auto step = [edit] { edit().getUndoManager().beginNewTransaction(); };
        a.handle ("track.delete", [edit, picked, step] { step(); wwd::deleteTracks (edit(), picked()); }, [anyPicked, notMidTake] { return anyPicked() && notMidTake(); });
        a.handle ("track.group", [this, edit, picked, step]
        {
            step();
            if (auto* group = wwd::groupTracks (edit(), picked()))
                session->selection.selectTrack (group);
        }, anyPicked);
        a.handle ("track.ungroup", [onePicked, step] { step(); wwd::ungroup (*onePicked()); }, [onePicked] { return onePicked() != nullptr && wwd::isGroup (*onePicked()); });
        a.handle ("track.fold", [onePicked] { wwd::setFolded (*onePicked(), ! wwd::isFolded (*onePicked())); },
                  [onePicked] { return onePicked() != nullptr && wwd::isGroup (*onePicked()); },
                  [onePicked] { return onePicked() != nullptr && wwd::isFolded (*onePicked()); });
        a.handle ("track.moveUp", [edit, picked, step] { step(); wwd::nudgeTracks (edit(), picked(), -1); }, anyPicked);
        a.handle ("track.moveDown", [edit, picked, step] { step(); wwd::nudgeTracks (edit(), picked(), 1); }, anyPicked);
        a.handle ("track.soloSafe", [onePicked, picked]
        {
            const auto safe = ! wwd::isSoloSafe (*onePicked());
            for (auto* track : picked())
                wwd::setSoloSafe (*track, safe);
        }, [onePicked] { return onePicked() != nullptr; }, [onePicked] { return onePicked() != nullptr && wwd::isSoloSafe (*onePicked()); });
        a.handle ("track.transposeInput", [this, onePicked, step]
        {
            step();
            auto* pitch = wwd::transposeInput (*dynamic_cast<wwd::te::AudioTrack*> (onePicked()));
            session->selection.selectTrack (onePicked());
            dockHost.showPanel ("devices");
            session->devicePanel.highlight (pitch);
        }, [onePicked]
        {
            auto* track = dynamic_cast<wwd::te::AudioTrack*> (onePicked());
            return track != nullptr && wwd::takesSounds (*track);
        });
        const auto bounceable = [this, picked]
        {
            const auto range = session != nullptr ? session->selection.getRange() : std::nullopt;
            const auto tracks = range.has_value() && ! range->isCursor() ? range->tracks : picked();
            return std::any_of (tracks.begin(), tracks.end(), [] (auto* t) { return wwd::canBounce (*t); });
        };
        const auto frozen = [onePicked] { return onePicked() != nullptr && wwd::isFrozen (*onePicked()); };
        a.handle ("track.freeze", [this, picked, step, frozen]
        {
            if (! frozen())
                return bounceTracks (picked(), {}, true);
            step();
            for (auto* track : picked())
                if (auto* audio = dynamic_cast<wwd::te::AudioTrack*> (track))
                    wwd::unfreeze (*audio);
        }, [bounceable, frozen] { return bounceable() || frozen(); }, frozen);
        a.handle ("track.bounce", [this, picked]
        {
            const auto range = session->selection.getRange();
            if (range.has_value() && ! range->isCursor())
                return bounceTracks (range->tracks, range->time, false);
            bounceTracks (picked(), {}, false);
        }, bounceable);
        const auto selectedTrack = [this] { return session != nullptr ? session->selection.getTrack() : nullptr; };
        a.handle ("track.showAutomation", [selectedTrack] { wwd::setLanesOpen (*selectedTrack(), ! wwd::lanesOpen (*selectedTrack())); },
                  [selectedTrack] { return selectedTrack() != nullptr; },
                  [selectedTrack] { return selectedTrack() != nullptr && wwd::lanesOpen (*selectedTrack()); });
        a.handle ("track.showTakes", [selectedTrack] { wwd::takes::setShown (*selectedTrack(), ! wwd::takes::isShown (*selectedTrack())); },
                  [selectedTrack] { return selectedTrack() != nullptr && ! wwd::takes::lanesOf (*selectedTrack()).empty(); },
                  [selectedTrack] { return selectedTrack() != nullptr && wwd::takes::isShown (*selectedTrack()); });
        const auto onTrack = [selectedTrack] { return selectedTrack() != nullptr; };
        const auto onTakes = [selectedTrack] { return selectedTrack() != nullptr && wwd::takes::lanesOf (*selectedTrack()).size() > 1; };
        for (const auto& [id, by] : { std::pair ("take.next", 1), std::pair ("take.previous", -1) })
            a.handle (id, [this, selectedTrack, step = by]
            {
                auto& track = *selectedTrack();
                track.edit.getUndoManager().beginNewTransaction();
                const auto take = wwd::takes::useNext (track, step);
                if (wwd::takes::isShown (track))
                    session->selection.selectTake (track, wwd::takes::idOf (take));
            }, onTakes);
        const auto onTake = [this, notMidTake] { return notMidTake() && session->selection.getTake().has_value(); };
        a.handle ("take.use", [this, edit]
        {
            const auto take = *session->selection.getTake();
            edit().getUndoManager().beginNewTransaction();
            wwd::takes::useAll (*take.track, take.lane);
        }, onTake);
        a.handle ("take.delete", [this, edit]
        {
            const auto take = *session->selection.getTake();
            edit().getUndoManager().beginNewTransaction();
            wwd::takes::remove (*take.track, take.lane);
        }, onTake);
        a.handle ("take.deleteAll", [selectedTrack, edit]
        {
            edit().getUndoManager().beginNewTransaction();
            for (const auto& lane : wwd::takes::lanesOf (*selectedTrack()))
                wwd::takes::remove (*selectedTrack(), lane);
        }, [selectedTrack, notMidTake] { return notMidTake() && selectedTrack() != nullptr && ! wwd::takes::lanesOf (*selectedTrack()).empty(); });
        using Mode = wwd::te::AutomationMode;
        for (const auto& [id, to] : { std::pair ("automation.read", Mode::read), std::pair ("automation.touch", Mode::touch),
                                      std::pair ("automation.latch", Mode::latch), std::pair ("automation.write", Mode::write) })
            a.handle (id, [selectedTrack, mode = to] { wwd::setMode (*selectedTrack(), mode); }, onTrack,
                      [selectedTrack, mode = to] { return selectedTrack() != nullptr && wwd::modeOf (*selectedTrack()) == mode; });
        using Kind = wwd::SourceKind;
        for (const auto& [id, of] : { std::pair ("modulation.macro", Kind::macro), std::pair ("modulation.lfo", Kind::lfo), std::pair ("modulation.steps", Kind::steps),
                                      std::pair ("modulation.random", Kind::random), std::pair ("modulation.follower", Kind::follower), std::pair ("modulation.keys", Kind::keys) })
            a.handle (id, [this, selectedTrack, kind = of]
            {
                auto& track = *selectedTrack();
                track.edit.getUndoManager().beginNewTransaction();
                const auto source = wwd::addSource (track, kind);
                wwd::setShownSource (track, source.id());
                dockHost.showPanel ("devices");
                session->devicePanel.pickSource (source);
            }, [selectedTrack, kind = of] { return selectedTrack() != nullptr && wwd::canHaveSource (*selectedTrack(), kind); });
        // The Devices panel's own, from any panel: on the device, rack or source outlined there.
        for (const auto& one : wwd::DevicePanel::everywhere())
        {
            const auto handler = [this, id = juce::String (one.id)] { return session != nullptr ? session->devicePanel.handlerFor (id) : nullptr; };
            a.handle (one.id, [this, handler, opens = one.opens] { if (opens) dockHost.showPanel ("devices"); handler()->run(); },
                      [handler] { const auto* h = handler(); return h != nullptr && (h->enabled == nullptr || h->enabled()); },
                      [handler] { const auto* h = handler(); return h != nullptr && h->ticked != nullptr && h->ticked(); });
        }
        a.handle ("automation.learn", [this]
        {
            auto& learn = session->song.getControlLearn();
            if (learn.getPurpose() == wwd::ControlLearn::automate)
            {
                learn.stop();
                statusBar.showNotice ("Stopped: no control automated");
                return;
            }
            learn.start (wwd::ControlLearn::automate, wwd::laneControls (session->song.getEdit()), [this] (wwd::te::AutomatableParameter& param)
            {
                wwd::showLane (param);
                statusBar.showNotice ("Automating " + wwd::laneName (param) + " on " + param.getTrack()->getName());
                dockHost.showPanel ("arrangement");   // which scrolls to the new lane itself
            });
            statusBar.showNotice ("Automate a control: move a knob, a fader or a control in a plugin's window");
        }, [this] { return session != nullptr; }, [this] { return session != nullptr && session->song.getControlLearn().getPurpose() == wwd::ControlLearn::automate; });

        a.handle ("notes.quantizeInput", [edit]
        {
            auto s = wwd::notesSettingsOf (edit());
            s.quantizeInput = ! s.quantizeInput;
            wwd::setNotesSettings (edit(), s);
        }, nullptr, [this, edit] { return session != nullptr && wwd::notesSettingsOf (edit()).quantizeInput; });
        a.handle ("notes.ghosts", [this] { auto& s = audioEngine.getStorage(); s.set (wwd::settings::notesOtherClips, ! s.get (wwd::settings::notesOtherClips)); },
                  [this] { return session != nullptr; }, [this] { return session != nullptr && audioEngine.getStorage().get (wwd::settings::notesOtherClips); });

        // The timeline (timeline.md): changes at the playhead; the Tempo row's field or list opens on them.
        const auto playhead = [edit] { return edit().getTransport().getPosition(); };
        for (const auto& [id, add] : { std::pair { "tempo.addChange", &wwd::TimelineRuler::addTempo },
                                       std::pair { "tempo.addSignatureChange", &wwd::TimelineRuler::addSignature } })
            a.handle (id, [this, edit, playhead, add = add]
            {
                dockHost.showPanel ("arrangement");
                wwd::showRow (edit(), wwd::RulerRow::tempo, true);
                session->arrangement.resized();
                (session->arrangement.getTimeline().*add) (playhead());
            }, [this, edit] { return session != nullptr && ! wwd::isAnythingRecording (edit()); });
        // Markers (timeline.md "Markers"): added at the playhead, on the grid unless playing; jumps go through the transport, so
        // playing carries on from the marker and Stop can return there.
        a.handle ("marker.add", [this, edit, playhead]
        {
            edit().getUndoManager().beginNewTransaction();
            const auto at = edit().getTransport().isPlaying() ? playhead() : session->arrangement.snapped (playhead());
            if (auto* marker = wwd::addMarker (edit(), at))
            {
                wwd::showRow (edit(), wwd::RulerRow::markers, true);
                session->selection.selectTimelineItem (marker);
            }
            else
                statusBar.showNotice ("There's a marker at the playhead already.");
        });
        a.handle ("section.add", [this, edit, playhead]
        {
            wwd::showRow (edit(), wwd::RulerRow::sections, true);
            session->arrangement.resized();
            if (! session->arrangement.getTimeline().addSectionAt (playhead()))
                statusBar.showNotice ("There's a section at the playhead already.");
        });
        const auto jumpTo = [this] (wwd::te::Clip* marker)
        {
            if (marker != nullptr)
                session->transport.jumpTo (marker->getPosition().getStart());
        };
        for (int i = 1; i <= 9; ++i)
            a.handle ("marker.goTo" + juce::String (i), [edit, jumpTo, i] { jumpTo (wwd::markerNumbered (edit(), i)); },
                      [this, edit, i] { return session != nullptr && wwd::markerNumbered (edit(), i) != nullptr; });
        a.handle ("marker.next", [edit, jumpTo, playhead] { jumpTo (wwd::nextMarker (edit(), playhead())); },
                  [this, edit, playhead] { return session != nullptr && wwd::nextMarker (edit(), playhead()) != nullptr; });
        a.handle ("marker.previous", [edit, jumpTo, playhead] { jumpTo (wwd::previousMarker (edit(), playhead())); },
                  [this, edit, playhead] { return session != nullptr && wwd::previousMarker (edit(), playhead()) != nullptr; });
        a.handle ("section.next", [edit, jumpTo, playhead] { jumpTo (wwd::nextSection (edit(), playhead())); },
                  [this, edit, playhead] { return session != nullptr && wwd::nextSection (edit(), playhead()) != nullptr; });
        a.handle ("section.previous", [edit, jumpTo, playhead] { jumpTo (wwd::previousSection (edit(), playhead())); },
                  [this, edit, playhead] { return session != nullptr && wwd::previousSection (edit(), playhead()) != nullptr; });

        const auto rowToggle = [this, edit] (const char* id, wwd::RulerRow row)
        {
            appActions.handle (id, [this, edit, row]
            {
                session->arrangement.getTimeline().setRowShown (row, ! wwd::showsRow (edit(), row));
            }, nullptr,
                               [this, edit, row] { return session != nullptr && wwd::showsRow (edit(), row); });
        };
        rowToggle ("view.rulerSections", wwd::RulerRow::sections);
        rowToggle ("view.rulerMarkers", wwd::RulerRow::markers);
        rowToggle ("view.rulerTempo", wwd::RulerRow::tempo);

        for (const auto& [id, setting] : { std::pair { "view.markerLines", &wwd::settings::markerLines }, std::pair { "section.movesMusic", &wwd::settings::sectionsMoveMusic } })
            a.handle (id, [this, setting = setting] { auto& s = audioEngine.getStorage(); s.set (*setting, ! s.get (*setting)); }, nullptr,
                      [this, setting = setting] { return audioEngine.getStorage().get (*setting); });

        a.handle ("view.pinMain", [edit] { wwd::setPinsMain (edit(), ! wwd::pinsMain (edit())); }, nullptr,
                  [this, edit] { return session != nullptr && wwd::pinsMain (edit()); });

        // The Session grid (session.md), whichever panel has the keys.
        a.handle ("session.stopAll", [edit] { wwd::stopAllCells (edit()); });
        a.handle ("session.backToArrangement", [edit] { wwd::backToArrangement (edit()); }, [this, edit] { return session != nullptr && wwd::anyPlaysCells (edit()); });
        a.handle ("session.recordJam", [this] { session->grid.toggleJam(); }, [this, notMidTake] { return session != nullptr && (session->grid.isJamOn() || notMidTake()); }, [this] { return session != nullptr && session->grid.isJamOn(); });
        for (int i = 1; i <= 8; ++i)
            a.handle ("session.launchScene" + juce::String (i), [edit, i] { wwd::launchScene (edit(), i - 1); });
        for (auto* id : { "session.launchCell", "session.recordCell", "session.launchScene", "session.stopTrack", "session.addScene", "session.duplicateScene", "session.deleteScene" })
            a.handle (id, [this, id] { session->grid.handlerFor (id)->run(); },
                      [this, id] { return session != nullptr && session->grid.handlerFor (id)->enabled(); });
        a.handle ("transport.play", [this] { session->transport.togglePlay(); });
        a.handle ("transport.goToStart", [this] { session->transport.jumpTo ({}); });
        a.handle ("transport.record", [this] { session->transport.toggleRecord(); });
        a.handle ("transport.loop", [edit] { wwd::toggleLoop (edit()); }, nullptr,
                  [this, edit] { return session != nullptr && edit().getTransport().looping.get(); });
        const auto recorder = [this]() -> wwd::Recorder& { return session->song.getRecorder(); };
        const auto notRecording = [this, edit] { return session != nullptr && ! wwd::isAnythingRecording (edit()); };
        a.handle ("transport.punch", [recorder] { recorder().setPunch (! recorder().isPunchOn()); }, notRecording,
                  [this, recorder] { return session != nullptr && recorder().isPunchOn(); });
        a.handle ("transport.recordAdds", [recorder] { recorder().setAdding (! recorder().isAdding()); }, notRecording,
                  [this, recorder] { return session != nullptr && recorder().isAdding(); });
        a.handle ("transport.capture", [this, recorder]
        {
            const auto clips = recorder().capture();
            clips.isEmpty() ? statusBar.showNotice ("Nothing to capture: play some notes on an armed MIDI track first")
                            : session->selection.selectClips (clips);
        }, notRecording);
        a.handle ("transport.metronome", [edit] { edit().clickTrackEnabled = ! edit().clickTrackEnabled.get(); edit().markAsChanged(); }, nullptr,
                  [this, edit] { return session != nullptr && edit().clickTrackEnabled.get(); });
        auto& storage = audioEngine.getStorage();
        const auto stop = [&a, &storage] (const char* id, wwd::StopBehaviour behaviour)
        {
            a.handle (id, [&storage, behaviour] { storage.set (wwd::settings::stopBehaviour, behaviour); }, nullptr,
                      [&storage, behaviour] { return storage.get (wwd::settings::stopBehaviour) == behaviour; });
        };
        stop ("transport.stopReturns", wwd::StopBehaviour::returnToPlayStart);
        stop ("transport.stopStays", wwd::StopBehaviour::stayWhereStopped);
        stop ("transport.stopToStart", wwd::StopBehaviour::returnToStart);

        for (const auto* id : viewPanels)
            a.handle (juce::String ("view.") + id, [this, id]
            {
                // Ticked and showing: closes it. Ticked but a hidden tab: brings it forward.
                if (dockHost.isShowing (id))
                    dockHost.closePanel (id);
                else
                    dockHost.showPanel (id);
            }, nullptr, [this, id] { return dockHost.isOpen (id); });
        a.handle ("view.sounds", [this]
        {
            audioEngine.getStorage().setBrowserShown (isSampleWork(), ! dockHost.isOpen ("sounds"));
            updateBrowser();
        }, nullptr, [this] { return dockHost.isOpen ("sounds"); });
        a.handle ("view.findSound", [this]
        {
            if (! dockHost.isOpen ("sounds"))
                actions.run ("view.sounds");
            browser.focusSearch();
        });
        a.handle ("help.guide", [this]
        {
            showGuide (! dockHost.isShowing ("guide"));
        }, nullptr, [this] { return dockHost.isOpen ("guide"); });
        a.handle ("view.routing", [this] { dockHost.showPanel ("routing"); }, nullptr, [this] { return dockHost.isOpen ("routing"); });
        a.handle ("view.maximise", [this]
        {
            // While a text field has the keyboard, Tab moves focus as usual.
            if (auto* focus = juce::Component::getCurrentlyFocusedComponent(); dynamic_cast<juce::TextEditor*> (focus) != nullptr)
                focus->moveKeyboardFocusToSibling (true);
            else
                dockHost.toggleMaximised (dockHost.getMaximised().isNotEmpty() ? dockHost.getMaximised() : dockHost.getFocused());
        }, nullptr, [this] { return dockHost.getMaximised().isNotEmpty(); });
        const auto hasFocus = [this] { return dockHost.getFocused().isNotEmpty(); };
        a.handle ("view.popOut", [this] { dockHost.popOut (dockHost.getFocused()); }, hasFocus);
        a.handle ("view.closePanel", [this]
        {
            const auto id = dockHost.getFocused();
            dockHost.closePanel (id);
            dockHost.onClosedByUser (id);
        }, hasFocus);
        a.handle ("view.bringOnScreen", [this] { dockHost.bringAllOnScreen(); });
        a.handle ("view.frameTime", [this] { frameTime.setShown (! frameTime.isShown()); }, nullptr, [this] { return frameTime.isShown(); });
        a.handle ("view.palette", [this]
        {
            if (palette.isVisible())
                return palette.close();
            palette.open (dockHost.getBounds(), actions.focused());
        });

        for (int i = 0; i < 9; ++i)
            a.handle ("workspace." + juce::String (i + 1), [this, i] { workspaces.switchTo (i); showWorkspace(); },
                      [this, i] { return i < (int) workspaces.getTabs().size(); }, [this, i] { return i == workspaces.getCurrent(); })
                .name = [this, i]
                {
                    const auto& tabs = workspaces.getTabs();
                    return i < (int) tabs.size() ? tabs[(size_t) i].name : "Workspace " + juce::String (i + 1);
                };
        a.handle ("workspace.new", [this] { workspaceBar.showPresetMenu(); });
        a.handle ("workspace.reset", [this] { workspaces.reset (workspaces.getCurrent()); showWorkspace(); },
                  [this] { return workspaces.preset (workspaces.getTabs()[(size_t) workspaces.getCurrent()].preset).has_value(); });
        a.handle ("workspace.savePreset", [this] { workspaceBar.saveAsPreset (workspaces.getCurrent()); });
        a.handle ("workspace.close", [this] { workspaces.close (workspaces.getCurrent()); showWorkspace(); },
                  [this] { return workspaces.getTabs().size() > 1; });
        a.handle ("options.settings", [this] { openSettings(); });
        a.handle ("options.keys", [this] { openSettings(); settings.showGroup (wwd::settings::keys); });
        for (int i = 0; const auto* id : { "menu.file", "menu.edit", "menu.view", "menu.options", "menu.help" })   // getMenuBarNames' order
            a.handle (id, [this, i = i++] { menuBar.showMenu (i); });
        a.handle ("options.computerKeyboard", [this]
        {
            auto& kept = audioEngine.getStorage();
            kept.set (wwd::settings::computerKeyboard, ! kept.get (wwd::settings::computerKeyboard));
        }, nullptr, [this] { return audioEngine.getStorage().get (wwd::settings::computerKeyboard); });
        computerKeyboard.setEnabled (audioEngine.getStorage().get (wwd::settings::computerKeyboard), true);   // as it was left
        uiBehaviour().mainWindow = [this] { return getTopLevelComponent(); };
        uiBehaviour().keys = &computerKeyboard;   // plugin windows pass it the keys too
    }

    /** A clip is to be edited (clips.md): the Notes panel, or for a beat clip (or a beat track with none yet) the Beat
        view, which takes focus so the keys go to it. */
    void openClip (wwd::te::Track& track, wwd::te::Clip* clip)
    {
        const auto isAudio = dynamic_cast<wwd::te::AudioClipBase*> (clip) != nullptr;   // it shows the selected one (time-and-pitch.md)
        session->selection.selectTrack (&track);
        if (! isAudio)
            session->selection.editClip (clip);
        const auto id = isAudio ? "audio" : wwd::isBeatTrack (track) ? "beat" : "notes";
        dockHost.showPanel (id);
        focusLater (id);
    }

    /** Focus after the click being handled: the click-to-focus watcher hears a press after the view does, and would
        give focus back to the panel clicked. */
    void focusLater (const juce::String& id)
    {
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this), id]
        {
            if (safe != nullptr)
                safe->dockHost.focus (id);
        });
    }


    wwd::AudioEngine& audioEngine;
    wwd::ThemeManager& themeManager;
    wwd::PluginScanner& pluginScanner;
    wwd::ComputerKeyboard computerKeyboard { [this] { return audioEngine.computerKeyboardInput(); }, [this] (const juce::String& message) { statusBar.showNotice (message); } };
    bool wasScanning = false;
    bool saidMissing = true;   // the open song's missing plugins have been looked for
    juce::ApplicationCommandManager commandManager;
    wwd::ActionScope appActions;
    wwd::Actions actions { appActions };
    wwd::CommandPalette palette { actions };
    wwd::Shortcuts shortcuts;
    wwd::MidiMap midiMap { audioEngine.getEngine() };
    struct OnChange final : juce::ChangeListener
    {
        explicit OnChange (juce::ChangeBroadcaster& b) : broadcaster (b) { broadcaster.addChangeListener (this); }
        ~OnChange() override { broadcaster.removeChangeListener (this); }
        void changeListenerCallback (juce::ChangeBroadcaster*) override { onChange(); }
        juce::ChangeBroadcaster& broadcaster;
        std::function<void()> onChange;
    } shortcutsChanged { shortcuts }, midiMapChanged { midiMap };
    wwd::SettingsWatcher settingsChanged { audioEngine.getStorage(), { &wwd::settings::knobsWait, &wwd::settings::computerKeyboard }, [this] { followSettings(); } };

    void applyShortcuts()
    {
        auto& mappings = *commandManager.getKeyMappings();
        mappings.clearAllKeyPresses();
        for (const auto& a : wwd::allActions())
            for (const auto& key : shortcuts.keysOf (a.id))
                mappings.addKeyPress (commandOf (a.id), key);
    }

    juce::MenuBarComponent menuBar { this };
    wwd::StatusBar statusBar;
    wwd::FrameTimeOverlay frameTime { *this };
    juce::TimedCallback repaintEveryFrame { [this] { getTopLevelComponent()->repaint(); } };   // --snapshot's frame timing
    juce::TooltipWindow tooltips { this };
    wwd::Places places;
    wwd::Preview preview;     // survives song changes
    wwd::ClipClipboard clipboard;   // app-wide, so clips paste into another song
    wwd::BrowserPanel browser;
    wwd::Workspaces workspaces;
    wwd::WorkspaceBar workspaceBar { workspaces };
    /** The menus, and the workspace tabs right-aligned beside them (docking.md "Workspaces and presets"). */
    struct MenuRow final : juce::Component
    {
        MenuRow (juce::Component& m, wwd::WorkspaceBar& b) : menus (m), bar (b) { addAndMakeVisible (menus); addAndMakeVisible (bar); }
        void resized() override
        {
            auto area = getLocalBounds();
            bar.setBounds (area.removeFromRight (std::min (bar.wantedWidth(), area.getWidth() * 2 / 3)));
            menus.setBounds (area);
        }
        juce::Component& menus;
        wwd::WorkspaceBar& bar;
    } menuRow { menuBar, workspaceBar };
    wwd::Panel menuPanel { wwd::Zone::window, {}, menuRow };
    wwd::Panel statusPanel { wwd::Zone::window, {}, statusBar };
    wwd::Panel browserPanel { wwd::Zone::browser, "Sounds", browser };   // DRAFT title
    wwd::GuideView guide { actions, audioEngine.getStorage() };   // survives song changes
    wwd::Panel guidePanel { wwd::Zone::browser, "Guide", guide };
    wwd::SettingsPage settings { audioEngine.getDeviceManager(), audioEngine.getStorage(), themeManager, pluginScanner, places, shortcuts, midiMap };
    wwd::Panel settingsPanel { wwd::Zone::settings, "Settings", settings };   // opens floating (Options > Settings)
    /** The stock sounds (written out the first time a version runs) and the user's presets. */
    static juce::Array<juce::File> builtInPlaces (wwd::te::Engine& engine)
    {
        const wwd::PresetFolders folders (engine);
        wwd::writeStockSounds (folders.stock);
        folders.mine.createDirectory();
        return { folders.stock, folders.mine, wwd::Song::defaultFolder() };
    }

    bool updatingBrowser = false;
    juce::TimedCallback saveWorkspaces { [this] { saveWorkspaces.stopTimer(); workspaces.save(); } };
    wwd::DockHost dockHost;   // after the panels it shows, so it goes first
    std::unique_ptr<Session> session;
    std::unique_ptr<wwd::TrackRender> trackRender;   // while a bounce or freeze renders
    wwd::Exporter exporter;   // after the session, so it stops before the song it renders goes
    std::unique_ptr<juce::AlertWindow> exportWindow;   // modal while the exporter runs
    double exportProgress = 0.0;                       // its bar
    std::unique_ptr<juce::FileChooser> chooser;

    wwd::AppUIBehaviour& uiBehaviour() { return static_cast<wwd::AppUIBehaviour&> (audioEngine.getEngine().getUIBehaviour()); }

    /** The Guide is open or closed for the whole app, so it follows you from tab to tab; where it sits is each
        workspace's (help.md). */
    void showGuide (bool shown)
    {
        audioEngine.getStorage().setPortalState ("guide.shown", shown ? "1" : "");
        if (shown)
            dockHost.showPanel ("guide", wwd::DockSide::right);
        else
            dockHost.closePanel ("guide");
    }

    /** Settings and Routing floating or in a window of their own are pop-ups (docking.md "Pop-ups"): never kept in a
        workspace, so switching workspace doesn't bring back one closed elsewhere. Routing docked is part of the layout. */
    static constexpr const char* popUps[] { "settings", "routing" };
    static wwd::Layout withoutPopUps (wwd::Layout layout)
    {
        for (const auto* id : popUps)
            if (const auto where = layout.where (id); where == wwd::Layout::Where::floating || where == wwd::Layout::Where::poppedOut)
                layout = layout.close (id);
        return layout;
    }

    /** The current workspace tab, after it changed or another became current (docking.md "Workspaces and presets"). */
    void showWorkspace()
    {
        // The pop-ups belong to the app, not a workspace: one that's open stays open over the next.
        juce::StringArray open;
        for (const auto* id : popUps)
            if (const auto where = dockHost.getLayout().where (id); where == wwd::Layout::Where::floating || where == wwd::Layout::Where::poppedOut)
                open.add (id);
        dockHost.setLayout (withoutPopUps (workspaces.layout()));
        for (const auto& id : open)
            dockHost.showPanel (id);
        if (const auto guideShown = audioEngine.getStorage().getPortalState ("guide.shown").isNotEmpty(); guideShown != dockHost.isOpen ("guide"))
            showGuide (guideShown);
        menuRow.resized();   // the tabs' names may have changed
        workspaceBar.repaint();
        saveWorkspaces.startTimer (1000);
        commandManager.commandStatusChanged();
        updateBrowser();
    }

    /** Drops a render in progress, its files with it, and puts back what it had set aside in the song. */
    void stopRender()
    {
        exporter.cancel();
        exportWindow = nullptr;
        trackRender.reset();
    }

    /** Tracktion stops reaching the song (MIDI controllers, learn) before it goes. */
    void closeSession()
    {
        stopRender();   // it renders the song
        palette.close();   // its actions would run on the views that go
        juce::PopupMenu::dismissAllActiveMenus();   // so would a right-click menu's
        for (const auto* id : songPanels)   // the session's panels go with it
            dockHost.setPanel (id, nullptr);
        uiBehaviour().setOpenEdit (nullptr);
        session.reset();
    }

    void open (const juce::File& file)
    {
        closeSession();   // the old song's views and Edit go first
        audioEngine.configureInputs();
        session = std::make_unique<Session> (audioEngine.getEngine(), audioEngine.getStorage(), file, actions, clipboard);
        uiBehaviour().setOpenEdit (&session->song.getEdit());
        session->grid.onJam = [this] (bool on)
        {
            session->song.holdLoopOff (on);
            if (! on && session->beat.isShowing())
                session->beat.updateLoop();
        };
        session->grid.keepJamWith ([this] (const juce::ValueTree& jam) { session->song.keepJam (jam); });
        session->transport.onStopped = [this] { session->grid.songStopped(); };
        session->arrangement.onOpenClip = session->grid.onOpenClip = [this] (wwd::te::Track& track, wwd::te::Clip* clip) { openClip (track, clip); };
        session->arrangement.onSoundsAdded = session->grid.onSoundsAdded = [this] (const juce::Array<juce::File>& files) { offerRate (files); };
        session->arrangement.clicksSnap = [this] { return audioEngine.getStorage().get (wwd::settings::playheadSnaps); };
        session->audio.onJump = session->arrangement.getTimeline().onJump = [this] (wwd::te::TimePosition time) { session->transport.jumpTo (time); };
        session->audio.onSlice = [this] (wwd::te::WaveAudioClip& clip, wwd::SliceBy by) { slice (clip, by); };
        session->beat.onShowTrack = [this] (wwd::te::Track& track) { session->selection.selectTrack (&track); dockHost.showPanel ("devices"); };
        session->beat.onEditRow = [this] (wwd::te::Clip& clip)
        {
            session->selection.editClip (&clip);   // the Notes panel shows the clip the Beat view edits
            dockHost.showPanel ("notes");
            focusLater ("notes");
        };
        session->devicePanel.onNotice = session->beat.onNotice = session->grid.onNotice = session->arrangement.onNotice = [this] (const juce::String& message) { statusBar.showNotice (message); };
        session->selection.addChangeListener (this);   // the browser shows itself for a track with a Sampler
        dockHost.setPanel ("transport", &session->transportPanel, [this]
        {
            return juce::Point<int> (0, session->transportPanel.heightFor (wwd::ThemeLookAndFeel::theme (session->transportPanel).size.row));
        });
        dockHost.setPanel ("arrangement", &session->arrangementPanel);
        dockHost.setPanel ("session", &session->gridPanel);
        dockHost.setPanel ("mixer", &session->mixerPanel);
        session->mixer.onMinimumChanged = [this] { dockHost.relayout(); };
        dockHost.setPanel ("beat", &session->beatPanel);
        dockHost.setPanel ("notes", &session->notesPanel);
        dockHost.setPanel ("audio", &session->audioPanel);
        dockHost.setPanel ("routing", &session->routingPanel);
        dockHost.setPanel ("devices", &session->devicesPanel);
        if (dockHost.getFocused().isEmpty())
            dockHost.focus ("arrangement");   // the keys go to the arrangement until another panel is clicked (actions.md)
        updateBrowser();
        if (! session->song.isUntitled())
            audioEngine.getStorage().addRecentSong (session->song.getFile());
        if (const auto error = session->song.getLoadError(); error.isNotEmpty())
            statusBar.showNotice (error);
        session->song.onNotice = [this] (const juce::String& message)
        {
            statusBar.showNotice (message);
            audioEngine.getStorage().addRecentSong (session->song.getFile());
        };
        resized();
        timerCallback();
        saidMissing = false;   // from the next tick: at launch the look for new plugins has begun by then
        if (const auto other = session->song.getOtherVersion(); other != juce::File())
            askWhichVersion (other);
    }

    /** Once for each song and what it lacks, when the look for plugins is over (portability.md). */
    void sayMissingPlugins()
    {
        const auto missing = wwd::missingPlugins (session->song.getEdit());
        if (missing.isEmpty() || ! audioEngine.getStorage().firstMissing (session->song.getFile(), missing))
            return;
        const auto options = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::InfoIcon)
                                 .withTitle ("Plugins this computer doesn't have")
                                 .withMessage (missing.joinIntoString ("\n") + "\n\nThey're silent here, and their settings are kept for when you have them. "
                                               "To hear a track without its plugins, freeze it on the computer that has them (right-click the track) and save: its sound comes along.")
                                 .withButton ("OK").withAssociatedComponent (this);
        juce::AlertWindow::showAsync (options, nullptr);
    }

    /** The song opened as last saved, but there's unsaved work beside it (recovery.md "Two versions of a song"). */
    void askWhichVersion (const juce::File& other)
    {
        const auto song = session->song.getFile();
        const auto when = [] (const juce::File& f) { return f.getLastModificationTime().toString (true, true, false); };
        const auto elsewhere = ! other.hasFileExtension (wwd::Song::extension);
        auto options = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                 .withTitle ("Two versions of \"" + session->song.getName() + "\"")
                                 .withMessage ("It was last saved " + when (song) + ". There is also unsaved work from " + when (other)
                                               + (elsewhere ? ", on another computer. It may still be open there."
                                                            : ", from before that save, when the app didn't close properly.")
                                               + "\n\nWhichever you open, the other is kept beside it.")
                                 .withButton ("Open the unsaved work").withAssociatedComponent (this);
        if (elsewhere)
            options = options.withButton ("Put it aside");   // it's a leftover: the question won't come again
        options = options.withButton ("Open the saved song");
        juce::AlertWindow::showAsync (options, [this, song, other] (int result)
        {
            // JUCE's numbers: 1 is the first button, 0 the last (and Esc).
            if (result == 0 || session == nullptr || session->song.getFile() != song)
                return;
            if (session->song.hasUnsavedChanges() && ! session->song.save())   // takes a crash cut off came back into it
                return statusBar.showNotice ("Couldn't save " + session->song.getName() + ", so it stays open.");
            closeSession();
            const auto done = result == 1 ? wwd::Song::openInstead (song, other) : wwd::Song::setAside (song) != juce::File();
            open (song);
            if (! done)
                statusBar.showNotice ("Couldn't open or move " + other.getFullPathName() + ". It's untouched.");
        });
    }

    /** File ▸ Export (docs/systems/export.md): what, which range and which format, then the files go to the song's
        exports/ folder in the background, with progress in the status strip. */
    void showExport()
    {
        auto* window = new juce::AlertWindow ("Export", "WAV files go to the song's exports folder.", juce::MessageBoxIconType::NoIcon, this);
        window->addComboBox ("what", { "Mix", "Stems (each track to Main, each bus)" }, "What");
        // Whole song, Loop, then each section (timeline.md "Export a section").
        auto ranges = std::vector<std::pair<juce::String, wwd::ExportRange>> { { "Whole song", wwd::ExportRange::song }, { "Loop", wwd::ExportRange::loop } };
        for (auto& section : wwd::sectionRanges (session->song.getEdit()))
            ranges.push_back (section);
        juce::StringArray rangeNames;
        for (const auto& [label, range] : ranges)
            rangeNames.add (label);
        window->addComboBox ("range", rangeNames, "Range");
        auto* device = audioEngine.getDeviceManager().getCurrentAudioDevice();
        const auto interfaceRate = device != nullptr ? device->getCurrentSampleRate() : 0.0;
        const auto inKHz = [] (double rate) { return (std::fmod (rate, 1000.0) == 0.0 ? juce::String ((int) rate / 1000) : juce::String (rate / 1000.0)) + " kHz"; };
        std::vector<double> rates { 44100.0, 48000.0, 96000.0 };
        juce::StringArray rateNames;
        for (const auto rate : rates)
            rateNames.add (inKHz (rate));
        if (interfaceRate > 0.0)   // first, so it's what you get
        {
            rates.insert (rates.begin(), interfaceRate);
            rateNames.insert (0, "As the interface (" + inKHz (interfaceRate) + ")");
        }
        window->addComboBox ("rate", rateNames, "Sample rate");
        window->addComboBox ("format", { "24-bit", "16-bit", "32-bit float" }, "Format");   // DRAFT default 24-bit
        window->addButton ("Export", 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        window->enterModalState (true, juce::ModalCallbackFunction::create ([this, window, ranges, rates] (int result)
        {
            if (result != 1 || session == nullptr)
                return;
            const auto stems = window->getComboBoxComponent ("what")->getSelectedItemIndex() == 1;
            const auto range = ranges[(size_t) juce::jlimit (0, (int) ranges.size() - 1, window->getComboBoxComponent ("range")->getSelectedItemIndex())].second;
            const int bitDepths[] { 24, 16, 32 };
            const auto bitDepth = bitDepths[juce::jmax (0, window->getComboBoxComponent ("format")->getSelectedItemIndex())];
            startExport (range, stems, bitDepth, rates[(size_t) juce::jlimit (0, (int) rates.size() - 1, window->getComboBoxComponent ("rate")->getSelectedItemIndex())]);
        }), true);
    }

    /** The export runs on a background thread behind a modal progress window: the song can't play or change while
        Tracktion renders it with its own devices (export.md). */
    void startExport (wwd::ExportRange range, bool stems, int bitDepth, double sampleRate)
    {
        auto& edit = session->song.getEdit();
        if (range.kind == wwd::ExportRange::loop && edit.getTransport().getLoopRange().getLength() <= wwd::te::TimeDuration())
            return statusBar.showNotice ("Set a loop first (Shift-drag on the ruler), or export the whole song.");
        if (! range.timeIn (edit).has_value())
            return statusBar.showNotice ("That section is gone: pick another range.");

        // An untitled song's own folder goes with it: what it exports goes among your songs.
        const auto folder = session->song.isUntitled() ? wwd::Song::defaultFolder().getChildFile ("exports") : session->song.getFile().getSiblingFile ("exports");
        auto renders = wwd::exportRenders (edit, folder, session->song.getName(), range, stems, bitDepth, sampleRate);
        if (renders.empty())
            return statusBar.showNotice ("Nothing to export: no track plays into Main.");

        const auto first = renders.front().destFile;
        render ("Exporting", first.getParentDirectory().getFullPathName(), std::move (renders), [this, first] (const juce::String& error)
        {
            if (error.isNotEmpty())
                return statusBar.showNotice (error);
            statusBar.showNotice ("Exported to " + first.getParentDirectory().getFullPathName());
            first.revealToUser();
        });
    }

    /** Freeze, or bounce to new tracks (bounce.md): the same render, then the files take their places. */
    void bounceTracks (const juce::Array<wwd::te::Track*>& tracks, std::optional<wwd::te::TimeRange> part, bool freezing)
    {
        auto* device = audioEngine.getDeviceManager().getCurrentAudioDevice();
        if (device == nullptr)
            return statusBar.showNotice ("Bouncing uses the interface's sample rate: connect it first.");
        session->transport.stop();   // first: a take in progress becomes a clip, and nothing plays without its fader
        auto& edit = session->song.getEdit();
        auto wanted = tracks;
        if (freezing)
            wanted.removeIf ([] (auto* track) { return wwd::isFrozen (*track); });
        trackRender = std::make_unique<wwd::TrackRender> (edit, wanted, part, device->getCurrentSampleRate(), ! freezing);
        const auto renders = trackRender->renders;
        if (renders.empty())
        {
            trackRender.reset();
            return statusBar.showNotice ("Nothing to bounce: no clips there.");
        }
        juce::StringArray names;
        for (auto* track : trackRender->tracks)
            names.add (track->getName());
        render (freezing ? "Freezing" : "Bouncing", names.joinIntoString (", "), renders, [this, renders, part, freezing] (const juce::String& error)
        {
            const auto done = trackRender->tracks;
            trackRender.reset();   // faders and sends back
            if (error.isNotEmpty())
                return statusBar.showNotice (error);
            session->song.getEdit().getUndoManager().beginNewTransaction();
            for (int i = 0; i < done.size(); ++i)
            {
                const auto& file = renders[(size_t) i];
                if (freezing)
                    wwd::freeze (*done[i], file.destFile, file.time.getStart());
                else if (auto* track = wwd::placeBounce (*done[i], file.destFile, file.time.getStart(), part))
                    session->selection.selectTrack (track);
            }
        });
    }

    /** Runs renders behind the modal progress window, then `onDone` with "" or the problem. */
    void render (const juce::String& title, const juce::String& what, std::vector<wwd::te::Renderer::Parameters> renders,
                 std::function<void (const juce::String& error)> onDone)
    {
        session->transport.stop();
        exportProgress = 0.0;
        exportWindow = std::make_unique<juce::AlertWindow> (title, what,
                                                           juce::MessageBoxIconType::NoIcon, this);
        exportWindow->addProgressBarComponent (exportProgress);
        exportWindow->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        exportWindow->enterModalState (true, juce::ModalCallbackFunction::create ([this, onDone] (int)
        {
            if (exporter.isRunning())   // Cancel (not the window closing because the export finished)
            {
                exporter.cancel();
                finishRender ("Cancelled.", onDone);
            }
        }), false);

        exporter.start (std::move (renders), [this, onDone] (const juce::String& error) { finishRender (error, onDone); });
    }

    void finishRender (const juce::String& error, const std::function<void (const juce::String&)>& onDone)
    {
        exportWindow = nullptr;
        if (session != nullptr)
            session->song.getEdit().getTransport().ensureContextAllocated();   // the render had playback's devices
        onDone (error);
        if (session != nullptr)
            wwd::updateAudibility (session->song.getEdit());   // a mute or solo pressed on a controller meanwhile
    }

    /** A new song, named after the old one has gone (a never-saved Untitled frees its name when it closes). */
    void openNew()
    {
        closeSession();
        open (wwd::Song::nextUntitled (wwd::Song::untitledFolder (audioEngine.getEngine())));
    }

    /** Saves, asking for a name the first time, then runs `then`; never if it wasn't saved. */
    void save (std::function<void()> then = {})
    {
        if (session->song.isUntitled())
        {
            if (session->transport.isRecording())
                return statusBar.showNotice ("This song needs a name to be saved: stop recording first.");
            return chooseSaveAs (std::move (then));
        }

        const auto before = session->song.getFile();
        if (! session->song.save())
            return statusBar.showNotice ("Couldn't save " + session->song.getFile().getFullPathName());
        timerCallback();
        if (const auto now = session->song.getFile(); now != before)
        {
            audioEngine.getStorage().addRecentSong (now);
            browser.refresh();
            const auto options = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::InfoIcon)
                                     .withTitle ("Saved as a copy")
                                     .withMessage ("\"" + before.getFileNameWithoutExtension() + "\" was saved somewhere else since you opened it, or is open there. That one is untouched.\n\nYours is beside it: \""
                                                   + now.getFileNameWithoutExtension() + "\".")
                                     .withButton ("OK").withAssociatedComponent (this);
            return juce::AlertWindow::showAsync (options, [then] (int) { if (then != nullptr) then(); });
        }
        if (then != nullptr)
            then();
    }

    /** The first selected MIDI or beat clip (what Export MIDI file writes). */
    wwd::te::MidiClip* selectedMidiClip() const
    {
        if (session != nullptr)
            for (auto* c : session->selection.getClips())
                if (auto* midi = dynamic_cast<wwd::te::MidiClip*> (c))
                    return midi;
        return nullptr;
    }

    void chooseMidiExport (wwd::te::MidiClip& clip)
    {
        const auto start = wwd::Song::defaultFolder().getChildFile (juce::File::createLegalFileName (clip.getName()) + ".mid");
        chooser = std::make_unique<juce::FileChooser> ("Export MIDI file", start, "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this, id = clip.itemID] (const juce::FileChooser& fc)
                              {
                                  auto* c = dynamic_cast<wwd::te::MidiClip*> (wwd::te::findClipForID (session->song.getEdit(), id));
                                  if (fc.getResult() == juce::File() || c == nullptr)
                                      return;
                                  const auto problem = wwd::exportMidiFile (*c, fc.getResult().withFileExtension ("mid"));
                                  statusBar.showNotice (problem.isNotEmpty() ? problem : "Exported " + fc.getResult().withFileExtension ("mid").getFileName());
                              });
    }

    void chooseAudioToImport()
    {
        chooser = std::make_unique<juce::FileChooser> ("Import audio file", juce::File(), wwd::sampleFilePattern);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::canSelectMultipleItems,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (! fc.getResults().isEmpty())
                                      session->arrangement.importSounds (fc.getResults());
                              });
    }

    void chooseMidiToImport()
    {
        chooser = std::make_unique<juce::FileChooser> ("Import MIDI file", wwd::Song::defaultFolder(), "*.mid;*.midi");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (! fc.getResult().existsAsFile())
                                      return;
                                  auto& edit = session->song.getEdit();
                                  edit.getUndoManager().beginNewTransaction();
                                  const auto result = wwd::importMidiFile (edit, dynamic_cast<wwd::te::AudioTrack*> (session->selection.getTrack()),
                                                                           fc.getResult(), edit.getTransport().getPosition());
                                  if (! result.clips.isEmpty())
                                      session->selection.selectClips (juce::Array<wwd::te::Clip*> (result.clips.begin(), result.clips.size()));
                                  if (result.problem.isNotEmpty())
                                      statusBar.showNotice (result.problem);
                              });
    }

    /** The last songs that are still there, each opening as File > Open does. */
    juce::PopupMenu recentSongs()
    {
        juce::PopupMenu menu;
        for (const auto& path : audioEngine.getStorage().getRecentSongs())
            if (const juce::File file (path); file.existsAsFile() && (session == nullptr || file != session->song.getFile()))
                menu.addItem (file.getFileNameWithoutExtension(), [this, file] { confirmDiscard ([this, file] { open (file); }); });
        return menu;
    }

    /** Where the last song's folder is, for choosing the next: whoever keeps songs elsewhere is taken there. */
    juce::File songsFolder()
    {
        for (const auto& path : audioEngine.getStorage().getRecentSongs())
        {
            const juce::File song (path);
            const auto own = song.getParentDirectory();   // a song has a folder of its name; one opened loose doesn't
            if (const auto folder = own.getFileName() == song.getFileNameWithoutExtension() ? own.getParentDirectory() : own; folder.isDirectory())
                return folder;
        }
        return wwd::Song::defaultFolder();
    }

    void chooseSongToOpen()
    {
        chooser = std::make_unique<juce::FileChooser> ("Open song", songsFolder(),
                                                       juce::String ("*") + wwd::Song::extension);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult().existsAsFile())
                                      open (fc.getResult());
                              });
    }

    void chooseSaveAs (std::function<void()> then = {})
    {
        wwd::Song::defaultFolder().createDirectory();
        chooser = std::make_unique<juce::FileChooser> ("Save song as (name of the new song folder)", songsFolder(),
                                                       juce::String ("*") + wwd::Song::extension);
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, then, song = juce::WeakReference<wwd::Song> (&session->song)] (const juce::FileChooser& fc)
                              {
                                  const auto picked = fc.getResult();
                                  if (picked == juce::File() || song == nullptr)
                                      return;

                                  const auto name = wwd::portableName (picked.getFileNameWithoutExtension());
                                  const auto target = picked.getParentDirectory().getChildFile (name)
                                                          .getChildFile (name + wwd::Song::extension);
                                  if (target.isAChildOf (session->song.getFile().getParentDirectory()))
                                  {
                                      statusBar.showNotice ("Pick a place outside this song's own folder.");
                                      return;
                                  }

                                  if (target.exists())
                                  {
                                      statusBar.showNotice ("\"" + name + "\" already exists there. Pick another name.");
                                      return;
                                  }

                                  if (target.getParentDirectory().exists())
                                  {
                                      statusBar.showNotice ("There's already a folder called \"" + name + "\" there. Pick another name.");
                                      return;
                                  }
                                  if (session->transport.isRecording())   // started by a MIDI button while the name was asked
                                      session->transport.stop();
                                  if (! song->saveAs (target))
                                  {
                                      statusBar.showNotice ("Couldn't save to " + target.getFullPathName());
                                      return;
                                  }
                                  browser.refresh();
                                  audioEngine.getStorage().addRecentSong (target);
                                  timerCallback();
                                  if (then != nullptr)
                                      then();
                              });
    }

    /** Sample work: the Beat view, or a selected track with a Sampler on it. The browser shows itself for it. */
    bool isSampleWork()
    {
        if (dockHost.isShowing ("beat"))
            return true;
        auto* track = session->selection.getTrack();
        return track != nullptr && ! track->pluginList.getPluginsOfType<wwd::SamplerPlugin>().isEmpty();
    }

    /** Shows or hides the browser by the remembered choice for this kind of work. */
    void updateBrowser()
    {
        if (session == nullptr || updatingBrowser)
            return;
        const juce::ScopedValueSetter<bool> busy (updatingBrowser, true);   // its own show or close comes back here
        if (const auto shown = audioEngine.getStorage().getBrowserShown (isSampleWork()); shown != dockHost.isOpen ("sounds"))
        {
            if (shown)
                dockHost.showPanel ("sounds", wwd::DockSide::left);   // with no place in this workspace, it docks at the left
            else
                dockHost.closePanel ("sounds");
        }
    }

    /** The settings what's here keeps a copy of. */
    void followSettings()
    {
        auto& s = audioEngine.getStorage();
        midiMap.waits = s.get (wwd::settings::knobsWait);
        if (const auto on = s.get (wwd::settings::computerKeyboard); on != computerKeyboard.isEnabled())
            computerKeyboard.setEnabled (on);
        commandManager.commandStatusChanged();   // menus' ticks
    }

    void openSettings()
    {
        themeManager.rescan();   // themes added to the folder since
        dockHost.showPanel ("settings");
        settings.start();
    }

    // Scan progress in the status strip, then a summary when it ends.
    void changeListenerCallback (juce::ChangeBroadcaster* source) override
    {
        if (session != nullptr && source == &session->selection)
        {
            updateBrowser();
            return;
        }

        if (const auto status = pluginScanner.getStatus(); status.isNotEmpty())
        {
            statusBar.showNotice (status);
            wasScanning = true;
        }
        else if (std::exchange (wasScanning, false))
        {
            const auto failed = pluginScanner.getList().getBlacklistedFiles().size();
            statusBar.showNotice ("Plugins: " + juce::String (wwd::availablePlugins (pluginScanner.getEngine()).size()) + " found"
                                  + (failed > 0 ? ", " + juce::String (failed) + " failed (Settings > Plugins)" : juce::String()));
        }
    }

    void timerCallback() override
    {
        exportProgress = exporter.getProgress();
        updateBrowser();   // a Sampler added to or removed from the selected track
        if (! saidMissing && ! pluginScanner.isScanning())
        {
            saidMissing = true;
            sayMissingPlugins();
        }
        const auto pdc = wwd::compensatedLatency (session->song.getEdit());
        const juce::String dot (juce::CharPointer_UTF8 (" \xc2\xb7 "));
        const auto cpu = audioEngine.getEngine().getDeviceManager().getCpuUsage();   // how much of each buffer's time the song takes
        statusBar.setReadoutSuffix ((pdc > 0.0 ? dot + "PDC " + wwd::formatMs (pdc) : juce::String()) + dot + "CPU " + juce::String (juce::roundToInt (cpu * 100.0f)) + "%");

        if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
            window->setName (session->song.getName() + (session->song.hasUnsavedChanges() ? "*" : "") + " - " + appName);
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

class MainWindow final : public wwd::ThemedWindow
{
public:
    MainWindow (wwd::AudioEngine& audioEngine, wwd::ThemeManager& themeManager, wwd::PluginScanner& pluginScanner,
                const juce::File& song)
        : ThemedWindow (appName, allButtons)
    {
        auto* content = new MainComponent (audioEngine, themeManager, pluginScanner, song);
        setContentOwned (content, false);

        // On the window, not the content: keys travel up from whatever has focus, and land on the
        // window itself when nothing does, so shortcuts work either way.
        addKeyListener (&content->getComputerKeyboard());   // before the shortcuts: while on, its letters are notes
        addKeyListener (content->getKeyMappings());
        addKeyListener (&content->getEscapeKey());   // cancels a panel drag, puts a maximised panel back
        setResizable (true, false);
        const auto& t = wwd::ThemeLookAndFeel::theme (*this);
        centreWithSize (t.size.windowWidth, t.size.windowHeight);
        makeBackgroundField();   // every window paints its slice of the main window's background
        setVisible (true);
        fitToScreen();
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    juce::Point<int> minimumContentSize() const override
    {
        const auto& t = wwd::ThemeLookAndFeel::theme (*this);
        return { t.size.windowMinWidth, t.size.windowMinHeight };
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
};

class Application final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return appName; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }


    // The engine (which owns the settings) and the theme are created before the window and destroyed after it.
    // `--settings=<folder>` runs on a separate settings folder (and so a separate last song), for test runs that must
    // not touch the real ones.
    void initialise (const juce::String& commandLine) override
    {
        if (wwd::te::PluginManager::startChildProcessPluginScan (commandLine))
            return;   // this is the plugin-scan child process: no window, it quits when the scan ends

        const auto option = [&] (const char* name)
        {
            return commandLine.fromFirstOccurrenceOf (name, false, false).upToFirstOccurrenceOf (" --", false, false).trim().unquoted();
        };
        const auto checkingThemes = commandLine.contains ("--check-themes");
        const auto checking = checkingThemes || commandLine.contains ("--check-start");
        if (checking)
            startCheck();
        const auto settings = checking ? checkFolder.getFullPathName() : option ("--settings=");
        if (settings.isNotEmpty())
            wwd::Song::setDefaultFolder (juce::File (settings).getChildFile ("Songs"));
        const auto snapshot = option ("--snapshot=");
        const auto screens = juce::StringArray::fromTokens (option ("--screens="), ",", {});
        audioEngine = std::make_unique<wwd::AudioEngine> (settings.isNotEmpty() ? std::make_unique<wwd::AppPropertyStorage> (juce::File (settings))
                                                                                : std::make_unique<wwd::AppPropertyStorage>(),
                                                          std::make_unique<wwd::AppUIBehaviour>(), ! checking);
        themeManager = std::make_unique<wwd::ThemeManager> (audioEngine->getStorage());
        pluginScanner = std::make_unique<wwd::PluginScanner> (audioEngine->getEngine(),
                                                             audioEngine->getStorage().getAppPrefsFolder().getChildFile ("PluginScanCrashes.txt"));
        // A snapshot works on a song of its own, never one of yours.
        const auto snapshotSong = snapshot.isEmpty() ? juce::File()
                                                      : juce::File (snapshot).getChildFile ("song").getChildFile (juce::String ("song") + wwd::Song::extension);
        window = std::make_unique<MainWindow> (*audioEngine, *themeManager, *pluginScanner, snapshotSong);
        if (snapshot.isNotEmpty())
            return static_cast<MainComponent*> (window->getContentComponent())->snapshot (juce::File (snapshot), screens);
        // Where it was left, else maximised (the theme's window size is where un-maximising goes).
        if (! window->restoreWindowStateFromString (audioEngine->getStorage().getWindowState()))
            window->setFullScreen (true);
        keepsWindowState = true;

        if (checkingThemes)
            checkAudio = std::make_unique<CheckAudio> (audioEngine->getEngine());
        if (checking)
        {
            auto& content = *static_cast<MainComponent*> (window->getContentComponent());
            const auto shown = [this] { setApplicationReturnValue (0); };
            return checkingThemes ? content.checkThemes (std::max (2, option ("--check-themes=").getIntValue()), shown) : content.checkStart (shown);
        }
        pluginScanner->scan();   // new or changed plugins only
    }

    void systemRequestedQuit() override
    {
        if (window == nullptr)
            quit();
        else
            static_cast<MainComponent*> (window->getContentComponent())->confirmDiscard ([] { quit(); });
    }

    void shutdown() override
    {
        if (window != nullptr && keepsWindowState)
            audioEngine->getStorage().setWindowState (window->getWindowStateAsString());
        checkAudio.reset();
        window.reset();
        pluginScanner.reset();
        themeManager.reset();
        wwd::browserThread().removeAllJobs (true, 5000);   // one may be reading a song with the engine
        audioEngine.reset();
        wwd::RenderCaches::clear();   // cached images and fonts are statics, which JUCE's leak check sees first
        wwd::fonts::clear();
        if (checkFolder != juce::File())
        {
            checkFolder.deleteRecursively();
            const auto* shown = getCommandLineParameters().contains ("--check-themes") ? "every theme" : "every panel";
            std::cout << (getApplicationReturnValue() == 0 ? "The app opened, showed " : "The app closed before it had shown ")
                      << shown << (getApplicationReturnValue() == 0 ? " and closed." : ".") << std::endl;
        }
    }

private:
    /** Plays the song for a check with no audio device: asks for each block when a device would, and drops it. */
    struct CheckAudio final : juce::Thread
    {
        explicit CheckAudio (wwd::te::Engine& engine)
            : juce::Thread ("Check audio"), device (engine.getDeviceManager().getHostedAudioDeviceInterface())
        {
            device.initialise ({ .sampleRate = rate, .blockSize = block });
            device.prepareToPlay (rate, block);
            startThread (juce::Thread::Priority::high);
        }
        ~CheckAudio() override { stopThread (5000); }
        void run() override
        {
            juce::AudioBuffer<float> buffer (2, block);
            juce::MidiBuffer midi;
            for (auto due = juce::Time::getMillisecondCounterHiRes(); ! threadShouldExit(); due += 1000.0 * block / rate)
            {
                buffer.clear();
                midi.clear();
                device.processBlock (buffer, midi);
                wait (std::max (1, juce::roundToInt (due - juce::Time::getMillisecondCounterHiRes())));
            }
        }
        static constexpr double rate = 48000.0;
        static constexpr int block = 512;
        wwd::te::HostedAudioDeviceInterface& device;
    };

    /** `--check-start` (and `--check-themes`) is a run of its own: settings and songs in a new temporary folder, no audio or MIDI device, no
        plugin scan. It fails (exit code 1) until everything has been shown, and says where if it crashes. */
    void startCheck()
    {
        checkFolder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("WorldsWorstDAW-start-" + juce::Uuid().toString());
        setApplicationReturnValue (1);
        juce::SystemStats::setApplicationCrashHandler ([] (void*)
        {
            std::cout << "The app crashed in:\n" << juce::SystemStats::getStackBacktrace() << std::endl;
            std::_Exit (3);
        });
    }

    juce::File checkFolder;   // only while checking
    std::unique_ptr<CheckAudio> checkAudio;
    std::unique_ptr<wwd::AudioEngine> audioEngine;
    std::unique_ptr<wwd::ThemeManager> themeManager;
    std::unique_ptr<wwd::PluginScanner> pluginScanner;
    std::unique_ptr<MainWindow> window;
    bool keepsWindowState = false;   // not for a --snapshot run, which sizes the window itself
};
} // namespace

START_JUCE_APPLICATION (Application)
