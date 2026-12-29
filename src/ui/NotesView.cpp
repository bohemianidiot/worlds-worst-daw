#include "NotesView.h"
#include "PenRows.h"
#include "NotesToolStrip.h"
#include "DragFeel.h"
#include "GrooveShape.h"
#include "ColourMenu.h"
#include "theme/Material.h"
#include "theme/ThemeText.h"
#include "engine/AudioEngine.h"
#include "engine/Beat.h"
#include "engine/Groove.h"
#include "engine/Mixer.h"
#include "engine/Session.h"
#include "engine/Song.h"
#include "engine/Transport.h"
#include "engine/Timeline.h"
#include "theme/Elements.h"
#include <numeric>

namespace wwd
{
NotesView::NotesView (te::Edit& e, Selection& s, SongWatcher& w, Actions& a, ToolOptions& o) : edit (e), selection (s), watcher (w), actions (a), toolOptions (o), lines (*this, a, *this)
{
    lines.element = "arrangement/notes/pitchLine";
    lines.laneWord = "line";
    lines.flatEnds = true;
    lines.selectedIn = [this] (const CurveLane& l) { return lineNote != 0 && static_cast<const NoteLane&> (l).noteId() == lineNote ? linePoints : juce::Array<int>(); };
    lines.select = [this] (const CurveLane& l, const juce::Array<int>& points)
    {
        lineNote = static_cast<const NoteLane&> (l).noteId();
        linePoints = points;
        repaint();
    };
    lines.snap = [this] (double beat, const juce::ModifierKeys&) { return snap (beat); };
    lines.snapValue = [this] (const CurveLane&, float value, const juce::ModifierKeys& mods)
    {
        return tools.lineSnaps && ! mods.isAltDown() ? NoteLane::toLane (std::round (NoteLane::semitones (value))) : value;
    };
    lines.geometryOf = [this] (const CurveLane& l)
    {
        const auto* n = findNote (static_cast<const NoteLane&> (l).noteId());
        return n != nullptr ? lineGeometry (*n) : LaneGeometry();
    };
    lines.laneMenuItems = [this] (juce::PopupMenu& menu, std::shared_ptr<const CurveLane>)
    {
        menu.addSeparator();
        actions.addTo (menu, "notes.glide", this);
    };

    const auto hasNotes = [this] { return ! span().isEmpty() || laneStack->hasSelection() || ! linePoints.isEmpty(); };
    const auto hasSource = [this] { return source != nullptr; };
    handle ("edit.delete", [this] { deleteSelection(); }, [this, hasNotes] { return hasNotes() || laneStack->isLaneSelected(); });
    handle ("edit.selectAll", [this] { selectAll(); }, hasSource);
    handle ("edit.copy", [this] { copy(); }, hasNotes);
    handle ("edit.cut", [this] { cut(); }, hasNotes);
    handle ("edit.paste", [this] { paste(); }, [this] { return source != nullptr && (! clipboard.empty() || ! controllerClipboard.empty() || laneStack->canPaste() || (lineCopied && lineNote != 0)); });
    handle ("edit.duplicate", [this] { duplicate(); }, hasNotes);
    handle ("edit.quantize", [this] { quantize(); }, hasSource);
    handle ("notes.glue", [this] { glue(); }, [this] { return selected.size() > 1; });
    handle ("notes.selectSamePitch", [this] { selectSamePitch(); }, [this] { return ! selected.empty(); });
    handle ("notes.invertSelection", [this] { invertSelection(); }, [this] { return source != nullptr && ! notes.empty(); });
    const auto hasAnyNotes = [this] { return source != nullptr && ! notes.empty(); };
    for (const auto& [tab, id] : std::initializer_list<std::pair<const char*, const char*>> {
             { "groove", "notes.adjustGroove" }, { "quantize", "notes.adjustQuantize" }, { "humanize", "notes.adjustHumanize" },
             { "velocity", "notes.adjustVelocity" }, { "length", "notes.adjustLength" }, { "transpose", "notes.adjustTranspose" },
             { "reverse", "notes.adjustReverse" }, { "mirror", "notes.adjustMirror" } })
        handle (id, [this, tab = juce::String (tab)] { openAdjustment (tab); }, hasSource);
    handle ("view.properties", [this] { showProperties (! propertiesShown()); }, hasSource, [this] { return propertiesShown(); });
    handle ("notes.resetInnerLayout", [this] { changeLayout ([] (NotesLayout& l) { l = {}; }); }, hasSource);
    handle ("notes.focusProperties", [this] { showProperties (true); portal->takeKeys(); }, hasSource);
    handle ("notes.settings", [this] { showProperties (true); portal->showSettings(); }, hasSource);
    handle ("notes.fixedLength", [this] { fixedLengthOperation(); }, hasAnyNotes);
    handle ("notes.removeOverlaps", [this] { removeOverlapsOperation(); }, hasAnyNotes);
    handle ("notes.quantizeEnds", [this] { quantizeEnds(); }, hasAnyNotes);
    handle ("notes.humanizeNow", [this] { humanizeNow(); }, hasAnyNotes);
    handle ("notes.glide", [this] { glide(); }, [this, hasAnyNotes] { return hasAnyNotes() && ! namedLanes(); });   // a drum row's next note is another sound
    handle ("notes.clearLines", [this]
    {
        clearLine();
        operateNow ([] (std::vector<Note> some) { for (auto& n : some) n.line.clear(); return some; });
    }, [this] { return hasLines(); });
    handle ("notes.mute", [this] { muteNotes(); }, hasAnyNotes);
    handle ("notes.flattenAdjustments", [this] { begin(); makeAllPermanent (*shownClip(), pass); refresh(); },
            [this] { return shownClip() != nullptr && ! layersOf (*shownClip()).empty(); });
    // The groove is the clip's (the app's handlers take selected clips).
    const auto editedClip = [this] { return shownClip(); };
    handle ("notes.shapeGroove", [this, editedClip]
    {
        showGrooveShape ([editedClip, view = juce::Component::SafePointer<NotesView> (this)] { return view != nullptr ? editedClip() : nullptr; }, { juce::Desktop::getMousePosition(), juce::Desktop::getMousePosition().translated (1, 1) });
    }, [editedClip] { return editedClip() != nullptr && ! grooveOf (*editedClip()).isOff(); });
    handle ("notes.extractGroove", [this, editedClip] { begin(); extractGroove (*editedClip(), adjustments->grooveTake()); }, hasAnyNotes);
    handle ("notes.commitGroove", [this, editedClip] { begin(); commitGroove (*editedClip(), pass); refresh(); },
            [editedClip] { return editedClip() != nullptr && ! grooveOf (*editedClip()).isOff(); });
    for (const auto& item : toolSet.items)
        handle (item.action, [this, &item] { toolSet.choose (item); }, hasSource, [this, &item] { return toolSet.get() == item.tool; });
    toolSet.onChange = [this]
    {
        if (toolSet.get() != Tool::line)
            clearLine();
        toolStrip->refresh();
        portal->refresh();   // Now shows this tool's options
    };
    handlePens (*this, toolOptions, hasSource);
    handle ("notes.alignToNotes", [this] { if (auto* s = appStorage()) s->set (settings::notesBoxToNotes, ! alignToNotes()); }, hasSource, [this] { return alignToNotes(); });
    handle ("notes.cropToClip", [this] { cropToClip(); }, hasAnyNotes);
    handle ("notes.earlyNotes", [this, editedClip]
    {
        auto* clip = editedClip();
        begin();
        setPlaysEarlyNotes (*clip, ! playsEarlyNotes (*clip));
    }, [editedClip] { return editedClip() != nullptr; }, [editedClip] { return editedClip() != nullptr && playsEarlyNotes (*editedClip()); });
    // Loop playback: play goes round the selection's span, else what the clip shows (the app's handler takes selected clips).
    const auto toLoop = [this]() -> te::TimeRange
    {
        if (source == nullptr)
            return {};
        const auto s = span();
        const auto bounds = s.isEmpty() ? source->range() : juce::Range<double> (s.start, s.end);
        const auto at = [this] (double beat) { return edit.tempoSequence.toTime (te::BeatPosition::fromBeats (beat + source->songOffset())); };
        return { at (bounds.getStart()), at (bounds.getEnd()) };
    };
    handle ("clip.loopPlayback", [this, toLoop] { toggleLoopOver (edit, toLoop()); repaint(); }, [this, hasSource]
    {
        auto* edited = dynamic_cast<ClipNotes*> (source.get());
        return hasSource() && (edited == nullptr || ! isCell (edited->getClip()));   // a cell isn't on the timeline
    }, [this, toLoop] { return loopsOver (edit, toLoop()); });
    handle ("transport.loop", [this, toLoop]   // selected notes or time, as the app's takes selected clips
    {
        auto* edited = dynamic_cast<ClipNotes*> (source.get());
        const auto off = span().isEmpty() || (edited != nullptr && isCell (edited->getClip()));
        toggleLoop (edit, off ? te::TimeRange() : toLoop());
        repaint();
    }, nullptr, [this] { return edit.getTransport().looping.get(); });
    // Loop clips here is the clip being edited's (clips.md).
    const auto looping = [this] { auto* clip = selection.getEditedClip(); return clip != nullptr && clip->canLoop() ? clip : nullptr; };
    handle ("clip.loop", [this, looping]
    {
        auto* clip = looping();
        edit.getUndoManager().beginNewTransaction();
        setLooping (*clip, ! loops (*clip));
    }, [looping] { return looping() != nullptr; }, [looping] { return looping() != nullptr && loops (*looping()); });

    setWantsKeyboardFocus (true);
    empty.button.onClick = [this] { startEditing(); };
    addAndMakeVisible (empty);
    addAndMakeVisible (gridButton);
    gridButton.setWantsKeyboardFocus (false);
    gridButton.setTooltip ("Grid: what notes snap to (the arrangement's too). Hold Alt for free. Type your own in Properties, Settings.");
    gridButton.onClick = [this] { gridMenu (edit).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (gridButton)); };
    LaneStack::Host host;
    host.toX = [this] (double beat) { return beatToX (beat); };
    host.toBeat = [this] (float x) { return xToBeat (x); };
    host.snap = [this] (double beat, const juce::ModifierKeys& mods) { return mods.isAltDown() ? beat : snap (beat); };
    host.step = [this] { return zoomStep(); };
    host.selected = [this]
    {
        selected.clear();
        clearSpan();
    };
    host.selectionChanged = [this]
    {
        if (portal == nullptr)
            return;
        adjustments->refresh();   // the notes' selection gave way to the points'
        portal->refresh();
    };
    host.relayout = [this] { resized(); repaint(); };
    host.setFolded = [this] (bool folded) { changeLayout ([folded] (NotesLayout& l) { l.fold (NotesLayout::Part::lanes, folded); }); };
    host.setHeaderWidth = [this] (int width)
    {
        // Kept as it shows, so a drag back from past the limit moves it at once.
        const auto most = ThemeLookAndFeel::theme (*this).size.notesLaneHeaderMax;
        changeLayout ([width, most] (NotesLayout& l) { l.laneHeader = std::min (width, most); });
    };
    host.gripDrag = [this] (const juce::MouseEvent& e) { dragPart (NotesLayout::Part::lanes, e); };
    host.gripDrop = [this] { dropPart (NotesLayout::Part::lanes); };
    host.stalkItems = [this] (juce::PopupMenu& menu, int kind) { addStalkItems (menu, kind); };
    host.movePlayhead = [this] (double beat, bool free)
    {
        dragPlayheadTo (beat, free);
    };
    host.beatText = [this] (double beat)
    {
        auto& tempo = edit.tempoSequence;
        const auto bb = tempo.toBarsAndBeats (tempo.toTime (te::BeatPosition::fromBeats (beat + (source != nullptr ? source->songOffset() : 0.0))));
        return juce::String (bb.bars + 1) + "." + juce::String (bb.getWholeBeats() + 1);
    };
    host.toolPointer = [this] (Tool t) { return toolSet.pointerOf (t); };
    laneStack = std::make_unique<LaneStack> (*this, actions, *this, toolOptions, std::move (host));
    NoteAdjustments::Host panelHost;
    panelHost.targets = [this] { return targets(); };
    panelHost.selection = [this] { return selected; };
    panelHost.notesChanged = [this]
    {
        drag = Drag::none;
        refresh();
    };
    panelHost.light = [this] (const std::set<NoteId>& some)
    {
        if (std::exchange (litNotes, some) != some)
            repaint();
    };
    panelHost.now = [this]() -> std::optional<NoteMoment>
    {
        auto* clip = shownClip();
        if (clip == nullptr)
            return {};
        auto beat = playheadBeat();
        if (const auto loop = source->loop(); keepsOwnTime (*clip) && clip->isLooping() && beat > loop.getStart())
            beat = loop.getStart() + std::fmod (beat - loop.getStart(), loop.getLength());   // every pass alike
        return ClipMoments (*clip).at (beat, 0, 60, defaultVelocity);
    };
    panelHost.place = [this] { return notePlace(); };
    panelHost.clip = [this] { return shownClip(); };
    panelHost.pass = [this] { return pass; };
    panelHost.actsOn = [this]
    {
        const auto n = selected.size();
        return n == 0 ? juce::String ("whole clip") : n == 1 ? juce::String ("1 note") : juce::String ((int) n) + " notes";
    };
    adjustments = std::make_unique<NoteAdjustments> (edit, actions, *this, std::move (panelHost), appStorage());
    portal = std::make_unique<Portal> (describePortal(), appStorage());
    if (auto* storage = appStorage())
    {
        followWatcher = std::make_unique<SettingsWatcher> (*storage, std::vector<const SettingInfo*> { &settings::notesFollow }, [this] { followHeld = false; });
        settingsWatcher = std::make_unique<SettingsWatcher> (*storage, std::vector<const SettingInfo*> {
            &settings::notesOtherClips, &settings::notesOtherStrength, &settings::notesOtherFrom, &settings::notesFollow, &settings::notesVelocityStrength, &settings::notesWritten,
            &settings::notesHearKeys, &settings::notesBoxToNotes, &settings::notesBendSnap, &settings::notesVelocityLane, &settings::notesDataLanes, &settings::notesTallestLane }, [this]
        {
            refresh();
            resized();
            repaint();
            actions.onRun();   // menus' ticks
        });
    }
    portal->onPlaceChanged = [this]
    {
        changeLayout ([place = portal->getPlace(), wasFolded = now.propertiesFolded] (NotesLayout& l)
        {
            l.properties = place.left ? DockSide::left : DockSide::right;
            if (place.folded != wasFolded || place.width != l.propertiesWidth)
                l.fold (NotesLayout::Part::properties, place.folded);
            l.propertiesWidth = place.width;
        });
    };
    portal->onGripDrag = [this] (const juce::MouseEvent& e) { dragPart (NotesLayout::Part::properties, e); };
    portal->onGripDrop = [this] { dropPart (NotesLayout::Part::properties); };
    adjustments->onChanged = [this] { portal->refresh(); };
    adjustments->onTabsChanged = [this] { portal->setTabs (adjustments->tabs()); };
    addChildComponent (*portal);
    toolStrip = std::make_unique<ToolStrip> (*this);
    addChildComponent (*toolStrip);
    addChildComponent (dock);

