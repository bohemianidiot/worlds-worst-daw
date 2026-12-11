#include "DemoSong.h"
#include "engine/AudioEngine.h"
#include "engine/Devices.h"
#include "engine/Editing.h"
#include "engine/Export.h"
#include "engine/Browser.h"
#include "engine/Preview.h"
#include "engine/MidiLearn.h"
#include "engine/PluginScanner.h"
#include "engine/Song.h"
#include "engine/Transport.h"
#include "ui/ArrangementView.h"
#include "engine/Clips.h"
#include "ui/BeatView.h"
#include "ui/BrowserPanel.h"
#include "ui/DevicePanel.h"
#include "ui/NotesView.h"
#include "engine/MidiFiles.h"
#include "ui/MixerView.h"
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

namespace
{
const juce::String appName { "The World's Worst DAW" };

enum CommandIDs
{
    showSettings = 1,
    togglePlay,
    goToStart,
    toggleRecord,
    toggleLoop,
    newSong,
    openSong,
    saveSong,
    saveSongAs,
    undo,
    redo,
    deleteSelection,
    showRouting,
    toggleBrowser,
    findSound,
    selectAll,
    splitClips,
    duplicateClips,
    copyClips,
    cutClips,
    pasteClips,
    popOutPanel,
    closePanel,
    maximisePanel,
    bringPanelsOnScreen,
    exportAudio,
    showFrameTime,
    newWorkspace,
    resetWorkspace,
    saveWorkspacePreset,
    closeWorkspace,
    quantizeNotes,
    loopClips,
    editClip,
    importMidi,
    exportMidi,
    showPanelFirst = 1000,   // + the panel's index in `panels`
    workspaceFirst = 2000    // + the tab's index, 0-8 (Ctrl+1-9)
};

/** The docking panels (docs/systems/docking.md), in the View menu's order: id and title (DRAFT titles). Sounds is the
    browser, shown and hidden by its own command (Ctrl+B). */
struct PanelName { const char* id; const char* title; };
constexpr PanelName panels[] { { "arrangement", "Arrangement" }, { "mixer", "Mixer" }, { "beat", "Beat" }, { "notes", "Notes" }, { "devices", "Devices" },
                               { "transport", "Transport" }, { "sounds", "Sounds" } };
constexpr const char* songPanels[] { "transport", "arrangement", "mixer", "beat", "notes", "devices", "routing" };

/** Everything that belongs to the open song. Replaced as a whole when another song opens. */
struct Session
{
    Session (wwd::te::Engine& engine, wwd::AppPropertyStorage& storage, const juce::File& file)
        : song (engine, file), transport (song.getEdit(), storage), transportBar (song.getEdit(), transport, watcher),
          arrangement (song.getEdit(), selection, watcher), mixer (song.getEdit(), storage, selection, watcher),
          beat (song, selection, watcher)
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
    wwd::MixerView mixer;
    wwd::BeatView beat;
    wwd::NotesView notes { song.getEdit(), selection, watcher };
    wwd::DevicePanel devicePanel { selection, watcher };
    // Each in its zone's panel (DRAFT titles; the transport has none).
    wwd::Panel transportPanel { wwd::Zone::transport, {}, transportBar };
    wwd::Panel arrangementPanel { wwd::Zone::arrangement, "Arrangement", arrangement };
    wwd::Panel mixerPanel { wwd::Zone::mixer, "Mixer", mixer };
    wwd::Panel beatPanel { wwd::Zone::beat, "Beat", beat };
    wwd::Panel notesPanel { wwd::Zone::arrangement, "Notes", notes };   // the piano roll draws in the arrangement's zone
    wwd::Panel devicesPanel { wwd::Zone::devices, "Devices", devicePanel };
    wwd::RoutingMatrix routing { song.getEdit(), watcher };
    wwd::Panel routingPanel { wwd::Zone::mixer, "Routing", routing };   // opens floating (View > Routing)
};

// The menu bar on top, the status strip at the bottom, and the docking area between them, which lays out the panels
// as the current workspace says (docs/systems/docking.md). Shortcuts go through JUCE's command manager, so menus show
// them and a later shortcut editor can remap them.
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
          places (e.getStorage()), preview (&e.getEngine().getDeviceManager()), browser (places, preview, e.getStorage()),
          workspaces (e.getStorage().getAppPrefsFolder().getChildFile ("layouts"))
    {
        audioEngine.getDeviceManager().addAudioCallback (&preview);
        addAndMakeVisible (dockHost);
        dockHost.setPanel ("sounds", &browserPanel);
        dockHost.setPanel ("settings", &settingsPanel);
        // Settings and Routing open floating, centred, at their own size, and Esc closes them (docking.md).
        dockHost.floatSize = [this] (const juce::String& id)
        {
            const auto& t = wwd::ThemeLookAndFeel::theme (settings);
            if (id == "settings")
                return juce::Point<int> (settingsPanel.widthFor (t.size.settingsWidth), settingsPanel.heightFor (t.size.settingsHeight));
            if (id == "routing" && session != nullptr)
            {
                const auto size = session->routing.sizeNeeded();
                return juce::Point<int> (session->routingPanel.widthFor (size.x), session->routingPanel.heightFor (size.y));
            }
            return juce::Point<int>();
        };
        dockHost.closeOnEscape = { "settings", "routing" };
        dockHost.floatOnly = { "settings" };
        workspaceBar.onChanged = [this] { showWorkspace(); };
        dockHost.setLayout (workspaces.layout());
        dockHost.onLayoutChanged = [this]
        {
            workspaces.setLayout (dockHost.getLayout());
            saveWorkspaces.startTimer (1000);   // DRAFT: a second after the last change
            commandManager.commandStatusChanged();   // the View menu's ticks
            updateBrowser();   // the Beat tab chosen, say: sample work
        };
        dockHost.onClosedByUser = [this] (const juce::String& id)
        {
            if (id == "sounds" && session != nullptr)   // closed by hand: stays closed for this kind of work
                audioEngine.getStorage().setBrowserShown (isSampleWork(), false);
        };
        browser.onNotice = [this] (const juce::String& message) { statusBar.showNotice (message); };
        browser.onLoad = [this] (const juce::File& file)
        {
            if (session == nullptr)
                return;
            if (dockHost.isShowing ("beat"))
                session->beat.loadSound (file);
            else if (dockHost.isShowing ("arrangement"))
                session->arrangement.loadSound (file);
        };

        pluginScanner.addChangeListener (this);
        commandManager.registerAllCommandsForTarget (this);
        commandManager.setFirstCommandTarget (this);
        setApplicationCommandManagerToWatch (&commandManager);
        dockHost.shortcuts = getKeyMappings();

        addAndMakeVisible (menuPanel);
        addAndMakeVisible (statusPanel);
        statusBar.onClick = [this] { openSettings(); };
        wwd::styleMenu::open = [this] (const wwd::StyleTarget& target)
        {
            openSettings();
            settings.showStyle (target);
        };
        wwd::styleMenu::installFallback();
        audioEngine.onNotice = themeManager.onNotice = [this] (const juce::String& message) { statusBar.showNotice (message); };

        if (const auto notice = themeManager.takeNotice(); notice.isNotEmpty())   // a theme problem at startup
            statusBar.showNotice (notice);

        // Every launch starts a new song, unless one wasn't closed properly: that one opens, recovered (export.md).
        if (song != juce::File())
            open (song);
        else if (const auto unfinished = wwd::Song::findUnfinished (wwd::Song::defaultFolder()); unfinished.existsAsFile())
            open (unfinished);
        else
            openNew();
        startTimer (500);   // window title: song name and unsaved marker
    }

