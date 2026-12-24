#include "NotesView.h"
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
namespace
{
struct ToolInfo { NotesView::Tool tool; const char* action; };
const ToolInfo toolList[] = {
    { NotesView::Tool::pointer, "notes.pointerTool" }, { NotesView::Tool::draw, "notes.drawTool" },
    { NotesView::Tool::split, "notes.splitTool" },     { NotesView::Tool::erase, "notes.eraseTool" },
    { NotesView::Tool::line, "notes.lineTool" },
};

/** A tool's button. A tool with variants opens them on a press held 400 ms (Adobe's tool groups; DRAFT time) and shows
    a small mark in its corner that says so; one without has no mark. A right-click never opens variants. */
class ToolButton final : public juce::TextButton, private juce::Timer
{
public:
    explicit ToolButton (NotesView::Tool t) : tool (t) { setWantsKeyboardFocus (false); }

    std::function<void()> onVariants;
    /** True once, after a held press opened the menu: the click that ends it changes nothing. */
    bool takeHeld() { return std::exchange (held, false); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        held = false;
        if (e.mods.isPopupMenu())   // a right-click never switches the tool or opens variants
            return;
        if (onVariants != nullptr)
            startTimer (400);
        juce::TextButton::mouseDown (e);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        stopTimer();
        if (e.mods.isPopupMenu())
            return;
        juce::TextButton::mouseUp (e);
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto on = getToggleState();
        getLookAndFeel().drawButtonBackground (g, *this, findColour (on ? buttonOnColourId : buttonColourId), highlighted, down);
        const auto area = getLocalBounds().toFloat().reduced ((float) t.space.xs);
        const auto side = std::min (area.getWidth(), area.getHeight());
        auto icon = toolIcon (tool);
        icon.applyTransform (juce::AffineTransform::scale (side).translated (area.getCentreX() - side / 2, area.getCentreY() - side / 2));
        g.setColour (ThemeLookAndFeel::buttonInk (*this, down));
        g.strokePath (icon, juce::PathStrokeType ((float) t.line * 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (onVariants != nullptr)   // the variants mark: a small triangle in the bottom-right corner, in the icon's colour
        {
            const auto r = getLocalBounds().toFloat().reduced ((float) t.space.xxs);
            const auto m = (float) t.space.xs + (float) t.line;
            juce::Path mark;
            mark.addTriangle (r.getRight(), r.getBottom() - m, r.getRight(), r.getBottom(), r.getRight() - m, r.getBottom());
            g.fillPath (mark);
        }
    }

    const NotesView::Tool tool;

private:
    bool held = false;

    void timerCallback() override
    {
        stopTimer();
        if (isDown() && onVariants != nullptr)
        {
            held = true;
            onVariants();
        }
    }
};
} // namespace

/** The tool row (midi-tools.md, properties-portal.md "The Notes panel's inner layout"): its grip, a button per tool, the
    current one lit, and what's open. Along the top, or stood on its side as a column. Drag it to dock it elsewhere in the
    panel; double-click folds it to its grip. The tools' options are in Properties. */
class NotesView::ToolRow final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ToolRow (NotesView& v) : view (v)
    {
        tagElement (*this, "arrangement/notes/tools");
        for (const auto& info : toolList)
        {
            auto* b = buttons.add (new ToolButton (info.tool));
            b->onClick = [this, b, t = info.tool] { if (! b->takeHeld()) view.setTool (t); };
            addAndMakeVisible (b);
        }
        refresh();
    }

    void refresh()
    {
        for (int i = 0; i < buttons.size(); ++i)
        {
            const auto* info = findAction (toolList[i].action);
            const auto key = view.actions.shortcutOf != nullptr ? view.actions.shortcutOf (info->id) : juce::String();
            buttons[i]->setToggleState (view.tool == toolList[i].tool, juce::dontSendNotification);
            buttons[i]->setTooltip (info->name + (key.isNotEmpty() ? "  (" + key + "; hold the key to borrow)" : juce::String()) + ". " + info->description
                                    + ". Its options are in Properties." + (buttons[i]->onVariants != nullptr ? " Hold for more tools." : juce::String()));
        }
        repaint();
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto folded = view.layout.toolsFolded, column = isColumn();
        setTooltip (folded ? "The tools, folded: click to open them, or drag them to another side."
                           : "Drag to put the tools along the top or down a side; double-click folds them to this grip.");
        auto area = getLocalBounds().reduced (column ? t.space.xxs : t.space.xs, column ? t.space.xs : t.space.xxs);
        grip = folded ? getLocalBounds() : column ? area.removeFromTop (t.space.m) : area.removeFromLeft (t.space.m);
        for (auto* b : buttons)
        {
            b->setVisible (! folded);
            if (column)
            {
                b->setBounds (area.removeFromTop (area.getWidth()));
                area.removeFromTop (t.space.xxs);
            }
            else
            {
                b->setBounds (area.removeFromLeft (area.getHeight() + t.space.s));
                area.removeFromLeft (t.space.xxs);
            }
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto side = view.layout.tools;
        paintHeader (g, *this, t, getLocalBounds().toFloat(), "arrangement/notes/tools",
                     side == DockSide::left ? Side::right : side == DockSide::right ? Side::left : Side::bottom);
        paintGrip (g, t, grip.toFloat(), t.roles.textFaint);
        if (view.source != nullptr && ! isColumn() && ! view.layout.toolsFolded)   // what's open, named at the right
        {
            const auto free = getLocalBounds().withLeft (buttons.getLast()->getRight()).reduced (t.space.s, 0);
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::small, view.source->name(), free.toFloat(), juce::Justification::centredRight);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.getNumberOfClicks() == 1)
            justOpened = false;
    }
    void mouseDrag (const juce::MouseEvent& e) override { view.dragPart (NotesLayout::Part::tools, e); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        view.dropPart (NotesLayout::Part::tools);
        if (e.mouseWasClicked() && view.layout.toolsFolded)
        {
            justOpened = true;   // a double-click's second half doesn't fold it again
            view.changeLayout ([] (NotesLayout& l) { l.toolsFolded = false; });
        }
    }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (! justOpened)
            view.changeLayout ([] (NotesLayout& l) { l.toolsFolded = true; });
    }

private:
    NotesView& view;
    juce::OwnedArray<ToolButton> buttons;
    juce::Rectangle<int> grip;
    bool justOpened = false;

    bool isColumn() const { return view.layout.tools != DockSide::top; }
};

NotesView::NotesView (te::Edit& e, Selection& s, SongWatcher& w, Actions& a) : edit (e), selection (s), watcher (w), actions (a), lines (*this, a, *this)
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
    handle ("view.properties", [this] { showProperties (! layout.propertiesShown); }, hasSource, [this] { return layout.propertiesShown; });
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
    for (const auto& info : toolList)
        handle (info.action, [this, info] { chooseTool (info.tool, info.action); }, hasSource, [this, info] { return tool == info.tool; });
    // The pen's shape for lanes (the Draw button's menu, the palette, a key).
    const auto choosePen = [this] (PenShape shape)
    {
        tools.pen = shape;
        toolsChanged();
    };
    for (const auto& [shape, name] : penShapes())
        handle (penActionOf (shape), [choosePen, shape = shape] { choosePen (shape); }, hasSource, [this, shape = shape] { return tools.pen == shape; });
    handle ("notes.nextPen", [this, choosePen]
    {
        const auto& all = penShapes();
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i].first == tools.pen)
                return choosePen (all[(i + 1) % all.size()].first);
    }, hasSource);
    handle ("notes.alignToNotes", [this] { if (auto* s = appStorage()) s->set (settings::notesBoxToNotes, ! alignToNotes()); }, hasSource, [this] { return alignToNotes(); });
    handle ("notes.cropToClip", [this] { cropToClip(); }, hasAnyNotes);
    handle ("notes.earlyNotes", [this, editedClip]
    {
        auto* clip = editedClip();
        begin();
        setPlaysEarlyNotes (*clip, ! playsEarlyNotes (*clip));
    }, [editedClip] { return editedClip() != nullptr; }, [editedClip] { return editedClip() != nullptr && playsEarlyNotes (*editedClip()); });
    // Loop it: play goes round the selection's span, else what the clip shows (the app's handler takes selected clips).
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
    // Loop clips here is the clip being edited's (clips.md).
    const auto looping = [this] { auto* clip = selection.getEditedClip(); return clip != nullptr && clip->canLoop() ? clip : nullptr; };
    handle ("clip.loop", [this, looping]
    {
        auto* clip = looping();
        edit.getUndoManager().beginNewTransaction();
        setLooping (*clip, ! loops (*clip));
    }, [looping] { return looping() != nullptr; }, [looping] { return looping() != nullptr && loops (*looping()); });

    setWantsKeyboardFocus (true);
    hint.setInterceptsMouseClicks (false, false);
    hint.setJustificationType (juce::Justification::centred);
    hint.setText ("Double-click a MIDI clip to edit it here", juce::dontSendNotification);   // DRAFT
    addAndMakeVisible (hint);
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
    host.setFolded = [this] (bool folded) { changeLayout ([folded] (NotesLayout& l) { l.lanesFolded = folded; }); };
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
    host.toolPointer = [this] (bool draw) { return pointerFor (draw ? Tool::draw : Tool::erase); };
    host.tools = [this]() -> NoteToolOptions& { return tools; };
    laneStack = std::make_unique<LaneStack> (*this, actions, *this, std::move (host));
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
    tools = NoteToolOptions::load (appStorage());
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
        changeLayout ([place = portal->getPlace()] (NotesLayout& l)
        {
            l.properties = place.left ? DockSide::left : DockSide::right;
            l.propertiesFolded = place.folded;
            l.propertiesWidth = place.width;
        });
    };
    portal->onGripDrag = [this] (const juce::MouseEvent& e) { dragPart (NotesLayout::Part::properties, e); };
    portal->onGripDrop = [this] { dropPart (NotesLayout::Part::properties); };
    adjustments->onChanged = [this] { portal->refresh(); };
    adjustments->onTabsChanged = [this] { portal->setTabs (adjustments->tabs()); };
    addChildComponent (*portal);
    toolRow = std::make_unique<ToolRow> (*this);
    addChildComponent (*toolRow);
    addChildComponent (dock);

    watcher.add (*this);
    selection.addChangeListener (this);
    showSource();
    refresh();
}

NotesView::~NotesView()
{
    selection.removeChangeListener (this);
    watcher.remove (*this);
}

//==============================================================================
// What it shows

