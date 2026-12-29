#include "ClipRows.h"
#include "PaletteField.h"
#include "SeveralRows.h"
#include "engine/Settings.h"
#include "engine/AppSettings.h"
#include "engine/Clips.h"
#include "engine/ClipTime.h"
#include "engine/SongPiece.h"
#include "engine/Notes.h"
#include "engine/Session.h"
#include "engine/Song.h"
#include "engine/Timeline.h"

namespace wwd
{
namespace
{
using AudioClip = juce::ReferenceCountedObjectPtr<te::AudioClipBase>;
constexpr double shortestBeats = 1.0 / 16.0;   // a 64th

SeveralRows<te::Clip::Ptr> each (const ClipSubject& s)
{
    return { s.edit, [clips = s.clips]
             {
                 std::vector<te::Clip::Ptr> all;
                 for (auto* c : clips())
                     all.push_back (c);
                 return all;
             }, s.changed };
}

SeveralRows<AudioClip> eachAudio (const ClipSubject& s)
{
    return { s.edit, [clips = s.clips]
             {
                 std::vector<AudioClip> all;
                 for (auto* c : clips())
                     if (auto* audio = dynamic_cast<te::AudioClipBase*> (c))
                         all.push_back (audio);
                 return all;
             }, s.changed };
}

PortalRow ifAudio (PortalRow row, const ClipSubject& s)
{
    return when (std::move (row), [all = eachAudio (s).things] { return ! all().empty(); }, 0);
}

/** A typed length that may be a change ("+1/16"): the beats, less than none for a "-". */
std::optional<double> typedBeats (const te::Edit& edit, double at, const TypedChange& typed)
{
    const auto minus = typed.relative && typed.text.startsWithChar ('-');
    auto beats = parseLength (edit, at, minus ? typed.text.substring (1) : typed.text);
    if (beats && minus)
        beats = -*beats;
    return beats;
}

double startOf (const te::Clip& c) { return c.getStartBeat().inBeats(); }
double beatsOf (const te::Clip& c) { return c.getLengthInBeats().inBeats(); }

/** A field for a length, typed (a length, or how much to change each by) or dragged by grid steps. */
PortalRow lengthField (const juce::String& id, const juce::String& tip, const ClipSubject& s, std::function<double (te::Clip&)> get,
                       std::function<void (te::Clip&, double)> set, std::function<void (te::Clip&)> settled)
{
    const auto all = each (s);
    auto row = fieldRow (id, "Length", tip + ", in bars.beats.ticks or a note value like 1/4. Type one, or +0.1 or -0.1 to change each by that much; or drag it up or down",
                         [all, get, &edit = s.edit]
                         {
                             const auto clips = all.things();
                             for (const auto& c : clips)
                                 if (std::abs (get (*c) - get (*clips.front())) > 1.0e-3)
                                     return juce::String ("mixed");
                             return clips.empty() ? juce::String() : lengthText (edit, startOf (*clips.front()), get (*clips.front()));
                         },
                         [all, get, set, settled, &edit = s.edit] (const juce::String& text)
                         {
                             const auto clips = all.things();
                             const auto typed = typedChange (text);
                             const auto beats = clips.empty() ? std::nullopt : typedBeats (edit, startOf (*clips.front()), typed);
                             if (! beats || (! typed.relative && *beats <= 0.0))
                                 return;
                             all.undoStep()();
                             for (const auto& c : clips)
                                 set (*c, std::max (shortestBeats, typed.relative ? get (*c) + *beats : *beats));
                             for (const auto& c : clips)
                                 if (c->getParent() != nullptr)   // not one another now covers
                                     settled (*c);
                             all.changed();
                         });
    const auto from = std::make_shared<std::vector<std::pair<te::Clip::Ptr, double>>>();
    row.dragStarted = [all, get, from]
    {
        all.undoStep()();
        from->clear();
        for (const auto& c : all.things())
            from->push_back ({ c, get (*c) });
    };
    row.nudge = [all, from, set, step = s.gridStep] (int steps)
    {
        for (const auto& was : *from)
            set (*was.first, std::max (std::min (was.second, step()), was.second + steps * step()));
        all.changed();
    };
    row.dragEnded = [all, from, settled]
    {
        for (const auto& was : *from)
            if (was.first->getParent() != nullptr)
                settled (*was.first);
        from->clear();
        all.changed();
    };
    return row;
}
} // namespace

const std::array<FadeShape, 4>& fadeShapes()
{
    static const std::array<FadeShape, 4> shapes { { { te::AudioFadeCurve::convex, "Even power" }, { te::AudioFadeCurve::linear, "Straight" },
                                                     { te::AudioFadeCurve::sCurve, "S curve" }, { te::AudioFadeCurve::concave, "Slow start" } } };
    return shapes;
}

juce::String clipsHeading (const juce::Array<te::Clip*>& clips)
{
    return clips.isEmpty() ? juce::String() : clips.size() == 1 ? clips.getFirst()->getName() : juce::String (clips.size()) + " clips selected";
}

PortalRow ClipRows::name() const
{
    return each (subject).name (prefix + ".name", "The clip's name; several get the same one",
                                [] (const te::Clip::Ptr& c) { return c->getName(); }, [] (const te::Clip::Ptr& c, const juce::String& n) { c->setName (n); });
}

PortalRow ClipRows::colour() const
{
    const auto all = each (subject);
    return colourRow (prefix + ".colour", "The clip's colour everywhere it shows: its track's (or the theme's clip colour, in a theme that colours clips alike), or one of its own",
                      { [all]() -> std::optional<int>
                        {
                            const auto clips = all.things();
                            for (const auto& c : clips)
                                if (ownColour (*c) != ownColour (*clips.front()))
                                    return {};
                            return clips.empty() ? -1 : ownColour (*clips.front());
                        },
                        [all] (const Theme& t)
                        {
                            const auto clips = all.things();
                            return clips.empty() ? juce::Colour() : clipColour (t, t.partsOf ("arrangement/clip").clip, *clips.front());
                        },
                        [all] (const Theme& t)
                        {
                            const auto clips = all.things();
                            return usesTrackColour (t.partsOf ("arrangement/clip").clip, clips.empty() ? nullptr : clips.front()->getTrack()) ? "The track's" : "The theme's";
                        },
                        [all] (int index)
                        {
                            all.undoStep()();
                            for (const auto& c : all.things())
                                setOwnColour (*c, index);
                            all.changed();
                        } });
}

PortalRow ClipRows::start() const
{
    auto& edit = subject.edit;
    const auto first = [clips = subject.clips]   // the earliest's start, in beats
    {
        auto beat = std::numeric_limits<double>::max();
        for (auto* c : clips())
            beat = std::min (beat, startOf (*c));
        return beat;
    };
    const auto from = std::make_shared<std::vector<ClipFrom>>();
    const auto at = std::make_shared<double> (0.0);
    const auto begin = [&edit, clips = subject.clips, first, from, at]
    {
        edit.getUndoManager().beginNewTransaction();
        *from = clipsFrom (clips());
        *at = first();
    };
    const auto moveTo = [&edit, from, at, changed = subject.changed] (double beat)
    {
        const auto timeOf = [&edit] (double b) { return edit.tempoSequence.toTime (te::BeatPosition::fromBeats (b)); };
        if (! from->empty())
            moveClips (*from, timeOf (std::max (0.0, beat)) - timeOf (*at), 0);
        changed();
    };
    const auto end = [&edit, from, changed = subject.changed]   // they replace what they landed on, as a drag's do
    {
        if (settingOf (edit.engine, settings::automationFollowsClips))
            bringAutomation (*from);
        for (const auto& c : *from)
            if (c.clip->getParent() != nullptr)
                overwriteUnder (*c.clip);
        from->clear();
        changed();
    };
    auto row = fieldRow (prefix + ".start", "Start", "Where it starts in the song, in bars.beats.ticks; what it plays moves with it. Of several, the earliest: the rest keep their distance. "
                                                     "Type a place, or +0.1 or -0.1 to move by that much; or drag it up or down",
                         [&edit, clips = subject.clips, first] { return clips().isEmpty() ? juce::String() : positionText (edit, first()); },
                         [&edit, clips = subject.clips, first, begin, moveTo, end] (const juce::String& text)
                         {
                             if (clips().isEmpty())
                                 return;
                             const auto typed = typedChange (text);
                             auto beat = typed.relative ? typedBeats (edit, first(), typed) : parsePosition (edit, typed.text);
                             if (! beat)
                                 return;
                             if (typed.relative)
                                 *beat += first();
                             begin();
                             moveTo (*beat);
                             end();
                         });
    row.dragStarted = begin;
    row.nudge = [at, moveTo, step = subject.gridStep] (int steps) { moveTo (*at + steps * step()); };
    row.dragEnded = end;
    return row;
}

PortalRow ClipRows::length() const
{
    return lengthField (prefix + ".length", "How long it lasts; its end moves. A sound that doesn't repeat stops at its own end", subject,
                        [] (te::Clip& c) { return beatsOf (c); },
                        [] (te::Clip& c, double beats)
                        {
                            const auto lasting = [&c] (double b) { return c.edit.tempoSequence.toTime (te::BeatPosition::fromBeats (startOf (c) + b)); };
                            moveEnd (c, lasting (beats), lasting (shortestBeats) - c.getPosition().getStart());
                        },
                        [] (te::Clip& c) { overwriteUnder (c); });
}

PortalRow ClipRows::loopLength() const
{
    auto midi = subject;
    midi.clips = [clips = subject.clips]
    {
        auto all = clips();
        all.removeIf ([] (te::Clip* c) { return dynamic_cast<te::MidiClip*> (c) == nullptr || ! loops (*c); });
        return all;
    };
    return when (lengthField (prefix + ".loopLength", "How long it goes before it comes round", midi,
                              [] (te::Clip& c) { return loopBeats (dynamic_cast<te::MidiClip&> (c)).getLength(); },
                              [] (te::Clip& c, double beats) { auto& m = dynamic_cast<te::MidiClip&> (c); setLoopBeats (m, loopBeats (m).withLength (beats)); }, [] (te::Clip&) {}),
                 [clips = midi.clips] { return ! clips().isEmpty(); }, 0);
}

PortalRow ClipRows::repeat() const
{
    auto row = each (subject).toggle (prefix + ".repeat", "Repeat", "It plays its content again and again to its end",
                                      [] (const te::Clip::Ptr& c) { return loops (*c); }, [] (const te::Clip::Ptr& c, bool on) { if (c->canLoop()) setLooping (*c, on); });
    row.enabled = [clips = subject.clips] { const auto all = clips(); return std::any_of (all.begin(), all.end(), [] (te::Clip* c) { return c->canLoop(); }); };
    return row;
}

PortalRow ClipRows::muted() const
{
    return each (subject).toggle (prefix + ".muted", "Muted", "Silent, but still there, drawn faint",
                                  [] (const te::Clip::Ptr& c) { return c->isMuted(); }, [] (const te::Clip::Ptr& c, bool on) { if (c->isMuted() != on) toggleMuted ({ c.get() }); });
}

juce::String clipMuteName (const juce::Array<te::Clip*>& clips)
{
    const auto silent = ! clips.isEmpty() && std::all_of (clips.begin(), clips.end(), [] (te::Clip* c) { return c->isMuted(); });
    return juce::String (silent ? "Unmute" : "Mute") + (clips.size() > 1 ? " clips" : " clip");
}

PortalRow ClipRows::gain() const
{
    auto row = eachAudio (subject).number (prefix + ".gain", "Gain", "The clip's level, as its handle in the arrangement sets it", { -48.0, 12.0 }, 0.1, 0.0,
                                           [] (const AudioClip& c) { return (double) c->getGainDB(); }, [] (const AudioClip& c, double v) { c->setGainDB ((float) v); });
    row.text = [] (double v) { return juce::String (v, 1) + " dB"; };
    return ifAudio (row, subject);
}

PortalRow ClipRows::transpose() const
{
    auto row = eachAudio (subject).number (prefix + ".transpose", "Transpose", "Moves the pitch in semitones; the length stays", { -mostTranspose, mostTranspose }, 1.0, 0.0,
                                           [] (const AudioClip& c) { return std::round (transposeOf (*c)); },
                                           [] (const AudioClip& c, double v) { setTranspose (*c, std::round (v) + transposeOf (*c) - std::round (transposeOf (*c))); });   // its cents stay
    row.text = [] (double v) { return (v > 0.0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " st"; };
    return ifAudio (row, subject);
}

PortalRow ClipRows::sound() const
{
    return ifAudio (eachAudio (subject).choice (prefix + ".sound", "Sound", "How it's stretched. Melodic keeps notes and voices smooth; Percussive keeps the snap of drums", { "Melodic", "Percussive" },
                                                [] (const AudioClip& c) { return isPercussive (*c) ? 1 : 0; }, [] (const AudioClip& c, int i) { setPercussive (*c, i == 1); }), subject);
}

std::vector<PortalRow> ClipRows::fades() const
{
    const auto all = eachAudio (subject);
    const auto unit = std::make_shared<TimeUnit> (TimeUnit::milliseconds);   // how they read here; both are kept as time
    const auto scaleAt = [&edit = subject.edit] (te::TimePosition t) { return TimeScale { 0.25, tempoAt (edit, t) / 60.0, 1.0 }; };
    std::vector<PortalRow> rows;
    for (const auto in : { true, false })
    {
        const auto place = [in] (const te::AudioClipBase& c) { return in ? c.getPosition().getStart() : c.getPosition().getEnd(); };
        const auto lengthOf = [in] (te::AudioClipBase& c) { return in ? c.getFadeIn() : c.getFadeOut(); };
        const auto valueOf = [unit, scaleAt, place, lengthOf] (te::AudioClipBase& c)
        {
            return TimeValue { lengthOf (c).inSeconds() * 1000.0, TimeUnit::milliseconds }.in (*unit, scaleAt (place (c)));
        };
        const auto setTo = [in, scaleAt, place] (te::AudioClipBase& c, TimeValue v)
        {
            const auto length = te::TimeDuration::fromSeconds (juce::jlimit (0.0, c.getPosition().getLength().inSeconds(), v.in (TimeUnit::milliseconds, scaleAt (place (c))).amount / 1000.0));
            in ? setFadeIn (c, length) : setFadeOut (c, length);
        };
        const auto id = prefix + (in ? ".fadeIn" : ".fadeOut");
        auto length = asNumber (timeRow (id, in ? "Fade in" : "Fade out", in ? "How long it takes to rise from silence; 0 is no fade" : "How long it takes to fall to silence; 0 is no fade",
                                         [all, valueOf, unit] { const auto clips = all.things(); return clips.empty() ? TimeValue { 0.0, *unit } : valueOf (*clips.front()); },
                                         [all, setTo, unit] (TimeValue v)
                                         {
                                             if (v.unit != *unit)   // the unit's button: the same length, read another way
                                                 *unit = v.unit;
                                             else
                                                 for (const auto& c : all.things())
                                                     setTo (*c, v);
                                             all.changed();
                                         },
                                         { { TimeUnit::milliseconds, 0.0, 4000.0 }, { TimeUnit::noteValue, 0.0, 8.0 } },
                                         [all, scaleAt, place] { const auto clips = all.things(); return clips.empty() ? TimeScale() : scaleAt (place (*clips.front())); }, "None"));
        length = all.together (std::move (length), [valueOf] (const AudioClip& c) { return timeToSlider (valueOf (*c)); },
                               [setTo, unit] (const AudioClip& c, double v) { setTo (*c, timeFromSlider (v, *unit)); }, [] (double v) { return std::max (0.0, v); });
        rows.push_back (ifAudio (std::move (length), subject));

        juce::StringArray names;
        for (const auto& shape : fadeShapes())
            names.add (shape.name);
        rows.push_back (when (all.choice (id + "Shape", "Shape", "How the fade runs, from the quickest to rise to the slowest", names,
                                          [in] (const AudioClip& c)
                                          {
                                              const auto type = in ? c->getFadeInType() : c->getFadeOutType();
                                              const auto& shapes = fadeShapes();
                                              return (int) (std::find_if (shapes.begin(), shapes.end(), [type] (const FadeShape& s) { return s.type == type; }) - shapes.begin());
                                          },
                                          [in] (const AudioClip& c, int i)
                                          {
                                              const auto type = fadeShapes()[(size_t) i].type;
                                              in ? c->setFadeInType (type) : c->setFadeOutType (type);
                                          }),
                              [all, lengthOf]
                              {
                                  const auto clips = all.things();
                                  return std::any_of (clips.begin(), clips.end(), [&] (const AudioClip& c) { return lengthOf (*c) > te::TimeDuration(); });
                              }));
    }
    return rows;
}
} // namespace wwd