    ~MainComponent() override
    {
        workspaces.save();
        closeSession();
        audioEngine.getDeviceManager().removeAudioCallback (&preview);
        pluginScanner.removeChangeListener (this);
        audioEngine.onNotice = nullptr;
        themeManager.onNotice = nullptr;
        wwd::styleMenu::open = nullptr;
    }

    juce::KeyListener* getKeyMappings() { return commandManager.getKeyMappings(); }
    juce::KeyListener& getEscapeKey() { return dockHost.escapeKey(); }

    /** `--snapshot=<folder>` (with `--settings=<folder>`): on a new song in the folder, builds the demo song, writes
        every workspace, each view (Notes on the demo's chords; and its frame times, frames.txt), then Settings floating over Arrange (General,
        Appearance, the Appearance sheet at full length, the Style tab for a mixer strip), Routing, the docking drags
        and a float over the arrangement while playing (frames.txt), as PNGs into the folder, then quits. The window fills
        a 1920x1080 screen at the display's scaling for all of these, then every workspace is shot again filling a
        2560x1440 one (`workspace-<name>-2560x1440`), so the shots show the layout people see full screen.
        tools/audit.ps1 runs it for every preset. */
    void snapshot (const juce::File& folder)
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
        for (int i = 0; i < (int) workspaces.getTabs().size(); ++i)
        {
            steps->push_back ([this, i] { workspaces.switchTo (i); showWorkspace(); });
            steps->push_back ([this, i, shoot] { shoot ("workspace-" + workspaces.getTabs()[(size_t) i].name.toLowerCase(), *getTopLevelComponent()); });
        }
        steps->push_back ([this, was = workspaces.getCurrent()] { workspaces.switchTo (was); showWorkspace(); });
        steps->push_back ([this]   // the Notes panel shows the demo song's chords
        {
            for (auto* track : wwd::te::getAudioTracks (session->song.getEdit()))
                for (auto* clip : track->getClips())
                    if (dynamic_cast<wwd::te::MidiClip*> (clip) != nullptr && ! wwd::isPatternClip (*clip) && session->selection.getEditedClip() == nullptr)
                        session->selection.editClip (clip);
        });
        for (const auto* view : { "Arrangement", "Mixer", "Beat", "Notes" })
        {
            steps->push_back ([this, view] { dockHost.showPanel (juce::String (view).toLowerCase()); });
            steps->push_back ([this, view, shoot]
            {
                shoot (juce::String (view).toLowerCase(), *getTopLevelComponent());
                frameTime.setShown (true);
                repaintEveryFrame.startTimerHz (60);
            });
            steps->push_back ([this, view, folder, playSilently]
            {
                repaintEveryFrame.stopTimer();
                folder.getChildFile ("frames.txt").appendText (juce::String (view) + ": " + frameTime.report() + "\n");
                // Then a second of playback as it repaints itself (playhead, meters, clock): what a frame costs in use.
                frameTime.setShown (true);   // starts a new count
                playSilently();
            });
            steps->push_back ([this, view, folder, restorePlayback]
            {
                session->transport.stop();
                (*restorePlayback)();
                folder.getChildFile ("frames.txt").appendText (juce::String (view) + " playing: " + frameTime.report() + "\n");
                frameTime.setShown (false);
            });
        }
        steps->push_back ([this]   // the Notes panel on a beat pattern: one lane per row
        {
            for (auto* track : wwd::te::getAudioTracks (session->song.getEdit()))
                for (auto* clip : track->getClips())
                    if (wwd::isPatternClip (*clip))
                    {
                        session->selection.selectTrack (track);
                        session->selection.editClip (clip);
                        dockHost.showPanel ("notes");
                        return;
                    }
        });
        steps->push_back ([this, shoot] { shoot ("notes-beat", *getTopLevelComponent()); });
        steps->push_back ([this] { dockHost.showPanel ("arrangement"); openSettings(); });
        steps->push_back ([this, shoot] { shoot ("settings", *getTopLevelComponent()); });   // floating over Arrange
        steps->push_back ([this] { settings.showAppearance(); });
        steps->push_back ([this, shoot] { shoot ("appearance", *getTopLevelComponent()); });
        steps->push_back ([this, shoot]
        {
            // The page's whole sheet, past what the window shows.
            std::function<juce::Component* (juce::Component&)> scrolled = [&scrolled] (juce::Component& c) -> juce::Component*
            {
                if (auto* v = dynamic_cast<juce::Viewport*> (&c); v != nullptr && v->isShowing() && v->getViewedComponent() != nullptr)
                    return v->getViewedComponent();
                for (auto* child : c.getChildren())
                    if (auto* found = scrolled (*child))
                        return found;
                return nullptr;
            };
            if (auto* sheet = scrolled (settings))
                shoot ("appearance-full", *sheet);
        });
        steps->push_back ([this]
        {
            // The Style tab, as a right-click on the first mixer strip would open it.
            dockHost.showPanel ("mixer");
            auto* top = getTopLevelComponent();
            if (auto* c = top->getComponentAt (top->getWidth() / 12, top->getHeight() / 2))
                wwd::styleMenu::open (wwd::styleMenu::tiersAt (*c, c->getLocalPoint (top, juce::Point<int> (top->getWidth() / 12, top->getHeight() / 2))));
        });
        steps->push_back ([this, shoot]
        {
            shoot ("style", *getTopLevelComponent());
            dockHost.closePanel ("settings");
            dockHost.showPanel ("routing");
        });
        steps->push_back ([this, shoot]
        {
            shoot ("routing", *getTopLevelComponent());
            dockHost.closePanel ("routing");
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
        steps->push_back ([this, grab, mouse, bottomOfBox]
        {
            dockHost.showPanel ("arrangement");
            auto& panel = session->arrangementPanel;
            *grab = { &panel, panel.localPointToGlobal (panel.tabArea (1).getCentre()) };   // the Mixer's tab
            mouse (grab->second, 0);
            mouse ((grab->second + bottomOfBox()) / 2, 1);
            mouse (bottomOfBox(), 1);
        });
        steps->push_back ([this, shoot, mouse, bottomOfBox]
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
        steps->push_back ([this, shoot, grab, mouse, underTransport]
        {
            shoot ("dock-dropped", *getTopLevelComponent());
            auto& panel = session->devicesPanel;
            *grab = { &panel, panel.localPointToGlobal (juce::Point<int> (panel.getWidth() / 3, dockHost.dropMargin() * 3 / 4)) };   // its header
            mouse (grab->second, 0);
            mouse ((grab->second + underTransport()) / 2, 1);
            mouse (underTransport(), 1);
        });
        steps->push_back ([this, shoot, mouse, underTransport]
        {
            shoot ("dock-gap", *getTopLevelComponent());
            mouse (underTransport(), 2);
        });
        steps->push_back ([this, grab, mouse]
        {
            auto& panel = session->mixerPanel;
            *grab = { &panel, panel.localPointToGlobal (juce::Point<int> (panel.getWidth() / 3, dockHost.dropMargin() * 3 / 4)) };   // its header
            const auto target = session->arrangementPanel.getScreenBounds().getRelativePoint (0.08f, 0.5f);
            mouse (grab->second, 0);
            mouse (target, 1);
            mouse (target, 2);
        });
        steps->push_back ([this, shoot, playSilently]
        {
            shoot ("floating", *getTopLevelComponent());
            // A second of playback with the Mixer floating over the arrangement: what its glass costs (docking.md).
            frameTime.setShown (true);
            playSilently();
        });
        steps->push_back ([this, folder, restorePlayback]
        {
            session->transport.stop();
            (*restorePlayback)();
            folder.getChildFile ("frames.txt").appendText ("Float over the arrangement playing: " + frameTime.report()
                                                           + (dockHost.glassFellBack() ? " (its glass fell back to the background: a view of the panels under it costs "
                                                                                                + juce::String (dockHost.glassCostMs(), 1) + " ms, over its 2 ms)" : "") + "\n");
            frameTime.setShown (false);
            dockHost.toggleMaximised ("arrangement");
        });
        steps->push_back ([this, shoot]
        {
            shoot ("maximised", *getTopLevelComponent());
            dockHost.toggleMaximised ("arrangement");
        });
        steps->push_back ([fillScreen] { fillScreen (2560, 1440); });
        for (int i = 0; i < (int) workspaces.getTabs().size(); ++i)
        {
            steps->push_back ([this, i] { workspaces.switchTo (i); showWorkspace(); });
            steps->push_back ([this, i, shoot] { shoot ("workspace-" + workspaces.getTabs()[(size_t) i].name.toLowerCase() + "-2560x1440", *getTopLevelComponent()); });
        }
        steps->push_back ([] { juce::JUCEApplication::getInstance()->quit(); });
        runSteps (steps, 0, 1500);
    }

    static void runSteps (std::shared_ptr<std::vector<std::function<void()>>> steps, size_t i, int delayMs)
    {
        juce::Timer::callAfterDelay (delayMs, [steps, i]
        {
            (*steps)[i]();
            if (i + 1 < steps->size())
                runSteps (steps, i + 1, 1000);
        });
    }

    /** Runs `then` once the song's unsaved changes are saved or discarded; never if the user cancels. */
    void confirmDiscard (std::function<void()> then)
    {
        // A take in progress isn't in the song until recording stops, so stop first (keeping it) and count it.
        const bool wasRecording = session->transport.isRecording();
        if (wasRecording)
            session->transport.stop();

        if (! wasRecording && ! session->song.hasUnsavedChanges())
        {
            then();
            return;
        }

        const auto options = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                 .withTitle ("Unsaved changes")
                                 .withMessage ("Save changes to \"" + session->song.getName() + "\"?")
                                 .withButton ("Save").withButton ("Don't save").withButton ("Cancel")
                                 .withAssociatedComponent (this);

        juce::AlertWindow::showAsync (options, [this, then] (int result)
        {
            if (result == 1 && ! save())
                return;
            if (result != 0)
                then();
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
    juce::StringArray getMenuBarNames() override { return { "File", "Edit", "View", "Options" }; }

    juce::PopupMenu getMenuForIndex (int index, const juce::String&) override
    {
        juce::PopupMenu menu;
        const auto add = [&] (std::initializer_list<int> ids) { for (auto id : ids) menu.addCommandItem (&commandManager, id); };

        if (index == 0)
            add ({ newSong, openSong, saveSong, saveSongAs, exportAudio, importMidi, exportMidi });
        else if (index == 1)
            add ({ undo, redo, deleteSelection, selectAll, splitClips, duplicateClips, cutClips, copyClips, pasteClips, quantizeNotes, loopClips, editClip });
        else if (index == 2)
        {
            for (int i = 0; i < (int) std::size (panels); ++i)
                menu.addCommandItem (&commandManager, juce::String (panels[i].id) == "sounds" ? (int) toggleBrowser : showPanelFirst + i);
            menu.addSeparator();
            add ({ maximisePanel, popOutPanel, closePanel, bringPanelsOnScreen, showRouting, findSound, showFrameTime });
            menu.addSeparator();
            juce::PopupMenu tabs;
            for (int i = 0; i < std::min (9, (int) workspaces.getTabs().size()); ++i)
                tabs.addCommandItem (&commandManager, workspaceFirst + i);
            tabs.addSeparator();
            for (auto id : { newWorkspace, resetWorkspace, saveWorkspacePreset, closeWorkspace })
                tabs.addCommandItem (&commandManager, id);
            menu.addSubMenu ("Workspaces", tabs);
        }
        else
            add ({ showSettings });

        return menu;
    }

    void menuItemSelected (int, int) override {}

    // ApplicationCommandTarget
    juce::ApplicationCommandTarget* getNextCommandTarget() override { return nullptr; }

    void getAllCommands (juce::Array<juce::CommandID>& commands) override
    {
        commands.addArray ({ showSettings, togglePlay, goToStart, toggleRecord, toggleLoop, newSong, openSong, saveSong, saveSongAs, exportAudio,
                             undo, redo, deleteSelection, showRouting, toggleBrowser, findSound,
                             selectAll, splitClips, duplicateClips, copyClips, cutClips, pasteClips, maximisePanel, popOutPanel, closePanel, bringPanelsOnScreen, showFrameTime,
                             newWorkspace, resetWorkspace, saveWorkspacePreset, closeWorkspace, quantizeNotes, loopClips, editClip, importMidi, exportMidi });
        for (int i = 0; i < 9; ++i)
            commands.add (workspaceFirst + i);
        for (int i = 0; i < (int) std::size (panels); ++i)
            if (juce::String (panels[i].id) != "sounds")
                commands.add (showPanelFirst + i);
    }

    void getCommandInfo (juce::CommandID id, juce::ApplicationCommandInfo& info) override
    {
        // All shortcuts are DRAFT.
        const auto ctrl = juce::ModifierKeys::commandModifier;   // Ctrl on Windows, Cmd on macOS
        const auto set = [&] (const char* name, const char* description, const char* category, int key, int mods)
        {
            info.setInfo (name, description, category, 0);
            info.addDefaultKeypress (key, mods);
        };

        if (id >= workspaceFirst && id < workspaceFirst + 9)
        {
            const auto i = id - workspaceFirst;
            const auto& tabs = workspaces.getTabs();
            info.setInfo (i < (int) tabs.size() ? tabs[(size_t) i].name : "Workspace " + juce::String (i + 1),
                          "Switches to workspace tab " + juce::String (i + 1), "Workspaces", 0);
            info.addDefaultKeypress ('1' + i, ctrl);
            info.setActive (i < (int) tabs.size());
            info.setTicked (i == workspaces.getCurrent());
            return;
        }
        if (id >= showPanelFirst && id < showPanelFirst + (int) std::size (panels))
        {
            const auto& p = panels[id - showPanelFirst];
            info.setInfo (p.title, juce::String ("Shows or hides panel: ") + p.title, "View", 0);
            info.setTicked (dockHost.isOpen (p.id));
            return;
        }

        switch (id)
        {
            case showSettings:    set ("Settings...", "Opens Settings, floating over the app", "Options", ',', ctrl); break;
            case togglePlay:      set ("Play / Stop", "Starts or stops the transport", "Transport", juce::KeyPress::spaceKey, 0); break;
            case goToStart:       set ("Go to start", "Moves the playhead to the start of the song", "Transport", juce::KeyPress::homeKey, 0); break;
            case toggleRecord:    set ("Record", "Records onto armed tracks", "Transport", 'r', 0); break;
            case toggleLoop:      set ("Loop", "Turns the loop on or off", "Transport", 'l', 0); break;
            case newSong:         set ("New", "Starts a new song", "File", 'n', ctrl); break;
            case openSong:        set ("Open...", "Opens a song", "File", 'o', ctrl); break;
            case saveSong:        set ("Save", "Saves the song", "File", 's', ctrl); break;
            case saveSongAs:      set ("Save As...", "Saves a copy in a new song folder", "File", 's', ctrl | juce::ModifierKeys::shiftModifier); break;
            case exportAudio:
                set ("Export...", "Writes the song or the loop to WAV: a mix or stems", "File", 'e', ctrl | juce::ModifierKeys::shiftModifier);   // DRAFT
                info.setActive (session != nullptr);
                break;
            case importMidi:      set ("Import MIDI file...", "Adds a MIDI file's parts as clips at the playhead", "File", 0, 0); break;
            case exportMidi:
                set ("Export MIDI file...", "Writes the selected MIDI clip to a MIDI file", "File", 0, 0);
                info.setActive (selectedMidiClip() != nullptr);
                break;
            case undo:            set ("Undo", "Undoes the last edit", "Edit", 'z', ctrl); break;
            case redo:
                set ("Redo", "Redoes the last undone edit", "Edit", 'z', ctrl | juce::ModifierKeys::shiftModifier);
                info.addDefaultKeypress ('y', ctrl);
                break;
            case deleteSelection:
                set ("Delete", "Deletes the selected clip", "Edit", juce::KeyPress::deleteKey, 0);
                info.addDefaultKeypress (juce::KeyPress::backspaceKey, 0);
                break;
            case popOutPanel:
                set ("Pop out to window", "Moves the focused panel into a window of its own", "View", 'w', ctrl | juce::ModifierKeys::shiftModifier);   // DRAFT
                info.setActive (dockHost.getFocused().isNotEmpty());
                break;
            case maximisePanel:
                set ("Maximise panel", "The focused panel fills the window; again to put it back", "View",
                     juce::KeyPress::tabKey, 0);
                info.setTicked (dockHost.getMaximised().isNotEmpty());
                break;
            case newWorkspace:
                info.setInfo ("New workspace from preset...", "Opens a preset as a new workspace tab", "Workspaces", 0);
                break;
            case resetWorkspace:
                info.setInfo ("Reset workspace to its preset", "Puts the current workspace back as its preset has it", "Workspaces", 0);
                info.setActive (workspaces.preset (workspaces.getTabs()[(size_t) workspaces.getCurrent()].preset).has_value());
                break;
            case saveWorkspacePreset:
                info.setInfo ("Save workspace as preset...", "Saves the current workspace's layout as a preset", "Workspaces", 0);
                break;
            case closeWorkspace:
                info.setInfo ("Close workspace", "Closes the current workspace tab", "Workspaces", 0);
                info.setActive (workspaces.getTabs().size() > 1);
                break;
            case bringPanelsOnScreen:
                info.setInfo ("Bring all panels on screen", "Moves every floating panel and panel window back where it can be seen", "View", 0);
                break;
            case closePanel:
                info.setInfo ("Close panel", "Closes the focused panel (the View menu opens it again)", "View", 0);
                info.setActive (dockHost.getFocused().isNotEmpty());
                break;
            case showRouting:
                info.setInfo ("Routing...", "Opens the routing matrix", "View", 0);
                info.setTicked (dockHost.isOpen ("routing"));
                break;
            case toggleBrowser:
                set ("Sounds", "Shows or hides the sample browser", "View", 'b', ctrl);
                info.setTicked (dockHost.isOpen ("sounds"));
                break;
            case findSound:       set ("Find a sound", "Searches your sample folders", "View", 'f', ctrl); break;
            case showFrameTime:
                info.setInfo ("Show frame time", "Shows how long the window takes to paint", "View", 0);
                info.setTicked (frameTime.isShown());
                break;
            case selectAll:       set ("Select all clips", "Selects every clip in the song", "Edit", 'a', ctrl); break;
            case splitClips:      set ("Split", "Splits the selected clips (or the selected track's) at the playhead", "Edit", 'e', ctrl); break;
            case duplicateClips:  set ("Duplicate", "Copies the selected clips to right after them", "Edit", 'd', ctrl); break;
            case loopClips:       set ("Loop clips", "Turns Loop on or off for the selected clips: on, a clip repeats to its end", "Edit", 'l', ctrl); break;   // DRAFT
            case editClip:
                set ("Edit clip", "Opens the selected clip in the Notes panel (a beat clip in the Beat view)", "Edit", juce::KeyPress::returnKey, 0);   // DRAFT
                info.setActive (session != nullptr && ! session->selection.getClips().isEmpty());
                break;
            case quantizeNotes:   set ("Quantize", "Moves note starts to the grid: the selected notes, or the selected MIDI clips' notes", "Edit", 'q', 0); break;
            case copyClips:       set ("Copy", "Copies the selected clips", "Edit", 'c', ctrl); break;
            case cutClips:        set ("Cut", "Copies the selected clips and removes them", "Edit", 'x', ctrl); break;
            case pasteClips:
                set ("Paste", "Pastes copied clips (or notes, in the Notes panel) at the playhead", "Edit", 'v', ctrl);
                info.setActive (! clipboard.isEmpty() || notesFocused());
                break;
            default: break;
        }
    }

    bool perform (const InvocationInfo& info) override
    {
        auto& edit = session->song.getEdit();
        if (info.commandID >= showPanelFirst && info.commandID < showPanelFirst + (int) std::size (panels))
        {
            // Ticked and showing: closes it. Ticked but a hidden tab: brings it forward.
            if (const auto* id = panels[info.commandID - showPanelFirst].id; dockHost.isShowing (id))
                dockHost.closePanel (id);
            else
                dockHost.showPanel (id);
            return true;
        }
        if (info.commandID >= workspaceFirst && info.commandID < workspaceFirst + 9)
        {
            workspaces.switchTo (info.commandID - workspaceFirst);
            showWorkspace();
            return true;
        }

        // The Edit commands act on notes while the Notes panel has focus (docking.md "Focus").
        if (notesFocused())
        {
            switch (info.commandID)
            {
                case deleteSelection: session->notes.deleteSelection(); return true;
                case selectAll:       session->notes.selectAll(); return true;
                case duplicateClips:  session->notes.duplicate(); return true;
                case copyClips:       session->notes.copy(); return true;
                case cutClips:        session->notes.cut(); return true;
                case pasteClips:      session->notes.paste(); return true;
                case quantizeNotes:   session->notes.quantize(); return true;
                default:              break;
            }
        }

        switch (info.commandID)
        {
            case showSettings:    openSettings(); return true;
            case togglePlay:      session->transport.togglePlay(); return true;
            case toggleRecord:    session->transport.toggleRecord(); return true;
            case goToStart:       session->transport.toStart(); return true;
            case toggleLoop:      wwd::toggleLoop (edit); return true;
            case newSong:         confirmDiscard ([this] { openNew(); }); return true;
            case openSong:        confirmDiscard ([this] { chooseSongToOpen(); }); return true;
            case saveSong:        save(); return true;
            case exportAudio:     showExport(); return true;
            case importMidi:      chooseMidiToImport(); return true;
            case exportMidi:
                if (auto* clip = selectedMidiClip())
                    chooseMidiExport (*clip);
                return true;
            case saveSongAs:
                if (session->transport.isRecording())
                    session->transport.stop();
                chooseSaveAs();
                return true;
            case undo:            wwd::undo (edit); return true;
            case redo:            wwd::redo (edit); return true;
            case deleteSelection: session->arrangement.deleteSelection(); return true;
            case selectAll:
            {
                juce::Array<wwd::te::Clip*> clips;
                for (auto* track : wwd::te::getAudioTracks (edit))
                    clips.addArray (track->getClips());
                session->selection.selectClips (clips);
                return true;
            }
            case splitClips:
            {
                auto clips = session->selection.getClips();
                if (auto* track = dynamic_cast<wwd::te::ClipTrack*> (session->selection.getTrack()); clips.isEmpty() && track != nullptr)
                    clips.addArray (track->getClips());
                edit.getUndoManager().beginNewTransaction();
                clips.addArray (wwd::splitClips (clips, edit.getTransport().getPosition()));
                session->selection.selectClips (clips);
                return true;
            }
            case quantizeNotes:   wwd::quantizeClips (edit, session->selection.getClips()); return true;
            case loopClips:
            {
                // All on, unless every one already loops (Live's Ctrl+L on several clips).
                const auto clips = session->selection.getClips();
                const auto on = ! std::all_of (clips.begin(), clips.end(), [] (auto* c) { return ! c->canLoop() || wwd::loops (*c); });
                edit.getUndoManager().beginNewTransaction();
                for (auto* clip : clips)
                    wwd::setLooping (*clip, on);
                return true;
            }
            case editClip:
                if (auto* clip = session->selection.getClips().getFirst(); clip != nullptr && dynamic_cast<wwd::te::MidiClip*> (clip) != nullptr)
                    session->arrangement.onOpenClip (*clip);
                return true;
            case duplicateClips:
                edit.getUndoManager().beginNewTransaction();
                session->selection.selectClips (wwd::duplicateClips (session->selection.getClips()));
                return true;
            case copyClips:
                clipboard.copy (session->selection.getClips());
                commandManager.commandStatusChanged();
                return true;
            case cutClips:
                clipboard.copy (session->selection.getClips());
                commandManager.commandStatusChanged();
                session->arrangement.deleteSelection();
                return true;
            case pasteClips:
            {
                auto* track = session->selection.getTrack();
                if (track == nullptr)
                    track = wwd::te::getAudioTracks (edit).getFirst();
                if (track != nullptr)
                {
                    edit.getUndoManager().beginNewTransaction();
                    session->selection.selectClips (clipboard.paste (edit, *track, session->arrangement.snapped (edit.getTransport().getPosition())));
                }
                return true;
            }
            case popOutPanel:     dockHost.popOut (dockHost.getFocused()); return true;
            case maximisePanel:
                // While a text field has the keyboard, Tab moves focus as usual.
                if (auto* focus = juce::Component::getCurrentlyFocusedComponent(); dynamic_cast<juce::TextEditor*> (focus) != nullptr)
                    focus->moveKeyboardFocusToSibling (true);
                else
                    dockHost.toggleMaximised (dockHost.getMaximised().isNotEmpty() ? dockHost.getMaximised() : dockHost.getFocused());
                commandManager.commandStatusChanged();
                return true;
            case bringPanelsOnScreen: dockHost.bringAllOnScreen(); return true;
            case newWorkspace:        workspaceBar.showPresetMenu(); return true;
            case resetWorkspace:      workspaces.reset (workspaces.getCurrent()); showWorkspace(); return true;
            case saveWorkspacePreset: workspaceBar.saveAsPreset (workspaces.getCurrent()); return true;
            case closeWorkspace:      workspaces.close (workspaces.getCurrent()); showWorkspace(); return true;
            case closePanel:
            {
                const auto id = dockHost.getFocused();
                dockHost.closePanel (id);
                dockHost.onClosedByUser (id);
                return true;
            }
            case showRouting:
                dockHost.showPanel ("routing");
                return true;
            case toggleBrowser:
                audioEngine.getStorage().setBrowserShown (isSampleWork(), ! dockHost.isOpen ("sounds"));
                updateBrowser();
                return true;
            case showFrameTime:
                frameTime.setShown (! frameTime.isShown());
                return true;
            case findSound:
                if (! dockHost.isOpen ("sounds"))
                    perform ({ toggleBrowser });
                browser.focusSearch();
                return true;
            default:              return false;
        }
    }

private:
    bool notesFocused() const { return session != nullptr && dockHost.getFocused() == "notes"; }

    wwd::AudioEngine& audioEngine;
    wwd::ThemeManager& themeManager;
    wwd::PluginScanner& pluginScanner;
    bool wasScanning = false;
    juce::ApplicationCommandManager commandManager;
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
    wwd::SettingsPage settings { audioEngine.getDeviceManager(), audioEngine.getStorage(), themeManager, pluginScanner, places };
    wwd::Panel settingsPanel { wwd::Zone::settings, "Settings", settings };   // opens floating (Options > Settings)
    bool updatingBrowser = false;
    juce::TimedCallback saveWorkspaces { [this] { saveWorkspaces.stopTimer(); workspaces.save(); } };
    wwd::DockHost dockHost;   // after the panels it shows, so it goes first
    std::unique_ptr<Session> session;
    wwd::Exporter exporter;   // after the session, so it stops before the song it renders goes
    std::unique_ptr<juce::AlertWindow> exportWindow;   // modal while the exporter runs
    double exportProgress = 0.0;                       // its bar
    std::unique_ptr<juce::FileChooser> chooser;

    wwd::AppUIBehaviour& uiBehaviour() { return static_cast<wwd::AppUIBehaviour&> (audioEngine.getEngine().getUIBehaviour()); }

    /** The current workspace tab, after it changed or another became current (docking.md "Workspaces and presets"). */
    void showWorkspace()
    {
        dockHost.setLayout (workspaces.layout());
        menuRow.resized();   // the tabs' names may have changed
        workspaceBar.repaint();
        saveWorkspaces.startTimer (1000);
        commandManager.commandStatusChanged();
        updateBrowser();
    }

    /** Tracktion stops reaching the song (MIDI controllers, learn) before it goes. */
    void closeSession()
    {
        exporter.cancel();   // it renders the song
        exportWindow = nullptr;
        for (const auto* id : songPanels)   // the session's panels go with it
            dockHost.setPanel (id, nullptr);
        uiBehaviour().setOpenEdit (nullptr);
        session.reset();
    }

    void open (const juce::File& file)
    {
        closeSession();   // the old song's views and Edit go first
        audioEngine.configureInputs();
        session = std::make_unique<Session> (audioEngine.getEngine(), audioEngine.getStorage(), file);
        uiBehaviour().setOpenEdit (&session->song.getEdit());
        session->arrangement.onShowBeat = [this] { dockHost.showPanel ("beat"); };
        session->arrangement.onOpenClip = [this] (wwd::te::Clip& clip)
        {
            // The clip becomes the one being edited (clips.md): the Notes panel, or for a pattern the Beat view.
            session->selection.selectTrack (clip.getTrack());
            session->selection.editClip (&clip);
            if (! wwd::isPatternClip (clip))
            {
                dockHost.showPanel ("notes");
                return;
            }
            session->beat.showClip (clip);
            dockHost.showPanel ("beat");
        };
        session->arrangement.onExportMidi = [this] (wwd::te::MidiClip& clip) { chooseMidiExport (clip); };
        session->beat.onEditRow = [this] (wwd::te::Clip& clip)
        {
            session->selection.editClip (&clip);   // the Notes panel shows the clip the Beat view edits
            dockHost.showPanel ("notes");
        };
        session->devicePanel.onEmptyChanged = [this] { dockHost.relayout(); };
        session->devicePanel.onNotice = session->beat.onNotice = session->arrangement.onNotice = [this] (const juce::String& message) { statusBar.showNotice (message); };
        session->selection.addChangeListener (this);   // the browser shows itself for a track with a Sampler
        dockHost.setPanel ("transport", &session->transportPanel, [this]
        {
            return juce::Point<int> (0, session->transportPanel.heightFor (wwd::ThemeLookAndFeel::theme (session->transportPanel).size.row));
        });
        dockHost.setPanel ("arrangement", &session->arrangementPanel);
        dockHost.setPanel ("mixer", &session->mixerPanel);
        dockHost.setPanel ("beat", &session->beatPanel);
        dockHost.setPanel ("notes", &session->notesPanel);
        dockHost.setPanel ("routing", &session->routingPanel);
        dockHost.setPanel ("devices", &session->devicesPanel, [this]
        {
            // Empty, it's one row high; with a track's devices its height is the layout's.
            const auto& theme = wwd::ThemeLookAndFeel::theme (session->devicesPanel);
            return juce::Point<int> (0, session->devicePanel.isEmpty() ? session->devicesPanel.heightFor (theme.size.row) : 0);
        });
        updateBrowser();
        if (const auto error = session->song.getLoadError(); error.isNotEmpty())
            statusBar.showNotice (error);
        resized();
        timerCallback();
    }

    /** File ▸ Export (docs/systems/export.md): what, which range and which format, then the files go to the song's
        exports/ folder in the background, with progress in the status strip. */
    void showExport()
    {
        auto* window = new juce::AlertWindow ("Export", "WAV files go to the song's exports folder.", juce::MessageBoxIconType::NoIcon, this);
        window->addComboBox ("what", { "Mix", "Stems (each track to Main, each bus)" }, "What");
        window->addComboBox ("range", { "Whole song", "Loop" }, "Range");
        window->addComboBox ("format", { "24-bit", "16-bit", "32-bit float" }, "Format");   // DRAFT default 24-bit
        window->addButton ("Export", 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        window->enterModalState (true, juce::ModalCallbackFunction::create ([this, window] (int result)
        {
            if (result != 1 || session == nullptr)
                return;
            const auto stems = window->getComboBoxComponent ("what")->getSelectedItemIndex() == 1;
            const auto range = window->getComboBoxComponent ("range")->getSelectedItemIndex() == 1 ? wwd::ExportRange::loop : wwd::ExportRange::song;
            const int bitDepths[] { 24, 16, 32 };
            const auto bitDepth = bitDepths[juce::jmax (0, window->getComboBoxComponent ("format")->getSelectedItemIndex())];
            startExport (range, stems, bitDepth);
        }), true);
    }

    /** The export runs on a background thread behind a modal progress window: the song can't play or change while
        Tracktion renders it with its own devices (export.md). */
    void startExport (wwd::ExportRange range, bool stems, int bitDepth)
    {
        auto& edit = session->song.getEdit();
        if (range == wwd::ExportRange::loop && edit.getTransport().getLoopRange().getLength() <= wwd::te::TimeDuration())
            return statusBar.showNotice ("Set a loop first (Shift-drag on the ruler), or export the whole song.");
        auto* device = audioEngine.getDeviceManager().getCurrentAudioDevice();
        if (device == nullptr)
            return statusBar.showNotice ("Export uses the interface's sample rate: connect it first.");

        const auto folder = session->song.getFile().getSiblingFile ("exports");
        auto renders = wwd::exportRenders (edit, folder, session->song.getName(), range, stems, bitDepth, device->getCurrentSampleRate());
        if (renders.empty())
            return statusBar.showNotice ("Nothing to export: no track plays into Main.");

        session->transport.stop();
        const auto first = renders.front().destFile;
        exportProgress = 0.0;
        exportWindow = std::make_unique<juce::AlertWindow> ("Exporting", first.getParentDirectory().getFullPathName(),
                                                           juce::MessageBoxIconType::NoIcon, this);
        exportWindow->addProgressBarComponent (exportProgress);
        exportWindow->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        exportWindow->enterModalState (true, juce::ModalCallbackFunction::create ([this] (int)
        {
            if (exporter.isRunning())   // Cancel (not the window closing because the export finished)
            {
                exporter.cancel();
                finishExport ("Export cancelled.", {});
            }
        }), false);

        exporter.start (std::move (renders), [this, first] (const juce::String& error) { finishExport (error, first); });
    }

    void finishExport (const juce::String& error, const juce::File& first)
    {
        exportWindow = nullptr;
        if (session != nullptr)
            session->song.getEdit().getTransport().ensureContextAllocated();   // the render had playback's devices
        if (error.isNotEmpty())
            return statusBar.showNotice (error);
        statusBar.showNotice ("Exported to " + first.getParentDirectory().getFullPathName());
        first.revealToUser();
    }

    /** A new song, named after the old one has gone (a never-saved Untitled frees its name when it closes). */
    void openNew()
    {
        closeSession();
        open (wwd::Song::nextUntitled (wwd::Song::defaultFolder()));
    }

    bool save()
    {
        const bool saved = session->song.save();
        if (! saved)
            statusBar.showNotice ("Couldn't save " + session->song.getFile().getFullPathName());
        timerCallback();
        return saved;
    }

    /** The first selected MIDI or pattern clip (what Export MIDI file writes). */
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

    void chooseSongToOpen()
    {
        chooser = std::make_unique<juce::FileChooser> ("Open song", wwd::Song::defaultFolder(),
                                                       juce::String ("*") + wwd::Song::extension);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult().existsAsFile())
                                      open (fc.getResult());
                              });
    }

    void chooseSaveAs()
    {
        chooser = std::make_unique<juce::FileChooser> ("Save song as (name of the new song folder)", wwd::Song::defaultFolder(),
                                                       juce::String ("*") + wwd::Song::extension);
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  const auto picked = fc.getResult();
                                  if (picked == juce::File())
                                      return;

                                  const auto name = picked.getFileNameWithoutExtension();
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

                                  if (const auto copy = session->song.saveCopyAs (target); copy != juce::File())
                                      open (copy);
                                  else
                                      statusBar.showNotice ("Couldn't save to " + target.getFullPathName());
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

    void openSettings()
    {
        themeManager.rescan();   // themes added to the folder since
        dockHost.showPanel ("settings");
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
        const auto pdc = wwd::compensatedLatency (session->song.getEdit());
        statusBar.setReadoutSuffix (pdc > 0.0 ? juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 PDC ")) + wwd::formatMs (pdc) : juce::String());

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
        const auto settings = option ("--settings=");
        const auto snapshot = option ("--snapshot=");
        audioEngine = std::make_unique<wwd::AudioEngine> (settings.isNotEmpty() ? std::make_unique<wwd::AppPropertyStorage> (juce::File (settings))
                                                                                : std::make_unique<wwd::AppPropertyStorage>(),
                                                          std::make_unique<wwd::AppUIBehaviour>());
        themeManager = std::make_unique<wwd::ThemeManager> (audioEngine->getStorage());
        pluginScanner = std::make_unique<wwd::PluginScanner> (audioEngine->getEngine(),
                                                             audioEngine->getStorage().getAppPrefsFolder().getChildFile ("PluginScanCrashes.txt"));
        // A snapshot works on a song of its own, never one of yours.
        const auto snapshotSong = snapshot.isEmpty() ? juce::File()
                                                      : juce::File (snapshot).getChildFile ("song").getChildFile (juce::String ("song") + wwd::Song::extension);
        window = std::make_unique<MainWindow> (*audioEngine, *themeManager, *pluginScanner, snapshotSong);
        if (snapshot.isNotEmpty())
            return static_cast<MainComponent*> (window->getContentComponent())->snapshot (juce::File (snapshot));
        // Where it was left, else maximised (the theme's window size is where un-maximising goes).
        if (! window->restoreWindowStateFromString (audioEngine->getStorage().getWindowState()))
            window->setFullScreen (true);
        keepsWindowState = true;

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
        window.reset();
        pluginScanner.reset();
        themeManager.reset();
        audioEngine.reset();
        wwd::RenderCaches::clear();   // cached images and fonts are statics, which JUCE's leak check sees first
        wwd::fonts::clear();
    }

private:
    std::unique_ptr<wwd::AudioEngine> audioEngine;
    std::unique_ptr<wwd::ThemeManager> themeManager;
    std::unique_ptr<wwd::PluginScanner> pluginScanner;
    std::unique_ptr<MainWindow> window;
    bool keepsWindowState = false;   // not for a --snapshot run, which sizes the window itself
};
} // namespace

START_JUCE_APPLICATION (Application)
