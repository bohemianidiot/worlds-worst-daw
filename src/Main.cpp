#include <tracktion_engine/tracktion_engine.h>

namespace
{
const juce::String appName { "The World's Worst DAW" };

// An empty native-title-bar window. It draws nothing of its own until theme tokens exist (1.3).
class MainWindow final : public juce::DocumentWindow
{
public:
    MainWindow()
        : DocumentWindow (appName,
                          juce::LookAndFeel::getDefaultLookAndFeel().findColour (backgroundColourId),
                          allButtons)
    {
        setUsingNativeTitleBar (true);
        setResizable (true, false);
        centreWithSize (1280, 800);
        setVisible (true);

        // Sizes mean the area inside the window. JUCE applies limits to the whole native window,
        // so add the title bar and borders, which are only known once the window exists.
        const auto frame = getPeer()->getFrameSize();
        setResizeLimits (800 + frame.getLeftAndRight(), 500 + frame.getTopAndBottom(),
                         std::numeric_limits<int>::max(), std::numeric_limits<int>::max());
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
};

class Application final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return appName; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }

    void initialise (const juce::String&) override { window = std::make_unique<MainWindow>(); }
    void shutdown() override { window.reset(); }

private:
    std::unique_ptr<MainWindow> window;
};
} // namespace

START_JUCE_APPLICATION (Application)
