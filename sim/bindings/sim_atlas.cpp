// Historical Atlas: read-only, cached historical indexing and subject dossier
// queries over the immutable Snapshot. Never mutates simulation state, never
// touches simulation RNG, and adds no save fields.
#include "sim_core.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "societas/sim/culture.h"
#include "societas/sim/peoples.h"
#include "societas/sim/ruins.h"
#include "societas/sim/settlements.h"
#include "societas/util/vec3.h"

using namespace godot;
namespace core = societas;
using namespace societas_bindings;

namespace {

int display_year(double era_years) {
    return static_cast<int>(std::floor(std::max(0.0, era_years))) + 1;
}

std::string format_int(int64_t v) {
    std::string s = std::to_string(std::llabs(v));
    std::string out;
    out.reserve(s.size() + s.size() / 3 + 1);
    if (v < 0) out.push_back('-');
    const size_t n = s.size();
    for (size_t i = 0; i < n; ++i) {
        if (i > 0 && (n - i) % 3 == 0) out.push_back(',');
        out.push_back(s[i]);
    }
    return out;
}

std::string capitalize_first(std::string s) {
    if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 'a' + 'A');
    return s;
}

std::string group_display_name(const core::Group &g) {
    if (!g.name.empty()) return g.name;
    if (!g.place.empty()) return capitalize_first(g.place);
    return "Settlement #" + std::to_string(g.id);
}

const char *way_label(core::Way w) {
    switch (w) {
        case core::Way::Foraging: return "foraging";
        case core::Way::Farming: return "farming";
        case core::Way::Herding: return "herding";
    }
    return "foraging";
}

const char *ruin_cause_name(core::RuinCause c) {
    switch (c) {
        case core::RuinCause::Raid: return "raid";
        case core::RuinCause::War: return "war";
        case core::RuinCause::Flood: return "flood";
        case core::RuinCause::Decline: return "decline";
    }
    return "abandonment";
}

const char *mark_kind_name(core::MarkKind k) {
    switch (k) {
        case core::MarkKind::Burned: return "burned";
        case core::MarkKind::Abandoned: return "abandoned";
        case core::MarkKind::OldVillage: return "old_village";
    }
    return "abandoned";
}

const char *record_category(core::RecordKind k) {
    switch (k) {
        case core::RecordKind::Arrival:
        case core::RecordKind::Named:
        case core::RecordKind::Settled: return "founding";
        case core::RecordKind::Moved: return "migration";
        case core::RecordKind::People: return "divergence";
        case core::RecordKind::Culture:
        case core::RecordKind::Survival:
        case core::RecordKind::Deposit: return "discovery";
        case core::RecordKind::Problem:
        case core::RecordKind::Upheaval:
        case core::RecordKind::Storm:
        case core::RecordKind::Beast: return "disaster";
        case core::RecordKind::Raid:
        case core::RecordKind::War: return "conflict";
        case core::RecordKind::Trade:
        case core::RecordKind::Contact:
        case core::RecordKind::Harvest:
        case core::RecordKind::Settlement:
        case core::RecordKind::Milestone:
        case core::RecordKind::Mana: return "prosperity";
        case core::RecordKind::Myth: return "myth";
        case core::RecordKind::Intervention:
        case core::RecordKind::River:
        case core::RecordKind::Ground: return "intervention";
    }
    return "milestone";
}

int record_importance(core::RecordKind k) {
    switch (k) {
        case core::RecordKind::Arrival:
        case core::RecordKind::People:
        case core::RecordKind::War:
        case core::RecordKind::Upheaval:
        case core::RecordKind::Settlement:
        case core::RecordKind::Myth: return 3;
        case core::RecordKind::Settled:
        case core::RecordKind::Moved:
        case core::RecordKind::Contact:
        case core::RecordKind::Raid:
        case core::RecordKind::Problem:
        case core::RecordKind::Storm:
        case core::RecordKind::Culture:
        case core::RecordKind::Intervention:
        case core::RecordKind::River:
        case core::RecordKind::Ground: return 2;
        default: return 1;
    }
}

double surface_distance_km(const core::Vec3 &a, const core::Vec3 &b, double radius_km) {
    const double d = std::clamp(core::dot(core::normalize(a), core::normalize(b)), -1.0, 1.0);
    return std::acos(d) * radius_km;
}

// Checks whether open ocean lies between two land cells along the great-circle chord.
// Used only to label known-endpoint arcs honestly ("across water"); never claims an exact route.
bool water_between_cells(const core::Snapshot &s, int32_t cell_a, int32_t cell_b) {
    if (!s.grid || cell_a < 0 || cell_b < 0) return false;
    const int n = s.grid->cell_count();
    if (cell_a >= n || cell_b >= n || static_cast<int>(s.elevation.size()) < n) return false;
    const core::Vec3 a = core::normalize(s.grid->center(cell_a));
    const core::Vec3 b = core::normalize(s.grid->center(cell_b));
    const double ang = std::acos(std::clamp(core::dot(a, b), -1.0, 1.0));
    if (ang < 1e-4) return false;
    const int steps = std::clamp(static_cast<int>(std::ceil(ang * s.params.radius_km / 35.0)), 4, 24);
    const double sea = s.params.ocean_level_m;
    int sea_hits = 0;
    for (int i = 1; i < steps; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(steps);
        const core::Vec3 p = core::normalize(a * (1.0 - t) + b * t);
        const int c = s.grid->cell_at(p);
        if (c >= 0 && c < n && static_cast<double>(s.elevation[static_cast<size_t>(c)]) <= sea) {
            ++sea_hits;
            if (sea_hits >= 1) return true;
        }
    }
    return false;
}

std::string place_label_for_cell(const core::Snapshot &s, int32_t group_id, int32_t cell) {
    if (group_id >= 0) {
        if (const core::Group *g = s.society.group(group_id)) return group_display_name(*g);
    }
    if (cell >= 0 && s.grid && cell < s.grid->cell_count()) {
        for (const core::Group &g : s.society.groups) {
            if (g.cell == cell) return group_display_name(g);
        }
        return core::region_name(s.config.seed, s.grid->center(cell), &s.society.names);
    }
    return "an earlier site";
}

std::string ruin_display_name(const core::Snapshot &s, const core::Mark &m) {
    const std::string people = core::people_label(s.society, s.species, m.people);
    const std::string reg =
        (s.grid && m.cell >= 0 && m.cell < s.grid->cell_count())
            ? core::region_name(s.config.seed, s.grid->center(m.cell), &s.society.names)
            : "";
    if (m.kind == core::MarkKind::OldVillage) {
        if (const core::Group *g = m.group >= 0 ? s.society.group(m.group) : nullptr) {
            return "Old site of " + group_display_name(*g);
        }
        return reg.empty() ? "Old riverbank site" : "Old riverbank site in " + reg;
    }
    const std::string prefix = (m.kind == core::MarkKind::Burned) ? "Burned site" : "Abandoned site";
    if (!reg.empty()) return prefix + " in " + reg;
    return prefix + " of " + people;
}

Dictionary make_event(double years, const char *category, int importance, const std::string &title,
                      const std::string &detail, const std::string &recorded_cause, const std::string &effect,
                      bool has_place, const Vector3 &direction, const char *source, int64_t source_id,
                      const char *target_kind = "", int64_t target_id = -1,
                      const std::string &source_key = "", const std::string &target_key = "") {
    Dictionary ev;
    ev["years"] = years;
    ev["year_num"] = display_year(years);
    ev["category"] = String(category);
    ev["importance"] = importance;
    ev["title"] = String::utf8(title.c_str());
    ev["detail"] = String::utf8(detail.c_str());
    ev["recorded_cause"] = String::utf8(recorded_cause.c_str());
    ev["effect"] = String::utf8(effect.c_str());
    ev["has_place"] = has_place;
    ev["direction"] = direction;
    ev["source"] = String(source);
    ev["source_id"] = source_id;
    ev["source_key"] = String::utf8(source_key.c_str());
    ev["target_kind"] = String(target_kind);
    ev["target_id"] = target_id;
    ev["target_key"] = String::utf8(target_key.c_str());
    return ev;
}

Dictionary make_endpoint_link(const char *role, const Vector3 &from, const Vector3 &to, double year,
                              const std::string &label, bool across_water, bool primary,
                              const char *target_kind = "", int64_t target_id = -1,
                              const std::string &target_key = "") {
    Dictionary lk;
    lk["kind"] = String("endpoint_arc");
    lk["role"] = String(role);
    lk["recorded_route"] = false;
    lk["from"] = from;
    lk["to"] = to;
    lk["years"] = year;
    lk["year_num"] = display_year(year);
    lk["label"] = String::utf8(label.c_str());
    lk["across_water"] = across_water;
    lk["primary"] = primary;
    lk["target_kind"] = String(target_kind);
    lk["target_id"] = target_id;
    lk["target_key"] = String::utf8(target_key.c_str());
    return lk;
}

Dictionary make_recorded_path_link(const char *role, const PackedVector3Array &points, double year,
                                   const std::string &label, bool sea, bool active,
                                   const char *target_kind = "", int64_t target_id = -1) {
    Dictionary lk;
    lk["kind"] = String("recorded_path");
    lk["role"] = String(role);
    lk["recorded_route"] = true;
    lk["points"] = points;
    if (!points.is_empty()) {
        lk["from"] = points[0];
        lk["to"] = points[points.size() - 1];
    }
    lk["years"] = year;
    lk["year_num"] = display_year(year);
    lk["label"] = String::utf8(label.c_str());
    lk["across_water"] = sea;
    lk["active"] = active;
    lk["primary"] = true;
    lk["target_kind"] = String(target_kind);
    lk["target_id"] = target_id;
    return lk;
}

std::string annal_cause_text(const core::culture::Annal &a) {
    if (a.kind == core::culture::AnnalKind::WorkedOut) {
        std::vector<std::string> parts;
        for (int i = 0; i < 2 && i < static_cast<int>(a.how); ++i) {
            if (a.causes[static_cast<size_t>(i)] != 255) {
                const char *w = core::culture::signal_words(a.causes[static_cast<size_t>(i)]);
                if (w && w[0] != '\0') parts.emplace_back(w);
            }
        }
        if (!parts.empty()) {
            std::string out = "Driven by ";
            for (size_t i = 0; i < parts.size(); ++i) {
                if (i > 0) out += " and ";
                out += parts[i];
            }
            out += ".";
            return out;
        }
        if (a.route != core::culture::kTaught) {
            const char *by = core::culture::route_by(a.practice, a.route);
            if (by && by[0] != '\0') return std::string(by);
        }
    } else if (a.kind == core::culture::AnnalKind::Lapsed || a.kind == core::culture::AnnalKind::Refused) {
        return core::culture::lapse_words(a.practice, a.route);
    }
    return "";
}