void NotesView::showSource()
{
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
    hint.setVisible (source == nullptr);
    gridButton.setVisible (source != nullptr);
    toolRow->setVisible (source != nullptr);
    toolRow->refresh();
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
    const auto outer = l.areas (getLocalBounds(), l.toolsFolded ? t.space.m : t.size.notesToolbar, portal->widthIn (getWidth()));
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
    const auto body = l.body (under, laneStack->heightFor (getHeight()));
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

void NotesView::applyLayout()
{
    portal->setPlace ({ layout.properties == DockSide::left, layout.propertiesFolded, layout.propertiesWidth });
    laneStack->setFolded (layout.lanesFolded);
    portal->setVisible (source != nullptr && layout.propertiesShown);
    resized();
    toolRow->resized();   // its side or fold may change without its size
    toolRow->repaint();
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
            auto there = layout;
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
    changeLayout ([show] (NotesLayout& l) { l.propertiesShown = show; });
    actions.onRun();   // menus' ticks
    refresh();
    if (auto* panel = findParentComponentOfClass<Panel>())
        panel->repaint();   // its header's Properties button
}

void NotesView::openAdjustment (const juce::String& tab)
{
    if (! layout.propertiesShown)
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

void NotesView::toolsChanged()
{
    tools.save (appStorage());
    portal->refresh();
    actions.onRun();   // menus' ticks
    repaint();
}

TimeScale NotesView::timeScaleAt (double beat) const
{
    auto& tempo = edit.tempoSequence;
    const auto at = tempo.toTime (te::BeatPosition::fromBeats (std::max (0.0, beat + (source != nullptr ? source->songOffset() : 0.0))));
    return { valueStep(), tempo.getBeatsPerSecondAt (at) };
}

NotePlace NotesView::notePlace() const
{
    return { edit.tempoSequence, source != nullptr ? source->songOffset() : 0.0, valueStep() };
}

double NotesView::newNoteLength (double beat) const
{
    switch (tools.newLength)
    {
        case NoteToolOptions::Length::fixed:     return std::max (NoteToolOptions::shortest, tools.fixedLength.toBeats (timeScaleAt (beat)));
        case NoteToolOptions::Length::gridStep:  return minLength();
        case NoteToolOptions::Length::lastDrawn: break;
    }
    return lastLength > 0.0 ? lastLength : minLength();
}

int NotesView::newNoteVelocity (int index) const
{
    switch (tools.newVelocity)
    {
        case NoteToolOptions::Velocity::lastUsed: return lastVelocity;
        case NoteToolOptions::Velocity::random:
        {
            const auto low = std::min (tools.velocityLow, tools.velocityHigh), high = std::max (tools.velocityLow, tools.velocityHigh);
            juce::Random random (penSeed);
            for (int i = 0; i < index; ++i)
                random.nextInt();
            return random.nextInt ({ low, high + 1 });
        }
        case NoteToolOptions::Velocity::fixed: break;
    }
    return tools.velocity;
}

LaneStack::Press NotesView::lanePress() const
{
    return tool == Tool::draw ? LaneStack::Press::draw : tool == Tool::erase ? LaneStack::Press::erase : LaneStack::Press::edit;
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

te::MidiClip* NotesView::controllerClip() const
{
    return namedLanes() ? nullptr : shownClip();   // a beat clip has no controller lanes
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

std::vector<const NoteStages*> NotesView::marks (bool inLane) const
{
    constexpr auto shows = 2.0;   // pixels: less than this isn't seen as moved
    const auto wanted = setting (settings::notesWritten);
    if (wanted == WrittenNotes::off)
        return {};
    const auto laneHeight = (float) laneStack->areaOf (lanes::velocity).getHeight();
    const auto view = gridArea().toFloat();
    std::vector<const NoteStages*> all, near;
    for (const auto& s : stages)
    {
        const auto& w = s.written;
        const auto& p = s.playing;
        const auto moved = inLane ? (float) std::abs (w.velocity - p.velocity) * laneHeight / 127.0f >= shows
                                  : w.pitch != p.pitch || std::abs (w.start - p.start) * pixelsPerBeat >= shows
                                        || std::abs (w.start + w.length - p.start - p.length) * pixelsPerBeat >= shows;
        if (! moved || isErasing (s))
            continue;
        const auto at = noteBounds (inLane ? p : w);
        if (inLane ? at.getX() < view.getX() || at.getX() > view.getRight() : ! at.intersects (view))
            continue;
        all.push_back (&s);
        if (selected.contains (w.id) || litNotes.contains (w.id))
            near.push_back (&s);
    }
    return wanted == WrittenNotes::selected || all.size() > mostMarks ? near : all;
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

void NotesView::saveWritten (const std::vector<Note>& written)
{
    if (auto* clip = shownClip(); clip != nullptr && ! written.empty())
        rewrite (*clip, written);
}

void NotesView::commit (const std::vector<Note>& changed)
{
    if (source == nullptr || changed.empty())
        return;
    const auto ids = source->change (changed);
    for (size_t i = 0; i < ids.size(); ++i)
        if (selected.erase (changed[i].id) > 0)
            selected.insert (ids[i]);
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

void NotesView::moveSelection (double beats, int semitones)
{
    if (source == nullptr)
        return;
    const auto before = snapshot();
    const auto pinned = pin.holds (selected, shownKey);
    if (selected.empty())
    {
        // A time selection with no notes: its points move by time, as a drag moves them (up and down have nothing to move).
        if (! pinned || beats == 0.0)
            return;
        begin();
        moveTimePoints (pin.span, beats);
        pinSpan (pin.span.movedBy (beats), &before);
        refresh();
        return;
    }
    begin();
    const auto now = selectedWritten();
    auto after = wwd::moved (now, beats, semitones, source->pitches());
    if (semitones != 0)   // an arrow goes on to the scale's next note that way
        after = onScale (std::move (after), std::abs (semitones) >= 12 ? 0 : semitones > 0 ? 1 : -1);
    saveWritten (after);
    if (pinned && ! now.empty())   // a pinned span goes with its notes (a time selection's points too)
    {
        const auto delta = after.front().start - now.front().start;
        moveTimePoints (pin.span, delta);
        pinSpan (pin.span.movedBy (delta), &before);
    }
    refresh();   // a second arrow before the song's next change must read these
    if (const auto some = selectedStages(); semitones != 0 && some.size() == 1 && tools.hearMoves)
        audition (some.front().playing.pitch, some.front().playing.velocity);
}

void NotesView::applyEdit (const NoteEdit& e)
{
    if (source == nullptr || e.empty())
        return;
    begin();
    wwd::apply (*source, e);
    refresh();
}

void NotesView::deleteSelection()
{
    if (! linePoints.isEmpty())
    {
        lines.deleteSelected (*laneOf (lineNote));
        refresh();
        return;
    }
    if (laneStack->hasSelection() || laneStack->isLaneSelected())   // points, or a lane by its header: hidden
    {
        laneStack->deleteSelected();
        return;
    }
    const auto s = span();
    if (source == nullptr || s.isEmpty())
        return;
    // The selected notes; a time selection also cuts notes running into it, and takes its points.
    begin();
    wwd::apply (*source, wwd::deleteSelection (notes, selectedNotes(), s));
    if (auto* clip = controllerClip(); clip != nullptr && s.wholeTime)
        deleteControllers (*clip, { s.start, s.end });
    selected.clear();
    clearSpan();
    refresh();
}

void NotesView::selectAll()
{
    if (laneStack->selectedCurve() != nullptr)   // the lane last clicked: all its points
    {
        laneStack->selectAll();
        return;
    }
    if (const auto* n = findNote (lineNote); n != nullptr && ! n->adjusted.line.empty())   // the line last pressed: all its points
    {
        lines.selectAll (*laneOf (lineNote));
        return;
    }
    for (const auto& n : notes)
        selected.insert (n.id);
    refresh();   // Properties says what's selected
}

void NotesView::selectSamePitch()
{
    laneStack->clearSelection();
    selected = wwd::samePitch (notes, selected);
    clearSpan();
    refresh();
}

void NotesView::invertSelection()
{
    laneStack->clearSelection();
    selected = wwd::inverted (notes, selected);
    clearSpan();
    refresh();
}

void NotesView::copy()
{
    if (laneStack->hasSelection())
    {
        laneStack->copySelected();
        lineCopied = false;
        return;
    }
    if (! linePoints.isEmpty())
    {
        lines.copySelected (*laneOf (lineNote));
        lineCopied = lines.canPaste();
        return;
    }
    const auto s = span();
    if (s.isEmpty())
        return;
    lineCopied = false;
    clipboard = copySpan (selectedNotes(), s);
    clipboardLength = s.length();
    controllerClipboard.clear();
    if (auto* clip = controllerClip(); clip != nullptr && s.wholeTime)
        controllerClipboard = copyControllers (*clip, { s.start, s.end });
}

void NotesView::paste()
{
    if (const auto* n = findNote (lineNote); n != nullptr && lineCopied && lines.canPaste())   // points into the line last pressed: at the playhead, or the note's start
    {
        const auto at = snap (playheadBeat()) - (n->playing.start - n->adjusted.start);   // the playhead is where the note plays, its points where it's kept
        lines.paste (*laneOf (lineNote), at >= n->adjusted.start && at < n->adjusted.start + n->adjusted.length ? at : n->adjusted.start);
        refresh();
        return;
    }
    const auto points = laneStack->canPaste();
    if (source == nullptr || (clipboard.empty() && controllerClipboard.empty() && ! points))
        return;
    const auto at = playheadBeat();
    if (points)   // the copied points into the lane last clicked, at the playhead
    {
        laneStack->pasteAt (std::max (0.0, snap (at)));
        return;
    }
    const auto before = snapshot();
    begin();
    selected.clear();
    const auto start = std::max (0.0, snap (at));
    for (auto n : clipboard)
    {
        n.start = std::max (0.0, n.start + start);
        selected.insert (source->add (n));
    }
    if (auto* clip = controllerClip(); clip != nullptr && ! controllerClipboard.empty())
        pasteControllers (*clip, controllerClipboard, start);
    selected.erase (0);   // a note that couldn't be added (as Duplicate does)
    // The pasted notes with the copied span, so Duplicate repeats it; a time selection's span stays one, with its points.
    if (! clipboard.empty() || ! controllerClipboard.empty())
        pinSpan ({ start, start + clipboardLength, ! controllerClipboard.empty() }, &before);
    refresh();
}

void NotesView::duplicate()
{
    if (laneStack->hasSelection())
    {
        laneStack->duplicateSelected();
        return;
    }
    if (! linePoints.isEmpty())
    {
        lines.duplicateSelected (*laneOf (lineNote));
        refresh();
        return;
    }
    // The span again right after itself, and the selection moves onto the copy (Live), so pressing again keeps building.
    const auto s = span();
    if (source == nullptr || s.isEmpty())
        return;
    const auto before = snapshot();
    begin();
    const auto added = wwd::apply (*source, duplicateSpan (selectedNotes(), s));
    selected = { added.begin(), added.end() };
    selected.erase (0);
    if (auto* clip = controllerClip(); clip != nullptr && s.wholeTime)
        pasteControllers (*clip, copyControllers (*clip, { s.start, s.end }), s.end);
    pinSpan (s.movedBy (s.length()), &before);
    refresh();
}

//==============================================================================
// Layout and painting

void NotesView::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    areas = areasFor (layout);
    gridButton.setBounds (areas.corner.reduced (t.space.xxs));
    toolRow->setBounds (areas.tools);
    portal->setBounds (areas.properties);
    laneStack->setBounds (areas.lanes, areas.keys.getWidth(), layout.lanes == DockSide::top);
    dock.setBounds (getLocalBounds());
    hint.setBounds (getLocalBounds());
    if (pixelsPerBeat <= 0.0)
        zoomToFit();
    clampScroll();
}

void NotesView::lookAndFeelChanged()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    hint.setColour (juce::Label::textColourId, t.roles.textMuted);
    resized();
    repaint();
}

const char* NotesView::elementAt (juce::Point<int> p) const
{
    if (const auto* lanes = laneStack->elementAt (p))
        return lanes;
    if (keysArea().contains (p))
        return "arrangement/notes/keys";
    if (rulerArea().contains (p))
        return "arrangement/ruler";
    if (spanEdgeAt (p) != Drag::none)   // the selection box's outline and stretch tabs
        return "arrangement/notes/range";
    Drag mode = Drag::none;
    if (auto onLine = false; tool == Tool::line && gridArea().contains (p) && lineTarget (p, onLine) != nullptr && onLine)
        return "arrangement/notes/pitchLine";
    if (gridArea().contains (p))
        return noteAt (p, mode) != nullptr ? "arrangement/notes/note" : "arrangement/grid";
    return nullptr;
}

void NotesView::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto lw = (float) t.line;
    if (source == nullptr)
        return;

    g.excludeClipRegion (laneStack->addRowArea());   // the grid lines and playhead run through the lanes, not their last row
    const auto grid = gridArea();
    const auto ruler = rulerArea();
    const auto keys = keysArea();
    const auto time = timeArea();
    const auto offset = source->songOffset();
    auto& tempo = edit.tempoSequence;

    // Rows: the lane, black keys shaded, a stronger line under every B (between octaves).
    g.setColour (t.roles.trackLane);
    g.fillRect (grid);
    laneStack->paintWells (g);   // under the grid lines, which run down through every lane
    const auto top = (float) ruler.getBottom(), bottom = (float) time.getBottom();   // the notes and the lanes, whichever is above
    const auto rowH = rowHeight();
    const auto settings = notesSettingsOf (edit);
    const auto lanes = namedLanes();
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (grid);
        for (int pitch = yToPitch (grid.getBottom()); pitch <= yToPitch (grid.getY()); ++pitch)
        {
            if (! hasRow (pitch))   // folded to the scale
                continue;
            const auto y = pitchToY (pitch);
            const auto row = juce::Rectangle<float> ((float) grid.getX(), y, (float) grid.getWidth(), (float) rowH);
            if (lanes ? (highestPitch() - pitch) % 2 == 1 : isBlackKey (pitch))   // a beat clip's lanes: every other one shaded
            {
                g.setColour (t.roles.notesRowBlack);
                g.fillRect (row);
            }
            if (! lanes && settings.highlightScale && inScale (pitch, settings.scaleRoot, settings.scale))   // the song's scale, its root stronger (8.2)
            {
                g.setColour ((pitch - settings.scaleRoot) % 12 == 0 ? t.roles.notesRowRoot : t.roles.notesRowScale);
                g.fillRect (row);
            }
            g.setColour (! lanes && pitch % 12 == 0 ? t.roles.gridBar : t.roles.grid);
            g.fillRect ((float) grid.getX(), y + (float) rowH - lw, (float) grid.getWidth(), lw);
        }
    }

    // Grid lines and bar lines, counted in the song's beats; bar numbers in the ruler.
    paintRuler (g, *this, t, ruler.toFloat(), "arrangement/ruler");
    const auto gridLines = t.partsOf ("arrangement/grid").gridLines;
    const auto fromBeat = viewStart, toBeat = xToBeat ((float) time.getRight());
    if (const auto step = gridStep(); gridLines >= 2 && step > 0.0 && step * pixelsPerBeat >= t.size.gridStep)
    {
        g.setColour (t.roles.grid);   // counted from each bar's start, as snapping is
        for (auto b : gridLinesInBars (tempo, fromBeat + offset, toBeat + offset, step))
            g.fillRect (beatToX (b - offset), top, lw, bottom - top);
    }
    {
        const auto barOf = [&] (double beat) { return tempo.toBarsAndBeats (tempo.toTime (te::BeatPosition::fromBeats (beat + offset))).bars; };
        const auto beatOfBar = [&] (int bar)
        {
            te::tempo::BarsAndBeats bb;
            bb.bars = bar;
            return tempo.toBeats (tempo.toTime (bb)).inBeats() - offset;
        };
        int every = 1;
        while (every * (beatOfBar (barOf (fromBeat) + 1) - beatOfBar (barOf (fromBeat))) * pixelsPerBeat < t.size.rulerStep)
            every *= 2;
        for (int bar = barOf (fromBeat); beatOfBar (bar) < toBeat; ++bar)
        {
            const auto x = beatToX (beatOfBar (bar));
            if (x < (float) ruler.getX())   // the first bar can start before the view
                continue;
            if (gridLines >= 1)
            {
                g.setColour (t.roles.gridBar);
                g.fillRect (x, top, lw, bottom - top);
            }
            if (bar % every == 0)
            {
                g.setColour (t.roles.textMuted);
                ThemeText::draw (g, t, TextStyle::readout, juce::String (bar + 1),
                                 juce::Rectangle<float> (x + (float) t.space.xs, (float) ruler.getY(), (float) t.size.rulerStep, (float) ruler.getHeight()),
                                 juce::Justification::centredLeft);
            }
        }
    }

    // The song's loop: a thin line along the ruler's top, brighter while Loop is on; the clip's own repeat is the brace.
    auto* editedNotes = dynamic_cast<ClipNotes*> (source.get());
    if (const auto loop = edit.getTransport().getLoopRange(); ! loop.isEmpty() && (editedNotes == nullptr || ! isCell (editedNotes->getClip())))
    {
        const auto xOf = [this] (te::TimePosition time) { return beatToX (edit.tempoSequence.toBeats (time).inBeats() - source->songOffset()); };
        const auto band = juce::Rectangle<float>::leftTopRightBottom (xOf (loop.getStart()), (float) ruler.getY(), xOf (loop.getEnd()), (float) (ruler.getY() + t.space.xs));
        g.setColour (edit.getTransport().looping.get() ? t.roles.rulerLoop : t.roles.rulerLoopOff);
        g.fillRect (band.getIntersection (ruler.toFloat()));
    }

    // The clip's loop brace: the ruler's loop band, in its lower half (the upper half moves the playhead).
    if (const auto brace = braceArea(); ! brace.isEmpty())
    {
        g.setColour (t.roles.rulerLoop);
        g.fillRect (brace);
    }

    // Notes: the track's colour (or the theme's MIDI clip colour), solid as they're loud; the selected outlined.
    const auto& part = t.partsOf ("arrangement/notes/note").clip;
    auto* track = source->track();
    auto* clipShown = shownClip();
    const auto noteColour = clipShown != nullptr                  ? clipColour (t, part, *clipShown)
                          : track != nullptr && usesTrackColour (part, track) ? t.trackColour (colourIndex (*track)) : t.roles.clipMidiFill;
    const auto strength = [byVelocity = setting (settings::notesVelocityStrength)] (int velocity) { return ! byVelocity ? 1.0f : juce::jmap ((float) velocity, 1.0f, 127.0f, 0.35f, 1.0f); };   // DRAFT
    const auto isSelected = [this] (const Note& n) { return selected.contains (n.id); };
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (grid);
        // Other clips' notes first, faint (the ghost element's fill), behind these.
        const auto& ghostPart = t.partsOf ("arrangement/notes/ghost").clip;
        const auto ownStrength = setting (settings::notesOtherStrength);
        const auto ghostFill = ownStrength > 0 ? (float) ownStrength / 100.0f : ghostPart.fill;
        for (const auto& ghost : ghosts)
        {
            const auto r = noteBounds (ghost.note).reduced (0.0f, lw);
            if (! r.intersects (grid.toFloat()))
                continue;
            const auto colour = ghostPart.trackColour || ghost.picked ? t.trackColour (ghost.colourIndex) : t.roles.clipMidiFill;
            paintGlow (g, r, ghostPart.radius, colour, ghostPart.glow);
            g.setColour (colour.withMultipliedAlpha (ghostFill));
            g.fillRoundedRectangle (r, ghostPart.radius);
            if (ghostPart.outline > 0.0f)
            {
                g.setColour (colour);
                g.drawRoundedRectangle (r.reduced (ghostPart.outline / 2), ghostPart.radius, ghostPart.outline);
            }
        }
        // A loop's repeats after it, out to the clip's end, as faint as ghosts (clips.md): what plays, not editable.
        if (const auto loop = source->loop(); ! loop.isEmpty())
        {
            const auto end = source->range().getEnd();
            g.setColour (noteColour.withMultipliedAlpha (ghostPart.fill));
            for (auto k = 1; loop.getStart() + k * loop.getLength() < end; ++k)
            {
                const auto by = k * loop.getLength();
                if (beatToX (loop.getStart() + by) > (float) grid.getRight())
                    break;
                if (beatToX (loop.getEnd() + by + loop.getLength()) < (float) grid.getX())   // even its longest notes
                    continue;
                for (const auto& s : stagesIn (k))
                    if (loop.contains (s.adjusted.start) && ! isErasing (s) && s.playing.start + by < end)
                    {
                        auto copy = s.playing;
                        copy.start += by;
                        copy.length = std::min (copy.length, end - copy.start);
                        if (const auto r = noteBounds (copy).reduced (0.0f, lw); r.intersects (grid.toFloat()))
                            g.fillRoundedRectangle (r, ghostPart.radius);
                    }
            }
        }
        // Where a note was written, when it plays elsewhere: hollow and faint, behind every solid one.
        const auto& writtenPart = t.partsOf ("arrangement/notes/written").clip;
        const auto writtenLine = std::max (writtenPart.outline, lw);
        const auto writtenColour = lineColour (part.wave, over (noteColour, t.roles.trackLane)).withMultipliedAlpha (writtenPart.fill);
        for (const auto* s : marks (false))
        {
            const auto r = noteBounds (s->written).reduced (0.0f, lw);
            paintGlow (g, r, writtenPart.radius, writtenColour, writtenPart.glow);
            g.setColour (writtenColour);
            g.drawRoundedRectangle (r.reduced (writtenLine / 2), writtenPart.radius, writtenLine);
        }
        // A name is capitals and digits, so a row needs the letters' height only, not the whole line's.
        constexpr auto capitals = 0.75f;   // of the em, in any font
        const auto names = settings.noteNames && ! lanes && (float) rowH - 2.0f * lw >= t.font (TextStyle::small).getHeightInPoints() * capitals;
        const auto outlineNote = [&] (const Note& n, juce::Rectangle<float> r)
        {
            if (isSelected (n))
                paintSelection (g, t, r, part.radius, "arrangement/notes/note");
            if (litNotes.contains (n.id))   // the notes of the adjustment the mouse is on, over the selection's
                paintSelection (g, t, r, part.radius, "arrangement/notes/adjusted", t.roles.textPrimary);
        };
        for (const auto& s : stages)
        {
            const auto& n = s.playing;
            const auto r = noteBounds (n).reduced (0.0f, lw);
            if (isErasing (s) || ! r.intersects (grid.toFloat()))
                continue;
            // A muted note: hollow, its outline only (at least a line wide, so it shows in a theme with no outline).
            if (n.muted)
            {
                const auto outline = std::max (part.outline, lw);
                g.setColour (noteColour);
                g.drawRoundedRectangle (r.reduced (outline / 2), part.radius, outline);
                outlineNote (n, r);
                continue;
            }
            paintGlow (g, r, part.radius, noteColour, part.glow);
            g.setColour (noteColour.withMultipliedAlpha (strength (n.velocity)));
            g.fillRoundedRectangle (r, part.radius);
            if (part.start > 0.0f && r.getWidth() > 3.0f * part.start)   // where it begins: two halves of a cut note are two notes
            {
                g.setColour (lineColour (part.wave, over (noteColour.withMultipliedAlpha (strength (n.velocity)), t.roles.trackLane)));
                g.fillRect (r.withWidth (part.start).reduced (0.0f, std::min (part.radius / 2.0f, r.getHeight() / 4.0f)));
            }
            if (part.outline > 0.0f)
            {
                g.setColour (noteColour);
                g.drawRoundedRectangle (r.reduced (part.outline / 2), part.radius, part.outline);
            }
            if (const auto name = names ? pitchName (n.pitch) : juce::String();
                name.isNotEmpty() && ThemeText::width (t, TextStyle::small, name) + 2.0f * (float) t.space.xs <= r.getWidth())
            {
                g.setColour (textOn (t.roles.clipName, over (noteColour.withMultipliedAlpha (strength (n.velocity)), t.roles.trackLane)));
                ThemeText::draw (g, t, TextStyle::small, name, r.reduced ((float) t.space.xs, 0.0f), juce::Justification::centredLeft);
            }
            outlineNote (n, r);
        }
        paintLines (g);
    }

    // The controller lanes' curves and points, under the dimming, the selection's span and the playhead as the notes are.
    laneStack->paintCurves (g);

    // Velocity and Release: a stalk per note, as tall as its value.
    for (const auto kind : laneStack->kinds())
    {
        if (! isStalkLane (kind))
            continue;
        const auto lane = laneStack->areaOf (kind);
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (lane.getIntersection (laneStack->area()));
        const auto inner = lane.toFloat().reduced (0.0f, (float) t.space.xs);
        const auto dot = (float) t.space.xs + lw;
        const auto selectionColour = t.partsOf ("arrangement/notes/note").selection.colour.value_or (t.roles.accent);
        const auto tipOf = [&] (const Note& n) { return inner.getBottom() - inner.getHeight() * (float) laneValueOf (n, kind) / 127.0f; };
        if (kind == lanes::velocity)   // the velocity written, on the stalk of the one played
        {
            const auto& writtenPart = t.partsOf ("arrangement/notes/written").clip;
            const auto line = std::max (writtenPart.outline, lw);
            g.setColour (lineColour (part.wave, over (noteColour, t.roles.trackLane)).withMultipliedAlpha (writtenPart.fill));
            for (const auto* s : marks (true))
                g.drawEllipse (juce::Rectangle<float> (2 * dot, 2 * dot).withCentre ({ beatToX (s->playing.start) + lw, tipOf (s->written) }).reduced (line / 2), line);
        }
        for (const auto& s : stages)
        {
            const auto& n = s.playing;
            const auto x = beatToX (n.start);
            if (isErasing (s) || x < (float) lane.getX() - dot || x > (float) lane.getRight() + dot)
                continue;
            const auto tip = tipOf (n);
            g.setColour (isSelected (n) ? selectionColour : noteColour);
            if (n.muted)   // hollow, as its note is
            {
                g.fillRect (x + lw / 2, tip, lw, inner.getBottom() - tip);
                g.drawEllipse (x + lw - dot + lw / 2, tip - dot + lw / 2, 2 * dot - lw, 2 * dot - lw, lw);
                continue;
            }
            g.fillRect (x, tip, lw * 2, inner.getBottom() - tip);
            g.fillEllipse (x + lw - dot, tip - dot, 2 * dot, 2 * dot);
        }
    }

    // Outside the clip (or, when it loops, outside the loop: the repeats are drawn faint): dimmed, notes there included.
    // The ruler is dimmed outside the clip itself, so its start and end show where they drag.
    const auto dimOutside = [&] (juce::Range<double> inside, float from, float to)
    {
        const auto x0 = juce::jlimit ((float) grid.getX(), (float) grid.getRight(), beatToX (inside.getStart()));
        const auto x1 = juce::jlimit ((float) grid.getX(), (float) grid.getRight(), beatToX (inside.getEnd()));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom ((float) grid.getX(), from, x0, to));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x1, from, (float) grid.getRight(), to));
    };
    const auto played = source->loop().isEmpty() ? source->range() : source->loop();
    g.setColour (t.roles.notesOutside);
    dimOutside (played, top, bottom);
    dimOutside (source->range(), (float) ruler.getY(), (float) ruler.getBottom());

    // The selection's span: a box with stretch handles round several notes, or a time selection's zone.
    if (const auto zone = spanZone(); ! zone.isEmpty())
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (time);
        paintSpan (g, t, zone, ruler.toFloat(), span().wholeTime);
    }

    // Split's hover lines: where a click would cut.
    g.setColour (t.partsOf ("arrangement/notes/range").selection.colour.value_or (t.roles.accent));
    for (const auto& line : splitHover.lines)
        g.fillRect (beatToX (line.beat), line.top, lw, line.bottom - line.top);

    // The selection box.
    if (const auto points = lines.boxBeingDrawn(); ! points.isEmpty() || (drag == Drag::box && ! box.isEmpty()))
    {
        const auto shownBox = points.isEmpty() ? box : points.getIntersection (grid);
        g.setColour (t.roles.selectionBox);
        g.fillRect (shownBox);
        g.setColour (t.roles.accent);
        g.drawRect (shownBox.toFloat(), lw);
    }

    // The keyboard strip: white and black keys, each C named; or, for a beat clip, its rows' names.
    paintHeader (g, *this, t, keys.toFloat(), "arrangement/notes/keys", Side::right);
    if (lanes)
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (keys);
        for (int pitch = yToPitch (keys.getBottom()); pitch <= yToPitch (keys.getY()); ++pitch)
        {
            const auto row = juce::Rectangle<float> ((float) keys.getX(), pitchToY (pitch), (float) keys.getWidth() - lw, (float) rowH);
            g.setColour (t.roles.divider);
            g.fillRect (row.getX(), row.getBottom() - lw, row.getWidth(), lw);
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::small, source->laneName (pitch), row.reduced ((float) t.space.s, 0.0f), juce::Justification::centredLeft);
        }
    }
    else
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (keys);
        const auto inner = keys.toFloat().withTrimmedRight (lw);
        const auto root = rootKey();
        const auto lit = litPitch();
        for (int pitch = yToPitch (keys.getBottom()); pitch <= yToPitch (keys.getY()); ++pitch)
        {
            if (! hasRow (pitch))   // folded to the scale
                continue;
            const auto y = pitchToY (pitch);
            const auto row = juce::Rectangle<float> (inner.getX(), y, inner.getWidth(), (float) rowH);
            // A black key lies over the white ones, 60% of the strip wide (DRAFT); lines only where two white keys meet.
            g.setColour (t.roles.notesKey);
            g.fillRect (row);
            if (isBlackKey (pitch))
            {
                g.setColour (t.roles.notesKeyBlack);
                g.fillRect (row.withWidth (inner.getWidth() * 0.6f));
            }
            else if (! isBlackKey (pitch + 1))
            {
                g.setColour (t.roles.divider);
                g.fillRect (row.getX(), row.getY(), row.getWidth(), lw);
            }
            if (pitch == lit)   // the pitch being drawn, clicked or dragged: the key takes the accent
            {
                g.setColour (t.roles.accent);
                g.fillRect (isBlackKey (pitch) ? row.withWidth (inner.getWidth() * 0.6f) : row);
            }
            if (pitch == root)   // the Sampler's Root key: a strip of `notes.root` at the key's end
            {
                g.setColour (t.roles.notesRoot);
                g.fillRect (row.withLeft (row.getRight() - (float) t.space.xs));
            }
            if (pitch % 12 == 0 && rowH >= 8)
            {
                g.setColour (textOn (t.roles.textMuted, t.roles.notesKey));
                ThemeText::draw (g, t, TextStyle::small, pitchName (pitch), row.reduced ((float) t.space.xs, 0.0f), juce::Justification::centredRight);
            }
        }
    }
    paintHeader (g, *this, t, areas.corner.toFloat(), "arrangement/header", Side::right);

    // The value being dragged, by the anchor's stalk.
    if (const auto* n = drag == Drag::velocity && ! preview.empty() ? findNote (anchor.id) : nullptr)
    {
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::readout, juce::String (laneValueOf (n->playing, stalkKind)),
                         juce::Rectangle<float> (beatToX (n->playing.start) + (float) t.space.s, (float) stalkArea().getY(), (float) t.size.rulerStep, (float) t.size.row),
                         juce::Justification::centredLeft);
    }

    // A Draw drag in the velocity lane: the pen's step, by the mouse (as in the controller lanes).
    if (drag == Drag::velocityDraw && penUsesStep (tools.pen))
    {
        const auto at = getMouseXYRelative();
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::readout, laneStack->penName (zoomStep()),
                         juce::Rectangle<float> ((float) at.x + (float) t.space.m, (float) at.y - (float) t.size.row, (float) t.size.rulerStep * 3, (float) t.size.row),
                         juce::Justification::centredLeft);
    }

    // The playhead.
    if (playheadX >= (float) grid.getX())
    {
        const auto& ph = t.partsOf ("arrangement/playhead").playhead;
        g.setColour (t.roles.playhead);
        g.fillRect (playheadX, (float) ruler.getY(), ph.width, bottom - (float) ruler.getY());
        // Its handle in the ruler: a small flag to grab it by.
        const auto half = (float) t.space.s, mid = playheadX + ph.width / 2;
        juce::Path flag;
        flag.addTriangle (mid - half, (float) ruler.getY(), mid + half, (float) ruler.getY(), mid, (float) ruler.getY() + (float) t.space.m);
        g.fillPath (flag);
    }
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
    if (std::abs (x - playheadX) >= 0.5f)
    {
        playheadX = x;
        repaint();
    }
}

