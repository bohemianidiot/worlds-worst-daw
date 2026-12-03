#pragma once

#include <juce_core/juce_core.h>
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

namespace wwd
{
/** Hands an object from other threads to the audio thread without locks or frees on the audio thread.
    Writers (message or loader thread) call set(). The audio thread calls acquire() at the start of a block, uses the
    pointer for that block only, and calls release() at its end. A replaced object is freed by a later writer (or the
    destructor) once the audio thread has finished two blocks since the swap, so it's never freed while in use.
    An audio thread that needs a replaced object for longer (to fade it out) names it with keep() before release(). */
template <class T>
class RealtimeSwap
{
public:
    RealtimeSwap() = default;
    ~RealtimeSwap() { delete live.load(); }

    /** Writer side: replaces the live object (nullptr for none). */
    void set (std::unique_ptr<T> next)
    {
        const std::scoped_lock lock (writer);
        std::unique_ptr<T> old (live.exchange (next.release()));   // swap first: any block that still has `old` began before this
        const auto blocks = blocksDone.load();
        const auto* kept = inUse.load();   // read after blocksDone: it was stored before that block's release
        std::erase_if (retired, [blocks, kept] (const auto& r) { return blocks >= r.blocksAtSwap + 2 && r.object.get() != kept; });
        retired.push_back ({ std::move (old), blocks });
    }

    /** Audio side: the object for this block (may be nullptr). */
    const T* acquire() const noexcept   { return live.load(); }
    void release() noexcept             { blocksDone.fetch_add (1); }

    /** Audio side, before release(): an object acquired in this or an earlier block that must outlive this block
        (nullptr for none). Only one object can be kept. */
    void keep (const T* object) noexcept { inUse.store (object); }

private:
    struct Retired
    {
        std::unique_ptr<T> object;
        juce::uint64 blocksAtSwap;
    };

    std::atomic<T*> live { nullptr };
    std::atomic<juce::uint64> blocksDone { 0 };
    std::atomic<const T*> inUse { nullptr };
    std::mutex writer;
    std::vector<Retired> retired;

    JUCE_DECLARE_NON_COPYABLE (RealtimeSwap)
};
} // namespace wwd
