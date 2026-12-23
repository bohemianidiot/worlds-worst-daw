#pragma once

#include "engine/Sampler.h"
#include "engine/SongParts.h"

namespace wwd
{
/** A place that takes sounds (see docs/systems/browser.md, 6.3): from the browser, whose drags carry soundsDrag(), and
    from Explorer, the same way. Only the files a Sampler can load get through; a drag holding none of them is refused.
    Message thread only. */
class SoundDropTarget : public juce::FileDragAndDropTarget,
                        public juce::DragAndDropTarget
{
public:
    /** What the browser's drags carry: the sounds' full paths. */
    static juce::var soundsDrag (const juce::Array<juce::File>&);

protected:
    /** Which dragged files get through: by default the ones a Sampler can load. */
    virtual bool takesFile (const juce::File& file) const { return isSampleFile (file); }
    virtual bool wantsSounds (const juce::Array<juce::File>&) = 0;
    /** The sounds are over `position` (in the target's own coordinates): show where they'd go. Returns whether they'd
        drop there. */
    virtual bool soundsOver (const juce::Array<juce::File>&, juce::Point<int>) = 0;
    /** They left, or were dropped (after dropSounds). */
    virtual void soundsGone() = 0;
    /** Called right after soundsOver() said yes for the same position. */
    virtual void dropSounds (const juce::Array<juce::File>&, juce::Point<int>) = 0;

    /** The same for a part of another song (song-parts.md), from the browser; most places take none. soundsGone() ends it. */
    virtual bool wantsSongPart (const SongPart&) { return false; }
    virtual bool songPartOver (const SongPart&, juce::Point<int>) { return false; }
    virtual void dropSongPart (const SongPart&, juce::Point<int>) {}

private:
    juce::Array<juce::File> soundsIn (const juce::StringArray& paths) const;
    juce::Array<juce::File> soundsIn (const juce::var& drag) const;
    bool take (const juce::Array<juce::File>&);
    void hoverSounds (const juce::Array<juce::File>&, juce::Point<int>);
    void drop (const juce::Array<juce::File>&, juce::Point<int>);

    bool isInterestedInFileDrag (const juce::StringArray&) final;
    void fileDragEnter (const juce::StringArray&, int x, int y) final;
    void fileDragMove (const juce::StringArray&, int x, int y) final;
    void fileDragExit (const juce::StringArray&) final;
    void filesDropped (const juce::StringArray&, int x, int y) final;

    bool isInterestedInDragSource (const SourceDetails&) final;
    void itemDragEnter (const SourceDetails&) final;
    void itemDragMove (const SourceDetails&) final;
    void itemDragExit (const SourceDetails&) final;
    void itemDropped (const SourceDetails&) final;
};
} // namespace wwd
