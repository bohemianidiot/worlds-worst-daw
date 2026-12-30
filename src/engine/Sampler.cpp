#include "Sampler.h"
#include "WholeFile.h"

namespace wwd
{
using namespace stock;

namespace
{
const juce::Identifier sampleID ("sample"), sampleNameID ("sampleName"), rowNoteID ("rowNote");   // our PLUGIN properties

constexpr double fadeSeconds = 0.005;       // a stolen or stopped voice fades this fast, so it doesn't click
constexpr double longestSample = 600.0;     // DRAFT: 10 minutes

juce::String signedInt (float v, const char* unit)
{
    const auto n = juce::roundToInt (v);
    return (n > 0 ? "+" : "") + juce::String (n) + unit;
}
juce::String seconds (float v) { return v < 1.0f ? juce::String (juce::roundToInt (v * 1000.0f)) + " ms" : juce::String (v, 1) + " s"; }
juce::String pan (float v)
{
    const auto amount = juce::roundToInt (std::abs (v));
    return amount == 0 ? juce::String ("C") : juce::String (amount) + (v < 0.0f ? "L" : "R");
}

juce::AudioFormatManager& formats()
{
    struct Formats : juce::AudioFormatManager { Formats() { registerBasicFormats(); } };   // WAV, AIFF, FLAC, OGG, MP3
    static Formats manager;
    return manager;
}

std::shared_ptr<SampleData> decodeWhole (const juce::File& file)
{
    const auto reader = openSample (file);
    if (reader == nullptr || (double) reader->lengthInSamples / reader->sampleRate > longestSample)
        return nullptr;
    return readSample (*reader, reader->lengthInSamples);
}

/** Decodes a file into stereo audio; nullptr if it's missing, unreadable or too long. Samplers on the same file (a
    sliced loop's rows) share one copy of it. On the loader's one thread only. */
std::unique_ptr<SampleData> decode (const juce::File& file)
{
    static std::map<juce::String, std::weak_ptr<SampleData>> inUse;
    std::erase_if (inUse, [] (const auto& entry) { return entry.second.expired(); });
    const auto key = file.getFullPathName() + "|" + juce::String (file.getLastModificationTime().toMilliseconds()) + "|" + juce::String (file.getSize());
    auto whole = inUse[key].lock();
    if (whole == nullptr)
    {
        whole = decodeWhole (file);
        if (whole == nullptr)
            return nullptr;
        inUse[key] = whole;
    }
    auto data = std::make_unique<SampleData>();
    data->audio.setDataToReferTo (whole->audio.getArrayOfWritePointers(), whole->audio.getNumChannels(), whole->audio.getNumSamples());
    data->rate = whole->rate;
    data->whole = std::move (whole);
    return data;
}

/** One background thread for every Sampler's loads, so neither the audio nor the UI waits on the disk. Loads run in
    order, so the latest one always lands last. It lives until the app quits, never released by a job of its own. */
juce::ThreadPool& loader()
{
    static juce::ThreadPool pool { juce::ThreadPoolOptions{}.withThreadName ("Sample loader").withNumberOfThreads (1) };
    return pool;
}
} // namespace

struct SamplerPlugin::Shared
{
    RealtimeSwap<SampleData> sample;
    std::atomic<Status> status { Status::empty };
    std::atomic<double> seconds { 0.0 };   // the sample's length
    std::atomic<int> generation { 0 };   // a newer load makes an older one's result stale
    std::mutex waveLock;                 // the UI and the loader only, never the audio thread
    std::shared_ptr<const Waveform> wave;
};

//==============================================================================
juce::File songFolder (te::Edit& edit)
{
    return edit.editFileRetriever != nullptr ? edit.editFileRetriever().getParentDirectory() : juce::File();
}

bool isSampleFile (const juce::File& file)
{
    return file.hasFileExtension (juce::String (sampleFilePattern).removeCharacters ("*"));   // ".wav;.aif;..."
}

std::unique_ptr<juce::AudioFormatReader> openSample (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats().createReaderFor (file));
    return reader != nullptr && reader->sampleRate > 0.0 && reader->lengthInSamples > 0 ? std::move (reader) : nullptr;
}

