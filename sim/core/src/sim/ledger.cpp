#include "societas/sim/ledger.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <mutex>
#include <numeric>

#include "societas/sim/culture.h"
#include "societas/sim/economy.h"
#include "societas/sim/eon.h"
#include "societas/sim/people.h"
#include "societas/sim/peoples.h"
#include "societas/sim/society.h"
#include "societas/util/vec3.h"

namespace societas::ledger {

const char *view_name(View v) {
    switch (v) {
        case View::Population: return "Population";
        case View::Peoples: return "Peoples";
        case View::Settlements: return "Settlements";
        case View::Trade: return "Trade";
        case View::Food: return "Food";
        case View::Capabilities: return "Capabilities";
        case View::Beliefs: return "Beliefs";
        case View::Speech: return "Speech";
        case View::Conflict: return "Conflict";
        case View::Crops: return "Crops and herds";
    }
    return "";
}

uint8_t people_code(int32_t people) { return people < 0 ? 0 : static_cast<uint8_t>((people % 254) + 1); }

namespace {

uint8_t byte_of(double v) { return static_cast<uint8_t>(std::lround(std::clamp(v, 0.0, 1.0) * 255.0)); }

int32_t capabilities_in_use(const Group &g) {
    int32_t n = 0;
    for (int p = 0; p < culture::kPractices; ++p) n += g.culture.uses(p) ? 1 : 0;
    return n;
}

// The rings a place reaches on the settlements view, by rank.
int rank_reach(int32_t rank) {
    static constexpr std::array<int, 6> kReach = {0, 1, 1, 2, 3, 4};
    return kReach[static_cast<size_t>(std::clamp(rank, 0, 5))];
}

// Each cell's nearest place (an index into s.groups) over the land its peoples
// use, out to `limit(group index)` cells from the place's own: a breadth-first
// walk from every place at once. Places seeded first win ties, so the caller
// orders them (the largest first). `step` returns each cell's distance.
template <class Limit>
std::vector<int32_t> nearest_place(const Society &s, const HexGrid &grid, const std::vector<size_t> &order,
                                   Limit limit, std::vector<uint8_t> &step) {
    const int n = grid.cell_count();
    std::vector<int32_t> owner(static_cast<size_t>(n), -1);
    step.assign(static_cast<size_t>(n), 255);
    std::vector<uint8_t> used(static_cast<size_t>(n), 0);
    for (const int32_t c : s.land.cell)
        if (c >= 0 && c < n) used[static_cast<size_t>(c)] = 1;
    std::vector<int32_t> ring, next;
    for (const size_t gi : order) {
        const Group &g = s.groups[gi];
        auto seed = [&](int32_t c) {
            if (c < 0 || c >= n || owner[static_cast<size_t>(c)] >= 0) return;
            owner[static_cast<size_t>(c)] = static_cast<int32_t>(gi);
            step[static_cast<size_t>(c)] = 0;
            ring.push_back(c);
        };
        seed(g.cell);
        for (const int32_t c : g.extent) seed(c);
    }
    for (int d = 0; !ring.empty(); ++d) {
        next.clear();
        for (const int32_t c : ring) {
            const int32_t gi = owner[static_cast<size_t>(c)];
            if (d >= limit(static_cast<size_t>(gi))) continue;
            for (int k = grid.neighbor_begin(c); k < grid.neighbor_end(c); ++k) {
                const int32_t m = grid.neighbor(k);
                if (!used[static_cast<size_t>(m)] || owner[static_cast<size_t>(m)] >= 0) continue;
                owner[static_cast<size_t>(m)] = gi;
                step[static_cast<size_t>(m)] = static_cast<uint8_t>(d + 1);
                next.push_back(m);
            }
        }
        ring.swap(next);
    }
    return owner;
}

std::vector<size_t> largest_first(const Society &s, const std::vector<int32_t> &levels) {
    std::vector<size_t> order(s.groups.size());
    std::iota(order.begin(), order.end(), size_t{0});
    auto rank = [&](size_t i) { return i < levels.size() ? levels[i] : 0; };
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        if (rank(a) != rank(b)) return rank(a) > rank(b);
        return s.groups[a].population > s.groups[b].population;
    });
    return order;
}

