// How a people's places look: see sim/look.h for the rules.
#include "societas/sim/look.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "societas/sim/economy.h"
#include "society_internal.h"

namespace societas {

using namespace detail;

namespace {

constexpr uint64_t kChannel = 0x100C;  // the seeded numbers' channel for looks
enum Trait : uint64_t { kTraitHue = 1, kTraitWash = 2, kTraitTrim = 3 };

double wrap01(double v) {
    v -= std::floor(v);
    return v >= 1.0 ? 0.0 : v;
}

// The land a people's villages stand on, weighted by how many live there.
struct Land {
    double rain = 600.0, temp = 15.0;  // temperate when nothing says otherwise
    bool stone = false;                // most of its villages build in stone
    // Capabilities You Can See: the share of its people living where stone is
    // dressed (masonry), and where tiles are fired for the roofs (masonry and pottery).
    double masonry = 0.0, tiles = 0.0;
};

Land land_of(const Society &s, SocietyWorld &world, const People &p) {
    const int cells = world.grid().cell_count();
    auto gather = [&](bool settled_only, Land &out) {
        double w_sum = 0.0, rain = 0.0, temp = 0.0, mason = 0.0, tile = 0.0;
        int villages = 0, stone = 0;
        for (const Group &g : s.groups) {
            if (g.people != p.id || g.cell < 0 || g.cell >= cells) continue;
            if (settled_only && g.survival.mobile()) continue;
            const LandYield &y = world.land(g.cell);
            if (!y.land) continue;
            const double w = std::max(g.population, 1.0);
            w_sum += w;
            rain += w * y.rain_mm;
            temp += w * y.temp_c;
            ++villages;
            stone += g.culture.stone != 0u;
            mason += w * (g.culture.uses(culture::kMasonry) ? 1.0 : 0.0);
            tile += w * (g.culture.uses(culture::kMasonry) && g.culture.uses(culture::kPottery) ? 1.0 : 0.0);
        }
        if (villages == 0) return false;
        out.rain = rain / w_sum;
        out.temp = temp / w_sum;
        out.stone = 2 * stone > villages;
        out.masonry = mason / w_sum;
        out.tiles = tile / w_sum;
        return true;
    };
    Land land;
    if (gather(true, land) || gather(false, land)) return land;
    const int c = world.grid().cell_at(p.home);
    if (c >= 0 && c < cells) {
        const LandYield &y = world.land(c);
        if (y.land) {
            land.rain = y.rain_mm;
            land.temp = y.temp_c;
        }
    }
    return land;
}

look::Wall wall_of(const Land &l) {
    const double forest = economy::forest_index(l.rain, l.temp);
    if (l.stone || l.masonry >= look::kBuiltShare || (forest < 0.25 && l.rain >= 350.0)) return look::kStone;
    if (forest < 0.25) return look::kMudbrick;
    if (forest >= 0.6 && l.temp < 8.0) return look::kTimber;
    return look::kDaub;
}

look::Roofing roofing_of(const Land &l) {
    const double forest = economy::forest_index(l.rain, l.temp);
    // Fired tiles where kilns and masons work together (not on flat earth roofs in the dry).
    if (l.tiles >= look::kBuiltShare && l.rain >= 350.0) return look::kTile;
    if (l.temp < 0.0 && l.rain >= 300.0) return look::kTurf;
    if (forest >= 0.5 && l.temp < 6.0) return look::kShingle;
    if (l.rain < 350.0) return look::kEarth;
    return look::kThatch;
}

look::Roof roof_of(const Land &l, LifeWay way) {
    if (l.temp < 2.0) return look::kSteep;
    if (l.rain < 350.0 && l.temp >= 10.0) return look::kFlat;
    if (l.temp >= 18.0 || way == LifeWay::Herders || way == LifeWay::Foragers) return look::kRound;
    return look::kGable;
}

// What lineage gives: the colours and the roof form a people keeps.
struct Lineage {
    double hue = 0.0, wash = 0.5, trim = 0.5;
    look::Roof roof = look::kGable;
    int32_t roof_from = -1;
    double drift = 0.0;
    bool done = false;
};

}  // namespace

std::vector<PeopleLook> people_looks(const Society &s, SocietyWorld &world, double now_years) {
    const uint64_t seed = world.seed();
    const size_t n = s.peoples.size();
    std::map<int32_t, size_t> index;
    for (size_t i = 0; i < n; ++i) index[s.peoples[i].id] = i;

    std::vector<Land> lands(n);
    for (size_t i = 0; i < n; ++i) lands[i] = land_of(s, world, s.peoples[i]);

    auto dir_of = [&](int32_t id, uint64_t trait) {
        return 2.0 * unit(key_of(seed, kChannel, static_cast<uint64_t>(id), trait)) - 1.0;
    };
    // The first peoples' colours come from the seed, with room left to drift.
    auto root_of = [&](int32_t id, uint64_t trait) {
        const double u = unit(key_of(seed, kChannel + 1, static_cast<uint64_t>(id), trait));
        return trait == kTraitHue ? u : 0.2 + 0.6 * u;
    };

    std::vector<Lineage> line(n);
    std::vector<char> visiting(n, 0);
    // A people's lineage, its parent's first. A parent that is gone (or a
    // loop in the lines) makes the people its own root for colours and form.
    auto lineage = [&](auto &&self, size_t i) -> const Lineage & {
        Lineage &l = line[i];
        if (l.done) return l;
        const People &p = s.peoples[i];
        visiting[i] = 1;
        const auto it = p.parent >= 0 ? index.find(p.parent) : index.end();
        const bool has_parent = it != index.end() && !visiting[it->second];
        l.drift = p.parent >= 0 ? std::clamp((now_years - p.founded_years) / look::kLookYears, 0.0, 1.0) : 0.0;
        if (has_parent) {
            const Lineage &pl = self(self, it->second);
            l.hue = wrap01(pl.hue + l.drift * look::kHueSpan * dir_of(p.id, kTraitHue));
            l.wash = std::clamp(pl.wash + l.drift * look::kWashSpan * dir_of(p.id, kTraitWash), 0.0, 1.0);
            l.trim = std::clamp(pl.trim + l.drift * look::kTrimSpan * dir_of(p.id, kTraitTrim), 0.0, 1.0);
        } else {
            l.hue = root_of(p.id, kTraitHue);
            l.wash = root_of(p.id, kTraitWash);
            l.trim = root_of(p.id, kTraitTrim);
        }
        if (has_parent && l.drift < look::kKeepForm) {
            const Lineage &pl = line[it->second];
            l.roof = pl.roof;
            l.roof_from = pl.roof_from;
        } else {
            l.roof = roof_of(lands[i], p.way);
            l.roof_from = p.id;
        }
        visiting[i] = 0;
        l.done = true;
        return l;
    };
    for (size_t i = 0; i < n; ++i) lineage(lineage, i);

    std::vector<PeopleLook> out(n);
    for (size_t i = 0; i < n; ++i) {
        const People &p = s.peoples[i];
        PeopleLook &k = out[i];
        k.people = p.id;
        k.roof = line[i].roof;
        k.roof_from = line[i].roof_from;
        k.wall = wall_of(lands[i]);
        k.roofing = roofing_of(lands[i]);
        k.wash = static_cast<float>(line[i].wash);
        k.hue = static_cast<float>(line[i].hue);
        k.trim_light = static_cast<float>(line[i].trim);
        k.drift = static_cast<float>(line[i].drift);
        for (int q = 0; q < culture::kPractices; ++q) {
            const int32_t from = p.culture.learned_from[q];
            if (p.culture.practice_since[q] >= 0.0 && from >= 0 && from != p.id) k.practice_from[q] = from;
        }
    }

    // Strangers kept apart: peoples in contact that are not close kin and
    // match in both hue and trim lightness. The later (higher id) is pushed.
    std::vector<std::pair<size_t, size_t>> strangers;  // indices, a before b
    for (const Contact &c : s.contacts) {
        const auto a = index.find(c.a), b = index.find(c.b);
        if (a == index.end() || b == index.end() || c.a == c.b) continue;
        if (speech_apart(s, c.a, c.b, now_years) < culture::kParted) continue;
        strangers.emplace_back(std::min(a->second, b->second), std::max(a->second, b->second));
    }
    std::sort(strangers.begin(), strangers.end(), [&](const auto &x, const auto &y) {
        const int32_t xa = s.peoples[x.first].id, xb = s.peoples[x.second].id, ya = s.peoples[y.first].id, yb = s.peoples[y.second].id;
        return xa != ya ? xa < ya : xb < yb;
    });
    auto hue_gap = [](double a, double b) {
        const double d = std::fabs(a - b);
        return std::min(d, 1.0 - d);
    };
    auto matches = [&](const PeopleLook &a, const PeopleLook &b) {
        return hue_gap(a.hue, b.hue) < look::kHueApart && std::fabs(a.trim_light - b.trim_light) < look::kTrimApart;
    };
    constexpr int kPasses = 12;
    for (int pass = 0; pass <= kPasses; ++pass) {
        bool moved = false;
        for (const auto &[ia, ib] : strangers) {
            const PeopleLook &a = out[ia];
            PeopleLook &b = out[ib];
            if (!matches(a, b)) continue;
            moved = true;
            if (pass < kPasses) {
                // Away from the other, round the wheel (level hues go forward).
                double d = b.hue - a.hue;
                d -= std::round(d);
                b.hue = static_cast<float>(wrap01(b.hue + (d < 0.0 ? -look::kHueStep : look::kHueStep)));
            } else {
                // Hues crowded round the wheel: part them in lightness instead.
                const double up = a.trim_light + look::kTrimStep;
                b.trim_light = static_cast<float>(up <= 1.0 ? up : a.trim_light - look::kTrimStep);
            }
        }
        if (!moved) break;
    }

    // The accent: the colour of the trading partner it knows best, else its own turned half way round.
    for (size_t i = 0; i < n; ++i) {
        const People &p = s.peoples[i];
        PeopleLook &k = out[i];
        double best = culture::kBorrowWord;
        int32_t from = -1;
        for (const Contact &c : s.contacts) {
            if (c.a != p.id && c.b != p.id) continue;
            const int32_t other = c.a == p.id ? c.b : c.a;
            if (index.find(other) == index.end() || other == p.id) continue;
            const double f = c.culture.familiar;
            if (f >= best && (from < 0 || f > best || other < from)) {
                best = f;
                from = other;
            }
        }
        k.accent_from = from;
        k.accent_hue = from >= 0 ? out[index[from]].hue : static_cast<float>(wrap01(k.hue + 0.5));
    }
    return out;
}

}  // namespace societas
