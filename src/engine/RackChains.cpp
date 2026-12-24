#include "RackChains.h"
#include "Bounce.h"
#include "Devices.h"
#include "MidiEffects.h"
#include "RowChannels.h"

namespace wwd
{
using namespace stock;

const char* RackPartPlugin::xmlTypeName = "wwdRackPart";

namespace
{
const juce::Identifier partID ("wwdPart");
const char* const partNames[] { "split", "strip", "join" };

/** The parts of a rack find each other by its id, on its track: two songs, or a track and its copy, each have their own. */
std::shared_ptr<ChainSum> sumFor (te::Edit& edit, const juce::String& track, const juce::String& rack)
{
    static std::map<std::tuple<te::Edit*, juce::String, juce::String>, std::weak_ptr<ChainSum>> sums;   // message thread only
    std::erase_if (sums, [] (auto& s) { return s.second.expired(); });
    auto& known = sums[{ &edit, track, rack }];
    auto found = known.lock();
    if (found == nullptr)
        known = found = std::make_shared<ChainSum>();
    return found;
}
} // namespace

//==============================================================================
RackPartPlugin::RackPartPlugin (te::PluginCreationInfo info) : StockPlugin (info)
{
    for (int i = 0; i < 3; ++i)
        if (state[partID] == juce::var (partNames[i]))
            part = (Part) i;
    if (part != Part::strip)
        return;
    on = addFloat ("on", "On", toggle, 1.0f, onOff, "Lets this chain be heard.");
    solo = addFloat ("solo", "Solo", toggle, 0.0f, onOff, "Of the rack's chains, only the soloed ones are heard.");
    level = addFloat ("level", "Level", { -60.0f, 12.0f }, 0.0f, db, "How loud this chain is in the rack.");
    pan = addFloat ("pan", "Pan", { -100.0f, 100.0f }, 0.0f, [] (float v)
    {
        const auto n = juce::roundToInt (v);
        return n == 0 ? juce::String ("C") : juce::String (std::abs (n)) + (n < 0 ? " L" : " R");
    }, "Where this chain sits, left to right.");
}

RackPartPlugin::~RackPartPlugin() { notifyListenersOfDeletion(); }

te::Plugin::Ptr RackPartPlugin::create (te::Edit& edit, Part part, const juce::String& rack)
{
    juce::ValueTree state (te::IDs::PLUGIN);
    state.setProperty (te::IDs::type, xmlTypeName, nullptr);
    state.setProperty (partID, partNames[(int) part], nullptr);
    auto made = edit.getPluginCache().createNewPlugin (state);
    if (made != nullptr)
    {
        setRole (*made, PluginRole::rack);
        putInRack (*made, rack);
    }
    return made;
}

void RackPartPlugin::setTargets()
{
    const auto gain = stock::on (on) ? juce::Decibels::decibelsToGain (level->getCurrentValue(), -60.0f) : 0.0f;
    const auto side = pan->getCurrentValue() / 100.0f;   // straight in the middle; to one side, the other is turned down
    left.setTargetValue (gain * std::min (1.0f, 1.0f - side));
    right.setTargetValue (gain * std::min (1.0f, 1.0f + side));
    soloGain.setTargetValue (stock::on (solo) ? 1.0f : 0.0f);
}

void RackPartPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    rate = info.sampleRate;
    auto* track = getOwnerTrack();
    const auto rack = rackOf (*this);
    sum = track == nullptr ? nullptr : sumFor (edit, track->itemID.toString(), part == Part::strip ? rack.parent() : rack.id());
    if (part == Part::split && sum != nullptr)
        for (auto* buffer : { &sum->dry, &sum->all, &sum->soloed })
            buffer->setSize (2, info.blockSizeSamples);
    if (part == Part::strip)
        held.setSize (6, juce::roundToInt (maxDelay * rate) + 1);
    for (auto* smoothed : { &left, &right, &soloGain })
        smoothed->reset (rate, smoothingSeconds);
    reset();
}

