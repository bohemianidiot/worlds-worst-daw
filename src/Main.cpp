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
#include "ui/BeatView.h"
#include "ui/BrowserPanel.h"
#include "ui/DevicePanel.h"
#include "ui/MixerView.h"
#include "ui/PluginWindow.h"
#include "ui/RoutingWindow.h"
#include "ui/SettingsWindow.h"
#include "ui/StatusBar.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/RenderCaches.h"
#include "ui/FrameTimeOverlay.h"
#include "ui/theme/Material.h"
#include "ui/TransportBar.h"
#include "ui/ViewWindow.h"
#include "ui/Workspace.h"
#include "ui/theme/ThemeManager.h"

namespace
{
const juce::String appName { "The World's Worst DAW" };

enum CommandIDs
{
    showSettings = 1,
    togglePlay,
    toggleRecord,
    toggleLoop,
    newSong,
    openSong,
    saveSong,
    saveSongAs,
    undo,
    redo,
    deleteSelection,
    showArrangement,
    showMixer,
    showBeat,
    showRouting,
    toggleBrowser,
    findSound,
    selectAll,
    splitClips,
    duplicateClips,
    copyClips,
    cutClips,
    pasteClips,
    openInWindow,
    exportAudio,
    showFrameTime
};

/** Everything that belongs to the open song. Replaced as a whole when another song opens. */
struct Session
{
    Session (wwd::te::Engine& engine, wwd::AppPropertyStorage& storage, const juce::File& file)
        : song (engine, file), transport (song.getEdit(), storage), transportBar (song.getEdit(), transport),
          arrangement (song.getEdit(), selection, watcher), mixer (song.getEdit(), storage, selection, watcher),
          beat (song, selection, watcher)
    {
        selection.selectTrack (wwd::te::getAudioTracks (song.getEdit()).getFirst());
        beat.onRowSelected = [this] (wwd::te::Plugin* sampler) { devicePanel.highlight (sampler); };
    }