    watcher.add (*this);
    selection.addChangeListener (this);
    toolOptions.addChangeListener (this);
    showSource();
    refresh();
}

NotesView::~NotesView()
{
    selection.removeChangeListener (this);
    toolOptions.removeChangeListener (this);
    watcher.remove (*this);
}

void NotesView::changeListenerCallback (juce::ChangeBroadcaster* changed)
{
    if (changed != &toolOptions)
        return showSource();
    portal->refresh();
    actions.onRun();   // menus' ticks
    repaint();
}

//==============================================================================
// What it shows

te::MidiClip* NotesView::clipToOpen() const
{
    for (auto* c : selection.getClips())
        if (auto* midi = dynamic_cast<te::MidiClip*> (c))
            return midi;
    auto* track = dynamic_cast<te::AudioTrack*> (selection.getTrack());
    if (track == nullptr || ! takesNewClips (*track))
        return nullptr;
    const auto bar = newClipRange (edit, edit.getTransport().getPosition());
    for (auto* c : track->getClips())
        if (auto* midi = dynamic_cast<te::MidiClip*> (c); midi != nullptr && midi->getEditTimeRange().overlaps (bar))
            return midi;
    return nullptr;
}

void NotesView::refreshEmpty()
{
    if (source != nullptr)
        return;
    auto* track = selection.getTrack();
    const auto* clip = clipToOpen();
    empty.set ("No clip open",   // DRAFT wording
               clip != nullptr ? "Edit " + clip->getName()
               : track != nullptr && takesNewClips (*track) ? "New clip on " + track->getName() : juce::String ("New MIDI track"));
}