//==============================================================================
// Mouse and keys

void NotesView::mouseExit (const juce::MouseEvent&)
{
    laneStack->mouseExit();
    updateSplitHover();
}

double NotesView::splitBeatAt (juce::Point<int> p) const
{
    const auto flipped = juce::ModifierKeys::getCurrentModifiersRealtime().isAltDown();
    return std::max (0.0, snapTo (xToBeat ((float) p.x), tools.offGrid != flipped ? 0.0 : zoomStep()));
}

std::vector<NoteStages> NotesView::splitTargets (juce::Point<int> p, double beat, bool all) const
{
    auto from = stages;
    if (! all && tools.cuts == NoteToolOptions::Cuts::selected)
    {
        from = selectedStages();
    }
    else if (! all)   // the razor needs no aim: the note sounding there whose row is nearest (9.11 f)
    {
        std::vector<Note> playing;
        for (const auto& s : stages)
            playing.push_back (s.playing);
        const auto* nearest = soundingNearest (playing, beat, yToPitch (p.y));
        if (nearest == nullptr)
            return {};
        from = selected.contains (nearest->id) ? selectedStages() : std::vector<NoteStages> { *findNote (nearest->id) };
    }
    std::erase_if (from, [beat] (const NoteStages& s) { return beat <= s.playing.start + 1.0e-6 || beat >= s.playing.start + s.playing.length - 1.0e-6; });
    return from;
}

