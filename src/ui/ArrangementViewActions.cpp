#include "ArrangementView.h"
#include "PenRows.h"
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
#include "AskForName.h"
#include "engine/Mixer.h"
#include "engine/Transport.h"
#include "engine/Automation.h"
#include "theme/PostEffect.h"
#include "theme/RenderCaches.h"

namespace wwd
{
void ArrangementView::pasteClips()
{
    const auto range = selection.getRange();
    auto* track = range.has_value() ? range->tracks.getFirst() : selection.getTrack();
    if (track == nullptr)
        track = te::getAudioTracks (edit).getFirst();
    if (track == nullptr)
        return;
    const auto time = range.has_value() ? range->time.getStart() : snapped (edit.getTransport().getPosition());
    edit.getUndoManager().beginNewTransaction();
    const auto pasted = clipboard.paste (edit, *track, time);
    if (range.has_value())   // the cursor goes to its end, so pasting again follows on
        selection.selectRange (te::TimeRange::emptyRange (time + clipboard.getLength()), { track }, pasted);
    else
        selection.selectClips (pasted);
}

void ArrangementView::showClipMenu (te::Clip& clip)
{
    // Actions on the selection, which the right-click put this clip in.
    juce::PopupMenu menu;
    actions.addTo (menu, "edit.split", this);
    actions.addTo (menu, "notes.glue", this);
    actions.addTo (menu, "notes.mute", this);
    actions.addTo (menu, "clip.loopPlayback", this);
    if (clip.canLoop())   // the clip repeats (clips.md)
        actions.addTo (menu, "clip.loop", this);
    if (dynamic_cast<te::MidiClip*> (&clip) != nullptr)
        actions.addTo (menu, "notes.earlyNotes", this);
    if (dynamic_cast<te::AudioClipBase*> (&clip) != nullptr)
    {
        addTimeAndPitch (menu, actions, this);
        auto& audio = dynamic_cast<te::AudioClipBase&> (clip);
        for (const auto in : { true, false })
            if ((in ? audio.getFadeIn() : audio.getFadeOut()) > te::TimeDuration())
            {
                juce::PopupMenu shapes;
                for (const auto& shape : fadeShapes())
                    shapes.addItem (shape.name, true, (in ? audio.getFadeInType() : audio.getFadeOutType()) == shape.type, [this, in, type = shape.type]
                    {
                        edit.getUndoManager().beginNewTransaction();
                        for (auto* c : timelineClips())
                            if (auto* a = dynamic_cast<te::AudioClipBase*> (c))
                                in ? a->setFadeInType (type) : a->setFadeOutType (type);
                    });
                menu.addSubMenu (in ? "Fade in shape" : "Fade out shape", shapes);
            }
        if (dynamic_cast<te::WaveAudioClip*> (&clip) != nullptr)
            addSlicing (menu, actions, this);
        actions.addTo (menu, "clip.edit", this);
    }
    if (auto* midi = dynamic_cast<te::MidiClip*> (&clip))
    {
        actions.addTo (menu, "file.exportMidi", this);
        if (usesChance (*midi))
            actions.addTo (menu, "clip.newChanceRoll", this);
    }
    const auto choose = [this] (int index)
    {
        edit.getUndoManager().beginNewTransaction();
        for (auto* c : timelineClips())
            setOwnColour (*c, index);
    };
    auto colours = colourMenu (ThemeLookAndFeel::theme (*this), ownColour (clip), choose);
    colours.addSeparator();
    colours.addItem ("As its track", true, ownColour (clip) < 0, [choose] { choose (-1); });
    menu.addSubMenu ("Colour", colours);
    styleMenu::show (std::move (menu));
}

void ArrangementView::addActions()
{
    for (const auto& item : tools.items)
        handle (item.action, [this, &item] { tools.choose (item); }, nullptr, [this, &item] { return tools.get() == item.tool; });
    // Selected points first, else clips (automation.md): the arrangement has one selection at a time.
    const auto hasPoints = [this] { return selection.getLane() != nullptr && ! selection.getPoints().isEmpty(); };
    const auto stretch = [this]   // a time range, not just the cursor
    {
        auto range = selection.getRange();
        return range.has_value() && ! range->isCursor() ? range : std::nullopt;
    };
    const auto anySelected = [this, hasPoints, stretch] { return hasPoints() || stretch().has_value() || ! timelineClips().isEmpty(); };
    const auto copy = [this, hasPoints, stretch]
    {
        if (hasPoints())
            curves.copySelected (*selectedLane());
        else if (const auto range = stretch())
            clipboard.copy (range->tracks, range->time);
        else
            clipboard.copy (timelineClips(), storage.get (settings::automationFollowsClips));
    };
    // A selected marker or section comes first (timeline.md "Focus and selection"): picking one clears clips and points.
    const auto timelineItem = [this] { return selection.getTimelineItem(); };
    const auto hasTake = [this] { return selection.getTake().has_value(); };
    handle ("edit.delete", [this, hasPoints, anySelected, timelineItem, hasTake]
    {
        if (hasTake())
            actions.run ("take.delete", nullptr);
        else if (const auto mark = selection.getTempoMark())
            timeline.deleteChange (mark->tempo, mark->beat);
        else if (te::Clip::Ptr item = timelineItem())
        {
            std::vector<te::Clip::Ptr> gone { item };   // a marker, or every selected section
            for (auto* section : selection.getSections())
                gone.emplace_back (section);
            edit.getUndoManager().beginNewTransaction();
            for (auto& each : gone)
                if (each->getParent() != nullptr)
                    each->removeFromParent();
        }
        else
        {
            if (hasPoints())
                curves.deleteSelected (*selectedLane());
            else if (anySelected())
                deleteSelection();
            else
                actions.run ("track.delete", nullptr);
        }
    }, [this, anySelected, timelineItem, hasTake]
    {
        if (hasTake())
            return actions.isEnabled ("take.delete", nullptr);
        if (const auto mark = selection.getTempoMark())
            return mark->beat > 1.0e-6 && ! isAnythingRecording (edit);
        return timelineItem() != nullptr || anySelected() || (selection.areTracksPicked() && actions.isEnabled ("track.delete", nullptr));
    });
    handle ("timeline.rename", [this, timelineItem]
    {
        auto* item = timelineItem();
        showRow (edit, rowOf (item).value_or (RulerRow::sections), true);
        resized();
        timeline.rename (*item);
    }, [timelineItem] { return timelineItem() != nullptr; });
    // The selected sections, else the one at the playhead.
    const auto sectionsToLoop = [this]
    {
        auto chosen = selection.getSections();
        if (chosen.empty())
            if (auto* at = sectionAt (edit, edit.getTransport().getPosition()))
                chosen.push_back (at);
        return chosen;
    };
    handle ("section.loop", [sectionsToLoop] { loopSections (sectionsToLoop()); }, [sectionsToLoop] { return ! sectionsToLoop().empty(); });
    handle ("edit.selectAll", [this]
    {
        if (const auto lane = selectedLane())   // the lane last clicked
            return curves.selectAll (*lane);
        juce::Array<te::Clip*> clips;
        for (auto* track : te::getAudioTracks (edit))
            clips.addArray (track->getClips());
        selection.selectClips (clips);
    }, [this, timelineItem] { return timelineItem() == nullptr && ! selection.getTempoMark(); });   // the timeline's own: not for it (timeline.md)
    handle ("edit.copy", copy, anySelected);
    handle ("edit.cut", [this, copy, hasPoints, stretch]
    {
        const auto points = hasPoints();
        copy();
        if (points)
            return curves.deleteSelected (*selectedLane());
        const auto range = stretch();
        const auto clips = timelineClips();
        edit.getUndoManager().beginNewTransaction();
        if (range)   // the lanes go with it; Delete leaves them
            clearAutomation (range->tracks, range->time);
        else if (storage.get (settings::automationFollowsClips))
            for (auto* clip : clips)
                clearAutomation ({ clip->getTrack() }, clip->getEditTimeRange());
        deleteSelection (false);
    }, anySelected);
    handle ("edit.paste", [this]
    {
        if (curves.canPaste())   // points were copied last
            return curves.paste (*selectedLane(), snapped (edit.getTransport().getPosition()).inSeconds());
        if (clipboard.hasDevices())   // on the selected track
            return (void) actions.run ("edit.paste", nullptr);
        pasteClips();
    }, [this, timelineItem]
    {
        if (timelineItem() != nullptr || selection.getTempoMark())
            return false;
        if (curves.canPaste())
            return selection.getLane() != nullptr;
        if (clipboard.hasDevices())
            return actions.isEnabled ("edit.paste", nullptr);
        auto* track = selection.getTrack();   // Main takes no clips
        return ! clipboard.isEmpty() && (track == nullptr || dynamic_cast<te::AudioTrack*> (track) != nullptr);
    });
    handle ("edit.duplicate", [this, hasPoints, stretch]
    {
        edit.getUndoManager().beginNewTransaction();
        if (const auto chosen = selection.getSections(); ! chosen.empty())   // right after the last of them
        {
            selection.selectSections (moveSections (edit, chosen, chosen.back()->getPosition().getEnd(), true, storage.get (settings::sectionsMoveMusic)));
            return;
        }
        if (hasPoints())   // right after the last selected point
            return curves.duplicateSelected (*selectedLane());
        if (const auto range = stretch())   // right after it, silence included; the copy is the range now
        {
            SongPiece once;
            once.copy (range->tracks, range->time);
            const auto pasted = once.paste (edit, *range->tracks.getFirst(), range->time.getEnd());
            return selection.selectRange ({ range->time.getEnd(), range->time.getLength() }, range->tracks, pasted);
        }
        if (const auto copies = duplicateClips (timelineClips(), storage.get (settings::automationFollowsClips)); ! copies.isEmpty())
            selection.selectClips (copies);
    }, [this, anySelected]
    {
        return anySelected() || (! selection.getSections().empty() && ! isAnythingRecording (edit));
    });

    const auto wholeSong = [this, stretch] { return stretch().has_value() && ! isAnythingRecording (edit); };
    handle ("time.insert", [this, stretch]
    {
        const auto range = *stretch();
        edit.getUndoManager().beginNewTransaction();
        insertTime (edit, range.time);
        selection.selectRange (range.time, range.tracks, {});
    }, wholeSong);
    handle ("time.delete", [this, stretch]
    {
        const auto range = *stretch();
        edit.getUndoManager().beginNewTransaction();
        deleteTime (edit, range.time);
        selection.selectRange (te::TimeRange::emptyRange (range.time.getStart()), range.tracks, {});
    }, wholeSong);
    const auto anyClips = [this, hasPoints, stretch] { return stretch().has_value() || (! hasPoints() && ! timelineClips().isEmpty()); };
    handlePens (*this, toolOptions, [] { return true; });
    handle ("notes.mute", [this] { muteSelection(); }, anyClips).name = [this] { const auto clips = timelineClips(); return clipMuteName (clips); };
    const auto joinable = [this, stretch]
    {
        const auto range = stretch();
        return ! isAnythingRecording (edit) && ! (range ? joinsOf (range->tracks, range->time) : joinsOf (timelineClips())).empty();
    };
    handle ("notes.glue", [this] { joinSelection(); }, joinable).name = [] { return juce::String ("Join clips"); };

    const auto headerOf = [this]() -> TrackHeader*
    {
        for (auto& header : headers)
            if (&header->getTrack() == selection.getTrack())
                return header.get();
        return nullptr;
    };
    // What's selected, whichever it is (one key for all of them): a marker or section, clips, else the track.
    handle ("edit.rename", [this, timelineItem]
    {
        if (timelineItem() != nullptr)
            return (void) actions.run ("timeline.rename", this);
        if (const auto mark = selection.getTempoMark())
        {
            showRow (edit, RulerRow::tempo, true);
            resized();
            return timeline.editChange (mark->tempo, mark->beat);
        }
        if (const auto take = selection.getTake())
            return renameTake (*take);
        const auto clips = timelineClips();
        if (clips.isEmpty())
            return (void) (actions.run ("track.rename", this) || actions.run ("edit.rename", nullptr));
        std::vector<te::SafeSelectable<te::Clip>> refs;
        for (auto* clip : clips)
            refs.push_back (te::makeSafeRef (*clip));
        const auto done = [this, refs] (const juce::String& name)
        {
            if (name.isEmpty())
                return;
            edit.getUndoManager().beginNewTransaction();
            for (const auto& ref : refs)
                if (auto* clip = ref.get())
                    clip->setName (name);
        };
        auto& first = *clips.getFirst();
        const auto row = te::getAudioTracks (edit).indexOf (dynamic_cast<te::AudioTrack*> (first.getTrack()));
        const auto over = row >= 0 ? clipBounds (first, row).getIntersection (lanesArea()) : juce::Rectangle<int>();
        if (over.getWidth() < ThemeLookAndFeel::theme (*this).size.button)   // out of view, or too narrow to type in
            askForName (clips.size() == 1 ? "Rename clip" : "Rename clips", first.getName(), [safe = juce::Component::SafePointer (this), done] (juce::String name)
            {
                if (safe != nullptr)
                    done (name);
            });
        else
            nameEditor.open (*this, over, first.getName(), done);
    }, [this, timelineItem]
    {
        return timelineItem() != nullptr || selection.getTempoMark() || selection.getTake().has_value() || ! timelineClips().isEmpty() || actions.isEnabled ("track.rename", this) || actions.isEnabled ("edit.rename", nullptr);
    });
    handle ("track.rename", [headerOf] { headerOf()->editName(); }, [headerOf] { return headerOf() != nullptr; });
}

void ArrangementView::muteSelection()
{
    edit.getUndoManager().beginNewTransaction();
    const auto time = selectedTime();
    if (! time)
        return toggleMuted (timelineClips());
    auto tracks = selection.getRange()->tracks;
    tracks.removeIf ([] (te::Track* track) { return isFrozen (*track); });
    if (tracks.isEmpty())
        return sayFrozen();
    splitAtRange (tracks, *time);
    selectTime (*time, tracks);
    toggleMuted (timelineClips());
}

void ArrangementView::joinSelection()
{
    const auto time = selectedTime();
    auto joins = time ? joinsOf (selection.getRange()->tracks, *time) : joinsOf (timelineClips());
    if (std::any_of (joins.begin(), joins.end(), [] (const auto& join) { return ! join.hasItsFiles(); }))
        return onNotice ("A clip's sound file is missing: joining would write silence in its place.");
    std::vector<ClipJoin> audio, midi;
    for (auto& join : joins)
        (join.isAudio() ? audio : midi).push_back (std::move (join));
    const auto finish = [this, midi] (juce::Array<te::Clip*> made)   // MIDI once the audio is written: cancelled, nothing changes
    {
        for (const auto& join : midi)
            if (auto* clip = joinMidi (join))
                made.add (clip);
        selection.selectClips (made);
    };
    if (! audio.empty())
        return onJoin (std::move (audio), finish);
    edit.getUndoManager().beginNewTransaction();
    finish ({});
}

void ArrangementView::deleteSelection (bool newStep)
{
    if (const auto range = selection.getRange(); range.has_value() && ! range->isCursor())
    {
        if (newStep)
            edit.getUndoManager().beginNewTransaction();
        clearRange (range->tracks, range->time);
        return selection.selectRange (te::TimeRange::emptyRange (range->time.getStart()), range->tracks, {});
    }
    const auto clips = timelineClips();
    if (clips.isEmpty())
        return;

    if (newStep)
        edit.getUndoManager().beginNewTransaction();
    for (auto* clip : clips)
        clip->removeFromParent();
    selection.selectClips ({});
}
} // namespace wwd