    wwd::Song song;
    wwd::MidiLearn midiLearn { song.getEdit() };
    wwd::Transport transport;
    wwd::TransportBar transportBar;
    wwd::SongWatcher watcher { song.getEdit() };   // how every view hears about the song
    wwd::Selection selection { song.getEdit(), watcher };   // one for every view, owned by none of them
    wwd::ArrangementView arrangement;
    wwd::MixerView mixer;
    wwd::BeatView beat;
    wwd::DevicePanel devicePanel { selection, watcher };
    // Each in its zone's panel (DRAFT titles; the transport has none).
    wwd::Panel transportPanel { wwd::Zone::transport, {}, transportBar };
    wwd::Panel arrangementPanel { wwd::Zone::arrangement, "Arrangement", arrangement };
    wwd::Panel mixerPanel { wwd::Zone::mixer, "Mixer", mixer };
    wwd::Panel beatPanel { wwd::Zone::beat, "Beat", beat };
    wwd::Panel devicesPanel { wwd::Zone::devices, "Devices", devicePanel };
    std::unique_ptr<wwd::RoutingWindow> routing;   // made when first shown; goes with the song
};

// Panels laid out by the workspace tree (Workspace::standard): menu bar and transport on top, the browser and a view in
// the middle, the device panel and status strip along the bottom. Shortcuts go through JUCE's command manager, so menus show them and a later shortcut editor can remap
// them.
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
          places (e.getStorage()), preview (&e.getEngine().getDeviceManager()), browser (places, preview, e.getStorage())
    {
        audioEngine.getDeviceManager().addAudioCallback (&preview);
        addChildComponent (browserPanel);
        browser.onWidthChanged = [this] { resized(); };
        browser.onNotice = [this] (const juce::String& message) { statusBar.showNotice (message); };
        browser.onLoad = [this] (const juce::File& file)
        {
            if (session == nullptr)
                return;
            if (isOpen (wwd::View::beat))
                session->beat.loadSound (file);
            else if (shownView == wwd::View::arrangement)
                session->arrangement.loadSound (file);
        };

        pluginScanner.addChangeListener (this);
        commandManager.registerAllCommandsForTarget (this);
        commandManager.setFirstCommandTarget (this);
        setApplicationCommandManagerToWatch (&commandManager);

        addAndMakeVisible (menuPanel);
        addAndMakeVisible (statusPanel);
        statusBar.onClick = [this] { openSettings(); };
        wwd::styleMenu::open = [this] (const wwd::StyleTarget& target)
        {
            openSettings();
            settingsWindow->showStyle (target);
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
        closeSession();
        audioEngine.getDeviceManager().removeAudioCallback (&preview);
        pluginScanner.removeChangeListener (this);
        audioEngine.onNotice = nullptr;
        themeManager.onNotice = nullptr;
        wwd::styleMenu::open = nullptr;
    }

    juce::KeyListener* getKeyMappings() { return commandManager.getKeyMappings(); }

    /** `--snapshot=<folder>` (with `--settings=<folder>`): on a new song in the folder, builds the demo song, writes
        each view (and its frame times, frames.txt), then the Settings window (General, Appearance, the Appearance sheet
        at full length, the Style tab for a mixer strip, and Settings over the main window as they sit on screen), as
        PNGs into the folder, then quits. tools/audit.ps1 runs it for every preset. */
    void snapshot (const juce::File& folder)
    {
        wwd::buildDemoSong (session->song.getEdit(), folder.getChildFile ("sounds"));
        session->selection.selectTrack (wwd::te::getAudioTracks (session->song.getEdit()).getFirst());
        openSettings();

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
        for (auto view : allViews)
        {
            steps->push_back ([this, view] { showView (view); });
            steps->push_back ([this, view, shoot]
            {
                shoot (nameOf (view).toLowerCase(), *getTopLevelComponent());
                frameTime.setShown (true);
                repaintEveryFrame.startTimerHz (60);
            });
            steps->push_back ([this, view, folder, restorePlayback]
            {
                repaintEveryFrame.stopTimer();
                folder.getChildFile ("frames.txt").appendText (nameOf (view) + ": " + frameTime.report() + "\n");
                // Then a second of playback as it repaints itself (playhead, meters, clock): what a frame costs in use.
                // Silent: the master and the click (summed after the master) are off for that second, then put back;
                // track meters read before the master.
                frameTime.setShown (true);   // starts a new count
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
            });
            steps->push_back ([this, view, folder, restorePlayback]
            {
                session->transport.stop();
                (*restorePlayback)();
                folder.getChildFile ("frames.txt").appendText (nameOf (view) + " playing: " + frameTime.report() + "\n");
                frameTime.setShown (false);
            });
        }
        steps->push_back ([this, shoot] { shoot ("settings", *settingsWindow); });
        steps->push_back ([this] { settingsWindow->showAppearance(); });
        steps->push_back ([this, shoot] { shoot ("appearance", *settingsWindow); });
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
            if (auto* sheet = scrolled (*settingsWindow))
                shoot ("appearance-full", *sheet);
        });
        steps->push_back ([this]
        {
            // The Style tab, as a right-click on the first mixer strip would open it.
            showView (wwd::View::mixer);
            auto* top = getTopLevelComponent();
            if (auto* c = top->getComponentAt (top->getWidth() / 12, top->getHeight() / 2))
                wwd::styleMenu::open (wwd::styleMenu::tiersAt (*c, c->getLocalPoint (top, juce::Point<int> (top->getWidth() / 12, top->getHeight() / 2))));
        });
        steps->push_back ([this, shoot] { shoot ("style", *settingsWindow); });
        steps->push_back ([this, imageOf, write]
        {
            // Settings over the main window, each where it sits on screen.
            auto& main = *getTopLevelComponent();
            auto [image, scale] = imageOf (main);
            const auto offset = (settingsWindow->getScreenPosition() - main.getScreenPosition()).toFloat() * scale;
            juce::Graphics (image).drawImageAt (imageOf (*settingsWindow).first, juce::roundToInt (offset.x), juce::roundToInt (offset.y));
            write ("settings-over-main", image);
        });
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
        const auto area = getLocalBounds().reduced (t.gap);
        const auto textLine = juce::roundToInt (t.font (wwd::TextStyle::body).getHeight()) + 2 * t.space.xxs;   // menu and status
        wwd::layOut (wwd::Workspace::standard(), area, t.gap, [this] (const juce::String& id) { return panelNamed (id); },
                     [&] (const juce::String& id)
                     {
                         if (id == "menu")
                             return menuPanel.heightFor (textLine);
                         if (id == "status")
                             return statusPanel.heightFor (textLine);
                         if (id == "transport")
                             return session->transportPanel.heightFor (t.size.row);
                         if (id == "devices")
                             return session->devicesPanel.heightFor (session->devicePanel.isEmpty() ? t.size.row : t.size.devicePanel);
                         if (id == "browser")
                             return browserPanel.widthFor (std::min (browser.getWantedWidth(), area.getWidth() / 2));
                         return 0;   // the view takes what's left
                     });
        if (session != nullptr)
            frameTime.setViewArea (panelOf (shownView).getBounds());
    }

    /** The panel the workspace tree names, or nullptr while it takes no room. */
    wwd::Panel* panelNamed (const juce::String& id)
    {
        if (id == "menu")
            return &menuPanel;
        if (id == "status")
            return &statusPanel;
        if (session == nullptr)
            return nullptr;
        if (id == "browser")
            return browserPanel.isVisible() ? &browserPanel : nullptr;
        if (id == "transport")
            return &session->transportPanel;
        if (id == "devices")
            return &session->devicesPanel;
        if (id == "view")
            return windows.count (shownView) == 0 ? &panelOf (shownView) : nullptr;   // shownView is never windowed
        return nullptr;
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
            add ({ newSong, openSong, saveSong, saveSongAs, exportAudio });
        else if (index == 1)
            add ({ undo, redo, deleteSelection, selectAll, splitClips, duplicateClips, cutClips, copyClips, pasteClips });
        else if (index == 2)
            add ({ showArrangement, showMixer, showBeat, openInWindow, showRouting, toggleBrowser, findSound, showFrameTime });
        else
            add ({ showSettings });

        return menu;
    }

    void menuItemSelected (int, int) override {}

    // ApplicationCommandTarget
    juce::ApplicationCommandTarget* getNextCommandTarget() override { return nullptr; }

    void getAllCommands (juce::Array<juce::CommandID>& commands) override
    {
        commands.addArray ({ showSettings, togglePlay, toggleRecord, toggleLoop, newSong, openSong, saveSong, saveSongAs, exportAudio,
                             undo, redo, deleteSelection, showArrangement, showMixer, showBeat, showRouting, toggleBrowser, findSound,
                             selectAll, splitClips, duplicateClips, copyClips, cutClips, pasteClips, openInWindow, showFrameTime });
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

        switch (id)
        {
            case showSettings:    set ("Settings...", "Opens the Settings window", "Options", ',', ctrl); break;
            case togglePlay:      set ("Play / Stop", "Starts or stops the transport", "Transport", juce::KeyPress::spaceKey, 0); break;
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
            case undo:            set ("Undo", "Undoes the last edit", "Edit", 'z', ctrl); break;
            case redo:
                set ("Redo", "Redoes the last undone edit", "Edit", 'z', ctrl | juce::ModifierKeys::shiftModifier);
                info.addDefaultKeypress ('y', ctrl);
                break;
            case deleteSelection:
                set ("Delete", "Deletes the selected clip", "Edit", juce::KeyPress::deleteKey, 0);
                info.addDefaultKeypress (juce::KeyPress::backspaceKey, 0);
                break;
            case showArrangement:
                set ("Arrangement", "Shows the arrangement", "View", '1', ctrl);
                info.setTicked (session != nullptr && isOpen (wwd::View::arrangement));
                break;
            case showMixer:
                set ("Mixer", "Shows the mixer", "View", '2', ctrl);
                info.setTicked (session != nullptr && isOpen (wwd::View::mixer));
                break;
            case showBeat:
                set ("Beat", "Shows the selected beat track's steps", "View", '3', ctrl);
                info.setTicked (session != nullptr && isOpen (wwd::View::beat));
                break;
            case openInWindow:
                set ("Open in window", "Moves the shown view into a window of its own", "View", 'w', ctrl | juce::ModifierKeys::shiftModifier);   // DRAFT
                info.setActive (session != nullptr && windowed.size() + 1 < std::size (allViews));   // one view stays in the main window
                break;
            case showRouting:
                info.setInfo ("Routing...", "Opens the routing matrix", "View", 0);
                break;
            case toggleBrowser:
                set ("Browser", "Shows or hides the sample browser", "View", 'b', ctrl);
                info.setTicked (browserPanel.isVisible());
                break;
            case findSound:       set ("Find a sound", "Searches your sample folders", "View", 'f', ctrl); break;
            case showFrameTime:
                info.setInfo ("Show frame time", "Shows how long the window takes to paint", "View", 0);
                info.setTicked (frameTime.isShown());
                break;
            case selectAll:       set ("Select all clips", "Selects every clip in the song", "Edit", 'a', ctrl); break;
            case splitClips:      set ("Split", "Splits the selected clips (or the selected track's) at the playhead", "Edit", 'e', ctrl); break;
            case duplicateClips:  set ("Duplicate", "Copies the selected clips to right after them", "Edit", 'd', ctrl); break;
            case copyClips:       set ("Copy", "Copies the selected clips", "Edit", 'c', ctrl); break;
            case cutClips:        set ("Cut", "Copies the selected clips and removes them", "Edit", 'x', ctrl); break;
            case pasteClips:
                set ("Paste", "Pastes copied clips at the playhead, from the selected track down", "Edit", 'v', ctrl);
                info.setActive (! clipboard.isEmpty());
                break;
            default: break;
        }
    }

    bool perform (const InvocationInfo& info) override
    {
        auto& edit = session->song.getEdit();

        switch (info.commandID)
        {
            case showSettings:    openSettings(); return true;
            case togglePlay:      session->transport.togglePlay(); return true;
            case toggleRecord:    session->transport.toggleRecord(); return true;
            case toggleLoop:      wwd::toggleLoop (edit); return true;
            case newSong:         confirmDiscard ([this] { openNew(); }); return true;
            case openSong:        confirmDiscard ([this] { chooseSongToOpen(); }); return true;
            case saveSong:        save(); return true;
            case exportAudio:     showExport(); return true;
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
            case openInWindow:
                windowed.insert (shownView);
                openWindow (shownView);
                for (auto view : allViews)
                    if (windowed.count (view) == 0)
                    {
                        showView (view);
                        break;
                    }
                return true;
            case showArrangement: showView (wwd::View::arrangement); return true;
            case showMixer:       showView (wwd::View::mixer); return true;
            case showBeat:        showView (wwd::View::beat); return true;
            case showRouting:
                if (session->routing == nullptr)
                    session->routing = std::make_unique<wwd::RoutingWindow> (edit);
                session->routing->setVisible (true);
                session->routing->toFront (true);
                return true;
            case toggleBrowser:
                audioEngine.getStorage().setBrowserShown (isSampleWork(), ! browserPanel.isVisible());
                updateBrowser();
                return true;
            case showFrameTime:
                frameTime.setShown (! frameTime.isShown());
                return true;
            case findSound:
                if (! browserPanel.isVisible())
                    perform ({ toggleBrowser });
                browser.focusSearch();
                return true;
            default:              return false;
        }
    }

