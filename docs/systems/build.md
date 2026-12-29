# Build system (roadmap 0.1–0.3)

Status: **Approved** by Stephen, 2026-11-21.

How the code gets turned into a running app and a test run. It has no audio and no UI design. It's the base that every later step builds on.

## What Stephen will notice

- **Opening the app:** double-click `Launch.cmd` in the repo folder, or the desktop shortcut made from it, which can be pinned to the taskbar. It builds whatever changed in the Release build, opens the app, and closes its own window; if the build fails, the window stays open with the error. The first Release build after many changes is slow (link-time optimisation); after that it takes seconds. Release is separate from Visual Studio's Debug build, so the two never lock each other.
- **It updates itself first** (10.5; `tools/update.ps1`, `tools/update.sh` on a Mac): it fetches from GitHub and moves forward if it can, without touching anything you changed or committed, then gets the engine versions if they moved. Whatever stops it is one line in the window (*couldn't reach GitHub*, *it touches files you've changed here*, *this folder has changes of its own that aren't there*) and the app opens with what's here. It never asks for a password and gives up after a few seconds without a network. Tried by hand on throwaway repositories: behind, latest, a conflicting change, diverged, unreachable, no upstream.
- **Plugin check** (10.4): `tools/plugin-check.ps1` loads every installed VST3 as the app does, a process each, plays it, saves and reopens its settings and opens its editor unseen. Results: devices.md "Plugins checked".
- **One command builds everything:** `.\build.ps1` from the repo folder. `.\build.ps1 -Run` builds and opens the app. `.\build.ps1 -Test` runs the automated tests and ends with a clear pass/fail line.
- **The first build is slow** (several minutes) because JUCE and Tracktion Engine compile from source. Later builds only recompile what changed, so they take seconds to a minute.
- **Debugging:** in Visual Studio Community, *File → Open → Folder…* on the repo opens the project. Choose the `WorldsWorstDAW` target and press F5 to run it with the debugger attached.
- **The app at the end of 0.2:** an empty window titled "The World's Worst DAW". It can be resized, maximized and closed, and closing it quits cleanly with no error popups.

## Layout

```
CMakeLists.txt        top-level project
CMakePresets.json     debug + release configurations
build.ps1             the one command
Launch.cmd            double-click: get what's new, build Release, then open the app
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

- `external/signalsmith-stretch`: pinned to 1.1.0, the last version that needs no second library (time-and-pitch.md).

The CLAP SDK isn't added yet; it arrives with the first step that uses it.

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
- **In parts, at once** (2026-12-23): CTest runs the app as twelve parts, six side by side, `--part=1/12` to `12/12`, which take every twelfth test from a different start, so together they are the whole run, once each (checked: the same test names and number of checks). `build.ps1`, `build.sh` and CI all do this; CI runs as many at once as its runner has cores. The two scripts end by adding the parts into one PASS/FAIL line. Every test makes its own uniquely named temp folder (`scratchFolder` in `tests/TestEngine.h`), since the parts share the temp folder. A part not done in 15 minutes fails. A new test that touches anything else shared (a fixed file name, the user's folders, the system clipboard) would break this: give it its own.
- **The app itself** (2026-12-23): the tests don't build the main window, so for a day the app crashed at launch while every test passed. CTest therefore also runs the built app, beside the parts: `WorldsWorstDAW --check-start` opens it, shows every workspace, every panel, Settings and the command palette, asks whether every action can run and is ticked, builds every menu (without opening it), then closes it as the window's button does. It fails if the app crashes (it prints where), closes early, or isn't done in 3 minutes (a question such as *Save changes?* on a song nobody touched would hold it up). The run is all its own: settings and songs in a new temporary folder, no audio or MIDI device, no plugin scan. So it never touches yours, and doesn't check those either. Its window shows for a few seconds. The scripts' last line says whether the app opened and closed. Checked by putting that launch crash back, and one on closing: both failed the run.
- **Changing themes** (2026-12-26, after Lava crashed the app): `WorldsWorstDAW --check-themes` is a run of the same kind, in CTest as `AppSwitchesThemes`. With the demo song playing (blocks are asked for in real time, as a device would), Settings and Routing floating and the Mixer popped out, it goes round every theme in both modes twice, each round in another order (`--check-themes=20` for twenty rounds), half of them at full size and half as small as the window goes, painting every window after each change; then each theme is left on screen for a second. It fails on a crash or on 15 minutes.
- **`--settings=<folder>`** (looking at the app without touching your own) keeps its songs in that folder too, in `Songs`, so it can't find or recover one of yours.
- It ships with one sanity test. Before the step is accepted, a deliberately failing test is added locally once to confirm that a failure reports and exits non-zero, then that test is removed.
- Later steps put their tests here (DSP, save/load round-trip, routing).

**Done when:** `.\build.ps1 -Test` passes, and the deliberate failure check behaved as described.

## Also in this work

- Fill in the `Build and run` section of `CLAUDE.md` with the real commands.

## Out of scope

Audio device and sound (1.1), theme tokens (1.3), CLAP, installer and packaging. (CI on GitHub and macOS came with 11.18, below.)

## Two operating systems (roadmap 11.18)

Status: **DRAFT**, written from the roadmap line and decisions.md 2026-12-08 ("macOS is an equal target"). Stephen marks it up.

macOS is an equal target: every step builds and passes tests on both OSes; only polish may lag on the Mac.

**What Stephen will notice on the Mac**
- `./build.sh` is `build.ps1` for macOS: `--release`, `--clean`, `--run`, `--test`, same meanings. It checks for Xcode's command line tools, CMake, Ninja, Git LFS and the submodules, and says how to fix whatever is missing.
- `Launch.command` is `Launch.cmd` for macOS: double-click, it builds Release, opens the app and closes. (First time: `chmod +x Launch.command`, then right-click → Open.)
- Shortcuts use ⌘ where Windows uses Ctrl (JUCE's `commandModifier`); the fine-drag and zoom modifiers in the views too, since Ctrl-click is right-click on a Mac.
- The window uses the native macOS title bar, dark or light with the theme. Reduce Motion in System Settings freezes moving backgrounds, as "Animation effects" does on Windows.
- Audio: CoreAudio replaces ASIO and Windows Audio; first launch picks its default output. Plugins: VST3 and Audio Units (decisions.md 2026-12-09).
- The sample browser skips hidden files (the OS's hidden flag; on Windows the old extra skip of system-flagged files is gone).
- `./build.sh --run` can't report a crash as `build.ps1 -Run` does: macOS gives no exit code for an app.
- The menu bar stays inside the window for now (the macOS system menu bar is polish).

**Layout.** CMake presets `debug`/`release` are Windows (MSVC); `mac-debug`/`mac-release` are macOS (Clang, deployment target 11.0, native architecture). Each is usable only on its own OS. OS-specific code lives in `src/platform/`: `Platform.h` declares `animationsOn()`, `otherAppFullscreen()` and `setDarkTitleBar()`, implemented in `Platform_win.cpp` and `Platform_mac.mm`. No other file includes an OS header. ASIO, the `dwmapi` link and the Windows icon-resource workaround are Windows-only in CMake.

**CI** (`.github/workflows/ci.yml`): on every push and pull request, a Windows job (MSVC, preset `debug`) and a macOS job (Apple Silicon runner, preset `mac-debug`) configure, build and run the tests. Both must pass. Debug is used so JUCE's assertions run. The checkout takes submodules (not recursive) and LFS (the fonts).

**Done when:** CI is green on both OSes for a push, `build.ps1 -Test` still passes on Windows, and on the Mac `./build.sh --run` opens the window and `./build.sh --test` passes. The Mac half is Stephen's playtest: the app opens, audio plays through the Mac's output, themes and title bar look right.