Dictionary annal_to_event(const core::Snapshot &s, size_t idx, const core::culture::Annal &a) {
    const int cells = s.grid ? s.grid->cell_count() : 0;
    const bool has_cell = a.cell >= 0 && a.cell < cells;
    const Vector3 dir = has_cell ? to_godot(s.grid->center(a.cell)) : Vector3();
    const std::string pname = core::culture::practice_name(a.practice);
    const std::string here = place_label_for_cell(s, a.group, a.cell);
    const std::string from_place = a.from_cell >= 0 ? place_label_for_cell(s, -1, a.from_cell) : "";
    const std::string cause = annal_cause_text(a);

    const char *cat = "discovery";
    int imp = 2;
    std::string title;
    std::string detail;
    switch (a.kind) {
        case core::culture::AnnalKind::WorkedOut:
            cat = "discovery";
            imp = 3;
            title = "Worked out " + pname;
            detail = "Developed independently at " + here + ".";
            break;
        case core::culture::AnnalKind::Learned: {
            cat = "discovery";
            imp = 2;
            const char *how = a.how == static_cast<uint8_t>(core::culture::LearnWay::GreatPerson) ? "from a Great Person"
                            : a.how == static_cast<uint8_t>(core::culture::LearnWay::War)         ? "along a war front"
                                                                                                   : "along trade links";
            title = "Learned " + pname;
            detail = "Adopted at " + here + " " + how + (from_place.empty() ? "." : " (from " + from_place + ").");
            break;
        }
        case core::culture::AnnalKind::Carried:
            cat = "migration";
            imp = 2;
            title = "Carried " + pname;
            detail = "Brought to " + here + (from_place.empty() ? " by migrants." : " by migrants from " + from_place + ".");
            break;
        case core::culture::AnnalKind::Lapsed:
            cat = "decline";
            imp = 1;
            title = capitalize_first(pname) + " fell out of use";
            detail = "No longer practised at " + here + ".";
            break;
        case core::culture::AnnalKind::Refused:
            cat = "decline";
            imp = 1;
            title = capitalize_first(pname) + " remained unused";
            detail = "Known for a century at " + here + " without being adopted.";
            break;
        case core::culture::AnnalKind::Lost:
            cat = "decline";
            imp = 2;
            title = "Forgotten: " + pname;
            detail = "Knowledge of " + pname + " was lost at " + here + ".";
            break;
    }
    Dictionary ev = make_event(a.years, cat, imp, title, detail, cause, "", has_cell, dir, "annal", static_cast<int64_t>(idx));
    ev["practice"] = static_cast<int>(a.practice);
    ev["group"] = a.group;
    return ev;
}

void sort_events_chronological(std::vector<Dictionary> &events) {
    std::stable_sort(events.begin(), events.end(), [](const Dictionary &a, const Dictionary &b) {
        const double ya = static_cast<double>(a["years"]);
        const double yb = static_cast<double>(b["years"]);
        if (std::abs(ya - yb) > 1e-6) return ya < yb;
        return static_cast<int>(a["importance"]) > static_cast<int>(b["importance"]);
    });
}

// Compute a cache key covering all historical collections in a Snapshot.
uint64_t atlas_snapshot_key(const core::Snapshot &s) {
    uint64_t h = 14695981039346656037ull;
    auto mix = [&](uint64_t v) {
        h ^= v;
        h *= 1099511628211ull;
    };
    const core::Society &so = s.society;
    mix(s.planet_serial);
    mix(static_cast<uint64_t>(s.grid_generation));
    mix(static_cast<uint64_t>(so.season));
    mix(s.record_key);
    mix(s.marks_key);
    mix(s.myths_key);
    mix(s.contacts_key);
    mix(so.groups.size());
    mix(so.peoples.size());
    mix(so.annals.size());
    mix(so.lives.size());
    mix(so.bridges.size());
    mix(so.chart_slices.size());
    mix(static_cast<uint64_t>(std::llround(s.era_years * 4.0)));
    return h | 1ull;
}

// Count total living descendants in a parent->children map (cycle-safe).
int count_descendants(int32_t root, const std::unordered_map<int32_t, std::vector<int32_t>> &children_map) {
    std::unordered_set<int32_t> seen;
    std::vector<int32_t> stack;
    seen.insert(root);
    auto it = children_map.find(root);
    if (it != children_map.end()) {
        for (int32_t c : it->second) {
            if (seen.insert(c).second) stack.push_back(c);
        }
    }
    int count = 0;
    while (!stack.empty()) {
        int32_t cur = stack.back();
        stack.pop_back();
        ++count;
        auto cit = children_map.find(cur);
        if (cit == children_map.end()) continue;
        for (int32_t nxt : cit->second) {
            if (seen.insert(nxt).second) stack.push_back(nxt);
        }
    }
    return count;
}

}  // namespace

std::string societas_bindings::atlas_ruin_key(const core::Mark &m) {
    // Derive a deterministic key solely from immutable Mark fields (excludes
    // mutable later_years/later_people and myth so the key survives age_marks).
    double yr = (m.years == 0.0) ? 0.0 : m.years;
    uint64_t yr_bits = 0;
    std::memcpy(&yr_bits, &yr, sizeof(yr_bits));
    uint64_t h = 14695981039346656037ull;
    auto mix_bytes = [&](const void *p, size_t n) {
        const auto *bytes = static_cast<const uint8_t *>(p);
        for (size_t i = 0; i < n; ++i) {
            h ^= bytes[i];
            h *= 1099511628211ull;
        }
    };
    const int32_t cause = static_cast<int32_t>(m.cause);
    const uint8_t burned = m.burned ? 1u : 0u;
    mix_bytes(&cause, sizeof(cause));
    mix_bytes(&burned, sizeof(burned));
    mix_bytes(&m.material, sizeof(m.material));
    mix_bytes(&m.homes, sizeof(m.homes));
    mix_bytes(&m.level, sizeof(m.level));
    mix_bytes(m.clue.data(), m.clue.size());
    char buf[128];
    std::snprintf(buf, sizeof(buf), "ruin:%d:%016llx:%d:%d:%d:%d:%08x",
                  m.cell, static_cast<unsigned long long>(yr_bits),
                  static_cast<int>(m.kind), m.people, m.group, m.record,
                  static_cast<unsigned int>((h ^ (h >> 32)) & 0xffffffffu));
    return std::string(buf);
}

