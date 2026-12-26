// The legendary beasts (sim/legends.h) as the view reads them. Only what stands near a place is given:
// nothing here tells a script, or a player, what else the planet holds. `beasts_everywhere` is the
// developer's, for finding what `place_beast` set down.
#include "sim_core.h"

#include <algorithm>
#include <cmath>

#include "societas/sim/legends.h"

using namespace godot;
using namespace societas_bindings;
namespace core = societas;
namespace legends = societas::legends;

namespace {

String text(const std::string &s) { return String::utf8(s.c_str()); }

Dictionary beast_row(const core::Snapshot &s, const legends::Population &p, const legends::Beast &b, const legends::Whereabouts &w) {
    const legends::KindRules &r = legends::rules(p.kind);
    // A young one is a quarter of its parents' length, and grows fast at first.
    const double grown = std::pow(std::clamp((s.era_years - b.born_years) / r.mature_years, 0.02, 1.0), 0.45);
    Dictionary d;
    d["id"] = (static_cast<int64_t>(p.id) << 32) | static_cast<int64_t>(b.id);
    d["kind"] = String(r.id);
    d["at"] = to_godot(w.at);
    d["cell"] = b.cell;
    d["length_m"] = r.length_m * p.scale * grown;
    d["size"] = p.scale * grown;
    d["met"] = w.met;
    d["prey"] = b.prey >= 0 && b.nights > 0 && b.lost == 0 ? b.prey : -1;  // the group a gloamstrider is hunting
    return d;
}

}  // namespace

Array SimCore::beasts_near(const Vector3 &direction, double within_km) const {
    Array out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid || s.society.legends.populations.empty() || !pointing(direction)) return out;
    const core::Vec3 here = core::normalize(to_core(direction));
    const double near = std::cos(std::min(within_km / s.params.radius_km, 3.1));
    // No place an animal is looked for lies farther than this from its cell.
    const double loose = std::cos(std::min((within_km + 420.0) / s.params.radius_km, 3.1));
    for (const legends::Population &p : s.society.legends.populations) {
        if (!p.living()) continue;
        for (const legends::Beast &b : p.beasts) {
            if (b.cell < 0 || b.cell >= s.grid->cell_count() || core::dot(here, s.grid->center(b.cell)) < loose) continue;
            const legends::Whereabouts w = legends::whereabouts(s.society, *s.grid, s.params.radius_km, p, b, s.era_years);
            if (core::dot(here, w.at) >= near) out.append(beast_row(s, p, b, w));
        }
    }
    return out;
}

// What they left where people met them, and bones people have found: {kind, at, years (since), what, key}.
Array SimCore::beast_traces_near(const Vector3 &direction, double within_km) const {
    Array out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid || s.society.legends.quiet() || !pointing(direction)) return out;
    const core::Vec3 here = core::normalize(to_core(direction));
    const double near = std::cos(std::min(within_km / s.params.radius_km, 3.1));
    for (const legends::Sighting &e : s.society.legends.sightings) {
        const double since = s.era_years - e.years;
        if (since < 0.0 || since > 1.0 || (e.what != legends::Happening::Sign && e.what != legends::Happening::Sighting && e.what != legends::Happening::Harm)) continue;
        const core::Vec3 at = legends::met_at(s.society, *s.grid, s.params.radius_km, e);
        if (core::dot(here, at) < near) continue;
        Dictionary d;
        d["what"] = "trace";
        d["kind"] = String(legends::rules(e.kind).id);
        d["at"] = to_godot(at);
        d["years"] = since;
        d["key"] = static_cast<int64_t>((static_cast<uint64_t>(static_cast<uint32_t>(e.beast)) << 32) ^ static_cast<uint64_t>(std::llround(e.years * 64.0)));
        out.append(d);
    }
    for (const legends::Remains &m : s.society.legends.remains) {
        if (m.found_by < 0 || m.cell < 0 || m.cell >= s.grid->cell_count()) continue;
        legends::Beast b;
        b.id = m.kind * 131 + 7;
        const core::Vec3 at = legends::site(*s.grid, b, m.cell);
        if (core::dot(here, at) < near) continue;
        Dictionary d;
        d["what"] = "bones";
        d["kind"] = String(legends::rules(m.kind).id);
        d["at"] = to_godot(at);
        d["years"] = m.ago_myr > 0.0f ? 1e6 : s.era_years - m.years;
        d["key"] = -1 - static_cast<int64_t>(m.cell) * 8 - m.kind;
        out.append(d);
    }
    return out;
}

Array SimCore::beasts_everywhere() const {
    Array out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid) return out;
    for (const legends::Population &p : s.society.legends.populations)
        for (const legends::Beast &b : p.beasts)
            if (b.cell >= 0 && b.cell < s.grid->cell_count())
                out.append(beast_row(s, p, b, legends::whereabouts(s.society, *s.grid, s.params.radius_km, p, b, s.era_years)));
    return out;
}

void SimCore::place_beast(const String &kind, const Vector3 &direction) {
    const int k = legends::kind_of(std::string(kind.utf8().get_data()));
    if (k >= 0 && pointing(direction)) runner_->push(core::Command::place_beast(k, core::normalize(to_core(direction))));
}

void SimCore::keep_clear(const PackedVector3Array &centres, const PackedFloat64Array &radii_km) {
    auto next = std::make_shared<std::vector<std::pair<Vector3, float>>>();
    const double km = current_snapshot()->params.radius_km;
    for (int64_t i = 0; i < std::min<int64_t>(centres.size(), radii_km.size()) && km > 0.0; ++i)
        if (pointing(centres[i])) next->emplace_back(centres[i].normalized(), static_cast<float>(radii_km[i] / km));
    std::lock_guard<std::mutex> lock(spatial_mu_);
    kept_clear_ = std::move(next);
}

// Each kind's name and what it needs, for the developer panel: [{id, name, length_m, sea}].
Array SimCore::beast_kinds() {
    Array out;
    for (int k = 0; k < legends::kKinds; ++k) {
        const legends::KindRules &r = legends::rules(k);
        Dictionary d;
        d["id"] = String(r.id);
        d["name"] = text(r.name);
        d["length_m"] = r.length_m;
        d["sea"] = r.sea;
        out.append(d);
    }
    return out;
}
