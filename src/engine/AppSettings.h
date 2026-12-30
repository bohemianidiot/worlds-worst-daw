#pragma once

#include "Settings.h"

namespace wwd
{
enum class StopBehaviour { returnToPlayStart, stayWhereStopped, returnToStart };
enum class OpensWith { newSong, lastSong };
enum class PlayFrom { playhead, beat, bar };   // exactly at it, or on the beat or bar line before it
enum class OtherClips { everyTrack, thisTrack, picked };   // the picked tracks are the song's (NotesSettings)
enum class FollowPlayhead { off, page, smooth };
enum class WrittenNotes { shown, selected, off };
enum class EffectsChoice { automatic, full, still, plainGlass, flat };   // the last four as EffectsStep (KeepingUp.h)
enum class SectionShading { off, colours, bands };

/** Every setting of the app (docs/systems/settings.md), in the order the page shows them. To add one, declare it here:
    the page, the search and Reset follow. Read "What earns a setting" there first. Names and defaults are DRAFT. */
namespace settings
{
inline constexpr const char* const audio = "Audio", * const playback = "Playback", * const opening = "Opening and saving", * const arrangement = "Arrangement", * const notes = "Notes",
                           * const beats = "Beats", * const sounds = "Sounds", * const plugins = "Plugins", * const appearance = "Appearance",
                           * const keys = "Keys and MIDI";

/** The page's groups: what else one holds that isn't a setting, and the words that find it. */
struct Group { const char* name; const char* holds = ""; const char* words = ""; };
inline constexpr Group groups[] {
    { audio, "Your audio device, its sample rate, buffer and latency.", "interface driver asio core size input output speakers headphones card" },
    { playback },
    { opening },
    { arrangement },
    { notes },
    { beats },
    { sounds, "The folders the sound browser shows.", "samples places library" },
    { plugins, "The plugins found, and looking for new ones.", "vst vst3 audio units au scan rescan failed list" },
    { appearance, "Themes, colours, fonts and every style.", "colors dark light look" },
    { keys, "Every action's keys and MIDI button.", "shortcuts keyboard hotkeys commands map learn controller faders knobs" },
};

// Audio
inline const AppSetting<bool> offerSampleRate { { .id = "offerSampleRate", .group = audio, .name = "Offer to switch sample rate",
    .help = "Asks when the first sound you add was made at another rate than your interface runs at. It plays at the right pitch either way.",
    .words = "khz 44.1 48 question ask" }, true };

// Playback
inline const AppSetting<StopBehaviour> stopBehaviour { { .id = "stopBehaviour", .group = playback, .name = "Stop",
    .help = "Where the playhead goes when you stop.", .words = "stopping return playhead transport",
    .choices = { { "Return to where Play began", "returnToPlayStart" }, { "Stay where stopped (Stop again: go to start)", "stayWhereStopped" },
                 { "Return to the start", "returnToStart" } } }, StopBehaviour::returnToPlayStart };
inline const AppSetting<PlayFrom> playFrom { { .id = "playFrom", .group = playback, .name = "Play from",
    .help = "Where Play starts when the playhead isn't on a line.", .words = "start grid transport",
    .choices = { { "Exactly where the playhead is" }, { "The beat line before it" }, { "The bar line before it" } } }, PlayFrom::playhead };
inline const AppSetting<int> cellTakeBars { { .id = "session.takeBars", .group = playback, .name = "Length of a recording into a cell", .shortName = "Record length",
    .help = "In the Session grid. Until you end it: press the cell again and it plays round from the next launch point. A number of bars ends by itself.",
    .words = "session clip launch grid loop record looper take fixed bars",
    .choices = { { "Until you end it", nullptr, 0.0 }, { "1 bar", nullptr, 1.0 }, { "2 bars", nullptr, 2.0 }, { "4 bars", nullptr, 4.0 },
                 { "8 bars", nullptr, 8.0 }, { "16 bars", nullptr, 16.0 } } }, 0 };
inline const AppSetting<bool> playheadSnaps { { .id = "playheadSnaps", .group = playback, .name = "Clicks in the bar numbers land on the grid",
    .help = "In the Arrangement and the Notes panel. Off, the playhead goes exactly where you click. Alt-click always does.", .words = "snap playhead ruler" }, true };
inline const AppSetting<bool> arrangementFollow { { .id = "arrangement.follow", .group = playback, .name = "The Arrangement follows the playhead", .shortName = "Follow the playhead",
    .help = "It turns the page when the playhead reaches the edge. Off, the view stays where you put it.", .words = "scroll page autoscroll jump" }, true };

// Opening and saving
inline const AppSetting<OpensWith> opensWith { { .id = "opensWith", .group = opening, .name = "When the app opens",
    .help = "A song that wasn't closed properly always comes back first, so nothing is lost.", .words = "launch start recent empty blank",
    .choices = { { "Start a new song", "newSong" }, { "Open the last song", "lastSong" } } }, OpensWith::newSong };
inline const AppSetting<bool> keepWorkspaces { { .id = "keepWorkspaces", .group = opening, .name = "Open workspaces as I left them",
    .help = "Off, every launch puts the tabs back to the presets they were made from.", .words = "launch layout panels tabs reset start" }, true };

inline const AppSetting<bool> editorsFollow { { .id = "editorsFollow", .group = opening, .name = "Editors follow what you pick",
    .help = "Pick a MIDI clip and Notes comes forward, an audio clip Audio, a track Devices, wherever an editor is showing. Off, the tabs stay as you set them.",
    .words = "notes audio devices tab piano roll show switch automatically" }, true };

// Arrangement
inline const AppSetting<bool> sectionsMoveMusic { { .id = "sections.moveMusic", .group = arrangement, .name = "Moving a section moves its music",
    .help = "Dragging, copying or duplicating a section takes the clips, automation and markers under it. Off, only the section's label moves and the music stays.",
    .words = "arranger reorder song parts timeline drag" }, true };
inline const AppSetting<bool> automationFollowsClips { { .id = "clips.automationFollows", .group = arrangement, .name = "Automation follows clips",
    .help = "Moving, copying or duplicating a clip takes what its track's automation lanes do under it. Off, the automation stays where it is. A selected stretch of time always takes it.",
    .words = "volume pan lane envelope move copy paste lock envelopes" }, true };
inline const AppSetting<int> newSectionBars { { .id = "sections.newBars", .group = arrangement, .name = "Length of a new section",
    .help = "Add section makes one this many bars long, shortened at the next section. A section you drag out is as long as you drag.",
    .words = "arranger default bars song part", .min = 1, .max = 32, .suffix = " bars" }, 8 };
inline const AppSetting<bool> newSectionsNumbered { { .id = "sections.numbered", .group = arrangement, .name = "Number new sections and name them at once",
    .help = "A new section is called Section 1, 2 and so on, with its name open to type. Off, it takes the next of Intro, Verse, Chorus and the rest.",
    .words = "arranger default name rename intro verse chorus" }, false };

inline const AppSetting<bool> markerLines { { .id = "arrangement.markerLines", .group = arrangement, .name = "Marker guide lines",
    .help = "A faint line down the tracks at every marker, in the marker's colour.", .words = "locator line vertical timeline" }, true };
inline const AppSetting<SectionShading> sectionShading { { .id = "arrangement.sectionShading", .group = arrangement, .name = "Shade sections behind the tracks",
    .help = "Faint washes down the tracks: each section in its colour, or every other one.", .words = "overlay bands tint arranger song parts",
    .choices = { { "Off", "off" }, { "Each section's colour", "colours" }, { "Alternating bands", "bands" } } }, SectionShading::off };
inline const AppSetting<bool> splitEveryTrack { { .id = "arrangement.splitEveryTrack", .group = arrangement, .name = "Split tool cuts every track",
    .help = "A click with the Split tool cuts the clips on every track at that time, not only the one under it. Holding Shift does this for one cut.",
    .words = "razor cut slice all tracks" }, false };
inline const AppSetting<bool> upperHalfSelects { { .id = "arrangement.upperHalfSelects", .group = arrangement, .name = "Pointer selects time in the upper half of a clip",
    .help = "Dragging with the Pointer between a clip's name and its middle selects a stretch of time, as the Range tool does. Its name and its lower half still move it. Only on tracks tall enough.",
    .words = "smart tool range selector drag" }, false };

// Notes
inline const AppSetting<bool> notesOtherClips { { .id = "notes.otherClips", .group = notes, .name = "Show other clips' notes",
    .help = "Other MIDI clips' notes, faint behind these, where they play in the song.", .words = "ghost notes" }, false };
inline const AppSetting<int> notesOtherStrength { { .id = "notes.otherClipsStrength", .group = notes, .name = "Other clips' strength", .shortName = "Strength",
    .help = "How strongly they show; 0 for the theme's own.", .words = "ghost opacity faint", .max = 50, .suffix = "%", .zero = "The theme's",
    .under = &notesOtherClips }, 0 };
inline const AppSetting<OtherClips> notesOtherFrom { { .id = "notes.otherClipsFrom", .group = notes, .name = "Other clips from", .shortName = "From",
    .help = "Whose clips show: every MIDI track's, only this track's other clips, or tracks you pick in the Notes panel's Properties.", .words = "ghost tracks",
    .choices = { { "Every track", "everyTrack" }, { "This track", "thisTrack" }, { "Tracks I pick", "picked" } }, .under = &notesOtherClips }, OtherClips::everyTrack };
inline const AppSetting<FollowPlayhead> notesFollow { { .id = "notes.follow", .group = notes, .name = "Follow the playhead",
    .help = "While the song plays through this clip. Off: the view stays put. Jump: it jumps ahead each time the playhead reaches the edge. "
            "Scroll: it moves along with the playhead. Scrolling or zooming by hand stops it until the next Play.", .words = "scroll page autoscroll",
    .choices = { { "Off", "off" }, { "Jump", "page" }, { "Scroll", "smooth" } } }, FollowPlayhead::off };
inline const AppSetting<bool> notesVelocityStrength { { .id = "notes.velocityAsStrength", .group = notes, .name = "Velocity as note strength",
    .help = "Soft notes are drawn fainter than loud ones.", .words = "colour loudness" }, true };
inline const AppSetting<WrittenNotes> notesWritten { { .id = "notes.written", .group = notes, .name = "Written notes",
    .help = "A faint outline where a note was written, when an adjustment, the groove or a modulation source plays it somewhere else. The solid note is what you hear.",
    .words = "original mark outline shadow swing humanize quantize modulation",
    .choices = { { "Shown", "shown" }, { "Selected only", "selected" }, { "Off", "off" } } }, WrittenNotes::shown };
inline const AppSetting<bool> notesHearKeys { { .id = "notes.hearKeys", .group = notes, .name = "Hear keys when clicked",
    .help = "A click on the keyboard at the left plays that note.", .words = "piano audition sound" }, true };
inline const AppSetting<bool> notesBoxToNotes { { .id = "boxToNotes", .group = notes, .name = "Selections hug the notes' own edges",
    .help = "Off, a selection's box goes out to the grid.", .words = "align pointer box" }, false };
inline const AppSetting<int> notesBendSnap { { .id = "notes.bendSnap", .group = notes, .name = "Bends snap to centre within", .shortName = "Snap to centre within",
    .help = "A bend drawn or dragged this close to the centre line lands on it (Alt: free). 0 is off.", .words = "pitch bend lane", .max = 25, .suffix = "%" }, 3 };
inline const AppSetting<bool> notesVelocityLane { { .id = "notes.velocityLane", .group = notes, .name = "Show the velocity lane",
    .help = "A clip opens with the velocity lane showing, at the top of its lanes, until you choose its lanes yourself." }, true };
inline const AppSetting<bool> notesDataLanes { { .id = "notes.dataLanes", .group = notes, .name = "Show lanes that hold data",
    .help = "A clip with pitch bend, mod wheel or other controller data opens with those lanes showing, until you choose its lanes yourself.",
    .words = "controller cc" }, true };
inline const AppSetting<int> notesTallestLane { { .id = "laneTallest", .group = notes, .name = "Tallest lane",
    .help = "How tall a lane under the notes can be made, as a multiple of its usual height.", .words = "height size controller velocity",
    .min = 2, .max = 8, .suffix = "\xc3\x97" }, 4 };

// Beats
inline const AppSetting<bool> beatFirstRowAtTop { { .id = "beatFirstRowAtTop", .group = beats, .name = "First row at the top",
    .help = "Off, rows run from the bottom up, as the piano roll does.", .words = "order kick channel rack" }, true };
inline const AppSetting<bool> beatShowNotes { { .id = "beatShowNotes", .group = beats, .name = "Show each row's note",
    .help = "The note that plays a row, beside its name.", .words = "pitch key pad" }, true };
inline const AppSetting<int> beatRowHeight { { .id = "beat.rowHeight", .group = beats, .name = "Row height",
    .help = "How tall each row of the Beat panel is; 0 fits it to the steps. The edge under any row drags it too.", .words = "size tall pads zoom", .max = 160, .suffix = " px",
    .zero = "Automatic" }, 0 };

// Sounds
inline const AppSetting<bool> soundsFollow { { .id = "soundsFollow", .group = sounds, .name = "Added loops follow the song's tempo",
    .help = "A sound that states its tempo plays at the song's from the start. Off, it plays as it was made until you turn that on for its clip.",
    .words = "warp stretch sync bpm time drop import" }, true };
inline const AppSetting<bool> previewOn { { .id = "previewOn", .group = sounds, .name = "Play sounds as I pick them",
    .help = "In the sound browser. Off, press its play button.", .words = "preview audition browser listen" }, true };
inline const AppSetting<bool> previewSync { { .id = "previewSync", .group = sounds, .name = "Preview loops at the song's tempo",
    .help = "Loops that state their tempo play at the song's, starting on its next beat.", .words = "sync bpm browser audition" }, true };
inline const AppSetting<float> previewGain { { .id = "previewGain", .group = sounds, .name = "Preview volume",
    .help = "How loud the browser plays sounds.", .words = "level audition browser", .min = -60, .max = 6, .step = 0.1, .suffix = " dB" }, -6.0f };

// Appearance
inline const AppSetting<float> uiScale { { .id = "uiScale", .group = appearance, .name = "UI scale",
    .help = "The size of everything in the app, on top of your system's own scaling.", .words = "zoom size bigger smaller text display",
    .choices = { { "75%", {}, 0.75 }, { "90%", {}, 0.9 }, { "100%", {}, 1.0 }, { "110%", {}, 1.1 }, { "125%", {}, 1.25 }, { "150%", {}, 1.5 },
                 { "175%", {}, 1.75 }, { "200%", {}, 2.0 } },
    .min = 0.75, .max = 2.0, .step = 0.0 }, 1.0f };
inline const AppSetting<EffectsChoice> effects { { .id = "graphics.effects", .group = appearance, .name = "Effects",
    .help = "Keep up by itself: when this computer can't keep up, the app draws less, in steps, and says so at the bottom of the window. Your theme isn't changed.",
    .words = "slow performance speed graphics lag glass shadows glow animation movement battery cpu gpu light",
    .choices = { { "Keep up by itself", "auto" }, { "Always full", "full" }, { "Background stands still", "still" }, { "Glass without blur too", "plainGlass" },
                 { "Flat: no shadows or glow either", "flat" } } }, EffectsChoice::automatic };

// Keys and MIDI
inline const AppSetting<bool> computerKeyboard { { .id = "computerKeyboard", .group = keys, .name = "Computer keyboard as MIDI keyboard",
    .help = "Letter keys play notes: A to ; are the white keys, the row above the black ones, Z and X move the octave. Shortcuts on those letters rest meanwhile.",
    .words = "typing play notes qwerty" }, false };
inline const AppSetting<bool> knobsWait { { .id = "knobsWait", .group = keys, .name = "Knobs wait until they pass the value",
    .help = "A knob on your MIDI keyboard takes hold only once it passes where the control stands, so nothing jumps. Off, the control goes straight to the knob.",
    .words = "pickup takeover soft jump controller fader" }, true };
} // namespace settings
} // namespace wwd
