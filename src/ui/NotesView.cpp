#include "NotesView.h"
#include "theme/Material.h"
#include "theme/ThemeText.h"
#include "engine/Beat.h"
#include "engine/Mixer.h"

namespace wwd
{

NotesView::NotesView (te::Edit& e, Selection& s, SongWatcher& w) : edit (e), selection (s), watcher (w)
{
    setWantsKeyboardFocus (true);
    hint.setInterceptsMouseClicks (false, false);
    hint.setJustificationType (juce::Justification::centred);
    hint.setText ("Double-click a MIDI clip to edit it here", juce::dontSendNotification);   // DRAFT
    addAndMakeVisible (hint);
    addAndMakeVisible (gridButton);
    gridButton.setWantsKeyboardFocus (false);
    gridButton.setTooltip ("Grid: what notes snap to (the arrangement's too). Hold Alt for free.");
    gridButton.onClick = [this] { gridMenu (edit).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (gridButton)); };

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
    // The clip being edited (clips.md): set by double-click or Edit, never by selecting. A pattern shows every row.
    std::unique_ptr<NoteSource> next;
    juce::String key;
    if (auto* c = selection.getEditedClip())
    {
        if (isPatternClip (*c))
        {
            auto* audio = dynamic_cast<te::AudioTrack*> (c->getTrack());
            if (audio != nullptr && ! rowsOf (*audio).isEmpty() && findPattern (*audio, patternIdOf (*c)).isValid())
            {
                next = std::make_unique<PatternNotes> (*audio, patternIdOf (*c), c);
                key = "pattern " + c->itemID.toString() + " " + juce::String (patternIdOf (*c));
            }
        }
        else if (auto* midi = dynamic_cast<te::MidiClip*> (c))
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
    drag = Drag::none;
    lastLength = 0.0;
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
    repaint();
}

void NotesView::findGhosts()
{
    ghosts.clear();
    if (source == nullptr || ! notesSettingsOf (edit).ghosts)
        return;
    auto* own = dynamic_cast<ClipNotes*> (source.get());
    if (own == nullptr)
        return;
    for (auto* track : te::getAudioTracks (edit))
        for (auto* c : track->getClips())
        {
            auto* midi = dynamic_cast<te::MidiClip*> (c);
            if (midi == nullptr || midi == &own->getClip() || isPatternClip (*midi))
                continue;
            for (const auto& played : playedNotes (*midi))   // what plays, a loop's repeats included
                ghosts.push_back ({ { 0, played.start - own->songOffset(), played.end - played.start, played.pitch, played.velocity },
                                    midi, colourIndex (*track) });
        }
}

int NotesView::rootKey() const
{
    SamplerPlugin* sampler = nullptr;
    if (auto* track = source != nullptr && source->laneName (0).isEmpty() ? source->track() : nullptr)
        sampler = track->pluginList.findFirstPluginOfType<SamplerPlugin>();
    return sampler != nullptr ? juce::roundToInt (sampler->rootKey->getCurrentValue()) : -1;
}

void NotesView::zoomToFit()
{
    if (source == nullptr || gridArea().isEmpty())
        return;
    const auto range = source->range();
    const auto length = std::max (4.0, range.getLength());
    viewStart = range.getStart();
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
    scrollY = namedLanes() ? 0   // a pattern: from its first row, as the Beat view lists them
                           : (int) pitchToY ((low + high + 1) / 2) + scrollY - gridArea().getCentreY();
    clampScroll();
    repaint();
}

//==============================================================================
// Geometry

juce::Rectangle<int> NotesView::cornerArea() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return { 0, 0, namedLanes() ? t.size.beatRowName : t.size.notesKeys, t.size.ruler };   // a pattern's row names: the Beat view's width
}

juce::Rectangle<int> NotesView::rulerArea() const
{
    return getLocalBounds().withHeight (cornerArea().getHeight()).withTrimmedLeft (cornerArea().getWidth());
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
    // Never more than a quarter of the panel, so a short panel still shows notes.
    const auto& t = ThemeLookAndFeel::theme (*this);
    return getLocalBounds().removeFromBottom (std::min (t.size.notesVelocity, getHeight() / 4)).withTrimmedLeft (cornerArea().getWidth());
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
    return std::max (4, juce::roundToInt ((namedLanes() ? size.beatRow : size.notesRow) * rowZoom));   // a pattern's lanes: the Beat view's rows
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
    const auto free = source != nullptr && source->fixedLength() <= 0.0 && juce::ModifierKeys::getCurrentModifiersRealtime().isAltDown();
    return free ? 0.0 : zoomStep();
}