void NotesView::startEditing()
{
    if (auto* clip = clipToOpen())
        return selection.editClip (clip);
    if (auto* track = selection.getTrack(); track != nullptr && takesNewClips (*track))
        edit.getUndoManager().beginNewTransaction();
    else
        actions.run ("track.newMidi", this);   // selects it; the clip joins its undo step
    if (auto* track = dynamic_cast<te::AudioTrack*> (selection.getTrack()); track != nullptr && takesNewClips (*track))
        if (auto* clip = addClip (*track, newClipRange (edit, edit.getTransport().getPosition())))
        {
            selection.selectClips ({ clip });
            selection.editClip (clip);
        }
}

void NotesView::showSource()
{
    refreshEmpty();
    // The clip being edited (clips.md): set by double-click or Edit, never by selecting. A beat clip shows its rows.
    std::unique_ptr<NoteSource> next;
    juce::String key;
    if (auto* c = selection.getEditedClip())
    {
        if (auto* midi = dynamic_cast<te::MidiClip*> (c))
        {
            next = std::make_unique<ClipNotes> (*midi);
            key = "clip " + midi->itemID.toString();
        }
    }

    if (key == shownKey)
        return;
    shownKey = key;
    pass = 0;
    source = std::move (next);
    selected.clear();
    clearSpan();
    drag = Drag::none;
    lastLength = 0.0;
    laneStack->show (shownClip(), namedLanes());
    refresh();
    zoomToFit();
    if (auto* panel = findParentComponentOfClass<Panel>())
        panel->repaint();   // its header's Properties button comes and goes with the clip
}

