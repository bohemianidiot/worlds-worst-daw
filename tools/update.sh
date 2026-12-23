#!/usr/bin/env bash
# The macOS half of tools/update.ps1: brings this folder up to date from GitHub, forward only, saying in one line what
# stopped it. Always succeeds: the launch goes on with what's here.
cd "${1:-$(dirname "$0")/..}" || exit 0
export GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never
say() { echo "Update: $1"; exit 0; }

upstream=$(git rev-parse --abbrev-ref --symbolic-full-name '@{u}' 2>/dev/null) || say "this folder isn't on a branch that's on GitHub. Opening what's here."
git -c http.connectTimeout=5 -c http.lowSpeedLimit=1 -c http.lowSpeedTime=10 fetch --quiet "${upstream%%/*}" 2>/dev/null || say "couldn't reach GitHub. Opening what's here."
read -r ahead behind < <(git rev-list --left-right --count 'HEAD...@{u}')
[ "$behind" -eq 0 ] && say "already the latest."
[ "$ahead" -gt 0 ] && say "GitHub has newer changes ($behind), but this folder has $ahead of its own that aren't there. Nothing was changed: they need merging first. Opening what's here."

before=$(git rev-parse HEAD)
git merge --ff-only --quiet '@{u}' 2>/dev/null || say "GitHub has newer changes ($behind), but they touch files you've changed here and not committed. Nothing was changed. Opening what's here."
if [ -n "$(git diff --name-only "$before" HEAD -- external)" ]; then
    echo "Update: getting the engine versions it needs..."
    git submodule update --init || echo "Update: couldn't get them all. If the build fails, run: git submodule update --init"
fi
git lfs pull 2>/dev/null
say "got what was new ($behind)."
