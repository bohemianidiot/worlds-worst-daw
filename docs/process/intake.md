# Intake: filing a note mid-session

Stephen often mentions something for another part of the project while working on this one. It must not be lost, and it must not derail the work at hand.

1. **Decide what it is.** A bug in what this session is building: fix it now. Anything else (another system, a later idea, a direction): file it, don't build it.
2. **File it where it will be built:** the Backlog section of that milestone's file in `docs/roadmap/`, under the step it feeds if there is one. One bullet: **title**: the intent in plain words, not his exact wording (Stephen, date). *Tag (bug / spec gap / change of mind / taste), size (S / M / L).* If no milestone clearly owns it, put it in [inbox.md](../inbox.md) under New.
3. **Other kinds of note go elsewhere:** a decision goes to `decisions.md`; a behaviour of a system already specced goes to that spec (its Not covered section, if it's later work); a pitch edit or a call only Stephen makes goes to inbox.md "Waiting on Stephen".
4. **One example means the whole pattern.** If his note is one example of a wider intent, file the intent and fold related items into it.
5. **Say where it went** in one line in chat ("Filed in 14-look.md, Backlog") and carry on. Commit it with the session's next commit.

A built item stays in the Backlog marked *(built <date>, to playtest)* until Stephen has tried it (Stephen, 2026-12-24); then it is deleted (git keeps it), rather than struck through.