void RackPartPlugin::reset()
{
    heldAt = filled = 0;
    if (part == Part::strip)
        setTargets();
    for (auto* smoothed : { &left, &right, &soloGain })
        smoothed->setCurrentAndTargetValue (smoothed->getTargetValue());
}

void RackPartPlugin::applyToBuffer (const te::PluginRenderContext& rc)
{
    if (rc.destBuffer == nullptr || rc.destBuffer->getNumChannels() < 2 || sum == nullptr)
        return;
    SCOPED_REALTIME_CHECK
    begin();
    if (part == Part::split)
        return split (rc);
    if (sum->samples != rc.bufferNumSamples)   // the split didn't run
        return;
    if (part == Part::strip)
        strip (rc);
    else
        join (rc);
}

void RackPartPlugin::split (const te::PluginRenderContext& rc)
{
    sum->samples = 0;
    if (rc.bufferNumSamples > sum->dry.getNumSamples())
        return;
    sum->samples = rc.bufferNumSamples;
    sum->at = rc.editTime.getStart().inSeconds();
    sum->anySolo = false;
    for (int ch = 0; ch < 2; ++ch)
        sum->dry.copyFrom (ch, 0, *rc.destBuffer, ch, rc.bufferStartSample, rc.bufferNumSamples);
    sum->all.clear();
    sum->soloed.clear();
}

/** Holds the incoming sound and the sums back by as much as this strip's chain did, in place. */
void RackPartPlugin::holdBack (int samples)
{
    const auto size = held.getNumSamples();
    float* const now[] { sum->dry.getWritePointer (0), sum->dry.getWritePointer (1), sum->all.getWritePointer (0),
                         sum->all.getWritePointer (1), sum->soloed.getWritePointer (0), sum->soloed.getWritePointer (1) };
    for (int ch = 0; ch < 6; ++ch)
    {
        auto* ring = held.getWritePointer (ch);
        for (int i = 0, w = heldAt; i < samples; ++i, w = w + 1 == size ? 0 : w + 1)
        {
            ring[w] = now[ch][i];
            const auto r = w - delay;
            now[ch][i] = filled + i >= delay ? ring[r < 0 ? r + size : r] : 0.0f;
        }
    }
    heldAt = (heldAt + samples) % size;
    filled = std::min (size, filled + samples);
}

void RackPartPlugin::strip (const te::PluginRenderContext& rc)
{
    // Tracktion hands each plugin the song's time less the delay of all before it, so its chain's delay is the difference.
    const auto start = rc.editTime.getStart().inSeconds();
    const auto now = juce::jlimit (0, held.getNumSamples() - 1, juce::roundToInt ((sum->at - start) * rate));
    sum->at = start;
    if (std::exchange (delay, now) != now)
        heldAt = filled = 0;
    if (delay > 0)
        holdBack (rc.bufferNumSamples);

    setTargets();
    sum->anySolo = sum->anySolo || stock::on (solo);
    float* const out[] { rc.destBuffer->getWritePointer (0, rc.bufferStartSample), rc.destBuffer->getWritePointer (1, rc.bufferStartSample) };
    float* const all[] { sum->all.getWritePointer (0), sum->all.getWritePointer (1) };
    float* const soloed[] { sum->soloed.getWritePointer (0), sum->soloed.getWritePointer (1) };
    const float* const dry[] { sum->dry.getReadPointer (0), sum->dry.getReadPointer (1) };
    for (int i = 0; i < rc.bufferNumSamples; ++i)
    {
        const float gains[] { left.getNextValue(), right.getNextValue() };
        const auto s = soloGain.getNextValue();
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto x = out[ch][i] * gains[ch];
            all[ch][i] += x;
            soloed[ch][i] += x * s;
            out[ch][i] = dry[ch][i];   // for the next chain
        }
    }
}

