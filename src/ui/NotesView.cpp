#include "NotesView.h"
#include "theme/Material.h"
#include "theme/ThemeText.h"
#include "engine/Beat.h"
#include "engine/Mixer.h"
#include "engine/Transport.h"
#include "theme/Elements.h"

namespace wwd
{
namespace
{
struct ToolInfo { NotesView::Tool tool; const char* action; };
const ToolInfo toolList[] = {
    { NotesView::Tool::pointer, "notes.pointerTool" }, { NotesView::Tool::draw, "notes.drawTool" },
    { NotesView::Tool::split, "notes.splitTool" },     { NotesView::Tool::erase, "notes.eraseTool" },
    { NotesView::Tool::range, "notes.rangeTool" },     { NotesView::Tool::listen, "notes.listenTool" },
};

/** A tool's icon in a unit square (DRAFT shapes, until M14's icon pass): stroked in the button's text colour. */
juce::Path toolIcon (NotesView::Tool tool)
{
    juce::Path p;
    switch (tool)
    {
        case NotesView::Tool::pointer:   // an arrow
            p.startNewSubPath (0.25f, 0.1f); p.lineTo (0.25f, 0.85f); p.lineTo (0.45f, 0.65f); p.lineTo (0.6f, 0.95f);
            p.lineTo (0.7f, 0.9f); p.lineTo (0.55f, 0.6f); p.lineTo (0.8f, 0.6f); p.closeSubPath();
            break;
        case NotesView::Tool::draw:      // a pencil
            p.startNewSubPath (0.15f, 0.85f); p.lineTo (0.2f, 0.65f); p.lineTo (0.7f, 0.15f); p.lineTo (0.85f, 0.3f);
            p.lineTo (0.35f, 0.8f); p.closeSubPath();
            break;
        case NotesView::Tool::split:     // a note cut by a line
            p.addRectangle (0.1f, 0.4f, 0.8f, 0.2f);
            p.startNewSubPath (0.5f, 0.1f); p.lineTo (0.5f, 0.9f);
            break;
        case NotesView::Tool::erase:     // an eraser
            p.startNewSubPath (0.1f, 0.6f); p.lineTo (0.5f, 0.2f); p.lineTo (0.9f, 0.6f); p.lineTo (0.65f, 0.85f);
            p.lineTo (0.35f, 0.85f); p.closeSubPath();
            p.startNewSubPath (0.3f, 0.4f); p.lineTo (0.7f, 0.8f);
            break;
        case NotesView::Tool::range:     // a bracketed stretch
            p.startNewSubPath (0.3f, 0.15f); p.lineTo (0.15f, 0.15f); p.lineTo (0.15f, 0.85f); p.lineTo (0.3f, 0.85f);
            p.startNewSubPath (0.7f, 0.15f); p.lineTo (0.85f, 0.15f); p.lineTo (0.85f, 0.85f); p.lineTo (0.7f, 0.85f);
            p.startNewSubPath (0.35f, 0.5f); p.lineTo (0.65f, 0.5f);
            break;
        case NotesView::Tool::listen:    // a speaker
            p.startNewSubPath (0.1f, 0.4f); p.lineTo (0.3f, 0.4f); p.lineTo (0.55f, 0.15f); p.lineTo (0.55f, 0.85f);
            p.lineTo (0.3f, 0.6f); p.lineTo (0.1f, 0.6f); p.closeSubPath();
            p.startNewSubPath (0.7f, 0.35f); p.quadraticTo (0.8f, 0.5f, 0.7f, 0.65f);
            p.startNewSubPath (0.8f, 0.2f); p.quadraticTo (0.98f, 0.5f, 0.8f, 0.8f);
            break;
    }
    return p;
}

class ToolButton final : public juce::TextButton
{
public:
    explicit ToolButton (NotesView::Tool t) : tool (t) { setWantsKeyboardFocus (false); }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto on = getToggleState();
        getLookAndFeel().drawButtonBackground (g, *this, findColour (on ? buttonOnColourId : buttonColourId), highlighted, down);
        const auto area = getLocalBounds().toFloat().reduced ((float) t.space.xs);
        const auto side = std::min (area.getWidth(), area.getHeight());
        auto icon = toolIcon (tool);
        icon.applyTransform (juce::AffineTransform::scale (side).translated (area.getCentreX() - side / 2, area.getCentreY() - side / 2));
        g.setColour (findColour (on ? textColourOnId : textColourOffId));
        g.strokePath (icon, juce::PathStrokeType ((float) t.line * 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const NotesView::Tool tool;
};
} // namespace

/** The slim row across the top of the panel (midi-tools.md): a button per tool, the current one lit. */
class NotesView::ToolRow final : public juce::Component
{
public:
    ToolRow (NotesView& v) : view (v), groove ([&v] { auto* c = dynamic_cast<ClipNotes*> (v.source.get()); return c != nullptr ? &c->getClip() : nullptr; }, v.actions, v)
    {
        tagElement (*this, "arrangement/notes/tools");
        addAndMakeVisible (groove);
        for (const auto& info : toolList)
        {
            auto* b = buttons.add (new ToolButton (info.tool));
            b->onClick = [this, t = info.tool] { view.setTool (t); };
            if (info.tool == NotesView::Tool::draw)   // its right-click: the shape it draws in controller lanes
                b->addMouseListener (this, false);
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
            buttons[i]->setTooltip (info->name + (key.isNotEmpty() ? "  (" + key + "; hold to borrow)" : juce::String()) + ". " + info->description + "."
                                    + (toolList[i].tool == Tool::draw ? " Right-click for the shape it draws in the lanes under the notes." : ""));
        }
        groove.refresh();
        repaint();
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().reduced (t.space.xs, t.space.xxs);
        groove.setBounds (area.removeFromRight (groove.idealWidth()));
        for (auto* b : buttons)
        {
            b->setBounds (area.removeFromLeft (area.getHeight() + t.space.s));
            area.removeFromLeft (t.space.xxs);
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        paintHeader (g, *this, t, getLocalBounds().toFloat(), "arrangement/notes/tools", Side::bottom);
        // What's open, named between the tools and the Groove button.
        if (view.source != nullptr && ! buttons.isEmpty() && groove.getX() > buttons.getLast()->getRight())
        {
            const auto free = juce::Rectangle<int>::leftTopRightBottom (buttons.getLast()->getRight(), 0, groove.getX(), getHeight()).reduced (t.space.s, 0);
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::small, view.source->name(), free.toFloat(), juce::Justification::centredRight);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && e.eventComponent != this)
            view.controllers->showPenMenu (*e.eventComponent);
    }

private:
    NotesView& view;
    juce::OwnedArray<ToolButton> buttons;
    GrooveButton groove;
};

NotesView::NotesView (te::Edit& e, Selection& s, SongWatcher& w, Actions& a) : edit (e), selection (s), watcher (w), actions (a)
{
    const auto hasNotes = [this] { return ! selected.empty() || ! range.isEmpty() || controllers->hasSelection(); };
    const auto hasSource = [this] { return source != nullptr; };
    handle ("edit.delete", [this] { deleteSelection(); }, hasNotes);
    handle ("edit.selectAll", [this] { selectAll(); }, hasSource);
    handle ("edit.copy", [this] { copy(); }, hasNotes);
    handle ("edit.cut", [this] { cut(); }, hasNotes);
    handle ("edit.paste", [this] { paste(); }, [this] { return source != nullptr && (! clipboard.empty() || ! controllerClipboard.empty() || (controllers->hasSelection() && controllers->canPaste())); });
    handle ("edit.duplicate", [this] { duplicate(); }, hasNotes);
    handle ("edit.quantize", [this] { quantize(); }, hasSource);
    handle ("notes.glue", [this] { glue(); }, [this] { return selected.size() > 1; });
    const auto hasAnyNotes = [this] { return source != nullptr && ! notes.empty(); };
    handle ("notes.humanize", [this] { humanize(); }, hasAnyNotes);
    handle ("notes.velocity", [this] { velocityOperation(); }, hasAnyNotes);
    handle ("notes.legato", [this] { legatoOperation(); }, hasAnyNotes);
    handle ("notes.fixedLength", [this] { fixedLengthOperation(); }, hasAnyNotes);
    handle ("notes.removeOverlaps", [this] { removeOverlapsOperation(); }, hasAnyNotes);
    handle ("notes.quantizeEnds", [this] { quantizeEnds(); }, hasAnyNotes);
    handle ("notes.mute", [this] { muteNotes(); }, hasAnyNotes);
    // The groove is the clip's (the app's handlers take selected clips).
    const auto editedClip = [this] { auto* c = dynamic_cast<ClipNotes*> (source.get()); return c != nullptr ? &c->getClip() : nullptr; };
    handle ("notes.extractGroove", [this, editedClip] { begin(); extractGroove (*editedClip()); }, hasAnyNotes);
    handle ("notes.commitGroove", [this, editedClip] { begin(); commitGroove (*editedClip()); refresh(); },
            [editedClip] { return editedClip() != nullptr && ! grooveOf (*editedClip()).isOff(); });
    for (const auto& info : toolList)
        handle (info.action, [this, info] { chooseTool (info.tool, info.action); }, hasSource, [this, info] { return tool == info.tool; });
    // Loop playback over a range: the song's loop over its time (the app's handler takes selected clips).
    handle ("clip.loopPlayback", [this]
    {
        // The range, else the selected notes' span, else what the clip shows.
        auto span = juce::Range<double> (range.start, range.end);
        if (range.isEmpty())
        {
            span = source->range();
            if (const auto some = selectedNotes(); ! some.empty())
            {
                span = { some.front().start, some.front().start };
                for (const auto& n : some)
                    span = span.getUnionWith ({ n.start, n.start + n.length });
            }
        }
        auto& tempo = edit.tempoSequence;
        const auto at = [&] (double beat) { return tempo.toTime (te::BeatPosition::fromBeats (beat + source->songOffset())); };
        setLoop (edit, { at (span.getStart()), at (span.getEnd()) });
    }, hasSource);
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
    gridButton.setTooltip ("Grid: what notes snap to (the arrangement's too). Hold Alt for free.");
    gridButton.onClick = [this] { gridMenu (edit).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (gridButton)); };
    ControllerLanes::Host host;
    host.toX = [this] (double beat) { return beatToX (beat); };
    host.toBeat = [this] (float x) { return xToBeat (x); };
    host.snap = [this] (double beat, const juce::ModifierKeys& mods) { return mods.isAltDown() ? beat : snap (beat); };
    host.step = [this] { return zoomStep(); };
    host.pointsSelected = [this]
    {
        selected.clear();
        clearRange();
    };
    host.movePlayhead = [this] (double beat)
    {
        if (source != nullptr && ! edit.getTransport().isRecording())
            edit.getTransport().setPosition (edit.tempoSequence.toTime (te::BeatPosition::fromBeats (beat + source->songOffset())));
    };
    host.beatText = [this] (double beat)
    {
        auto& tempo = edit.tempoSequence;
        const auto bb = tempo.toBarsAndBeats (tempo.toTime (te::BeatPosition::fromBeats (beat + (source != nullptr ? source->songOffset() : 0.0))));
        return juce::String (bb.bars + 1) + "." + juce::String (bb.getWholeBeats() + 1);
    };
    controllers = std::make_unique<ControllerLanes> (*this, actions, *this, std::move (host));
    toolRow = std::make_unique<ToolRow> (*this);
    addChildComponent (*toolRow);
    addChildComponent (laneButton);
    laneButton.setWantsKeyboardFocus (false);
    laneButton.setTooltip ("What the lane under the notes shows: how hard each note starts (Velocity), or how fast it's let go "
                           "(Release; most instruments ignore it).");   // DRAFT wording
    laneButton.onClick = [this]
    {
        juce::Component::SafePointer<NotesView> safe (this);
        const auto choose = [safe] (LaneValue v) { return [safe, v] { if (safe != nullptr) { safe->laneValue = v; safe->refresh(); } }; };
        juce::PopupMenu menu;
        menu.addItem ("Velocity", true, laneValue == LaneValue::velocity, choose (LaneValue::velocity));
        menu.addItem ("Release", true, laneValue == LaneValue::release, choose (LaneValue::release));
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (laneButton));
    };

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
    source = std::move (next);
    selected.clear();
    clearRange();
    drag = Drag::none;
    lastLength = 0.0;
    controllers->show (controllerClip());
    refresh();
    zoomToFit();
}

void NotesView::refresh()
{
    notes = source != nullptr ? source->notes() : std::vector<Note>();
    std::erase_if (selected, [this] (NoteId id)
    {
        return std::none_of (notes.begin(), notes.end(), [id] (const Note& n) { return n.id == id; });
    });
    findGhosts();
    gridButton.setButtonText (gridName (gridOf (edit)));
    hint.setVisible (source == nullptr);
    gridButton.setVisible (source != nullptr);
    toolRow->setVisible (source != nullptr);
    toolRow->refresh();
    laneButton.setVisible (source != nullptr);
    laneButton.setButtonText (juce::String (laneValue == LaneValue::velocity ? "Vel" : "Rel") + juce::String (juce::CharPointer_UTF8 (" \xe2\x96\xbe")));
    controllers->refresh();
    resized();   // the lanes shown may have changed the stack's height
    repaint();
}

void NotesView::findGhosts()
{
    ghosts.clear();
    if (source == nullptr || ! notesSettingsOf (edit).ghosts)
        return;
    auto* own = dynamic_cast<ClipNotes*> (source.get());
    const auto onBeatTrack = [] (te::Track* t) { return t != nullptr && isBeatTrack (*t); };   // drum notes aren't pitches
    if (own == nullptr || onBeatTrack (own->track()))
        return;
    for (auto* track : te::getAudioTracks (edit))
        for (auto* c : track->getClips())
        {
            auto* midi = dynamic_cast<te::MidiClip*> (c);
            if (midi == nullptr || midi == &own->getClip() || onBeatTrack (track))
                continue;
            for (const auto& played : playedNotes (*midi))   // what plays, a loop's repeats included
                ghosts.push_back ({ { 0, played.start - own->songOffset(), played.end - played.start, played.pitch, played.velocity },
                                    colourIndex (*track) });
        }
}

int NotesView::rootKey() const
{
    SamplerPlugin* sampler = nullptr;
    if (auto* track = source != nullptr && ! namedLanes() ? source->track() : nullptr)
        sampler = track->pluginList.findFirstPluginOfType<SamplerPlugin>();
    return sampler != nullptr ? juce::roundToInt (sampler->rootKey->getCurrentValue()) : -1;
}

void NotesView::zoomToFit()
{
    if (source == nullptr || gridArea().isEmpty())
        return;
    const auto shown = source->range();
    const auto length = std::max (4.0, shown.getLength());
    viewStart = shown.getStart();
    pixelsPerBeat = gridArea().getWidth() / length;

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

juce::Rectangle<int> NotesView::toolbarArea() const
{
    return getLocalBounds().withHeight (ThemeLookAndFeel::theme (*this).size.notesToolbar);
}

juce::Rectangle<int> NotesView::cornerArea() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return { 0, toolbarArea().getBottom(), namedLanes() ? t.size.beatRowName : t.size.notesKeys, t.size.ruler };   // a beat clip's row names: the Beat view's width
}

juce::Rectangle<int> NotesView::rulerArea() const
{
    const auto corner = cornerArea();
    return juce::Rectangle<int>::leftTopRightBottom (corner.getRight(), corner.getY(), getWidth(), corner.getBottom());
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

juce::Rectangle<int> NotesView::velocityArea() const
{
    // Never more than a quarter of the panel, so a short panel still shows notes; the controller lanes under it.
    const auto& t = ThemeLookAndFeel::theme (*this);
    return getLocalBounds().withTrimmedBottom (controllersArea().getHeight())
               .removeFromBottom (std::min (t.size.notesVelocity, getHeight() / 4)).withTrimmedLeft (cornerArea().getWidth());
}

juce::Rectangle<int> NotesView::controllersArea() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto height = controllers->heightFor (getHeight(), std::min (t.size.notesVelocity, getHeight() / 4));
    return getLocalBounds().removeFromBottom (height).withTrimmedLeft (cornerArea().getWidth());
}

te::MidiClip* NotesView::controllerClip() const
{
    auto* c = dynamic_cast<ClipNotes*> (source.get());
    return c != nullptr && ! namedLanes() ? &c->getClip() : nullptr;   // a beat clip has no controller lanes
}

juce::Rectangle<int> NotesView::keysArea() const
{
    return juce::Rectangle<int>::leftTopRightBottom (0, rulerArea().getBottom(), cornerArea().getRight(), velocityArea().getY());
}

juce::Rectangle<int> NotesView::gridArea() const
{
    return juce::Rectangle<int>::leftTopRightBottom (keysArea().getRight(), rulerArea().getBottom(), getWidth(), velocityArea().getY());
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
float NotesView::pitchToY (int pitch) const  { return (float) (gridArea().getY() + (highestPitch() - pitch) * rowHeight() - scrollY); }
int NotesView::yToPitch (int y) const
{
    return juce::jlimit (lowestPitch(), highestPitch(), highestPitch() - (int) std::floor ((double) (y - gridArea().getY() + scrollY) / rowHeight()));
}

juce::Rectangle<float> NotesView::noteBounds (const Note& n) const
{
    const auto x = beatToX (n.start);
    return { x, pitchToY (n.pitch), std::max (2.0f, beatToX (n.start + n.length) - x), (float) rowHeight() };
}

void NotesView::clampScroll()
{
    const auto total = (highestPitch() - lowestPitch() + 1) * rowHeight();
    scrollY = juce::jlimit (0, std::max (0, total - gridArea().getHeight()), scrollY);
}

double NotesView::gridStep() const
{
    const auto free = source != nullptr && juce::ModifierKeys::getCurrentModifiersRealtime().isAltDown();
    return free ? 0.0 : zoomStep();
}

double NotesView::zoomStep() const
{
    auto& tempo = edit.tempoSequence;
    const auto at = tempo.toTime (te::BeatPosition::fromBeats (viewStart + (source != nullptr ? source->songOffset() : 0.0)));
    const auto pixelsPerSecond = pixelsPerBeat * tempo.getBeatsPerSecondAt (at);
    return gridBeats (gridOf (edit), tempo, at, pixelsPerSecond, ThemeLookAndFeel::theme (*this).size.gridStep);
}

double NotesView::snap (double beat, bool floor) const
{
    const auto step = gridStep();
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

std::vector<Note> NotesView::shownNotes() const
{
    auto list = notes;
    for (const auto& p : preview)
        for (auto& n : list)
            if (n.id == p.id)
                n = p;
    std::erase_if (list, [this] (const Note& n) { return erasing.contains (n.id); });
    list.insert (list.end(), adding.begin(), adding.end());
    return list;
}

const Note* NotesView::noteAt (juce::Point<int> p, Drag& mode) const
{
    const auto edge = (float) ThemeLookAndFeel::theme (*this).size.edgeGrab;
    // The top-most (last drawn) first.
    for (auto it = notes.rbegin(); it != notes.rend(); ++it)
    {
        const auto r = noteBounds (*it);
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

void NotesView::moveSelection (double beats, int semitones)
{
    if (source == nullptr || selected.empty())
        return;
    begin();
    const auto now = selectedNotes();
    const auto after = wwd::moved (now, beats, semitones, source->pitches());
    commit (after);
    if (! range.isEmpty() && ! now.empty())
        range = range.movedBy (after.front().start - now.front().start, after.front().pitch - now.front().pitch);
    refresh();   // a second arrow before the song's next change must read these
    if (semitones != 0 && now.size() == 1)
        audition (juce::jlimit (lowestPitch(), highestPitch(), now.front().pitch + semitones), now.front().velocity);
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
    if (controllers->hasSelection())
    {
        controllers->deleteSelected();
        return;
    }
    if (source != nullptr && ! range.isEmpty())   // a range: notes starting inside go, one running into it is cut
    {
        selected.clear();
        begin();
        applyEdit (cutRange (notes, range));
        if (auto* clip = controllerClip(); clip != nullptr && range.allRows)   // over every row: the points in its time too
            deleteControllers (*clip, { range.start, range.end });
        return;
    }
    if (source == nullptr || selected.empty())
        return;
    begin();
    source->remove ({ selected.begin(), selected.end() });
    selected.clear();
    refresh();
}

void NotesView::selectAll()
{
    if (controllers->hasSelection())   // points selected: the rest of their lane's
    {
        controllers->selectAll();
        return;
    }
    for (const auto& n : notes)
        selected.insert (n.id);
    repaint();
}

void NotesView::copy()
{
    if (controllers->hasSelection())
    {
        controllers->copySelected();
        return;
    }
    controllerClipboard.clear();
    if (! range.isEmpty())
    {
        clipboard = copyRange (notes, range);
        if (auto* clip = controllerClip(); clip != nullptr && range.allRows)
            controllerClipboard = copyControllers (*clip, { range.start, range.end });
        return;
    }
    clipboard = selectedNotes();
    if (clipboard.empty())
        return;
    const auto first = std::min_element (clipboard.begin(), clipboard.end(), [] (auto& a, auto& b) { return a.start < b.start; })->start;
    for (auto& n : clipboard)
        n.start -= first;
}

void NotesView::paste()
{
    const auto points = controllers->hasSelection() && controllers->canPaste();
    if (source == nullptr || (clipboard.empty() && controllerClipboard.empty() && ! points))
        return;
    const auto at = edit.tempoSequence.toBeats (edit.getTransport().getPosition()).inBeats() - source->songOffset();
    if (points)   // points selected: the copied points into their lane, at the playhead
    {
        controllers->pasteAt (std::max (0.0, snap (at)));
        return;
    }
    begin();
    selected.clear();
    const auto start = std::max (0.0, snap (at));
    for (auto n : clipboard)
    {
        n.start += start;
        selected.insert (source->add (n));
    }
    if (auto* clip = controllerClip(); clip != nullptr && ! controllerClipboard.empty())
        pasteControllers (*clip, controllerClipboard, start);
    refresh();
}

void NotesView::duplicate()
{
    if (controllers->hasSelection())
    {
        controllers->duplicateSelected();
        return;
    }
    if (source != nullptr && ! range.isEmpty())   // the range again right after itself, and the range moves onto it
    {
        const auto e = duplicateRange (notes, range);
        selected.clear();
        begin();
        applyEdit (e);
        if (auto* clip = controllerClip(); clip != nullptr && range.allRows)
            pasteControllers (*clip, copyControllers (*clip, { range.start, range.end }), range.end);
        setRange (range.movedBy (range.length(), 0));
        return;
    }
    const auto now = selectedNotes();
    if (source == nullptr || now.empty())
        return;
    double first = now.front().start, last = 0.0;
    for (const auto& n : now)
    {
        first = std::min (first, n.start);
        last = std::max (last, n.start + n.length);
    }
    // Right after the last one ends, on the grid, keeping their layout.
    const auto step = gridStep();
    auto offset = last - first;
    if (step > 0.0)
        offset = std::ceil (offset / step - 1e-9) * step;
    begin();
    selected.clear();
    for (auto n : now)
    {
        n.start += offset;
        selected.insert (source->add (n));
    }
    refresh();
}

//==============================================================================
// Layout and painting

void NotesView::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    gridButton.setBounds (cornerArea().reduced (t.space.xxs));
    toolRow->setBounds (toolbarArea());
    const auto lane = velocityArea();
    laneButton.setBounds (juce::Rectangle<int> (0, lane.getY(), lane.getX(), t.size.ruler).reduced (t.space.xxs));
    const auto stack = controllersArea();
    controllers->setBounds ({ 0, stack.getY(), stack.getX(), stack.getHeight() }, stack, { 0, lane.getY(), lane.getX(), lane.getHeight() });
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
    if (const auto* lanes = controllers->elementAt (p))
        return lanes;
    if (keysArea().contains (p))
        return "arrangement/notes/keys";
    if (velocityArea().contains (p))
        return "arrangement/notes/velocity";
    if (rulerArea().contains (p))
        return "arrangement/ruler";
    Drag mode = Drag::none;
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

    const auto grid = gridArea();
    const auto ruler = rulerArea();
    const auto keys = keysArea();
    const auto lane = velocityArea();
    const auto offset = source->songOffset();
    auto& tempo = edit.tempoSequence;

    // Rows: the lane, black keys shaded, a stronger line under every B (between octaves).
    g.setColour (t.roles.trackLane);
    g.fillRect (grid);
    controllers->paintWells (g);   // under the grid lines, which run down through every lane
    const auto bottom = (float) getHeight();   // the bottom of the lanes under the notes
    const auto rowH = rowHeight();
    const auto settings = notesSettingsOf (edit);
    const auto lanes = namedLanes();
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (grid);
        for (int pitch = yToPitch (grid.getBottom()); pitch <= yToPitch (grid.getY()); ++pitch)
        {
            const auto y = pitchToY (pitch);
            const auto row = juce::Rectangle<float> ((float) grid.getX(), y, (float) grid.getWidth(), (float) rowH);
            if (lanes ? (highestPitch() - pitch) % 2 == 1 : isBlackKey (pitch))   // a beat clip's lanes: every other one shaded
            {
                g.setColour (t.roles.notesRowBlack);
                g.fillRect (row);
            }
            if (! lanes && inScale (pitch, settings.scaleRoot, settings.scale))   // the song's scale, its root stronger (8.2)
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
    const auto fromBeat = viewStart, toBeat = xToBeat ((float) getWidth());
    if (const auto step = gridStep(); gridLines >= 2 && step > 0.0 && step * pixelsPerBeat >= t.size.gridStep)
    {
        g.setColour (t.roles.grid);   // counted from each bar's start, as snapping is
        for (auto b : gridLinesInBars (tempo, fromBeat + offset, toBeat + offset, step))
            g.fillRect (beatToX (b - offset), (float) grid.getY(), lw, bottom - (float) grid.getY());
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
            if (gridLines >= 1)
            {
                g.setColour (t.roles.gridBar);
                g.fillRect (x, (float) grid.getY(), lw, bottom - (float) grid.getY());
            }
            if (bar % every == 0 && x >= (float) ruler.getX())
            {
                g.setColour (t.roles.textMuted);
                ThemeText::draw (g, t, TextStyle::readout, juce::String (bar + 1),
                                 juce::Rectangle<float> (x + (float) t.space.xs, (float) ruler.getY(), (float) t.size.rulerStep, (float) ruler.getHeight()),
                                 juce::Justification::centredLeft);
            }
        }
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
    const auto trackColour = track != nullptr ? t.trackColour (colourIndex (*track)) : t.roles.clipMidiFill;
    const auto noteColour = part.trackColour ? trackColour : t.roles.clipMidiFill;
    const auto shown = shownNotes();
    const auto strength = [] (int velocity) { return juce::jmap ((float) velocity, 1.0f, 127.0f, 0.35f, 1.0f); };   // DRAFT
    const auto isSelected = [this] (const Note& n) { return selected.contains (n.id); };
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (grid);
        // Other clips' notes first, faint (the ghost element's fill), behind these.
        const auto& ghostPart = t.partsOf ("arrangement/notes/ghost").clip;
        for (const auto& ghost : ghosts)
        {
            const auto r = noteBounds (ghost.note).reduced (0.0f, lw);
            if (! r.intersects (grid.toFloat()))
                continue;
            const auto colour = ghostPart.trackColour ? t.trackColour (ghost.colourIndex) : t.roles.clipMidiFill;
            paintGlow (g, r, ghostPart.radius, colour, ghostPart.glow);
            g.setColour (colour.withMultipliedAlpha (ghostPart.fill));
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
            for (const auto& n : shown)
                if (loop.contains (n.start))
                    for (auto k = 1; n.start + k * loop.getLength() < end; ++k)
                    {
                        auto copy = n;
                        copy.start += k * loop.getLength();
                        copy.length = std::min (copy.length, end - copy.start);
                        const auto r = noteBounds (copy).reduced (0.0f, lw);
                        if (r.getX() > (float) grid.getRight())
                            break;
                        g.fillRoundedRectangle (r, ghostPart.radius);
                    }
        }
        for (const auto& n : shown)
        {
            const auto r = noteBounds (n).reduced (0.0f, lw);
            if (! r.intersects (grid.toFloat()))
                continue;
            // A muted note: hollow, its outline only (at least a line wide, so it shows in a theme with no outline).
            if (n.muted)
            {
                const auto outline = std::max (part.outline, lw);
                g.setColour (noteColour);
                g.drawRoundedRectangle (r.reduced (outline / 2), part.radius, outline);
                if (isSelected (n))
                    paintSelection (g, t, r, part.radius, "arrangement/notes/note");
                continue;
            }
            paintGlow (g, r, part.radius, noteColour, part.glow);
            g.setColour (noteColour.withMultipliedAlpha (strength (n.velocity)));
            g.fillRoundedRectangle (r, part.radius);
            if (part.outline > 0.0f)
            {
                g.setColour (noteColour);
                g.drawRoundedRectangle (r.reduced (part.outline / 2), part.radius, part.outline);
            }
            if (isSelected (n))
                paintSelection (g, t, r, part.radius, "arrangement/notes/note");
        }
    }

    // The controller lanes' curves and points, under the dimming, the range and the playhead as the notes are.
    controllers->paintCurves (g);

    // Outside the clip (or, when it loops, outside the loop: the repeats are drawn faint): dimmed, notes there included.
    const auto played = source->loop().isEmpty() ? source->range() : source->loop();
    g.setColour (t.roles.notesOutside);
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom ((float) grid.getX(), (float) grid.getY(),
                                                            juce::jlimit ((float) grid.getX(), (float) grid.getRight(), beatToX (played.getStart())), bottom));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jlimit ((float) grid.getX(), (float) grid.getRight(), beatToX (played.getEnd())),
                                                            (float) grid.getY(), (float) grid.getRight(), bottom));

    // The range: a shaded zone over its time and rows, the ruler marked across it, its edges in the range's colour.
    if (const auto zone = rangeZone(); ! zone.isEmpty())
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (grid.getUnion (lane).getUnion (ruler).getUnion (controllersArea()));
        // Over every row it runs up through the ruler as one zone; over chosen rows the ruler is marked apart.
        const auto everyRow = range.allRows;
        const auto shaded = everyRow ? zone.withTop ((float) ruler.getY()) : zone;
        const auto mark = zone.withY ((float) ruler.getY()).withHeight ((float) ruler.getHeight());
        g.setColour (t.roles.selectionBox);
        g.fillRect (shaded);
        if (! everyRow)
            g.fillRect (mark);
        paintSelection (g, t, shaded, 0.0f, "arrangement/notes/range");
        if (! everyRow)
        {
            g.setColour (t.partsOf ("arrangement/notes/range").selection.colour.value_or (t.roles.accent));
            g.fillRect (mark.getX(), mark.getY(), lw, mark.getHeight());
            g.fillRect (mark.getRight() - lw, mark.getY(), lw, mark.getHeight());
        }
    }