Dictionary SimCore::get_historical_atlas_index() const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    if (!snap || !snap->has_planet || !snap->grid || snap->era != core::Era::Intelligence) return {};
    const core::Snapshot &s = *snap;
    const uint64_t key = atlas_snapshot_key(s);
    {
        std::lock_guard<std::mutex> lock(state_cache_mu_);
        if (key == cache_atlas_index_key_ && !cached_atlas_index_.is_empty()) {
            return cached_atlas_index_;
        }
    }

    const core::Society &so = s.society;
    const core::Species &sp = s.species;
    const int cells = s.grid->cell_count();
    auto dir_of = [&](int32_t cell) -> Vector3 {
        return cell >= 0 && cell < cells ? to_godot(s.grid->center(cell)) : Vector3();
    };

    // Group & people lookup tables.
    std::unordered_map<int32_t, size_t> group_idx;
    group_idx.reserve(so.groups.size());
    std::unordered_map<int32_t, int> daughter_counts;
    struct PeopleAgg {
        int groups = 0;
        double pop = 0.0;
        const core::Group *biggest = nullptr;
    };
    std::unordered_map<int32_t, PeopleAgg> p_agg;
    for (size_t i = 0; i < so.groups.size(); ++i) {
        const core::Group &g = so.groups[i];
        group_idx[g.id] = i;
        if (g.parent >= 0) daughter_counts[g.parent]++;
        PeopleAgg &ag = p_agg[g.people];
        ag.groups++;
        ag.pop += g.population;
        if (!ag.biggest || g.population > ag.biggest->population) ag.biggest = &g;
    }

    std::unordered_map<int32_t, int> people_ruins;
    std::unordered_map<int32_t, int32_t> ruin_by_group;
    for (size_t i = 0; i < so.marks.size(); ++i) {
        const core::Mark &m = so.marks[i];
        if (m.people >= 0) people_ruins[m.people]++;
        if (m.group >= 0 && ruin_by_group.find(m.group) == ruin_by_group.end()) {
            ruin_by_group[m.group] = static_cast<int32_t>(i);
        }
    }

    std::unordered_map<int32_t, int> people_annals;
    for (const auto &a : so.annals) {
        if (a.people >= 0) people_annals[a.people]++;
    }

    std::unordered_map<int32_t, std::vector<int32_t>> people_children;
    for (const core::People &p : so.peoples) {
        if (p.parent >= 0) people_children[p.parent].push_back(p.id);
    }

    // Build peoples array (includes BOTH living and extinct peoples).
    Array peoples_arr;
    int extinct_peoples = 0;
    for (const core::People &p : so.peoples) {
        const auto ag_it = p_agg.find(p.id);
        const int gcount = ag_it != p_agg.end() ? ag_it->second.groups : 0;
        const double pop = ag_it != p_agg.end() ? ag_it->second.pop : 0.0;
        const bool alive = gcount > 0;
        if (!alive) ++extinct_peoples;
        const core::Group *big = (ag_it != p_agg.end()) ? ag_it->second.biggest : nullptr;

        Dictionary pe;
        pe["id"] = p.id;
        pe["name"] = String::utf8(core::people_label(so, sp, p.id).c_str());
        pe["parent"] = p.parent;
        pe["founded_years"] = p.founded_years;
        pe["year_num"] = display_year(p.founded_years);
        pe["alive"] = alive;
        pe["population"] = pop;
        pe["groups"] = gcount;
        pe["way"] = static_cast<int>(p.way);
        pe["way_name"] = String(core::life_way_name(p.way));
        pe["barrier"] = String::utf8(p.barrier.c_str());
        pe["origin"] = String::utf8(p.origin.c_str());
        pe["direction"] = to_godot(p.home);
        pe["heart"] = (big && big->cell >= 0 && big->cell < cells) ? dir_of(big->cell) : to_godot(p.home);
        pe["sail_since"] = p.sail_since;
        pe["voyages"] = p.voyages;
        pe["ruin_count"] = people_ruins[p.id];
        pe["annal_count"] = people_annals[p.id];
        PackedInt32Array kids;
        auto kit = people_children.find(p.id);
        if (kit != people_children.end()) {
            for (int32_t cid : kit->second) kids.push_back(cid);
        }
        pe["children"] = kids;
        pe["branch_count"] = static_cast<int>(kids.size());
        peoples_arr.push_back(pe);
    }

    // Build living settlements array.
    Array settlements_arr;
    settlements_arr.resize(static_cast<int64_t>(so.groups.size()));
    for (size_t i = 0; i < so.groups.size(); ++i) {
        const core::Group &g = so.groups[i];
        const int level = i < s.settlement_levels.size() ? s.settlement_levels[i] : static_cast<int>(g.rank);
        Dictionary se;
        se["id"] = g.id;
        se["name"] = String::utf8(group_display_name(g).c_str());
        se["place"] = String::utf8(g.place.c_str());
        se["people"] = g.people;
        se["people_name"] = String::utf8(core::people_label(so, sp, g.people).c_str());
        se["parent"] = g.parent;
        se["parent_alive"] = g.parent >= 0 && group_idx.find(g.parent) != group_idx.end();
        auto rit = g.parent >= 0 ? ruin_by_group.find(g.parent) : ruin_by_group.end();
        se["parent_ruin_index"] = rit != ruin_by_group.end() ? rit->second : -1;
        se["parent_ruin_key"] = rit != ruin_by_group.end()
                                    ? String(atlas_ruin_key(so.marks[static_cast<size_t>(rit->second)]).c_str())
                                    : String();
        se["founded_years"] = g.founded_years;
        se["year_num"] = display_year(g.founded_years);
        se["direction"] = dir_of(g.cell);
        se["cell"] = g.cell;
        se["population"] = g.population;
        se["peak"] = g.peak;
        se["rank"] = level;
        se["best_rank"] = g.best_rank;
        se["rank_since"] = g.rank_since;
        se["way"] = static_cast<int>(g.way);
        se["home"] = static_cast<int>(g.survival.home);
        se["above_flood"] = g.above_flood();
        se["above_flood_years"] = g.above_flood_years;
        se["daughter_count"] = daughter_counts[g.id];
        settlements_arr[static_cast<int64_t>(i)] = se;
    }

    // Build abandoned sites / ruins array (Society::marks).
    Array ruins_arr;
    for (size_t i = 0; i < so.marks.size(); ++i) {
        const core::Mark &m = so.marks[i];
        const double age = std::max(0.0, s.era_years - m.years);
        const core::ruins::StageAt house = core::ruins::ruin_stage(age, m.material, m.reclaim);
        Dictionary re;
        const std::string rkey = atlas_ruin_key(m);
        re["key"] = String(rkey.c_str());
        re["index"] = static_cast<int64_t>(i);
        re["name"] = String::utf8(ruin_display_name(s, m).c_str());
        re["cell"] = m.cell;
        re["direction"] = dir_of(m.cell);
        re["years"] = m.years;
        re["year_num"] = display_year(m.years);
        re["kind"] = static_cast<int>(m.kind);
        re["kind_name"] = String(mark_kind_name(m.kind));
        re["cause"] = static_cast<int>(m.cause);
        re["cause_name"] = String(ruin_cause_name(m.cause));
        re["burned"] = m.burned;
        re["people"] = m.people;
        re["people_name"] = String::utf8(core::people_label(so, sp, m.people).c_str());
        re["group"] = m.group;
        const core::Group *lg = m.group >= 0 ? so.group(m.group) : nullptr;
        re["group_alive"] = lg != nullptr;
        re["group_name"] = lg ? String::utf8(group_display_name(*lg).c_str()) : String();
        re["toward_direction"] = dir_of(m.toward);
        re["record"] = m.record;
        re["clue"] = String::utf8(m.clue.c_str());
        re["left"] = String::utf8(core::ruins::ruin_left(m, s.era_years).c_str());
        re["homes"] = m.homes;
        re["level"] = m.level;
        re["stage"] = static_cast<int>(house.stage);
        re["later_years"] = m.later_years;
        re["later_people_name"] =
            m.later_people >= 0 ? String::utf8(core::people_label(so, sp, m.later_people).c_str()) : String();
        ruins_arr.push_back(re);
    }

    // Build browseable recorded historical events (all saved RecordEntries, newest-compatible order or chronological).
    Array events_arr;
    for (const core::RecordEntry &e : so.record) {
        Dictionary ev;
        ev["id"] = e.id;
        ev["years"] = e.years;
        ev["year_num"] = display_year(e.years);
        ev["kind"] = static_cast<int>(e.kind);
        ev["category"] = String(record_category(e.kind));
        ev["importance"] = record_importance(e.kind);
        ev["title"] = String::utf8(e.title.c_str());
        ev["text"] = String::utf8(e.text.c_str());
        ev["cause"] = String::utf8(e.cause.c_str());
        ev["has_place"] = e.has_place;
        ev["direction"] = to_godot(e.place);
        ev["people"] = e.people;
        ev["people_name"] = e.people >= 0 ? String::utf8(core::people_label(so, sp, e.people).c_str()) : String();
        ev["cause_record"] = e.cause_record;
        events_arr.push_back(ev);
    }

    Dictionary out;
    out["valid"] = true;
    out["key"] = static_cast<int64_t>(key);
    out["era_years"] = s.era_years;
    out["current_year"] = display_year(s.era_years);
    out["min_year"] = 1;
    out["max_year"] = display_year(s.era_years);
    out["species_name"] = String::utf8(sp.name.c_str());
    out["peoples"] = peoples_arr;
    out["extinct_peoples"] = extinct_peoples;
    out["settlements"] = settlements_arr;
    out["ruins"] = ruins_arr;
    out["events"] = events_arr;
    out["annal_count"] = static_cast<int64_t>(so.annals.size());
    out["record_count"] = static_cast<int64_t>(so.record.size());
    out["record_cap"] = static_cast<int64_t>(core::society::kMaxRecord);

    {
        std::lock_guard<std::mutex> lock(state_cache_mu_);
        cache_atlas_index_key_ = key;
        cached_atlas_index_ = out;
    }
    return out;
}

