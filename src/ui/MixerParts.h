#pragma once

#include <juce_core/juce_core.h>

namespace wwd
{
/** The parts of the mixer's strips you can size and fold, one size for all strips (docs/systems/mixer.md "Inserts and
    parts"), and what of them shows in the room there is. Kept with the workspace. */
struct MixerParts
{
    struct Part
    {
        int rows = 0;                      // as sized by hand; 0: as many as the fullest strip has
        bool folded = false, kept = false; // kept: opened or sized by hand, so it doesn't fold by itself
        bool operator== (const Part&) const = default;

        void fold (bool shut) { folded = shut; kept = ! shut; }
        /** Its edge dragged to so many rows; none folds it. */
        void size (int to) { fold (to < 1); if (to > 0) rows = to; }
    };
    Part inserts, sends, pan, loudness;
    bool operator== (const MixerParts&) const = default;

    /** Heights in points. `spare` is what the parts may take under their headings with the fader at the length it wants,
        `most` with the fader at its least. */
    struct Room { int mostInserts = 0, mostSends = 0, insertRow = 0, sendRow = 0, pan = 0, spare = 0, most = 0; };
    struct Shown
    {
        int inserts = 0, sends = 0;   // rows; -1: folded
        bool pan = false;
        bool operator== (const Shown&) const = default;
    };

    /** While the fader is short of its length, the parts not set by hand make way one after another; those set by hand
        only when it would lose its least. */
    Shown shownIn (const Room& room) const
    {
        const auto rowsOf = [] (const Part& part, int needed) { return part.folded ? -1 : part.rows > 0 ? part.rows : needed; };
        Shown s { rowsOf (inserts, std::max (1, room.mostInserts)), rowsOf (sends, room.mostSends), ! pan.folded };
        const auto over = [&] (int height)
        {
            return std::max (0, s.inserts) * room.insertRow + std::max (0, s.sends) * room.sendRow + (s.pan ? room.pan : 0) > height;
        };
        const auto makeWay = [&] (int height, bool insertsToo, bool sendsToo, bool panToo, bool sendsFold)
        {
            while (over (height))
            {
                if (sendsToo && s.sends > 1)           --s.sends;
                else if (insertsToo && s.inserts > 2)  --s.inserts;
                else if (panToo && s.pan)              s.pan = false;
                else if (sendsFold && s.sends > 0)     s.sends = -1;
                else if (insertsToo && s.inserts > 1)  --s.inserts;
                else                                   break;
            }
        };
        makeWay (room.spare, inserts.rows == 0, sends.rows == 0, ! pan.kept, sends.rows == 0 && ! sends.kept);
        makeWay (room.most, true, true, true, true);
        return s;
    }

    /** What differs from the usual, as JSON; void when nothing does. */
    juce::var toVar() const
    {
        juce::DynamicObject::Ptr all = new juce::DynamicObject();
        for (const auto& [name, part] : named)
            if (const auto& p = this->*part; ! (p == Part()))
            {
                auto* o = new juce::DynamicObject();
                all->setProperty (name, juce::var (o));
                if (p.rows > 0)
                    o->setProperty ("rows", p.rows);
                if (p.folded)
                    o->setProperty ("folded", true);
                if (p.kept)
                    o->setProperty ("kept", true);
            }
        return all->getProperties().isEmpty() ? juce::var() : juce::var (all.get());
    }

    static MixerParts fromVar (const juce::var& v)
    {
        MixerParts parts;
        for (const auto& [name, part] : named)
            parts.*part = { juce::jlimit (0, mostRows, (int) v[name]["rows"]), v[name]["folded"], v[name]["kept"] };
        return parts;
    }

    static constexpr int mostRows = 32;

private:
    static const std::array<std::pair<const char*, Part MixerParts::*>, 4> named;
};
inline const std::array<std::pair<const char*, MixerParts::Part MixerParts::*>, 4> MixerParts::named {
    { { "inserts", &MixerParts::inserts }, { "sends", &MixerParts::sends }, { "pan", &MixerParts::pan }, { "loudness", &MixerParts::loudness } } };
} // namespace wwd