std::unique_ptr<SampleData> readSample (juce::AudioFormatReader& reader, juce::int64 length)
{
    auto data = std::make_unique<SampleData>();
    data->rate = reader.sampleRate;
    const auto n = (int) std::min (length, reader.lengthInSamples);
    data->audio.setSize (2, n);
    reader.read (&data->audio, 0, n, 0, true, true);   // a mono file fills both channels
    return data;
}

/** The sample's shape for drawing: the min and max of both channels in each of `waveformBins` slices. */
std::shared_ptr<const Waveform> summariseSample (const SampleData& data)
{
    auto wave = std::make_shared<Waveform>();
    const auto length = data.audio.getNumSamples();
    for (int bin = 0; bin < waveformBins; ++bin)
    {
        const auto start = (int) ((juce::int64) length * bin / waveformBins);
        const auto end = std::max (start + 1, (int) ((juce::int64) length * (bin + 1) / waveformBins));
        auto range = data.audio.findMinMax (0, start, std::min (end, length) - start);
        range = range.getUnionWith (data.audio.findMinMax (1, start, std::min (end, length) - start));
        wave->push_back (range);
    }
    return wave;
}

SampleImport importSample (te::Edit& edit, const juce::File& source, bool forSampler)
{
    const auto name = source.getFileName();
    const auto song = songFolder (edit);
    if (song == juce::File())
        return { {}, "Save the song first." };

    if (std::unique_ptr<juce::AudioFormatReader> reader (formats().createReaderFor (source)); reader == nullptr || reader->sampleRate <= 0.0)
        return { {}, "Couldn't read " + name + " as audio." };
    else if (forSampler && (double) reader->lengthInSamples / reader->sampleRate > longestSample)
        return { {}, name + " is longer than 10 minutes." };

    const auto folder = song.getChildFile ("assets").getChildFile ("samples");
    const auto extension = source.getFileExtension();
    const auto kept = portableName (source.getFileNameWithoutExtension());
    auto target = folder.getChildFile (kept + extension);
    if (! source.isAChildOf (folder))
    {
        for (int n = 2; target.existsAsFile() && ! target.hasIdenticalContentTo (source); ++n)
            target = folder.getChildFile (kept + " " + juce::String (n) + extension);

        if (! target.existsAsFile() && ! (folder.createDirectory() && source.copyFileTo (target)))
            return { {}, "Couldn't copy " + name + " into the song folder." };
    }
    else
    {
        target = source;
    }

    return { target.getRelativePathFrom (song).replaceCharacter ('\\', '/'), {} };
}

juce::String loadSample (SamplerPlugin& sampler, const juce::File& file)
{
    const auto imported = importSample (sampler.edit, file);
    if (imported.error.isEmpty())
        sampler.setSample (imported.path, file.getFileNameWithoutExtension());
    return imported.error;
}

//==============================================================================
const char* SamplerPlugin::xmlTypeName = "wwdSampler";

