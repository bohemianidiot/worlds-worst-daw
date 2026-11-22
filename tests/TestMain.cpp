#include <juce_core/juce_core.h>
#include <iostream>

namespace
{
// JUCE's default runner logs to the debugger only on Windows; print to the console instead.
class ConsoleRunner final : public juce::UnitTestRunner
{
    void logMessage (const juce::String& message) override { std::cout << message << std::endl; }
};
} // namespace

// Runs every registered juce::UnitTest. Exits non-zero if any check fails.
int main()
{
    ConsoleRunner runner;
    runner.setAssertOnFailure (false);
    runner.runAllTests();

    int passes = 0, failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        passes += runner.getResult (i)->passes;
        failures += runner.getResult (i)->failures;
    }

    std::cout << "\n" << (failures == 0 ? "PASS" : "FAIL") << ": " << runner.getNumResults() << " tests, "
              << passes << " checks passed, " << failures << " failed" << std::endl;
    return failures == 0 ? 0 : 1;
}
