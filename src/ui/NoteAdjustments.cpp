#include "NoteAdjustments.h"
#include "engine/AudioEngine.h"

namespace wwd
{
namespace
{
const juce::String prefix = "notes.adjust.";
constexpr const char* storedAs = "notes.adjust";      // the options, in app settings
} // namespace

NoteAdjustments::NoteAdjustments (te::Edit& e, Actions& a, ActionScope& s, Host h, AppPropertyStorage* app)
    : edit (e), actions (a), scope (s), host (std::move (h)), storage (app)
{
    describe();
    for (const auto& [id, v] : stored (storage))
        if (values.count (id) > 0)
            values[id] = v;
}

NoteAdjustments::~NoteAdjustments() = default;

std::vector<PortalTab> NoteAdjustments::tabs()
{
    std::vector<PortalTab> out;
    for (const auto& adj : adjustments)
    {
        PortalTab tab;
        tab.id = adj.id;
        tab.name = adj.name;
        tab.rows = adj.rows;
        const auto groove = adj.op == nullptr;
        tab.actsOn = groove ? std::function<juce::String()> ([] { return juce::String ("the clip"); }) : host.actsOn;
        tab.previewing = [this, id = adj.id] { return previewing && active == id; };
        tab.reset = [this, id = adj.id] { reset (id); };
        tab.presetValues = [this, &adj]
        {
            Values kept;
            for (const auto* names : { &adj.amounts, &adj.options })
                for (const auto& name : *names)
                    kept[name] = values.at (name);
            return kept;
        };
        tab.applyPreset = [this, &adj, groove] (const Values& preset)
        {
            // Only what this tab has; a length saved without its unit (a preset from before 9.13) meant something else.
            Values to;
            for (const auto* names : { &adj.amounts, &adj.options })
                for (const auto& name : *names)
                    if (preset.count (name) > 0 && (values.count (name + ".unit") == 0 || preset.count (name + ".unit") > 0))
                        to[name] = preset.at (name);
            if (groove)
                edit.getUndoManager().beginNewTransaction();
            set (adj.id, to);
        };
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

const NoteAdjustments::Adjustment* NoteAdjustments::find (const juce::String& id) const
{
    for (const auto& adj : adjustments)
        if (adj.id == id)
            return &adj;
    return nullptr;
}

void NoteAdjustments::setValue (const juce::String& tab, const juce::String& name, double v) { set (tab, { { prefix + tab + "." + name, v } }); }
double NoteAdjustments::value (const juce::String& tab, const juce::String& name) const     { return values.at (prefix + tab + "." + name); }

void NoteAdjustments::set (const juce::String& tab, const Values& to)
{
    const auto* adj = find (tab);
    if (adj == nullptr)
        return;
    if (previewing && active != tab)   // another tab's preview: kept, as anything else done here keeps it
        applyNow();
    auto optionsChanged = false;
    for (const auto& [id, v] : to)
    {
        values[id] = v;
        optionsChanged = optionsChanged || adj->options.contains (id);
    }
    if (optionsChanged)
        store();
    moved (*adj);
    changed();
}

void NoteAdjustments::store() const
{
    if (storage == nullptr)
        return;
    const juce::var all (new juce::DynamicObject());
    for (const auto& adj : adjustments)
        for (const auto& id : adj.options)
            if (! juce::exactlyEqual (values.at (id), defaults.at (id)))
                all.getDynamicObject()->setProperty (id, values.at (id));
    storage->setPortalState (storedAs, juce::JSON::toString (all, true));
}

NoteAdjustments::Values NoteAdjustments::stored (AppPropertyStorage* storage)
{
    Values v;
    if (storage != nullptr)
        if (const auto all = juce::JSON::parse (storage->getPortalState (storedAs)); auto* o = all.getDynamicObject())
            for (const auto& p : o->getProperties())
                if (p.value.isDouble() || p.value.isInt() || p.value.isInt64())
                    v[p.name.toString()] = (double) p.value;
    return v;
}

void NoteAdjustments::readGroove()
{
    auto* clip = host.clip();
    const auto g = clip != nullptr ? grooveOf (*clip) : GrooveSettings();
    values[prefix + "groove.amount"] = g.amount;
    values[prefix + "groove.velocity"] = g.velocity;
    values[prefix + "groove.random"] = g.random.amount;
    if (! g.isOff())
        values[prefix + "groove.random.unit"] = (double) g.random.unit;
    values[prefix + "groove.base"] = (double) (std::find (grooveBases.begin(), grooveBases.end(), g.base) - grooveBases.begin());
}

void NoteAdjustments::writeGroove()
{
    auto* clip = host.clip();
    if (clip == nullptr || grooveOf (*clip).isOff())
        return;
    auto g = grooveOf (*clip);
    g.amount = (float) num ("groove.amount");
    g.velocity = (float) num ("groove.velocity");
    g.random = time ("groove.random");
    g.base = grooveBases[(size_t) juce::jlimit (0, (int) grooveBases.size() - 1, whole ("groove.base"))];
    if (! (g == grooveOf (*clip)))
        setGroove (*clip, g);
}

void NoteAdjustments::moved (const Adjustment& adj)
{
    if (adj.op == nullptr)   // the groove: the clip's setting, live
        return writeGroove();
    if (! previewing)
    {
        // Options alone change nothing yet (Q and the next preview use them).
        if (std::all_of (adj.amounts.begin(), adj.amounts.end(), [this] (auto& id) { return juce::exactlyEqual (values.at (id), defaults.at (id)); }))
            return;
        base = host.targets();
        if (base.empty())
            return;
        previewing = true;
        active = adj.id;
        auto* clip = host.clip();
        baseGroove = clip != nullptr ? grooveOf (*clip) : GrooveSettings();
        seed = juce::Random::getSystemRandom().nextInt64();   // each preview rolls fresh randomness
        host.begin();
    }
    written = adj.op (base);   // before the write: the panel is refreshed by it and must know what it wrote
    host.preview (base, written);
    if (auto* clip = host.clip(); clip != nullptr && adj.id == "quantize")   // Groove on top, off: the clip's groove goes too
        if (const auto to = quantizeOptions().takesGrooveOff() ? GrooveSettings() : baseGroove; ! (grooveOf (*clip) == to))
            setGroove (*clip, to);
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
        for (const auto& id : adj->amounts)
            values[id] = defaults.at (id);
}

void NoteAdjustments::reset (const juce::String& tab)
{
    const auto* adj = find (tab);
    if (adj == nullptr)
        return;
    if (previewing && active == tab)
        discard();
    if (adj->op == nullptr)
        edit.getUndoManager().beginNewTransaction();
    Values to;
    for (const auto* names : { &adj->amounts, &adj->options })
        for (const auto& id : *names)
            to[id] = defaults.at (id);
    set (tab, to);
}

void NoteAdjustments::refresh (const std::vector<Note>& notesNow)
{
    readGroove();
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