void RackPartPlugin::join (const te::PluginRenderContext& rc)
{
    soloGain.setTargetValue (sum->anySolo ? 1.0f : 0.0f);
    float* const out[] { rc.destBuffer->getWritePointer (0, rc.bufferStartSample), rc.destBuffer->getWritePointer (1, rc.bufferStartSample) };
    for (int i = 0; i < rc.bufferNumSamples; ++i)
    {
        const auto s = soloGain.getNextValue();
        for (int ch = 0; ch < 2; ++ch)
            out[ch][i] = sum->all.getReadPointer (ch)[i] * (1.0f - s) + sum->soloed.getReadPointer (ch)[i] * s;
    }
    sum->samples = 0;
}

//==============================================================================
namespace
{
RackPartPlugin* partOf (te::Plugin* plugin) { return dynamic_cast<RackPartPlugin*> (plugin); }
bool isEffect (te::Plugin& plugin) { return ! isMidiEffect (plugin) && ! isInstrument (plugin); }

bool isIn (te::Plugin& plugin, const Rack& rack)
{
    const auto around = racksAround (plugin);
    return std::find (around.begin(), around.end(), rack) != around.end();
}

/** The track's row, worked out from which rack each part is in: a rack's things together, a split one's chains in order
    with their strips behind them, between its split and its join. */
struct Order
{
    te::Track& track;
    const juce::Array<te::Plugin*> parts = chainParts (track);
    /** One rack's chains in an order they don't stand in yet. */
    juce::String rack;
    std::vector<Rack> chains;
    juce::Array<te::Plugin*> wanted {};

    void add (te::Plugin* plugin) { if (plugin != nullptr) wanted.addIfNotAlreadyThere (plugin); }

    void addRack (const Rack& r)
    {
        const auto side = r.id() == rack ? chains : chainsOf (track, r);
        const auto own = [&] (RackPartPlugin::Part which) -> te::Plugin*
        {
            for (auto* p : parts)
                if (auto* part = partOf (p); part != nullptr && part->getPart() == which && rackOf (*p) == r)
                    return p;
            return nullptr;
        };
        if (side.empty())
            return addLevel (r.id());
        add (own (RackPartPlugin::Part::split));
        for (const auto& chain : side)
        {
            addLevel (chain.id());
            add (stripOf (track, chain));
        }
        add (own (RackPartPlugin::Part::join));
    }

    /** What stands straight in a rack ("": on the track), by where its first device is; an empty rack's by its parts. */
    void addLevel (const juce::String& id)
    {
        struct Item { te::Plugin* plugin; Rack rack; int at; bool hasDevice; };
        std::vector<Item> items;
        for (int i = 0; i < parts.size(); ++i)
        {
            const auto around = racksAround (*parts[i]);
            auto inner = around.begin();
            if (id.isNotEmpty())
            {
                inner = std::find_if (around.begin(), around.end(), [&] (auto& r) { return r.id() == id; });
                if (inner == around.end())
                    continue;
                ++inner;
            }
            const auto isDevice = partOf (parts[i]) == nullptr;
            if (inner == around.end())
            {
                if (isDevice)
                    items.push_back ({ parts[i], {}, i, true });
                continue;
            }
            const auto known = std::find_if (items.begin(), items.end(), [&] (auto& item) { return item.rack && item.rack == *inner; });
            if (known == items.end())
                items.push_back ({ nullptr, *inner, i, isDevice });
            else if (isDevice && ! std::exchange (known->hasDevice, true))
                known->at = i;
        }
        std::stable_sort (items.begin(), items.end(), [] (auto& a, auto& b) { return a.at < b.at; });
        for (const auto& item : items)
            if (item.plugin != nullptr)
                add (item.plugin);
            else
                addRack (item.rack);
    }
};

void place (te::Track& track, const juce::String& rack = {}, const std::vector<Rack>& chains = {})
{
    Order order { track };
    order.rack = rack;
    order.chains = chains;
    order.addLevel ({});
    if (order.wanted == order.parts || order.wanted.size() != order.parts.size())
        return;
    const KeepRowChannels rowChannels (track);
    orderPlugins (track, order.wanted);
}
} // namespace

juce::Array<te::Plugin*> chainParts (te::Track& track)
{
    juce::Array<te::Plugin*> found;
    for (auto* plugin : track.pluginList)
        if (roleOf (*plugin) != PluginRole::mixer)
            found.add (plugin);
    return found;
}