int strongest_belief(const People &p, float &strength) {
    int best = -1;
    strength = 0.0f;
    for (int b = 0; b < culture::kBeliefs; ++b)
        if (p.culture.belief[static_cast<size_t>(b)] >= culture::kBeliefHeld &&
            p.culture.belief[static_cast<size_t>(b)] > strength) {
            best = b;
            strength = p.culture.belief[static_cast<size_t>(b)];
        }
    return best;
}

}  // namespace

std::vector<int32_t> speech_families(const Society &s, double now_years) {
    const size_t np = s.peoples.size();
    std::vector<size_t> root(np);
    std::iota(root.begin(), root.end(), size_t{0});
    auto find = [&](size_t i) {
        while (root[i] != i) i = root[i] = root[root[i]];
        return i;
    };
    for (size_t i = 0; i < np; ++i)
        for (size_t j = i + 1; j < np; ++j)
            if (speech_apart(s, s.peoples[i].id, s.peoples[j].id, now_years) < culture::kParted) {
                const size_t a = find(i), b = find(j);
                if (a != b) root[std::max(a, b)] = std::min(a, b);
            }
    std::vector<int32_t> family(np, -1);
    // The smallest id in each family names it (peoples are in id order, but make sure).
    std::vector<int32_t> least(np, std::numeric_limits<int32_t>::max());
    for (size_t i = 0; i < np; ++i) {
        const size_t r = find(i);
        least[r] = std::min(least[r], s.peoples[i].id);
    }
    for (size_t i = 0; i < np; ++i) family[i] = least[find(i)];
    return family;
}

