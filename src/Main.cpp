#include "Snapshot.h"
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
#include "ui/LookPage.h"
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

// The menu bar on top, the status strip at the bottom, and the docking area between them, which lays out the panels
// as the current workspace says (docs/systems/docking.md). Every command is a named action (docs/systems/actions.md):
// JUCE's command manager holds one command per action, so menus show shortcuts and a later editor can remap them, and
// every command runs through `actions`, the focused panel's handler first, else the app's (`appActions`).
class MainComponent final : public juce::Component,
                            public juce::MenuBarModel,
                            public juce::ApplicationCommandTarget,
                            public juce::DragAndDropContainer,   // the browser's sound drags
                            public juce::FileDragAndDropTarget,  // a theme, anywhere no panel wants the file
                            private juce::ChangeListener,
                            private juce::Timer
{
public:
    /** Opens `song` if it's given, else the unfinished song or a new one. */
    MainComponent (wwd::AudioEngine& e, wwd::ThemeManager& tm, wwd::PluginScanner& ps, const juce::File& song)
        : audioEngine (e), themeManager (tm), pluginScanner (ps), statusBar (e.getDeviceManager()),
          places (e.getStorage(), builtInPlaces (e.getEngine())), preview (&e.getEngine().getDeviceManager()), browser (e.getEngine(), places, preview, e.getStorage()),
          workspaces (e.getStorage().getAppPrefsFolder().getChildFile ("layouts"), [this] { return isLargeScreen(); })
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
        dockHost.setPanel ("look", &lookPanel);
        dockHost.setPanel ("settings", &settingsPanel);
        // Settings and Routing open floating, centred, at their own size, and Esc closes them (docking.md).
        dockHost.floatSize = [this] (const juce::String& id)
        {
            const auto& t = wwd::ThemeLookAndFeel::theme (settings);
            if (id == "settings")
                return juce::Point<int> (settingsPanel.widthFor (t.size.settingsList + t.size.settingsWidth), settingsPanel.heightFor (t.size.settingsHeight));
            if (id == "guide")
                return juce::Point<int> (guidePanel.widthFor (t.size.settingsWidth / 2), guidePanel.heightFor (t.size.settingsHeight));
            if (id == "look")
                return juce::Point<int> (lookPanel.widthFor (t.size.caption * 3 - t.space.m), lookPanel.heightFor (t.size.settingsHeight));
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
        if (workspaces.hasNewLayouts() && e.getStorage().get (wwd::settings::keepWorkspaces))   // once: the save remembers
        {
            statusBar.showNotice (juce::String::fromUTF8 ("Workspaces have new layouts: right-click a tab \xe2\x96\xb8 Reset"));
            workspaces.save();
        }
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
        browser.songSounds = [this] { return session != nullptr ? session->song.getAssetsFolder() : juce::File(); };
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
            return keys.isEmpty() ? juce::String() : wwd::keyText (keys.getFirst());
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
        dockHost.computerKeyboard = &computerKeyboard;
        addChildComponent (palette);

        addAndMakeVisible (menuPanel);
        addAndMakeVisible (statusPanel);
        themeManager.sound = [this]
        {
            auto& devices = audioEngine.getEngine().getDeviceManager();
            return wwd::ThemeManager::Sound { session->transport.isPlaying(), devices.getCpuUsage(), audioEngine.getDeviceManager().getXRunCount() };
        };
        statusBar.onOffer = [this] (juce::Component& button) { answerOffer (button); };
        statusBar.onClick = [this] { openSettings(); settings.showGroup (wwd::settings::audio); };   // it reads the device
        wwd::styleMenu::open = [this] (const wwd::StyleTarget& target)
        {
            dockHost.showPanel ("look", wwd::DockSide::right);
            look.showPart (target);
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
        dockHost.onEscape = [this] { return wwd::styleMenu::stopPicking() || (session != nullptr && session->song.getControlLearn().cancelMapping()); };
        audioEngine.onNotice = themeManager.onNotice = [this] (const juce::String& message) { statusBar.showNotice (message); };

        if (const auto notice = themeManager.takeNotice(); notice.isNotEmpty())   // a theme problem at startup
            statusBar.showNotice (notice);

        if (workspaces.wasUnreadable())   // DRAFT wording
            statusBar.showNotice ("Your workspaces couldn't be read, so these are the app's own. The file is kept beside the new one as \"workspaces (unreadable)\".");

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
        wwd::styleMenu::stopPicking();
    }

    juce::KeyListener* getKeyMappings() { return commandManager.getKeyMappings(); }
    juce::KeyListener& getEscapeKey() { return dockHost.escapeKey(); }
    juce::KeyListener& getComputerKeyboard() { return computerKeyboard; }

    /** `--snapshot` (Snapshot.h): the screenshot mode drives this app's own parts. */
    void snapshot (const juce::File& folder, const juce::StringArray& screens)
    {
        snapshotRun.reset (new Snapshot { *this, session, audioEngine, actions, palette, workspaces, dockHost, browser, places, settings, guide, look, themeManager, frameTime,
                                          [this] { openSettings(); }, [this] { showWorkspace(); } });
        snapshotRun->run (folder, screens);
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
        for (const auto* id : { "sounds", "guide", "look" })
            steps->push_back ([this, id] { dockHost.showPanel (id); });
        steps->push_back ([this] { openSettings(); });
        steps->push_back ([this] { actions.run ("view.palette"); });
        steps->push_back ([this]   // every row of the palette, not only the ones in sight
        {
            for (const auto& a : wwd::allActions())
                juce::ignoreUnused (actions.isEnabled (a.id, nullptr), actions.isTicked (a.id, nullptr), actions.nameOf (a.id, nullptr));
        });
        steps->push_back ([this, onShown]
        {
            palette.close();
            // While the computer keyboard is on, a letter is a note and not its shortcut (here L, the loop).
            const auto& looping = session->song.getEdit().getTransport().looping;
            const auto was = looping.get();
            computerKeyboard.setEnabled (true, true);
            const auto taken = getPeer()->handleKeyPress ('L', 'l');
            computerKeyboard.setEnabled (false);
            if (taken && looping.get() == was)
                onShown();
            else
                std::cerr << "The computer keyboard let a shortcut have its key." << std::endl;
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
        });
        runSteps (steps, 0, 100);
    }

    /** `--check-themes`: first a render is cancelled part way, which must come back; then, with the demo song playing, Settings and Routing floating, the Mixer popped out and the window
        full size, then small, it goes round every theme in both modes `rounds` times (`--check-themes=20`; 2 if not
        said), each round in another order, and paints every window twice after each change (what is cached is cached
        on its second painting); then each theme is left to move for a second. The same rules as `--check-start`. */
    void checkThemes (int rounds, std::function<void()> onShown)
    {
        themeManager.fullAnyway();   // however slow a test computer is
        wwd::buildDemoSong (session->song.getEdit(), session->song.getFile().getSiblingFile ("sounds"));
        openSettings();
        settings.showGroup (wwd::settings::appearance);
        dockHost.showPanel ("devices");
        dockHost.showPanel ("mixer");
        dockHost.popOut ("mixer");
        dockHost.showPanel ("routing");

        const auto wear = [this] (const juce::String& theme, bool light)
        {
            themeManager.selectTheme (theme);
            themeManager.set ("mode", light ? "light" : "dark");   // applied again a moment later, as by hand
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
        for (int i = 0; i < themes.size() * 2; ++i)
            looks.add (i);
        juce::Random order (1);   // the same orders every time, so a failure comes back
        auto steps = std::make_shared<std::vector<std::function<void()>>>();
        steps->push_back ([this]
        {
            auto& edit = session->song.getEdit();
            render ("Checking Cancel", {}, wwd::exportRenders (edit, session->song.getFile().getSiblingFile ("cancelled"), "Song", wwd::ExportRange::song, true, 24, 48000.0), [] (const juce::String&) {});
        });
        for (int i = 0; i < 50; ++i)
            steps->push_back ([] {});
        steps->push_back ([this]
        {
            if (exporter.isRunning())
                return exportWindow->triggerButtonClick ("Cancel");
            std::cerr << "The render ended before it could be cancelled." << std::endl;
            juce::JUCEApplication::getInstance()->quit();
        });
        for (int i = 0; i < 10; ++i)   // the click arrives as a message
            steps->push_back ([] {});
        steps->push_back ([this] { session->transport.play(); });
        const auto add = [&] (int each) { steps->push_back ([wear, theme = themes[each / 2], light = each % 2 != 0] { wear (theme, light); }); };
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
            for (const auto each : looks)
                add (each);
        }
        for (const auto each : looks)
        {
            add (each);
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

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return files.size() == 1 && wwd::pack::isPack (files[0]); }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        dockHost.showPanel ("look", wwd::DockSide::right);
        look.offerPack (files[0]);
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
            add ({ "edit.split", "time.insert", "time.delete", "edit.quantize", "clip.loopPlayback", "clip.loop", "clip.edit" });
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
            add ({ "view.sounds", "view.look" });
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
            wwd::askForName ("Rename track", session->selection.getTrack()->getName(),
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
        }, [this] (const juce::String& message) { statusBar.showNotice (message); });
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
            if (chosen.isEmpty() || wwd::isCell (*chosen.getFirst()))   // a cell loops by itself, off the timeline
                return {};
            auto range = chosen.getFirst()->getEditTimeRange();
            for (auto* clip : chosen)
                range = range.getUnionWith (clip->getEditTimeRange());
            return range;
        };
        a.handle ("clip.loopPlayback", [edit, toLoop] { wwd::toggleLoopOver (edit(), toLoop()); }, [toLoop]
        {
            return ! toLoop().isEmpty();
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
            wwd::askForName ("Name the preset", wwd::displayName (*selected), [this, ref = wwd::te::makeSafeRef (*selected)] (const juce::String& name)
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
        for (const auto clips : { true, false })
            a.handle (clips ? "track.duplicate" : "track.duplicateEmpty", [this, edit, picked, step, clips]
            {
                step();
                const auto made = wwd::duplicateTracks (edit(), picked(), clips);
                if (made.isEmpty())
                    return;
                session->selection.selectTrack (made.getFirst());
                for (int i = 1; i < made.size(); ++i)
                    session->selection.toggleTrack (*made[i]);
            }, [anyPicked, notMidTake] { return anyPicked() && notMidTake(); });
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
            a.forward (one.id, [this] { return session != nullptr ? &session->devicePanel : nullptr; },
                       [this, opens = one.opens] { if (opens) dockHost.showPanel ("devices"); });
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
            a.forward (id, [this] { return session != nullptr ? &session->grid : nullptr; });
        a.handle ("transport.play", [this] { session->transport.togglePlay(); });
        a.handle ("transport.goToStart", [this] { session->transport.jumpTo ({}); });
        a.handle ("transport.record", [this] { session->transport.toggleRecord(); });
        a.handle ("transport.loop", [edit, toLoop] { wwd::toggleLoop (edit(), toLoop()); }, nullptr,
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
        a.handle ("transport.tapTempo", [this] { session->transport.tapTempo (juce::Time::getMillisecondCounterHiRes() / 1000.0); }, notRecording);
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
        settings.onLookBeside = [this]
        {
            dockHost.closePanel ("settings");
            dockHost.showPanel ("look", wwd::DockSide::right);
        };
        a.handle ("view.look", [this] { dockHost.isShowing ("look") ? dockHost.closePanel ("look") : dockHost.showPanel ("look", wwd::DockSide::right); }, nullptr,
                  [this] { return dockHost.isOpen ("look"); });
        const auto next = [this] (int step)
        {
            const auto& names = themeManager.themeNames();
            themeManager.selectTheme (names[(names.indexOf (themeManager.getSelectedTheme()) + step + names.size()) % names.size()]);
        };
        a.handle ("look.next", [next] { next (1); });
        a.handle ("look.previous", [next] { next (-1); });
        a.handle ("look.undo", [this] { themeManager.undo(); }, [this] { return themeManager.canUndo(); });
        a.handle ("look.drop", [this] { themeManager.dropChanges(); }, [this] { return themeManager.hasChanges (themeManager.getSelectedTheme()); });
        a.handle ("look.pick", [this]
        {
            dockHost.showPanel ("look", wwd::DockSide::right);
            look.pickPart();
        });
        a.handle ("look.code", [this]
        {
            const auto show = ! look.isCodeShown() || ! dockHost.isOpen ("look");
            dockHost.showPanel ("look", wwd::DockSide::right);
            look.showCode (show);
        }, nullptr, [this] { return look.isCodeShown() && dockHost.isOpen ("look"); });
        a.handle ("look.saveAs", [this] { look.saveAs(); });
        a.handle ("look.install", [this] { look.installTheme(); });
        a.handle ("look.share", [this] { look.share(); }, [this] { return themeManager.isOwn (themeManager.getSelectedTheme()); });
        a.handle ("look.folder", [this]
        {
            themeManager.getThemesFolder().createDirectory();
            themeManager.getThemesFolder().startAsProcess();
        });
        a.handle ("view.editor", [this]
        {
            if (const auto folded = wwd::toggleEditorArea (dockHost.getLayout()))
                dockHost.changeTo (*folded);
            else
                dockHost.showPanel ("devices");
        });
        a.handle ("view.pinDevices", [this] { session->devicePanel.setHeld (! *session->devicePanel.heldOn()); },
                  [this] { return session != nullptr; }, [this] { return session != nullptr && *session->devicePanel.heldOn(); });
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
        a.handle ("workspace.saveOver", [this] { workspaces.saveOver (workspaces.getCurrent()); },
                  [this] { return workspaces.hasUserPreset (workspaces.getTabs()[(size_t) workspaces.getCurrent()].preset); });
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
    juce::String lastClip, lastTrack;   // for followPick
    bool lastTracksPicked = false;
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
    juce::TooltipWindow tooltips { this };
    wwd::Places places;
    wwd::Preview preview;     // survives song changes
    wwd::SongPiece clipboard;   // app-wide, so clips paste into another song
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
    wwd::Panel guidePanel { wwd::Zone::guide, "Guide", guide };
    wwd::LookPage look { themeManager };
    wwd::Panel lookPanel { wwd::Zone::look, "Look", look };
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
    std::unique_ptr<wwd::JoinRender> joinRender;     // while audio clips are joined
    std::unique_ptr<wwd::TrackRender> trackRender;   // while a bounce or freeze renders
    std::vector<std::unique_ptr<wwd::TrackRender>> clipRenders;   // while clips dropped on Samplers are written
    juce::File clipFolder;                                        // and where to
    std::function<void()> clipDrop;                               // and what they're for
    wwd::Exporter exporter;   // after the session, so it stops before the song it renders goes
    std::unique_ptr<juce::AlertWindow> exportWindow;   // modal while the exporter runs
    double exportProgress = 0.0;                       // its bar
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<Snapshot> snapshotRun;   // only for --snapshot; last, so it goes first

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

    /** Which of a shipped workspace's two layouts fits: by the window's size, or the display's before it has one. */
    bool isLargeScreen() const
    {
        auto size = getLocalBounds();
        if (size.isEmpty())
            if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
                size = display->userArea;
        return size.getWidth() >= wwd::largeWidth && size.getHeight() >= wwd::largeHeight;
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
        joinRender.reset();
        dropClipRenders();
    }

    void dropClipRenders()
    {
        clipDrop = {};   // it holds on to the song's clips and devices
        clipRenders.clear();   // faders and sends back
        if (clipFolder != juce::File())
            clipFolder.deleteRecursively();
        clipFolder = juce::File();
    }

    /** Tracktion stops reaching the song (MIDI controllers, learn) before it goes. */
    void closeSession()
    {
        stopRender();   // it renders the song
        lastClip.clear();
        lastTrack.clear();
        lastTracksPicked = false;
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
        session->arrangement.onJoin = [this] (auto joins, auto then) { joinAudio (std::move (joins), std::move (then)); };
        session->arrangement.onSoundsAdded = session->grid.onSoundsAdded = [this] (const juce::Array<juce::File>& files) { offerRate (files); };
        session->arrangement.clicksSnap = [this] { return audioEngine.getStorage().get (wwd::settings::playheadSnaps); };
        session->audio.onJump = session->arrangement.getTimeline().onJump = [this] (wwd::te::TimePosition time) { session->transport.jumpTo (time); };
        session->audio.arrangement = [this] { return &session->arrangement; };
        session->audio.onSlice = [this] (wwd::te::WaveAudioClip& clip, wwd::SliceBy by) { slice (clip, by); };
        session->beat.onShowTrack = [this] (wwd::te::Track& track) { session->selection.selectTrack (&track); dockHost.showPanel ("devices"); };
        session->beat.onEditRow = [this] (wwd::te::Clip& clip)
        {
            session->selection.editClip (&clip);   // the Notes panel shows the clip the Beat view edits
            dockHost.showPanel ("notes");
            focusLater ("notes");
        };
        session->devicePanel.onNotice = session->audio.onNotice = session->beat.onNotice = session->grid.onNotice = session->arrangement.onNotice = [this] (const juce::String& message) { statusBar.showNotice (message); };
        session->devicePanel.soundsOfClips = session->beat.soundsOfClips = [this] (const auto& clips, auto then) { soundsOfClips (clips, std::move (then)); };
        session->selection.addChangeListener (this);   // the browser shows itself for a track with a Sampler
        dockHost.setPanel ("transport", &session->transportPanel, [this]
        {
            return juce::Point<int> (0, session->transportPanel.heightFor (wwd::ThemeLookAndFeel::theme (session->transportPanel).size.row));
        });
        dockHost.setPanel ("arrangement", &session->arrangementPanel);
        dockHost.setPanel ("session", &session->gridPanel);
        dockHost.setPanel ("mixer", &session->mixerPanel);
        const auto onDevices = [this] (wwd::te::Track& track)   // the Devices panel, on that track
        {
            session->selection.selectTrack (&track);
            session->devicePanel.showingTrack (track);
            return &session->devicePanel;
        };
        session->mixer.insertHost = {
            .open = [this, onDevices] (wwd::te::Track& track, wwd::te::Plugin* device, const wwd::Rack& rack)
            {
                auto* devices = onDevices (track);
                dockHost.showPanel ("devices");
                if (device == nullptr)
                    return devices->pickRack (rack);
                devices->highlight (device);
                if (wwd::isHosted (*device) && ! device->isMissing())
                    device->showWindowExplicitly();
            },
            .menu = [onDevices] (wwd::te::Track& track, wwd::te::Plugin* device, const wwd::Rack& rack) { onDevices (track)->showMenuFor (device, rack); },
            .add = [onDevices] (wwd::te::Track& track, juce::Component& from) { onDevices (track)->showAddMenu (&from); } };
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
            if (! session->song.isUntitled())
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

    /** The sounds of clips dropped on a Sampler (beat.md "Clips on rows"): MIDI clips are written first, each as long as it is. */
    void soundsOfClips (const juce::Array<wwd::te::Clip*>& clips, std::function<void (const std::vector<wwd::ClipSound>&)> then)
    {
        std::vector<wwd::ClipSound> sounds;
        juce::String problem;
        for (auto* clip : clips)
        {
            if (const auto why = wwd::whyNoSound (*clip); why.isEmpty())
                sounds.push_back ({ clip, {} });
            else if (problem.isEmpty())
                problem = why;
        }
        if (problem.isNotEmpty())
            statusBar.showNotice (problem);
        const auto isMidi = [] (const wwd::ClipSound& s) { return dynamic_cast<wwd::te::MidiClip*> (s.clip.get()) != nullptr; };
        if (sounds.empty())
            return;
        if (std::none_of (sounds.begin(), sounds.end(), isMidi))
            return then (sounds);

        auto* device = audioEngine.getDeviceManager().getCurrentAudioDevice();
        if (device == nullptr)
            return statusBar.showNotice ("Writing a clip's sound uses the interface's sample rate: connect it first.");
        if (session->song.getEdit().getTransport().isRecording())
            return statusBar.showNotice ("Stop recording first: writing a clip's sound stops the song.");
        session->transport.stop();
        clipFolder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("WorldsWorstDAW-clips-" + juce::Uuid().toString());
        std::vector<wwd::te::Renderer::Parameters> renders;
        juce::StringArray names;
        for (auto& sound : sounds)
        {
            if (! isMidi (sound))
                continue;
            clipRenders.push_back (std::make_unique<wwd::TrackRender> (session->song.getEdit(), juce::Array<wwd::te::Track*> { sound.clip->getTrack() },
                                                                       sound.clip->getEditTimeRange(), device->getCurrentSampleRate()));
            auto render = clipRenders.back()->renders.front();
            // A folder each, so two clips of one name keep it: the row is named after it.
            render.destFile = sound.written = clipFolder.getChildFile (juce::String (renders.size())).getChildFile (juce::File::createLegalFileName (sound.clip->getName()) + ".wav");
            sound.written.getParentDirectory().createDirectory();
            renders.push_back (render);
            names.add (sound.clip->getName());
        }
        clipDrop = [sounds, then] { then (sounds); };   // kept here, not in the window's callback, which can outlive the song
        render ("Writing the clip's sound", names.joinIntoString (", "), renders, [this] (const juce::String& error)
        {
            clipRenders.clear();   // faders and sends back, before the drop
            if (error.isNotEmpty())
                statusBar.showNotice (error);
            else
            {
                session->song.getEdit().getUndoManager().beginNewTransaction();
                clipDrop();
            }
            dropClipRenders();
        });
    }

    /** Joins audio clips (tools.md): renders them, then the files take their places. */
    void joinAudio (std::vector<wwd::ClipJoin> joins, std::function<void (juce::Array<wwd::te::Clip*>)> then)
    {
        joinRender = std::make_unique<wwd::JoinRender> (std::move (joins));
        render ("Joining clips", {}, joinRender->renders, [this, then] (const juce::String& error)
        {
            const auto done = std::move (joinRender);
            if (error.isNotEmpty())
                return statusBar.showNotice (error);
            session->song.getEdit().getUndoManager().beginNewTransaction();
            then (done->place());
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

    /** A new pick in the song brings its editor forward (workspaces.md "The editor area follows what you pick"): the
        picked clip's, else the devices of a track that was picked. Clips merely going (deleted, or a marker picked
        instead) are no pick, and neither is a clip in the hand, which may be on its way to a panel showing. */
    void followPick()
    {
        if (session->selection.isHoldingClip())
            return;
        const auto clips = session->selection.getClips();
        auto* track = session->selection.getTrack();
        const auto clipNow = clips.isEmpty() ? juce::String() : clips.getFirst()->itemID.toString();
        const auto trackNow = track != nullptr ? track->itemID.toString() : juce::String();
        const auto tracksNow = clips.isEmpty() && session->selection.areTracksPicked();
        juce::String editor;
        if (clipNow.isNotEmpty() && clipNow != lastClip)
        {
            auto* on = clips.getFirst()->getTrack();
            editor = dynamic_cast<wwd::te::AudioClipBase*> (clips.getFirst()) != nullptr ? "audio"
                   : on != nullptr && wwd::isBeatTrack (*on) ? "beat" : "notes";
        }
        else if (clipNow.isEmpty() && trackNow.isNotEmpty() && (trackNow != lastTrack || (tracksNow && ! lastTracksPicked)))
            editor = "devices";
        lastClip = clipNow;
        lastTrack = trackNow;
        lastTracksPicked = tracksNow;
        if (editor.isNotEmpty())
            dockHost.changeTo (wwd::followEditor (dockHost.getLayout(), editor, audioEngine.getStorage().get (wwd::settings::editorsFollow)));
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
            followPick();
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

    /** The status bar's button: a theme the app closed in, or why fewer effects are drawn and what to do about it. */
    void answerOffer (juce::Component& button)
    {
        juce::PopupMenu m;
        if (const auto theme = themeManager.closedIn(); theme.isNotEmpty())
        {
            m.addItem ("Try " + theme + " again", [this] { themeManager.answerClosedIn (true); });
            m.addItem ("Stay with Graphite", [this] { themeManager.answerClosedIn (false); });
        }
        else
        {
            m.addSectionHeader (themeManager.fewerEffects());
            m.addItem ("Full anyway, until I close the app", [this] { themeManager.fullAnyway(); });
            m.addItem ("Always or never: the Effects setting...", [this] { openSettings(); settings.showGroup (wwd::settings::appearance); });
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (button));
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

        // DRAFT wording
        if (const auto theme = themeManager.closedIn(); theme.isNotEmpty())
            statusBar.setOffer ("Try " + theme + " again", "The app closed just after it was picked");
        else
        {
            const auto fewer = themeManager.fewerEffects();
            statusBar.setOffer (fewer.isEmpty() ? juce::String() : "Fewer effects", fewer);
        }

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
        addKeyListener (&content->getComputerKeyboard());   // last, as JUCE asks the last added first: while on, letters are notes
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
        {
            themeManager->fullAnyway();   // a picture shows the whole theme
            return static_cast<MainComponent*> (window->getContentComponent())->snapshot (juce::File (snapshot), screens);
        }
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
