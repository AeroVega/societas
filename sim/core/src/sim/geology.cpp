#include "society_internal.h"

#include <algorithm>
#include <cmath>

namespace societas {
using namespace economy;

void Society::save_finds(ByteWriter &w) const {
    w.put<uint32_t>(static_cast<uint32_t>(finds.size()));
    for (const Find &f : finds) {
        w.put(f.people);
        w.put(f.cell);
        w.put(f.good);
    }
}

bool Society::load_finds(ByteReader &r, int cells) {
    uint32_t n = 0;
    if (!r.get(n) || n > r.remaining() / 12 || n > 1000000) return false;
    finds.resize(n);
    for (Find &f : finds)
        if (!r.get(f.people) || !people_of(f.people) || !r.get(f.cell) || f.cell < 0 || f.cell >= cells ||
            !r.get(f.good) || !is_mineral(f.good)) return false;
    return true;
}

void SocietyWorld::set_overburden(const Society &s) {
    const auto changes = land_changes(s);
    overburden_ = {changes.begin(), changes.end()};
}

// Bedrock follows the pre-stroke relief. A cut can uncover a bed but cannot
// change its grade. River gravel and the thickness of cover follow today's water.
SocietyWorld::Outcrop SocietyWorld::outcrop(int c, double river_ratio) {
    if (!drainage_.land[c]) return {};
    // Sandbox and Chronicles: a bed the player laid (close under the surface,
    // its stain showing) or took away. Finding it is still the people's work.
    if (const SourceEdit *edit = source(c); edit && edit->mineral != -1) {
        if (edit->mineral < 0) return {};
        return {edit->mineral, edit->mineral, -12.0};
    }
    auto change = [&](int i) {
        auto it = overburden_.find(i);
        return it == overburden_.end() ? 0.0 : it->second;
    };
    auto height = [&](int i) { return elevation_[i] - sea_ - change(i); };
    const double h = height(c);
    double relief = 0, high = h, low = h;
    for (int e = grid_->neighbor_begin(c); e < grid_->neighbor_end(c); ++e) {
        const double z = height(grid_->neighbor(e));
        high = std::max(high, z);
        low = std::min(low, z);
        relief = std::max(relief, std::abs(z - h));
    }
    const auto &y = land(c);
    const double slope = relief / cell_km_;
    const double vent = ground_ && !ground_->volcanic.empty() ? ground_->volcanic[c] : 0;
    const bool upland = h > 850 || slope > 9;
    const bool basin = h <= low + 12 && high > h + 25;
    // Uplifted shelf proxy. Broad sedimentary benches below higher rock
    // and dry enclosed basins preserve layers even away from today's sea.
    const bool layers = (h < 950 && high > h + 90 && slope < 22) || (basin && y.rain_mm < 500);
    const auto &p = grid_->center(c);
    auto field = [&](uint64_t tag, double km) {
        auto bin = [&](double v) { return uint64_t((v + 1.0) * radius_km_ / km); };
        return detail::unit(detail::key_of(seed_ ^ tag, bin(p.x), bin(p.y), bin(p.z)));
    };
    const double belt = field(0xBED, 155);
    int kind = -1;
    if (vent >= 0.48) kind = kSulfur;
    else if (y.coast && slope > 3 && y.rain_mm < 1200) kind = kGuano;
    else if (y.river && high > h + 140 && slope > 2) kind = kGold;
    else if (layers && belt < 0.48) kind = kCoal;
    else if (vent > 0.08 || (upland && belt < 0.35)) kind = kCopper;
    else if (upland && belt < 0.72) kind = kIron;
    else if (upland && slope > 6) kind = belt < 0.90 ? kLead : kSilver;
    else if (y.salt && !y.coast && y.rain_mm < 500) return {kSalt, kSalt, 0};
    if (kind < 0) return {};

    // Thin staining extends beyond workable material. Independent weathering
    // can hide a rich vein. A high bank cuts deeper than a flat floodplain.
    const double grade = 0.55 * field(0xACE, 75) + 0.45 * detail::unit(detail::key_of(seed_, c, kind, 17));
    const double cut = y.river ? (slope > 3 ? 48 : -20) * std::clamp(river_ratio, 0.0, 3.0) : 0;
    const double cover = change(c) + 125 * detail::unit(detail::key_of(seed_, c, kind, 19))
                         - 58 - std::min(30.0, slope) - cut;
    int sign = grade >= 0.48 && cover <= 0 ? kind : -1;
    if (std::binary_search(salt_cells_.begin(), salt_cells_.end(), c)) sign = kSalt;
    return {grade >= 0.59 ? kind : -1, sign, cover};
}

namespace detail {
static void remember_find(Ctx &x, const Group &g, int c, int k, bool seen) {
    static const char *uses[] = {"shape copper into cutting tools", "forge iron edges for tools",
        "spread guano over the fields", "weight fishing nets with lead", "work silver into ornaments",
        "hammer gold into jewellery", "burn coal in place of firewood", "fumigate grain stores with sulfur"};
    static const char *marks[] = {"a green stain", "a rust-red band", "a white streak on the cliff",
        "a blue-grey vein", "a bright vein", "ochre flecks in the gravel", "a dark seam", "a yellow crust"};
    auto &s = x.s;
    s.finds.push_back({g.people, c, k});
    RecordEntry e;
    e.kind = RecordKind::Culture;
    e.years = x.now;
    e.people = g.people;
    e.has_place = true;
    e.place = x.world.grid().center(c);
    e.title = sentence(good_name(k)) + " near " + town(g);
    e.text = sentence(who(x, g.people)) + " found " + good_name(k) + " while working near " + town_in(g) + ".";
    e.cause = seen ? "They followed " + std::string(marks[k - kCopper]) + " and tested what lay beneath."
                   : "Digging reached a layer hidden from sight.";
    e.effect = "They can " + std::string(uses[k - kCopper]) + " and trade the surplus.";
    Voice v;
    v.id = s.next_voice++;
    v.years = x.now;
    v.people = g.people;
    v.group = g.id;
    v.place = e.place;
    v.where = town(g);
    v.role = VoiceRole::Elder;
    v.topic = VoiceTopic::Trade;
    v.speaker = person_name(x.world.seed(), key_of(x.world.seed(), g.people, c, k));
    const std::string good = good_name(k);
    v.text = least_told(s, g.id, {"We brought " + good + " home. Now we can " + uses[k - kCopper] + ".",
                                  "There was " + good + " in the next place we looked, too. We know the signs now.",
                                  "The young ones found " + good + " again, and came home singing."}, 0);
    v.truth = e.text;
    e.next = v.text + "   /   " + v.speaker + ", an elder at " + town(g);
    s.add(e);
    s.voices.push_back(std::move(v));
    if (s.voices.size() > chronicles::kKept) s.voices.erase(s.voices.begin());
}

uint32_t prospect(Ctx &x, Group &g) {
    auto &world = x.world;
    const auto &grid = world.grid();
    uint32_t worked = 0;
    const bool stone = g.culture.stone != 0;
    const bool digging = stone || g.culture.knows(culture::kCanals) || g.culture.knows(culture::kPlough);
    const bool contact = g.econ.buys != 0 || g.econ.food_in > 0 ||
        std::any_of(g.econ.last.out.begin(), g.econ.last.out.end(), [](double n) { return n > 0; });
    auto visit = [&](int c) {
        if (!knows_cell(x.s, world, c)) return;
        const auto rock = [&] {
            if (c != g.cell && x.near_rock) {
                const auto &near = *x.near_rock;
                const auto it = std::lower_bound(near.begin(), near.end(), c,
                                                 [](const auto &p, int32_t cell) { return p.first < cell; });
                if (it != near.end() && it->first == c) return it->second;
            }
            double flow = 1;
            if (world.drainage().river(c))
                flow = c == g.cell ? g.season_river :
                    world.season_weather(c, x.s.year_index(), x.s.season, x.s.season_start_years,
                                         x.s.season_end_years(), x.s.events).river;
            return world.outcrop(c, flow);
        }();
        const int k = rock.good;
        if (k < kCopper) return;
        const double cover = rock.cover;
        if (cover > (digging ? 55 : 12)) return;
        const auto &finds = x.s.finds;
        const bool known = std::any_of(finds.begin(), finds.end(), [&](const Society::Find &f) {
            return f.people == g.people && f.cell == c && f.good == k;
        });
        if (!known) {
            double chance = (digging ? 0.014 : 0.003) + (stone ? 0.012 : 0) + (contact ? 0.008 : 0);
            if (cover > 0) chance *= 0.3;
            if (c != g.cell) chance *= 0.45;
            if (k == kCoal || k == kIron) chance *= digging ? 0.65 : 0.12;
            if (unit(key_of(world.seed() ^ g.id, x.s.season, c, k)) >= chance) return;
            remember_find(x, g, c, k, rock.sign == k);
        }
        worked |= 1u << k;
    };
    visit(g.cell);
    for (int e = grid.neighbor_begin(g.cell); e < grid.neighbor_end(g.cell); ++e)
        visit(grid.neighbor(e));
    return worked;
}
}  // namespace detail
}  // namespace societas
