# Handoff: portability proof, roadmap 11.20

**Purpose, in plain words:** Stephen records on Windows and on a MacBook, and a friend will join. A song saved on one OS must open the same on the other: same audio, samples, plugin with its settings, and automation; nothing tied to a machine's folders. Without this, a song moved between machines opens with missing audio or a silent plugin, and nobody finds out until it matters. This step makes that a CI test, both directions, so it can't silently break.

**Pillars served (pitch.md):** 8 (collaboration-ready project folder; a missing plugin must never crash the app or lose its settings), 9 (nothing machine-specific hard-coded); platform line ("A song folder opens on either OS with no machine-specific paths").

**Read first, in order:** CLAUDE.md, docs/pitch.md, decisions.md ("The floor before docking"; "macOS is an equal target"; "Audio Units are hosted on macOS, alongside VST3"), docs/systems/export.md and arrangement.md (song folder layout), docs/roadmap.md 11.20.

**Spec:** none yet. Write docs/systems/portability.md with the sections in docs/systems/README.md.

**Prior art to study (a handful of searches, keep the sources in the spec):** how Ableton (Collect All and Save), Reaper (relative paths, project portability), Pro Tools (Save Copy In) and Bitwig make a project folder self-contained and open on another machine; how VST3 and AU identify a plugin across OSes (class ID vs path, same plugin on Mac and Windows, what happens when it's missing).

**Spec status:** none; Claude drafts it. Taste items, if any, marked DRAFT.

**Already in the working tree (from a paused earlier session; untracked, evaluate don't trust):** `tests/PortabilityTest.cpp`, `tests/data/windows-song.wwdsong`, and a one-line `tests/CMakeLists.txt` change. Keep, rework or delete them to fit the spec; don't build on them blindly.

**Done means:** a test song (audio, samples, a plugin, automation) saved on one OS opens identically on the other, in CI, both directions; no machine-specific paths in the song file; plugins identified so the same plugin is found at its Mac or Windows location; a missing plugin keeps its settings and doesn't crash. CI green on Windows and macOS. One short playtest: Stephen opens a Windows-saved song on the MacBook and checks it by ear and eye.

**Out of scope:** the Settings or UI beyond a missing-plugin notice if one is needed; new plugin hosting features.

**From the chat that no other file holds:** 11.18 and 11.19 are done and CI is green on both OSes; both must stay green. Stephen uses Vital (VST3) on both OSes. Song folders already use relative paths (clips relative to the song file, recordings in assets/).