    // A Split drag's line, where the notes it crosses will be cut.
    if (drag == Drag::split && ! box.isEmpty())
    {
        g.setColour (t.partsOf ("arrangement/notes/range").selection.colour.value_or (t.roles.accent));
        g.fillRect (beatToX (splitBeat), (float) box.getY(), lw, (float) box.getHeight());
    }

    // The selection box.
    if (drag == Drag::box && ! box.isEmpty())
    {
        g.setColour (t.roles.selectionBox);
        g.fillRect (box);
        g.setColour (t.roles.accent);
        g.drawRect (box.toFloat(), lw);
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
        for (int pitch = yToPitch (keys.getBottom()); pitch <= yToPitch (keys.getY()); ++pitch)
        {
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
    paintHeader (g, *this, t, cornerArea().toFloat(), "arrangement/header", Side::right);

    // Velocity (or release): a stalk per note, as tall as its value. Its header under the keys holds the chooser.
    paintHeader (g, *this, t, juce::Rectangle<int> (0, lane.getY(), lane.getX(), lane.getHeight()).toFloat(), "arrangement/header", Side::right);
    paintRuler (g, *this, t, lane.toFloat(), "arrangement/notes/velocity");
    paintDivider (g, *this, t, lane.toFloat(), Side::top);
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (lane);
        const auto inner = lane.toFloat().reduced (0.0f, (float) t.space.xs);
        const auto dot = (float) t.space.xs + lw;
        const auto selectionColour = t.partsOf ("arrangement/notes/note").selection.colour.value_or (t.roles.accent);
        for (const auto& n : shown)
        {
            const auto x = beatToX (n.start);
            if (x < (float) lane.getX() - dot || x > (float) lane.getRight() + dot)
                continue;
            const auto top = inner.getBottom() - inner.getHeight() * (float) laneValueOf (n) / 127.0f;
            g.setColour (isSelected (n) ? selectionColour : noteColour);
            if (n.muted)   // hollow, as its note is
            {
                g.fillRect (x + lw / 2, top, lw, inner.getBottom() - top);
                g.drawEllipse (x + lw - dot + lw / 2, top - dot + lw / 2, 2 * dot - lw, 2 * dot - lw, lw);
                continue;
            }
            g.fillRect (x, top, lw * 2, inner.getBottom() - top);
            g.fillEllipse (x + lw - dot, top - dot, 2 * dot, 2 * dot);
        }
    }

    // The value being dragged, by the anchor's stalk.
    if (drag == Drag::velocity)
        for (const auto& n : preview)
            if (n.id == anchor.id)
            {
                g.setColour (t.roles.textPrimary);
                ThemeText::draw (g, t, TextStyle::readout, juce::String (laneValueOf (n)),
                                 juce::Rectangle<float> (beatToX (n.start) + (float) t.space.s, (float) lane.getY(), (float) t.size.rulerStep, (float) t.size.row),
                                 juce::Justification::centredLeft);
            }

    // The playhead.
    if (playheadX >= (float) grid.getX())
    {
        const auto& ph = t.partsOf ("arrangement/playhead").playhead;
        g.setColour (t.roles.playhead);
        g.fillRect (playheadX, (float) ruler.getY(), ph.width, bottom - (float) ruler.getY());
    }
}

void NotesView::updatePlayhead()
{
    float x = -1.0f;
    if (source != nullptr)
    {
        const auto beat = edit.tempoSequence.toBeats (edit.getTransport().getPosition()).inBeats() - source->songOffset();
        x = beatToX (beat);
        if (x < (float) gridArea().getX() || x > (float) getWidth())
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

void NotesView::mouseExit (const juce::MouseEvent&)   { controllers->mouseExit(); }

void NotesView::mouseMove (const juce::MouseEvent& e)
{
    Drag mode = Drag::none;
    if (source != nullptr && controllers->area().contains (e.getPosition()) && rangeEdgeAt (e.getPosition()) == Drag::none)
    {
        setTooltip (controllers->mouseMove (e, tool == Tool::draw ? ControllerLanes::Press::draw
                                                : tool == Tool::erase ? ControllerLanes::Press::erase : ControllerLanes::Press::edit));
        return;
    }
    controllers->mouseExit();
    if (rangeEdgeAt (e.getPosition()) != Drag::none)
    {
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setTooltip ("Drag the range's edge to stretch its notes in time. Snaps to the grid; hold Alt for free.");
        return;
    }
    if (gridArea().contains (e.getPosition()) && tool != Tool::pointer && ! (tool == Tool::draw && noteAt (e.getPosition(), mode) != nullptr))
    {
        // DRAFT cursors: JUCE's standard ones until M14's icon pass.
        const auto toolCursor = tool == Tool::draw ? juce::MouseCursor::CrosshairCursor : tool == Tool::split ? juce::MouseCursor::UpDownResizeCursor
                          : tool == Tool::erase ? juce::MouseCursor::PointingHandCursor : tool == Tool::range ? juce::MouseCursor::IBeamCursor
                          : juce::MouseCursor::DraggingHandCursor;
        setMouseCursor (toolCursor);
        for (const auto& info : toolList)
            if (info.tool == tool)
                setTooltip (findAction (info.action)->description + ". Esc goes back to the Pointer.");
        return;
    }
    if (const auto* n = gridArea().contains (e.getPosition()) ? noteAt (e.getPosition(), mode) : nullptr)
    {
        setMouseCursor (mode == Drag::move ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::LeftRightResizeCursor);
        setTooltip (rowName (n->pitch) + "  velocity " + juce::String (n->velocity) + (n->muted ? "  (muted)" : "")
                    + ". Drag to move, drag an end to resize; Delete removes the selected.");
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
        setTooltip (rowName (yToPitch (e.y)) + ". Double-click to draw a note; drag to select (Ctrl adds); right-click for tools, quantize, scale and the grid.");
    else if (keysArea().contains (e.getPosition()))
        setTooltip (rowName (yToPitch (e.y)) + ". Click to hear it.");
    else if (velocityArea().contains (e.getPosition()))
        setTooltip (juce::String (laneValue == LaneValue::velocity ? "Velocity" : "Release velocity")
                    + ": drag a note's stalk up or down, or drag across to draw a line.");
    else if (rulerArea().contains (e.getPosition()))
        setTooltip ("Click to move the playhead; drag to select a range of bars (its edges stretch, Ctrl+D repeats it).");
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
    listening.clear();
    box = {};
    movedBeats = 0.0;
    movedSemitones = 0;
    dragFrom = e.getPosition();
    const auto p = e.getPosition();
    if (e.mods.isPopupMenu() && rulerArea().contains (p))
    {
        styleMenu::show (gridMenu (edit));
        return;
    }
    if (source == nullptr)
        return;
    if (e.mods.isPopupMenu() && ! gridArea().contains (p) && ! controllers->area().contains (p))
        return;
    if (keysArea().contains (p))
    {
        drag = Drag::keys;
        audition (yToPitch (e.y));
        return;
    }
    if (const auto brace = braceDragAt (p); brace != Drag::none)
    {
        begin();   // the whole drag is one undo step
        drag = brace;
        loopFrom = source->loop();
        return;
    }
    if (const auto edge = e.mods.isPopupMenu() ? Drag::none : rangeEdgeAt (p); edge != Drag::none)
    {
        // An edge of the range stretches its notes, holding the other edge.
        drag = edge;
        rangeFrom = range;
        dragNotes = notesIn (notes, range);
        return;
    }

    Drag mode = Drag::none;
    const auto* hit = gridArea().contains (p) ? noteAt (p, mode) : nullptr;
    const auto inRange = rangeZone().contains (p.toFloat());
    if (! inRange && ! (e.mods.isPopupMenu() && hit == nullptr))   // a press outside the range clears it
    {
        if (! range.isEmpty())
            selected.clear();
        clearRange();
    }

    if (controllers->area().contains (p))   // a controller lane: the tool decides (curve gestures, Draw's pen, Erase)
    {
        selected.clear();   // points are one selection, notes (and the range) another
        clearRange();
        controllers->mouseDown (e, tool == Tool::draw ? ControllerLanes::Press::draw
                                 : tool == Tool::erase ? ControllerLanes::Press::erase : ControllerLanes::Press::edit);
        repaint();
        return;
    }
    controllers->clearSelection();   // anywhere else: points are one selection, notes another
    if (rulerArea().contains (p))
    {
        drag = Drag::ruler;   // a click moves the playhead; a drag makes a range (Pointer, Range) or scrubs
        return;
    }
    if (velocityArea().contains (p))
    {
        if (tool == Tool::draw)   // the pen's shape sets the stalks it crosses
        {
            const auto inner = velocityArea().toFloat();
            const auto beat = std::max (0.0, xToBeat ((float) e.x));
            dragNotes = notes;
            penSeed = juce::Time::currentTimeMillis();
            velocityPath = { { e.mods.isAltDown() ? beat : snap (beat), juce::jlimit (0.0f, 1.0f, (inner.getBottom() - (float) e.y) / inner.getHeight()), 0.0f, false } };
            drag = Drag::velocityDraw;
            return;
        }
        if (tool == Tool::erase)
        {
            dragNotes = notes;
            drag = Drag::velocityErase;
            return;
        }
        // The stalk nearest the mouse, if one is close: drag it (and the selection, if it's selected).
        const Note* nearest = nullptr;
        for (const auto& n : notes)
            if (std::abs (beatToX (n.start) - (float) e.x) <= (float) ThemeLookAndFeel::theme (*this).size.edgeGrab
                && (nearest == nullptr || std::abs (beatToX (n.start) - (float) e.x) < std::abs (beatToX (nearest->start) - (float) e.x)))
                nearest = &n;
        if (nearest != nullptr)
        {
            anchor = *nearest;
            dragNotes = selected.contains (nearest->id) ? selectedNotes() : std::vector<Note> { *nearest };
            drag = Drag::velocity;
        }
        else
        {
            dragNotes = notes;
            drag = Drag::velocityLine;
        }
        return;
    }
    if (! gridArea().contains (p))
        return;

    if (e.mods.isPopupMenu())
    {
        // Right-click: the panel menu, about the note under the mouse (it joins nothing: it becomes the selection).
        if (hit != nullptr && ! selected.contains (hit->id))
            selected = { hit->id };
        repaint();
        showMenu();
        return;
    }

    switch (tool)
    {
        case Tool::split:
            drag = Drag::split;
            splitBeat = std::max (0.0, snap (xToBeat ((float) e.x)));
            return;
        case Tool::erase:
            drag = Drag::erase;
            if (hit != nullptr)
                erasing.insert (hit->id);
            repaint();
            return;
        case Tool::listen:
            drag = Drag::listen;
            mouseDrag (e);
            return;
        case Tool::range:
            drag = Drag::range;
            return;
        case Tool::draw:
            if (hit != nullptr && ! e.mods.isCommandDown())
                break;   // over a note the Pencil still grabs it (Pro Tools)
            if (hit == nullptr)
            {
                if (e.mods.isCommandDown())
                {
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
        case Tool::pointer:
            break;
    }

    if (e.getNumberOfClicks() == 2 && hit == nullptr && tool == Tool::pointer)
    {
        drawNote (e);   // ghosts included: they're behind the grid, not in its way (playtest 2026-12-11)
        return;
    }

    if (e.mods.isCommandDown() && hit != nullptr)
    {
        if (! selected.erase (hit->id))
            selected.insert (hit->id);
        repaint();
        return;
    }

    if (hit == nullptr)
    {
        if (inRange)
        {
            // Inside the range: drag its notes, and the range goes with them.
            anchor = { 0, range.start, 0.0, yToPitch (e.y), newVelocity };
            rangeFrom = range;
            dragNotes = notesIn (notes, range);
            drag = Drag::move;
            return;
        }
        // Empty grid: a drag boxes notes (Ctrl adds to the selection); a click without a drag selects none.
        drag = Drag::box;
        boxKeeps = e.mods.isCommandDown() ? selected : std::set<NoteId>();
        selected = boxKeeps;
        repaint();
        return;
    }

    if (! range.isEmpty() && ! range.holds (*hit))   // a note that isn't the range's: it becomes the selection
        clearRange();
    anchor = *hit;
    if (! selected.contains (hit->id))
        selected = { hit->id };
    dragNotes = selectedNotes();
    drag = mode;
    if (mode == Drag::move)
        audition (hit->pitch, hit->velocity);
    repaint();
}

void NotesView::drawNote (const juce::MouseEvent& e)
{
    // Draw a note there, as long as the last one; keep dragging to stretch it.
    const auto length = lastLength > 0.0 ? lastLength : minLength();
    Note n { 0, std::max (0.0, snap (xToBeat ((float) e.x), true)), length, yToPitch (e.y), newVelocity };
    if (! source->pitches().contains (n.pitch))
        return;
    begin();
    n.id = source->add (n);
    refresh();   // the new note is in `notes` before the drag stretches it
    selected = { n.id };
    anchor = n;
    dragNotes = { n };
    drag = Drag::draw;
    audition (n.pitch, n.velocity);
}

void NotesView::mouseDrag (const juce::MouseEvent& e)
{
    if (source == nullptr || controllers->mouseDrag (e))
        return;
    const auto dx = xToBeat ((float) e.x) - xToBeat ((float) dragFrom.x);

    switch (drag)
    {
        case Drag::keys:
            if (const auto pitch = yToPitch (e.y); pitch != lastAuditioned)
                audition (pitch);
            return;

        case Drag::ruler:
        {
            if ((tool == Tool::pointer || tool == Tool::range) && e.getDistanceFromDragStart() > clickSlop)
            {
                // A range over every row (and, from 9.4c, the lanes' points).
                const auto a = std::max (0.0, snap (xToBeat ((float) dragFrom.x))), b = std::max (0.0, snap (xToBeat ((float) e.x)));
                setRange ({ std::min (a, b), std::max (a, b) });
                return;
            }
            if (tool == Tool::pointer || tool == Tool::range || edit.getTransport().isRecording())
                return;
            const auto beat = std::max (0.0, xToBeat ((float) e.x) + source->songOffset());
            edit.getTransport().setPosition (edit.tempoSequence.toTime (te::BeatPosition::fromBeats (beat)));
            return;
        }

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
            preview = wwd::moved (dragNotes, beats, semitones, source->pitches());
            if (preview.empty())   // a range with no notes: it moves alone
            {
                movedBeats = std::max (beats, -rangeFrom.start);
                movedSemitones = semitones;
                range = rangeFrom.movedBy (movedBeats, movedSemitones);
                break;
            }
            movedBeats = preview.front().start - dragNotes.front().start;
            movedSemitones = preview.front().pitch - dragNotes.front().pitch;
            if (const auto pitch = anchor.pitch + movedSemitones; anchor.id != 0 && pitch != lastAuditioned)
                audition (pitch, anchor.velocity);
            break;
        }

        case Drag::paint:
        {
            const auto from = std::max (0.0, snap (xToBeat ((float) dragFrom.x), true));
            const auto step = gridStep() > 0.0 ? gridStep() : minLength();
            adding = wwd::paint (from, std::max (from, xToBeat ((float) e.x)), step, lastLength > 0.0 ? lastLength : step, yToPitch (dragFrom.y), newVelocity);
            if (adding.front().pitch != lastAuditioned)
                audition (adding.front().pitch);
            break;
        }

        case Drag::split:
            box = juce::Rectangle<int> (dragFrom, e.getPosition());
            break;

        case Drag::erase:
        {
            Drag mode = Drag::none;
            if (const auto* n = noteAt (e.getPosition(), mode))
                erasing.insert (n->id);
            break;
        }

        case Drag::listen:
        {
            // Every note under the mouse's time sounds as the mouse reaches it (FL's Playback).
            const auto beat = xToBeat ((float) e.x);
            std::set<NoteId> under;
            for (const auto& n : notes)
                if (n.start <= beat && beat < n.start + n.length)
                {
                    under.insert (n.id);
                    if (! listening.contains (n.id))
                        audition (n.pitch, n.velocity);
                }
            listening = under;
            return;
        }

        case Drag::range:
        {
            const auto a = std::max (0.0, snap (xToBeat ((float) dragFrom.x))), b = std::max (0.0, snap (xToBeat ((float) e.x)));
            const auto p1 = yToPitch (dragFrom.y), p2 = yToPitch (e.y);
            setRange ({ std::min (a, b), std::max (a, b), std::min (p1, p2), std::max (p1, p2), false });
            return;
        }

        case Drag::rangeStart:
        case Drag::rangeEnd:
        {
            // Stretch: the notes inside scale in time, holding the other edge (Live's stretch markers).
            auto to = rangeFrom;
            if (drag == Drag::rangeEnd)
                to.end = std::max (to.start + minLength(), snap (rangeFrom.end + dx));
            else
                to.start = juce::jlimit (0.0, to.end - minLength(), snap (rangeFrom.start + dx));
            range = to;
            preview = stretchRange (dragNotes, rangeFrom, to).changed;
            break;
        }

        case Drag::draw:
        case Drag::resizeEnd:
        {
            const auto minLen = minLength();
            const auto end = drag == Drag::draw ? std::max (snap (xToBeat ((float) e.x)), anchor.start + anchor.length)
                                                : snap (anchor.start + anchor.length + dx);
            const auto delta = std::max (end, anchor.start + minLen) - (anchor.start + anchor.length);
            preview = dragNotes;
            for (auto& n : preview)
                n.length = std::max (minLen, n.length + delta);
            break;
        }

        case Drag::resizeStart:
        {
            const auto minLen = minLength();
            const auto delta = std::min (snap (anchor.start + dx), anchor.start + anchor.length - minLen) - anchor.start;
            preview = dragNotes;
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
            for (const auto& n : notes)
                if (noteBounds (n).intersects (box.toFloat()))
                    selected.insert (n.id);
            break;
        }

        case Drag::velocity:
        {
            const auto inner = velocityArea().toFloat();
            const auto fine = e.mods.isCommandDown() ? 0.25f : 1.0f;
            const auto delta = juce::roundToInt ((float) (dragFrom.y - e.y) * fine * 127.0f / inner.getHeight());
            preview = dragNotes;
            for (auto& n : preview)
                setLaneValue (n, laneValueOf (n) + delta);
            break;
        }

        case Drag::velocityDraw:
        {
            // The pen's points from the press to here (the shapes end on the grid); each note they span takes their
            // value at its start.
            const auto inner = velocityArea().toFloat();
            velocityPath.push_back ({ std::max (0.0, xToBeat ((float) e.x)), juce::jlimit (0.0f, 1.0f, (inner.getBottom() - (float) e.y) / inner.getHeight()), 0.0f, false });
            auto path = velocityPath;
            if (controllers->pen != PenShape::free && ! e.mods.isAltDown())
                path.back().time = std::max (0.0, snap (path.back().time));
            const auto drawn = penPoints (controllers->pen, path, zoomStep(), penSeed);
            preview.clear();
            if (drawn.empty())
                break;
            for (auto n : dragNotes)
                if (n.start >= drawn.front().time - 1.0e-9 && n.start <= drawn.back().time + 1.0e-9)
                {
                    setLaneValue (n, juce::jlimit (1, 127, juce::roundToInt (wwd::valueAt (drawn, n.start) * 127.0f)));
                    preview.push_back (n);
                }
            break;
        }

        case Drag::velocityErase:   // Erase: stalks under the drag go back to the default velocity
        case Drag::velocityLine:
        {
            // Every note whose stalk the line crosses takes the line's value there.
            const auto inner = velocityArea().toFloat();
            const auto valueAt = [&] (float y) { return juce::jlimit (1, 127, juce::roundToInt ((inner.getBottom() - y) / inner.getHeight() * 127.0f)); };
            const auto x1 = (float) std::min (dragFrom.x, e.x), x2 = (float) std::max (dragFrom.x, e.x);
            preview.clear();
            for (auto n : dragNotes)
            {
                const auto x = beatToX (n.start);
                if (x < x1 || x > x2)
                    continue;
                const auto t = x2 > x1 ? (x - (float) dragFrom.x) / (float) (e.x - dragFrom.x) : 0.0f;
                setLaneValue (n, drag == Drag::velocityErase ? laneDefault() : valueAt ((float) dragFrom.y + t * (float) (e.y - dragFrom.y)));
                preview.push_back (n);
            }
            break;
        }

        case Drag::none:
            return;
    }
    repaint();
}

void NotesView::mouseUp (const juce::MouseEvent& e)
{
    if (controllers->mouseUp (e))
    {
        repaint();
        return;
    }
    if (source != nullptr)
    {
        const auto clicked = e.getDistanceFromDragStart() <= clickSlop;
        if (drag == Drag::ruler && clicked && ! edit.getTransport().isRecording())
        {
            const auto beat = std::max (0.0, xToBeat ((float) dragFrom.x) + source->songOffset());
            edit.getTransport().setPosition (edit.tempoSequence.toTime (te::BeatPosition::fromBeats (beat)));
        }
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
        else if ((drag == Drag::rangeStart || drag == Drag::rangeEnd) && ! (range == rangeFrom))
        {
            // Stretch: the notes, and over every row the points, scale in time as one undo step.
            begin();
            if (! preview.empty())
                commit (preview);
            if (auto* clip = controllerClip(); clip != nullptr && range.allRows)
                stretchControllers (*clip, { rangeFrom.start, rangeFrom.end }, { range.start, range.end });
        }
        else if (drag == Drag::split)
        {
            // A click splits the note under it (and, if it's selected, every selected note under that time); a drag
            // up or down splits every note the line crosses (FL's Slice).
            std::vector<Note> targets;
            Drag mode = Drag::none;
            if (const auto* hit = clicked ? noteAt (dragFrom, mode) : nullptr)
                targets = selected.contains (hit->id) ? selectedNotes() : std::vector<Note> { *hit };
            else if (! clicked)
                for (const auto& n : notes)
                    if (n.pitch <= std::max (yToPitch (dragFrom.y), yToPitch (e.y)) && n.pitch >= std::min (yToPitch (dragFrom.y), yToPitch (e.y)))
                        targets.push_back (n);
            applyEdit (split (targets, splitBeat));
        }
        else if (! preview.empty() && preview != dragNotes)
        {
            if (drag != Drag::draw)   // a drawn note's stretch joins the step that drew it
                begin();
            commit (preview);
            if (drag == Drag::draw || drag == Drag::resizeEnd || drag == Drag::resizeStart)
                for (const auto& n : preview)
                    if (n.id == anchor.id)
                        lastLength = n.length;
            if (drag == Drag::move && ! range.isEmpty())   // the range goes with its notes
                range = range.movedBy (movedBeats, movedSemitones);
        }
        else if (drag == Drag::draw)
        {
            lastLength = anchor.length;
        }
        else if (drag == Drag::move && preview.empty() && anchor.id != 0)   // a click on one of several selected: it alone
        {
            selected = { anchor.id };
            clearRange();
        }
    }
    drag = Drag::none;
    preview.clear();
    adding.clear();
    erasing.clear();
    listening.clear();
    box = {};
    refresh();
}

void NotesView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (source == nullptr || controllers->mouseWheelMove (e, wheel))
        return;
    const auto delta = wheel.deltaY != 0.0f ? wheel.deltaY : wheel.deltaX;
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
    }
    else if (e.mods.isShiftDown() || wheel.deltaX != 0.0f)
    {
        viewStart = std::max (source->range().getStart() - 4.0, viewStart - delta * 200.0 / pixelsPerBeat);
    }
    else
    {
        scrollY -= juce::roundToInt (delta * 10.0f * (float) rowHeight());
    }
    clampScroll();
    repaint();
}

bool NotesView::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && source != nullptr)
    {
        // Esc: clears the range, else goes back to the Pointer.
        borrow = {};
        if (! range.isEmpty())
        {
            clearRange();
            selected.clear();
            repaint();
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
    // The settings here are the song's (saved with it, not undoable), so the menu closes before the song can: `e`.
    auto* e = &edit;
    const auto now = notesSettingsOf (edit);
    const auto keyName = [] (int key) { return juce::MidiMessage::getMidiNoteName (key, true, false, 4); };
    const auto set = [e] (auto change) { return [e, change] { auto s = notesSettingsOf (*e); change (s); setNotesSettings (*e, s); }; };

    // Actions first; the grid, the amount and the scale are values (actions.md).
    juce::PopupMenu menu;
    juce::PopupMenu tools;
    for (const auto& info : toolList)
        actions.addTo (tools, info.action, this);
    menu.addSubMenu ("Tool", tools);
    juce::PopupMenu operations;
    for (const auto* id : { "notes.humanize", "notes.velocity", "notes.legato", "notes.fixedLength", "notes.removeOverlaps",
                            "notes.quantizeEnds", "notes.mute", "notes.glue" })
        actions.addTo (operations, id, this);
    operations.addSeparator();
    actions.addTo (operations, "notes.extractGroove", this);
    actions.addTo (operations, "notes.commitGroove", this);
    menu.addSubMenu ("Notes", operations);
    menu.addSeparator();
    actions.addTo (menu, "edit.delete", this);
    if (auto* clip = selection.getEditedClip(); clip != nullptr && clip->canLoop())
        actions.addTo (menu, "clip.loop", this);
    menu.addSeparator();
    menu.addSubMenu ("Grid", gridMenu (edit));
    menu.addSeparator();
    actions.addTo (menu, "edit.quantize", this);
    juce::PopupMenu amount;
    for (auto percent : { 100, 75, 50, 25 })
        amount.addItem (juce::String (percent) + "%", true, juce::roundToInt (now.quantizeAmount * 100) == percent,
                        set ([percent] (NotesSettings& s) { s.quantizeAmount = percent / 100.0; }));
    menu.addSubMenu ("Quantize amount", amount);
    actions.addTo (menu, "notes.quantizeInput", this);
    menu.addSeparator();
    juce::PopupMenu scale;
    scale.addItem ("No scale", true, now.scale < 0, set ([] (NotesSettings& s) { s.scale = -1; }));
    juce::PopupMenu root;
    for (int k = 0; k < 12; ++k)
        root.addItem (keyName (k), true, now.scaleRoot == k, set ([k] (NotesSettings& s) { s.scaleRoot = k; }));
    scale.addSubMenu ("Root: " + keyName (now.scaleRoot), root);
    scale.addSeparator();
    for (int i = 0; i < (int) scales().size(); ++i)
        scale.addItem (scales()[(size_t) i].name, true, now.scale == i, set ([i] (NotesSettings& s) { s.scale = i; }));
    menu.addSubMenu (now.scale < 0 ? juce::String ("Scale") : "Scale: " + keyName (now.scaleRoot) + " " + scales()[(size_t) now.scale].name, scale);
    actions.addTo (menu, "notes.ghosts", this);
    styleMenu::show (std::move (menu));
}

void NotesView::quantize()
{
    if (source == nullptr)
        return;
    const auto step = zoomStep() > 0.0 ? zoomStep() : 0.25;   // Off: 1/16
    const auto some = selected.empty() ? notes : selectedNotes();
    begin();
    commit (quantized (some, edit.tempoSequence, step, source->songOffset(), notesSettingsOf (edit).quantizeAmount));
    refresh();
}

void NotesView::glue()
{
    applyEdit (wwd::glue (selectedNotes()));
}

//==============================================================================
// Note operations (midi-tools.md 9.4b)

namespace
{
// The popups' last values, for the session (DRAFT defaults).
std::vector<double> humanizeLast { 10.0, 8.0 };   // timing: % of a 1/16; velocity: +-
std::vector<double> velocityLast { 0.0, 100.0 };  // add; scale %
std::vector<double> legatoLast { 0.0 };           // 1/128ths: negative a gap, positive an overlap

juce::String signedText (double v) { return (v > 0.0 ? "+" : "") + juce::String (juce::roundToInt (v)); }

/** "Gap 1/64", "Overlap 3/128", "None": 1/128ths reduced. */
juce::String gapText (double v)
{
    auto n = std::abs (juce::roundToInt (v)), d = 128;
    if (n == 0)
        return "None";
    while (n % 2 == 0)
        n /= 2, d /= 2;
    return juce::String (v < 0.0 ? "Gap " : "Overlap ") + juce::String (n) + "/" + juce::String (d);
}
} // namespace

int NotesView::laneValueOf (const Note& n) const   { return laneValue == LaneValue::velocity ? n.velocity : n.release; }
int NotesView::laneDefault() const                 { return laneValue == LaneValue::velocity ? newVelocity : rangeOf (StepValue::release).defaultValue; }

void NotesView::setLaneValue (Note& n, int value) const
{
    (laneValue == LaneValue::velocity ? n.velocity : n.release) = juce::jlimit (1, 127, value);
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

void NotesView::operate (const juce::String& title, std::vector<OperationCard::Amount> amounts, std::vector<double>& last,
                         std::function<std::vector<Note> (const std::vector<Note>&, const std::vector<double>&)> op)
{
    if (source == nullptr || notes.empty())
        return;
    for (size_t i = 0; i < amounts.size() && i < last.size(); ++i)
        amounts[i].value = last[i];
    drag = Drag::none;
    dragNotes = targets();
    preview = op (dragNotes, last);
    repaint();
    juce::Component::SafePointer<NotesView> safe (this);
    const auto shown = shownKey;   // if the panel shows another clip meanwhile, nothing is kept
    OperationCard::show (title, std::move (amounts),
                         [safe, op, &last] (const std::vector<double>& v)
                         {
                             last = v;
                             if (safe == nullptr)
                                 return;
                             safe->preview = op (safe->dragNotes, v);
                             safe->repaint();
                         },
                         [safe, shown] (bool keep)
                         {
                             if (safe == nullptr)
                                 return;
                             // Kept only if the notes it started from are still as they were (a recording or an
                             // undo meanwhile would be written over).
                             const auto unchanged = std::all_of (safe->dragNotes.begin(), safe->dragNotes.end(), [&] (const Note& d)
                             {
                                 return std::find (safe->notes.begin(), safe->notes.end(), d) != safe->notes.end();
                             });
                             if (keep && unchanged && safe->shownKey == shown && ! safe->preview.empty())
                             {
                                 safe->begin();
                                 safe->commit (safe->preview);
                             }
                             safe->preview.clear();
                             safe->refresh();
                         },
                         juce::Rectangle<int> (12, 12).withCentre (juce::Desktop::getMousePosition()));
}

void NotesView::humanize()
{
    const auto seed = juce::Random::getSystemRandom().nextInt64();   // each press rolls fresh randomness
    operate ("Humanize",
             { { "Timing", 0.0, 100.0, 1.0, 0.0, [] (double v) { return juce::String::fromUTF8 ("\xc2\xb1") + juce::String (juce::roundToInt (v)) + "% of a 1/16"; } },
               { "Velocity", 0.0, 30.0, 1.0, 0.0, [] (double v) { return juce::String::fromUTF8 ("\xc2\xb1") + juce::String (juce::roundToInt (v)); } } },
             humanizeLast,
             [seed] (const std::vector<Note>& some, const std::vector<double>& v) { return humanized (some, v[0] / 100.0, juce::roundToInt (v[1]), seed); });
}

void NotesView::velocityOperation()
{
    operate ("Velocity",
             { { "Add", -64.0, 64.0, 1.0, 0.0, signedText },
               { "Scale", 50.0, 150.0, 1.0, 100.0, [] (double v) { return juce::String (juce::roundToInt (v)) + "%"; } } },
             velocityLast,
             [] (const std::vector<Note>& some, const std::vector<double>& v) { return velocityScaled (some, juce::roundToInt (v[0]), juce::roundToInt (v[1])); });
}

void NotesView::legatoOperation()
{
    operate ("Legato", { { "Gap or overlap", -4.0, 4.0, 1.0, 0.0, gapText } }, legatoLast,
             [] (const std::vector<Note>& some, const std::vector<double>& v) { return legato (some, v[0] / 128.0 * 4.0); });
}

void NotesView::fixedLengthOperation()
{
    const auto step = zoomStep() > 0.0 ? zoomStep() : 0.25;   // Off: 1/16
    operateNow ([step] (const std::vector<Note>& some) { return fixedLength (some, step); });
}

void NotesView::removeOverlapsOperation()
{
    operateNow ([] (const std::vector<Note>& some) { return removeOverlaps (some); });
}

void NotesView::quantizeEnds()
{
    const auto step = zoomStep() > 0.0 ? zoomStep() : 0.25;
    const auto offset = source != nullptr ? source->songOffset() : 0.0;
    const auto amount = notesSettingsOf (edit).quantizeAmount;
    operateNow ([this, step, offset, amount] (const std::vector<Note>& some) { return quantizedEnds (some, edit.tempoSequence, step, offset, amount); });
}

void NotesView::muteNotes()
{
    operateNow ([] (const std::vector<Note>& some) { return muteToggled (some); });
}

//==============================================================================
// Tools and ranges

void NotesView::setTool (Tool t)
{
    tool = t;
    toolRow->refresh();
    actions.onRun();   // menus' ticks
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

void NotesView::setRange (NoteRange r)
{
    range = r;
    selected.clear();
    controllers->clearSelection();
    for (const auto& n : notesIn (notes, range))
        selected.insert (n.id);
    repaint();
}

juce::Rectangle<float> NotesView::rangeZone() const
{
    if (range.isEmpty())
        return {};
    const auto grid = gridArea().toFloat();
    const auto top = range.allRows ? grid.getY() : pitchToY (range.high);
    const auto bottom = range.allRows ? (float) getHeight() : pitchToY (range.low) + (float) rowHeight();   // every row: the lanes too
    return juce::Rectangle<float>::leftTopRightBottom (beatToX (range.start), top, beatToX (range.end), bottom);
}

NotesView::Drag NotesView::rangeEdgeAt (juce::Point<int> p) const
{
    if (range.isEmpty())
        return Drag::none;
    const auto zone = rangeZone();
    const auto ruler = rulerArea().toFloat();
    const auto y = (float) p.y;
    const auto inRuler = ruler.contains (p.toFloat()) && (braceArea().isEmpty() || y < braceArea().getY());   // the brace keeps its own
    const auto inZone = y >= zone.getY() && y <= zone.getBottom() && (float) p.x >= (float) gridArea().getX();
    if (! inRuler && ! inZone)
        return Drag::none;
    const auto grab = (float) ThemeLookAndFeel::theme (*this).size.edgeGrab;
    if (std::abs ((float) p.x - zone.getRight()) <= grab)
        return Drag::rangeEnd;
    if (std::abs ((float) p.x - zone.getX()) <= grab)
        return Drag::rangeStart;
    return Drag::none;
}
} // namespace wwd