SamplerPlugin::SamplerPlugin (te::PluginCreationInfo info) : StockPlugin (info), shared (std::make_shared<Shared>())
{
    // DRAFT ranges and tooltips; the defaults are approved (docs/systems/beat.md).
    noteLength = addFloat ("noteLength", "Note length", { 0.0f, 1.0f, 1.0f }, 0.0f,
                           [] (float v) { return v >= 0.5f ? "As played" : "Whole sample"; },
                           "Whole sample: a note plays the sample to the end (drums). As played: the sound stops when you "
                           "let go of the key (instruments).");
    volume = addFloat ("volume", "Volume", { -60.0f, 12.0f }, 0.0f, db, "Volume of this sound.");
    pan = addFloat ("pan", "Pan", { -100.0f, 100.0f }, 0.0f, wwd::pan, juce::String (juce::CharPointer_UTF8 ("Left\xe2\x80\x93right position.")));
    tune = addFloat ("tune", "Tune", { -24.0f, 24.0f, 1.0f }, 0.0f, [] (float v) { return signedInt (v, " semitones"); },
                     "Raises or lowers the pitch in semitones.");
    fineTune = addFloat ("fineTune", "Fine tune", { -100.0f, 100.0f, 1.0f }, 0.0f, [] (float v) { return signedInt (v, " cents"); },
                         "Small pitch adjustment, in hundredths of a semitone.");
    rootKey = addFloat ("rootKey", "Root key", { 0.0f, 127.0f, 1.0f }, 60.0f,
                        [] (float v) { return juce::MidiMessage::getMidiNoteName (juce::roundToInt (v), true, true, 4); },
                        "The key that plays the sample at its own pitch.");
    start = addFloat ("start", "Start", { 0.0f, 100.0f }, 0.0f, percent, "Skips the start of the sample.");
    end = addFloat ("end", "End", { 0.0f, 100.0f }, 100.0f, percent, "Where the sample stops, or goes back to Loop start.");
    loop = addFloat ("loop", "Loop", { 0.0f, 1.0f, 1.0f }, 0.0f, onOff, "Repeats from Loop start to End until you let go of the key.");
    loopStart = addFloat ("loopStart", "Loop start", { 0.0f, 100.0f }, 0.0f, percent, "Where the loop goes back to.");
    reverse = addFloat ("reverse", "Reverse", { 0.0f, 1.0f, 1.0f }, 0.0f, onOff, "Plays the sample backwards, from End to Start.");
    choke = addFloat ("choke", "Choke", { 0.0f, 8.0f, 1.0f }, 0.0f, [] (float v) { return v < 0.5f ? juce::String ("Off") : juce::String (juce::roundToInt (v)); },
                      "On a beat track: a hit on another row with the same number stops this one, as a closed hat stops the open one.");
    attack = addFloat ("attack", "Attack", skewed (0.0f, 5.0f, 0.3f), 0.0f, seconds, "How long the sound takes to fade in.");
    decay = addFloat ("decay", "Decay", skewed (0.0f, 5.0f, 0.3f), 0.5f, seconds,
                      "How long it takes to fall from full to the Sustain level.");
    sustain = addFloat ("sustain", "Sustain", { 0.0f, 100.0f }, 100.0f, percent,
                        "The level held while a key is down (As played) or until the sample ends (Whole sample).");
    release = addFloat ("release", "Release", skewed (0.0f, 5.0f, 0.3f), 0.02f, seconds,
                        "How long it fades out after you let go (As played).");
    velocity = addFloat ("velocity", "Velocity", { 0.0f, 100.0f }, 70.0f, percent,
                         "How much quieter softer notes are. 0%: every note is full volume.");

    rowNote = (int) state.getProperty (rowNoteID, -1);
    startLoad();
}

SamplerPlugin::~SamplerPlugin()
{
    notifyListenersOfDeletion();
}

void SamplerPlugin::setSample (const juce::String& relativePath, const juce::String& name)
{
    state.setProperty (sampleNameID, name, getUndoManager());
    state.setProperty (sampleID, relativePath, getUndoManager());
}

juce::String SamplerPlugin::getSamplePath() const   { return state[sampleID].toString(); }
juce::String SamplerPlugin::getSampleName() const   { return state[sampleNameID].toString(); }
void SamplerPlugin::setSampleName (const juce::String& name) { state.setProperty (sampleNameID, name, getUndoManager()); }
SamplerPlugin::Status SamplerPlugin::getStatus() const { return shared->status.load(); }
void SamplerPlugin::setRowNote (int n)              { state.setProperty (rowNoteID, n, getUndoManager()); }
int SamplerPlugin::getRowNote() const               { return rowNote.load(); }

double SamplerPlugin::getSecondsTuned() const
{
    return shared->seconds.load() / std::exp2 ((tune->getCurrentValue() + fineTune->getCurrentValue() / 100.0) / 12.0);
}

std::shared_ptr<const Waveform> SamplerPlugin::getWaveform() const
{
    const std::scoped_lock lock (shared->waveLock);
    return shared->wave;
}

