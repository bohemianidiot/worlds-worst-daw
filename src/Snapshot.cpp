#include "Snapshot.h"
#include "DemoSong.h"
#include "ui/WorkspaceBar.h"

void Snapshot::run (const juce::File& folder, const juce::StringArray& screens)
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

    /** A button in the window, by its title or its words, pressed as a click would. */
    const auto press = [this] (const juce::String& button)
    {
        const std::function<juce::Button* (juce::Component&)> find = [&] (juce::Component& in) -> juce::Button*
        {
            for (auto* c : in.getChildren())
                if (c->isShowing())
                {
                    if (auto* b = dynamic_cast<juce::Button*> (c); b != nullptr && (b->getTitle() == button || b->getButtonText() == button))
                        return b;
                    if (auto* b = find (*c))
                        return b;
                }
            return nullptr;
        };
        if (auto* b = find (*getTopLevelComponent()); b != nullptr && b->onClick != nullptr)
            b->onClick();
    };
    // The popover a button opens, shot at once: it closes by itself when the app isn't in front.
    const auto shootPopover = [press, shoot] (const juce::String& name, const juce::String& button)
    {
        press (button);
        if (auto* open = juce::ModalComponentManager::getInstance()->getModalComponent (0))
        {
            shoot (name, *open);
            open->exitModalState (0);
        }
    };

    // One step after another, each shown for a second before its shot (shadows and glows reach their host a frame
    // after a control changes), so a slow frame can't swap a view under a shot.
    auto steps = std::make_shared<std::vector<std::function<void()>>>();
    // `--screens=notes*` (tools/audit.ps1 -Screens): only the steps of the screens named, by group (a group is the
    // screens one set of steps shoots: "dock" the three docking shots); every screen when none are named.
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
    // The layouts that fit this size (workspaces.md).
    const auto resetAll = [this]
    {
        for (int i = 0; i < (int) workspaces.getTabs().size(); ++i)
            workspaces.reset (i);
        showWorkspace();
    };
    add (resetAll);
    for (int i = 0; i < (int) workspaces.getTabs().size(); ++i)
    {
        add ([this, i] { workspaces.switchTo (i); showWorkspace(); });
        add ([this, i, shoot] { shoot ("workspace-" + workspaces.getTabs()[(size_t) i].name.toLowerCase(), *getTopLevelComponent()); });
    }
    add ([this, was = workspaces.getCurrent()] { workspaces.switchTo (was); showWorkspace(); });
    add ([this, shoot]   // the + list, with its drawings; shot at once, as a popover
    {
        const std::function<wwd::WorkspaceBar* (juce::Component&)> find = [&find] (juce::Component& in) -> wwd::WorkspaceBar*
        {
            for (auto* c : in.getChildren())
                if (auto* bar = dynamic_cast<wwd::WorkspaceBar*> (c); bar != nullptr || (bar = find (*c)) != nullptr)
                    return bar;
            return nullptr;
        };
        if (auto* bar = find (*getTopLevelComponent()))
        {
            bar->showPresetMenu();
            if (auto* open = juce::ModalComponentManager::getInstance()->getModalComponent (0))
                shoot ("workspace-list", *open);
            juce::PopupMenu::dismissAllActiveMenus();
        }
    });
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
    add ([this]   // the ruler with none of them: their rows are folded
    {
        auto& edit = session->song.getEdit();
        edit.getUndoManager().beginNewTransaction();
        for (auto* section : wwd::sections (edit))
            section->removeFromParent();
        for (auto* marker : wwd::markers (edit))
            marker->removeFromParent();
        while (edit.tempoSequence.getNumTempos() > 1)
            wwd::removeTempoChange (*edit.tempoSequence.getTempo (1));
    });
    add ([shoot, this] { shoot ("timeline-empty", *getTopLevelComponent()); wwd::undo (session->song.getEdit()); });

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
    group = "device-kit";   // the EQ on the kit, a band moved by an LFO, then beside devices still in columns; low, and with the panel tall
    add ([this, editFirst]
    {
        editFirst (false);
        auto* track = session->selection.getTrack();
        for (auto* plugin : wwd::deviceChain (*track))
            plugin->deleteFromParent();
        const auto insert = [track] (const char* type) { auto plugin = wwd::createStock (track->edit, type); wwd::insertDevice (*track, plugin); return plugin; };
        auto synth = insert ("wwdWavetable");   // folded away, so the EQ has something to show
        wwd::setFolded (wwd::makeRack (*track, { synth.get() }), true);
        auto eq = insert ("wwdEq");
        for (const auto& [id, value] : { std::pair ("lowCutOn", 1.0f), std::pair ("lowCutFreq", 70.0f), std::pair ("bell1Gain", -7.0f), std::pair ("bell2Gain", 5.0f), std::pair ("highShelfGain", 3.0f), std::pair ("output", -2.0f) })
            wwd::setValue (*eq->getAutomatableParameterByID (id), value);
        const auto lfo = wwd::addSource (*track, wwd::SourceKind::lfo);
        wwd::modulate (lfo, *eq->getAutomatableParameterByID ("bell2Gain"), 0.3f);
        wwd::setShownSource (*track, {});
        insert ("wwdFilter");
        insert ("wwdPitch");
        insert ("wwdDelay");
        dockHost.showPanel ("devices");
        session->devicePanel.highlight (eq.get());
    });
    add ([this, playSilently] { session->transport.jumpTo ({}); playSilently(); });
    add ([shoot, this] { shoot ("device-kit", *getTopLevelComponent()); });
    add ([this] { dockHost.toggleMaximised ("devices"); });
    add ([shoot, this, restorePlayback]
    {
        shoot ("device-kit-tall", *getTopLevelComponent());
        session->transport.stop();
        (*restorePlayback)();
        dockHost.toggleMaximised ("devices");
    });
    // One of each kind of device on it, two or three to a picture: playing, low and tall.
    for (const auto& [name, types] : { std::pair ("device-kinds-synth", juce::StringArray ("wwdChord", "wwdSynth")),
                                       std::pair ("device-kinds-effects", juce::StringArray ("wwdCompressor", "wwdSaturator", "wwdDelay")),
                                       std::pair ("device-kinds-moving", juce::StringArray ("wwdFilter", "wwdTremolo", "wwdSampler")),
                                       std::pair ("device-kinds-dynamics", juce::StringArray ("wwdLimiter", "wwdGate")),
                                       std::pair ("device-kinds-space", juce::StringArray ("wwdReverb", "wwdChorus")),
                                       std::pair ("device-kinds-colour", juce::StringArray ("wwdPhaser", "wwdCrusher")),
                                       std::pair ("device-kinds-tools", juce::StringArray ("wwdPitch", "utility")),
                                       std::pair ("device-kinds-notes", juce::StringArray ("wwdArp", "wwdNoteEcho")),
                                       std::pair ("device-kinds-keys", juce::StringArray ("wwdScale", "wwdRandomiser")),
                                       std::pair ("device-kinds-sampler", juce::StringArray ("wwdSampler", "wwdKeys")),
                                       std::pair ("device-kinds-wavetable", juce::StringArray ("wwdWavetable")),
                                       std::pair ("device-kinds-voice", juce::StringArray ("wwdVocoder")) })
    {
        group = name;
        add ([this, editFirst, types]
        {
            editFirst (false);
            auto* track = session->selection.getTrack();
            for (auto* plugin : wwd::deviceChain (*track))
                plugin->deleteFromParent();
            const auto insert = [track] (const juce::String& type) { auto plugin = wwd::createStock (track->edit, type); wwd::insertDevice (*track, plugin); return plugin; };
            if (! types.contains ("wwdSynth"))
                wwd::setFolded (wwd::makeRack (*track, { insert ("wwdWavetable").get() }), true);   // so the effects have something to show
            for (const auto& type : types)
            {
                auto plugin = insert (type);
                for (const auto& [id, value] : { std::pair ("threshold", -30.0f), std::pair ("follow", 45.0f), std::pair ("shape", 40.0f),
                                                 std::pair ("octaves", 2.0f), std::pair ("swing", 40.0f), std::pair ("accent", 60.0f), std::pair ("pitch", 5.0f), std::pair ("root", 2.0f) })
                    if (auto param = plugin->getAutomatableParameterByID (id))
                        wwd::setValue (*param, value);
                if (auto* sampler = dynamic_cast<wwd::SamplerPlugin*> (plugin.get()))   // a drum's sound, faded in and looped
                    for (auto* other : wwd::te::getAudioTracks (track->edit))
                        if (const auto rows = wwd::rowsOf (*other); ! rows.isEmpty())
                        {
                            sampler->setSample (rows.getLast()->getSamplePath(), rows.getLast()->getSampleName());
                            for (const auto& [param, value] : { std::pair (sampler->start, 8.0f), std::pair (sampler->end, 80.0f), std::pair (sampler->loop, 1.0f), std::pair (sampler->loopStart, 45.0f), std::pair (sampler->attack, 0.05f) })
                                wwd::setValue (*param, value);
                        }
            }
            wwd::setShownSource (*track, {});
            dockHost.showPanel ("devices");
        });
        add ([this, playSilently] { session->transport.jumpTo ({}); playSilently(); });
        add ([shoot, this, name = juce::String (name)]
        {
            auto& panel = session->devicePanel;   // as low as it's docked, and wide enough for them all
            panel.setSize (1900, panel.getHeight());
            shoot (name, panel);
            dockHost.toggleMaximised ("devices");
        });
        add ([] {});   // a moment for the pictures
        add ([shoot, this, restorePlayback, name = juce::String (name)]
        {
            shoot (name + "-tall", *getTopLevelComponent());
            session->transport.stop();
            (*restorePlayback)();
            dockHost.toggleMaximised ("devices");
        });
    }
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
        for (int i = 0; i < (int) workspaces.getTabs().size(); ++i)
            if (workspaces.getTabs()[(size_t) i].name == "Session")
                workspaces.switchTo (i);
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
    group = "mixing";   // devices of every state on the mixer's strips, in the Mixing workspace at its usual size
    add ([this, folder]
    {
        auto& song = session->song.getEdit();
        const auto tracks = wwd::te::getAudioTracks (song);
        const auto put = [&song] (wwd::te::Track& track, const char* type) { return wwd::insertDevice (track, wwd::createStock (song, type)); };
        auto& busy = *tracks[1];
        const auto rack = wwd::makeRack (busy, { put (busy, "wwdFilter"), put (busy, "wwdDelay") });
        wwd::renameRack (busy, rack, "Space");
        wwd::setDeviceOn (*put (busy, "wwdCompressor"), false);
        juce::PluginDescription gone;
        gone.name = "Gone Verb";
        gone.pluginFormatName = "VST3";
        gone.fileOrIdentifier = folder.getChildFile ("GoneVerb.vst3").getFullPathName();
        wwd::insertPlugin (busy, gone);
        put (*tracks[2], "wwdReverb");
        put (wwd::mainTrack (song), "wwdLimiter");
        auto* bus = wwd::addBus (song);
        wwd::addSend (busy, *bus);
        wwd::addSend (*tracks[2], *bus);
        put (*tracks[0], "wwdFilter");
        wwd::freeze (*tracks[0], folder.getChildFile ("sounds").findChildFiles (juce::File::findFiles, true, "*.wav").getFirst(), {});
        session->selection.selectTrack (&busy);
        const auto& tabs = workspaces.getTabs();
        for (int i = 0; i < (int) tabs.size(); ++i)
            if (tabs[(size_t) i].name == "Mixing")
                workspaces.switchTo (i);
        showWorkspace();
    });
    add ([this, shoot]
    {
        shoot ("mixing", *getTopLevelComponent());
        dockHost.toggleMaximised ("mixer");
    });
    add ([this, shoot]
    {
        shoot ("mixing-maximised", *getTopLevelComponent());
        session->mixer.propertiesPanel().setSide (wwd::Portal::Pane::settings);
    });
    add ([this, shoot]
    {
        shoot ("mixing-settings", *getTopLevelComponent());
        session->mixer.propertiesPanel().setSide (wwd::Portal::Pane::tool);
        dockHost.toggleMaximised ("mixer");
    });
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
    group = "look";
    add ([this]
    {
        dockHost.closePanel ("settings");
        dockHost.showPanel ("look", wwd::DockSide::right);
        look.show (wwd::LookPage::Tab::themes);
    });
    for (int i = 0; i < 10; ++i)   // a picture a moment, once each has been asked for
        add ([] {});
    add ([this, shoot] { shoot ("look-themes", *getTopLevelComponent()); });
    add ([this] { look.show (wwd::LookPage::Tab::adjust); });
    add ([this, shoot] { shoot ("look-adjust", *getTopLevelComponent()); });
    add ([this]
    {
        for (const auto* key : { "corners", "depth", "text.font" })
            look.unfold (key, true);
    });
    add ([this, shoot] { shoot ("look-unfolded", *getTopLevelComponent()); });
    add ([shootPopover] { shootPopover ("look-fonts", "Font"); });
    add ([shootPopover] { shootPopover ("transport-rest", "More of the transport"); });
    // Everything: the list, what a search finds, then a part picked with the mouse, as a hand would.
    add ([this] { look.show (wwd::LookPage::Tab::everything); });
    add ([this, shoot] { shoot ("look-everything", *getTopLevelComponent()); });
    add ([this] { look.find ("glow"); });
    add ([this, shoot] { shoot ("look-search", *getTopLevelComponent()); });
    add ([this]
    {
        look.find ({});
        dockHost.showPanel ("mixer");
        dockHost.showPanel ("look", wwd::DockSide::right);
    });
    const auto overStrip = [this] (bool click)
    {
        const std::function<juce::Component* (juce::Component&)> strip = [&] (juce::Component& in) -> juce::Component*
        {
            for (auto* c : in.getChildren())
                if (const auto* e = wwd::elementOf (*c); e != nullptr && c->isShowing() && juce::String (e->name) == "mixer/strip")
                    return c;
                else if (auto* found = strip (*c))
                    return found;
            return nullptr;
        };
        auto& window = *getTopLevelComponent();
        // Straight to what's under that point: a press of the system's is refused while another app is in front.
        const auto over = [&window] (juce::Point<int> at, bool press)
        {
            auto* under = window.getComponentAt (at);
            const auto here = under->getLocalPoint (&window, at).toFloat();
            const auto now = juce::Time::getCurrentTime();
            const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), here, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                      under, under, now, here, now, 1, false);
            press ? under->mouseUp (e) : under->mouseMove (e);
        };
        if (! click)   // everything on screen has to answer
            for (int y = 0; y < window.getHeight(); y += 32)
                for (int x = 0; x < window.getWidth(); x += 32)
                    over ({ x, y }, false);
        if (auto* c = strip (window); c != nullptr)
            over (window.getLocalPoint (c, juce::Point<int> (c->getWidth() / 2, c->getHeight() - 8)), click);
    };
    add ([this, overStrip, shoot]
    {
        look.pickPart();
        overStrip (false);
        shoot ("look-pick", *getTopLevelComponent());
    });
    add ([overStrip] { overStrip (true); });
    add ([this, shoot] { shoot ("look-part", *getTopLevelComponent()); });
    // The controls the other shots don't have: its finer settings, then switches, choices and a mixed fill.
    add ([press] { press ("17 finer settings"); });
    add ([this, shoot] { shoot ("look-finer", *getTopLevelComponent()); });
    add ([this] { look.showPart ({ wwd::look::findThing ("icon"), {}, {} }); });
    add ([this, shoot] { shoot ("look-icons", *getTopLevelComponent()); });
    add ([this] { look.find ("background"); });
    add ([this, shoot] { shoot ("look-fills", *getTopLevelComponent()); });
    add ([this]   // the code under the controls, with a line that doesn't work; then a control writes one, and a word is being typed
    {
        look.showPart ({ wwd::look::findThing ("strip"), {}, {} });
        look.showCode (true);
        themes.writeText (wwd::ThemeManager::Source::changes, "// Each control writes a line here\ncorners: 14\nclip.wave: magent\n");
        themes.reload();
    });
    add ([this]
    {
        themes.set ("strip.outline", "2");
        themes.reload();
    });
    add ([this, shoot] { shoot ("look-code", *getTopLevelComponent()); });
    add ([this]   // the first of what "str" offers, then what it has that starts with "ou"
    {
        const auto letters = [this] (const char* word)
        {
            for (; *word != 0; ++word)
                look.getCode().press ({ *word, {}, (juce::juce_wchar) *word });
        };
        look.getCode().press (juce::KeyPress (juce::KeyPress::endKey));
        letters ("str");
        look.getCode().press (juce::KeyPress (juce::KeyPress::returnKey));
        letters ("ou");
    });
    add ([this, shoot] { shoot ("look-code-offers", *getTopLevelComponent()); });
    add ([this] { look.getCode().show (wwd::ThemeManager::Source::theme); });
    add ([this, shoot] { shoot ("look-code-theme", *getTopLevelComponent()); });
    add ([this] { dockHost.toggleMaximised ("look"); });
    add ([this, shoot] { shoot ("look-code-beside", *getTopLevelComponent()); });
    add ([this]
    {
        dockHost.toggleMaximised ("look");
        look.showCode (false);
        themes.dropChanges();
        for (const auto* key : { "corners", "depth", "text.font" })
            look.unfold (key, false);
        dockHost.closePanel ("look");
        dockHost.showPanel ("routing");
    });
    group = "packs";   // a theme shared, one from somebody else on offer, tried, and installed among the others; a bad one
    const auto packFile = folder.getChildFile ("Night Bus.lookpack");
    add ([this, packFile]
    {
        const auto bytes = [] (const juce::String& text) { return juce::MemoryBlock (text.toRawUTF8(), text.getNumBytesAsUTF8()); };
        wwd::pack::Pack pack;
        pack.about = { "Night Bus", "A stranger", "2", "CC0", "Late and blue, for small rooms." };
        pack.looks = { { "Night Bus.look", bytes ("theme \"Night Bus\" from \"Lava\"\naccent: #5CC8FF\nclip.wave: magent\ncard.marks: mark(\"corner.svg\")\n") } };
        pack.fonts = { { "Broken.ttf", bytes ("not a font") } };
        pack.marks = { { "corner.svg", bytes ("<svg viewBox=\"0 0 16 16\"><path d=\"M0 0H8V2H2V8H0Z\"/></svg>") } };
        wwd::pack::writeFile (pack, packFile);
        dockHost.showPanel ("look", wwd::DockSide::right);
        look.offerPack (packFile);
    });
    add ([] {});
    add ([this, shoot] { shoot ("pack-offered", *getTopLevelComponent()); });
    add ([press] { press ("Try it"); });
    add ([this, shoot] { shoot ("pack-tried", *getTopLevelComponent()); });
    add ([press] { press ("Install"); });
    for (int i = 0; i < 10; ++i)
        add ([] {});
    add ([this, shoot] { shoot ("pack-installed", *getTopLevelComponent()); });
    add ([this, press, shoot]
    {
        press (juce::String (juce::CharPointer_UTF8 ("Share\xe2\x80\xa6")));
        if (auto* open = juce::ModalComponentManager::getInstance()->getModalComponent (0))
        {
            shoot ("pack-share", *open);
            open->exitModalState (0);
        }
    });
    add ([this]
    {
        themes.selectTheme (wwd::ThemeManager::shippedName);
        dockHost.closePanel ("look");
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
        const auto& tools = session->audio.getTools();
        tools.variantsOf (tools.items.back()).showMenuAsync ({});
        if (auto* open = juce::ModalComponentManager::getInstance()->getModalComponent (0))   // what holding Split opens
        {
            shoot ("audio-held", *open);
            juce::PopupMenu::dismissAllActiveMenus();
        }
        dockHost.toggleMaximised ("audio");
    });
    add ([this, shoot] { shoot ("audio-docked", *getTopLevelComponent()); });
    group = "audio-offer";   // a loop nobody has said the tempo of, what its length offers, taken, and reversed; then all of it in the arrangement
    add ([this, folder]
    {
        const auto file = folder.getChildFile ("sounds").getChildFile ("Loop.wav");
        constexpr auto rate = 44100.0, beat = 60.0 / 92.0;
        juce::AudioBuffer<float> sound (1, (int) std::round (16 * beat * rate));
        for (int i = 0; i < sound.getNumSamples(); ++i)   // four bars at 92: eighths, the beats louder
        {
            const auto t = std::fmod (i / rate, beat / 2);
            const auto onBeat = std::fmod (i / rate, beat) < beat / 2;
            sound.setSample (0, i, (onBeat ? 0.8f : 0.35f) * (float) (std::exp (-t / 0.06) * std::sin (t * (onBeat ? 700.0 : 5000.0))));
        }
        file.deleteFile();
        std::unique_ptr<juce::AudioFormatWriter> (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (file), rate, 1, 16, {}, 0))->writeFromAudioSampleBuffer (sound, 0, sound.getNumSamples());
        auto* track = wwd::addAudioTrack (session->song.getEdit());
        wwd::dropAudioClips (session->song.getEdit(), track, {}, { file });
        session->selection.selectClips ({ track->getClips().getFirst() });
        dockHost.showPanel ("audio");
        dockHost.toggleMaximised ("audio");
        session->audio.showProperties (true);
    });
    for (int i = 0; i < 4; ++i)
        add ([] {});
    add ([this, shoot]
    {
        shoot ("audio-offer", *getTopLevelComponent());
        if (const auto offers = session->audio.offers(); ! offers.empty())
            session->audio.take (offers.front());
        actions.run ("clip.reverse", &session->audio);
    });
    for (int i = 0; i < 4; ++i)
        add ([] {});
    add ([this, shoot]
    {
        shoot ("audio-reversed", *getTopLevelComponent());
        actions.run ("clip.tapTempo", &session->audio);
    });
    add ([this, shoot]
    {
        shoot ("audio-tap", *getTopLevelComponent());
        dockHost.toggleMaximised ("audio");
    });
    add ([this, shoot] { shoot ("audio-offer-docked", *getTopLevelComponent()); });
    group = "browser";   // This song, a star, the arrows playing, Favourites, and Down from the search box
    const auto browserTree = [this]() -> juce::TreeView*
    {
        for (auto* child : browser.getChildren())
            if (auto* tree = dynamic_cast<juce::TreeView*> (child))
                return tree;
        return nullptr;
    };
    const auto placeClick = [this] (int half)   // a press on This song (0) or Favourites (1)
    {
        const auto& t = wwd::ThemeLookAndFeel::theme (browser);
        for (auto* outer : browser.getChildren())
            if (auto* view = dynamic_cast<juce::Viewport*> (outer))
            {
                auto* child = view->getViewedComponent();
                const juce::Point<float> at (half == 0 ? 20.0f : (float) child->getWidth() - 20.0f, (float) (t.space.xs + t.size.browserRow / 2));
                child->mouseDown ({ juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                    child, child, juce::Time::getCurrentTime(), at, juce::Time::getCurrentTime(), 1, false });
                return;
            }
    };
    add ([this, editFirst, folder, placeClick]
    {
        audioEngine.getStorage().set (wwd::settings::previewGain, -60.0f);   // nobody's there to hear it
        editFirst (true);
        session->song.save();
        for (const auto& file : folder.getChildFile ("sounds").findChildFiles (juce::File::findFiles, true, "*.wav"))
            wwd::importSample (session->song.getEdit(), file, false);
        dockHost.showPanel ("arrangement");
        dockHost.showPanel ("sounds");
        placeClick (0);
    });
    add ([browserTree]
    {
        if (auto* tree = browserTree())
            for (int i = 0; i < 2; ++i)
                tree->keyPressed (juce::KeyPress (juce::KeyPress::downKey));
    });
    add ([this, shoot] { shoot ("browser-this-song", *getTopLevelComponent()); });
    add ([this, browserTree]
    {
        if (auto* tree = browserTree(); tree != nullptr && tree->getRootItem() != nullptr)
            for (int i = 0; i < std::min (2, tree->getRootItem()->getNumSubItems()); ++i)
                places.setFavourite (wwd::soundsIn (session->song.getAssetsFolder())[(size_t) i].file, true);
    });
    add ([placeClick] { placeClick (1); });
    add ([this, shoot] { shoot ("browser-favourites", *getTopLevelComponent()); });
    add ([this]
    {
        for (auto* child : browser.getChildren())
            if (auto* box = dynamic_cast<juce::TextEditor*> (child))
            {
                browser.focusSearch();
                box->setText ("o", true);
            }
    });
    add ([this]
    {
        for (auto* child : browser.getChildren())
            if (auto* box = dynamic_cast<juce::TextEditor*> (child))
                if (auto* peer = box->getPeer())
                {
                    box->grabKeyboardFocus();
                    peer->handleKeyPress (juce::KeyPress (juce::KeyPress::downKey));
                }
    });
    add ([this, shoot] { shoot ("browser-search", *getTopLevelComponent()); browser.focusSearch(); });
    group = "transport";   // the strip full width with a count-in set, then narrow, with what waits behind its button
    add ([this]
    {
        session->song.getEdit().setCountInMode (wwd::te::Edit::CountIn::oneBar);
        dockHost.showPanel ("arrangement");
    });
    add ([shoot, this] { shoot ("transport", *getTopLevelComponent()); });
    add ([fillScreen] { fillScreen (1280, 800); });
    add ([this, shoot] { shoot ("transport-narrow", *getTopLevelComponent()); });
    add ([this, shootPopover] { shootPopover ("transport-rest", "More of the transport"); });
    add ([this, fillScreen] { session->song.getEdit().setCountInMode (wwd::te::Edit::CountIn::none); fillScreen (1920, 1080); });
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
    group = "arrangement-tools";   // a tool in hand, its options in Properties (tools.md)
    add ([this]
    {
        dockHost.showPanel ("arrangement");
        dockHost.toggleMaximised ("arrangement");
        session->arrangement.showProperties (true);
        actions.run ("notes.splitTool", &session->arrangement);
    });
    add ([this, shoot]
    {
        shoot ("arrangement-tools", *getTopLevelComponent());
        actions.run ("notes.drawTool", &session->arrangement);
        actions.run ("notes.penSquare", &session->arrangement);
    });
    add ([this, shoot]
    {
        shoot ("arrangement-draw", *getTopLevelComponent());
        actions.run ("notes.penFree", &session->arrangement);   // every window's pen
        actions.run ("tool.mute", &session->arrangement);
        juce::Array<wwd::te::Clip*> some;   // every other clip silent
        for (auto* track : wwd::te::getAudioTracks (session->song.getEdit()))
            for (int i = 0; i < track->getClips().size(); i += 2)
                some.add (track->getClips()[i]);
        wwd::toggleMuted (some);
        session->selection.selectClips ({ some.getFirst() });
    });
    add ([this, shoot]
    {
        shoot ("arrangement-muted", *getTopLevelComponent());
        actions.run ("edit.undo", nullptr);
        actions.run ("tool.stretch", &session->arrangement);
        // The end of the first sound under the middle of the view, on its way to the right.
        auto& view = session->arrangement;
        const auto send = [&view] (juce::Point<int> at, juce::Point<int> down, void (juce::Component::*what) (const juce::MouseEvent&))
        {
            const auto now = juce::Time::getCurrentTime();
            (view.*what) ({ juce::Desktop::getInstance().getMainMouseSource(), at.toFloat(), juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &view, &view, now, down.toFloat(), now, 1, at != down });
        };
        session->selection.selectClips ({});
        for (juce::Point<int> at (view.getWidth() / 3, 60); at.y < view.getHeight(); at.y += 12)
        {
            send (at, at, &juce::Component::mouseDown);
            if (const auto clips = session->selection.getClips(); ! clips.isEmpty() && dynamic_cast<wwd::te::WaveAudioClip*> (clips.getFirst()) != nullptr)
                return send (at.translated (120, 0), at, &juce::Component::mouseDrag);
            send (at, at, &juce::Component::mouseUp);
        }
    });
    add ([this, shoot]
    {
        shoot ("arrangement-stretch", *getTopLevelComponent());
        const auto now = juce::Time::getCurrentTime();
        session->arrangement.mouseUp ({ juce::Desktop::getInstance().getMainMouseSource(), {}, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &session->arrangement, &session->arrangement, now, {}, now, 1, true });
        actions.run ("edit.undo", nullptr);
        const auto& tools = session->arrangement.getTools();
        tools.variantsOf (tools.items.front()).showMenuAsync ({});
        if (auto* open = juce::ModalComponentManager::getInstance()->getModalComponent (0))   // what holding the Pointer opens
        {
            shoot ("arrangement-held", *open);
            juce::PopupMenu::dismissAllActiveMenus();
        }
        actions.run ("notes.pointerTool", &session->arrangement);
        dockHost.toggleMaximised ("arrangement");
    });
    properties ("beat", session->beat, [this, editFirst] { editFirst (true); });

    group = "beat-drop";   // an audio clip over a row, then on it; a MIDI clip's sound on the next, a row filled
    const auto firstClip = [this] (bool midi) -> wwd::te::Clip*
    {
        for (auto* track : wwd::te::getAudioTracks (session->song.getEdit()))
            if (! wwd::isBeatTrack (*track))
                for (auto* clip : track->getClips())
                    if ((dynamic_cast<wwd::te::MidiClip*> (clip) != nullptr) == midi && wwd::whyNoSound (*clip).isEmpty())
                        return clip;
        return nullptr;
    };
    const auto overRow = [this, firstClip] (bool midi, int row, bool drop)
    {
        auto* clip = firstClip (midi);
        wwd::ClipDropTarget& beat = session->beat;
        if (clip == nullptr)
            return;
        int found = -1;   // the first row's top; each is as high as the next
        for (int y = 0; y < session->beat.getHeight() && found < 0; ++y)
            if (beat.clipsOver ({ clip }, { 100, y }))
                found = y;
        const juce::Point<int> at { 100, found + row * session->beat.rowHeight() + session->beat.rowHeight() / 2 };
        if (beat.clipsOver ({ clip }, at) && drop)
        {
            session->song.getEdit().getUndoManager().beginNewTransaction();
            beat.dropClips ({ clip }, at);
            beat.clipsGone();
        }
    };
    add ([this, editFirst] { editFirst (true); dockHost.showPanel ("beat"); });
    add ([overRow] { overRow (false, 1, false); });
    add ([shoot, this] { shoot ("beat-drop-over", *getTopLevelComponent()); });
    add ([overRow] { overRow (false, 1, true); });
    add ([overRow] { overRow (true, 2, true); });
    for (int i = 0; i < 4; ++i)
        add ([] {});   // the MIDI clip's sound is being written
    add ([this]
    {
        wwd::setSelectedRow (*session->selection.getTrack(), wwd::rowsOf (*session->selection.getTrack())[1]->getRowNote());
        actions.run ("beat.fill2", &session->beat);
    });
    add ([shoot, this] { shoot ("beat-drop", *getTopLevelComponent()); });

    group = "empty";   // each panel with nothing in it, and its button
    add ([this]
    {
        session->selection.editClip (nullptr);
        session->selection.selectClips ({});
        session->selection.selectTrack (wwd::addAudioTrack (session->song.getEdit()));
    });
    for (const juce::String id : { "beat", "notes", "audio", "devices" })
    {
        add ([this, id] { dockHost.showPanel (id); });
        add ([shoot, id, this] { shoot ("empty-" + id, *getTopLevelComponent()); });
    }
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
    add (resetAll);
    for (int i = 0; i < (int) workspaces.getTabs().size(); ++i)
    {
        add ([this, i] { workspaces.switchTo (i); showWorkspace(); });
        add ([this, i, shoot] { shoot ("workspace-" + workspaces.getTabs()[(size_t) i].name.toLowerCase() + "-2560x1440", *getTopLevelComponent()); });
    }
    steps->push_back ([] { juce::JUCEApplication::getInstance()->quit(); });
    runSteps (steps, 0, 1000);
}