NoteEdit NotesView::splitEdit (const std::vector<NoteStages>& cut, double beat) const
{
    NoteEdit out;
    for (const auto& s : cut)
    {
        const auto along = (beat - s.playing.start) / s.playing.length;
        auto one = tools.pieces ? chop ({ s.adjusted }, tools.pieceLength.toBeats (timeScaleAt (beat))) : split ({ s.adjusted }, s.adjusted.start + along * s.adjusted.length);
        for (const auto& first : one.changed)
        {
            out.changed.push_back (s.written);
            out.changed.back().length *= first.length / s.adjusted.length;
        }
        out.added.insert (out.added.end(), one.added.begin(), one.added.end());
    }
    if (! tools.keepVelocity)
        for (auto& n : out.added)
            n.velocity = tools.secondVelocity;
    return out;
}

void NotesView::updateSplitHover()
{
    SplitHover now;
    const auto p = getMouseXYRelative();
    if (tool == Tool::split && source != nullptr && drag == Drag::none && isMouseOver() && gridArea().contains (p))
    {
        const auto all = cutsEvery (juce::ModifierKeys::getCurrentModifiersRealtime().isShiftDown());
        const auto beat = splitBeatAt (p);
        const auto past = (float) ThemeLookAndFeel::theme (*this).space.xs;   // a line runs a little past the notes it cuts
        const auto cut = splitTargets (p, beat, all);
        if (tools.pieces)   // a line where each piece starts, over its note
        {
            for (const auto& s : cut)
                for (const auto& n : splitEdit ({ s }, beat).added)
                    now.lines.push_back ({ s.playing.start + (n.start - s.adjusted.start) * s.playing.length / s.adjusted.length,
                                           noteBounds (s.playing).getY() - past, noteBounds (s.playing).getBottom() + past });
        }
        else if (! cut.empty())
        {
            auto top = (float) gridArea().getY(), bottom = (float) gridArea().getBottom();
            if (! all)
            {
                auto around = noteBounds (cut.front().playing);
                for (const auto& s : cut)
                    around = around.getUnion (noteBounds (s.playing));
                top = around.getY() - past;
                bottom = around.getBottom() + past;
            }
            now.lines.push_back ({ beat, top, bottom });
        }
    }
    if (! (now == splitHover))
    {
        splitHover = std::move (now);
        repaint (gridArea());
    }
}

