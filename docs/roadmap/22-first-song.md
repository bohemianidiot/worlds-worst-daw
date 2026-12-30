# M22 — First song

**Status:** planned 2026-12-26 (away week, session 2; DRAFT order), 22.2 to 22.5 built in the away week, to playtest; **next: the playtest gate, 22.6**, with [the list](../handoffs/away-week-playtest.md) · **Needs:** [14](14-look.md)'s containers and graphics (away week 5 and 6) · **Feeds:** [23 Version 1](23-version-1.md). Milestone numbers aren't the order: 22 and 23 come before 20 and 21 ([roadmap.md](../roadmap.md)).

**Goal, in plain words:** the everyday basics that would send Stephen back to Pro Tools, or his friend back to Live or FL, halfway through a song. No new kinds of feature. **Done when Stephen has made one whole song in the app,** recording to export, on both computers, and written down every time he wanted another DAW.

**Pillars:** 8, 6, 5, 4, 1.

## Three jobs it's judged by
Walked through in the code by the `director` (2026-12-26); each gap below was found there or in the app's own screenshots.
1. **Stephen** records vocals and guitar over a beat, comps, mixes, masters and exports.
2. **His friend** makes a beat from samples and arranges it.
3. **Either** opens last week's song on the other computer.

## Steps
- [ ] 22.1 **A song is safe on two computers, and goes in and out whole** (away week, 1b). *All but stereo inputs, 2026-12-27.*
- [x] 22.2 **Tools:** one tool row, in the Arrangement, Audio and Notes ([tools.md](../systems/tools.md); away week, 7).
- [x] 22.3 **One piece of song:** copying takes everything along (below; away week, 10; [editing.md](../systems/editing.md), 2026-12-29).
- [x] 22.4 **The windows revisited** (below; away week, 10). *Built 2026-12-29, to playtest.*
- [x] 22.5 **Workspaces** ([workspaces.md](../systems/workspaces.md); away week, 11). *Built 2026-12-29, to playtest.*
- [ ] 22.6 ★ **The playtest gate** (Stephen): recording and saving on the Scarlett, then the Mac, then the rest. **No new system starts until this is done.** Then [23](23-version-1.md).

After the gate, in this order unless the playtest says otherwise:
- [ ] 22.7 **A reference track and a loudness panel** for mastering: a finished song beside yours, level-matched, one key to flip, never exported; loudness over time and true peak. Every guide to referencing starts with matching the level, because louder sounds better. *M.*
- [ ] 22.8 **Clip gain as a line** with points along an audio clip, as Pro Tools has: riding a vocal before the compressor. One level per clip today. *M.*
- [ ] 22.9 **Hear a take without choosing it**, and MIDI takes that survive a crash while recording (takes.md, recovery.md). *M.*

## 22.3 One piece of song
**The fault:** clips, stretches of time, sections, tracks and parts of another song are each copied by code of their own, and each forgets different things. Copy a chorus and its automation stays behind; there's no *Duplicate track*; a device can't be copied at all.

**The design:** one type, `SongPiece` (`src/engine/`), that holds any of: clips (with what `ClipClipboard::Entry` keeps today), automation over a stretch, devices with their racks and settings, and the sources that drive them, by `lastingIdOf`. `copy (what)` makes one, `place (piece, where)` puts it down in one undo step. The clipboard holds one. Each old copy path moves onto it and is deleted. `copyTracks` (SongParts.cpp) already renumbers what it brings: start from it.

**What it gives:**
- Copy, duplicate, cut or move a **stretch of time**: its automation goes along. For **clips** alone, *Automation follows clips* decides (a setting, on; Pro Tools and Live both offer it).
- **Duplicate track** (`track.duplicate`): clips, devices, automation, sends, colour. *Duplicate without clips* beside it.
- **Copy, cut and paste devices,** to another track too; a drag to a mixer strip (22.4) uses the same.
- **Insert time** and **Delete time** on a stretch: everything after moves, on every track, tempo marks and markers included (`moveSection` has the rules).

**Tests:** each path against the same piece: what's on the timeline, one undo step, reopening. A copied automated chorus renders the same sound as the first.

## 22.4 The windows
**First, room.** On his screens the app is about 1,280 by 720 points (1080p at 150%). There, *Arrange* gives the arrangement under half the height, of which a quarter is rows of bar numbers and names: **one** whole track shows. The Notes panel under it shows two or three pitches, because its lanes and Properties keep their full size. Mixer faders travel about a finger's width.

**The rule (DRAFT):** *a panel's main thing gets at least 60% of it.* When a panel gets small its extras fold, in a set order, and come back when there's room. What you unfold by hand stays open. It's one rule in the shared parts (`InnerDock`, `PropertiesBeside`), not one in each view.

