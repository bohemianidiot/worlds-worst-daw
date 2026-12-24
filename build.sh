#!/usr/bin/env bash
# Builds The World's Worst DAW on macOS. The same options as build.ps1. See docs/systems/build.md.
#   ./build.sh                  configure (first run) and build Debug
#   ./build.sh --release        build Release
#   ./build.sh --clean          delete this config's build folder first
#   ./build.sh --run            build, then open the app and wait for it to close
#   ./build.sh --test           build, then run the automated tests
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
config=Debug; clean=0; run=0; test=0
for arg in "$@"; do
    case "$arg" in
        --release) config=Release ;;
        --debug)   config=Debug ;;
        --clean)   clean=1 ;;
        --run)     run=1 ;;
        --test)    test=1 ;;
        *) echo "build.sh: unknown option '$arg' (use --release, --clean, --run, --test)" >&2; exit 1 ;;
    esac
done

stop() { echo "build.sh: $1" >&2; exit 1; }

[[ "$(uname)" == "Darwin" ]] || stop "this script is for macOS. On Windows use build.ps1."
[[ -f "$root/external/JUCE/CMakeLists.txt" ]] || stop "external/JUCE is missing. Run: git submodule update --init   (not --recursive)"
[[ -f "$root/external/tracktion_engine/modules/CMakeLists.txt" ]] || stop "external/tracktion_engine is missing. Run: git submodule update --init   (not --recursive)"
xcode-select -p >/dev/null 2>&1 || stop "Xcode's command line tools are missing. Run: xcode-select --install   (or install Xcode)"
for tool in cmake ninja; do
    command -v "$tool" >/dev/null || stop "$tool is missing. Run: brew install cmake ninja"
done
git -C "$root" lfs version >/dev/null 2>&1 || stop "Git LFS is missing (the fonts need it). Run: brew install git-lfs && git lfs install && git lfs pull"

preset="mac-$(echo "$config" | tr '[:upper:]' '[:lower:]')"
build_dir="$root/build/$preset"
[[ $clean -eq 1 && -d "$build_dir" ]] && { echo "Deleting $build_dir"; rm -rf "$build_dir"; }

cd "$root"
[[ -f "$build_dir/CMakeCache.txt" ]] || cmake --preset "$preset"
cmake --build --preset "$preset"
echo "Build succeeded ($config)."

if [[ $test -eq 1 ]]; then
    # The test app's parts run at once, each printing its own result; the last line here adds them up.
    log="$build_dir/tests.log"; verdict=PASS
    ctest --preset "$preset" --output-log "$log" || verdict=FAIL
    summary=$(awk 'match($0, /(PASS|FAIL): [0-9]+ tests, [0-9]+ checks passed, [0-9]+ failed/) {
            split(substr($0, RSTART, RLENGTH), w, " "); t += w[2]; c += w[4]; f += w[7] }
        END { printf "%d tests, %d checks passed, %d failed", t, c, f }' "$log")
    if grep -q 'The app opened, showed every panel and closed' "$log"; then summary+="; the app opens and closes"; else summary+="; THE APP DID NOT OPEN AND CLOSE"; fi
    if [[ $verdict == FAIL ]]; then stop "FAIL: $summary (a part that crashed or hung isn't counted; see $log)"; fi
    echo "PASS: $summary"
fi

if [[ $run -eq 1 ]]; then
    app="$build_dir/src/WorldsWorstDAW_artefacts/$config/WorldsWorstDAW.app"
    echo "Running $app"
    open -W -n "$app"   # macOS gives no exit code for an app, so unlike build.ps1 a crash isn't reported here
    echo "The app exited."
fi