StockPlugin::Readout SamplerPlugin::getReadout()
{
    switch (getStatus())
    {
        case Status::empty:   return { "Drop a sample here" };   // DRAFT wording
        case Status::missing: return { "Missing: " + getSamplePath().fromLastOccurrenceOf ("/", false, false), true };
        case Status::loading:
        case Status::ready:   break;
    }
    return { getSampleName() };
}

void SamplerPlugin::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& id)
{
    if (tree == state && id == sampleID)
        startLoad();
    else if (tree == state && id == rowNoteID)
        rowNote = (int) state.getProperty (rowNoteID, -1);
    if (tree == state && (id == rowNoteID || id == juce::Identifier (choke->paramID)))
        if (auto* track = getOwnerTrack())
            for (auto* row : track->pluginList.getPluginsOfType<SamplerPlugin>())
                row->findChokers();
    StockPlugin::valueTreePropertyChanged (tree, id);
}

void SamplerPlugin::findChokers()
{
    std::array<juce::uint64, 2> notes {};
    const auto groupOf = [] (const SamplerPlugin& s) { return (int) s.state.getProperty (s.choke->paramID, 0); };
    if (auto* track = getOwnerTrack(); track != nullptr && groupOf (*this) > 0 && getRowNote() >= 0)
        for (auto* other : track->pluginList.getPluginsOfType<SamplerPlugin>())
            if (const auto note = other->getRowNote(); other != this && note >= 0 && groupOf (*other) == groupOf (*this))
                notes[(size_t) note / 64] |= (juce::uint64) 1 << (note % 64);
    for (size_t i = 0; i < notes.size(); ++i)
        chokers[i] = notes[i];
}

void SamplerPlugin::startLoad()
{
    // Even "no sample" goes through the loader, so it can't be overtaken by a load still running.
    const auto path = getSamplePath();
    const auto generation = [&]
    {
        const std::scoped_lock lock (shared->waveLock);   // one step, or a load just finishing could say it is this one
        shared->status = path.isEmpty() ? Status::empty : Status::loading;
        return ++shared->generation;
    }();
    loader().addJob ([s = shared, file = path.isEmpty() ? juce::File() : songFolder (edit).getChildFile (path), generation]
    {
        auto data = file != juce::File() ? decode (file) : nullptr;
        const auto status = file == juce::File() ? Status::empty : data != nullptr ? Status::ready : Status::missing;
        auto wave = data != nullptr ? summariseSample (*data) : nullptr;
        const std::scoped_lock lock (s->waveLock);
        if (s->generation != generation)
            return;   // another load has started since
        s->wave = std::move (wave);
        s->seconds = data != nullptr ? (double) data->audio.getNumSamples() / data->rate : 0.0;
        s->sample.set (std::move (data));
        s->status = status;   // never touches the `sample` property: a missing file keeps its path
    });
}

//==============================================================================
void SamplerPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    findChokers();
    rate = info.sampleRate;
    fadeStep = (float) (1.0 / (fadeSeconds * rate));
    for (auto* smoothed : { &leftGain, &rightGain })
        smoothed->reset (rate, smoothingSeconds);
    setGainTargets();
    for (auto* smoothed : { &leftGain, &rightGain })
        smoothed->setCurrentAndTargetValue (smoothed->getTargetValue());
    reset();
}

double SamplerPlugin::getTailLength() const
{
    if (noteLength->getCurrentValue() >= 0.5f || loop->getCurrentValue() >= 0.5f)
        return release->getCurrentValue();
    // A whole sample rings on past its note, longer the lower it's played: two octaves under the root key is allowed for.
    const auto part = std::max (0.0f, end->getCurrentValue() - start->getCurrentValue()) / 100.0;
    return shared->seconds * part / std::exp2 (tune->getCurrentValue() / 12.0 - 2.0);
}

void SamplerPlugin::reset()
{
    for (auto& voice : voices)
        voice.stage = Voice::Stage::off;
    bends.centre();
}

void SamplerPlugin::setGainTargets()
{
    // The Utility's constant-power pan, unity in the centre.
    const auto angle = (pan->getCurrentValue() / 100.0f + 1.0f) * juce::MathConstants<float>::pi / 4.0f;
    const auto level = juce::Decibels::decibelsToGain (volume->getCurrentValue(), -60.0f) * juce::MathConstants<float>::sqrt2;
    leftGain.setTargetValue (level * std::cos (angle));
    rightGain.setTargetValue (level * std::sin (angle));
}