| Window | What's wrong | What it needs, most valuable first | Studied |
|---|---|---|---|
| **Arrangement** | One track in view. Three name rows show even when empty | Empty Sections, Markers and Tempo rows fold into the bar numbers until you add one. Main is pinned without its lanes. Tools in the corner (22.2). *Insert* and *Delete time* (22.3) | Live (one ruler, headers that shrink), Pro Tools (rulers you choose, track heights) |
| **Mixer** | No devices on the strips, though pillar 6 names inserts first | **Inserts:** each device a slim named row: click opens it, its light switches it off, *+* adds, drag moves it, Alt-drag copies it, to another strip too (`SongPiece`). Inserts, sends and pan are parts you size or fold, for all strips at once. Faders get the height that's left. A Properties panel for the picked strip | Pro Tools (inserts at the top of each strip), Cubase (Alt-drag copies an insert), Studio One |
| **Notes** | A clip's notes are a slit under its own controls | The room rule first: Properties fold, then lanes, then the tool row's extras. Opens scrolled to the notes. No new features until it's been used daily | Live (one clip area, folding lanes), FL (the piano roll fills the window) |
| **Beat** | Empty, it's one line of text. Rows take only sounds from the browser | An empty panel offers a button that makes a beat track. **Drop any clip on a row** or on a Sampler. Right-click a row ▸ *Fill every 2, 4 or 8 steps*. Sixteen steps fit without scrolling | FL's Channel Rack, Live's Drum Rack |
| **Audio** | A loop whose name doesn't state its tempo plays out of time until you type it | **Find the tempo:** a trimmed loop lasts a whole number of bars, so offer the tempo that makes it so ("4 bars at 92?"), click to accept; *tap* it instead; never guess silently. *Reverse* | Live (warp, half and double), FL 2025 (stretch, pitch and reverse per clip) |
| **Browser** | No way to keep what you like, or see what the song uses | **Favourites** (a star, and a place that lists them), a ***This song*** place (its own sounds), arrow keys play as you go | Live 12 (tags, collections), Bitwig |
| **Transport** | Words for everything, two lists for the metre | *Punch*, *Overdub* and *Capture* as icons with tooltips; the metre is one control; count-in joins the metronome; tap tempo on the tempo | Logic's control bar, Live's |
| **Session** | Not played yet | Only the room rule. Its parked settings wait until he has jammed with it ([18](18-jam.md)) | |
| **Devices** | 14.1 redraws it | Away week 8 and 9. Seen here: modulation cards draw over the first device's text when the panel scrolls (*bug, S*) | |
| **Empty panels** (Notes, Audio, Beat, Devices) | Text that says what to do | A button that does it | |

Settings, Routing and the Guide need no revisit now. The *Look* panel is session 6's.

Sources, 2026-12-26 (what each DAW does without a link here is from memory, so check it before copying a detail): [Cubase: copying insert effects](https://archive.steinberg.help/nuendo/v11/en/cubase_nuendo/topics/audio_effects/audio_effects_insert_effects_copying_t.html), [FL Studio 2025: new features](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/basics_new_25.htm), [Live 12.3's smaller features](https://www.musicradar.com/music-tech/stem-separation-splice-integration-ableton-is-playing-catch-up-with-live-12-3-but-its-best-new-features-are-the-ones-hidden-beyond-the-headlines), [Live 12.4](https://www.musicradar.com/music-tech/ableton-live-12-4-is-out-now-with-link-audio-and-updated-erosion-delay-and-chorus-ensemble-devices), [SOS: Bitwig 6](https://www.soundonsound.com/reviews/bitwig-studio-6), [Pro Tools 2026.4](https://www.avid.com/resource-center/whats-new-in-pro-tools-20264), [MAGDA's thread](https://www.kvraudio.com/forum/viewtopic.php?p=9267424), [using reference tracks](https://www.masteringthemix.com/pages/how-to-use-reference-tracks). **What small DAWs are dropped for** stayed thin: reviews name learning time (Ardour), quirks and a late mixer (Waveform), Windows only (Mixcraft); no source says why people leave. MAGDA's testers ask for loops that audition in time and tempo and key found for them.

## Backlog
- **Export compressed files** (MP3 needs a licence look; FLAC and Ogg come with JUCE). *S.*
- **Track templates:** a track's devices as a preset exist; add input, sends and colour. *S.*
- **A big clock** for recording from across the room. *S.*
From the week's full review (29 December), found by reading, not built:
- **Insert time and Delete time leave the loop where it was,** so a looped chorus is no longer what loops. editing.md doesn't say; move it with the music, as sections do?
- **A device moved to another track probably loses its MIDI mapping** (`placeDevices`, SongPiece.cpp, gives it a new id; automation and modulation go along). Check, then carry it or say so in mixer.md.
- **Tap has no menu home:** `clip.tapTempo` belongs beside Half and Double in the audio clip's *Time and pitch*, `transport.tapTempo` in a menu. A key for either is Stephen's call.
- **A named song's folder can keep a safety copy's sounds** when the app that made it is the last to close; harmless, only disk space.
- **Save over your preset** (`workspace.saveOver`) is missing from *View, Workspaces*, where the other workspace commands are; it's on a tab's right-click. *S.*
- **A take that came out 2 seconds long instead of 8** (away-7, 2026-12-29): seen only in a test, in about a quarter of runs with 28 copies going at once, straight after 40 takes stopped in their count-in while the test fed the recorder one sample at a time, which no sound card does. The clip Tracktion made ended before the count-in did, so our "stopped in the count-in" rule (`Recorder::finished`) removed it. Never seen without that. Not explained; the file was not looked at. If a take ever goes missing after a count-in, start here: log the file's length in `finished`. *Bug, S.*

## Open questions
- The room rule's 60%, and the order things fold in: DRAFT.
