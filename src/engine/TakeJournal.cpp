#include "TakeJournal.h"
#include "ClipTime.h"
#include "CellRecorder.h"
#include "Song.h"
#include "WholeFile.h"

namespace wwd
{
namespace
{
const juce::Identifier takeTag ("take"), fileAttr ("file"), trackAttr ("track"), fromAttr ("from"), toAttr ("to");
}

TakeJournal::TakeJournal (const juce::File& songFile) : journalFile (fileFor (songFile)), folder (songFile.getParentDirectory()) {}

juce::File TakeJournal::fileFor (const juce::File& songFile)
{
    return songFile.getSiblingFile (songFile.getFileName() + ".takes");
}

std::vector<TakeJournal::Take> TakeJournal::read() const
{
    std::vector<Take> takes;
    if (const auto xml = juce::XmlDocument::parse (journalFile))
        for (auto* e : xml->getChildWithTagNameIterator (takeTag.toString()))
            if (const auto track = te::EditItemID::fromString (e->getStringAttribute (trackAttr.toString())); auto* notes = e->getFirstChildElement())
                takes.push_back ({ {}, track, juce::ValueTree::fromXml (*notes) });
            else if (const auto file = folder.getChildFile (e->getStringAttribute (fileAttr.toString())); file.existsAsFile())
                takes.push_back ({ file, track, {}, { te::TimePosition::fromSeconds (e->getDoubleAttribute (fromAttr.toString())),
                                                      te::TimePosition::fromSeconds (e->getDoubleAttribute (toAttr.toString(), te::Edit::getMaximumEditEnd().inSeconds())) } });
    return takes;
}

void TakeJournal::write (const std::vector<Take>& takes) const
{
    juce::XmlElement xml ("takes");   // paths relative to the song, so a copied song folder still recovers
    for (const auto& take : takes)
    {
        auto* e = xml.createNewChildElement (takeTag.toString());
        if (take.notes.isValid())
            e->addChildElement (take.notes.createXml().release());
        else
        {
            e->setAttribute (fileAttr.toString(), take.file.getRelativePathFrom (folder).replaceCharacter ('\\', '/'));
            e->setAttribute (fromAttr.toString(), take.keeps.getStart().inSeconds());
            e->setAttribute (toAttr.toString(), take.keeps.getEnd().inSeconds());
        }
        e->setAttribute (trackAttr.toString(), take.track.toString());
    }
    writeWhole (journalFile, xml.toString());
}

void TakeJournal::add (const juce::File& wav, te::EditItemID track, te::TimeRange keeps)
{
    auto takes = read();
    takes.push_back ({ wav, track, {}, keeps });
    added.push_back (takes.back());
    write (takes);
}

void TakeJournal::add (const juce::ValueTree& notes, te::EditItemID slot)
{
    auto takes = read();
    for (auto* list : { &takes, &added })
    {
        std::erase_if (*list, [slot] (const Take& t) { return t.track == slot; });
        list->push_back ({ {}, slot, notes });
    }
    write (takes);
}

bool TakeJournal::has (te::EditItemID target) const
{
    const auto takes = read();
    return std::any_of (takes.begin(), takes.end(), [target] (const Take& t) { return t.track == target; });
}

void TakeJournal::remove (te::EditItemID track) { removeIf ([track] (const Take& t) { return t.track == track; }); }
void TakeJournal::remove (te::EditItemID track, const juce::File& wav) { removeIf ([&] (const Take& t) { return t.track == track && t.file == wav; }); }

void TakeJournal::removeIf (const std::function<bool (const Take&)>& gone)
{
    std::erase_if (added, gone);
    if (! exists())
        return;
    auto takes = read();
    std::erase_if (takes, gone);
    if (takes.empty())
        clear();
    else
        write (takes);
}

void TakeJournal::moveTo (const juce::File& songFile)
{
    TakeJournal next (songFile);
    next.added = added;
    if (! added.empty())
        next.write (added);
    for (const auto& take : next.added)
        remove (take.track, take.file);
    *this = next;
}

void TakeJournal::clear()
{
    added.clear();
    journalFile.deleteFile();
}

//==============================================================================
std::optional<RepairedTake> repairTake (const juce::File& wav)
{
    // Walk the chunks to find "fmt " (frame size, rate) and "data" (the engine writes it last).
    juce::FileInputStream in (wav);
    if (! in.openedOk() || in.readInt() != (int) juce::ByteOrder::littleEndianInt ("RIFF"))
        return {};
    in.skipNextBytes (4);
    if (in.readInt() != (int) juce::ByteOrder::littleEndianInt ("WAVE"))
        return {};

    int blockAlign = 0;
    double sampleRate = 0;
    juce::int64 dataSizeAt = -1, dataStart = 0;
    while (! in.isExhausted())
    {
        const auto id = in.readInt();
        const auto sizePos = in.getPosition();
        const auto size = (juce::uint32) in.readInt();
        if (id == (int) juce::ByteOrder::littleEndianInt ("fmt "))
        {
            in.skipNextBytes (2);
            in.skipNextBytes (2);
            sampleRate = (juce::uint32) in.readInt();
            in.skipNextBytes (4);
            blockAlign = in.readShort();
        }
        else if (id == (int) juce::ByteOrder::littleEndianInt ("data"))
        {
            dataSizeAt = sizePos;
            dataStart = sizePos + 4;
            break;
        }
        in.setPosition (sizePos + 4 + (juce::int64) size + (size & 1));
    }

    if (blockAlign <= 0 || sampleRate <= 0 || dataSizeAt < 0)
        return {};

    const auto frames = (wav.getSize() - dataStart) / blockAlign;
    if (frames <= 0)
        return {};
    const auto dataBytes = frames * blockAlign;

    {
        juce::FileOutputStream out (wav);   // opens at the end
        if (! out.openedOk() || ! out.setPosition (dataStart + dataBytes) || ! out.truncate().wasOk())
            return {};
        out.setPosition (dataSizeAt);
        out.writeInt ((int) dataBytes);
        out.setPosition (4);
        out.writeInt ((int) (dataStart + dataBytes - 8));
    }

    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatReader> reader (format.createReaderFor (new juce::FileInputStream (wav), true));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return {};

    const auto reference = reader->metadataValues.getValue (juce::WavAudioFormat::bwavTimeReference, "0").getLargeIntValue();
    return RepairedTake { te::TimePosition::fromSeconds ((double) reference / sampleRate),
                          te::TimeDuration::fromSeconds ((double) reader->lengthInSamples / sampleRate) };
}

int recoverTakes (te::Edit& edit, TakeJournal& journal)
{
    int recovered = 0;
    for (const auto& take : journal.read())
    {
        auto* slot = te::findClipSlotForID (edit, take.track);
        auto* cellTrack = slot != nullptr ? dynamic_cast<te::AudioTrack*> (&slot->track) : nullptr;
        if (take.notes.isValid())
        {
            if (cellTrack != nullptr && CellRecorder::putNotes (*cellTrack, slot->getIndex(), take.notes) != nullptr)
                ++recovered;
            continue;
        }
        bool used = false;
        const auto look = [&] (te::Clip* clip)
        {
            if (auto* wave = dynamic_cast<te::WaveAudioClip*> (clip))
                used = used || wave->getOriginalFile().getFileName() == take.file.getFileName() || otherWayRound (*wave).getFileName() == take.file.getFileName();
        };
        for (auto* track : te::getAudioTracks (edit))
        {
            for (auto* clip : track->getClips())
                look (clip);
            for (auto* one : track->getClipSlotList().getClipSlots())
                look (one->getClip());
        }
        if (used)
            continue;

        const auto repaired = repairTake (take.file);
        if (! repaired)
            continue;

        if (cellTrack != nullptr)
        {
            const auto bpm = edit.tempoSequence.getBeatsPerSecondAt (repaired->start) * 60.0;
            if (CellRecorder::putSound (*cellTrack, slot->getIndex(), take.file, bpm, repaired->length.inSeconds() * bpm / 60.0, true) != nullptr)
                ++recovered;
            continue;
        }

        auto* track = dynamic_cast<te::AudioTrack*> (te::findTrackForID (edit, take.track));
        if (track == nullptr)
        {
            track = addAudioTrack (edit);
            track->setName ("Recovered");
        }
        const auto recorded = te::TimeRange (repaired->start, repaired->length);
        if (! recorded.overlaps (take.keeps))   // cut off before the punch, or in the count-in
            continue;
        const auto kept = recorded.getIntersectionWith (take.keeps);
        const te::ClipPosition position { kept, kept.getStart() - recorded.getStart() };
        if (auto clip = te::insertWaveClip (*track, "Recovered " + take.file.getFileNameWithoutExtension(), take.file,
                                            position, te::DeleteExistingClips::no))
        {
            overwriteUnder (*clip);
            ++recovered;
        }
    }
    return recovered;
}
} // namespace wwd