void NotesView::refresh()
{
    notes = source != nullptr ? source->notes() : std::vector<Note>();
    std::erase_if (selected, [this] (NoteId id)
    {
        return std::none_of (notes.begin(), notes.end(), [id] (const Note& n) { return n.id == id; });
    });
    auto* clip = shownClip();
    passes = clip != nullptr && passesDiffer (*clip) ? passesOf (*clip) : 1;
    pass = std::min (pass, passes - 1);
    stage();
    if (const auto* n = findNote (lineNote))
        linePoints.removeIf ([count = (int) n->adjusted.line.size()] (int i) { return i >= count; });
    else
        clearLine();
    findRows();
    findGhosts();
    gridButton.setButtonText (gridName (gridOf (edit)));
    empty.setVisible (source == nullptr);
    refreshEmpty();
    gridButton.setVisible (source != nullptr);
    toolStrip->setVisible (source != nullptr);
    toolStrip->refresh();
    laneStack->refresh();
    adjustments->refresh();
    if (portal != nullptr)
    {
        portal->setVisible (source != nullptr && layout.propertiesShown);
        portal->refresh();
    }
    resized();   // the lanes shown may have changed the stack's height
    repaint();
}

void NotesView::findGhosts()
{
    ghosts.clear();
    auto* own = setting (settings::notesOtherClips) ? shownClip() : nullptr;
    const auto onBeatTrack = [] (te::Track* t) { return t != nullptr && isBeatTrack (*t); };   // drum notes aren't pitches
    if (own == nullptr || onBeatTrack (own->getTrack()))
        return;
    const auto picked = notesSettingsOf (edit).otherClipsFrom;
    const auto shows = [&, from = setting (settings::notesOtherFrom)] (te::Track& track)
    {
        switch (from)
        {
            case OtherClips::thisTrack:  return &track == own->getTrack();
            case OtherClips::picked:     return std::find (picked.begin(), picked.end(), track.itemID) != picked.end();
            case OtherClips::everyTrack: break;
        }
        return true;
    };
    for (auto* track : te::getAudioTracks (edit))
        for (auto* c : track->getClips())
        {
            auto* midi = dynamic_cast<te::MidiClip*> (c);
            if (midi == nullptr || midi == own || onBeatTrack (track) || ! shows (*track))
                continue;
            for (const auto& played : playedNotes (*midi))   // what plays, a loop's repeats included
                ghosts.push_back ({ { 0, played.start - source->songOffset(), played.end - played.start, played.pitch, played.velocity },
                                    colourIndex (*midi), ownColour (*midi) >= 0 || hasPickedColour (*track) });
        }
}

int NotesView::rootKey() const
{
    SamplerPlugin* sampler = nullptr;
    if (auto* track = source != nullptr && ! namedLanes() ? source->track() : nullptr)
        sampler = track->pluginList.findFirstPluginOfType<SamplerPlugin>();
    return sampler != nullptr ? juce::roundToInt (sampler->rootKey->getCurrentValue()) : -1;
}

void NotesView::showBeats (juce::Range<double> beats)
{
    viewStart = beats.getStart();
    pixelsPerBeat = gridArea().getWidth() / beats.getLength();
    repaint();
}

void NotesView::zoomToFit()
{
    if (source == nullptr || gridArea().isEmpty())
        return;
    const auto shown = source->range();
    showBeats (shown.withLength (std::max (4.0, shown.getLength())));

    // Centre on the notes, or on C3-C5 when there are none.
    int low = 48, high = 72;
    if (! notes.empty())
    {
        low = 127;
        high = 0;
        for (const auto& n : notes)
        {
            low = std::min (low, n.pitch);
            high = std::max (high, n.pitch);
        }
    }
    scrollY = namedLanes() ? 0   // a beat clip: from its top row, as the Beat view lists them
                           : (int) pitchToY ((low + high + 1) / 2) + scrollY - gridArea().getCentreY();
    clampScroll();
    repaint();
}

//==============================================================================
// Geometry