void SamplerPlugin::fadeOut (Voice& voice)
{
    if (voice.stage != Voice::Stage::off && voice.fade >= 1.0f)
        voice.fade = 1.0f - fadeStep;
}

SamplerPlugin::Region SamplerPlugin::regionOf (const SampleData& sample) const
{
    const auto length = (double) sample.audio.getNumSamples();
    const auto at = [length] (const te::AutomatableParameter::Ptr& p) { return (double) p->getCurrentValue() / 100.0 * length; };
    Region r;
    r.first = at (start);
    r.last = at (end);
    r.backwards = reverse->getCurrentValue() >= 0.5f;
    r.loopFrom = juce::jlimit (r.first, std::max (r.first, r.last), at (loopStart));
    r.looping = loop->getCurrentValue() >= 0.5f && r.last - r.loopFrom >= 16.0;
    if (r.looping)   // the repeat blends into what came just before it, so it doesn't click
        r.crossfade = std::min ({ 0.01 * sample.rate, (r.last - r.loopFrom) / 2.0, r.backwards ? length - r.last : r.loopFrom });
    r.cutStart = r.first > 0.0;
    r.cutEnd = r.last < length;
    return r;
}

void SamplerPlugin::noteOn (const SampleData& sample, const Region& region, int midiChannel, int note, int velocityValue, float pitchedAs)
{
    // A 17th note steals the oldest, which fades out in a spare slot.
    int playing = 0;
    Voice* oldest = nullptr;
    for (auto& voice : voices)
    {
        if (voice.stage == Voice::Stage::off || voice.fade < 1.0f)
            continue;
        ++playing;
        if (oldest == nullptr || voice.age < oldest->age)
            oldest = &voice;
    }
    if (playing >= maxVoices && oldest != nullptr)
        fadeOut (*oldest);

    // A free slot, else the fading voice closest to silence.
    Voice* slot = nullptr;
    for (auto& voice : voices)
        if (voice.stage == Voice::Stage::off)
            slot = &voice;
    for (auto& voice : voices)
        if (slot == nullptr || (slot->stage != Voice::Stage::off && voice.fade < slot->fade))
            slot = &voice;

    if (slot == nullptr || region.first >= region.last)
        return;

    auto& v = *slot;
    const auto semitones = pitchedAs - rootKey->getCurrentValue() + tune->getCurrentValue() + fineTune->getCurrentValue() / 100.0f;
    const auto amount = velocity->getCurrentValue() / 100.0f;
    const auto hit = (float) velocityValue / 127.0f;

    for (auto& other : voices)
        other.bend.noteStarts (midiChannel, other.isDown);
    v.bend.start (midiChannel, bends);
    v.bentBy = std::exp2 (v.bend.advance (bends, 0, rate) / 12.0);
    v.isDown = true;
    v.channel = midiChannel;
    v.note = note;
    v.position = region.backwards ? region.last - 1.0 : region.first;
    v.increment = std::pow (2.0, semitones / 12.0) * sample.rate / rate;
    v.gain = (1.0f - amount) + amount * hit * hit;   // DRAFT curve: velocity 64 at 100% is about -12 dB
    v.sustainLevel = sustain->getCurrentValue() / 100.0f;
    v.fade = 1.0f;
    v.held = noteLength->getCurrentValue() >= 0.5f || region.looping;   // a loop has no end of its own
    v.age = ++notesStarted;

    const auto attackSamples = attack->getCurrentValue() * (float) rate;
    if (attackSamples >= 1.0f)
    {
        v.stage = Voice::Stage::attack;
        v.level = 0.0f;
        v.step = 1.0f / attackSamples;
    }
    else
    {
        v.stage = Voice::Stage::decay;
        v.level = 1.0f;
        v.step = 0.0f;
    }
}