double NotesView::zoomStep() const
{
    if (source != nullptr && source->fixedLength() > 0.0)
        return source->fixedLength();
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
    // Lines count from the song's beat 0, so a clip starting off the grid still snaps to the song's grid.
    const auto offset = source->songOffset();
    const auto steps = (beat + offset) / step;
    return (floor ? std::floor (steps + 1e-9) : std::round (steps)) * step - offset;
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
    return list;
}

const Note* NotesView::noteAt (juce::Point<int> p, Drag& mode) const
{
    const auto edge = (float) ThemeLookAndFeel::theme (*this).size.edgeGrab;
    const auto resizable = source != nullptr && source->fixedLength() <= 0.0;
    // The top-most (last drawn) first.
    for (auto it = notes.rbegin(); it != notes.rend(); ++it)
    {
        const auto r = noteBounds (*it);
        if (! r.contains (p.toFloat()))
            continue;
        const auto grab = std::min (edge, r.getWidth() / 3);
        mode = ! resizable ? Drag::move
             : (float) p.x >= r.getRight() - grab ? Drag::resizeEnd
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
    commit (wwd::moved (now, beats, semitones, source->pitches()));
    refresh();   // a second arrow before the song's next change must read these
    if (semitones != 0 && now.size() == 1)
        audition (juce::jlimit (lowestPitch(), highestPitch(), now.front().pitch + semitones), now.front().velocity);
}

void NotesView::deleteSelection()
{
    if (source == nullptr || selected.empty())
        return;
    begin();
    source->remove ({ selected.begin(), selected.end() });
    selected.clear();
    refresh();
}

void NotesView::selectAll()
{
    for (const auto& n : notes)
        selected.insert (n.id);
    repaint();
}

void NotesView::copy()
{
    clipboard = selectedNotes();
    if (clipboard.empty())
        return;
    const auto first = std::min_element (clipboard.begin(), clipboard.end(), [] (auto& a, auto& b) { return a.start < b.start; })->start;
    for (auto& n : clipboard)
        n.start -= first;
}

void NotesView::paste()
{
    if (source == nullptr || clipboard.empty())
        return;
    const auto at = edit.tempoSequence.toBeats (edit.getTransport().getPosition()).inBeats() - source->songOffset();
    begin();
    selected.clear();
    const auto start = std::max (0.0, snap (at));
    for (auto n : clipboard)
    {
        n.start += start;
        selected.insert (source->add (n));
    }
    refresh();
}

void NotesView::duplicate()
{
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
            if (lanes ? (highestPitch() - pitch) % 2 == 1 : isBlackKey (pitch))   // a pattern's lanes: every other one shaded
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
        g.setColour (t.roles.grid);
        for (auto b = std::ceil ((fromBeat + offset) / step) * step - offset; b < toBeat; b += step)
            g.fillRect (beatToX (b), (float) grid.getY(), lw, (float) (grid.getHeight() + lane.getHeight()));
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
                g.fillRect (x, (float) grid.getY(), lw, (float) (grid.getHeight() + lane.getHeight()));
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

    // What's shown, named at the ruler's right end.
    g.setColour (t.roles.textMuted);
    ThemeText::draw (g, t, TextStyle::small, source->name(), ruler.toFloat().reduced ((float) t.space.s, 0.0f), juce::Justification::centredRight);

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

    // Outside the clip (or, when it loops, outside the loop: the repeats are drawn faint): dimmed, notes there included.
    const auto range = source->loop().isEmpty() ? source->range() : source->loop();
    g.setColour (t.roles.notesOutside);
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom ((float) grid.getX(), (float) grid.getY(),
                                                            juce::jlimit ((float) grid.getX(), (float) grid.getRight(), beatToX (range.getStart())), (float) lane.getBottom()));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jlimit ((float) grid.getX(), (float) grid.getRight(), beatToX (range.getEnd())),
                                                            (float) grid.getY(), (float) grid.getRight(), (float) lane.getBottom()));

    // The selection box.
    if (drag == Drag::box && ! box.isEmpty())
    {
        g.setColour (t.roles.selectionBox);
        g.fillRect (box);
        g.setColour (t.roles.accent);
        g.drawRect (box.toFloat(), lw);
    }

    // The keyboard strip: white and black keys, each C named; or, for a pattern, its rows' names.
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

    // Velocity: a stalk per note, as tall as its velocity.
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
            const auto top = inner.getBottom() - inner.getHeight() * (float) n.velocity / 127.0f;
            g.setColour (isSelected (n) ? selectionColour : noteColour);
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
                ThemeText::draw (g, t, TextStyle::readout, juce::String (n.velocity),
                                 juce::Rectangle<float> (beatToX (n.start) + (float) t.space.s, (float) lane.getY(), (float) t.size.rulerStep, (float) t.size.row),
                                 juce::Justification::centredLeft);
            }

    // The playhead.
    if (playheadX >= (float) grid.getX())
    {
        const auto& ph = t.partsOf ("arrangement/playhead").playhead;
        g.setColour (t.roles.playhead);
        g.fillRect (playheadX, (float) ruler.getY(), ph.width, (float) (lane.getBottom() - ruler.getY()));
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

void NotesView::mouseMove (const juce::MouseEvent& e)
{
    Drag mode = Drag::none;
    if (const auto* n = gridArea().contains (e.getPosition()) ? noteAt (e.getPosition(), mode) : nullptr)
    {
        setMouseCursor (mode == Drag::move ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::LeftRightResizeCursor);
        setTooltip (rowName (n->pitch) + "  velocity " + juce::String (n->velocity)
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
        setTooltip (rowName (yToPitch (e.y)) + ". Double-click to draw a note; drag to select (Ctrl adds); right-click for quantize, scale and the grid.");
    else if (keysArea().contains (e.getPosition()))
        setTooltip (rowName (yToPitch (e.y)) + ". Click to hear it.");
    else if (velocityArea().contains (e.getPosition()))
        setTooltip ("Velocity: drag a note's stalk up or down, or drag across to draw a line.");
    else
        setTooltip ({});
}

void NotesView::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    drag = Drag::none;
    preview.clear();
    dragFrom = e.getPosition();
    if (e.mods.isPopupMenu() && rulerArea().contains (e.getPosition()))
    {
        styleMenu::show (gridMenu (edit));
        return;
    }
    if (source == nullptr)
        return;
    if (e.mods.isPopupMenu() && ! gridArea().contains (e.getPosition()))
        return;
    if (keysArea().contains (e.getPosition()))
    {
        drag = Drag::keys;
        audition (yToPitch (e.y));
        return;
    }
    if (const auto brace = braceDragAt (e.getPosition()); brace != Drag::none)
    {
        begin();   // the whole drag is one undo step
        drag = brace;
        loopFrom = source->loop();
        return;
    }
    if (rulerArea().contains (e.getPosition()))
    {
        drag = Drag::ruler;
        mouseDrag (e);
        return;
    }
    if (velocityArea().contains (e.getPosition()))
    {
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
    if (! gridArea().contains (e.getPosition()))
        return;

    Drag mode = Drag::none;
    const auto* hit = noteAt (e.getPosition(), mode);

    if (e.mods.isPopupMenu())
    {
        // Right-click: the panel menu, about the note under the mouse (it joins nothing: it becomes the selection).
        if (hit != nullptr && ! selected.contains (hit->id))
            selected = { hit->id };
        repaint();
        showMenu();
        return;
    }

    if (e.getNumberOfClicks() == 2 && hit == nullptr)
    {
        // A double-click on a ghost opens its clip (or row); elsewhere on empty grid it draws a note.
        if (const auto* ghost = ghostAt (e.position))
        {
            if (ghost->row >= 0)
                setSelectedRow (*source->track(), ghost->row);
            else
                selection.editClip (ghost->clip.get());
            return;
        }
        drawNote (e);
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
        // Empty grid: a drag boxes notes (Ctrl adds to the selection); a click without a drag selects none.
        drag = Drag::box;
        boxKeeps = e.mods.isCommandDown() ? selected : std::set<NoteId>();
        selected = boxKeeps;
        box = {};
        repaint();
        return;
    }

    if (hit != nullptr)
    {
        anchor = *hit;
        if (! selected.contains (hit->id))
            selected = { hit->id };
        dragNotes = selectedNotes();
        drag = mode;
        if (mode == Drag::move)
            audition (hit->pitch, hit->velocity);
        repaint();
        return;
    }

}

void NotesView::drawNote (const juce::MouseEvent& e)
{
    // Draw a note there, as long as the last one; keep dragging to stretch it.
    const auto fixed = source->fixedLength();
    const auto length = fixed > 0.0 ? fixed : lastLength > 0.0 ? lastLength : minLength();
    Note n { 0, std::max (0.0, snap (xToBeat ((float) e.x), true)), length, yToPitch (e.y), 100 };   // DRAFT velocity
    if (! source->pitches().contains (n.pitch))
        return;
    begin();
    n.id = source->add (n);
    refresh();   // the new note is in `notes` before the drag stretches it
    selected = { n.id };
    anchor = n;
    dragNotes = { n };
    drag = fixed > 0.0 ? Drag::none : Drag::draw;
    audition (n.pitch, n.velocity);
}

void NotesView::mouseDrag (const juce::MouseEvent& e)
{
    if (source == nullptr)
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
            if (edit.getTransport().isRecording())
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
            const auto beats = snap (anchor.start + dx) - anchor.start;
            const auto semitones = yToPitch (e.y) - yToPitch (dragFrom.y);
            preview = wwd::moved (dragNotes, beats, semitones, source->pitches());
            if (const auto pitch = anchor.pitch + (preview.front().pitch - dragNotes.front().pitch); pitch != lastAuditioned)
                audition (pitch, anchor.velocity);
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
            preview = withVelocityDelta (dragNotes, delta);
            break;
        }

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
                n.velocity = valueAt ((float) dragFrom.y + t * (float) (e.y - dragFrom.y));
                preview.push_back (n);
            }
            break;
        }

        case Drag::none:
            return;
    }
    repaint();
}