NotesView::Areas NotesView::areasFor (const NotesLayout& l) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    Areas a;
    if (source == nullptr)
        return a;
    const auto outer = l.areas (getLocalBounds(), l.toolsFolded ? t.space.m : t.size.notesToolbar, portal->widthIn (getWidth(), l.propertiesFolded));
    a.tools = outer.tools;
    a.properties = outer.properties;
    a.edit = outer.edit;
    // One column holds the lanes' headers and the keys (a beat clip's row names): as wide as it was dragged, or as the
    // lanes' titles need, but the notes keep most of a narrow panel.
    const auto least = namedLanes() ? t.size.beatRowName : t.size.notesKeys;
    const auto column = juce::jlimit (least, std::max (least, std::min (t.size.notesLaneHeaderMax, a.edit.getWidth() / 3)), l.laneHeader > 0 ? l.laneHeader : laneStack->fittingHeaderWidth());
    auto under = a.edit;
    a.ruler = under.removeFromTop (t.size.ruler);
    a.corner = a.ruler.removeFromLeft (column);
    const auto body = l.body (under, laneStack->heightFor (getHeight(), l.lanesFolded));
    a.lanes = body.lanes;
    a.grid = body.notes;
    a.keys = a.grid.removeFromLeft (column);
    return a;
}

void NotesView::setInnerLayout (const juce::String& text)
{
    dock.cancel();   // a part being dragged was the last layout's
    const auto next = NotesLayout::fromString (text);
    if (next == layout)
        return;
    layout = next;
    applyLayout();
}

void NotesView::changeLayout (const std::function<void (NotesLayout&)>& change)
{
    const auto before = layout;
    change (layout);
    if (layout == before)
        return;
    applyLayout();
    if (onInnerLayoutChanged != nullptr)
        onInnerLayoutChanged();
}

void NotesView::showNow()
{
    const auto foldedTools = std::exchange (shownToolsFolded, now.toolsFolded) != now.toolsFolded;
    portal->setPlace ({ now.properties == DockSide::left, now.propertiesFolded, now.propertiesWidth });
    laneStack->setFolded (now.lanesFolded);
    if (foldedTools)
    {
        toolStrip->resized();
        toolStrip->repaint();
    }
}

void NotesView::applyLayout()
{
    portal->setVisible (source != nullptr && layout.propertiesShown);
    resized();
    toolStrip->resized();   // its side or fold may change without its size
    toolStrip->repaint();
    repaint();
}

void NotesView::dragPart (NotesLayout::Part part, const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    dock.drag (e, [this, part]
    {
        grabKeyboardFocus();   // Esc cancels
        std::vector<InnerDock::Place> places;
        for (const auto side : { DockSide::top, DockSide::left, DockSide::right, DockSide::bottom })
        {
            if (! NotesLayout::canTake (part, side))
                continue;
            auto there = now;
            there.dock (part, side);
            const auto a = areasFor (there);
            if (part == NotesLayout::Part::lanes)
                places.push_back ({ side, a.lanes, side == DockSide::top ? "Lanes over the notes" : "Lanes under the notes" });
            else
                places.push_back ({ side, part == NotesLayout::Part::tools ? a.tools : a.properties,
                                    juce::String (part == NotesLayout::Part::tools ? "Tools " : "Properties ")
                                        + (side == DockSide::top ? "along the top" : side == DockSide::left ? "down the left" : "down the right") });
        }
        return places;
    });
}

void NotesView::dropPart (NotesLayout::Part part)
{
    if (const auto side = dock.drop())
        changeLayout ([part, side] (NotesLayout& l) { l.dock (part, *side); });
}

void NotesView::showProperties (bool show)
{
    changeLayout ([show] (NotesLayout& l)
    {
        l.propertiesShown = show;
        if (show)   // a folded strip too
            l.fold (NotesLayout::Part::properties, false);
    });
    actions.onRun();   // menus' ticks
    refresh();
    if (auto* panel = findParentComponentOfClass<Panel>())
        panel->repaint();   // its header's Properties button
}

void NotesView::openAdjustment (const juce::String& tab)
{
    if (! propertiesShown())
        showProperties (true);
    portal->openTab (tab);
}

void NotesView::begin()
{
    edit.getUndoManager().beginNewTransaction();
}

juce::Rectangle<float> NotesView::braceArea() const
{
    const auto loop = source != nullptr ? source->loop() : juce::Range<double>();
    if (loop.isEmpty())
        return {};
    const auto ruler = rulerArea().toFloat();
    return juce::Rectangle<float>::leftTopRightBottom (beatToX (loop.getStart()), ruler.getCentreY(), beatToX (loop.getEnd()), ruler.getBottom())
               .getIntersection (ruler);
}

NotesView::Drag NotesView::braceDragAt (juce::Point<int> p) const
{
    const auto brace = braceArea();
    const auto ruler = rulerArea().toFloat();
    if (brace.isEmpty() || (float) p.y < brace.getY() || ! ruler.contains (p.toFloat()))
        return Drag::none;
    const auto grab = (float) ThemeLookAndFeel::theme (*this).size.edgeGrab;
    const auto loop = source->loop();
    if (std::abs ((float) p.x - beatToX (loop.getEnd())) <= grab)
        return Drag::loopEnd;
    if (std::abs ((float) p.x - beatToX (loop.getStart())) <= grab)
        return Drag::loopStart;
    return brace.contains (p.toFloat()) ? Drag::loopMove : Drag::none;
}

AppPropertyStorage* NotesView::appStorage() const
{
    return AppPropertyStorage::of (edit.engine);
}

te::MidiClip* NotesView::shownClip() const
{
    auto* c = dynamic_cast<ClipNotes*> (source.get());
    return c != nullptr ? &c->getClip() : nullptr;
}

int NotesView::rowHeight() const
{
    const auto& size = ThemeLookAndFeel::theme (*this).size;
    return std::max (4, juce::roundToInt ((namedLanes() ? size.beatRow : size.notesRow) * rowZoom));   // a beat clip's lanes: the Beat view's rows
}

float NotesView::beatToX (double beat) const { return (float) (gridArea().getX() + (beat - viewStart) * pixelsPerBeat); }

double NotesView::xToBeat (float x) const    { return viewStart + (x - (float) gridArea().getX()) / pixelsPerBeat; }