juce::MouseCursor NotesView::pointerFor (Tool t) const
{
    const auto& theme = ThemeLookAndFeel::theme (*this);
    const auto scale = (float) juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds())->scale;
    if (cursorTool != t || cursorInk != theme.roles.textPrimary || cursorHalo != theme.roles.surface || cursorScale != scale)
    {
        const auto drawn = toolPointer (theme, t, scale);
        cursor = juce::MouseCursor (drawn.image, drawn.hotspot);
        cursorTool = t;
        cursorInk = theme.roles.textPrimary;
        cursorHalo = theme.roles.surface;
        cursorScale = scale;
    }
    return cursor;
}

void NotesView::mouseMove (const juce::MouseEvent& e)
{
    updateSplitHover();
    Drag mode = Drag::none;
    if (juce::String tip; laneStack->hoverEdge (e.getPosition(), tip))
    {
        setTooltip (tip);
        return;
    }
    const auto overLanes = laneStack->area().contains (e.getPosition());
    const auto stalks = laneStack->stalkLaneAt (e.getPosition());
    if (source != nullptr && tool == Tool::erase && (overLanes ? ! erasesLanes() : gridArea().contains (e.getPosition()) && ! erasesNotes()))
    {
        laneStack->mouseExit();
        setMouseCursor (juce::MouseCursor::NormalCursor);
        setTooltip (overLanes ? "Erase takes notes only (Properties, Erase tool)." : "Erase takes the lanes only (Properties, Erase tool).");
        return;
    }
    if (source != nullptr && overLanes && ! stalks.has_value() && spanEdgeAt (e.getPosition()) == Drag::none)
    {
        setTooltip (laneStack->mouseMove (e, lanePress()));
        return;
    }
    laneStack->mouseExit();
    if (playheadAt (e.getPosition()))
    {
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setTooltip ("The playhead's handle: drag it along the ruler, it snaps to the grid, the clip's start and bar 1 (Alt for free). A click in the ruler moves it too.");
        return;
    }
    if (spanEdgeAt (e.getPosition()) != Drag::none)
    {
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setTooltip ("Drag to stretch the selected notes in time; the other side holds still. Snaps to the grid; hold Alt for free.");
        return;
    }
    if (auto onLine = false; tool == Tool::line && gridArea().contains (e.getPosition()))
    {
        if (const auto* n = lineTarget (e.getPosition(), onLine); n != nullptr && (onLine || ! n->adjusted.line.empty()))
        {
            const auto lane = laneOf (n->adjusted.id);
            const auto geo = lineGeometry (*n);
            const auto tip = lines.mouseMove (e, *lane, geo);
            setMouseCursor (onLine ? lines.cursorAt (*lane, geo, e.getPosition()) : pointerFor (tool));
            setTooltip (onLine ? tip : "Press and drag to add a point to this note's line.");
            return;
        }
        lines.mouseExit();
    }
    if (gridArea().contains (e.getPosition()) && tool != Tool::pointer && ! (tool == Tool::draw && noteAt (e.getPosition(), mode) != nullptr))
    {
        // Each tool's own pointer, drawn from the theme (9.10 f).
        setMouseCursor (pointerFor (tool));
        for (const auto& info : toolList)
            if (info.tool == tool)
                setTooltip (findAction (info.action)->description + (tool == Tool::draw ? " (drag to set its length)" : "")
                            + ". Esc goes back to the Pointer.");
        return;
    }
    if (const auto* n = gridArea().contains (e.getPosition()) ? noteAt (e.getPosition(), mode) : nullptr)
    {
        setMouseCursor (mode == Drag::move ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::LeftRightResizeCursor);
        const auto plays = playsText (*n);
        setTooltip (rowName (n->written.pitch) + "  velocity " + juce::String (n->written.velocity) + (plays.isNotEmpty() ? ", " + plays : juce::String()) + (n->written.muted ? "  (muted)" : "")
                    + ". Drag to move, drag an end to resize; Delete removes the selected.");
        return;
    }
    if (const auto edge = clipEdgeAt (e.getPosition()); edge != Drag::none)
    {
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setTooltip (juce::String ("The clip's ") + (edge == Drag::clipStart ? "start" : "end")
                    + ": drag to trim or extend it, as in the arrangement (its notes stay put). Notes outside it don't play; Crop to clip deletes them.");
        return;
    }
    if (const auto brace = braceDragAt (e.getPosition()); brace != Drag::none)
    {
        setMouseCursor (brace == Drag::loopMove ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::LeftRightResizeCursor);
        setTooltip ("The clip's loop: it repeats to the clip's end. Drag it to move it, drag an end to change it.");
        return;
    }
    setMouseCursor (juce::MouseCursor::NormalCursor);
    if (gridArea().contains (e.getPosition()))
        setTooltip (rowName (yToPitch (e.y)) + ". Double-click to draw a note; drag to select (Shift adds); right-click for what you can do with the selection.");
    else if (keysArea().contains (e.getPosition()))
        setTooltip (rowName (yToPitch (e.y)) + ". Click to hear it.");
    else if (stalks.has_value())
    {
        if (tool == Tool::draw || tool == Tool::erase)
            setMouseCursor (pointerFor (tool));
        setTooltip (juce::String (*stalks == lanes::velocity ? "Velocity" : "Release: how fast each note is let go (most instruments ignore it)")
                    + ": drag a note's stalk up or down, or drag across to draw a line. Right-click to reset it.");
    }
    else if (rulerArea().contains (e.getPosition()))
        setTooltip ("Click to move the playhead; drag to select bars, with notes played a little early (its edges stretch, Duplicate repeats it).");
    else
        setTooltip ({});
}

void NotesView::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    drag = Drag::none;
    preview.clear();
    adding.clear();
    erasing.clear();
    box = {};
    movedBeats = 0.0;
    dragFrom = e.getPosition();
    const auto p = e.getPosition();
    if (! e.mods.isPopupMenu() && laneStack->pressEdge (e))
        return;
    if (! gridArea().contains (p))   // a line's points are one selection, anything outside the notes another
        clearLine();
    const auto stalks = laneStack->stalkLaneAt (p);
    if (e.mods.isPopupMenu() && rulerArea().contains (p))
    {
        styleMenu::show (gridMenu (edit));
        return;
    }
    if (source == nullptr)
        return;
    if (e.mods.isPopupMenu() && stalks.has_value())
        return laneStack->showStalkMenu (*stalks);
    if (e.mods.isPopupMenu() && ! gridArea().contains (p) && ! laneStack->area().contains (p))
        return;
    if (keysArea().contains (p))
    {
        drag = Drag::keys;
        hearKey (yToPitch (e.y));
        return;
    }
    if (! e.mods.isPopupMenu() && playheadAt (p))
    {
        drag = Drag::playhead;
        dragPlayheadTo (xToBeat ((float) p.x), e.mods.isAltDown());
        return;
    }
    if (const auto brace = braceDragAt (p); brace != Drag::none)
    {
        begin();   // the whole drag is one undo step
        drag = brace;
        loopFrom = source->loop();
        return;
    }
    if (const auto edge = clipEdgeAt (p); edge != Drag::none && spanEdgeAt (p) == Drag::none)
    {
        begin();   // the whole drag is one undo step
        drag = edge;
        if (auto* edited = dynamic_cast<ClipNotes*> (source.get()))
            clipFrom = edited->getClip().getPosition();
        return;
    }
    if (const auto edge = e.mods.isPopupMenu() ? Drag::none : spanEdgeAt (p); edge != Drag::none)
    {
        // A stretch handle scales the selected notes in time, holding the other side.
        drag = edge;
        stretchPinned = pin.holds (selected, shownKey);
        pinFrom = snapshot();
        dragged = selectedStages();
        return;
    }

    Drag mode = Drag::none;
    const auto* hit = gridArea().contains (p) ? noteAt (p, mode) : nullptr;
    const auto inTime = span().wholeTime && spanZone().contains (p.toFloat());
    if (span().wholeTime && ! inTime && ! (e.mods.isPopupMenu() && hit == nullptr))   // a press outside a time selection clears it
    {
        selected.clear();
        clearSpan();
    }

    if (laneStack->area().contains (p) && ! stalks.has_value())   // a controller lane: the tool decides (curve gestures, Draw's pen, Erase)
    {
        if (tool == Tool::erase && ! erasesLanes() && ! e.mods.isPopupMenu())
            return;
        selected.clear();   // points are one selection, notes another
        clearSpan();
        laneStack->mouseDown (e, lanePress());
        repaint();
        return;
    }
    laneStack->clearSelection();   // anywhere else: points are one selection, notes another
    if (rulerArea().contains (p))
    {
        drag = Drag::ruler;   // a click moves the playhead; a drag makes a time selection
        return;
    }
    if (stalks.has_value())
    {
        stalkKind = *stalks;
        if (tool == Tool::draw)   // the pen's shape sets the stalks it crosses
        {
            const auto inner = stalkArea().toFloat();
            const auto beat = std::max (0.0, xToBeat ((float) e.x));
            dragged = stages;
            penSeed = juce::Time::currentTimeMillis();
            velocityPath = { { e.mods.isAltDown() ? beat : snap (beat), juce::jlimit (0.0f, 1.0f, (inner.getBottom() - (float) e.y) / inner.getHeight()), 0.0f, false } };
            drag = Drag::velocityDraw;
            return;
        }
        if (tool == Tool::erase)
        {
            if (! erasesLanes())
                return;
            dragged = stages;
            drag = Drag::velocityErase;
            return;
        }
        // The stalk nearest the mouse, if one is close: drag it (and the selection, if it's selected).
        const NoteStages* nearest = nullptr;
        const auto away = [&] (const NoteStages& s) { return std::abs (beatToX (s.playing.start) - (float) e.x); };
        for (const auto& s : stages)
            if (away (s) <= (float) ThemeLookAndFeel::theme (*this).size.edgeGrab && (nearest == nullptr || away (s) < away (*nearest)))
                nearest = &s;
        if (nearest != nullptr)
        {
            // A press on a stalk selects its note, as a press on the note does; a selected one drags with the selection.
            anchor = nearest->written;
            pressNote (anchor.id, e.mods);
            dragged = selectedStages();
            drag = Drag::velocity;
            repaint();
        }
        else
        {
            dragged = stages;
            drag = Drag::velocityLine;
        }
        return;
    }
    if (! gridArea().contains (p))
        return;
    if (tool == Tool::line && pressLine (e))
        return;

    if (e.mods.isPopupMenu())
    {
        // Right-click: the panel menu, about the note under the mouse (it joins nothing: it becomes the selection).
        if (hit != nullptr && ! selected.contains (hit->adjusted.id))
            selected = { hit->adjusted.id };
        repaint();
        showMenu();
        return;
    }

    switch (tool)
    {
        case Tool::split:
            drag = Drag::split;
            splitBeat = splitBeatAt (p);
            return;
        case Tool::erase:
            if (! erasesNotes())
                return;
            drag = Drag::erase;
            if (hit != nullptr)
                erasing.insert (hit->adjusted.id);
            repaint();
            return;
        case Tool::draw:
            if (hit != nullptr && ! e.mods.isCommandDown())
                break;   // over a note the Pencil still grabs it (Pro Tools)
            if (hit == nullptr)
            {
                if (e.mods.isCommandDown() && tools.paintRuns)
                {
                    penSeed = juce::Time::currentTimeMillis();
                    drag = Drag::paint;   // a run, one note per grid step (FL's Paint)
                    mouseDrag (e);
                }
                else
                {
                    drawNote (e);
                }
                return;
            }
            break;
        case Tool::line:   // empty grid: a box over notes
        case Tool::pointer:
            break;
    }

    if (e.getNumberOfClicks() == 2 && hit == nullptr && tool == Tool::pointer)
    {
        drawNote (e);   // ghosts included: they're behind the grid, not in its way (playtest 2026-12-11)
        return;
    }

    if (hit == nullptr)
    {
        if (inTime)
        {
            // Inside a time selection: drag its notes, and the span (and its points) go with them.
            anchor = { 0, span().start, 0.0, yToPitch (e.y), defaultVelocity };
            pinFrom = snapshot();
            dragged = selectedStages();
            drag = Drag::move;
            return;
        }
        // Empty grid: a drag boxes notes (Shift adds to the selection); a click without a drag selects none.
        drag = Drag::box;
        boxKeeps = addsToSelection (e.mods) ? selected : std::set<NoteId>();
        selected = boxKeeps;
        repaint();
        return;
    }

    anchor = hit->written;
    pressNote (anchor.id, e.mods);
    dragged = selectedStages();
    pinFrom = snapshot();
    drag = mode;
    lastVelocity = anchor.velocity;
    if (mode == Drag::move && tools.hearMoves)
        audition (hit->playing.pitch, hit->playing.velocity);
    repaint();
}

