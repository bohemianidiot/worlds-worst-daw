#!/usr/bin/env bash
# Double-click to open The World's Worst DAW on macOS. It first brings the code up to date from GitHub (a fast-forward
# pull; if that can't be done it says so and builds what you have), then builds whatever changed (the Release build),
# then opens the app. If the build fails, this window stays open with the error. Anything after the name is passed to the app,
# e.g. --settings=<folder>. (The first time: chmod +x Launch.command, and right-click > Open to get past Gatekeeper.)
cd "$(dirname "$0")" || exit 1
if git pull --ff-only; then
    git submodule update --init   # the pinned engine versions, if they moved (not --recursive)
    git lfs pull
else
    echo "Couldn't update from GitHub (local changes, or no network): building what's here."
fi
if ! ./build.sh --release; then
    echo
    echo "The build failed, so the app didn't open. The error is above."
    read -r -p "Press Return to close."
    exit 1
fi
open -n "build/mac-release/src/WorldsWorstDAW_artefacts/Release/WorldsWorstDAW.app" --args "$@"
