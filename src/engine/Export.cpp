#include "Export.h"
#include "Effects.h"
#include "Session.h"
#include "Timeline.h"
#include "Mixer.h"
#include "Modulation.h"

namespace wwd
{
namespace
{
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

te::TimeDuration ringOut (const te::Plugin::Array& plugins)
{
    double all = 4.0;   // DRAFT: at least 4 s, at most 30
    for (auto* plugin : plugins)
        if (plugin->isEnabled())
            all += juce::jlimit (0.0, 30.0, plugin->getTailLength());   // some hosted plugins say for ever
    return te::TimeDuration::fromSeconds (std::min (all, 30.0));
}

std::vector<te::Renderer::Parameters> exportRenders (te::Edit& edit, const juce::File& folder, const juce::String& songName,
                                                     ExportRange range, bool stems, int bitDepth, double sampleRate)
{
    static juce::WavAudioFormat wav;
    te::Renderer::Parameters base (edit);
    base.audioFormat = &wav;
    base.bitDepth = bitDepth;
    base.ditheringEnabled = bitDepth == 16;   // a fade's last notes would crackle; at 24 the noise is far below any converter's
    base.sampleRateForAudio = sampleRate;
    base.canRenderInMono = false;   // always stereo: what a mix and stems are delivered as
    base.checkNodesForAudio = false;   // an empty track still gets its (silent) stem
    base.time = range.timeIn (edit).value_or (te::TimeRange());
    if (range.kind == ExportRange::song)   // a loop stays exactly a loop long
        base.endAllowance = ringOut (te::getAllPlugins (edit, true));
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

namespace
{
/** What a render of a few tracks also needs, for as long as its graph is being built (then all is as it was; the
    graph keeps what it was built with).
    Tracktion renders a send or a sidechain key only along with its source track, and a source's own output would then be
    heard too. So sources outside the render go to a bus made for the moment, its fader all the way down: their sends and
    keys arrive and they don't. A rendered track that goes to a bus outside the render goes straight to Main, or it
    would be silent. Main's modulation sources reach into every track, and Tracktion runs them only with Main's devices:
    a render without those takes Main with each of them off, which leaves them out of the graph. */
class RenderRoutes
{
public:
    explicit RenderRoutes (te::Renderer::Parameters& p) : edit (*p.edit)
    {
        if (! p.useMasterPlugins && ! sourcesOf (mainTrack (edit)).empty())
        {
            p.useMasterPlugins = true;
            auto plugins = edit.getMasterPluginList().getPlugins();
            plugins.add (edit.getMasterVolumePlugin().get());
            for (auto* plugin : plugins)
                if (plugin->isEnabled())
                    set (plugin->state, te::IDs::enabled, false);
        }

        const auto all = te::getAllTracks (edit);
        juce::Array<te::AudioTrack*> wanted;
        for (int i = 0; i < all.size(); ++i)
            if (auto* track = p.tracksToDo[i] ? dynamic_cast<te::AudioTrack*> (all[i]) : nullptr)
                wanted.add (track);
        for (auto* track : wanted)
            if (auto* bus = outputOf (*track); bus != nullptr && ! reachesAny (*track, wanted))
                pointAt (*track, te::DeviceManager::getDefaultAudioOutDeviceName (false));

        juce::Array<te::AudioTrack*> feeders;
        for (bool found = true; found;)   // a feeder can have feeders
        {
            found = false;
            auto heard = wanted;
            heard.addArray (feeders);
            for (auto* track : te::getAudioTracks (edit))
                if (! heard.contains (track) && ! reachesAny (*track, heard) && feedsAny (*track, heard))
                {
                    feeders.add (track);
                    found = true;
                    break;
                }
        }
        if (feeders.isEmpty())
            return;

        juce::ValueTree fader (te::IDs::PLUGIN), track (te::IDs::TRACK);
        fader.setProperty (te::IDs::type, te::VolumeAndPanPlugin::xmlTypeName, nullptr);
        fader.setProperty (te::IDs::volume, 0.0, nullptr);
        track.appendChild (fader, nullptr);
        edit.state.appendChild (track, nullptr);   // last, so no other track's number changes
        sink = te::getAudioTracks (edit).getLast();
        for (auto* feeder : feeders)
            if (! reachesAny (*feeder, feeders))   // one inside another feeder arrives through it
                pointAt (*feeder, "track " + juce::String (sink->getAudioTrackNumber()));
        p.tracksToDo.setBit (te::getAllTracks (edit).indexOf (sink.get()));
    }

    ~RenderRoutes()
    {
        for (auto& [state, name, value] : before)
            if (value.isVoid())
                state.removeProperty (name, nullptr);
            else
                state.setProperty (name, value, nullptr);
        if (sink != nullptr)
            edit.state.removeChild (sink->state, nullptr);
    }

    te::AudioTrack::Ptr sink;

private:
    te::Edit& edit;
    struct Was { juce::ValueTree state; juce::Identifier name; juce::var value; };
    std::vector<Was> before;

    void set (juce::ValueTree state, const juce::Identifier& name, const juce::var& value)
    {
        before.push_back ({ state, name, state[name] });
        state.setProperty (name, value, nullptr);
    }

    void pointAt (te::AudioTrack& track, const juce::String& name)
    {
        track.getOutput().flushStateToValueTree();
        set (track.state.getChildWithName (te::IDs::OUTPUTDEVICES).getChildWithName (te::IDs::DEVICE), te::IDs::name, name);
    }

    /** Whether the track's output goes into one of these, directly or through other buses. */
    static bool reachesAny (te::AudioTrack& track, const juce::Array<te::AudioTrack*>& these)
    {
        for (auto* bus = outputOf (track); bus != nullptr; bus = outputOf (*bus))
            if (these.contains (bus))
                return true;
        return false;
    }

    /** Whether it sends to, or keys a device on, one of these or a track heard through them. */
    bool feedsAny (te::AudioTrack& source, const juce::Array<te::AudioTrack*>& these) const
    {
        const auto heard = [&these] (te::AudioTrack* track) { return track != nullptr && (these.contains (track) || reachesAny (*track, these)); };
        for (auto* send : sendsOf (source))
            if (heard (busOf (*send)))
                return true;
        for (auto* track : te::getAudioTracks (edit))
            if (heard (track))
                for (auto* plugin : track->pluginList)
                    if (sidechainOf (*plugin) == &source)
                        return true;
        return false;
    }
};

/** Cuts what's below -70 dB off a wav's end, down to `shortest` seconds. If it can't, the file is left as it was. */
void cutSilence (const juce::File& file, double shortest)
{
    juce::WavAudioFormat wav;
    juce::TemporaryFile cut (file);
    {
        const std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (file.createInputStream().release(), true));
        if (reader == nullptr)
            return;
        const auto threshold = juce::Decibels::decibelsToGain (-70.0f);
        const auto least = std::min (reader->lengthInSamples, (juce::int64) std::ceil (shortest * reader->sampleRate));
        constexpr int chunk = 32768;
        juce::AudioBuffer<float> buffer ((int) reader->numChannels, chunk);
        auto end = reader->lengthInSamples;
        while (end > least)
        {
            const auto n = (int) std::min<juce::int64> (chunk, end - least);
            if (! reader->read (&buffer, 0, n, end - n, true, true))
                return;
            int loud = n;
            while (loud > 0 && buffer.getMagnitude (loud - 1, 1) <= threshold)
                --loud;
            end -= n - loud;
            if (loud > 0)
                break;
        }
        if (end == reader->lengthInSamples)
            return;
        auto stream = cut.getFile().createOutputStream();
        if (stream == nullptr)
            return;
        const std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), reader->sampleRate, reader->numChannels, (int) reader->bitsPerSample, reader->metadataValues, 0));
        if (writer == nullptr)
            return;
        stream.release();   // the writer's now
        if (! writer->writeFromAudioReader (*reader, 0, end))
            return;
    }
    cut.overwriteTargetFileWithTemporary();
}