void NotesView::pressNote (NoteId id, const juce::ModifierKeys& mods)
{
    const auto adds = addsToSelection (mods);
    takesOut = adds && selected.contains (id) ? id : 0;
    if (adds)
        selected.insert (id);
    else if (! selected.contains (id))   // a note outside the selection becomes it
        selected = { id };
}

void NotesView::drawNote (const juce::MouseEvent& e)
{
    // Draw a note there, its length and velocity by the Draw tool's options; keep dragging to stretch it.
    penSeed = juce::Time::currentTimeMillis();
    const auto start = std::max (0.0, snap (xToBeat ((float) e.x), true));
    Note n { 0, start, newNoteLength (start), drawnPitch (e.y), newNoteVelocity() };
    if (! source->pitches().contains (n.pitch))
        return;
    begin();
    n.id = source->add (n);
    refresh();   // the new note is in `stages` before the drag stretches it
    selected = { n.id };
    anchor = n;
    dragged = selectedStages();
    drawnLength = n.length;
    drag = Drag::draw;
    lastVelocity = n.velocity;
    audition (n.pitch, n.velocity);
}

void NotesView::mouseDrag (const juce::MouseEvent& e)
{
    if (source == nullptr || laneStack->mouseDrag (e) || lines.mouseDrag (e))
        return;
    const auto dx = xToBeat ((float) e.x) - xToBeat ((float) dragFrom.x);

    switch (drag)
    {
        case Drag::keys:
            if (const auto pitch = yToPitch (e.y); pitch != lastAuditioned)
                hearKey (pitch);
            return;

        case Drag::playhead:
            dragPlayheadTo (xToBeat ((float) e.x), e.mods.isAltDown());
            return;

        case Drag::ruler:
            if (e.getDistanceFromDragStart() > clickSlop)   // a time selection: every row, and the lanes' points
            {
                const auto a = std::max (0.0, snap (xToBeat ((float) dragFrom.x))), b = std::max (0.0, snap (xToBeat ((float) e.x)));
                selectTime ({ std::min (a, b), std::max (a, b), true });
            }
            return;

        case Drag::loopMove:
        case Drag::loopStart:
        case Drag::loopEnd:
        {
            // Snapped, at least a grid step (or a 64th) long.
            const auto shortest = minLength();
            auto loop = loopFrom;
            if (drag == Drag::loopMove)
                loop = loop.movedToStartAt (std::max (0.0, snap (loopFrom.getStart() + dx)));
            else if (drag == Drag::loopStart)
                loop = loop.withStart (juce::jlimit (0.0, loopFrom.getEnd() - shortest, snap (loopFrom.getStart() + dx)));
            else
                loop = loop.withEnd (std::max (loopFrom.getStart() + shortest, snap (loopFrom.getEnd() + dx)));
            if (loop != source->loop())
                source->setLoop (loop);
            return;
        }

        case Drag::clipStart:
        case Drag::clipEnd:
        {
            // The clip's start or end, as the arrangement trims it: its notes stay where they are in the song.
            auto* edited = dynamic_cast<ClipNotes*> (source.get());
            if (edited == nullptr)
                return;
            auto& clip = edited->getClip();
            const auto offset = source->songOffset();
            auto& tempo = edit.tempoSequence;
            const auto at = [&] (double beat) { return tempo.toTime (te::BeatPosition::fromBeats (beat + offset)); };
            const auto was = drag == Drag::clipEnd ? clipFrom.getEnd() : clipFrom.getStart();
            const auto to = at (snap (tempo.toBeats (was).inBeats() - offset + dx));
            const auto shortest = at (minLength()) - at (0.0);
            if (drag == Drag::clipEnd)
                moveEnd (clip, to, shortest);
            else
                clip.setStart (te::TimePosition::fromSeconds (trimmedStart (to.inSeconds(), clipFrom, shortest.inSeconds())), true, false);
            return;
        }

        case Drag::move:
        {
            auto beats = snap (anchor.start + dx) - anchor.start;
            auto semitones = yToPitch (e.y) - yToPitch (dragFrom.y);
            if (e.mods.isShiftDown())   // locks whichever way the drag has gone less (automation points' rule)
            {
                if (std::abs (e.x - dragFrom.x) >= std::abs (e.y - dragFrom.y))
                    semitones = 0;
                else
                    beats = 0.0;
            }
            preview = wwd::moved (writtenOf (dragged), beats, semitones, source->pitches());
            if (semitones != 0)
                preview = onScale (std::move (preview), 0);
            if (preview.empty())   // a time selection with no notes: it moves alone
            {
                movedBeats = std::max (beats, -pinFrom.span.start);
                break;
            }
            movedBeats = preview.front().start - dragged.front().written.start;
            break;
        }

        case Drag::paint:
        {
            const auto from = std::max (0.0, snap (xToBeat ((float) dragFrom.x), true));
            const auto step = tools.penStepBeats (valueStep());
            const auto length = tools.newLength == NoteToolOptions::Length::lastDrawn && lastLength <= 0.0 ? step : newNoteLength (from);
            adding = wwd::paint (from, std::max (from, xToBeat ((float) e.x)), step, length, drawnPitch (dragFrom.y), defaultVelocity);
            for (size_t i = 0; i < adding.size(); ++i)
                adding[i].velocity = newNoteVelocity ((int) i);
            if (adding.front().pitch != lastAuditioned)
                audition (adding.front().pitch);
            break;
        }

        case Drag::line:   // the note's line gets a point where it was pressed, which goes with the mouse
            if (const auto* n = findNote (lineNote); n != nullptr && e.getDistanceFromDragStart() > clickSlop)
            {
                drag = Drag::none;
                lines.drawPoint (e.withNewPosition (dragFrom), laneOf (lineNote), lineGeometry (*n));
                refresh();
                lines.mouseDrag (e);
            }
            return;

        case Drag::split:   // one way to cut: a click (9.11 f, playtest 3)
            break;

        case Drag::erase:
        {
            Drag mode = Drag::none;
            if (const auto* n = noteAt (e.getPosition(), mode); n != nullptr && (! tools.onePitch || n->playing.pitch == yToPitch (dragFrom.y)))
                erasing.insert (n->adjusted.id);
            break;
        }

        case Drag::spanStart:
        case Drag::spanEnd:
        {
            // Stretch: the selected notes scale in time, holding the other side (Logic's time handles).
            const auto from = pinFrom.span;
            auto to = from;
            if (drag == Drag::spanEnd)
                to.end = std::max (to.start + minLength(), snap (from.end + dx));
            else
                to.start = juce::jlimit (0.0, to.end - minLength(), snap (from.start + dx));
            pin = { to, selected, shownKey };
            preview = stretchSpan (writtenOf (dragged), from, to).changed;
            break;
        }

        case Drag::draw:
            // A note being drawn: once the mouse moves, its end follows it, longer or shorter (the wheel steps it too).
            if (std::abs (e.getDistanceFromDragStartX()) > clickSlop)
                drawnLength = std::max (minLength(), snap (xToBeat ((float) e.x)) - anchor.start);
            preview = writtenOf (dragged);
            for (auto& n : preview)
                n.length = drawnLength;
            break;

        case Drag::resizeEnd:
        {
            const auto minLen = minLength();
            const auto end = snap (anchor.start + anchor.length + dx);
            const auto delta = std::max (end, anchor.start + minLen) - (anchor.start + anchor.length);
            preview = writtenOf (dragged);
            for (auto& n : preview)
                n.length = std::max (minLen, n.length + delta);
            break;
        }

        case Drag::resizeStart:
        {
            const auto minLen = minLength();
            const auto delta = std::min (snap (anchor.start + dx), anchor.start + anchor.length - minLen) - anchor.start;
            preview = writtenOf (dragged);
            for (auto& n : preview)
            {
                const auto end = n.start + n.length;
                n.start = std::clamp (n.start + delta, 0.0, end - minLen);
                n.length = end - n.start;
            }
            break;
        }

        case Drag::box:
        {
            box = juce::Rectangle<int> (dragFrom, e.getPosition()).getIntersection (gridArea());
            selected = boxKeeps;
            for (const auto& s : stages)
                if (noteBounds (s.playing).intersects (box.toFloat()))
                    selected.insert (s.adjusted.id);
            break;
        }

        case Drag::velocity:
        {
            const auto inner = stalkArea().toFloat();
            const auto fine = e.mods.isCommandDown() ? fineDrag : 1.0f;
            const auto delta = juce::roundToInt ((float) (dragFrom.y - e.y) * fine * 127.0f / inner.getHeight());
            preview.clear();
            for (const auto& s : dragged)
                preview.push_back (playingAt (s, stalkKind, laneValueOf (s.playing, stalkKind) + delta));
            break;
        }

        case Drag::velocityDraw:
        {
            // The pen's points from the press to here (the shapes end on the grid); each note they span takes their
            // value at its start.
            const auto inner = stalkArea().toFloat();
            velocityPath.push_back ({ std::max (0.0, xToBeat ((float) e.x)), juce::jlimit (0.0f, 1.0f, (inner.getBottom() - (float) e.y) / inner.getHeight()), 0.0f, false });
            auto path = velocityPath;
            if (tools.pen != PenShape::free && ! e.mods.isAltDown())
                path.back().time = std::max (0.0, snap (path.back().time));
            const auto drawn = penPoints (tools.pen, path, tools.penStepBeats (valueStep()), penSeed);
            preview.clear();
            if (drawn.empty())
                break;
            for (const auto& s : dragged)
                if (const auto at = s.playing.start; at >= drawn.front().time - 1.0e-9 && at <= drawn.back().time + 1.0e-9)
                    preview.push_back (playingAt (s, stalkKind, juce::jlimit (1, 127, juce::roundToInt (wwd::valueAt (drawn, at) * 127.0f))));
            break;
        }

        case Drag::velocityErase:   // Erase: stalks under the drag go back to the default velocity
        case Drag::velocityLine:
        {
            // Every note whose stalk the line crosses takes the line's value there.
            const auto inner = stalkArea().toFloat();
            const auto valueAt = [&] (float y) { return juce::jlimit (1, 127, juce::roundToInt ((inner.getBottom() - y) / inner.getHeight() * 127.0f)); };
            const auto x1 = (float) std::min (dragFrom.x, e.x), x2 = (float) std::max (dragFrom.x, e.x);
            preview.clear();
            for (const auto& s : dragged)
            {
                const auto x = beatToX (s.playing.start);
                if (x < x1 || x > x2)
                    continue;
                const auto t = x2 > x1 ? (x - (float) dragFrom.x) / (float) (e.x - dragFrom.x) : 0.0f;
                preview.push_back (playingAt (s, stalkKind, drag == Drag::velocityErase ? stalkDefault (stalkKind) : valueAt ((float) dragFrom.y + t * (float) (e.y - dragFrom.y))));
            }
            break;
        }

        case Drag::none:
            return;
    }
    stage();
    if (const auto* n = drag == Drag::move ? findNote (anchor.id) : nullptr; n != nullptr && n->playing.pitch != lastAuditioned && tools.hearMoves)
        audition (n->playing.pitch, n->playing.velocity);
    portal->refresh();   // its fields follow
    repaint();
}

