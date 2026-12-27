#include "ArrangementView.h"
#include "ArrangementViewHeaders.h"
#include "DragFeel.h"
#include "TrackMenus.h"
#include "LevelMeter.h"
#include "ColourMenu.h"
#include "AudioView.h"
#include "ClipPicture.h"
#include "ClipRows.h"
#include "engine/CellRecorder.h"
#include "engine/AppSettings.h"
#include "engine/Bounce.h"
#include "engine/Clips.h"
#include "engine/MidiFiles.h"
#include "theme/Icons.h"
#include "theme/ThemeText.h"
#include "theme/TrackMark.h"
#include "StyleMenu.h"
#include "StatusBar.h"
#include "engine/Beat.h"
#include "engine/Devices.h"
#include "engine/Presets.h"
#include "engine/Session.h"
#include "AppearanceControls.h"
#include "engine/Mixer.h"
#include "engine/Transport.h"
#include "engine/Automation.h"
#include "theme/PostEffect.h"
#include "theme/RenderCaches.h"

namespace wwd
{
void ArrangementView::useTake (const Row& row, std::optional<te::TimeRange> part)
{
    if (isAnythingRecording (edit))
        return;
    edit.getUndoManager().beginNewTransaction();
    part.has_value() ? takes::use (*row.track, row.take, *part) : takes::useAll (*row.track, row.take);
}

void ArrangementView::showTakeMenu (te::Track& track, const takes::Lane& take)
{
    selection.selectTake (track, takes::idOf (take));   // what the items act on
    juce::PopupMenu menu;
    actions.addTo (menu, "take.use", this, "Use all of " + takes::nameOf (take));
    actions.addTo (menu, "edit.rename", this);
    menu.addSeparator();
    actions.addTo (menu, "take.delete", this);
    actions.addTo (menu, "take.deleteAll", this, "Delete all takes (keep what plays)");
    menu.addSeparator();
    actions.addTo (menu, "track.showTakes", this);
    styleMenu::show (std::move (menu));
}

void ArrangementView::renameTake (const Selection::Take& take)
{
    for (auto& header : takeHeaders)
        if (header->getTake() == take.lane && headerColumn.getLocalBounds().contains (header->getBounds()))
            return header->editName();
    appearance::askForName ("Rename take", takes::nameOf (take.lane), [track = te::makeSafeRef (*take.track), id = takes::idOf (take.lane)] (const juce::String& name)
    {
        auto* owner = track.get();
        const auto lane = owner != nullptr ? takes::laneWithID (*owner, id) : takes::Lane();
        if (! lane.isValid() || name.isEmpty())
            return;
        owner->edit.getUndoManager().beginNewTransaction();
        takes::rename (lane, name, &owner->edit.getUndoManager());
    });
}

void ArrangementView::drawTake (juce::Graphics& g, const Row& r)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto& part = t.partsOf ("arrangement/take").clip;
    const auto colour = t.trackColour (colourIndex (*r.track));
    const auto area = laneArea (r);
    const auto plays = takes::playing (*r.track, r.take);
    const auto under = shownOver (panelMaterial (t), Backdrop::behind (*this, lanesArea().getCentre().toFloat(), t));
    const auto xOf = [this] (te::TimePosition time) { return timeToX (time.inSeconds()); };

    for (const auto& piece : takes::piecesOf (r.take))
    {
        const auto bounds = juce::Rectangle<float>::leftTopRightBottom (xOf (piece.range.getStart()), (float) area.getY(), xOf (piece.range.getEnd()), (float) area.getBottom());
        if (! bounds.intersects (lanesArea().toFloat()))
            continue;
        const auto body = [&] (juce::Graphics& art, float strength)
        {
            const auto base = usesTrackColour (part, r.track) ? colour.withAlpha (part.fill) : piece.isMidi ? t.roles.clipMidiFill : t.roles.clipFill;   // as its clip
            const auto fill = base.withMultipliedAlpha (strength);
            art.setColour (fill);
            art.fillRoundedRectangle (bounds, part.radius);
            art.setColour (lineColour (part.wave, over (fill, over (t.roles.trackLane, under))).withMultipliedAlpha (strength));
            const auto inner = bounds.reduced (0.0f, (float) t.space.xxs);
            if (! piece.isMidi)
            {
                const auto file = takes::fileOf (edit, piece);
                auto& thumb = takeThumbnails[file.getFullPathName()];
                if (thumb == nullptr)
                    thumb = std::make_unique<te::SmartThumbnail> (edit.engine, te::AudioFile (edit.engine, file), *this, &edit);
                const auto from = te::TimePosition() + piece.offset;
                thumb->drawChannels (art, inner.toNearestInt(), { from, from + piece.range.getLength() }, 1.0f);
                return;
            }
            int low = 127, high = 0;
            juce::Array<juce::ValueTree> notes;
            for (const auto& e : piece.state.getChildWithName (te::IDs::SEQUENCE))
                if (e.hasType (te::IDs::NOTE))
                {
                    notes.add (e);
                    low = std::min (low, (int) e[te::IDs::p]);
                    high = std::max (high, (int) e[te::IDs::p]);
                }
            const auto& tempo = edit.tempoSequence;
            const auto start = tempo.toBeats (piece.range.getStart() - piece.offset).inBeats();
            const auto height = inner.getHeight() / (float) std::max (1, high - low + 1);
            for (const auto& note : notes)
            {
                const auto beat = start + (double) note[te::IDs::b];
                const auto x1 = xOf (tempo.toTime (te::BeatPosition::fromBeats (beat))), x2 = xOf (tempo.toTime (te::BeatPosition::fromBeats (beat + (double) note[te::IDs::l])));
                art.fillRect (juce::Rectangle<float> (x1, inner.getBottom() - (float) ((int) note[te::IDs::p] - low + 1) * height,
                                                      std::max ((float) t.line, x2 - x1), std::max ((float) t.line, height - (float) t.line)).getIntersection (inner));
            }
        };
        paintArt (g, *this, Post::Kind::clips, bounds.getIntersection (lanesArea().toFloat()), [&] (juce::Graphics& art)
        {
            body (art, 0.4f);   // what doesn't play is faint (DRAFT); what plays is drawn as its clip is
            for (const auto& playing : plays)
            {
                const auto lit = bounds.getIntersection (bounds.withLeft (xOf (playing.getStart())).withRight (xOf (playing.getEnd())));
                juce::Graphics::ScopedSaveState state (art);
                if (art.reduceClipRegion (lit.toNearestInt()))
                    body (art, 1.0f);
            }
            if (part.outline > 0.0f)
            {
                art.setColour (colour);
                art.drawRoundedRectangle (bounds.reduced (part.outline / 2), part.radius, part.outline);
            }
        });
        if (selection.isSelected (r.take))
        {
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (lanesArea());
            paintSelection (g, t, bounds, part.radius, "arrangement/take");
        }
    }

    if (takes::idOf (r.take) == swipedTake && swiped.getLength() > te::TimeDuration())
    {
        const auto band = juce::Rectangle<float>::leftTopRightBottom (xOf (swiped.getStart()), (float) area.getY(), xOf (swiped.getEnd()), (float) area.getBottom());
        g.setColour (t.roles.selectionBox);
        g.fillRect (band);
        g.setColour (t.roles.accent);
        g.drawRect (band, (float) t.line);
    }
}
} // namespace wwd
