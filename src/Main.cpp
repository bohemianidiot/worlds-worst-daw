#include "engine/AudioEngine.h"
#include "ui/SettingsWindow.h"
#include "ui/StatusBar.h"
#include "ui/TransportBar.h"
#include "ui/theme/ThemeManager.h"

namespace
{
const juce::String appName { "The World's Worst DAW" };

enum CommandIDs
{
    showSettings = 1,
    togglePlay
};

// Menu bar and transport strip on top, status strip along the bottom. Shortcuts go through JUCE's command manager,
// so menus show them and a later shortcut editor can remap them.
class MainComponent final : public juce::Component,
                            public juce::MenuBarModel,
                            public juce::ApplicationCommandTarget
{
public:
    MainComponent (wwd::AudioEngine& e, wwd::ThemeManager& tm)
        : audioEngine (e),
          themeManager (tm),
          transport (e.getEdit(), e.getStorage()),
          transportBar (e.getEdit(), transport),
          statusBar (e.getDeviceManager())
    {
        commandManager.registerAllCommandsForTarget (this);
        commandManager.setFirstCommandTarget (this);
        setApplicationCommandManagerToWatch (&commandManager);

        addAndMakeVisible (menuBar);
        addAndMakeVisible (transportBar);
        addAndMakeVisible (statusBar);
        statusBar.onClick = [this] { openSettings(); };
        audioEngine.onNotice = themeManager.onNotice = [this] (const juce::String& message) { statusBar.showNotice (message); };

        if (const auto notice = themeManager.takeNotice(); notice.isNotEmpty())   // a theme problem at startup
            statusBar.showNotice (notice);
    }

    ~MainComponent() override
    {
        audioEngine.onNotice = nullptr;
        themeManager.onNotice = nullptr;
    }

    juce::KeyListener* getKeyMappings() { return commandManager.getKeyMappings(); }

    void resized() override
    {
        const auto& t = wwd::ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds();
        menuBar.setBounds (area.removeFromTop (getLookAndFeel().getDefaultMenuBarHeight()));
        transportBar.setBounds (area.removeFromTop (t.size.strip));
        statusBar.setBounds (area.removeFromBottom (t.size.strip));
    }

    void lookAndFeelChanged() override { resized(); }

    // MenuBarModel
    juce::StringArray getMenuBarNames() override { return { "Options" }; }

    juce::PopupMenu getMenuForIndex (int, const juce::String&) override
    {
        juce::PopupMenu menu;
        menu.addCommandItem (&commandManager, showSettings, "Settings...");
        return menu;
    }

    void menuItemSelected (int, int) override {}

    // ApplicationCommandTarget
    juce::ApplicationCommandTarget* getNextCommandTarget() override { return nullptr; }

    void getAllCommands (juce::Array<juce::CommandID>& commands) override { commands.addArray ({ showSettings, togglePlay }); }

    void getCommandInfo (juce::CommandID id, juce::ApplicationCommandInfo& info) override
    {
        if (id == showSettings)
        {
            info.setInfo ("Settings...", "Opens the Settings window", "Options", 0);
            info.addDefaultKeypress (',', juce::ModifierKeys::ctrlModifier);   // DRAFT shortcut
        }
        else if (id == togglePlay)
        {
            info.setInfo ("Play / Stop", "Starts or stops the transport", "Transport", 0);
            info.addDefaultKeypress (juce::KeyPress::spaceKey, 0);   // DRAFT shortcut
        }
    }

    bool perform (const InvocationInfo& info) override
    {
        switch (info.commandID)
        {
            case showSettings:      openSettings(); return true;
            case togglePlay:        transport.togglePlay(); return true;
            default:                return false;
        }
    }

private:
    wwd::AudioEngine& audioEngine;
    wwd::ThemeManager& themeManager;
    juce::ApplicationCommandManager commandManager;
    juce::MenuBarComponent menuBar { this };
    wwd::Transport transport;
    wwd::TransportBar transportBar;
    wwd::StatusBar statusBar;
    std::unique_ptr<wwd::SettingsWindow> settingsWindow;

    void openSettings()
    {
        if (settingsWindow == nullptr)
            settingsWindow = std::make_unique<wwd::SettingsWindow> (audioEngine.getDeviceManager(), audioEngine.getStorage(),
                                                                    themeManager);

        settingsWindow->setVisible (true);
        settingsWindow->toFront (true);
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

class MainWindow final : public wwd::ThemedWindow
{
public:
    MainWindow (wwd::AudioEngine& audioEngine, wwd::ThemeManager& themeManager) : ThemedWindow (appName, allButtons)
    {
        auto* content = new MainComponent (audioEngine, themeManager);
        setContentOwned (content, false);

        // On the window, not the content: keys travel up from whatever has focus, and land on the
        // window itself when nothing does, so shortcuts work either way.
        addKeyListener (content->getKeyMappings());
        setResizable (true, false);
        const auto& t = wwd::ThemeLookAndFeel::theme (*this);
        centreWithSize (t.size.windowWidth, t.size.windowHeight);
        setVisible (true);
        fitToScreen();
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    juce::Point<int> minimumContentSize() const override
    {
        const auto& t = wwd::ThemeLookAndFeel::theme (*this);
        return { t.size.windowMinWidth, t.size.windowMinHeight };
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
};

class Application final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return appName; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }

    // The engine (which owns the settings) and the theme are created before the window and destroyed after it.
    void initialise (const juce::String&) override
    {
        audioEngine = std::make_unique<wwd::AudioEngine> (std::make_unique<wwd::AppPropertyStorage>());
        themeManager = std::make_unique<wwd::ThemeManager> (audioEngine->getStorage());
        window = std::make_unique<MainWindow> (*audioEngine, *themeManager);
    }

    void shutdown() override
    {
        window.reset();
        themeManager.reset();
        audioEngine.reset();
    }

private:
    std::unique_ptr<wwd::AudioEngine> audioEngine;
    std::unique_ptr<wwd::ThemeManager> themeManager;
    std::unique_ptr<MainWindow> window;
};
} // namespace

START_JUCE_APPLICATION (Application)
