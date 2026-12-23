#!/usr/bin/env bash
# Double-click to open The World's Worst DAW on macOS. It first gets what's new from GitHub (tools/update.sh:
# only if that can be done without touching your changes; it says why when it can't), then builds whatever changed (the Release build),
# then opens the app. If the build fails, this window stays open with the error. Anything after the name is passed to the app,
# e.g. --settings=<folder>. (The first time: chmod +x Launch.command, and right-click > Open to get past Gatekeeper.)
cd "$(dirname "$0")" || exit 1
tools/update.sh
if ! ./build.sh --release; then
    echo
    echo "The build failed, so the app didn't open. The error is above."
    read -r -p "Press Return to close."
    exit 1
fi
open -n "build/mac-release/src/WorldsWorstDAW_artefacts/Release/WorldsWorstDAW.app" --args "$@"
