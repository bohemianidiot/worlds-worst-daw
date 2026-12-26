#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** Export (docs/systems/export.md, 7.7): the song, the loop or a section (timeline.md "Export a section") to WAV, as one
    mix or as stems. The loop and a section render exactly their length, with no tail. */
struct ExportRange
{
    enum Kind { song, loop, section } kind = song;
    te::EditItemID sectionId;   // for a section: its arranger clip

    ExportRange (Kind k = song, te::EditItemID id = {}) : kind (k), sectionId (id) {}

    /** The time it covers (a section that's gone: none), and what its files are called after the song's name. */
    std::optional<te::TimeRange> timeIn (te::Edit&) const;
    juce::String fileName (te::Edit&, const juce::String& songName) const;
};

/** The Export window's range list after Whole song and Loop: each section, "Section: Chorus (bars 17-24)", a name used
    twice numbered ("Chorus 2"), in song order. */
std::vector<std::pair<juce::String, ExportRange>> sectionRanges (te::Edit&);

/** From 0 to where the last clip ends (4 beats of silence if there are no clips). */
te::TimeRange songRange (te::Edit&);

/** How long the devices may go on sounding after the last note: a render's `endAllowance`. */
te::TimeDuration ringOut (const te::Plugin::Array&);

/** What to render: one mix of everything through Main, or stems: one file per track that outputs to Main and per bus
    (with everything routed or sent into it), so the stems add up to the mix before Main's devices. Files go in
    `folder` (stems in "<name> stems"), named after `name` (the song) or numbered tracks ("02 Vox"); a name already
    used gets " 2", " 3", ... */
std::vector<te::Renderer::Parameters> exportRenders (te::Edit&, const juce::File& folder, const juce::String& name,
                                                     ExportRange, bool stems, int bitDepth, double sampleRate);

/** The renders, ready to run: their folders made and Tracktion's render tasks built (on the message thread, as
    te::EditRenderer does). run() can then go on any thread. A render with an `endAllowance` goes on for all of it, and
    the silence at the end of its file is cut off after: stopping at the first silence would lose a delay's later repeats. */
class RenderBatch
{
public:
    explicit RenderBatch (const std::vector<te::Renderer::Parameters>&);

    /** Runs each task to the end, updating `progress` (0..1 over all of them), stopping when `cancel` is set. Returns
        "" when every file was written, else the problem in plain words; then none of the files are left behind. */
    juce::String run (std::atomic<float>& progress, const std::atomic<bool>& cancel);

    /** The silent buses its renders use (stems with sends): hold them past the batch if that ends on another thread. */
    const std::vector<te::AudioTrack::Ptr>& getSinks() const { return sinks; }

private:
    struct Task
    {
        juce::File file;
        double length = 0.0;              // seconds it was asked for
        std::optional<double> shortest;   // seconds: cut silence off its end, down to this
        std::unique_ptr<std::atomic<float>> progress = std::make_unique<std::atomic<float>> (0.0f);
        std::unique_ptr<te::Renderer::RenderTask> task;
    };
    std::vector<te::AudioTrack::Ptr> sinks;
    std::vector<Task> tasks;
    juce::String error;   // from building the tasks
    juce::Array<juce::File> made;   // folders it made, removed again if it fails

    juce::String fail (const juce::String&);
};

/** A RenderBatch run on a background thread while the song waits (the caller keeps it from playing or being edited:
    the render uses the song's own devices). The result comes back on the message thread. */
class Exporter
{
public:
    ~Exporter() { cancel(); }

    /** `onDone` gets "" when every file was written, else the problem in plain words. Not called after cancel(). */
    void start (std::vector<te::Renderer::Parameters>, std::function<void (const juce::String& error)> onDone);
    bool isRunning() const { return thread.joinable() && ! finished; }
    float getProgress() const { return progress; }
    void cancel();

private:
    std::thread thread;
    std::vector<te::AudioTrack::Ptr> sinks;
    std::atomic<float> progress { 0.0f };
    std::atomic<bool> cancelled { false }, finished { false };
    std::shared_ptr<bool> token;   // a fresh one per export: a cancelled export's result never arrives
};
} // namespace wwd