juce::Array<te::Plugin*> partsIn (te::Track& track, const Rack& rack)
{
    auto found = chainParts (track);
    found.removeIf ([&] (auto* plugin) { return ! isIn (*plugin, rack); });
    return found;
}

RackPartPlugin* stripOf (te::Track& track, const Rack& chain)
{
    for (auto* plugin : track.pluginList)
        if (auto* part = partOf (plugin); part != nullptr && part->getPart() == RackPartPlugin::Part::strip && rackOf (*part) == chain)
            return part;
    return nullptr;
}

std::vector<Rack> chainsOf (te::Track& track, const Rack& rack)
{
    struct Standing { Rack chain; int strip; int device; };
    std::vector<Standing> found;
    if (rack)
        for (const auto& other : allRacks (track))
            if (isChain (other) && other.parent() == rack.id())
            {
                auto* strip = stripOf (track, other);
                auto* first = devicesIn (track, other).getFirst();
                found.push_back ({ other, strip != nullptr ? track.pluginList.indexOf (strip) : std::numeric_limits<int>::max(),
                                   first != nullptr ? track.pluginList.indexOf (first) : -1 });
            }
    std::stable_sort (found.begin(), found.end(), [] (auto& a, auto& b) { return a.strip < b.strip; });
    // Those with devices go by where these stand now; an empty one keeps its place among them.
    std::vector<Standing> filled;
    for (const auto& s : found)
        if (s.device >= 0)
            filled.push_back (s);
    std::stable_sort (filled.begin(), filled.end(), [] (auto& a, auto& b) { return a.device < b.device; });
    std::vector<Rack> chains;
    for (size_t i = 0, next = 0; i < found.size(); ++i)
        chains.push_back (found[i].device >= 0 ? filled[next++].chain : found[i].chain);
    return chains;
}

bool canHold (te::Track& track, const juce::String& id, const juce::Array<te::Plugin*>& plugins)
{
    for (auto rack = findRack (track, id); rack; rack = findRack (track, rack.parent()))
        if (! chainsOf (track, rack).empty())
            return std::all_of (plugins.begin(), plugins.end(), [] (auto* p) { return isEffect (*p); });
    return true;
}

te::Plugin* deviceAfter (te::Track& track, const Rack& rack)
{
    const auto parts = chainParts (track), own = partsIn (track, rack);
    for (int i = own.isEmpty() ? parts.size() : parts.indexOf (own.getLast()) + 1; i < parts.size(); ++i)
        if (partOf (parts[i]) == nullptr)
            return parts[i];
    return nullptr;
}

bool canAddChain (te::Track& track, const Rack& rack)
{
    const auto held = rack ? devicesIn (track, rack) : juce::Array<te::Plugin*>();
    return rack && ! isFrozen (track) && std::all_of (held.begin(), held.end(), [] (auto* p) { return isEffect (*p); });
}

Rack addChain (te::Track& track, const Rack& picked)
{
    const auto rack = isChain (picked) ? findRack (track, picked.parent()) : picked;
    if (! canAddChain (track, rack))
        return {};
    if (! isRackOn (track, rack))
        setRackOn (track, rack, true);
    const auto chains = chainsOf (track, rack);
    juce::StringArray names;
    for (const auto& chain : chains)
        names.add (chain.name());
    const auto add = [&]
    {
        int n = 1;
        while (names.contains ("Chain " + juce::String (n)))
            ++n;
        names.add ("Chain " + juce::String (n));
        return newRack (track, names[names.size() - 1], rack.id(), true);
    };
    if (chains.empty())
    {
        const auto first = add();
        for (auto* plugin : devicesIn (track, rack))
        {
            const auto around = racksAround (*plugin);
            if (around.back() == rack)
                putInRack (*plugin, first.id());
            else if (const auto inner = std::find (around.begin(), around.end(), rack) + 1; ! (*inner == first))
                setParent (track, *inner, first.id());
        }
    }
    const auto made = add();
    settleChains (track);
    return made;
}

