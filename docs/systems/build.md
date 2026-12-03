# Build system (roadmap 0.1–0.3)

Status: **Approved** by Stephen, 2026-11-21.

How the code gets turned into a running app and a test run. It has no audio and no UI design. It's the base that every later step builds on.

## What Stephen will notice

- **Opening the app:** double-click `Launch.cmd` in the repo folder, or the desktop shortcut made from it, which can be pinned to the taskbar. It builds whatever changed in the Release build, opens the app, and closes its own window; if the build fails, the window stays open with the error. The first Release build after many changes is slow (link-time optimisation); after that it takes seconds. Release is separate from Visual Studio's Debug build, so the two never lock each other.
- **One command builds everything:** `.\build.ps1` from the repo folder. `.\build.ps1 -Run` builds and opens the app. `.\build.ps1 -Test` runs the automated tests and ends with a clear pass/fail line.
- **The first build is slow** (several minutes) because JUCE and Tracktion Engine compile from source. Later builds only recompile what changed, so they take seconds to a minute.
- **Debugging:** in Visual Studio Community, *File → Open → Folder…* on the repo opens the project. Choose the `WorldsWorstDAW` target and press F5 to run it with the debugger attached.
- **The app at the end of 0.2:** an empty window titled "The World's Worst DAW". It can be resized, maximized and closed, and closing it quits cleanly with no error popups.

## Layout

```
CMakeLists.txt        top-level project
CMakePresets.json     debug + release configurations
build.ps1             the one command
Launch.cmd            double-click: build Release, then open the app
external/JUCE         git submodule
external/tracktion_engine  git submodule
src/                  the app
resources/icon/       the app icon (Stephen's SVG; the build draws every size of the exe's icon from it)
tests/                the test runner
```

Build output goes to `build/<preset>/`, which is git-ignored.

## 0.1 Toolchain and dependencies

**Machine requirements:** Visual Studio 2022 with the *Desktop development with C++* workload. Build Tools is enough for the command line, and Community adds the debugger. Also Windows SDK 10.0.26100 or newer, the workload's *C++ CMake tools for Windows* component (it supplies CMake and Ninja; `build.ps1` uses these, not standalone copies), and git. PowerShell must be allowed to run local scripts: once per Windows user, `Set-ExecutionPolicy -Scope CurrentUser RemoteSigned` (downloaded scripts still need a signature).

**Submodules:**
- `external/tracktion_engine`: pinned to its latest release tag.
- `external/JUCE`: pinned to **exactly** the JUCE commit that this Tracktion release references in its own `modules/juce` submodule. Tracktion's nested JUCE copy is never initialized (clone with `git submodule update --init`, *not* `--recursive`), so the repo holds one copy of JUCE.
- Both commits are recorded in `decisions.md`. To upgrade, bump Tracktion first, then move JUCE to Tracktion's new reference. Both go in one commit.

Signalsmith Stretch and the CLAP SDK aren't added yet. Each one arrives with the first step that uses it.

**Done when:** a fresh clone plus `git submodule update --init` plus `.\build.ps1` gets CMake to configure successfully, with JUCE and Tracktion Engine both found.

## 0.2 Empty window and the build script

**App target `WorldsWorstDAW`:** a JUCE GUI application in C++20. It links the Tracktion Engine modules so we know they compile in our setup, but doesn't create an `Engine` yet (that's 1.1).

**Window:**
- Title "The World's Worst DAW" (the project name from the pitch).
- Opens at 1280×800, centred. Resizable, with a minimum of 800×500. Both sizes are the area inside the window, not counting the title bar and borders. Native Windows title bar.
- Draws nothing of its own. It uses JUCE's default window background, so no colours are chosen before theme tokens (1.3).
- Per-monitor DPI aware: text and the title bar stay crisp at 100%, 150% and 200% scaling.
- Closing it shuts down cleanly. In Debug there are no JUCE leak-detector assertions, and the process exits.

**`CMakePresets.json`:** presets `debug` and `release`, both using Ninja with MSVC (`cl`).

**`build.ps1`:**
- Finds Visual Studio with `vswhere` and loads its C++ environment, so it works from a plain PowerShell window.
- Parameters: `-Config Debug|Release` (default Debug), `-Run`, `-Test`, `-Clean`.
- Configures on the first run, then builds. Stops with a readable message if a tool or submodule is missing, and says how to fix it.
- Exits non-zero on any failure.

**Done when:** `.\build.ps1 -Run` opens the window from a fresh clone, and the playtest checks pass (resize, maximize, close, crisp at 150%).

## 0.3 Test target

- Console target `WorldsWorstDAWTests` using **JUCE's built-in `UnitTest` framework**, so there's no new dependency. It's registered with CTest.
- `.\build.ps1 -Test` builds it, runs it, and prints each test's result plus a summary. The exit code is non-zero if any test fails.
- It ships with one sanity test. Before the step is accepted, a deliberately failing test is added locally once to confirm that a failure reports and exits non-zero, then that test is removed.
- Later steps put their tests here (DSP, save/load round-trip, routing).

**Done when:** `.\build.ps1 -Test` passes, and the deliberate failure check behaved as described.

## Also in this work

- Fill in the `Build and run` section of `CLAUDE.md` with the real commands.

## Out of scope

Audio device and sound (1.1), theme tokens (1.3), Signalsmith and CLAP, installer and packaging, CI on GitHub.
