#include "engine/AudioEngine.h"
#include "ui/AudioSettingsWindow.h"
#include "ui/Layout.h"
#include "ui/StatusBar.h"

namespace
{
const juce::String appName { "The World's Worst DAW" };

enum CommandIDs
{
    showAudioSettings = 1
};

// Menu bar on top, status strip along the bottom. Shortcuts go through JUCE's command manager,
// so menus show them and a later shortcut editor can remap them.
class MainComponent final : public juce::Component,
                            public juce::MenuBarModel,
                            public juce::ApplicationCommandTarget
{
public:
    explicit MainComponent (wwd::AudioEngine& e)
        : audioEngine (e), statusBar (e.getDeviceManager())
    {
        commandManager.registerAllCommandsForTarget (this);
        commandManager.setFirstCommandTarget (this);
        addKeyListener (commandManager.getKeyMappings());
        setWantsKeyboardFocus (true);
        setApplicationCommandManagerToWatch (&commandManager);

        addAndMakeVisible (menuBar);
        addAndMakeVisible (statusBar);
        statusBar.onClick = [this] { showSettings(); };
        audioEngine.onNotice = [this] (const juce::String& message) { statusBar.showNotice (message); };
    }

    ~MainComponent() override { audioEngine.onNotice = nullptr; }

    void resized() override
    {
        auto area = getLocalBounds();
        menuBar.setBounds (area.removeFromTop (juce::LookAndFeel::getDefaultLookAndFeel().getDefaultMenuBarHeight()));
        statusBar.setBounds (area.removeFromBottom (wwd::layout::stripHeight));
    }

    // MenuBarModel
    juce::StringArray getMenuBarNames() override { return { "Options" }; }

    juce::PopupMenu getMenuForIndex (int, const juce::String&) override
    {
        juce::PopupMenu menu;
        menu.addCommandItem (&commandManager, showAudioSettings, "Audio Settings...");
        return menu;
    }

    void menuItemSelected (int, int) override {}

    // ApplicationCommandTarget
    juce::ApplicationCommandTarget* getNextCommandTarget() override { return nullptr; }

    void getAllCommands (juce::Array<juce::CommandID>& commands) override { commands.add (showAudioSettings); }

    void getCommandInfo (juce::CommandID id, juce::ApplicationCommandInfo& info) override
    {
        if (id == showAudioSettings)
        {
            info.setInfo ("Audio Settings...", "Opens the Audio Settings window", "Options", 0);
            info.addDefaultKeypress (',', juce::ModifierKeys::ctrlModifier);   // DRAFT shortcut
        }
    }

    bool perform (const InvocationInfo& info) override
    {
        if (info.commandID == showAudioSettings)
        {
            showSettings();
            return true;
        }

        return false;
    }

private:
    wwd::AudioEngine& audioEngine;
    juce::ApplicationCommandManager commandManager;
    juce::MenuBarComponent menuBar { this };
    wwd::StatusBar statusBar;
    std::unique_ptr<wwd::AudioSettingsWindow> settingsWindow;

    void showSettings()
    {
        if (settingsWindow == nullptr)
            settingsWindow = std::make_unique<wwd::AudioSettingsWindow> (audioEngine.getDeviceManager());

        settingsWindow->setVisible (true);
        settingsWindow->toFront (true);
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

class MainWindow final : public juce::DocumentWindow
{
public:
    explicit MainWindow (wwd::AudioEngine& audioEngine)
        : DocumentWindow (appName,
                          juce::LookAndFeel::getDefaultLookAndFeel().findColour (backgroundColourId),
                          allButtons)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new MainComponent (audioEngine), false);
        setResizable (true, false);
        centreWithSize (1280, 800);
        setVisible (true);
        getContentComponent()->grabKeyboardFocus();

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

    // The engine is created before the window and destroyed after it.
    void initialise (const juce::String&) override
    {
        audioEngine = std::make_unique<wwd::AudioEngine> (std::make_unique<wwd::AppPropertyStorage>());
        window = std::make_unique<MainWindow> (*audioEngine);
    }

    void shutdown() override
    {
        window.reset();
        audioEngine.reset();
    }

private:
    std::unique_ptr<wwd::AudioEngine> audioEngine;
    std::unique_ptr<MainWindow> window;
};
} // namespace

START_JUCE_APPLICATION (Application)