int NotesView::lowestPitch() const  { return source != nullptr ? source->pitches().getStart() : 0; }

int NotesView::highestPitch() const { return source != nullptr ? source->pitches().getEnd() - 1 : 127; }

bool NotesView::namedLanes() const  { return source != nullptr && source->laneName (lowestPitch()).isNotEmpty(); }

juce::String NotesView::rowName (int pitch) const { return namedLanes() ? source->laneName (pitch) : pitchName (pitch); }

float NotesView::pitchToY (int pitch) const  { return (float) (gridArea().getY() + rowIndex (pitch) * rowHeight() - scrollY); }

int NotesView::yToPitch (int y) const
{
    const auto row = (int) std::floor ((double) (y - gridArea().getY() + scrollY) / rowHeight());
    return rows.empty() ? lowestPitch() : rows[(size_t) juce::jlimit (0, (int) rows.size() - 1, row)];
}

void NotesView::findRows()
{
    const auto before = std::exchange (rows, {});
    if (source == nullptr)
        return;
    const auto settings = notesSettingsOf (edit);
    const auto folds = settings.foldToScale && settings.scale >= 0 && ! namedLanes();
    std::set<int> held;
    for (const auto& s : stages)
        held.insert ({ s.written.pitch, s.adjusted.pitch, s.playing.pitch });
    for (int pitch = highestPitch(); pitch >= lowestPitch(); --pitch)
        if (! folds || held.contains (pitch) || inScale (pitch, settings.scaleRoot, settings.scale))
            rows.push_back (pitch);
    if (before.empty() || before == rows)
        return;
    // Rows came or went (the fold, a note on a new one): the pitch in the middle of the view stays there.
    const auto middle = juce::jlimit (0, (int) before.size() - 1, (scrollY + gridArea().getHeight() / 2) / rowHeight());
    scrollY += (rowIndex (before[(size_t) middle]) - middle) * rowHeight();
    clampScroll();
}

int NotesView::rowIndex (int pitch) const
{
    return (int) (std::lower_bound (rows.begin(), rows.end(), pitch, std::greater<>()) - rows.begin());
}

bool NotesView::hasRow (int pitch) const
{
    return std::binary_search (rows.begin(), rows.end(), pitch, std::greater<>());
}

int NotesView::onScale (int pitch, int towards) const
{
    const auto settings = notesSettingsOf (edit);
    return settings.drawInScale && ! namedLanes() ? fitToScale (pitch, settings.scaleRoot, settings.scale, towards) : pitch;
}

std::vector<Note> NotesView::onScale (std::vector<Note> some, int towards) const
{
    for (auto& n : some)
        n.pitch = onScale (n.pitch, towards);
    return some;
}

juce::Rectangle<float> NotesView::noteBounds (const Note& n) const
{
    const auto x = beatToX (n.start);
    const auto h = (float) rowHeight();
    const auto row = juce::Rectangle<float> (x, pitchToY (n.pitch), std::max (2.0f, beatToX (n.start + n.length) - x), h);
    // On its way over a pitch folded away: half as tall, on the line between the rows either side.
    return hasRow (n.pitch) ? row : row.withHeight (h / 2).translated (0.0f, -h / 4);
}

void NotesView::clampScroll()
{
    const auto total = (int) rows.size() * rowHeight();
    scrollY = juce::jlimit (0, std::max (0, total - gridArea().getHeight()), scrollY);
}

double NotesView::gridStep() const
{
    const auto free = source != nullptr && juce::ModifierKeys::getCurrentModifiersRealtime().isAltDown();
    return free ? 0.0 : zoomStep();
}

double NotesView::zoomStep() const   { return gridOf (edit).snap ? valueStep() : 0.0; }

double NotesView::valueStep() const
{
    auto grid = gridOf (edit);
    grid.snap = true;
    auto& tempo = edit.tempoSequence;
    const auto at = tempo.toTime (te::BeatPosition::fromBeats (viewStart + (source != nullptr ? source->songOffset() : 0.0)));
    const auto pixelsPerSecond = pixelsPerBeat * tempo.getBeatsPerSecondAt (at);
    return gridBeats (grid, tempo, at, pixelsPerSecond, ThemeLookAndFeel::theme (*this).size.gridStep);
}

double NotesView::snapTo (double beat, double step, bool floor) const
{
    if (step <= 0.0 || source == nullptr)
        return beat;
    // The song's grid, counted from each bar's start (Grid.h), so a clip starting off the grid still snaps to it.
    const auto offset = source->songOffset();
    return snapBeat (edit.tempoSequence, beat + offset, step, floor) - offset;
}

double NotesView::minLength() const
{
    const auto step = gridStep();
    return step > 0.0 ? step : 1.0 / 16.0;   // 1/64 note with the grid off
}

//==============================================================================
// Notes

void NotesView::stage()
{
    auto* clip = shownClip();
    stages = clip != nullptr ? stagesOf (*clip, pass, preview, adding) : std::vector<NoteStages>();
    repeats.clear();
}

const std::vector<NoteStages>& NotesView::stagesIn (int other) const
{
    if (passes < 2 || other == pass)
        return stages;
    const auto [it, isNew] = repeats.try_emplace (other);
    if (isNew)
        it->second = stagesOf (*shownClip(), other, preview, adding);
    return it->second;
}

