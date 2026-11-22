#include <juce_core/juce_core.h>

namespace
{
// Proves the runner finds and runs tests. Real tests (DSP, save/load, routing) go in their own files.
class SanityTest final : public juce::UnitTest
{
public:
    SanityTest() : UnitTest ("Sanity", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("The test runner runs");
        expectEquals (1 + 1, 2);
    }
};

const SanityTest sanityTest;
} // namespace