void moveChain (te::Track& track, const Rack& chain, int to)
{
    const auto rack = findRack (track, chain.parent());
    auto chains = chainsOf (track, rack);
    const auto from = std::find (chains.begin(), chains.end(), chain);
    if (! isChain (chain) || from == chains.end() || ! juce::isPositiveAndBelow (to, (int) chains.size()))
        return;
    chains.erase (from);
    chains.insert (chains.begin() + to, chain);
    place (track, rack.id(), chains);
}

void settleChains (te::Track& track)
{
    using Part = RackPartPlugin::Part;
    const auto racks = allRacks (track);
    const auto isPart = [] (te::Plugin* p) { return partOf (p) != nullptr; };
    if (const auto parts = chainParts (track); std::none_of (racks.begin(), racks.end(), [] (auto& r) { return isChain (r); })
                                               && std::none_of (parts.begin(), parts.end(), isPart))
        return;

    // Whatever isn't in a chain joins the one before it, or the first.
    for (const auto& rack : racks)
        if (const auto chains = chainsOf (track, rack); ! chains.empty())
        {
            auto beside = chains.front();
            for (auto* plugin : devicesIn (track, rack))
            {
                const auto around = racksAround (*plugin);
                const auto inner = std::find (around.begin(), around.end(), rack) + 1;
                if (inner == around.end())
                    putInRack (*plugin, beside.id());
                else if (isChain (*inner))
                    beside = *inner;
                else
                    setParent (track, *inner, beside.id());
            }
        }

    // A part whose rack has gone, or has no chains left.
    for (auto* plugin : chainParts (track))
        if (auto* part = partOf (plugin))
        {
            const auto rack = rackOf (*part);
            const auto wanted = part->getPart() == Part::strip ? isChain (rack) && findRack (track, rack.parent()) : ! chainsOf (track, rack).empty();
            if (! wanted)
                part->deleteFromParent();
        }

    const auto need = [&] (Part which, const Rack& rack)
    {
        const auto parts = chainParts (track);
        for (auto* plugin : parts)
            if (auto* part = partOf (plugin); part != nullptr && part->getPart() == which && rackOf (*part) == rack)
                return;
        track.pluginList.insertPlugin (RackPartPlugin::create (track.edit, which, rack.id()), parts.isEmpty() ? 0 : track.pluginList.indexOf (parts.getLast()) + 1, nullptr);
    };
    for (const auto& rack : racks)
        if (const auto chains = chainsOf (track, rack); ! chains.empty())
        {
            need (Part::split, rack);
            for (const auto& chain : chains)
                need (Part::strip, chain);
            need (Part::join, rack);
        }
    place (track);
    wakeChains (track);
}

void wakeChains (te::Track& track)
{
    for (auto* plugin : chainParts (track))
        if (auto* part = partOf (plugin); part != nullptr && ! part->isEnabled())
        {
            auto rack = rackOf (*part);
            if (part->getPart() == RackPartPlugin::Part::strip)
                rack = findRack (track, rack.parent());
            const auto held = devicesIn (track, rack);
            if (std::any_of (held.begin(), held.end(), [] (auto* p) { return p->isEnabled(); }))
                part->setEnabled (true);
        }
}

void orderPlugins (te::Track& track, const juce::Array<te::Plugin*>& wanted)
{
    for (int i = wanted.size() - 1; --i >= 0;)   // each before the one after it, from the end
    {
        auto list = wanted[i]->state.getParent();
        const auto from = list.indexOf (wanted[i]->state);
        const auto next = list.indexOf (wanted[i + 1]->state);
        if (from > next)
            list.moveChild (from, next, &track.edit.getUndoManager());
        else
        {
            bool beside = true;
            for (int j = from + 1; j < next; ++j)
                beside = beside && ! list.getChild (j).hasType (te::IDs::PLUGIN);
            if (! beside)
                list.moveChild (from, next - 1, &track.edit.getUndoManager());
        }
    }
}
} // namespace wwd