void SamplerPlugin::noteOff (int midiChannel, int note)
{
    for (auto& v : voices)
    {
        if (v.channel == midiChannel && v.note == note)
            v.isDown = false;
        if (v.held && v.channel == midiChannel && v.note == note)
            letGo (v);
    }
}

void SamplerPlugin::letGo (Voice& v)
{
    if (v.stage == Voice::Stage::off || v.stage == Voice::Stage::release)
        return;
    const auto releaseSamples = release->getCurrentValue() * (float) rate;
    if (releaseSamples < 1.0f)
    {
        fadeOut (v);
        v.held = false;
    }
    else
    {
        v.stage = Voice::Stage::release;
        v.step = v.level / releaseSamples;
    }
}

void SamplerPlugin::renderVoice (Voice& v, const SampleData& sample, const Region& region, float& left, float& right)
{
    const auto length = sample.audio.getNumSamples();
    const auto index = (int) std::floor (v.position);
    if (index < 0 || index >= length)
    {
        v.stage = Voice::Stage::off;
        return;
    }

    const auto f = (float) (v.position - index);
    const auto g = v.gain * v.level * v.fade;
    auto l = readCubic (sample, 0, index, f), r = readCubic (sample, 1, index, f);
    const auto loopLength = region.last - region.loopFrom;
    const auto toEdge = region.backwards ? v.position - (region.looping ? region.loopFrom : region.first) : region.last - v.position;   // to its edge
    if (region.looping && toEdge < region.crossfade)
    {
        const auto other = v.position + (region.backwards ? loopLength : -loopLength);
        const auto i = (int) std::floor (other);
        if (i >= 0 && i < length)
        {
            const auto blend = (float) juce::jlimit (0.0, 1.0, 1.0 - toEdge / region.crossfade);
            l += (readCubic (sample, 0, i, (float) (other - i)) - l) * blend;
            r += (readCubic (sample, 1, i, (float) (other - i)) - r) * blend;
        }
    }
    else if (! region.looping && (region.backwards ? region.cutStart : region.cutEnd) && toEdge < v.increment * v.bentBy / fadeStep)
    {
        fadeOut (v);   // End is inside the sound: a quick fade, not a click
    }
    left += l * g;
    right += r * g;
    v.position += (region.backwards ? -v.increment : v.increment) * v.bentBy;
    if (region.looping && (region.backwards ? v.position < region.loopFrom : v.position >= region.last))
        v.position = region.backwards ? region.last - std::fmod (region.loopFrom - v.position, loopLength)
                                      : region.loopFrom + std::fmod (v.position - region.last, loopLength);
    else if (! region.looping && (region.backwards ? v.position < region.first : v.position >= region.last))
        v.stage = Voice::Stage::off;

    // The envelope, in straight-line segments.
    switch (v.stage)
    {
        case Voice::Stage::attack:
            if ((v.level += v.step) < 1.0f)
                break;
            v.level = 1.0f;
            v.stage = Voice::Stage::decay;
            v.step = 0.0f;
            [[fallthrough]];
        case Voice::Stage::decay:
            if (v.step == 0.0f)   // entering decay: work out its slope
            {
                const auto decaySamples = decay->getCurrentValue() * (float) rate;
                v.step = decaySamples >= 1.0f ? std::max (1.0e-9f, (1.0f - v.sustainLevel) / decaySamples) : 1.0f;
            }
            if ((v.level -= v.step) <= v.sustainLevel)
            {
                v.level = v.sustainLevel;
                v.stage = Voice::Stage::sustain;
            }
            break;
        case Voice::Stage::release:
            if ((v.level -= v.step) <= 0.0f)
                v.stage = Voice::Stage::off;
            break;
        case Voice::Stage::sustain:
            if (v.level <= 0.0f)   // nothing left to hear
                v.stage = Voice::Stage::off;
            break;
        case Voice::Stage::off:
            break;
    }

    if (v.fade < 1.0f && (v.fade -= fadeStep) <= 0.0f)
        v.stage = Voice::Stage::off;
}

void SamplerPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    if (fc.destBuffer == nullptr || fc.destBuffer->getNumChannels() < 2)
        return;

    SCOPED_REALTIME_CHECK
    begin();
    const auto* sample = shared->sample.acquire();
    if (sample != lastSample)   // a new sample: the old one's voices can't continue
    {
        reset();
        lastSample = sample;
    }

    auto* left = fc.destBuffer->getWritePointer (0, fc.bufferStartSample);
    auto* right = fc.destBuffer->getWritePointer (1, fc.bufferStartSample);
    auto* midi = fc.bufferForMidiMessages;
    const auto row = rowNote.load();
    const auto region = sample != nullptr ? regionOf (*sample) : Region();
    setGainTargets();
    if (region.looping)   // Loop turned on under a sounding note: from now on it ends with its key, as any loop
        for (auto& voice : voices)
            if (! voice.held && voice.fade >= 1.0f)
            {
                voice.held = true;
                if (! voice.isDown)
                    letGo (voice);
            }

    if (midi != nullptr && midi->isAllNotesOff)
        for (auto& voice : voices)
            fadeOut (voice);

    const auto* event = midi != nullptr ? midi->begin() : nullptr;
    const auto* end = midi != nullptr ? midi->end() : nullptr;

    for (int i = 0; i < fc.bufferNumSamples; ++i)
    {
        // Events at or past the block's end (live keys while stopped) play on its last sample, so none are lost.
        auto pendingPitch = 0;   // a row's Pitch reaches only a note-on on the same sample: never a later hit
        for (; event != end && juce::jlimit (0, fc.bufferNumSamples - 1, juce::roundToInt (event->getTimeStamp() * rate)) <= i; ++event)
        {
            const auto& m = *event;
            if (m.isPitchWheel() || (m.isController() && ! m.isAllNotesOff() && ! m.isAllSoundOff()))
            {
                if (row < 0 || m.getChannel() > 1)   // a row bends by its notes' own lines only
                    bends.handle (m);
                continue;
            }
            const auto mine = row < 0 || ((m.isNoteOnOrOff() || m.isAftertouch()) && m.getNoteNumber() == row);
            if (m.isAllNotesOff() || m.isAllSoundOff())
            {
                for (auto& voice : voices)
                    fadeOut (voice);
            }
            else if (! mine)
            {
                if (m.isNoteOn() && (chokers[(size_t) m.getNoteNumber() / 64].load() >> (m.getNoteNumber() % 64) & 1) != 0)
                    for (auto& voice : voices)
                        fadeOut (voice);
                continue;
            }
            else if (m.isAftertouch() && row >= 0)   // a row's Pitch, for its note-on next on this sample
            {
                pendingPitch = m.getAfterTouchValue() - pitchCentre;
            }
            else if (m.isNoteOn() && sample != nullptr)
            {
                const auto pitchedAs = row < 0 ? (float) m.getNoteNumber() : (float) (60 + pendingPitch);
                noteOn (*sample, region, m.getChannel(), m.getNoteNumber(), m.getVelocity(), pitchedAs);
                pendingPitch = 0;
            }
            else if (m.isNoteOff())
            {
                noteOff (m.getChannel(), m.getNoteNumber());
            }
        }

        if (i % 16 == 0)
            for (auto& voice : voices)
                if (voice.stage != Voice::Stage::off)
                {
                    const auto bend = voice.bend.advance (bends, 16, rate);
                    voice.bentBy = bend != 0.0f ? std::exp2 (bend / 12.0) : 1.0;
                }

        float l = 0.0f, r = 0.0f;
        if (sample != nullptr)
            for (auto& voice : voices)
                if (voice.stage != Voice::Stage::off)
                    renderVoice (voice, *sample, region, l, r);

        left[i] += l * leftGain.getNextValue();
        right[i] += r * rightGain.getNextValue();
    }

    const Voice* newest = nullptr;
    for (const auto& voice : voices)
        if (voice.stage != Voice::Stage::off && (newest == nullptr || voice.age > newest->age))
            newest = &voice;
    playPosition = newest != nullptr && sample != nullptr ? (float) (newest->position / sample->audio.getNumSamples()) : -1.0f;
    levelOut.write (left, right, fc.bufferNumSamples);

    shared->sample.release();
}
} // namespace wwd