/** Whether a render reached its end: a write that failed (a full disk) leaves a shorter file, or none. */
bool isWhole (const juce::File& file, double seconds)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    return reader != nullptr && (double) reader->lengthInSamples / reader->sampleRate > seconds - 0.1;
}
} // namespace

RenderBatch::RenderBatch (const std::vector<te::Renderer::Parameters>& renders)
{
    if (! renders.empty())
        backToArrangement (*renders.front().edit);   // a render plays the arrangement, and would share the cells' launches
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
        auto routed = params;
        if (params.endAllowance > te::TimeDuration())
        {
            t.shortest = params.time.getLength().inSeconds();
            routed.time = params.time.withEnd (params.time.getEnd() + params.endAllowance);
            routed.endAllowance = {};
        }
        t.length = routed.time.getLength().inSeconds();
        RenderRoutes routes (routed);
        if (routes.sink != nullptr)
            sinks.push_back (routes.sink);
        t.task = te::render_utils::createRenderTask (routed, {}, t.progress.get(), nullptr);
        if (t.task == nullptr)
        {
            error = "Couldn't export " + t.file.getFileName() + ": nothing to render.";
            return;
        }
        tasks.push_back (std::move (t));
    }
}

RenderBatch::~RenderBatch()
{
    if (isDone)
        return;
    for (auto& t : tasks)
    {
        t.task.reset();   // closes the file
        t.file.deleteFile();
    }
    for (int i = made.size(); --i >= 0;)   // innermost last made, first removed
        if (made[i].getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 0)
            made[i].deleteFile();
}