void NotesView::mouseUp (const juce::MouseEvent& e)
{
    if (lines.mouseUp (e))
    {
        refresh();
        return;
    }
    if (laneStack->mouseUp (e))
    {
        repaint();
        return;
    }
    const auto out = std::exchange (takesOut, 0);
    if (out != 0 && ! e.mouseWasDraggedSinceMouseDown())
    {
        selected.erase (out);
    }
    else if (source != nullptr)
    {
        const auto clicked = e.getDistanceFromDragStart() <= clickSlop;
        if ((drag == Drag::ruler || drag == Drag::clipStart || drag == Drag::clipEnd) && clicked)
            dragPlayheadTo (xToBeat ((float) dragFrom.x), e.mods.isAltDown());   // a click in the ruler moves the playhead; one on the grid never does
        else if (drag == Drag::paint && ! adding.empty())
        {
            begin();
            selected.clear();
            for (const auto& n : adding)
                selected.insert (source->add (n));
        }
        else if (drag == Drag::erase && ! erasing.empty())
        {
            begin();
            source->remove ({ erasing.begin(), erasing.end() });
        }
        else if (drag == Drag::spanStart || drag == Drag::spanEnd)
        {
            // Stretch: the notes, and a time selection's points, scale in time as one undo step with the span.
            const auto to = pin.span, from = pinFrom.span;
            pin = stretchPinned ? pinFrom : SpanPin {};   // as it was: a derived span stays derived
            if (! (to == from))
            {
                begin();
                saveWritten (preview);
                if (auto* clip = controllerClip(); clip != nullptr && to.wholeTime)
                    stretchControllers (*clip, { from.start, from.end }, { to.start, to.end });
                pinSpan (to, &pinFrom);
            }
        }
        else if (drag == Drag::move && dragged.empty() && movedBeats != 0.0 && pin.holds (selected, shownKey))
        {
            // A time selection with no notes, moved: its points go with it.
            begin();
            moveTimePoints (pin.span, movedBeats);
            pinSpan (pin.span.movedBy (movedBeats), &pinFrom);
        }
        else if ((drag == Drag::clipStart || drag == Drag::clipEnd) && ! clicked)
        {
            // A trim that reaches a neighbour cuts it back, as the arrangement's trims do (same undo step).
            if (auto* edited = dynamic_cast<ClipNotes*> (source.get()))
                overwriteUnder (edited->getClip());
        }
        else if (drag == Drag::split)
        {
            // A click cuts the note nearest the pointer's row that sounds there (and, if it's selected, every selected
            // note under that time); Shift cuts every note at that point (9.11 f). A drag cuts nothing.
            if (clicked)
            {
                if (const auto cut = splitEdit (splitTargets (dragFrom, splitBeat, cutsEvery (e.mods.isShiftDown())), splitBeat); ! cut.empty())
                {
                    begin();
                    saveWritten (cut.changed);
                    wwd::apply (*source, { {}, cut.added, {} });
                }
            }
        }
        else if (! preview.empty() && preview != writtenOf (dragged))
        {
            if (drag != Drag::draw)   // a drawn note's stretch joins the step that drew it
                begin();
            const auto pinned = drag == Drag::move && pin.holds (selected, shownKey);
            saveWritten (preview);
            if (drag == Drag::draw || drag == Drag::resizeEnd || drag == Drag::resizeStart)
                for (const auto& n : preview)
                    if (n.id == anchor.id)
                        lastLength = n.length;
            for (const auto& n : preview)
                if (n.id == anchor.id)
                    lastVelocity = n.velocity;
            if (pinned)   // a pinned span goes with its notes (a time selection's points too)
            {
                moveTimePoints (pin.span, movedBeats);
                pinSpan (pin.span.movedBy (movedBeats), &pinFrom);
            }
        }
        else if (drag == Drag::draw)
        {
            lastLength = anchor.length;
        }
        else if (drag == Drag::move && preview.empty() && anchor.id != 0 && ! addsToSelection (e.mods))   // a click on one of several selected: it alone
        {
            selected = { anchor.id };
        }
    }
    drag = Drag::none;
    preview.clear();
    adding.clear();
    erasing.clear();
    box = {};
    refresh();
}

void NotesView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (source == nullptr)
        return;
    const auto delta = wheel.deltaY != 0.0f ? wheel.deltaY : wheel.deltaX;
    // While drawing in a lane, the wheel shapes the pen's step (a drawn note's length follows the mouse only).
    if (drag == Drag::velocityDraw || laneStack->isDrawing())
    {
        laneStack->wheelPen (delta, e.mods.isAltDown());
        toolsChanged();
        if (drag == Drag::velocityDraw)
            mouseDrag (e.withNewPosition (e.getPosition()));
        return;
    }
    // Over a lane's header while something is dragged: nothing (a lane resizing under a drag would move what's dragged).
    if (laneStack->headerArea().contains (e.getPosition()) && (drag != Drag::none || laneStack->isDragging()))
        return;
    const auto sideways = scrollDirection.isSideways (e.eventTime.toMilliseconds(), wheel.deltaX, wheel.deltaY) || e.mods.isShiftDown();
    if ((! sideways || e.mods.isAltDown()) && laneStack->mouseWheelMove (e, wheel))
        return;
    if ((e.mods.isCommandDown() && e.mods.isShiftDown()) || e.mods.isAltDown())
    {
        // Row height around the pitch under the mouse (Ctrl+Shift or Alt).
        const auto pitch = yToPitch (e.y);
        const auto before = pitchToY (pitch);
        rowZoom = juce::jlimit (0.5, 4.0, rowZoom * std::pow (1.5, delta));
        scrollY += (int) (pitchToY (pitch) - before);
    }
    else if (e.mods.isCommandDown())
    {
        // Time around the mouse.
        const auto beat = xToBeat ((float) e.x);
        pixelsPerBeat = juce::jlimit (4.0, 2000.0, pixelsPerBeat * std::pow (1.5, delta));
        viewStart = beat - (e.x - gridArea().getX()) / pixelsPerBeat;
        followHeld = true;
    }
    else if (sideways)
    {
        const auto along = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? wheel.deltaX : wheel.deltaY;   // Shift turns some wheels sideways
        viewStart = std::max (source->range().getStart() - 4.0, viewStart - along * 200.0 / pixelsPerBeat);
        followHeld = true;
    }
    else
    {
        scrollY -= juce::roundToInt (wheel.deltaY * 10.0f * (float) rowHeight());
    }
    clampScroll();
    repaint();
}

bool NotesView::keyPressed (const juce::KeyPress& key)
{
    if (dock.isDragging() && key == juce::KeyPress::escapeKey)   // a part stays where it was
    {
        dock.cancel();
        return true;
    }
    if (key == juce::KeyPress::escapeKey && laneStack->cancelMove())
    {
        return true;
    }
    if (auto* learn = key == juce::KeyPress::escapeKey ? ControlLearn::of (edit) : nullptr; learn != nullptr && learn->cancelMapping())
        return true;
    if (key == juce::KeyPress::escapeKey && source != nullptr)
    {
        // Esc: clears the selection, else goes back to the Pointer.
        borrow = {};
        if (! linePoints.isEmpty())
        {
            clearLine();
            repaint();
            return true;
        }
        if (! span().isEmpty())
        {
            clearSpan();
            selected.clear();
            refresh();   // Properties says what's selected
            return true;
        }
        if (tool != Tool::pointer)
        {
            setTool (Tool::pointer);
            return true;
        }
        return false;
    }
    if (source == nullptr || selected.empty())
        return false;
    const auto octave = key.getModifiers().isShiftDown() ? 12 : 1;
    const auto step = std::max (gridStep(), minLength());
    if (key.getKeyCode() == juce::KeyPress::upKey)    { moveSelection (0.0, octave); return true; }
    if (key.getKeyCode() == juce::KeyPress::downKey)  { moveSelection (0.0, -octave); return true; }
    if (key.getKeyCode() == juce::KeyPress::rightKey) { moveSelection (step, 0); return true; }
    if (key.getKeyCode() == juce::KeyPress::leftKey)  { moveSelection (-step, 0); return true; }
    return false;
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

void NotesView::quantize()
{
    if (source == nullptr)
        return;
    begin();
    auto options = adjustments->quantizeOptions();
    options.starts = notesSettingsOf (edit).quantizeAmount;
    commit (quantized (targets(), notePlace(), options));
    if (auto* clip = shownClip(); clip != nullptr && options.takesGrooveOff() && ! notes.empty())
        setGroove (*clip, {});
    refresh();
}

void NotesView::glue()
{
    applyEdit (wwd::glue (selectedNotes()));
}

//==============================================================================
// Note operations (midi-tools.md 9.4b)

int NotesView::laneValueOf (const Note& n, int kind)   { return kind == lanes::release ? n.release : n.velocity; }
int NotesView::stalkDefault (int kind)                 { return kind == lanes::release ? rangeOf (StepValue::release).defaultValue : defaultVelocity; }

void NotesView::setLaneValue (Note& n, int kind, int value)
{
    (kind == lanes::release ? n.release : n.velocity) = juce::jlimit (1, 127, value);
}

Note NotesView::playingAt (const NoteStages& s, int kind, int value)
{
    auto n = s.written;
    setLaneValue (n, kind, laneValueOf (n, kind) + value - laneValueOf (s.playing, kind));
    return n;
}

std::vector<Note> NotesView::targets() const
{
    return selected.empty() ? notes : selectedNotes();
}

void NotesView::operateNow (const std::function<std::vector<Note> (const std::vector<Note>&)>& op)
{
    if (source == nullptr || notes.empty())
        return;
    begin();
    commit (op (targets()));
    refresh();
}

void NotesView::fixedLengthOperation()
{
    const auto step = valueStep();
    operateNow ([step] (const std::vector<Note>& some) { return fixedLength (some, step); });
}

void NotesView::removeOverlapsOperation()
{
    operateNow ([] (const std::vector<Note>& some) { return removeOverlaps (some); });
}

void NotesView::quantizeEnds()
{
    auto options = adjustments->quantizeOptions();
    options.ends = notesSettingsOf (edit).quantizeAmount;
    operateNow ([this, options] (const std::vector<Note>& some) { return quantized (some, notePlace(), options); });
}

void NotesView::humanizeNow()
{
    auto options = adjustments->humanizeOptions();   // DRAFT amounts: a player's looseness, not a mistake
    options.timing = { 10.0, TimeUnit::milliseconds };
    options.velocity = 8;
    operateNow ([this, options] (const std::vector<Note>& some) { return humanized (some, notePlace(), options, juce::Random::getSystemRandom().nextInt64()); });
}

void NotesView::muteNotes()
{
    operateNow ([] (const std::vector<Note>& some) { return muteToggled (some); });
}

//==============================================================================
// Pitch lines (note-lines.md)

const NoteStages* NotesView::findNote (NoteId id) const
{
    const auto found = std::find_if (stages.begin(), stages.end(), [id] (auto& s) { return s.adjusted.id == id; });
    return id != 0 && found != stages.end() ? &*found : nullptr;
}

bool NotesView::hasLines() const
{
    const auto some = targets();
    return std::any_of (some.begin(), some.end(), [] (auto& n) { return ! n.line.empty(); });
}

std::shared_ptr<const NoteLane> NotesView::laneOf (NoteId id) const
{
    return std::make_shared<NoteLane> (*shownClip(), id, ! namedLanes());
}

LaneGeometry NotesView::lineGeometry (const NoteStages& s) const
{
    // A semitone is a row, so a line reaches the row of the pitch it plays; its middle is the note's own. It's where the note
    // plays, its points' beats the clip's.
    const auto r = noteBounds (s.playing);
    const auto later = s.playing.start - s.adjusted.start;
    const auto height = 2.0f * lineRange * (float) rowHeight();
    return { r.withSizeKeepingCentre (r.getWidth(), height), r.getX(), r.getRight(),
             [this, later] (double beat) { return beatToX (beat + later); }, [this, later] (float x) { return xToBeat (x) - later; } };
}

const NoteStages* NotesView::lineTarget (juce::Point<int> p, bool& onLine) const
{
    onLine = false;
    if (shownClip() == nullptr)
        return nullptr;
    const auto isOn = [&] (const NoteStages& s) { return ! s.adjusted.line.empty() && lines.elementAt (*laneOf (s.adjusted.id), lineGeometry (s), p) != nullptr; };
    onLine = true;
    if (const auto* n = findNote (lineNote); n != nullptr && isOn (*n))   // the one being worked on first
        return n;
    for (auto n = stages.rbegin(); n != stages.rend(); ++n)
        if (isOn (*n))
            return &*n;
    onLine = false;
    Drag mode = Drag::none;
    return noteAt (p, mode);
}

bool NotesView::pressLine (const juce::MouseEvent& e)
{
    auto onLine = false;
    const auto* n = lineTarget (e.getPosition(), onLine);
    if (e.mods.isPopupMenu() && ! onLine)
        return false;
    if (n == nullptr)
    {
        const auto* last = findNote (lineNote);
        if (last == nullptr || last->adjusted.line.empty())
            return false;
        if (e.getNumberOfClicks() == 2)   // off every note, there's no line to add a point to
            return true;
        lines.mouseDown (e, laneOf (lineNote), lineGeometry (*last));   // empty grid: a box over the points of the line last pressed
        return true;
    }
    if (lineNote != n->adjusted.id)
        linePoints.clear();
    lineNote = n->adjusted.id;
    if (! selected.contains (lineNote))
    {
        selected = { lineNote };
        clearSpan();
    }
    if (onLine || e.getNumberOfClicks() == 2)
    {
        lines.mouseDown (e, laneOf (lineNote), lineGeometry (*n));
    }
    else   // on the note, off its line: a drag draws a point
    {
        linePoints.clear();
        drag = Drag::line;
    }
    repaint();
    return true;
}

void NotesView::paintLines (juce::Graphics& g) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto editing = tool == Tool::line && shownClip() != nullptr;
    const auto colour = t.partsOf (lines.element).selection.colour.value_or (t.roles.automationLine);
    for (const auto& s : stages)
    {
        const auto& n = s.playing;
        if (n.line.empty() || isErasing (s))
            continue;
        const auto geo = lineGeometry (s);
        if (geo.right < (float) gridArea().getX() || geo.left > (float) gridArea().getRight())
            continue;
        if (editing)
        {
            lines.paint (g, *laneOf (n.id), geo);
            continue;
        }
        juce::Path path;
        const auto steps = juce::jlimit (1, 512, juce::roundToInt ((geo.right - geo.left) / 2.0f));
        for (int i = 0; i <= steps; ++i)
        {
            const auto at = n.length * i / steps;
            const juce::Point<float> p (beatToX (n.start + at), geo.y (NoteLane::toLane (wwd::valueAt (n.line, at))));
            i == 0 ? path.startNewSubPath (p) : path.lineTo (p);
        }
        g.setColour (n.muted ? t.roles.automationOff : colour);
        g.strokePath (path, juce::PathStrokeType ((float) t.line * 1.5f));
    }
}

