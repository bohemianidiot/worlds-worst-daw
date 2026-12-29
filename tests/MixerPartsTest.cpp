#include "ui/MixerParts.h"

namespace
{
using wwd::MixerParts;

/** What of the mixer's parts shows in the room there is (docs/systems/mixer.md "Inserts and parts"). */
class MixerPartsTest final : public juce::UnitTest
{
public:
    MixerPartsTest() : UnitTest ("Mixer: the strips' parts", "WorldsWorstDAW") {}

    void runTest() override
    {
        const auto in = [] (const MixerParts& parts, int spare) { return parts.shownIn ({ 5, 3, 18, 24, 50, spare, spare + 94 }); };
        const auto is = [this] (MixerParts::Shown s, int inserts, int sends, bool pan)
        {
            expect (s == MixerParts::Shown { inserts, sends, pan }, juce::String (s.inserts) + " inserts, " + juce::String (s.sends) + " sends, pan " + (s.pan ? "open" : "folded"));
        };

        beginTest ("Parts make way for the fader one after another, and inserts never fold by themselves");
        MixerParts usual;
        is (in (usual, 400), 5, 3, true);
        is (in (usual, 212), 5, 3, true);
        is (in (usual, 211), 5, 2, true);
        is (in (usual, 110), 2, 1, true);
        is (in (usual, 109), 2, 1, false);
        is (in (usual, 59), 2, -1, false);
        is (in (usual, 35), 1, -1, false);
        is (in (usual, -40), 1, -1, false);
        is (usual.shownIn ({ 0, 0, 18, 24, 50, 400, 400 }), 1, 0, true);   // room to add the first

        beginTest ("What's sized or opened by hand stays until the fader would lose its least");
        MixerParts mine;
        mine.inserts.size (4);
        mine.pan.fold (false);
        is (in (mine, 122), 4, -1, true);
        is (in (mine, 28), 4, -1, true);
        is (in (mine, 27), 3, -1, true);
        mine.inserts.size (0);
        expect (mine.inserts.folded && mine.inserts.rows == 4, "dragged to nothing it folds, and opens at its size");
        is (in (mine, 400), -1, 3, true);
        mine.inserts.fold (false);
        is (in (mine, 400), 4, 3, true);

        beginTest ("Saved and read back; nothing saved while nothing's set");
        expect (usual.toVar().isVoid() && MixerParts::fromVar ({}) == usual);
        mine.sends.fold (true);
        expect (MixerParts::fromVar (juce::JSON::parse (juce::JSON::toString (mine.toVar()))) == mine);
    }
};

MixerPartsTest mixerPartsTest;
} // namespace
