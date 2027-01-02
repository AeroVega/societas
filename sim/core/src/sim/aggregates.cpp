#include "societas/sim/aggregates.h"

#include <algorithm>

#include "societas/sim/society.h"

namespace societas {
namespace aggregates {
namespace {

void fit(Aggregates &a, size_t regions) {
    if (a.merged.size() == regions) return;
    a.merged.assign(regions, 0);
    a.awake_until.assign(regions, -1e18);
    a.famine_told.assign(regions, -1e18);
    a.year_dead.assign(regions, 0.0);
}

double km_from_view(const Aggregates &a, const SocietyWorld &world, int region) {
    return angle_between(a.view, world.regions().center(region)) * world.radius_km();
}

// Puts every group of a region that just came back in full back in full,
// and has the trade network worked out again for them.
void unmerge_groups(Society &s, const SocietyWorld &world) {
    bool woke = false;
    for (Group &g : s.groups) {
        if (!g.merged) continue;
        const int32_t r = world.region_of(g.cell);
        if (r >= 0 && s.aggregates.merged[static_cast<size_t>(r)]) continue;
        g.merged = false;
        woke = true;
    }
    if (woke) s.links_years = -1.0;  // the next season links them again
    s.aggregates.any = std::any_of(s.aggregates.merged.begin(), s.aggregates.merged.end(), [](uint8_t m) { return m != 0; });
}

}  // namespace

void set_view(Society &s, const SocietyWorld &world, bool on, const Vec3 &view, double reach_km) {
    Aggregates &a = s.aggregates;
    a.view_set = on;
    a.view = normalize(view);
    a.near_km = near_km_for(reach_km);
    if (!world.ready()) return;
    fit(a, static_cast<size_t>(world.regions().cell_count()));
    if (!a.any) return;
    for (size_t r = 0; r < a.merged.size(); ++r)
        if (a.merged[r] && (!on || km_from_view(a, world, static_cast<int>(r)) <= a.near_km)) a.merged[r] = 0;
    unmerge_groups(s, world);
}

bool wakes(int32_t record_kind) {
    switch (static_cast<RecordKind>(record_kind)) {
        case RecordKind::Upheaval:
        case RecordKind::War:
        case RecordKind::Intervention:
        case RecordKind::River:
        case RecordKind::Ground:
            return true;
        default:
            return false;
    }
}

void wake(Society &s, const SocietyWorld &world, const Vec3 &where, double now) {
    if (!world.ready()) return;
    Aggregates &a = s.aggregates;
    fit(a, static_cast<size_t>(world.regions().cell_count()));
    const int cell = world.grid().cell_at(normalize(where));
    const int32_t r = cell >= 0 ? world.region_of(cell) : -1;
    if (r < 0) return;
    a.awake_until[static_cast<size_t>(r)] = std::max(a.awake_until[static_cast<size_t>(r)], now + kWakeYears);
    if (!a.merged[static_cast<size_t>(r)]) return;
    a.merged[static_cast<size_t>(r)] = 0;
    unmerge_groups(s, world);
}

bool update(Society &s, const SocietyWorld &world, double now) {
    Aggregates &a = s.aggregates;
    if (!a.view_set || !world.ready() || s.dawn.on()) {
        a.events.clear();
        if (!a.any) return false;
        std::fill(a.merged.begin(), a.merged.end(), 0);
        unmerge_groups(s, world);
        return true;
    }
    const size_t regions = static_cast<size_t>(world.regions().cell_count());
    fit(a, regions);
    for (const Vec3 &where : a.events) wake(s, world, where, now);
    a.events.clear();
    // A region holding a place the season's designed play follows (the
    // Flame's family, a shared fire, a reserve charter) stays in full.
    std::vector<uint8_t> held(regions, 0);
    auto hold = [&](int32_t group_id) {
        if (const Group *g = s.group(group_id)) {
            const int32_t r = world.region_of(g->cell);
            if (r >= 0) held[static_cast<size_t>(r)] = 1;
        }
    };
    if (s.flame.active())
        for (const Flame::Branch &b : s.flame.branches) hold(b.id);
    for (const int32_t id : s.shared_fire.homes) hold(id);
    for (const auto &charter : s.reserve_charters)
        for (const int32_t id : charter.members) hold(id);
    // Every region decides, with villages or not (land far from the view is
    // out of the player's reach, and a village founded there starts as one
    // of an aggregate's).
    for (size_t r = 0; r < regions; ++r) {
        uint8_t &m = a.merged[r];
        const double km = km_from_view(a, world, static_cast<int>(r));
        if (held[r] || now < a.awake_until[r] || km <= a.near_km) m = 0;
        else if (km > a.near_km + kEdgeKm) m = 1;
    }
    bool changed = false;
    for (Group &g : s.groups) {
        const int32_t r = world.region_of(g.cell);
        const bool m = r >= 0 && a.merged[static_cast<size_t>(r)] != 0;
        changed = changed || g.merged != m;
        g.merged = m;
    }
    a.any = std::any_of(a.merged.begin(), a.merged.end(), [](uint8_t m) { return m != 0; });
    if (changed) s.links_years = -1.0;  // the trade network is worked out again, with and without them
    return changed;
}

bool merged_at(const Society &s, const SocietyWorld &world, const Vec3 &where) {
    const Aggregates &a = s.aggregates;
    if (!a.any || !world.ready()) return false;
    const int cell = world.grid().cell_at(normalize(where));
    const int32_t r = cell >= 0 ? world.region_of(cell) : -1;
    return r >= 0 && static_cast<size_t>(r) < a.merged.size() && a.merged[static_cast<size_t>(r)] != 0;
}

}  // namespace aggregates
}  // namespace societas
