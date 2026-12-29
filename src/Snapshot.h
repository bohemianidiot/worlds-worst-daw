#pragma once

#include "AppSession.h"
#include "ui/LookCode.h"
#include "ui/LookPage.h"

/** The app's screenshot mode (docs/systems/build.md), with the parts of the app it drives, under the app's own names. */
struct Snapshot
{
    juce::Component& app;
    std::unique_ptr<Session>& session;
    wwd::AudioEngine& audioEngine;
    wwd::Actions& actions;
    wwd::CommandPalette& palette;
    wwd::Workspaces& workspaces;
    wwd::DockHost& dockHost;
    wwd::BrowserPanel& browser;
    wwd::Places& places;
    wwd::SettingsPage& settings;
    wwd::GuideView& guide;
    wwd::LookPage& look;
    wwd::ThemeManager& themes;
    wwd::FrameTimeOverlay& frameTime;
    std::function<void()> openSettings, showWorkspace;
    juce::TimedCallback repaintEveryFrame { [this]   // for timing frames: everything drawn again, the panels' pictures too
    {
        const std::function<void (juce::Component&)> all = [&all] (juce::Component& c)
        {
            c.repaint();
            for (auto* child : c.getChildren())
                all (*child);
        };
        all (*getTopLevelComponent());
    } };

    juce::Component* getTopLevelComponent() const { return app.getTopLevelComponent(); }

    /** `--snapshot=<folder>` (with `--settings=<folder>`): on a new song in the folder, builds the demo song, writes
        every workspace, each view (Notes on the demo's chords; and its frame times, frames.txt), then Settings floating over Arrange (General,
        Appearance), the Look panel's Themes and Adjust, Routing, the Guide, the docking drags,
        a float over the arrangement while playing (frames.txt), a maximised panel and the command palette, as PNGs into
        the folder, then quits. The window fills
        a 1920x1080 screen at the display's scaling for all of these, then every workspace is shot again filling a
        2560x1440 one (`workspace-<name>-2560x1440`), so the shots show the layout people see full screen.
        tools/audit.ps1 runs it for every preset. */
    void run (const juce::File& folder, const juce::StringArray& screens);
};
