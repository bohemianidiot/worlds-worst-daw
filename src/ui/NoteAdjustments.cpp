#include "NoteAdjustments.h"
#include "engine/AudioEngine.h"

namespace wwd
{
namespace
{
constexpr const char* storedAs = "notes.adjust";      // the options, in app settings

/** Humanize as it was saved before 9.17: *Lean* is now which way its timing goes. */
LayerValues withoutLean (LayerValues v)
{
    if (const auto it = v.find ("lean"); it != v.end())
    {
        v["timing.less"] = it->second > 0.0 ? 0.0 : 1.0;
        v["timing.more"] = it->second < 0.0 ? 0.0 : 1.0;
        v.erase (it);
    }
    return v;
}

/** A kind's values out of ones under full names. */
LayerValues valuesOf (const juce::String& kind, const std::map<juce::String, double>& all)
{
    LayerValues out;
    const auto start = adjustPrefix + kind + ".";
    for (const auto& [name, v] : all)
        if (name.startsWith (start))
            out[name.substring (start.length())] = v;
    return kind == "humanize" ? withoutLean (std::move (out)) : out;
}
} // namespace

NoteAdjustments::NoteAdjustments (te::Edit& e, Actions& a, ActionScope& s, Host h, AppPropertyStorage* app)
    : edit (e), actions (a), scope (s), host (std::move (h)), storage (app), lastUsed (stored (app))
{
    for (const auto& [id, name] : std::initializer_list<std::pair<const char*, const char*>> {
             { "quantize", "Quantize" }, { "velocity", "Velocity" }, { "groove", "Groove" }, { "humanize", "Humanize" },
             { "length", "Length" }, { "transpose", "Transpose" }, { "reverse", "Reverse" }, { "mirror", "Mirror" } })
    {
        kinds.push_back ({ id, name, {}, {}, {} });
        rowsOf (id, id);   // names its controls
        resting.push_back ({ newTabId (id), id });
        rest (resting.back());
    }
    listed = listing();
}

NoteAdjustments::~NoteAdjustments() = default;

//======================================================================================================================
// The tabs

std::vector<PortalTab> NoteAdjustments::tabs()
{
    std::vector<PortalTab> out;
    for (const auto* list : { &placed, &resting })
        for (const auto& tab : *list)
            out.push_back (describe (tab));
    return out;
}

PortalTab NoteAdjustments::describe (const Tab& t)
{
    const auto& kind = kindOf (t.kind);
    const auto id = t.id;
    PortalTab tab;
    tab.id = id;
    tab.kind = t.kind;
    tab.name = kind.name;
    tab.rows = rowsOf (t.kind, id);
    tab.actsOn = kind.isGroove() ? std::function<juce::String()> ([] { return juce::String ("the clip"); }) : host.actsOn;
    tab.reset = [this, id] { reset (id); };
    tab.presetValues = [this, id]
    {
        std::map<juce::String, double> kept;
        if (const auto* now = find (id))
            for (const auto& [name, v] : now->values)
                kept[adjustPrefix + now->kind + "." + name] = v;
        return kept;
    };
    tab.applyPreset = [this, id, &kind] (const std::map<juce::String, double>& preset)
    {
        // Only what this kind has; a length saved without its unit (a preset from before 9.13) meant something else.
        LayerValues to;
        for (const auto& [name, v] : valuesOf (kind.id, preset))
            if (kind.defaults.count (name) > 0 && (kind.defaults.count (name + ".unit") == 0 || preset.count (adjustPrefix + kind.id + "." + name + ".unit") > 0))
                to[name] = v;
        startStep();
        set (id, to);
        dragEnds();
    };
    if (t.layer == 0)
    {
        tab.covered = isCovered (t.kind);
        tab.another = [this, k = t.kind] { again.addIfNotAlreadyThere (k); listAnew(); };
        if (again.contains (t.kind))
            tab.remove = [this, k = t.kind] { again.removeString (k); listAnew(); };
        return tab;
    }
    tab.placed = true;
    tab.actsOn = [this, id]
    {
        const auto n = (int) notesOf (id).size();
        auto* clip = host.clip();
        return clip != nullptr && n == clip->getSequence().getNumNotes() ? juce::String ("whole clip") : n == 1 ? juce::String ("1 note") : juce::String (n) + " notes";
    };
    tab.isOn = [this, id] { const auto* now = find (id); return now == nullptr || now->on; };
    tab.setOn = [this, id] (bool on) { startStep(); changeLayerOf (id, [on] (NoteLayer& l) { l.on = on; }); dragEnds(); };
    tab.pointedAt = [this, id] (bool at) { host.light (at ? notesOf (id) : std::set<NoteId>()); };
    tab.remove = [this, id]
    {
        auto* now = find (id);
        if (auto* clip = host.clip(); clip != nullptr && now != nullptr)
        {
            startStep();
            removeLayer (*clip, now->layer);
            host.notesChanged();
            dragEnds();
        }
    };
    const auto permanent = [this, id]
    {
        const auto* now = find (id);
        if (auto* clip = host.clip(); clip != nullptr && now != nullptr)
        {
            startStep();
            makePermanent (*clip, now->layer, host.pass());
            host.notesChanged();
            dragEnds();
        }
    };
    const auto alone = [this, id]
    {
        const auto* now = find (id);
        auto* clip = host.clip();
        return clip == nullptr || now == nullptr || standsOn (*clip, now->layer).size() < 2;
    };
    tab.menu.push_back ({ "Act on the selected notes", {}, [this, id]
    {
        const auto* now = find (id);
        if (auto* clip = host.clip(); clip != nullptr && now != nullptr)
        {
            std::set<NoteId> notes;
            for (const auto& n : host.targets())
                notes.insert (n.id);
            startStep();
            setLayerNotes (*clip, now->layer, notes);
            host.notesChanged();
            dragEnds();
        }
    } });
    tab.menu.push_back ({ "Make permanent", {}, permanent, {}, alone });
    tab.menu.push_back ({ "Make this and those above permanent", {}, permanent, {}, [alone] { return ! alone(); } });   // it stands on them
    return tab;
}

const NoteAdjustments::Kind& NoteAdjustments::kindOf (const juce::String& id) const
{
    return *std::find_if (kinds.begin(), kinds.end(), [&id] (auto& k) { return k.id == id; });
}

const NoteAdjustments::Tab* NoteAdjustments::find (const juce::String& tab) const
{
    for (const auto* list : { &placed, &resting })
        for (const auto& t : *list)
            if (t.id == tab || t.kind == tab)
                return &t;
    return nullptr;
}

NoteAdjustments::Tab& NoteAdjustments::restingOf (const juce::String& kind)
{
    return *std::find_if (resting.begin(), resting.end(), [&kind] (auto& t) { return t.kind == kind; });
}

juce::String NoteAdjustments::placedTab (const juce::String& kind) const
{
    const auto it = std::find_if (placed.begin(), placed.end(), [&kind] (auto& t) { return t.kind == kind; });
    return it != placed.end() ? it->id : juce::String();
}

bool NoteAdjustments::isCovered (const juce::String& kind) const { return placedTab (kind).isNotEmpty() && ! again.contains (kind); }

bool NoteAdjustments::isNeutral (const Tab& t) const
{
    const auto& kind = kindOf (t.kind);
    return t.drives.empty() && std::all_of (kind.amounts.begin(), kind.amounts.end(), [&] (auto& name) { return juce::exactlyEqual (t.values.at (name), kind.defaults.at (name)); });
}

std::set<NoteId> NoteAdjustments::notesOf (const juce::String& tab) const
{
    const auto* t = find (tab);
    auto* clip = host.clip();
    return clip != nullptr && t != nullptr && t->layer != 0 ? notesIn (*clip, t->layer) : std::set<NoteId>();
}

juce::StringArray NoteAdjustments::listing() const
{
    juce::StringArray out;
    const auto sources = [this] (const Tab& t)   // a row each, by name and colour
    {
        juce::String all;
        for (const auto& d : t.drives)
            if (const auto source = findSource (edit, d.source))
                all << " " << d.amount << ":" << d.source << ":" << source.colour() << ":" << source.name();
        return all;
    };
    for (const auto& t : placed)
        out.add (t.id + sources (t));
    for (const auto& t : resting)
        out.add (t.id + (isCovered (t.kind) ? " covered" : again.contains (t.kind) ? " again" : "") + sources (t));
    return out;
}

void NoteAdjustments::listAnew()
{
    if (dragging)   // the one being dragged keeps its place until the drag ends
        return;
    auto now = listing();
    if (now == listed)
        return;
    listed = std::move (now);
    host.light ({});
    if (onTabsChanged)
        onTabsChanged();
}

void NoteAdjustments::refresh()
{
    readGroove();
    auto* clip = host.clip();
    if (const auto id = clip != nullptr ? clip->itemID : te::EditItemID(); id != clipShown)
    {
        clipShown = id;
        tabOfLayer.clear();
        again.clear();
    }
    placed.clear();
    const auto chosen = host.selection();
    for (const auto& l : clip != nullptr ? layersOf (*clip) : std::vector<NoteLayer>())
    {
        if (std::none_of (kinds.begin(), kinds.end(), [&l] (auto& k) { return k.id == l.kind; }))   // a newer version's
            continue;
        if (! chosen.empty())
            if (const auto its = notesIn (*clip, l.id); std::none_of (chosen.begin(), chosen.end(), [&its] (NoteId n) { return its.contains (n); }))
                continue;
        auto& name = tabOfLayer[l.id];
        if (name.isEmpty())
            name = newTabId (l.kind);
        Tab t { name, l.kind, l.id, l.on, l.values, l.drives };
        for (const auto& [control, v] : kindOf (l.kind).defaults)   // a control newer than the song
            t.values.emplace (control, v);
        placed.push_back (std::move (t));
    }
    listAnew();
}

//======================================================================================================================
// Changing one

void NoteAdjustments::startStep()
{
    dragging = true;
    edit.getUndoManager().beginNewTransaction();
}

void NoteAdjustments::dragEnds()
{
    dragging = false;
    listAnew();
}

void NoteAdjustments::setValue (const juce::String& tab, const juce::String& name, double v)
{
    startStep();
    set (tab, { { name, v } });
    dragEnds();
}

double NoteAdjustments::value (const juce::String& tab, const juce::String& name) const { return valueOf (valuesOfTab (tab), name); }

const LayerValues& NoteAdjustments::valuesOfTab (const juce::String& tab) const
{
    static const LayerValues none;
    const auto* t = find (tab);
    return t != nullptr ? t->values : none;
}

const std::vector<NoteDrive>& NoteAdjustments::drivesOf (const juce::String& tab) const
{
    static const std::vector<NoteDrive> none;
    const auto* t = find (tab);
    return t != nullptr ? t->drives : none;
}

void NoteAdjustments::rest (Tab& t)
{
    t.drives.clear();
    t.values = kindOf (t.kind).defaults;
    for (const auto& [name, v] : lastUsed[t.kind])
        if (t.values.count (name) > 0)
            t.values[name] = v;
}

void NoteAdjustments::set (const juce::String& id, const LayerValues& to)
{
    auto* tab = find (id);
    if (tab == nullptr)
        return;
    const auto& kind = kindOf (tab->kind);
    auto optionsChanged = false;
    for (const auto& [name, v] : to)
    {
        tab->values[name] = v;
        if (kind.options.contains (name))
        {
            lastUsed[kind.id][name] = v;
            optionsChanged = true;
        }
    }
    if (optionsChanged)
    {
        store();
        if (tab->layer != 0)
            rest (restingOf (kind.id));
    }
    if (kind.isGroove())
        writeGroove();
    else if (tab->layer != 0)
        changeLayerOf (id, [this, values = tab->values] (NoteLayer& l) { l.values = values; l.gridStep = host.place().gridStep; });
    else if (! isNeutral (*tab))
        placeOnNotes (*tab);
    changed();
}

void NoteAdjustments::placeOnNotes (Tab& tab)
{
    auto* clip = host.clip();
    if (clip == nullptr)
        return;
    const auto kind = tab.kind;
    std::set<NoteId> notes;
    for (const auto& n : host.targets())
        notes.insert (n.id);
    if (! notes.empty())
    {
        NoteLayer l;
        l.kind = kind;
        l.values = tab.values;
        l.drives = tab.drives;
        l.seed = juce::Random::getSystemRandom().nextInt64();
        l.gridStep = host.place().gridStep;
        tabOfLayer[addLayer (*clip, l, notes)] = tab.id;   // the tab goes on as the layer's, and another rests
        again.removeString (kind);
        tab.id = newTabId (kind);
        tab.drives.clear();
        host.notesChanged();
    }
    rest (restingOf (kind));   // also with no notes to go on: it never holds an amount it isn't giving
}

void NoteAdjustments::setDrive (const juce::String& id, const juce::String& amount, const juce::String& source, std::optional<float> by)
{
    auto* tab = find (id);
    auto* clip = host.clip();
    if (tab == nullptr || clip == nullptr)
        return;
    wwd::setDrive (tab->drives, source, amount, by);
    if (tab->layer == 0 && tab->kind != "groove")
    {
        if (! isNeutral (*tab))
            placeOnNotes (*tab);
    }
    else
    {
        wwd::setDrive (*clip, tab->layer, source, amount, by);
        host.notesChanged();
    }
    changed();
}

void NoteAdjustments::changeLayerOf (const juce::String& id, const std::function<void (NoteLayer&)>& change)
{
    const auto* tab = find (id);
    auto* clip = host.clip();
    if (clip == nullptr || tab == nullptr)
        return;
    for (auto l : layersOf (*clip))
        if (l.id == tab->layer)
        {
            change (l);
            changeLayer (*clip, l);
            return host.notesChanged();
        }
}

void NoteAdjustments::newRoll (const juce::String& tab)
{
    startStep();
    changeLayerOf (tab, [] (NoteLayer& l) { l.seed = juce::Random::getSystemRandom().nextInt64(); });
    dragEnds();
}

void NoteAdjustments::reset (const juce::String& id)
{
    const auto* found = find (id);
    if (found == nullptr)
        return;
    const auto tab = *found;
    startStep();
    lastUsed.erase (tab.kind);
    store();
    auto& next = restingOf (tab.kind);
    rest (next);
    if (tab.kind == "groove")
    {
        writeGroove();
        if (auto* clip = host.clip())
            setGrooveDrives (*clip, {});
    }
    if (auto* clip = host.clip(); clip != nullptr && tab.layer != 0)
    {
        next.id = tab.id;
        tabOfLayer.erase (tab.layer);
        removeLayer (*clip, tab.layer);
        host.notesChanged();
        if (placedTab (tab.kind).isNotEmpty())   // beside another of its kind it still shows
            again.addIfNotAlreadyThere (tab.kind);
    }
    dragEnds();
    changed();
}

void NoteAdjustments::move (const juce::String& id, const juce::String& before)
{
    const auto *tab = find (id), *next = before.isNotEmpty() ? find (before) : nullptr;
    auto* clip = host.clip();
    if (clip == nullptr || tab == nullptr || tab->layer == 0)
        return;
    startStep();
    moveLayer (*clip, tab->layer, next != nullptr ? next->layer : 0);
    host.notesChanged();
    dragEnds();
}

//======================================================================================================================
// Groove, and what's saved for you

void NoteAdjustments::readGroove()
{
    auto* clip = host.clip();
    const auto g = clip != nullptr ? grooveOf (*clip) : GrooveSettings();
    restingOf ("groove").drives = clip != nullptr ? grooveDrivesOf (*clip) : std::vector<NoteDrive>();
    auto& values = restingOf ("groove").values;
    values["amount"] = g.amount;
    values["velocity"] = g.velocity;
    values["random"] = g.random.amount;
    if (! g.isOff())
        values["random.unit"] = (double) g.random.unit;
    values["base"] = (double) (std::find (grooveBases.begin(), grooveBases.end(), g.base) - grooveBases.begin());
}

void NoteAdjustments::writeGroove()
{
    auto* clip = host.clip();
    if (clip == nullptr || grooveOf (*clip).isOff())
        return;
    const auto& values = restingOf ("groove").values;
    auto g = grooveOf (*clip);
    g.amount = (float) valueOf (values, "amount");
    g.velocity = (float) valueOf (values, "velocity");
    g.random = timeOf (values, "random");
    g.base = grooveBases[(size_t) juce::jlimit (0, (int) grooveBases.size() - 1, juce::roundToInt (valueOf (values, "base")))];
    if (! (g == grooveOf (*clip)))
        setGroove (*clip, g);
}

void NoteAdjustments::store() const
{
    if (storage == nullptr)
        return;
    const juce::var all (new juce::DynamicObject());
    for (const auto& kind : kinds)
        if (const auto used = lastUsed.find (kind.id); used != lastUsed.end())
            for (const auto& name : kind.options)
                if (const auto v = used->second.find (name); v != used->second.end() && ! juce::exactlyEqual (v->second, kind.defaults.at (name)))
                    all.getDynamicObject()->setProperty (adjustPrefix + kind.id + "." + name, v->second);
    storage->setPortalState (storedAs, juce::JSON::toString (all, true));
}

std::map<juce::String, LayerValues> NoteAdjustments::stored (AppPropertyStorage* storage)
{
    std::map<juce::String, double> all;
    if (storage != nullptr)
        if (const auto saved = juce::JSON::parse (storage->getPortalState (storedAs)); auto* o = saved.getDynamicObject())
            for (const auto& p : o->getProperties())
                if (p.value.isDouble() || p.value.isInt() || p.value.isInt64())
                    all[p.name.toString()] = (double) p.value;
    std::map<juce::String, LayerValues> out;
    for (const auto& [name, v] : all)
    {
        const auto kind = name.fromFirstOccurrenceOf (adjustPrefix, false, false).upToFirstOccurrenceOf (".", false, false);
        if (out.count (kind) == 0)
            out[kind] = valuesOf (kind, all);
    }
    return out;
}

namespace
{
LayerValues usedOf (const std::map<juce::String, LayerValues>& all, const juce::String& kind)
{
    const auto it = all.find (kind);
    return it != all.end() ? it->second : LayerValues();
}
} // namespace

QuantizeOptions NoteAdjustments::quantizeOptions() const                         { return quantizeFrom (usedOf (lastUsed, "quantize")); }
QuantizeOptions NoteAdjustments::quantizeOptions (AppPropertyStorage* storage)  { return quantizeFrom (usedOf (stored (storage), "quantize")); }
HumanizeOptions NoteAdjustments::humanizeOptions() const                         { return humanizeFrom (usedOf (lastUsed, "humanize")); }
GrooveTake NoteAdjustments::grooveTake() const { return (GrooveTake) juce::jlimit (0, 2, juce::roundToInt (valueOf (usedOf (lastUsed, "groove"), "take"))); }
} // namespace wwd