void NotesView::mouseUp (const juce::MouseEvent&)
{
    if (source != nullptr)
    {
        if (! preview.empty() && preview != dragNotes)
        {
            if (drag != Drag::draw)   // a drawn note's stretch joins the step that drew it
                begin();
            commit (preview);
            if (drag == Drag::draw || drag == Drag::resizeEnd || drag == Drag::resizeStart)
                for (const auto& n : preview)
                    if (n.id == anchor.id)
                        lastLength = n.length;
        }
        else if (drag == Drag::draw)
        {
            lastLength = anchor.length;
        }
        else if (drag == Drag::move && preview.empty())   // a click on one of several selected: it alone
        {
            selected = { anchor.id };
        }
    }
    drag = Drag::none;
    preview.clear();
    box = {};
    refresh();
}

void NotesView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (source == nullptr)
        return;
    const auto delta = wheel.deltaY != 0.0f ? wheel.deltaY : wheel.deltaX;
    if (e.mods.isCommandDown() && e.mods.isShiftDown())
    {
        // Row height around the pitch under the mouse.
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
    // Everything here is the song's (saved with it, not undoable), so the menu closes before the song can: `e`.
    auto* e = &edit;
    const auto now = notesSettingsOf (edit);
    const auto keyName = [] (int key) { return juce::MidiMessage::getMidiNoteName (key, true, false, 4); };
    const auto set = [e] (auto change) { return [e, change] { auto s = notesSettingsOf (*e); change (s); setNotesSettings (*e, s); }; };

    juce::PopupMenu menu;
    menu.addItem ("Delete", ! selected.empty(), false, [this] { deleteSelection(); });
    if (auto* clip = selection.getEditedClip(); clip != nullptr && clip->canLoop())
        menu.addItem ("Loop", true, loops (*clip), [e, id = clip->itemID]
        {
            if (auto* c = te::findClipForID (*e, id))
            {
                e->getUndoManager().beginNewTransaction();
                setLooping (*c, ! loops (*c));
            }
        });
    menu.addSeparator();
    menu.addSubMenu ("Grid", gridMenu (edit));
    menu.addSeparator();
    menu.addItem ("Quantize", source != nullptr && source->fixedLength() <= 0.0, false, [this] { quantize(); });
    juce::PopupMenu amount;
    for (auto percent : { 100, 75, 50, 25 })
        amount.addItem (juce::String (percent) + "%", true, juce::roundToInt (now.quantizeAmount * 100) == percent,
                        set ([percent] (NotesSettings& s) { s.quantizeAmount = percent / 100.0; }));
    menu.addSubMenu ("Quantize amount", amount);
    menu.addItem ("Quantize recorded notes", true, now.quantizeInput, set ([] (NotesSettings& s) { s.quantizeInput = ! s.quantizeInput; }));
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
    menu.addItem ("Show other clips' notes", true, now.ghosts, set ([] (NotesSettings& s) { s.ghosts = ! s.ghosts; }));
    styleMenu::show (std::move (menu));
}

void NotesView::quantize()
{
    if (source == nullptr || source->fixedLength() > 0.0)
        return;
    const auto step = zoomStep() > 0.0 ? zoomStep() : 0.25;   // Off: 1/16
    const auto some = selected.empty() ? notes : selectedNotes();
    begin();
    commit (quantized (some, step, source->songOffset(), notesSettingsOf (edit).quantizeAmount));
    refresh();
}

const NotesView::Ghost* NotesView::ghostAt (juce::Point<float> p) const
{
    for (auto it = ghosts.rbegin(); it != ghosts.rend(); ++it)
        if (noteBounds (it->note).contains (p))
            return &*it;
    return nullptr;
}
} // namespace wwd
