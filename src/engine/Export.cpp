#include "Export.h"
#include "Timeline.h"
#include "Mixer.h"

namespace wwd
{
namespace
{
const auto tail = te::TimeDuration::fromSeconds (4.0);   // DRAFT: room for reverbs and delays to ring out, cut at silence

juce::File freeFile (const juce::File& folder, const juce::String& name)
{
    const auto legal = juce::File::createLegalFileName (name);
    auto file = folder.getChildFile (legal + ".wav");
    for (int n = 2; file.exists(); ++n)
        file = folder.getChildFile (legal + " " + juce::String (n) + ".wav");
    return file;
}
} // namespace

te::TimeRange songRange (te::Edit& edit)
{
    auto end = te::TimePosition();
    for (auto* track : te::getAudioTracks (edit))
        for (auto* clip : track->getClips())
            end = std::max (end, clip->getPosition().getEnd());
    if (end <= te::TimePosition())
        end = edit.tempoSequence.toTime (te::BeatPosition::fromBeats (4.0));
    return { te::TimePosition(), end };
}

namespace
{
te::ArrangerClip* sectionOf (te::Edit& edit, te::EditItemID id)
{
    for (auto* section : sections (edit))
        if (section->itemID == id)
            return section;
    return nullptr;
}

/** A section's name as the list and its files show it: a name used before in the song gets " 2", " 3", ... */
juce::String sectionName (te::Edit& edit, const te::ArrangerClip& section)
{
    int same = 0;
    for (auto* other : sections (edit))
    {
        if (other->getName() == section.getName())
            ++same;
        if (other == &section)
            break;
    }
    return same > 1 ? section.getName() + " " + juce::String (same) : section.getName();
}
} // namespace

std::optional<te::TimeRange> ExportRange::timeIn (te::Edit& edit) const
{
    switch (kind)
    {
        case song:    return songRange (edit);
        case loop:    return edit.getTransport().getLoopRange();
        case section: if (auto* s = sectionOf (edit, sectionId)) return s->getPosition().time; return std::nullopt;
    }
    return std::nullopt;
}

juce::String ExportRange::fileName (te::Edit& edit, const juce::String& songName) const
{
    if (auto* s = kind == section ? sectionOf (edit, sectionId) : nullptr)
        return songName + " - " + sectionName (edit, *s);
    return songName;
}

std::vector<std::pair<juce::String, ExportRange>> sectionRanges (te::Edit& edit)
{
    std::vector<std::pair<juce::String, ExportRange>> list;
    for (auto* s : sections (edit))
    {
        const auto& tempo = edit.tempoSequence;
        const auto first = tempo.toBarsAndBeats (s->getPosition().getStart()).bars + 1;
        const auto last = tempo.toBarsAndBeats (s->getPosition().getEnd() - te::TimeDuration::fromSeconds (1.0e-6)).bars + 1;
        list.push_back ({ "Section: " + sectionName (edit, *s) + " (bars " + juce::String (first)
                              + (last > first ? juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93")) + juce::String (last) : juce::String()) + ")",
                          ExportRange (ExportRange::section, s->itemID) });
    }
    return list;
}

std::vector<te::Renderer::Parameters> exportRenders (te::Edit& edit, const juce::File& folder, const juce::String& songName,
                                                     ExportRange range, bool stems, int bitDepth, double sampleRate)
{
    static juce::WavAudioFormat wav;
    te::Renderer::Parameters base (edit);
    base.audioFormat = &wav;
    base.bitDepth = bitDepth;
    base.sampleRateForAudio = sampleRate;
    base.canRenderInMono = false;   // always stereo: what a mix and stems are delivered as
    base.checkNodesForAudio = false;   // an empty track still gets its (silent) stem
    base.time = range.timeIn (edit).value_or (te::TimeRange());
    base.endAllowance = range.kind == ExportRange::song ? tail : te::TimeDuration();   // a loop stays exactly a loop long
    const auto name = range.fileName (edit, songName);

    std::vector<te::Renderer::Parameters> renders;
    if (! stems)
    {
        base.useMasterPlugins = true;
        base.tracksToDo.setRange (0, te::getAllTracks (edit).size(), true);   // every track: an empty set renders nothing
        base.destFile = freeFile (folder, name);
        renders.push_back (base);
        return renders;
    }

    const auto stemsFolder = folder.getChildFile (juce::File::createLegalFileName (name + " stems"));
    // One stem per thing Main hears: each track that outputs to Main, and each bus (Tracktion renders a bus with
    // everything routed and sent into it). Together they add up to the mix, before Main's devices.
    // Bits by index in te::getAllTracks (not te::toBitSet: in Tracktion 3.2.0 it sets every track's bit).
    const auto all = te::getAllTracks (edit);
    const auto tracks = te::getAudioTracks (edit);
    for (int i = 0; i < tracks.size(); ++i)
    {
        if (outputOf (*tracks[i]) != nullptr)
            continue;   // heard in its bus's stem
        auto stem = base;
        stem.tracksToDo.setBit (all.indexOf (tracks[i]));
        stem.destFile = freeFile (stemsFolder, juce::String (i + 1).paddedLeft ('0', 2) + " " + tracks[i]->getName());
        renders.push_back (stem);
    }
    return renders;
}

RenderBatch::RenderBatch (const std::vector<te::Renderer::Parameters>& renders)
{
    for (const auto& params : renders)
    {
        const auto dir = params.destFile.getParentDirectory();
        if (! dir.isDirectory())
            made.addIfNotAlreadyThere (dir);
        if (! dir.createDirectory())
        {
            error = "Couldn't make the folder " + params.destFile.getParentDirectory().getFullPathName();
            return;
        }
        Task t;
        t.file = params.destFile;
        t.task = te::render_utils::createRenderTask (params, {}, t.progress.get(), nullptr);
        if (t.task == nullptr)
        {
            error = "Couldn't export " + t.file.getFileName() + ": nothing to render.";
            return;
        }
        tasks.push_back (std::move (t));
    }
}

juce::String RenderBatch::run (std::atomic<float>& progress, const std::atomic<bool>& cancel)
{
    if (error.isNotEmpty())
        return fail (error);
    for (size_t i = 0; i < tasks.size(); ++i)
    {
        auto& t = tasks[i];
        while (t.task->runJob() == juce::ThreadPoolJob::jobNeedsRunningAgain)
        {
            if (cancel)
                return fail ("Export cancelled.");
            progress = ((float) i + t.progress->load()) / (float) tasks.size();
        }
        if (t.task->errorMessage.isNotEmpty())
            return fail ("Couldn't export " + t.file.getFileName() + ": " + t.task->errorMessage);
        t.task.reset();   // its file closed, its graph gone before the next one's runs
    }
    progress = 1.0f;
    return {};
}

juce::String RenderBatch::fail (const juce::String& problem)
{
    for (auto& t : tasks)
    {
        t.task.reset();   // closes the file
        t.file.deleteFile();
    }
    for (int i = made.size(); --i >= 0;)   // innermost last made, first removed
        if (made[i].getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 0)
            made[i].deleteFile();
    return problem;
}

void Exporter::start (std::vector<te::Renderer::Parameters> renders, std::function<void (const juce::String&)> onDone)
{
    jassert (! renders.empty());
    cancel();
    cancelled = finished = false;
    progress = 0.0f;
    token = std::make_shared<bool> (true);

    // Tracktion's render mode for the song, begun here on the message thread and ended on the render thread before
    // the result is posted (as te::EditRenderer does), so playback can come back as soon as onDone runs.
    auto status = std::make_unique<te::Edit::ScopedRenderStatus> (*renders.front().edit, false);
    auto batch = std::make_unique<RenderBatch> (renders);
    thread = std::thread ([this, batch = std::move (batch), status = std::move (status), weak = std::weak_ptr<bool> (token),
                           onDone = std::move (onDone)]() mutable
    {
        const auto error = batch->run (progress, cancelled);
        batch.reset();
        status.reset();
        finished = true;
        juce::MessageManager::callAsync ([weak, onDone = std::move (onDone), error]
        {
            if (! weak.expired())
                onDone (error);
        });
    });
}

void Exporter::cancel()
{
    cancelled = true;
    token.reset();
    if (thread.joinable())
        thread.join();
}
} // namespace wwd
