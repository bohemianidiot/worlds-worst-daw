#include <juce_gui_basics/juce_gui_basics.h>
#include <csignal>
#include <iostream>
#include "KilledJam.h"
#include "PluginCheck.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/RenderCaches.h"

namespace
{
// JUCE's default runner logs to the debugger only on Windows; print to the console instead.
class ConsoleRunner final : public juce::UnitTestRunner
{
    void logMessage (const juce::String& message) override { std::cout << message << std::endl; }
};

/** The app reads some keys as they are now, held or not (Alt while something is dragged): in a test nobody holds any. */
struct NoKeysHeld final : juce::ComponentPeer
{
    static void apply() { getNativeRealtimeModifiers = [] { return juce::ModifierKeys(); }; }
};
} // namespace

// Runs our juce::UnitTests (category "WorldsWorstDAW"). Exits non-zero if any check fails.
// --only=words runs the tests with those words in their name.
// --part=2/4 runs the second of four parts, so the parts can run at once (give each its own TMP folder); together they are every test.
int main (int argc, char* argv[])
{
    const juce::ScopedJuceInitialiser_GUI juceInit;  // message thread for timers and the Tracktion Engine
    if (const auto plugin = juce::ArgumentList (argc, argv).getValueForOption ("--plugin"); plugin.isNotEmpty())
        return checkPluginFile (juce::File (plugin));
    if (const auto song = juce::ArgumentList (argc, argv).getValueForOption ("--jam"); song.isNotEmpty())
        return playJamUntilKilled (juce::File (song));
    NoKeysHeld::apply();
    ConsoleRunner runner;
    runner.setAssertOnFailure (false);
    juce::SystemStats::setApplicationCrashHandler ([] (void*)   // or a crash says nothing about where
    {
        std::cout << "CRASHED in:\n" << juce::SystemStats::getStackBacktrace() << std::endl;
        std::_Exit (3);
    });
    std::signal (SIGABRT, [] (int)   // a failed assert() in a library: or Windows waits on a dialog nobody sees
    {
        std::cout << "ABORTED in:\n" << juce::SystemStats::getStackBacktrace() << std::endl;
        std::_Exit (3);
    });
    const auto part = juce::ArgumentList (argc, argv).getValueForOption ("--part");
    const auto parts = std::max (1, part.fromFirstOccurrenceOf ("/", false, false).getIntValue());
    const auto first = part.isEmpty() ? 0 : part.getIntValue() - 1;
    const auto all = juce::UnitTest::getTestsInCategory ("WorldsWorstDAW");   // linking Tracktion also registers its own tests; skip those
    juce::Array<juce::UnitTest*> tests;
    const auto only = juce::ArgumentList (argc, argv).getValueForOption ("--only");   // the tests whose name holds this
    for (int i = first; juce::isPositiveAndBelow (i, all.size()); i += parts)
        if (all[i]->getName().containsIgnoreCase (only))
            tests.add (all[i]);
    if (tests.isEmpty() || (part.isNotEmpty() && (! part.containsChar ('/') || first >= parts)))   // a part that isn't one
    {
        std::cout << "FAIL: no tests in part \"" << part << "\"" << std::endl;
        return 1;
    }
    runner.runTests (tests);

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