private:
    wwd::AudioEngine& audioEngine;
    wwd::ThemeManager& themeManager;
    wwd::PluginScanner& pluginScanner;
    bool wasScanning = false;
    // Views (docs/systems/windows.md): one shows in the middle of the main window, any others may have windows of
    // their own. Both are kept across songs; the windows themselves go and come back with each song's views.
    static constexpr wwd::View allViews[] { wwd::View::arrangement, wwd::View::mixer, wwd::View::beat };
    static juce::String nameOf (wwd::View view)
    {
        return view == wwd::View::mixer ? "Mixer" : view == wwd::View::beat ? "Beat" : "Arrangement";
    }
    wwd::View shownView = wwd::View::arrangement;   // never a windowed one
    std::set<wwd::View> windowed;
    std::map<wwd::View, std::unique_ptr<wwd::ViewWindow>> windows;

    /** Shown in the main window, or in a window of its own. */
    bool isOpen (wwd::View view) const { return shownView == view || windowed.count (view) > 0; }

    wwd::Panel& panelOf (wwd::View view)
    {
        if (view == wwd::View::mixer)
            return session->mixerPanel;
        if (view == wwd::View::beat)
            return session->beatPanel;
        return session->arrangementPanel;
    }

    void openWindow (wwd::View view)
    {
        const auto name = nameOf (view);
        windows[view] = std::make_unique<wwd::ViewWindow> (name + " - " + appName, name.toLowerCase(), panelOf (view),
                                                           audioEngine.getStorage(), getKeyMappings());
        windows[view]->onClose = [this, view]
        {
            // Not from inside the window's own button handler: dock once it has returned.
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this), view]
            {
                if (safe != nullptr && safe->session != nullptr)
                    safe->dock (view);
            });
        };
        commandManager.commandStatusChanged();
    }

    void dock (wwd::View view)
    {
        windows.erase (view);
        windowed.erase (view);
        addChildComponent (panelOf (view));
        showView (view);
    }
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
    wwd::Panel menuPanel { wwd::Zone::window, {}, menuBar };
    wwd::Panel statusPanel { wwd::Zone::window, {}, statusBar };
    wwd::Panel browserPanel { wwd::Zone::browser, "Sounds", browser };   // DRAFT title
    std::unique_ptr<Session> session;
    wwd::Exporter exporter;   // after the session, so it stops before the song it renders goes
    std::unique_ptr<juce::AlertWindow> exportWindow;   // modal while the exporter runs
    double exportProgress = 0.0;                       // its bar
    std::unique_ptr<wwd::SettingsWindow> settingsWindow;
    std::unique_ptr<juce::FileChooser> chooser;

    wwd::AppUIBehaviour& uiBehaviour() { return static_cast<wwd::AppUIBehaviour&> (audioEngine.getEngine().getUIBehaviour()); }

    /** Tracktion stops reaching the song (MIDI controllers, learn) before it goes. */
    void closeSession()
    {
        exporter.cancel();   // it renders the song
        exportWindow = nullptr;
        windows.clear();     // they show the session's views
        uiBehaviour().setOpenEdit (nullptr);
        session.reset();
    }

    void open (const juce::File& file)
    {
        closeSession();   // the old song's views and Edit go first
        audioEngine.configureInputs();
        session = std::make_unique<Session> (audioEngine.getEngine(), audioEngine.getStorage(), file);
        uiBehaviour().setOpenEdit (&session->song.getEdit());
        addAndMakeVisible (session->transportPanel);
        session->transportBar.onShowView = [this] (wwd::View view) { showView (view); };
        session->arrangement.onShowBeat = [this] { showView (wwd::View::beat); };
        session->arrangement.onOpenPattern = [this] (wwd::te::Clip& clip)
        {
            session->selection.selectTrack (clip.getTrack());
            session->beat.showClip (clip);
            showView (wwd::View::beat);
        };
        session->devicePanel.onEmptyChanged = [this] { resized(); };
        session->devicePanel.onNotice = session->beat.onNotice = session->arrangement.onNotice = [this] (const juce::String& message) { statusBar.showNotice (message); };
        session->selection.addChangeListener (this);   // the browser shows itself for a track with a Sampler
        for (auto view : allViews)
            addChildComponent (panelOf (view));
        for (auto view : windowed)
            openWindow (view);
        addAndMakeVisible (session->devicesPanel);
        showView (shownView);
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

    void showView (wwd::View view)
    {
        if (const auto window = windows.find (view); window != windows.end())
        {
            window->second->toFront (true);
            return;
        }
        shownView = view;
        for (auto docked : allViews)
            if (windows.count (docked) == 0)
                panelOf (docked).setVisible (docked == view);
        session->transportBar.setView (view);
        resized();
        updateBrowser();
        commandManager.commandStatusChanged();   // the View menu's tick
    }

    /** Sample work: the Beat view, or a selected track with a Sampler on it. The browser shows itself for it. */
    bool isSampleWork()
    {
        if (isOpen (wwd::View::beat))
            return true;
        auto* track = session->selection.getTrack();
        return track != nullptr && ! track->pluginList.getPluginsOfType<wwd::SamplerPlugin>().isEmpty();
    }

    /** Shows or hides the browser by the remembered choice for this kind of work. */
    void updateBrowser()
    {
        if (session == nullptr)
            return;
        if (const auto shown = audioEngine.getStorage().getBrowserShown (isSampleWork()); shown != browserPanel.isVisible())
        {
            browserPanel.setVisible (shown);
            resized();
            commandManager.commandStatusChanged();
        }
    }

    void openSettings()
    {
        if (settingsWindow == nullptr)
            settingsWindow = std::make_unique<wwd::SettingsWindow> (audioEngine.getDeviceManager(), audioEngine.getStorage(),
                                                                    themeManager, pluginScanner, places);

        settingsWindow->setVisible (true);
        settingsWindow->toFront (true);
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
        wwd::updateSoloedBuses (session->song.getEdit());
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
};
} // namespace

START_JUCE_APPLICATION (Application)
