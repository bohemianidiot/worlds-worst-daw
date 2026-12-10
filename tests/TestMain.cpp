#include <juce_gui_basics/juce_gui_basics.h>
#include <iostream>
#include "ui/theme/Fonts.h"
#include "ui/theme/RenderCaches.h"

namespace
{
// JUCE's default runner logs to the debugger only on Windows; print to the console instead.
class ConsoleRunner final : public juce::UnitTestRunner
{
    void logMessage (const juce::String& message) override { std::cout << message << std::endl; }
};
} // namespace

// Runs our juce::UnitTests (category "WorldsWorstDAW"). Exits non-zero if any check fails.
int main()
{
    const juce::ScopedJuceInitialiser_GUI juceInit;  // message thread for timers and the Tracktion Engine
    ConsoleRunner runner;
    runner.setAssertOnFailure (false);
    runner.runTestsInCategory ("WorldsWorstDAW");   // linking Tracktion also registers its own tests; skip those

    wwd::RenderCaches::clear();   // cached images and fonts are statics, which JUCE's leak check sees first
    wwd::fonts::clear();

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