juce::String RenderBatch::run (std::atomic<float>& progress, const std::atomic<bool>& cancel)
{
    if (error.isNotEmpty())
        return error;
    for (size_t i = 0; i < tasks.size(); ++i)
    {
        auto& t = tasks[i];
        while (t.task->runJob() == juce::ThreadPoolJob::jobNeedsRunningAgain)
        {
            if (cancel)
                return "Export cancelled.";
            progress = ((float) i + t.progress->load()) / (float) tasks.size();
        }
        if (t.task->errorMessage.isNotEmpty())
            return "Couldn't export " + t.file.getFileName() + ": " + t.task->errorMessage;
        t.task.reset();   // its file closed, its graph gone before the next one's runs
        if (! isWhole (t.file, t.length))   // Tracktion doesn't say when a write fails
            return "Couldn't export " + t.file.getFileName() + ": it couldn't all be written. Is the disk full?";
        if (t.shortest.has_value())
            cutSilence (t.file, *t.shortest);
    }
    progress = 1.0f;
    isDone = true;
    return {};
}

/** The render's thread. Tracktion sets a render up and takes it down on the message thread, waiting for it; cancelling
    waits for this thread from there. So this is a JUCE thread, whose signal to exit ends Tracktion's wait, and the batch
    ends on the message thread, finished or cancelled. */
class Exporter::Worker final : public juce::Thread
{
public:
    Worker (Exporter& e, const std::vector<te::Renderer::Parameters>& renders, std::function<void (const juce::String&)> done)
        : juce::Thread ("Export"), exporter (e), status (std::make_unique<te::Edit::ScopedRenderStatus> (*renders.front().edit, false)),
          batch (std::make_unique<RenderBatch> (renders)), onDone (std::move (done))
    {
    }

    /** Cancelled, unless it had finished: even one that had just written its last file leaves none. */
    ~Worker() override
    {
        signalThreadShouldExit();   // before the render sees `cancelled`, so nothing it ends with waits for this thread
        exporter.cancelled = true;
        stopThread (-1);
        if (batch != nullptr)
            batch->discard();
    }

    void run() override
    {
        const auto error = batch->run (exporter.progress, exporter.cancelled);
        juce::MessageManager::callAsync ([this, alive = std::weak_ptr<bool> (token), error]
        {
            if (! alive.expired())
                finish (error);
        });
    }

private:
    void finish (const juce::String& error)
    {
        waitForThreadToExit (-1);
        batch.reset();
        status.reset();   // so playback can come back as soon as onDone runs
        exporter.finished = true;
        const auto done = std::move (onDone);   // it may start another render, which ends this
        done (error);
    }

    Exporter& exporter;
    std::unique_ptr<te::Edit::ScopedRenderStatus> status;   // Tracktion's render mode for the song
    std::unique_ptr<RenderBatch> batch;                     // after `status`: gone before it
    std::function<void (const juce::String&)> onDone;
    std::shared_ptr<bool> token = std::make_shared<bool> (true);   // a cancelled export's result never arrives
};

Exporter::Exporter() = default;
Exporter::~Exporter() { cancel(); }

void Exporter::start (std::vector<te::Renderer::Parameters> renders, std::function<void (const juce::String&)> onDone)
{
    jassert (! renders.empty());
    cancel();
    cancelled = finished = false;
    progress = 0.0f;
    worker = std::make_unique<Worker> (*this, renders, std::move (onDone));
    worker->startThread();
}

void Exporter::cancel()
{
    worker.reset();
}
} // namespace wwd