void NotesView::glide()
{
    const auto beats = std::max (NoteToolOptions::shortest, tools.glide.toBeats (timeScaleAt (viewStart)));
    operateNow ([this, beats] (const std::vector<Note>& some) { return glideToNext (notes, some, beats); });
}

//==============================================================================
// Tools and ranges

void NotesView::setTool (Tool t)
{
    tool = t;
    if (tool != Tool::line)
        clearLine();
    toolRow->refresh();
    portal->refresh();   // Now shows this tool's options
    actions.onRun();     // menus' ticks
    juce::Desktop::getInstance().getMainMouseSource().triggerFakeMove();   // its pointer at once, before the mouse moves
    repaint();
}

bool NotesView::isActionKeyDown (const juce::String& id) const
{
    if (actions.keysOf == nullptr)
        return false;
    const auto mods = juce::ModifierKeys::getCurrentModifiersRealtime().withoutMouseButtons();
    for (const auto& k : actions.keysOf (id))
        if (juce::KeyPress::isKeyCurrentlyDown (k.getKeyCode()) && k.getModifiers().withoutMouseButtons() == mods)
            return true;
    return false;
}

void NotesView::chooseTool (Tool t, const juce::String& id)
{
    // Run by its key: remember the tool before, in case the key is held (key repeats change nothing). From a menu,
    // a button or the palette nothing is held, and the tool simply changes.
    const auto held = isActionKeyDown (id);
    if (held && borrow.id == id)
        return;
    const auto before = borrow.id.isNotEmpty() ? borrow.before : tool;   // a second key while one is held: back to the first's
    borrow = held ? Borrow { id, before, juce::Time::getMillisecondCounter() } : Borrow {};
    setTool (t);
}

bool NotesView::keyStateChanged (bool)
{
    if (borrow.id.isNotEmpty() && ! isActionKeyDown (borrow.id))
    {
        if (juce::Time::getMillisecondCounter() - borrow.since >= holdMs)
            setTool (borrow.before);   // a borrow: let go, back to the tool before
        borrow = {};
    }
    return false;
}

void NotesView::selectTime (NoteSpan s)
{
    selected.clear();
    laneStack->clearSelection();
    for (const auto& n : caught (notes, s))
        selected.insert (n.id);
    pinSpan (s);
}

NoteSpan NotesView::span() const
{
    if (pin.holds (selected, shownKey))
        return drag == Drag::move ? pin.span.movedBy (movedBeats) : pin.span;
    // The selected notes, as adjusted now, out to the grid: the line at or before the first start, at or after the last end.
    auto from = std::numeric_limits<double>::max(), to = std::numeric_limits<double>::lowest();
    for (const auto& s : stages)
        if (selected.contains (s.adjusted.id) && ! isErasing (s))
        {
            from = std::min (from, s.adjusted.start);
            to = std::max (to, s.adjusted.start + s.adjusted.length);
        }
    if (from > to)
        return {};
    // The zoom's grid, whatever the keys (Alt frees a drag, not the box); the Select tool's Align option can have the notes' own edges (9.11 e).
    const auto step = zoomStep();
    if (step <= 0.0 || alignToNotes())
        return { from, to, false };
    const auto offset = source->songOffset();
    const auto line = [&] (double beat) { return snapBeat (edit.tempoSequence, beat + offset, step, true) - offset; };
    return { line (from), line (to + step - 1.0e-9), false };
}

void NotesView::pinSpan (NoteSpan s, const SpanPin* before)
{
    const SpanPin after { s, selected, shownKey };
    if (before == nullptr)
    {
        restorePin (after);
        return;
    }
    juce::Component::SafePointer<NotesView> safe (this);
    edit.getUndoManager().perform (new SpanStep ([safe] (const SpanPin& p) { if (safe != nullptr) safe->restorePin (p); }, *before, after));
}

void NotesView::restorePin (const SpanPin& p)
{
    if (p.key != shownKey)   // the panel shows another clip now
        return;
    pin = p;
    selected = p.ids;
    repaint();
}

void NotesView::moveTimePoints (const NoteSpan& from, double beats)
{
    if (auto* clip = controllerClip(); clip != nullptr && from.wholeTime)
        moveControllers (*clip, { from.start, from.end }, beats);
}

juce::Rectangle<float> NotesView::spanZone() const
{
    const auto s = span();
    if (s.isEmpty() || ! (selected.size() > 1 || (s.wholeTime && pin.holds (selected, shownKey))))   // one note: no box
        return {};
    if (s.wholeTime)   // every row, and the lanes
        return juce::Rectangle<float>::leftTopRightBottom (beatToX (s.start), (float) rulerArea().getBottom(), beatToX (s.end), (float) timeArea().getBottom());
    juce::Rectangle<float> around;
    for (const auto& s : stages)
        if (selected.contains (s.adjusted.id) && ! isErasing (s))
            around = around.isEmpty() ? noteBounds (s.playing) : around.getUnion (noteBounds (s.playing));
    if (around.isEmpty())
        return {};
    return juce::Rectangle<float>::leftTopRightBottom (beatToX (s.start), around.getY(), beatToX (s.end), around.getBottom());
}

NotesView::Drag NotesView::spanEdgeAt (juce::Point<int> p) const
{
    const auto zone = spanZone();
    if (zone.isEmpty())
        return Drag::none;
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto y = (float) p.y;
    const auto inRuler = rulerArea().toFloat().contains (p.toFloat()) && (braceArea().isEmpty() || y < braceArea().getY());   // the brace keeps its own
    const auto inZone = span().wholeTime && y >= zone.getY() && y <= zone.getBottom() && (float) p.x >= (float) gridArea().getX();
    if (inRuler || inZone)
    {
        const auto grab = (float) t.size.edgeGrab;
        if (std::abs ((float) p.x - zone.getRight()) <= grab)
            return Drag::spanEnd;
        if (std::abs ((float) p.x - zone.getX()) <= grab)
            return Drag::spanStart;
        return Drag::none;
    }
    if (span().wholeTime)
        return Drag::none;
    const auto handles = spanHandles (t, zone);
    return handles[1].contains (p.toFloat()) ? Drag::spanEnd : handles[0].contains (p.toFloat()) ? Drag::spanStart : Drag::none;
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

void NotesView::addStalkItems (juce::PopupMenu& menu, int kind)
{
    juce::Component::SafePointer<NotesView> safe (this);
    const auto name = kind == lanes::velocity ? juce::String ("velocity") : juce::String ("release velocity");
    menu.addItem ("Reset " + name + " to " + juce::String (stalkDefault (kind)) + (selected.empty() ? " (every note)" : " (the selected notes)"), ! notes.empty(), false, [safe, kind]
    {
        if (safe == nullptr)
            return;
        safe->operateNow ([kind] (const std::vector<Note>& some)
        {
            auto out = some;
            for (auto& n : out)
                setLaneValue (n, kind, stalkDefault (kind));
            return out;
        });
    });
}

void NotesView::cropToClip()
{
    if (source == nullptr)
        return;
    const auto played = source->loop().isEmpty() ? source->range() : source->loop();
    auto cropped = cropTo (notes, played);
    if (cropped.empty())
        return;
    // What it cuts away can't come back from under an adjustment, so they become permanent first.
    begin();
    if (auto* clip = shownClip(); clip != nullptr && ! layersOf (*clip).empty())
    {
        makeAllPermanent (*clip, pass);
        cropped = cropTo (source->notes(), played);   // sources may have moved them
    }
    wwd::apply (*source, cropped);
    refresh();
}
} // namespace wwd