void NotesView::followPass()
{
    // Notes never move while you're at them; the pass catches up once the mouse has left and nothing is selected.
    const auto p = getMouseXYRelative();
    // An open menu may be about them, and what's chosen in it runs a moment after it closes.
    sinceMenu = juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0 ? 0 : std::min (sinceMenu + 1, menuFrames);
    if (passes < 2 || sinceMenu < menuFrames || drag != Drag::none || ! selected.empty()
        || (isMouseOver() && (gridArea().contains (p) || laneStack->stalkLaneAt (p).has_value())))
        return;
    auto now = 0;
    if (const auto beat = playheadBeat(); edit.getTransport().isPlaying() && source->range().contains (beat))
        now = juce::jlimit (0, passes - 1, (int) std::floor ((beat - source->loop().getStart()) / source->loop().getLength()));
    if (now == pass)
        return;
    repeats.insert_or_assign (pass, std::move (stages));   // nothing has changed but which one is shown
    stages = stagesIn (now);
    pass = now;
    findRows();
    portal->refresh();
    repaint();
}

const NoteStages* NotesView::noteAt (juce::Point<int> p, Drag& mode) const
{
    const auto edge = (float) ThemeLookAndFeel::theme (*this).size.edgeGrab;
    // The top-most (last drawn) first.
    for (auto it = stages.rbegin(); it != stages.rend(); ++it)
    {
        const auto r = noteBounds (it->playing);
        if (! r.contains (p.toFloat()))
            continue;
        const auto grab = std::min (edge, r.getWidth() / 3);
        mode = (float) p.x >= r.getRight() - grab ? Drag::resizeEnd
             : (float) p.x <= r.getX() + grab ? Drag::resizeStart : Drag::move;
        return &*it;
    }
    return nullptr;
}

std::vector<Note> NotesView::selectedNotes() const
{
    std::vector<Note> list;
    for (const auto& n : notes)
        if (selected.contains (n.id))
            list.push_back (n);
    return list;
}

std::vector<NoteStages> NotesView::selectedStages() const
{
    std::vector<NoteStages> list;
    for (const auto& s : stages)
        if (selected.contains (s.adjusted.id))
            list.push_back (s);
    return list;
}

std::vector<Note> NotesView::writtenOf (const std::vector<NoteStages>& some)
{
    std::vector<Note> list;
    for (const auto& s : some)
        list.push_back (s.written);
    return list;
}

juce::String NotesView::playsText (const NoteStages& s) const
{
    juce::StringArray parts;
    if (s.playing.pitch != s.written.pitch)
        parts.add (rowName (s.playing.pitch));
    const auto place = [this] (const Note& n) { return positionText (edit, source->songOffset() + n.start); };
    if (const auto at = place (s.playing); at != place (s.written))
        parts.add (at);
    if (std::abs (s.playing.length - s.written.length) > 1.0e-6)
        parts.add (lengthText (edit, source->songOffset() + s.playing.start, s.playing.length) + " long");
    if (s.playing.velocity != s.written.velocity)
        parts.add ("velocity " + juce::String (s.playing.velocity));
    return parts.isEmpty() ? juce::String() : "plays " + parts.joinIntoString (", ");
}

void NotesView::audition (int pitch, int velocity)
{
    if (source != nullptr)
        source->audition (pitch, velocity);
    lastAuditioned = pitch;
}

void NotesView::hearKey (int pitch)
{
    if (setting (settings::notesHearKeys))
        audition (pitch);
    lastAuditioned = pitch;   // it lights either way
}

//==============================================================================
// Layout and painting

void NotesView::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    now = layout.withRoom (getLocalBounds(), [this] (const NotesLayout& l) { const auto a = areasFor (l); return a.keys.getUnion (a.grid); });
    showNow();
    areas = areasFor (now);
    gridButton.setBounds (areas.corner.reduced (t.space.xxs));
    toolStrip->setBounds (areas.tools);
    portal->setBounds (areas.properties);
    laneStack->setBounds (areas.lanes, areas.keys.getWidth(), layout.lanes == DockSide::top);
    dock.setBounds (getLocalBounds());
    empty.setBounds (getLocalBounds());
    if (pixelsPerBeat <= 0.0)
        zoomToFit();
    clampScroll();
}

void NotesView::lookAndFeelChanged()
{
    resized();
    repaint();
}

void NotesView::followPlayhead (double beat)
{
    const auto playing = edit.getTransport().isPlaying();
    if (playing && ! wasPlaying)
        followHeld = false;
    wasPlaying = playing;
    const auto follow = playing && ! followHeld ? setting (settings::notesFollow) : FollowPlayhead::off;
    if (follow == FollowPlayhead::off || drag != Drag::none || laneStack->isDragging()
        || ! source->range().contains (beat) || pixelsPerBeat <= 0.0)
        return;
    const auto shown = gridArea().getWidth() / pixelsPerBeat;
    auto start = viewStart;
    if (beat < viewStart || beat >= viewStart + shown)
        start = beat;
    else if (follow == FollowPlayhead::smooth)
        start = std::max (viewStart, beat - shown / 2.0);   // it crosses to the middle, then the notes move under it
    if (start == viewStart)
        return;
    viewStart = start;
    repaint();
}

void NotesView::updatePlayhead()
{
    if (const auto recording = edit.getTransport().isRecording(); recording != wasRecording)
    {
        wasRecording = recording;
        portal->refresh();   // Now's Recording block comes and goes
    }
    float x = -1.0f;
    if (source != nullptr)
    {
        // A cell of the Session grid has a playhead of its own, there while it plays (session.md).
        auto* edited = dynamic_cast<ClipNotes*> (source.get());
        const auto at = edited != nullptr ? playheadIn (edited->getClip()) : edit.tempoSequence.toBeats (edit.getTransport().getPosition());
        if (at.has_value())
        {
            const auto beat = at->inBeats() - source->songOffset();
            followPlayhead (beat);
            x = beatToX (beat);
        }
        if (x < (float) gridArea().getX() || x > (float) gridArea().getRight())
            x = -1.0f;
    }
    else
        refreshEmpty();   // what its button would open goes by the playhead
    if (std::abs (x - playheadX) >= 0.5f)
    {
        // The line and the flag on the ruler, where they were and where they are.
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto reach = t.space.s + juce::roundToInt (t.partsOf ("arrangement/playhead").playhead.width) + 2;
        for (const auto at : { playheadX, x })
            if (at >= 0.0f)
                repaint (juce::roundToInt (at) - reach, 0, 2 * reach, getHeight());
        playheadX = x;
    }
}