Dictionary SimCore::get_historical_atlas_subject(const String &kind, const Variant &id_var) const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    if (!snap || !snap->has_planet || !snap->grid || snap->era != core::Era::Intelligence) return {};
    const core::Snapshot &s = *snap;
    const core::Society &so = s.society;
    const core::Species &sp = s.species;
    const int cells = s.grid->cell_count();
    auto dir_of = [&](int32_t cell) -> Vector3 {
        return cell >= 0 && cell < cells ? to_godot(s.grid->center(cell)) : Vector3();
    };

    // Ruins are addressed strictly by stable identity string (never ephemeral vector index).
    std::string ruin_key_req;
    int id = -1;
    if (kind == "ruin") {
        if (id_var.get_type() != Variant::STRING && id_var.get_type() != Variant::STRING_NAME) return {};
        const CharString utf = String(id_var).utf8();
        ruin_key_req.assign(utf.get_data(), static_cast<size_t>(utf.length()));
        if (ruin_key_req.empty()) return {};
    } else {
        if (id_var.get_type() != Variant::INT) return {};
        const int64_t raw_id = static_cast<int64_t>(id_var);
        if (raw_id < 0 || raw_id > std::numeric_limits<int32_t>::max()) return {};
        id = static_cast<int>(raw_id);
    }

    // Index record entries by id for causal chains.
    std::unordered_map<int32_t, const core::RecordEntry *> rec_by_id;
    rec_by_id.reserve(so.record.size());
    for (const auto &e : so.record) rec_by_id[e.id] = &e;

    // Index marks by group id for abandoned parents / old village sites.
    std::unordered_map<int32_t, std::vector<size_t>> marks_by_group;
    for (size_t i = 0; i < so.marks.size(); ++i) {
        if (so.marks[i].group >= 0) marks_by_group[so.marks[i].group].push_back(i);
    }

    // =========================================================================
    // 1. SETTLEMENT DOSSIER
    // =========================================================================
    if (kind == "settlement") {
        const core::Group *g = so.group(id);
        if (!g) return {};

        std::unordered_map<int32_t, std::vector<int32_t>> daughter_ids;
        std::unordered_map<int32_t, size_t> group_pos;
        for (size_t i = 0; i < so.groups.size(); ++i) {
            const core::Group &o = so.groups[i];
            group_pos[o.id] = i;
            if (o.parent >= 0) daughter_ids[o.parent].push_back(o.id);
        }

        const Vector3 g_dir = dir_of(g->cell);
        const std::string g_name = group_display_name(*g);
        const std::string p_name = core::people_label(so, sp, g->people);
        const size_t g_idx = group_pos[g->id];
        const int g_level = g_idx < s.settlement_levels.size() ? s.settlement_levels[g_idx] : static_cast<int>(g->rank);

        Dictionary d;
        d["valid"] = true;
        d["kind"] = String("settlement");
        d["id"] = g->id;
        d["name"] = String::utf8(g_name.c_str());
        d["place"] = String::utf8(g->place.c_str());
        d["people"] = g->people;
        d["people_name"] = String::utf8(p_name.c_str());
        d["alive"] = true;
        d["founded_years"] = g->founded_years;
        d["year_num"] = display_year(g->founded_years);
        d["era_years"] = s.era_years;
        d["current_year"] = display_year(s.era_years);
        d["direction"] = g_dir;
        d["cell"] = g->cell;
        d["population"] = g->population;
        d["peak"] = g->peak;
        d["rank"] = g_level;
        d["rank_name"] = String(core::rank_name(g_level));
        d["best_rank"] = g->best_rank;
        d["rank_since"] = g->rank_since;
        d["way"] = static_cast<int>(g->way);
        d["way_name"] = String(way_label(g->way));
        d["home"] = static_cast<int>(g->survival.home);
        d["above_flood"] = g->above_flood();
        d["above_flood_years"] = g->above_flood_years;

        // Walk parent settlement lineage up to origin.
        Array ancestors;
        Array links;
        bool origin_missing = false;
        std::string direct_parent_name;
        bool direct_parent_across_water = false;
        int direct_parent_id = g->parent;
        int direct_parent_ruin = -1;
        std::string direct_parent_ruin_key;
        Vector3 direct_parent_dir;

        int32_t cur_child_cell = g->cell;
        double cur_child_year = g->founded_years;
        Vector3 cur_child_dir = g_dir;
        std::string cur_child_name = g_name;
        int32_t pid = g->parent;
        std::unordered_set<int32_t> visited;
        visited.insert(g->id);
        int hop = 0;

        while (pid >= 0 && hop < 24 && visited.insert(pid).second) {
            const core::Group *pg = so.group(pid);
            if (pg) {
                const Vector3 pdir = dir_of(pg->cell);
                const std::string pname = group_display_name(*pg);
                const bool across = water_between_cells(s, pg->cell, cur_child_cell);
                const double dist_km =
                    (pg->cell >= 0 && cur_child_cell >= 0 && pg->cell < cells && cur_child_cell < cells)
                        ? surface_distance_km(s.grid->center(pg->cell), s.grid->center(cur_child_cell), s.params.radius_km)
                        : 0.0;
                if (hop == 0) {
                    direct_parent_name = pname;
                    direct_parent_across_water = across;
                    direct_parent_dir = pdir;
                }
                Dictionary anc;
                anc["id"] = pg->id;
                anc["name"] = String::utf8(pname.c_str());
                anc["founded_years"] = pg->founded_years;
                anc["year_num"] = display_year(pg->founded_years);
                anc["direction"] = pdir;
                anc["alive"] = true;
                anc["ruin_index"] = -1;
                anc["ruin_key"] = String();
                anc["people"] = pg->people;
                anc["people_name"] = String::utf8(core::people_label(so, sp, pg->people).c_str());
                anc["across_water"] = across;
                anc["distance_km"] = dist_km;
                anc["depth"] = hop + 1;
                ancestors.push_back(anc);

                std::string lbl = pname + " → " + cur_child_name;
                if (across) lbl += " (across water)";
                links.push_back(make_endpoint_link("origin", pdir, cur_child_dir, cur_child_year, lbl, across,
                                                   hop == 0, "settlement", pg->id));

                cur_child_cell = pg->cell;
                cur_child_year = pg->founded_years;
                cur_child_dir = pdir;
                cur_child_name = pname;
                pid = pg->parent;
                ++hop;
            } else {
                // Parent group no longer living: check if a surviving Mark records it.
                auto mit = marks_by_group.find(pid);
                if (mit != marks_by_group.end() && !mit->second.empty()) {
                    const size_t ridx = mit->second.front();
                    const core::Mark &rm = so.marks[ridx];
                    const std::string rkey = atlas_ruin_key(rm);
                    const Vector3 rdir = dir_of(rm.cell);
                    const std::string rname = ruin_display_name(s, rm);
                    const bool across = water_between_cells(s, rm.cell, cur_child_cell);
                    const double dist_km =
                        (rm.cell >= 0 && cur_child_cell >= 0 && rm.cell < cells && cur_child_cell < cells)
                            ? surface_distance_km(s.grid->center(rm.cell), s.grid->center(cur_child_cell), s.params.radius_km)
                            : 0.0;
                    if (hop == 0) {
                        direct_parent_name = rname;
                        direct_parent_across_water = across;
                        direct_parent_ruin = static_cast<int>(ridx);
                        direct_parent_ruin_key = rkey;
                        direct_parent_dir = rdir;
                    }
                    Dictionary anc;
                    anc["id"] = pid;
                    anc["name"] = String::utf8(rname.c_str());
                    anc["founded_years"] = rm.years;
                    anc["year_num"] = display_year(rm.years);
                    anc["direction"] = rdir;
                    anc["alive"] = false;
                    anc["ruin_index"] = static_cast<int>(ridx);
                    anc["ruin_key"] = String(rkey.c_str());
                    anc["people"] = rm.people;
                    anc["people_name"] = String::utf8(core::people_label(so, sp, rm.people).c_str());
                    anc["across_water"] = across;
                    anc["distance_km"] = dist_km;
                    anc["depth"] = hop + 1;
                    ancestors.push_back(anc);

                    links.push_back(make_endpoint_link("origin", rdir, cur_child_dir, cur_child_year,
                                                       rname + " → " + cur_child_name, across, hop == 0,
                                                       "ruin", -1, rkey));
                } else {
                    origin_missing = true;
                }
                break;
            }
        }
        d["ancestors"] = ancestors;
        d["origin_missing"] = origin_missing;

        // Direct daughter settlements.
        std::vector<const core::Group *> kids;
        auto dit = daughter_ids.find(g->id);
        if (dit != daughter_ids.end()) {
            for (int32_t cid : dit->second) {
                if (const core::Group *cg = so.group(cid)) kids.push_back(cg);
            }
        }
        std::sort(kids.begin(), kids.end(),
                  [](const core::Group *a, const core::Group *b) { return a->founded_years < b->founded_years; });

        Array daughters;
        for (size_t i = 0; i < kids.size(); ++i) {
            const core::Group *cg = kids[i];
            const Vector3 cdir = dir_of(cg->cell);
            const std::string cname = group_display_name(*cg);
            const bool across = water_between_cells(s, g->cell, cg->cell);
            const double dist_km =
                (g->cell >= 0 && cg->cell >= 0 && g->cell < cells && cg->cell < cells)
                    ? surface_distance_km(s.grid->center(g->cell), s.grid->center(cg->cell), s.params.radius_km)
                    : 0.0;
            Dictionary cd;
            cd["id"] = cg->id;
            cd["name"] = String::utf8(cname.c_str());
            cd["founded_years"] = cg->founded_years;
            cd["year_num"] = display_year(cg->founded_years);
            cd["direction"] = cdir;
            cd["population"] = cg->population;
            cd["people"] = cg->people;
            cd["people_name"] = String::utf8(core::people_label(so, sp, cg->people).c_str());
            cd["across_water"] = across;
            cd["distance_km"] = dist_km;
            cd["daughter_count"] = static_cast<int>(daughter_ids[cg->id].size());
            daughters.push_back(cd);

            if (i < 6) {
                std::string lbl = g_name + " → " + cname;
                if (across) lbl += " (across water)";
                links.push_back(make_endpoint_link("daughter", g_dir, cdir, cg->founded_years, lbl, across,
                                                   i < 3, "settlement", cg->id));
            }
        }
        d["daughters"] = daughters;
        d["descendant_count"] = count_descendants(g->id, daughter_ids);

        // Related ruins / old flood sites.
        Array related_ruins;
        std::unordered_set<int32_t> linked_records;
        for (size_t i = 0; i < so.marks.size(); ++i) {
            const core::Mark &m = so.marks[i];
            if (m.group != g->id && m.cell != g->cell) continue;
            const std::string rkey = atlas_ruin_key(m);
            const Vector3 mdir = dir_of(m.cell);
            Dictionary rm;
            rm["key"] = String(rkey.c_str());
            rm["index"] = static_cast<int64_t>(i);
            rm["name"] = String::utf8(ruin_display_name(s, m).c_str());
            rm["years"] = m.years;
            rm["year_num"] = display_year(m.years);
            rm["kind_name"] = String(mark_kind_name(m.kind));
            rm["cause_name"] = String(ruin_cause_name(m.cause));
            rm["direction"] = mdir;
            rm["clue"] = String::utf8(m.clue.c_str());
            rm["left"] = String::utf8(core::ruins::ruin_left(m, s.era_years).c_str());
            related_ruins.push_back(rm);
            if (m.record >= 0) linked_records.insert(m.record);
            if (m.kind == core::MarkKind::OldVillage && m.cell != g->cell) {
                links.push_back(make_endpoint_link("flood_move", mdir, g_dir, m.years,
                                                   "Moved above flood line from old riverbank site", false, true,
                                                   "ruin", -1, rkey));
            }
        }
        d["related_ruins"] = related_ruins;

        // Collect chronological timeline events from genuine recorded sources.
        std::vector<Dictionary> events;

        // Permanent Chronicle Annals at this settlement. A mobile band keeps its group id when relocating
        // (survival_relocate updates founded_years to the current site), so exact-group annals predating
        // founded_years are genuinely recorded history of this band's earlier camps.
        bool has_prior_band_history = false;
        double earliest_prior_band_year = g->founded_years;
        int annal_added = 0;
        for (size_t i = 0; i < so.annals.size() && annal_added < 48; ++i) {
            const auto &a = so.annals[i];
            const bool exact_group = (a.group == g->id);
            const bool same_cell_after_founding =
                (a.cell == g->cell && static_cast<double>(a.years) >= g->founded_years - 0.01);
            if (!exact_group && !same_cell_after_founding) continue;
            Dictionary aev = annal_to_event(s, i, a);
            if (exact_group && static_cast<double>(a.years) < g->founded_years - 0.01) {
                has_prior_band_history = true;
                earliest_prior_band_year = std::min(earliest_prior_band_year, static_cast<double>(a.years));
                aev["prior_camp"] = true;
                aev["title"] = String("Earlier camp: ") + String(aev["title"]);
                aev["detail"] = String::utf8(("Before settling at " + g_name + ": ").c_str()) + String(aev["detail"]);
            }
            events.push_back(aev);
            ++annal_added;
            if (a.from_cell >= 0 && a.from_cell != g->cell && a.from_cell < cells && annal_added <= 4) {
                links.push_back(make_endpoint_link(
                    "diffusion", dir_of(a.from_cell), g_dir, a.years,
                    std::string(core::culture::practice_name(a.practice)) + " from " + place_label_for_cell(s, -1, a.from_cell),
                    water_between_cells(s, a.from_cell, g->cell), false));
            }
        }

        {
            std::string ftitle;
            std::string fdetail;
            if (has_prior_band_history) {
                ftitle = "Settled at " + g_name;
                fdetail = "After earlier camps (recorded from year " +
                          std::to_string(display_year(earliest_prior_band_year)) + "), this band";
                if (!direct_parent_name.empty()) fdetail += " from " + direct_parent_name;
                fdetail += " settled at " + g->place + " in year " + std::to_string(display_year(g->founded_years)) +
                           (direct_parent_across_water ? " (water lies between the origin and this site)." : ".");
            } else if (g->parent < 0) {
                ftitle = "Early community of " + p_name;
                fdetail = g_name + " began as one of the founding communities in year " +
                          std::to_string(display_year(g->founded_years)) + ".";
            } else if (!direct_parent_name.empty()) {
                ftitle = "Founded by settlers from " + direct_parent_name;
                fdetail = "Established at " + g->place + " in year " + std::to_string(display_year(g->founded_years)) +
                          (direct_parent_across_water ? " (water lies between the two sites)." : ".");
            } else {
                ftitle = "Founded at " + g_name;
                fdetail = "Established in year " + std::to_string(display_year(g->founded_years)) +
                          " from an earlier settlement no longer in the records.";
            }
            events.push_back(make_event(g->founded_years, "founding", 3, ftitle, fdetail, "", "", true, g_dir,
                                        "group", g->id,
                                        direct_parent_ruin >= 0 ? "ruin" : (direct_parent_id >= 0 && !direct_parent_name.empty() ? "settlement" : ""),
                                        direct_parent_ruin >= 0 ? -1 : direct_parent_id,
                                        "",
                                        direct_parent_ruin >= 0 ? direct_parent_ruin_key : ""));
        }

        // Daughter foundings.
        for (const core::Group *cg : kids) {
            const std::string cname = group_display_name(*cg);
            const bool across = water_between_cells(s, g->cell, cg->cell);
            std::string title = "Settlers established " + cname;
            std::string detail = "Migrants from " + g_name + " founded " + cname +
                                 (across ? " across the water." : " nearby.");
            events.push_back(make_event(cg->founded_years, "migration", 2, title, detail, "", "", true,
                                        dir_of(cg->cell), "group", cg->id, "settlement", cg->id));
        }

        // Flood relocation.
        if (g->above_flood()) {
            events.push_back(make_event(g->above_flood_years, "disaster", 3, "Moved above the flood line",
                                        g_name + " relocated its homes and granaries uphill after a remembered flood.",
                                        "Remembered flood on the riverbank.", "", true, g_dir, "flood_move", g->id));
        }

        // Rank milestone (town/city/great city).
        if (g->rank >= static_cast<int32_t>(core::SettlementLevel::Town) && g->rank_since >= 0.0) {
            const std::string rname = core::rank_name(g->rank);
            events.push_back(make_event(g->rank_since, "prosperity", 2, "Grew into a " + rname,
                                        g_name + " reached the rank of " + rname + ".", "", "", true, g_dir,
                                        "rank", g->id));
        }

        // Record entries matching this settlement's cell (on/after founding) or explicitly linked via Mark::record.
        for (const auto &e : so.record) {
            bool match = linked_records.count(e.id) > 0;
            if (!match && e.has_place && e.years >= g->founded_years - 0.01 && g->cell >= 0 && g->cell < cells) {
                const int ecell = s.grid->cell_at(e.place);
                match = (ecell == g->cell);
            }
            if (!match) continue;
            Dictionary ev = make_event(e.years, record_category(e.kind), record_importance(e.kind), e.title, e.text,
                                       e.cause, e.effect, e.has_place, to_godot(e.place), "record", e.id, "event", e.id);
            ev["cause_record"] = e.cause_record;
            ev["has_before"] = e.has_before;
            ev["before_people"] = e.before_people;
            ev["has_after"] = e.has_after;
            ev["after_people"] = e.after_people;
            events.push_back(ev);
        }

        // Great People born here.
        for (size_t i = 0; i < so.lives.size(); ++i) {
            const auto &l = so.lives[i];
            const double born_y = static_cast<double>(l.born) / static_cast<double>(core::people::kSeasons);
            if (l.group != g->id && !(l.cell == g->cell && born_y >= g->founded_years - 0.01)) continue;
            events.push_back(make_event(born_y, "prosperity", 2, l.name + " arose here",
                                        l.name + " taught " + core::Society::calling_work(l.calling) + ".", "", "",
                                        true, g_dir, "life", static_cast<int64_t>(i)));
        }

        // Bridges built at this cell since settlement founding.
        for (size_t i = 0; i < so.bridges.size(); ++i) {
            const auto &b = so.bridges[i];
            if (b.cell != g->cell || b.years < g->founded_years - 0.01) continue;
            events.push_back(make_event(b.years, "prosperity", 2, "Bridge built across the river",
                                        "A permanent crossing was constructed at " + g_name + ".", "", "", true, g_dir,
                                        "bridge", static_cast<int64_t>(i)));
        }

        // Recent great storm strikes on this settlement.
        for (const auto &st : so.stormlore.recent) {
            if (st.group != g->id) continue;
            std::string det = "A severe storm struck " + g_name;
            if (st.dead >= 1.0) det += ", killing about " + format_int(std::llround(st.dead)) + " people";
            det += ".";
            events.push_back(make_event(st.years, "disaster", 2, "Great storm struck " + g_name, det, "", "", true,
                                        dir_of(st.cell), "storm", st.storm));
        }

        sort_events_chronological(events);
        Array ev_arr;
        for (const auto &ev : events) ev_arr.push_back(ev);
        d["events"] = ev_arr;
        d["links"] = links;

        // Recorded historical population points from ChartSlice (strictly recorded only).
        Array chart_pts;
        for (const auto &sl : so.chart_slices) {
            for (const auto &ce : sl.places) {
                if (ce.id == g->id) {
                    Dictionary pt;
                    pt["years"] = sl.years;
                    pt["year_num"] = display_year(sl.years);
                    pt["population"] = static_cast<double>(ce.population);
                    chart_pts.push_back(pt);
                    break;
                }
            }
        }
        d["recorded_population"] = chart_pts;

        // Compose concise, strictly factual 2-3 sentence summary.
        std::ostringstream sum;
        if (has_prior_band_history) {
            sum << "Settled at its current site in year " << display_year(g->founded_years);
            if (!direct_parent_name.empty()) {
                sum << " by a band from " << direct_parent_name << (direct_parent_across_water ? " across the water" : "");
            }
            sum << " (earlier band records begin in year " << display_year(earliest_prior_band_year) << ").";
        } else if (g->parent < 0) {
            sum << g_name << " is one of the founding communities of " << p_name << " (year "
                << display_year(g->founded_years) << ").";
        } else if (!direct_parent_name.empty()) {
            sum << "Founded in year " << display_year(g->founded_years) << " by settlers from " << direct_parent_name
                << (direct_parent_across_water ? " across the water." : ".");
        } else {
            sum << "Founded in year " << display_year(g->founded_years)
                << " from an earlier settlement no longer in the records.";
        }
        if (!kids.empty()) {
            sum << " Its people later established " << kids.size()
                << (kids.size() == 1 ? " living daughter settlement" : " living daughter settlements");
            if (kids.size() <= 2) {
                sum << ": " << group_display_name(*kids[0]);
                if (kids.size() == 2) sum << " and " << group_display_name(*kids[1]);
            }
            sum << ".";
        }
        if (g->above_flood()) {
            sum << " After a remembered flood, the settlement moved above the flood line in year "
                << display_year(g->above_flood_years) << ".";
        } else if (g->rank >= static_cast<int32_t>(core::SettlementLevel::Town)) {
            sum << " Today it stands as a " << core::rank_name(g->rank) << " of "
                << format_int(std::llround(g->population)) << " people.";
        } else if (events.size() <= 1) {
            sum << " No later migrations or recorded milestones have occurred here yet.";
        } else {
            sum << " Today " << format_int(std::llround(g->population)) << " people live here by " << way_label(g->way) << ".";
        }
        d["summary"] = String::utf8(sum.str().c_str());

        PackedStringArray limits;
        limits.push_back("Dashed arcs join recorded origin and settlement locations; exact founder travel routes are not recorded.");
        limits.push_back("Scrubbing the year filters recorded events and milestones; map terrain and borders reflect the present world.");
        if (origin_missing) {
            limits.push_back("An earlier parent settlement is no longer living and left no surviving ruin record.");
        }
        if (so.record.size() >= core::society::kMaxRecord) {
            limits.push_back("The daily record holds the latest 240 entries; permanent annals and living lineages remain intact.");
        }
        d["limits"] = limits;
        return d;
    }

    // =========================================================================
    // 2. PEOPLE DOSSIER (BOTH LIVING AND EXTINCT)
    // =========================================================================
    if (kind == "people") {
        const core::People *p = so.people_of(id);
        if (!p) return {};

        std::vector<const core::Group *> my_groups;
        double total_pop = 0.0;
        const core::Group *biggest = nullptr;
        for (const core::Group &g : so.groups) {
            if (g.people != p->id) continue;
            my_groups.push_back(&g);
            total_pop += g.population;
            if (!biggest || g.population > biggest->population) biggest = &g;
        }
        const bool alive = !my_groups.empty();
        const Vector3 home_dir = to_godot(p->home);
        const Vector3 heart_dir = (biggest && biggest->cell >= 0 && biggest->cell < cells) ? dir_of(biggest->cell) : home_dir;
        const std::string pname = core::people_label(so, sp, p->id);

        std::unordered_map<int32_t, std::vector<int32_t>> people_children;
        for (const core::People &q : so.peoples) {
            if (q.parent >= 0) people_children[q.parent].push_back(q.id);
        }

        Dictionary d;
        d["valid"] = true;
        d["kind"] = String("people");
        d["id"] = p->id;
        d["name"] = String::utf8(pname.c_str());
        d["alive"] = alive;
        d["founded_years"] = p->founded_years;
        d["year_num"] = display_year(p->founded_years);
        d["era_years"] = s.era_years;
        d["current_year"] = display_year(s.era_years);
        d["direction"] = home_dir;
        d["heart"] = heart_dir;
        d["population"] = total_pop;
        d["groups"] = static_cast<int>(my_groups.size());
        d["way"] = static_cast<int>(p->way);
        d["way_name"] = String(core::life_way_name(p->way));
        d["barrier"] = String::utf8(p->barrier.c_str());
        d["origin"] = String::utf8(p->origin.c_str());
        d["sail_since"] = p->sail_since;
        d["voyages"] = p->voyages;
        d["polity"] = static_cast<int>(p->culture.polity);
        d["polity_name"] = String(core::culture::polity_name(p->culture.polity));
        d["polity_since"] = p->culture.polity_since;
        d["polity_why"] = String::utf8(p->culture.polity_why.c_str());

        // Ancestor chain up People::parent.
        Array ancestors;
        Array links;
        int32_t anc_id = p->parent;
        Vector3 child_home = home_dir;
        double child_founded = p->founded_years;
        std::string child_name = pname;
        std::string child_barrier = p->barrier;
        std::unordered_set<int32_t> seen_p;
        seen_p.insert(p->id);
        int depth = 0;
        while (anc_id >= 0 && depth < 16 && seen_p.insert(anc_id).second) {
            const core::People *ap = so.people_of(anc_id);
            if (!ap) break;
            const Vector3 ap_dir = to_godot(ap->home);
            const std::string ap_name = core::people_label(so, sp, ap->id);
            bool ap_alive = false;
            for (const core::Group &g : so.groups) {
                if (g.people == ap->id) {
                    ap_alive = true;
                    break;
                }
            }
            Dictionary ae;
            ae["id"] = ap->id;
            ae["name"] = String::utf8(ap_name.c_str());
            ae["founded_years"] = ap->founded_years;
            ae["year_num"] = display_year(ap->founded_years);
            ae["alive"] = ap_alive;
            ae["direction"] = ap_dir;
            ae["barrier"] = String::utf8(ap->barrier.c_str());
            ae["depth"] = depth + 1;
            ancestors.push_back(ae);

            const bool across = child_barrier.find("sea") != std::string::npos || child_barrier.find("water") != std::string::npos;
            links.push_back(make_endpoint_link("divergence", ap_dir, child_home, child_founded,
                                               ap_name + " → " + child_name, across, depth == 0, "people", ap->id));

            child_home = ap_dir;
            child_founded = ap->founded_years;
            child_name = ap_name;
            child_barrier = ap->barrier;
            anc_id = ap->parent;
            ++depth;
        }
        d["ancestors"] = ancestors;

        // Siblings (same parent).
        Array siblings;
        if (p->parent >= 0) {
            auto sit = people_children.find(p->parent);
            if (sit != people_children.end()) {
                for (int32_t sid : sit->second) {
                    if (sid == p->id) continue;
                    const core::People *sq = so.people_of(sid);
                    if (!sq) continue;
                    bool sq_alive = false;
                    for (const core::Group &g : so.groups) {
                        if (g.people == sq->id) {
                            sq_alive = true;
                            break;
                        }
                    }
                    Dictionary sb;
                    sb["id"] = sq->id;
                    sb["name"] = String::utf8(core::people_label(so, sp, sq->id).c_str());
                    sb["founded_years"] = sq->founded_years;
                    sb["year_num"] = display_year(sq->founded_years);
                    sb["alive"] = sq_alive;
                    sb["direction"] = to_godot(sq->home);
                    sb["speech_apart"] = core::speech_apart(so, p->id, sq->id, s.era_years);
                    sb["understanding"] = core::understanding(so, p->id, sq->id, s.era_years);
                    siblings.push_back(sb);
                }
            }
        }
        d["siblings"] = siblings;

        // Direct descendant branches.
        Array branches;
        std::vector<const core::People *> branch_list;
        auto bit = people_children.find(p->id);
        if (bit != people_children.end()) {
            for (int32_t cid : bit->second) {
                if (const core::People *cq = so.people_of(cid)) branch_list.push_back(cq);
            }
        }
        std::sort(branch_list.begin(), branch_list.end(),
                  [](const core::People *a, const core::People *b) { return a->founded_years < b->founded_years; });
        for (const core::People *cq : branch_list) {
            int cq_groups = 0;
            double cq_pop = 0.0;
            for (const core::Group &g : so.groups) {
                if (g.people == cq->id) {
                    ++cq_groups;
                    cq_pop += g.population;
                }
            }
            const Vector3 cq_dir = to_godot(cq->home);
            const std::string cq_name = core::people_label(so, sp, cq->id);
            Dictionary br;
            br["id"] = cq->id;
            br["name"] = String::utf8(cq_name.c_str());
            br["founded_years"] = cq->founded_years;
            br["year_num"] = display_year(cq->founded_years);
            br["alive"] = cq_groups > 0;
            br["population"] = cq_pop;
            br["groups"] = cq_groups;
            br["direction"] = cq_dir;
            br["barrier"] = String::utf8(cq->barrier.c_str());
            br["speech_apart"] = core::speech_apart(so, p->id, cq->id, s.era_years);
            br["understanding"] = core::understanding(so, p->id, cq->id, s.era_years);
            br["branch_count"] = static_cast<int>(people_children[cq->id].size());
            branches.push_back(br);

            const bool across = cq->barrier.find("sea") != std::string::npos || cq->barrier.find("water") != std::string::npos;
            links.push_back(make_endpoint_link("divergence", home_dir, cq_dir, cq->founded_years,
                                               pname + " → " + cq_name, across, true, "people", cq->id));
        }
        d["branches"] = branches;
        d["descendant_people_count"] = count_descendants(p->id, people_children);

        // Full descendant lineage list (for optional disclosure).
        Array full_lineage;
        {
            std::vector<std::pair<int32_t, int>> stack;
            for (auto rit = branch_list.rbegin(); rit != branch_list.rend(); ++rit) {
                stack.push_back({(*rit)->id, 1});
            }
            std::unordered_set<int32_t> seen_lin;
            seen_lin.insert(p->id);
            while (!stack.empty() && full_lineage.size() < 48) {
                const auto [cid, lvl] = stack.back();
                stack.pop_back();
                if (!seen_lin.insert(cid).second) continue;
                const core::People *cq = so.people_of(cid);
                if (!cq) continue;
                bool cq_alive = false;
                for (const core::Group &g : so.groups) {
                    if (g.people == cq->id) {
                        cq_alive = true;
                        break;
                    }
                }
                Dictionary ln;
                ln["id"] = cq->id;
                ln["parent"] = cq->parent;
                ln["name"] = String::utf8(core::people_label(so, sp, cq->id).c_str());
                ln["founded_years"] = cq->founded_years;
                ln["year_num"] = display_year(cq->founded_years);
                ln["alive"] = cq_alive;
                ln["depth"] = lvl;
                ln["barrier"] = String::utf8(cq->barrier.c_str());
                full_lineage.push_back(ln);
                auto ckit = people_children.find(cq->id);
                if (ckit != people_children.end()) {
                    for (auto crit = ckit->second.rbegin(); crit != ckit->second.rend(); ++crit) {
                        stack.push_back({*crit, lvl + 1});
                    }
                }
            }
        }
        d["full_lineage"] = full_lineage;

        // Notable settlements (oldest + largest, up to 10) and key cross-water migrations within this people.
        Array notable_places;
        std::vector<const core::Group *> by_pop = my_groups;
        std::sort(by_pop.begin(), by_pop.end(),
                  [](const core::Group *a, const core::Group *b) { return a->population > b->population; });
        std::vector<const core::Group *> by_age = my_groups;
        std::sort(by_age.begin(), by_age.end(),
                  [](const core::Group *a, const core::Group *b) { return a->founded_years < b->founded_years; });
        std::unordered_set<int32_t> picked_g;
        auto push_place = [&](const core::Group *cg) {
            if (!cg || !picked_g.insert(cg->id).second) return;
            Dictionary pl;
            pl["id"] = cg->id;
            pl["name"] = String::utf8(group_display_name(*cg).c_str());
            pl["founded_years"] = cg->founded_years;
            pl["year_num"] = display_year(cg->founded_years);
            pl["population"] = cg->population;
            pl["rank"] = cg->rank;
            pl["direction"] = dir_of(cg->cell);
            notable_places.push_back(pl);
        };
        for (size_t i = 0; i < std::min<size_t>(3, by_age.size()); ++i) push_place(by_age[i]);
        for (size_t i = 0; i < std::min<size_t>(7, by_pop.size()); ++i) push_place(by_pop[i]);
        d["notable_places"] = notable_places;

        // Highlight up to 4 notable long-distance or cross-water founding jumps within this people
        // when few cultural branches exist, avoiding double-stacked radial lines at planetary scale.
        if (branch_list.size() < 3) {
            struct Jump {
                const core::Group *parent;
                const core::Group *child;
                double dist_km;
                bool across;
            };
            std::vector<Jump> jumps;
            for (const core::Group *cg : my_groups) {
                if (cg->parent < 0) continue;
                const core::Group *pg = so.group(cg->parent);
                if (!pg || pg->cell < 0 || cg->cell < 0 || pg->cell >= cells || cg->cell >= cells) continue;
                const double km = surface_distance_km(s.grid->center(pg->cell), s.grid->center(cg->cell), s.params.radius_km);
                const bool across = water_between_cells(s, pg->cell, cg->cell);
                if (across || km >= 180.0) jumps.push_back({pg, cg, km, across});
            }
            std::sort(jumps.begin(), jumps.end(), [](const Jump &a, const Jump &b) {
                if (a.across != b.across) return a.across > b.across;
                return a.dist_km > b.dist_km;
            });
            for (size_t i = 0; i < std::min<size_t>(4, jumps.size()); ++i) {
                const Jump &j = jumps[i];
                std::string lbl = group_display_name(*j.parent) + " → " + group_display_name(*j.child);
                if (j.across) lbl += " (across water)";
                links.push_back(make_endpoint_link("migration", dir_of(j.parent->cell), dir_of(j.child->cell),
                                                   j.child->founded_years, lbl, j.across, false, "settlement", j.child->id));
            }
        }

        // Contacts & recorded inter-people paths (solid recorded paths!).
        Array contacts_arr;
        for (const core::Contact &c : so.contacts) {
            if (c.a != p->id && c.b != p->id) continue;
            const int32_t other = (c.a == p->id) ? c.b : c.a;
            const core::People *oq = so.people_of(other);
            if (!oq) continue;
            const std::string oname = core::people_label(so, sp, other);
            PackedVector3Array pts;
            for (int32_t cell : c.path) {
                if (cell >= 0 && cell < cells) pts.push_back(dir_of(cell));
            }
            Dictionary cd;
            cd["other_id"] = other;
            cd["other_name"] = String::utf8(oname.c_str());
            cd["met_years"] = c.met_years;
            cd["year_num"] = display_year(c.met_years);
            cd["current"] = c.current;
            cd["sea"] = c.sea;
            cd["state"] = static_cast<int>(c.state);
            cd["war"] = c.war;
            cd["war_since"] = c.war_since;
            cd["war_ended_years"] = c.war_ended_years;
            cd["raids"] = c.raids;
            cd["reunions"] = c.reunions;
            cd["has_recorded_path"] = pts.size() >= 2;
            cd["direction"] = to_godot(oq->home);
            contacts_arr.push_back(cd);

            if (pts.size() >= 2) {
                std::string lbl = "Recorded route to " + oname + (c.sea ? " (by sea)" : " (overland)");
                links.push_back(make_recorded_path_link("contact", pts, c.met_years, lbl, c.sea, c.current,
                                                        "people", other));
            }
        }
        d["contacts"] = contacts_arr;

        // Abandoned / ruined sites of this people.
        Array p_ruins;
        for (size_t i = 0; i < so.marks.size(); ++i) {
            const core::Mark &m = so.marks[i];
            if (m.people != p->id) continue;
            Dictionary rm;
            rm["key"] = String(atlas_ruin_key(m).c_str());
            rm["index"] = static_cast<int64_t>(i);
            rm["name"] = String::utf8(ruin_display_name(s, m).c_str());
            rm["years"] = m.years;
            rm["year_num"] = display_year(m.years);
            rm["kind_name"] = String(mark_kind_name(m.kind));
            rm["cause_name"] = String(ruin_cause_name(m.cause));
            rm["direction"] = dir_of(m.cell);
            rm["clue"] = String::utf8(m.clue.c_str());
            p_ruins.push_back(rm);
        }
        d["ruins"] = p_ruins;

        // Chronological timeline events for this people.
        std::vector<Dictionary> events;
        if (p->parent < 0) {
            events.push_back(make_event(p->founded_years, "founding", 3, "First communities of " + pname,
                                        "The story of " + pname + " began in their homeland.", "", "", true, home_dir,
                                        "people", p->id));
        } else {
            std::string cause = (p->barrier.empty() || p->barrier == "distance")
                                    ? "Long separation from " + p->origin + " by distance."
                                    : capitalize_first(p->barrier) + " lay between them and " + p->origin + ".";
            events.push_back(make_event(p->founded_years, "divergence", 3, "Became a people of their own",
                                        pname + " parted from " + p->origin + " and formed their own speech and customs.",
                                        cause, "", true, home_dir, "people", p->id, "people", p->parent));
        }

        for (const core::People *cq : branch_list) {
            const std::string cq_name = core::people_label(so, sp, cq->id);
            std::string cause = (cq->barrier.empty() || cq->barrier == "distance")
                                    ? "Distance set them apart."
                                    : capitalize_first(cq->barrier) + " separated them.";
            events.push_back(make_event(cq->founded_years, "divergence", 3, cq_name + " branched off",
                                        "Outlying communities of " + pname + " diverged to become " + cq_name + ".",
                                        cause, "", true, to_godot(cq->home), "people", cq->id, "people", cq->id));
        }

        if (p->sail_since >= 0.0) {
            events.push_back(make_event(p->sail_since, "discovery", 3, "Learned open-sea seafaring",
                                        pname + " began sailing out of sight of land.", "", "", true, heart_dir,
                                        "sail", p->id));
        }
        if (p->culture.polity != core::culture::Polity::Bands && p->culture.polity_since > 0.0) {
            events.push_back(make_event(p->culture.polity_since, "prosperity", 2,
                                        std::string("Adopted ") + core::culture::polity_name(p->culture.polity),
                                        p->culture.polity_why.empty() ? "Political coordination deepened." : capitalize_first(p->culture.polity_why) + ".",
                                        p->culture.polity_why, "", true, heart_dir, "polity", p->id));
        }
        for (int b = 0; b < core::culture::kBeliefs; ++b) {
            if (p->culture.belief_since[static_cast<size_t>(b)] >= 0.0) {
                events.push_back(make_event(p->culture.belief_since[static_cast<size_t>(b)], "myth", 2,
                                            std::string("Belief took hold: ") + core::culture::belief_name(b),
                                            core::culture::belief_does(b), "", "", true, heart_dir, "belief", b));
            }
        }

        // Permanent Chronicle Annals for this people (first per practice/kind to stay focused, capped at 40).
        std::unordered_set<uint32_t> seen_pk;
        int annal_added = 0;
        for (size_t i = 0; i < so.annals.size() && annal_added < 40; ++i) {
            const auto &a = so.annals[i];
            if (a.people != p->id) continue;
            const uint32_t pk = (static_cast<uint32_t>(a.practice) << 8) | static_cast<uint32_t>(a.kind);
            if (!seen_pk.insert(pk).second) continue;
            events.push_back(annal_to_event(s, i, a));
            ++annal_added;
        }

        // Record entries about this people.
        for (const auto &e : so.record) {
            if (e.people != p->id && !(p->id == 0 && e.people < 0 && e.kind == core::RecordKind::Arrival)) continue;
            Dictionary ev = make_event(e.years, record_category(e.kind), record_importance(e.kind), e.title, e.text,
                                       e.cause, e.effect, e.has_place, to_godot(e.place), "record", e.id, "event", e.id);
            ev["cause_record"] = e.cause_record;
            ev["has_before"] = e.has_before;
            ev["before_people"] = e.before_people;
            ev["has_after"] = e.has_after;
            ev["after_people"] = e.after_people;
            events.push_back(ev);
        }

        // Myths of this people.
        for (const core::Myth &m : so.myths) {
            if (m.people != p->id) continue;
            events.push_back(make_event(m.years, "myth", 2, m.title, m.story, "", m.effect, true, to_godot(m.place),
                                        "myth", m.id));
        }

        // Contacts: meetings and wars.
        for (const core::Contact &c : so.contacts) {
            if (c.a != p->id && c.b != p->id) continue;
            const int32_t other = (c.a == p->id) ? c.b : c.a;
            const core::People *oq = so.people_of(other);
            if (!oq) continue;
            const std::string oname = core::people_label(so, sp, other);
            const Vector3 at = !c.path.empty() && c.path[c.path.size() / 2] >= 0 && c.path[c.path.size() / 2] < cells
                                   ? dir_of(c.path[c.path.size() / 2])
                                   : to_godot(oq->home);
            events.push_back(make_event(c.met_years, "prosperity", 2, "First contact with " + oname,
                                        pname + " met " + oname + (c.sea ? " by sea." : " overland."), "", "", true,
                                        at, "contact", other, "people", other));
            if (c.war_since >= 0.0) {
                events.push_back(make_event(c.war_since, "conflict", 3, "War with " + oname,
                                            "Conflict broke out over shared land with " + oname + ".", "", "", true,
                                            to_godot(c.war_place), "war", other, "people", other));
            }
        }

        // Abandoned sites of this people.
        for (size_t i = 0; i < so.marks.size(); ++i) {
            const core::Mark &m = so.marks[i];
            if (m.people != p->id) continue;
            const std::string rkey = atlas_ruin_key(m);
            const std::string rname = ruin_display_name(s, m);
            events.push_back(make_event(m.years, "abandonment", 2, rname,
                                        m.clue.empty() ? std::string("Ended after ") + ruin_cause_name(m.cause) + "." : m.clue,
                                        std::string("Recorded cause: ") + ruin_cause_name(m.cause) + ".", "", true,
                                        dir_of(m.cell), "ruin", -1, "ruin", -1, rkey, rkey));
        }

        sort_events_chronological(events);
        Array ev_arr;
        for (const auto &ev : events) ev_arr.push_back(ev);
        d["events"] = ev_arr;
        d["links"] = links;

        // Recorded historical population points from ChartSlice.
        Array chart_pts;
        for (const auto &sl : so.chart_slices) {
            for (const auto &ce : sl.peoples) {
                if (ce.id == p->id) {
                    Dictionary pt;
                    pt["years"] = sl.years;
                    pt["year_num"] = display_year(sl.years);
                    pt["population"] = static_cast<double>(ce.population);
                    chart_pts.push_back(pt);
                    break;
                }
            }
        }
        d["recorded_population"] = chart_pts;

        // Concise, strictly factual summary.
        std::ostringstream sum;
        if (p->parent < 0) {
            sum << capitalize_first(pname) << " are the founding people of this world (year "
                << display_year(p->founded_years) << ").";
        } else {
            sum << "Parted from " << p->origin << " in year " << display_year(p->founded_years);
            if (!p->barrier.empty() && p->barrier != "distance") {
                sum << ", separated by " << p->barrier << ".";
            } else {
                sum << " across long distance.";
            }
        }
        if (alive) {
            sum << " Today they live as " << core::life_way_name(p->way) << " across " << my_groups.size()
                << (my_groups.size() == 1 ? " settlement" : " settlements") << " ("
                << format_int(std::llround(total_pop)) << " people).";
        } else {
            sum << " No living settlements of " << pname << " remain as of year " << display_year(s.era_years) << ".";
        }
        if (!branch_list.empty()) {
            sum << " Their lineage later diverged into " << branch_list.size()
                << (branch_list.size() == 1 ? " descendant people." : " descendant peoples.");
        } else if (p->sail_since >= 0.0) {
            sum << " They learned open-sea sailing in year " << display_year(p->sail_since) << ".";
        }
        d["summary"] = String::utf8(sum.str().c_str());

        PackedStringArray limits;
        limits.push_back("Solid lines show recorded inter-people contact routes; dashed arcs connect known homelands or settlements without an exact travel path.");
        limits.push_back("Historical borders are not snapshotted by century; the map shows current territory while filtering recorded milestones by year.");
        if (!alive) {
            limits.push_back("The exact year the last settlement vanished is only known if a ruin or record entry survives.");
        }
        d["limits"] = limits;
        return d;
    }

    // =========================================================================
    // 3. ABANDONED SITE / RUIN DOSSIER
    // =========================================================================
    if (kind == "ruin") {
        size_t found_idx = so.marks.size();
        for (size_t i = 0; i < so.marks.size(); ++i) {
            if (atlas_ruin_key(so.marks[i]) == ruin_key_req) {
                found_idx = i;
                break;
            }
        }
        if (found_idx >= so.marks.size()) return {};
        const core::Mark &m = so.marks[found_idx];
        const Vector3 m_dir = dir_of(m.cell);
        const std::string rname = ruin_display_name(s, m);
        const std::string p_name = core::people_label(so, sp, m.people);
        const core::Group *lg = m.group >= 0 ? so.group(m.group) : nullptr;
        const double age = std::max(0.0, s.era_years - m.years);
        const core::ruins::StageAt house = core::ruins::ruin_stage(age, m.material, m.reclaim);

        bool people_alive = false;
        for (const core::Group &g : so.groups) {
            if (g.people == m.people) {
                people_alive = true;
                break;
            }
        }

        Dictionary d;
        d["valid"] = true;
        d["kind"] = String("ruin");
        d["key"] = String(ruin_key_req.c_str());
        d["id"] = String(ruin_key_req.c_str());
        d["name"] = String::utf8(rname.c_str());
        d["alive"] = false;
        d["years"] = m.years;
        d["year_num"] = display_year(m.years);
        d["era_years"] = s.era_years;
        d["current_year"] = display_year(s.era_years);
        d["direction"] = m_dir;
        d["cell"] = m.cell;
        d["mark_kind"] = static_cast<int>(m.kind);
        d["kind_name"] = String(mark_kind_name(m.kind));
        d["cause"] = static_cast<int>(m.cause);
        d["cause_name"] = String(ruin_cause_name(m.cause));
        d["burned"] = m.burned;
        d["material_name"] = String(core::ruins::material_name(m.material));
        d["homes"] = m.homes;
        d["level"] = m.level;
        d["stage"] = static_cast<int>(house.stage);
        d["left"] = String::utf8(core::ruins::ruin_left(m, s.era_years).c_str());
        d["clue"] = String::utf8(m.clue.c_str());
        d["people"] = m.people;
        d["people_name"] = String::utf8(p_name.c_str());
        d["people_alive"] = people_alive;
        d["group"] = m.group;
        d["group_alive"] = lg != nullptr;
        d["group_name"] = lg ? String::utf8(group_display_name(*lg).c_str()) : String();
        d["group_direction"] = lg ? dir_of(lg->cell) : Vector3();
        d["toward_direction"] = dir_of(m.toward);
        d["later_years"] = m.later_years;
        d["later_people"] = m.later_people;
        d["later_people_name"] =
            m.later_people >= 0 ? String::utf8(core::people_label(so, sp, m.later_people).c_str()) : String();
        d["record_id"] = m.record;

        Array links;
        if (lg && m.kind == core::MarkKind::OldVillage) {
            links.push_back(make_endpoint_link("flood_move", m_dir, dir_of(lg->cell), m.years,
                                               "Relocated uphill to " + group_display_name(*lg), false, true,
                                               "settlement", lg->id));
        }
        if (const core::People *mp = so.people_of(m.people)) {
            links.push_back(make_endpoint_link("origin", to_godot(mp->home), m_dir, m.years,
                                               p_name + " homeland → site", false, false, "people", mp->id));
        }
        d["links"] = links;

        std::vector<Dictionary> events;
        // Walk linked record causal chain if still present in Society::record.
        int32_t rid = m.record;
        int hops = 0;
        std::unordered_set<int32_t> seen_r;
        bool has_ending_record = false;
        while (rid >= 0 && hops < 6 && seen_r.insert(rid).second) {
            auto it = rec_by_id.find(rid);
            if (it == rec_by_id.end()) break;
            const core::RecordEntry *re = it->second;
            if (hops == 0) has_ending_record = true;
            Dictionary ev = make_event(re->years, record_category(re->kind), 3 - std::min(hops, 1), re->title, re->text,
                                       re->cause, re->effect, re->has_place, to_godot(re->place), "record", re->id,
                                       "event", re->id);
            ev["cause_record"] = re->cause_record;
            events.push_back(ev);
            rid = re->cause_record;
            ++hops;
        }
        if (!has_ending_record) {
            const std::string detail = !m.clue.empty()
                                           ? m.clue
                                           : (std::string("Site of ") + p_name + " ended by " + ruin_cause_name(m.cause) + ".");
            events.push_back(make_event(m.years, "abandonment", 3, rname, detail,
                                        std::string("Recorded cause: ") + ruin_cause_name(m.cause) + ".", "", true,
                                        m_dir, "ruin", -1, "", -1, ruin_key_req));
        }
        if (m.later_years >= 0.0 && m.later_people >= 0) {
            const std::string lp = core::people_label(so, sp, m.later_people);
            events.push_back(make_event(m.later_years, "founding", 2, "Later settled nearby by " + lp,
                                        "Communities of " + lp + " later settled beside the older site.", "", "", true,
                                        m_dir, "later", m.later_people, "people", m.later_people));
        }
        sort_events_chronological(events);
        Array ev_arr;
        for (const auto &ev : events) ev_arr.push_back(ev);
        d["events"] = ev_arr;

        std::ostringstream sum;
        if (m.kind == core::MarkKind::OldVillage) {
            sum << "Old riverbank site of " << p_name << ", left in year " << display_year(m.years)
                << " after a flood";
            if (lg) sum << " when " << group_display_name(*lg) << " rebuilt uphill";
            sum << ".";
        } else {
            sum << capitalize_first(mark_kind_name(m.kind)) << " site of " << p_name << " ("
                << m.homes << (m.homes == 1 ? " home" : " homes") << ", " << core::ruins::material_name(m.material)
                << "), ended in year " << display_year(m.years) << " after a " << ruin_cause_name(m.cause) << ".";
        }
        const std::string left = core::ruins::ruin_left(m, s.era_years);
        if (!left.empty()) sum << " Today: " << left << ".";
        if (m.later_years >= 0.0 && m.later_people >= 0) {
            sum << " Settlers of " << core::people_label(so, sp, m.later_people) << " later built nearby in year "
                << display_year(m.later_years) << ".";
        }
        d["summary"] = String::utf8(sum.str().c_str());

        PackedStringArray limits;
        limits.push_back("Ruins preserve material, cause, year, and surviving works; the original founding date of an abandoned settlement is not kept once its group ends.");
        d["limits"] = limits;
        return d;
    }

    // =========================================================================
    // 4. RECORDED EVENT DOSSIER
    // =========================================================================
    if (kind == "event") {
        auto it = rec_by_id.find(id);
        if (it == rec_by_id.end()) return {};
        const core::RecordEntry *re = it->second;
        const Vector3 dir = to_godot(re->place);

        // Find nearest living settlement to the event's place (if any).
        int32_t nearest_g = -1;
        std::string nearest_name;
        if (re->has_place) {
            double best_ang = 0.03;  // ~190 km on Earth
            for (const core::Group &g : so.groups) {
                if (g.cell < 0 || g.cell >= cells) continue;
                const double ang = std::acos(std::clamp(core::dot(core::normalize(re->place),
                                                                  core::normalize(s.grid->center(g.cell))),
                                                        -1.0, 1.0));
                if (ang < best_ang) {
                    best_ang = ang;
                    nearest_g = g.id;
                    nearest_name = group_display_name(g);
                }
            }
        }

        Dictionary d;
        d["valid"] = true;
        d["kind"] = String("event");
        d["id"] = re->id;
        d["name"] = String::utf8(re->title.c_str());
        d["years"] = re->years;
        d["year_num"] = display_year(re->years);
        d["era_years"] = s.era_years;
        d["current_year"] = display_year(s.era_years);
        d["category"] = String(record_category(re->kind));
        d["has_place"] = re->has_place;
        d["direction"] = dir;
        d["text"] = String::utf8(re->text.c_str());
        d["cause"] = String::utf8(re->cause.c_str());
        d["effect"] = String::utf8(re->effect.c_str());
        d["next"] = String::utf8(re->next.c_str());
        d["people"] = re->people;
        d["people_name"] = re->people >= 0 ? String::utf8(core::people_label(so, sp, re->people).c_str()) : String();
        d["nearest_group"] = nearest_g;
        d["nearest_group_name"] = String::utf8(nearest_name.c_str());
        d["has_before"] = re->has_before;
        d["before_people"] = re->before_people;
        d["has_after"] = re->has_after;
        d["after_people"] = re->after_people;

        // Causal chain (backward via cause_record, plus direct downstream effects).
        std::vector<Dictionary> events;
        Array links;
        int32_t cur_id = re->id;
        Vector3 prev_dir = dir;
        bool prev_has = re->has_place;
        std::unordered_set<int32_t> seen_r;
        int hops = 0;
        while (cur_id >= 0 && hops < 6 && seen_r.insert(cur_id).second) {
            auto cit = rec_by_id.find(cur_id);
            if (cit == rec_by_id.end()) break;
            const core::RecordEntry *ce = cit->second;
            const Vector3 cdir = to_godot(ce->place);
            Dictionary ev = make_event(ce->years, record_category(ce->kind), hops == 0 ? 3 : 2, ce->title, ce->text,
                                       ce->cause, ce->effect, ce->has_place, cdir, "record", ce->id, "event", ce->id);
            ev["cause_record"] = ce->cause_record;
            events.push_back(ev);
            if (hops > 0 && prev_has && ce->has_place && prev_dir.angle_to(cdir) > 1e-4) {
                links.push_back(make_endpoint_link("causal", cdir, prev_dir, ce->years,
                                                   ce->title + " → consequence", false, true, "event", ce->id));
            }
            prev_dir = cdir;
            prev_has = ce->has_place;
            cur_id = ce->cause_record;
            ++hops;
        }
        // Direct downstream entries pointing to this record.
        for (const core::RecordEntry &oe : so.record) {
            if (oe.cause_record != re->id || !seen_r.insert(oe.id).second) continue;
            const Vector3 odir = to_godot(oe.place);
            events.push_back(make_event(oe.years, record_category(oe.kind), 2, oe.title, oe.text, oe.cause, oe.effect,
                                        oe.has_place, odir, "record", oe.id, "event", oe.id));
            if (re->has_place && oe.has_place && dir.angle_to(odir) > 1e-4) {
                links.push_back(make_endpoint_link("causal", dir, odir, oe.years,
                                                   "Led to: " + oe.title, false, true, "event", oe.id));
            }
        }
        sort_events_chronological(events);
        Array ev_arr;
        for (const auto &ev : events) ev_arr.push_back(ev);
        d["events"] = ev_arr;
        d["links"] = links;

        std::string sum = "Year " + std::to_string(display_year(re->years)) + ": " + re->text;
        if (!re->cause.empty()) sum += " " + re->cause;
        d["summary"] = String::utf8(sum.c_str());

        PackedStringArray limits;
        limits.push_back("Causal links appear only when explicitly recorded in the simulation's record chain.");
        d["limits"] = limits;
        return d;
    }

    return {};
}
