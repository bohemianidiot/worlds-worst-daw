#include "NoteAdjustments.h"
#include "engine/Groove.h"
#include "GrooveButton.h"

namespace wwd
{
namespace
{
const juce::String plusMinus = juce::String::fromUTF8 ("\xc2\xb1");

juce::String signedText (double v) { return (v > 0.0 ? "+" : "") + juce::String (juce::roundToInt (v)); }
juce::String percent (double v)    { return juce::String (juce::roundToInt (v)) + "%"; }

/** "Gap 1/64", "Overlap 3/128", "None": 1/128ths reduced. */
juce::String gapText (double v)
{
    auto n = std::abs (juce::roundToInt (v)), d = 128;
    if (n == 0)
        return "None";
    while (n % 2 == 0 && d > 1)
        n /= 2, d /= 2;
    return juce::String (v < 0.0 ? "Gap " : "Overlap ") + juce::String (n) + "/" + juce::String (d);
}
} // namespace

NoteAdjustments::NoteAdjustments (te::Edit& e, Actions& a, ActionScope& s, Host h) : edit (e), actions (a), scope (s), host (std::move (h))
{
    const auto toGrid = [this] (std::vector<Note> some, double amount, bool ends)
    {
        if (amount <= 0.0)
            return some;
        return ends ? quantizedEnds (some, edit.tempoSequence, host.gridStep(), host.songOffset(), amount)
                    : quantized (some, edit.tempoSequence, host.gridStep(), host.songOffset(), amount);
    };
    // Ranges and neutral values (midi-tools.md 9.7; DRAFT). Neutral is "no change". Ids are the named values M13 drives.
    adjustments = {
        { "groove", "Groove",
          { { "notes.adjust.groove.amount", "Amount", 0.0, 100.0, 0.1, 0.0, percent, "How much of the groove's feel plays" },
            { "notes.adjust.groove.velocity", "Velocity", -100.0, 100.0, 0.1, 0.0, percent, "How much of the groove's loud and soft plays" },
            { "notes.adjust.groove.random", "Random", 0.0, 10.0, 0.5, 0.0,
              [] (double v) { return v <= 0.0 ? juce::String ("Off") : plusMinus + juce::String (v, 1) + "%"; }, "A little random timing on every play" } },
          nullptr, {} },
        { "quantize", "Quantize",
          { { "notes.adjust.quantize.starts", "Starts", 0.0, 100.0, 1.0, 0.0, percent, "How far each note's start moves to the grid" },
            { "notes.adjust.quantize.ends", "Ends", 0.0, 100.0, 1.0, 0.0, percent, "How far each note's end moves to the grid" } },
          [toGrid] (const std::vector<Note>& some, const std::vector<double>& v) { return toGrid (toGrid (some, v[0] / 100.0, false), v[1] / 100.0, true); },
          {} },
        { "humanize", "Humanize",
          { { "notes.adjust.humanize.timing", "Timing", 0.0, 200.0, 1.0, 0.0,
              [] (double v) { return plusMinus + juce::String (juce::roundToInt (v)) + "% of a 1/16"; }, "How far each note may move early or late, at random" },
            { "notes.adjust.humanize.velocity", "Velocity", 0.0, 64.0, 1.0, 0.0,
              [] (double v) { return plusMinus + juce::String (juce::roundToInt (v)); }, "How much louder or softer each note may get, at random" } },
          [this] (const std::vector<Note>& some, const std::vector<double>& v) { return humanized (some, v[0] / 100.0, juce::roundToInt (v[1]), seed); },
          {} },
        { "velocity", "Velocity",
          { { "notes.adjust.velocity.add", "Add", -127.0, 127.0, 1.0, 0.0, signedText, "Every note louder or softer by this much" },
            { "notes.adjust.velocity.uniformity", "Uniformity", -100.0, 100.0, 1.0, 0.0, percent,
              "Toward the average: 0% leaves them, 100% makes them all the average, below 0 spreads them apart" } },
          [] (const std::vector<Note>& some, const std::vector<double>& v) { return velocityScaled (some, juce::roundToInt (v[0]), juce::roundToInt (v[1])); },
          {} },
        { "length", "Length",
          { { "notes.adjust.length.legato", "Legato", 0.0, 100.0, 1.0, 0.0, percent, "How far each note reaches toward the next" },
            { "notes.adjust.length.gap", "Gap or overlap", -8.0, 8.0, 1.0, 0.0, gapText, "Legato stops this short of the next note, or overlaps it" } },
          [] (const std::vector<Note>& some, const std::vector<double>& v)
          {
              if (v[0] <= 0.0 && v[1] == 0.0)
                  return some;
              return legato (some, v[1] / 128.0 * 4.0, v[0] > 0.0 ? v[0] / 100.0 : 1.0);   // the gap alone: fully legato with it
          },
          { "notes.fixedLength", "notes.removeOverlaps" } },
    };
    for (const auto& adj : adjustments)
        for (const auto& amt : adj.amounts)
            values[amt.id] = amt.neutral;
}

NoteAdjustments::~NoteAdjustments() = default;

const NoteAdjustments::Adjustment* NoteAdjustments::find (const juce::String& id) const
{
    for (const auto& adj : adjustments)
        if (adj.id == id)
            return &adj;
    return nullptr;
}

std::vector<double> NoteAdjustments::valuesOf (const Adjustment& adj) const
{
    std::vector<double> v;
    for (const auto& amt : adj.amounts)
        v.push_back (values.at (amt.id));
    return v;
}

std::vector<PortalTab> NoteAdjustments::tabs()
{
    std::vector<PortalTab> out;
    for (const auto& adj : adjustments)
    {
        PortalTab tab;
        tab.id = adj.id;
        tab.name = adj.name;
        const auto groove = adj.op == nullptr;
        tab.actsOn = groove ? std::function<juce::String()> ([] { return juce::String ("the clip"); }) : host.actsOn;
        tab.previewing = [this, id = adj.id] { return previewing && active == id; };
        tab.reset = [this, id = adj.id, groove]
        {
            if (groove)
            {
                if (auto* clip = host.clip(); clip != nullptr && ! grooveOf (*clip).isOff())
                {
                    auto g = grooveOf (*clip);
                    g.amount = g.velocity = g.random = 0.0f;
                    edit.getUndoManager().beginNewTransaction();
                    setGroove (*clip, g);
                }
            }
            else if (previewing && active == id)
                discard();
        };
        if (groove)   // the template: the clip's groove, a drop-down
        {
            PortalRow picker;
            picker.id = "notes.adjust.groove.template";
            picker.label = "Template";
            picker.kind = PortalRow::Kind::custom;
            picker.tip = "The clip's groove: swing, or a feel taken from another clip";
            picker.make = [this]
            {
                auto b = std::make_unique<GrooveButton> (host.clip, actions, scope);
                b->listsAmounts = false;
                b->dropDown = true;
                return std::unique_ptr<juce::Component> (std::move (b));
            };
            picker.update = [] (juce::Component& c) { static_cast<GrooveButton&> (c).refresh(); };
            tab.rows.push_back (std::move (picker));
        }
        for (const auto& amt : adj.amounts)
        {
            PortalRow row;
            row.id = amt.id;
            row.label = amt.name;
            row.tip = amt.tip;
            row.kind = PortalRow::Kind::slider;
            row.min = amt.min;
            row.max = amt.max;
            row.step = amt.step;
            row.neutral = amt.neutral;
            row.text = amt.text;
            row.get = [this, id = amt.id] { return values.at (id); };
            row.set = [this, &adj, &amt] (double v) { set (adj, amt, v); };
            if (groove)
            {
                row.dragStarted = [this] { edit.getUndoManager().beginNewTransaction(); };
                row.enabled = [this] { auto* clip = host.clip(); return clip != nullptr && ! grooveOf (*clip).isOff(); };
            }
            tab.rows.push_back (std::move (row));
        }
        if (! adj.buttons.empty())
        {
            PortalRow extras;
            extras.kind = PortalRow::Kind::buttons;
            for (const auto* id : adj.buttons)
                extras.buttons.push_back ({ findAction (id)->name.trimCharactersAtEnd ("."), findAction (id)->description,
                                            [this, id] { leave(); actions.run (id, &scope); }, {} });
            tab.rows.push_back (std::move (extras));
        }
        PortalRow keep;
        keep.kind = PortalRow::Kind::buttons;
        if (groove)
        {
            const auto hasGroove = [this] { auto* clip = host.clip(); return clip != nullptr && ! grooveOf (*clip).isOff(); };
            const auto hasNotes = [this] { auto* clip = host.clip(); return clip != nullptr && clip->getSequence().getNumNotes() > 0; };
            keep.buttons.push_back ({ "Commit", findAction ("notes.commitGroove")->description, [this] { actions.run ("notes.commitGroove", &scope); }, hasGroove });
            keep.buttons.push_back ({ "From this clip", findAction ("notes.extractGroove")->description, [this] { actions.run ("notes.extractGroove", &scope); }, hasNotes });
        }
        else
        {
            const auto showing = [this, id = adj.id] { return previewing && active == id; };
            keep.buttons.push_back ({ "Apply", "Keep the change as one undo step (Enter)", [this] { applyNow(); }, showing });
            keep.buttons.push_back ({ "Discard", "Put the notes back (Esc)", [this] { discard(); }, showing });
        }
        tab.rows.push_back (std::move (keep));
        out.push_back (std::move (tab));
    }
    return out;
}

void NoteAdjustments::setAmount (const juce::String& tab, int index, double value)
{
    if (const auto* adj = find (tab); adj != nullptr && index >= 0 && index < (int) adj->amounts.size())
        set (*adj, adj->amounts[(size_t) index], value);
}

double NoteAdjustments::amount (const juce::String& tab, int index) const
{
    if (const auto* adj = find (tab); adj != nullptr && index >= 0 && index < (int) adj->amounts.size())
        return values.at (adj->amounts[(size_t) index].id);
    return 0.0;
}

void NoteAdjustments::set (const Adjustment& adj, const Amount& amt, double v)
{
    if (previewing && active != adj.id)   // another tab's preview: kept, as anything else done here keeps it
        applyNow();
    values[amt.id] = v;
    moved (adj);
    changed();
}

void NoteAdjustments::moved (const Adjustment& adj)
{
    if (adj.op == nullptr)   // the groove: the clip's setting, live
    {
        auto* clip = host.clip();
        if (clip == nullptr || grooveOf (*clip).isOff())
            return;
        auto g = grooveOf (*clip);
        const auto v = valuesOf (adj);
        g.amount = (float) v[0];
        g.velocity = (float) v[1];
        g.random = (float) v[2];
        if (! (g == grooveOf (*clip)))
            setGroove (*clip, g);
        return;
    }
    if (! previewing)
    {
        base = host.targets();
        if (base.empty())
            return;
        previewing = true;
        active = adj.id;
        seed = juce::Random::getSystemRandom().nextInt64();   // each preview rolls fresh randomness
        host.begin();
    }
    written = adj.op (base, valuesOf (adj));   // before the write: the panel is refreshed by it and must know what it wrote
    host.preview (base, written);
}

void NoteAdjustments::applyNow()
{
    if (! previewing)
        return;
    previewing = false;
    host.keep();
    neutral (active);
    changed();
}

void NoteAdjustments::leave()
{
    if (previewing)   // leaving keeps it (Stephen, 2026-12-17: the notes really change; Ctrl+Z puts them back)
        applyNow();
}

void NoteAdjustments::discard()
{
    if (! previewing)
        return;
    previewing = false;
    host.revert();
    neutral (active);
    changed();
}

void NoteAdjustments::neutral (const juce::String& tab)
{
    base.clear();
    written.clear();
    if (const auto* adj = find (tab))
        for (const auto& amt : adj->amounts)
            values[amt.id] = amt.neutral;
}

void NoteAdjustments::refresh (const std::vector<Note>& notesNow)
{
    if (const auto* groove = find ("groove"))   // the groove's controls read the clip
    {
        auto* clip = host.clip();
        const auto g = clip != nullptr ? grooveOf (*clip) : GrooveSettings();
        values[groove->amounts[0].id] = g.amount;
        values[groove->amounts[1].id] = g.velocity;
        values[groove->amounts[2].id] = g.random;
    }
    // A preview's notes changed from outside (a recording, an undo, another clip): the preview ends where it is.
    const auto unchanged = std::all_of (written.begin(), written.end(), [&] (const Note& w)
    {
        return std::find (notesNow.begin(), notesNow.end(), w) != notesNow.end();
    });
    if (previewing && ! unchanged)
    {
        previewing = false;
        neutral (active);
    }
}
} // namespace wwd