std::vector<uint8_t> cells(const Society &s, const HexGrid &grid, const std::vector<int32_t> &levels, View v) {
    const int n = grid.cell_count();
    std::vector<uint8_t> out(static_cast<size_t>(n) * 4, 0);
    auto px = [&](int32_t c) { return &out[static_cast<size_t>(c) * 4]; };
    auto valid = [&](int32_t c) { return c >= 0 && c < n; };
    const LandUse &lu = s.land;
    const double now = s.season_start_years;
    constexpr double kLogPeople = 10.819778284410283;  // log1p(50,000)
    auto rank_of = [&](size_t gi) { return gi < levels.size() ? levels[gi] : 0; };

    switch (v) {
        case View::Population: {
            for (const int32_t c : lu.cell)
                if (valid(c)) px(c)[3] = 255;
            std::vector<uint8_t> step;
            const std::vector<size_t> order = largest_first(s, levels);
            const std::vector<int32_t> owner = nearest_place(s, grid, order, [](size_t) { return 2; }, step);
            for (int c = 0; c < n; ++c) {
                const int32_t gi = owner[static_cast<size_t>(c)];
                if (gi < 0) continue;
                const Group &g = s.groups[static_cast<size_t>(gi)];
                const double here = std::max(g.population, 0.0) / g.footprint();
                const double d = step[static_cast<size_t>(c)];
                const double people = d == 0 ? here : here * std::pow(0.12, d);
                uint8_t *p = px(c);
                p[0] = byte_of(std::log1p(people) / kLogPeople);
                p[1] = d == 0 ? 255 : 0;
                p[3] = 255;
            }
            break;
        }
        case View::Peoples: {
            for (size_t i = 0; i < lu.cell.size(); ++i) {
                const int32_t c = lu.cell[i];
                if (!valid(c)) continue;
                uint8_t *p = px(c);
                p[1] = people_code(lu.people[i]);
                p[2] = people_code(lu.other[i]);
                p[3] = 255;
            }
            for (const int32_t c : lu.edge_inside)
                if (valid(c)) px(c)[0] = 255;
            // A place's own cells, where no land-use cell says whose (a band out on its own).
            for (const Group &g : s.groups)
                if (valid(g.cell) && px(g.cell)[3] == 0) {
                    px(g.cell)[1] = people_code(g.people);
                    px(g.cell)[3] = 255;
                }
            break;
        }
        case View::Settlements: {
            std::vector<uint8_t> step;
            const std::vector<size_t> order = largest_first(s, levels);
            const std::vector<int32_t> owner = nearest_place(
                s, grid, order,
                [&](size_t gi) { return s.groups[gi].survival.mobile() ? 0 : rank_reach(rank_of(gi)); }, step);
            for (const int32_t c : lu.cell)
                if (valid(c)) px(c)[3] = 255;
            for (int c = 0; c < n; ++c) {
                const int32_t gi = owner[static_cast<size_t>(c)];
                if (gi < 0) continue;
                const Group &g = s.groups[static_cast<size_t>(gi)];
                if (g.survival.mobile()) continue;
                const int reach = std::max(1, rank_reach(rank_of(static_cast<size_t>(gi))));
                uint8_t *p = px(c);
                p[0] = static_cast<uint8_t>(std::clamp(rank_of(static_cast<size_t>(gi)), 0, 5) + 1);
                p[1] = people_code(g.people);
                p[2] = byte_of(1.0 - static_cast<double>(step[static_cast<size_t>(c)]) / (reach + 1));
                p[3] = 255;
            }
            break;
        }
        case View::Trade: {
            std::vector<double> carried(static_cast<size_t>(n), 0.0);
            std::vector<std::array<float, economy::kKinds>> by_good(static_cast<size_t>(n));
            std::vector<uint8_t> sea(static_cast<size_t>(n), 0);
            for (const Route &r : s.routes) {
                if (!r.open) continue;
                const double amount = std::max(r.arrived_last, r.arrived);
                if (amount <= 0.0) continue;
                for (size_t i = 0; i < r.path.size(); ++i) {
                    const int32_t c = r.path[i];
                    if (!valid(c)) continue;
                    carried[static_cast<size_t>(c)] += amount;
                    if (r.good >= 0 && r.good < economy::kKinds)
                        by_good[static_cast<size_t>(c)][static_cast<size_t>(r.good)] += static_cast<float>(amount);
                    if (i < r.modes.size() && r.modes[i] == TravelMode::Sea) sea[static_cast<size_t>(c)] = 1;
                }
            }
            for (const int32_t c : lu.cell)
                if (valid(c)) px(c)[3] = 255;
            for (int c = 0; c < n; ++c) {
                const double amount = carried[static_cast<size_t>(c)];
                if (amount <= 0.0) continue;
                const auto &goods = by_good[static_cast<size_t>(c)];
                const int main = static_cast<int>(std::max_element(goods.begin(), goods.end()) - goods.begin());
                uint8_t *p = px(c);
                p[0] = std::max<uint8_t>(1, byte_of(std::log1p(amount) / std::log1p(kTradeFull)));
                p[1] = static_cast<uint8_t>(main + 1);
                p[2] = sea[static_cast<size_t>(c)] ? 255 : 0;
                p[3] = 255;
            }
            break;
        }
        case View::Food:
        case View::Capabilities: {
            std::vector<uint8_t> step;
            const std::vector<size_t> order = largest_first(s, levels);
            const std::vector<int32_t> owner = nearest_place(s, grid, order, [](size_t) { return kSpreadSteps; }, step);
            for (int c = 0; c < n; ++c) {
                const int32_t gi = owner[static_cast<size_t>(c)];
                if (gi < 0) continue;
                const Group &g = s.groups[static_cast<size_t>(gi)];
                uint8_t *p = px(c);
                p[3] = 255;
                if (v == View::Food) {
                    p[0] = byte_of(g.food_year / 2.0);
                    p[1] = step[static_cast<size_t>(c)] == 0 ? 255 : 0;
                    p[2] = byte_of(g.hunger);
                } else {
                    // On a square-root scale: most places use a few, and those few should read apart.
                    p[0] = byte_of(std::sqrt(static_cast<double>(capabilities_in_use(g)) / culture::kPractices));
                    // The latest it took up: the people's latest that this place uses.
                    const People *pe = s.people_of(g.people);
                    int latest = -1;
                    double when = -1.0;
                    if (pe)
                        for (int q = 0; q < culture::kPractices; ++q)
                            if (g.culture.uses(q) && pe->culture.practice_since[static_cast<size_t>(q)] > when) {
                                when = pe->culture.practice_since[static_cast<size_t>(q)];
                                latest = q;
                            }
                    p[1] = static_cast<uint8_t>(latest + 1);
                }
            }
            break;
        }
        case View::Beliefs:
        case View::Speech: {
            std::vector<std::pair<int32_t, std::pair<int, float>>> belief;  // people -> (belief, strength)
            std::vector<std::pair<int32_t, int32_t>> family;
            if (v == View::Beliefs) {
                belief.reserve(s.peoples.size());
                for (const People &p : s.peoples) {
                    float strength = 0.0f;
                    const int b = strongest_belief(p, strength);
                    belief.push_back({p.id, {b, strength}});
                }
                std::sort(belief.begin(), belief.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
            } else {
                const std::vector<int32_t> f = speech_families(s, now);
                family.reserve(s.peoples.size());
                for (size_t i = 0; i < s.peoples.size(); ++i) family.emplace_back(s.peoples[i].id, f[i]);
                std::sort(family.begin(), family.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
            }
            for (size_t i = 0; i < lu.cell.size(); ++i) {
                const int32_t c = lu.cell[i];
                if (!valid(c)) continue;
                uint8_t *p = px(c);
                p[3] = 255;
                if (v == View::Beliefs) {
                    const auto it = std::lower_bound(belief.begin(), belief.end(), lu.people[i],
                                                     [](const auto &e, int32_t id) { return e.first < id; });
                    if (it == belief.end() || it->first != lu.people[i] || it->second.first < 0) continue;
                    p[0] = byte_of(it->second.second);
                    p[1] = static_cast<uint8_t>(it->second.first + 1);
                } else {
                    const auto it = std::lower_bound(family.begin(), family.end(), lu.people[i],
                                                     [](const auto &e, int32_t id) { return e.first < id; });
                    p[1] = (it == family.end() || it->first != lu.people[i]) ? 0 : people_code(it->second);
                }
            }
            if (v == View::Speech) {
                // A border wherever a neighbouring used cell belongs to another family.
                std::vector<uint8_t> code(static_cast<size_t>(n), 0);
                for (const int32_t c : lu.cell)
                    if (valid(c)) code[static_cast<size_t>(c)] = px(c)[1];
                for (const int32_t c : lu.cell) {
                    if (!valid(c) || code[static_cast<size_t>(c)] == 0) continue;
                    for (int k = grid.neighbor_begin(c); k < grid.neighbor_end(c); ++k) {
                        const uint8_t other = code[static_cast<size_t>(grid.neighbor(k))];
                        if (other != 0 && other != code[static_cast<size_t>(c)]) {
                            px(c)[0] = 255;
                            break;
                        }
                    }
                }
            }
            break;
        }
        case View::Conflict: {
            for (const int32_t c : lu.cell)
                if (valid(c)) px(c)[3] = 255;
            for (const Contact &k : s.contacts) {
                if (!k.current) continue;
                if (k.war)
                    for (size_t i = 0; i < lu.cell.size(); ++i)
                        if (valid(lu.cell[i]) && lu.shares_at(i, k.a, k.b)) px(lu.cell[i])[0] = 255;
                const int threat = std::max(k.threat_ab, k.threat_ba);
                if (!k.war && threat > 0) {
                    const uint8_t t = byte_of(std::min(1.0, threat / 4.0));
                    for (const int32_t c : k.path)
                        if (valid(c)) px(c)[2] = std::max(px(c)[2], t);
                }
            }
            // Raids: a place struck lately, and the land round it.
            std::vector<uint8_t> step;
            const std::vector<size_t> order = largest_first(s, levels);
            const std::vector<int32_t> owner = nearest_place(s, grid, order, [](size_t) { return 2; }, step);
            for (int c = 0; c < n; ++c) {
                const int32_t gi = owner[static_cast<size_t>(c)];
                if (gi < 0) continue;
                const Group &g = s.groups[static_cast<size_t>(gi)];
                const double since = now - g.raided_years;
                if (since < 0.0 || since > kRaidYears) continue;
                const double fade = (1.0 - since / kRaidYears) * (step[static_cast<size_t>(c)] == 0 ? 1.0 : 0.6);
                px(c)[1] = std::max(px(c)[1], byte_of(fade));
                px(c)[3] = 255;
            }
            break;
        }
        case View::Crops: {
            // Wild ranges show everywhere: the player is the god of the physical world.
            // R: the wild kinds below the fibres (bits 0 to 6); G's high bits: the wild fibres.
            if (s.living.wild.size() == static_cast<size_t>(n))
                for (int c = 0; c < n; ++c)
                    if (const living::Bits w = s.living.wild[static_cast<size_t>(c)]) {
                        px(c)[0] = static_cast<uint8_t>(w & 0x7F);
                        px(c)[1] = static_cast<uint8_t>(((w >> living::kCoolFibre) & 3u) << 4);
                        px(c)[3] = 255;
                    }
            std::vector<uint8_t> step;
            const std::vector<size_t> order = largest_first(s, levels);
            const std::vector<int32_t> owner = nearest_place(s, grid, order, [](size_t) { return 2; }, step);
            for (int c = 0; c < n; ++c) {
                const int32_t gi = owner[static_cast<size_t>(c)];
                if (gi < 0) continue;
                const Group &g = s.groups[static_cast<size_t>(gi)];
                uint8_t *p = px(c);
                if (g.way == Way::Farming && g.crop >= 0) p[1] = static_cast<uint8_t>((p[1] & 0xF0) | (g.crop + 1));  // G's low bits: the crop + 1
                if (g.herd >= 0 && (g.way == Way::Herding || g.way == Way::Farming)) p[2] = static_cast<uint8_t>(g.herd + 1);
                p[3] = 255;
            }
            break;
        }
    }
    return out;
}

std::shared_ptr<const std::vector<int32_t>> map_cells(const HexGrid &grid, int width, int height) {
    static std::mutex mutex;
    static std::vector<std::pair<std::array<int, 4>, std::shared_ptr<const std::vector<int32_t>>>> cache;
    // Keyed by the grid's level and size (and its cell count, in case two grids share a level).
    const std::array<int, 4> key = {grid.level(), width, height, grid.cell_count()};
    std::lock_guard<std::mutex> lock(mutex);
    for (const auto &entry : cache)
        if (entry.first == key) return entry.second;
    auto cells_at = std::make_shared<std::vector<int32_t>>(static_cast<size_t>(std::max(width, 0)) * std::max(height, 0));
    int hint = 0;
    for (int y = 0; y < height; ++y) {
        const double lat = kPi * (0.5 - (y + 0.5) / height);
        for (int x = 0; x < width; ++x) {
            const double lon = kTwoPi * ((x + 0.5) / width - 0.5);
            hint = grid.cell_at({std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)});
            (*cells_at)[static_cast<size_t>(y) * width + x] = hint;
        }
    }
    cache.emplace_back(key, cells_at);
    return cells_at;
}

std::vector<uint8_t> map(const std::vector<uint8_t> &cell_bytes, const HexGrid &grid, int width, int height) {
    std::vector<uint8_t> out(static_cast<size_t>(std::max(width, 0)) * std::max(height, 0) * 4, 0);
    if (width <= 0 || height <= 0 || cell_bytes.size() != static_cast<size_t>(grid.cell_count()) * 4) return out;
    const std::shared_ptr<const std::vector<int32_t>> lookup = map_cells(grid, width, height);
    const auto &at = *lookup;
    for (size_t i = 0; i < at.size(); ++i) {
        const int32_t c = at[i];
        if (c < 0 || static_cast<size_t>(c) * 4 >= cell_bytes.size()) continue;
        std::copy_n(&cell_bytes[static_cast<size_t>(c) * 4], 4, &out[i * 4]);
    }
    return out;
}

// --- The yearly samples ----------------------------------------------------------------------

void remember_year(Society &s, double years) {
    PastYear y;
    y.years = years;
    y.group_ids.reserve(s.groups.size());
    y.group_people.reserve(s.groups.size());
    for (const Group &g : s.groups) {
        y.group_ids.push_back(g.id);
        y.group_people.push_back(static_cast<float>(g.population));
    }
    std::vector<std::pair<int32_t, double>> by_people;
    by_people.reserve(s.groups.size());
    for (const Group &g : s.groups) by_people.emplace_back(g.people, g.population);
    std::sort(by_people.begin(), by_people.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    for (size_t i = 0; i < by_people.size();) {
        const int32_t id = by_people[i].first;
        double people = 0.0;
        while (i < by_people.size() && by_people[i].first == id) {
            people += by_people[i].second;
            ++i;
        }
        y.people_ids.push_back(id);
        y.people_people.push_back(static_cast<float>(people));
    }
    s.past.push_back(std::move(y));
    while (s.past.size() > kPastYears) s.past.erase(s.past.begin());
}

namespace {
Growth growth_from(const Society &s, int32_t id, double now_people, bool group) {
    Growth out;
    if (s.past.empty()) return out;
    // The oldest sample that has it (within the kept years).
    for (const PastYear &y : s.past) {
        const auto &ids = group ? y.group_ids : y.people_ids;
        const auto &people = group ? y.group_people : y.people_people;
        const auto it = std::lower_bound(ids.begin(), ids.end(), id);
        if (it == ids.end() || *it != id) continue;
        const double then = people[static_cast<size_t>(it - ids.begin())];
        const double span = s.past.back().years - y.years;
        if (span <= 0.0) return out;
        out.years = span;
        out.share = then > 0.0 ? now_people / then - 1.0 : 0.0;
        return out;
    }
    return out;
}
}  // namespace

Growth group_growth(const Society &s, int32_t id, double people_now) { return growth_from(s, id, people_now, true); }
Growth people_growth(const Society &s, int32_t id, double people_now) { return growth_from(s, id, people_now, false); }

// --- Follows ------------------------------------------------------------------------------------

bool follows(const Society &s, FollowKind kind, int32_t id) {
    return std::any_of(s.follows.begin(), s.follows.end(), [&](const Follow &f) { return f.kind == kind && f.id == id; });
}

bool follow(Society &s, FollowKind kind, int32_t id, bool on) {
    const bool there = follows(s, kind, id);
    if (!on) {
        if (!there) return false;
        s.follows.erase(std::remove_if(s.follows.begin(), s.follows.end(),
                                       [&](const Follow &f) { return f.kind == kind && f.id == id; }),
                        s.follows.end());
        return true;
    }
    if (there || s.follows.size() >= kMaxFollows) return false;
    if (kind == FollowKind::People ? !s.people_of(id) : !s.group(id)) return false;
    s.follows.push_back({kind, id});
    return true;
}

// --- The ledger's rows -----------------------------------------------------------------------

Book book(const Society &s, const Species &species, const std::vector<int32_t> &levels, double now_years) {
    Book b;
    std::vector<std::pair<int32_t, size_t>> people_row;
    people_row.reserve(s.peoples.size());
    const std::vector<int32_t> families = speech_families(s, now_years);
    b.peoples.reserve(s.peoples.size());
    for (size_t i = 0; i < s.peoples.size(); ++i) {
        const People &p = s.peoples[i];
        PeopleRow r;
        r.id = p.id;
        r.name = people_label(s, species, p.id);
        r.way = static_cast<int32_t>(p.way);
        r.polity = static_cast<int32_t>(p.culture.polity);
        float strength = 0.0f;
        r.belief = strongest_belief(p, strength);
        r.family = families[i];
        for (int q = 0; q < culture::kPractices; ++q) {
            const double since = p.culture.practice_since[static_cast<size_t>(q)];
            if (since < 0.0) continue;
            ++r.capabilities;
            if (since > r.newest_years) {
                r.newest_years = since;
                r.newest = q;
            }
        }
        people_row.emplace_back(p.id, b.peoples.size());
        b.peoples.push_back(std::move(r));
    }
    std::sort(people_row.begin(), people_row.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    auto find_people_row = [&](int32_t pid) -> size_t {
        const auto it = std::lower_bound(people_row.begin(), people_row.end(), pid,
                                         [](const auto &e, int32_t id) { return e.first < id; });
        return (it != people_row.end() && it->first == pid) ? it->second : SIZE_MAX;
    };
    auto find_group_idx = [&](int32_t gid) -> size_t {
        const auto it = std::lower_bound(s.groups.begin(), s.groups.end(), gid,
                                         [](const Group &g, int32_t id) { return g.id < id; });
        return (it != s.groups.end() && it->id == gid) ? static_cast<size_t>(it - s.groups.begin()) : SIZE_MAX;
    };
    std::vector<double> hungry_people(b.peoples.size(), 0.0);
    // Goods in and out of each place a year, along its open routes (the same figures as the trade tab).
    std::vector<double> place_trade(s.groups.size(), 0.0);
    for (const Route &r : s.routes) {
        if (!r.open) continue;
        const double amount = std::max(r.arrived_last, r.arrived);
        if (const size_t fi = find_group_idx(r.from); fi != SIZE_MAX) place_trade[fi] += amount;
        if (const size_t ti = find_group_idx(r.to); ti != SIZE_MAX) place_trade[ti] += amount;
    }
    b.places.reserve(s.groups.size());
    for (size_t i = 0; i < s.groups.size(); ++i) {
        const Group &g = s.groups[i];
        PlaceRow r;
        r.id = g.id;
        r.name = g.name;
        r.people = g.people;
        r.way = static_cast<int32_t>(g.way);
        r.mobile = g.survival.mobile();
        r.rank = i < levels.size() ? levels[i] : 0;
        r.cell = g.cell;
        r.population = g.population;
        r.growth = group_growth(s, g.id, g.population);
        r.food_year = g.food_year;
        r.hunger = g.hunger;
        r.capabilities = capabilities_in_use(g);
        r.trade = place_trade[i];
        if (g.problem >= 0) {
            const ProblemStage st = group_trouble_stage(g);
            if (st == ProblemStage::Warning) r.trouble = 1;
            else if (st == ProblemStage::Crisis) r.trouble = 2;
        }
        if (r.trouble == 0 && g.culture.war_hands > 0.0) r.trouble = 3;
        if (r.trouble == 0 && now_years - g.raided_years >= 0.0 && now_years - g.raided_years < 10.0) r.trouble = 4;
        if (const size_t pri = find_people_row(g.people); pri != SIZE_MAX) {
            PeopleRow &pr = b.peoples[pri];
            pr.population += g.population;
            if (r.mobile) ++pr.camps;
            else if (r.rank >= static_cast<int32_t>(SettlementLevel::City)) ++pr.cities;
            else if (r.rank == static_cast<int32_t>(SettlementLevel::Town)) ++pr.towns;
            else ++pr.villages;
            if (g.hunger > 0.1) hungry_people[pri] += g.population;
            if (pr.largest < 0 || g.population > s.group(pr.largest)->population) {
                pr.largest = g.id;
                pr.heart = g.cell;
            }
        }
        b.places.push_back(std::move(r));
    }
    for (size_t i = 0; i < b.peoples.size(); ++i) {
        PeopleRow &r = b.peoples[i];
        r.growth = people_growth(s, r.id, r.population);
        if (r.population > 0.0) r.hungry = hungry_people[i] / r.population;
    }
    // Contacts by kind, each people counting the peoples it trades with, raids or fights.
    for (const Contact &k : s.contacts) {
        if (!k.current) continue;
        for (const int32_t me : {k.a, k.b}) {
            const size_t pri = find_people_row(me);
            if (pri == SIZE_MAX) continue;
            PeopleRow &r = b.peoples[pri];
            if (k.war) ++r.at_war;
            else if (k.state == ContactState::Raiding) ++r.raiding;
            else if (k.state == ContactState::Trading) ++r.trading;
        }
    }
    // Trade: the open routes, by the pair of places at their ends (single fused sorted pass).
    struct OpenRouteRef {
        std::pair<int32_t, int32_t> key;
        size_t idx;
    };
    std::vector<OpenRouteRef> open_refs;
    open_refs.reserve(s.routes.size());
    for (size_t ri = 0; ri < s.routes.size(); ++ri) {
        const Route &r = s.routes[ri];
        if (r.open) open_refs.push_back({std::minmax(r.from, r.to), ri});
    }
    std::stable_sort(open_refs.begin(), open_refs.end(), [](const OpenRouteRef &x, const OpenRouteRef &y) {
        return x.key < y.key;
    });
    for (size_t i = 0; i < open_refs.size();) {
        const auto key = open_refs[i].key;
        RouteRow row;
        std::array<double, economy::kKinds> goods{};
        for (; i < open_refs.size() && open_refs[i].key == key; ++i) {
            const Route &r = s.routes[open_refs[i].idx];
            const double amount = std::max(r.arrived_last, r.arrived);
            if (row.routes == 0) {
                row.from = r.from;
                row.to = r.to;
                row.days = r.land + r.river + r.sea;
                row.from_cell = r.path.empty() ? -1 : r.path.front();
                row.to_cell = r.path.empty() ? -1 : r.path.back();
            }
            ++row.routes;
            row.carried += amount;
            row.sea = row.sea || r.by_sea();
            if (r.good >= 0 && r.good < 32) row.goods |= 1u << r.good;
            if (r.good >= 0 && r.good < economy::kKinds) goods[static_cast<size_t>(r.good)] += amount;
        }
        if (row.goods != 0) row.main_good = static_cast<int32_t>(std::max_element(goods.begin(), goods.end()) - goods.begin());
        b.routes.push_back(row);
    }
    std::stable_sort(b.routes.begin(), b.routes.end(), [](const RouteRow &x, const RouteRow &y) { return x.carried > y.carried; });
    if (b.routes.size() > kMaxRoutes) b.routes.resize(kMaxRoutes);
    // Knowledge: each capability's first and latest place, from the first-use log.
    b.knowledge.resize(culture::kPractices);
    for (int q = 0; q < culture::kPractices; ++q) b.knowledge[static_cast<size_t>(q)].practice = q;
    for (const Society::FirstUse &f : s.first_uses) {
        if (f.practice < 0 || f.practice >= culture::kPractices) continue;
        KnowledgeRow &k = b.knowledge[static_cast<size_t>(f.practice)];
        ++k.places;
        if (k.first_years < 0.0f || f.years < k.first_years) {
            k.first_years = f.years;
            k.first_people = f.people;
            k.first_cell = f.cell;
        }
        if (f.years >= k.latest_years) {
            k.latest_years = f.years;
            k.latest_people = f.people;
            k.latest_cell = f.cell;
        }
    }
    for (const Group &g : s.groups)
        for (int q = 0; q < culture::kPractices; ++q)
            if (g.culture.uses(q)) ++b.knowledge[static_cast<size_t>(q)].using_now;
    // A save from before the first-use log knows only who uses it now: never fewer ever than now.
    for (KnowledgeRow &k : b.knowledge) k.places = std::max(k.places, k.using_now);
    for (const People &p : s.peoples)
        for (int q = 0; q < culture::kPractices; ++q) {
            const double since = p.culture.practice_since[static_cast<size_t>(q)];
            if (since < 0.0) continue;
            KnowledgeRow &k = b.knowledge[static_cast<size_t>(q)];
            ++k.peoples;
            if (since > k.latest_people_years) {
                k.latest_people_years = since;
                k.latest_people_new = p.id;
            }
        }
    return b;
}

}  // namespace societas::ledger
