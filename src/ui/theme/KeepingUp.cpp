#include "KeepingUp.h"

namespace wwd
{
namespace
{
// graphics.md "Keeping up", DRAFT numbers.
constexpr double settling = 3000.0, watched = 3000.0, calm = 60000.0;   // ms
constexpr double frameLimit = 10.0;                  // ms a frame, on average
constexpr double busyLimit = 0.25;                   // of a core, with nothing playing
constexpr float loadLimit = 0.8f;
constexpr int fewest = 10;                           // frames in those three seconds that say anything: one window opening isn't slowness

template <typename Change>
void eachTheme (ResolvedTheme& r, Change change)
{
    change (r.theme);
    for (auto& zone : r.zones)
        change (zone);
}

template <typename Change>
void eachMaterial (Theme& t, Change change)
{
    for (auto& m : t.materials)
        change (m);
    for (auto& [name, m] : t.elementMaterials)
        change (m);
}

std::array<float*, 7> glowsOf (Parts& p)
{
    return { &p.clip.glow, &p.track.mark.glow, &p.meter.glow, &p.playhead.glow, &p.handle.glow, &p.curve.glow, &p.selection.glow };
}

void withoutGlow (Parts& p)
{
    for (auto* glow : glowsOf (p))
        *glow = 0.0f;
    p.floating.darkness = 0.0f;
}

bool glows (Parts p)   // a copy
{
    const auto all = glowsOf (p);
    return std::any_of (all.begin(), all.end(), [] (const float* glow) { return *glow > 0.0f; });
}
} // namespace

void leaveOut (ResolvedTheme& r, EffectsStep step)
{
    if (step >= EffectsStep::still)
        eachTheme (r, [] (Theme& t) { t.background.still = true; });
    if (step >= EffectsStep::plainGlass)
        eachTheme (r, [] (Theme& t) { eachMaterial (t, [] (Material& m) { m.glass.blur = 0.0f; }); });
    if (step >= EffectsStep::flat)
        eachTheme (r, [] (Theme& t)
        {
            eachMaterial (t, [] (Material& m) { m.shadow.reset(); m.glow.reset(); });
            withoutGlow (t.parts);
            for (auto& [name, parts] : t.elementParts)
                withoutGlow (parts);
            t.cables.glow = 0.0f;
            t.post = {};
        });
}

bool leavesOutAny (const ResolvedTheme& r, EffectsStep step)
{
    const auto any = [&] (auto test) { return test (r.theme) || std::any_of (r.zones.begin(), r.zones.end(), test); };
    const auto anyMaterial = [&] (auto test)
    {
        return any ([&] (const Theme& t)
        {
            return std::any_of (t.materials.begin(), t.materials.end(), test)
                   || std::any_of (t.elementMaterials.begin(), t.elementMaterials.end(), [&] (const auto& e) { return test (e.second); });
        });
    };
    switch (step)
    {
        case EffectsStep::full:       return false;
        case EffectsStep::still:      return r.theme.background.kind == Background::Kind::freeform && r.theme.background.motion > 0.0f && ! r.theme.background.lights.empty();
        case EffectsStep::plainGlass: return anyMaterial ([] (const Material& m) { return m.fill.kind == Fill::Kind::glass && m.glass.blur > 0.0f; });
        case EffectsStep::flat:       return any ([] (const Theme& t)
                                             {
                                                 return t.post.any() || t.cables.glow > 0.0f || glows (t.parts)
                                                        || std::any_of (t.elementParts.begin(), t.elementParts.end(), [] (const auto& e) { return glows (e.second); });
                                             })
                                             || anyMaterial ([] (const Material& m) { return m.shadow.has_value() || m.glow.has_value(); });
    }
    return false;
}

void KeepingUp::startAgain()
{
    at = EffectsStep::full;
    reason = Why::none;
    left = {};
    recent.clear();
    startedAt = calmSince = -1.0;
}

bool KeepingUp::down (EffectsStep to, Why why, const std::function<bool (EffectsStep)>& useful)
{
    auto next = std::max (to, at);
    if (next == at && next != EffectsStep::flat)
        next = (EffectsStep) ((int) at + 1);
    while (next > at && ! useful (next))   // a step that changes nothing here is no step
    {
        if (next == EffectsStep::flat)
            return false;
        next = (EffectsStep) ((int) next + 1);
    }
    if (next == at)
        return false;
    ++left[(size_t) at];
    at = next;
    reason = why;
    recent.clear();   // the next step is judged by its own frames
    calmSince = -1.0;
    return true;
}

bool KeepingUp::look (const Measured& m, const std::function<bool (EffectsStep)>& useful)
{
    if (startedAt < 0.0)
        startedAt = m.now;
    if (m.now - startedAt < settling)
    {
        dropouts = m.dropouts;
        return false;
    }
    recent.push_back ({ m.now, m.drawing, m.frames, m.playing });
    while (! recent.empty() && recent.front().now < m.now - watched)
        recent.erase (recent.begin());
    const auto dropped = dropouts >= 0 && m.dropouts > dropouts && m.playing;
    dropouts = m.dropouts;

    // The sound first, and at once: only what moves by itself is worth stopping for it.
    if (at == EffectsStep::full && (dropped || m.audioLoad > loadLimit) && useful (EffectsStep::still))
        return down (EffectsStep::still, dropped ? Why::dropout : Why::audioLoad, useful);

    auto drawing = 0.0;
    auto frames = 0;
    auto slow = true, idle = true;   // all the while: a window opening, or half a second's drag, isn't slowness
    for (size_t i = 1; i < recent.size(); ++i)   // the first covers the time before it
    {
        drawing += recent[i].drawing;
        frames += recent[i].frames;
        slow = slow && recent[i].frames > 0 && recent[i].drawing > frameLimit * recent[i].frames;
        idle = idle && ! recent[i].playing;
    }
    const auto over = recent.back().now - recent.front().now;
    if (over < watched * 0.8)
        return false;
    const auto share = drawing / over;
    const auto stuck = share > 0.5;   // so slow that there are few frames, some half seconds without any
    const auto mean = frames >= fewest || stuck ? drawing / std::max (1, frames) : 0.0;
    if ((slow || stuck) && mean > frameLimit)
        return down (at, Why::slowFrames, useful);
    if (idle && share > busyLimit && frames >= fewest)
        return down (at, Why::busyDrawing, useful);

    if (at == EffectsStep::full)
        return false;
    if (mean > frameLimit / 2 || (! m.playing && share > busyLimit / 2) || m.audioLoad > loadLimit / 2 || dropped)
    {
        calmSince = -1.0;
        return false;
    }
    if (calmSince < 0.0)
        calmSince = m.now;
    if (m.now - calmSince < calm)
        return false;
    auto up = (EffectsStep) ((int) at - 1);
    while (up > EffectsStep::full && ! useful (up))   // over any that would change nothing here
        up = (EffectsStep) ((int) up - 1);
    if (left[(size_t) up] >= 2)   // left twice already: it would only go back and forth
        return false;
    at = up;
    if (at == EffectsStep::full)
        reason = Why::none;
    recent.clear();
    calmSince = -1.0;
    return true;
}

namespace frameTimes
{
namespace { std::pair<double, int> sum; }
void add (double ms)             { sum.first += ms; ++sum.second; }
std::pair<double, int> take()    { return std::exchange (sum, {}); }
}
} // namespace wwd