void NotesView::showMenu()
{
    // What can be done to the notes; how the panel behaves is in Properties (properties-portal.md).
    juce::PopupMenu menu;
    for (const auto* id : { "edit.cut", "edit.copy", "edit.paste", "edit.duplicate", "edit.delete" })
        actions.addTo (menu, id, this);
    menu.addSeparator();
    for (const auto* id : { "edit.quantize", "notes.mute", "notes.glue", "notes.glide", "notes.clearLines" })
        actions.addTo (menu, id, this);
    juce::PopupMenu adjust;
    for (const auto* id : { "notes.adjustGroove", "notes.adjustQuantize", "notes.adjustHumanize", "notes.adjustVelocity", "notes.adjustLength",
                            "notes.adjustTranspose", "notes.adjustReverse", "notes.adjustMirror" })
        actions.addTo (adjust, id, this);
    adjust.addSeparator();
    for (const auto* id : { "notes.fixedLength", "notes.removeOverlaps", "notes.quantizeEnds" })
        actions.addTo (adjust, id, this);
    actions.addTo (adjust, "notes.humanizeNow", this);
    adjust.addSeparator();
    actions.addTo (adjust, "notes.extractGroove", this);
    actions.addTo (adjust, "notes.commitGroove", this);
    menu.addSubMenu ("Adjust", adjust);
    juce::PopupMenu select;
    for (const auto* id : { "edit.selectAll", "notes.selectSamePitch", "notes.invertSelection" })
        actions.addTo (select, id, this);
    menu.addSubMenu ("Select", select);
    menu.addSeparator();
    actions.addTo (menu, "clip.loopPlayback", this);
    actions.addTo (menu, "notes.alignToNotes", this);
    menu.addSeparator();
    actions.addTo (menu, "notes.settings", this);
    styleMenu::show (std::move (menu));
}

void NotesView::addPanelMenu (juce::PopupMenu& menu)
{
    actions.addTo (menu, "view.properties", this);
    actions.addTo (menu, "notes.focusProperties", this);
    actions.addTo (menu, "notes.resetInnerLayout", this);   // the rest of the header's menu is about the panel itself
}

int NotesView::litPitch() const
{
    switch (drag)
    {
        case Drag::draw: case Drag::move: case Drag::resizeEnd: case Drag::resizeStart:
            if (const auto* n = findNote (anchor.id))   // where the note is being dragged to
                return n->playing.pitch;
            return anchor.pitch;
        case Drag::keys: case Drag::paint:
            return lastAuditioned;
        default:
            return -1;
    }
}

bool NotesView::playheadAt (juce::Point<int> p) const
{
    if (source == nullptr || playheadX < 0.0f)
        return false;
    const auto grab = (float) ThemeLookAndFeel::theme (*this).size.edgeGrab;
    if (std::abs ((float) p.x - playheadX) > grab)
        return false;
    return rulerArea().contains (p) && clipEdgeAt (p) == Drag::none;   // only the ruler's handle drags it (playtest 3); the clip's own edges keep the ruler's upper half where they sit
}

double NotesView::playheadBeat() const
{
    auto* edited = dynamic_cast<ClipNotes*> (source.get());
    if (edited == nullptr || ! isCell (edited->getClip()))
        return edit.tempoSequence.toBeats (edit.getTransport().getPosition()).inBeats() - source->songOffset();
    const auto at = playheadIn (edited->getClip());   // stopped, a cell's playhead is its start
    return at.has_value() ? at->inBeats() - source->songOffset() : source->range().getStart();
}

void NotesView::dragPlayheadTo (double beat, bool free)
{
    if (source == nullptr)
        return;
    if (auto* edited = dynamic_cast<ClipNotes*> (source.get()); edited != nullptr && isCell (edited->getClip()))
        return;   // it isn't on the timeline
    auto at = std::max (0.0, free || ! setting (settings::playheadSnaps) ? beat : snap (beat));
    // Magnets: the clip's start and bar 1 pull the playhead in when it is close, so getting there needs no aim.
    const auto pull = (double) ThemeLookAndFeel::theme (*this).size.edgeGrab / std::max (1.0f, beatToX (1.0) - beatToX (0.0));
    for (const auto target : { source->range().getStart(), -source->songOffset() })
        if (std::abs (at - target) <= pull)
            at = target;
    movePlayhead (edit, edit.tempoSequence.toTime (te::BeatPosition::fromBeats (std::max (0.0, at + source->songOffset()))));
}

NotesView::Drag NotesView::clipEdgeAt (juce::Point<int> p) const
{
    auto* edited = dynamic_cast<ClipNotes*> (source.get());
    const auto ruler = rulerArea().toFloat();
    const auto brace = braceArea();
    // The ruler's upper half (above the brace when one shows): its lower half keeps time selections from the clip's start.
    const auto top = ruler.withHeight (brace.isEmpty() ? ruler.getHeight() / 2.0f : std::min (ruler.getHeight() / 2.0f, brace.getY() - ruler.getY()));
    if (edited == nullptr || ! top.contains (p.toFloat()))
        return Drag::none;
    const auto grab = (float) ThemeLookAndFeel::theme (*this).size.edgeGrab;
    const auto shown = source->range();
    if (std::abs ((float) p.x - beatToX (shown.getEnd())) <= grab)
        return Drag::clipEnd;
    if (std::abs ((float) p.x - beatToX (shown.getStart())) <= grab && ! loops (edited->getClip()))   // a loop's start is the brace's
        return Drag::clipStart;
    return Drag::none;
}
} // namespace wwd
