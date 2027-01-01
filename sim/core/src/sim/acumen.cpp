#include "society_internal.h"

#include <algorithm>

namespace societas {
namespace {
constexpr int practices[] = {culture::kGranaries, culture::kCanals, culture::kPlough, -1, -1, -1, -1, culture::kDrying,
    -1, -1, culture::kPottery, culture::kWeaving, culture::kCopperWork, culture::kBronze, culture::kIronWork,
    culture::kWheel, culture::kRoads, culture::kMasonry, culture::kTerraces, culture::kPalisades};
constexpr int speaker = 5, oracle = 6, curer = 7;

bool partner(const Contact &c, int people) {
    return c.a == people || c.b == people;
}
constexpr int rites[] = {culture::kLeanYears, culture::kGuestRight};
constexpr int max_lives = 4096;

std::string given_name(size_t n) {
    const char *first[] = {"Ama", "Telu", "Sori", "Ira", "Keli", "Nara", "Oru", "Vala"};
    const char *last[] = {"ne", "ya", "ri", "sen", "ma", "vi", "lo", "thi"};
    return std::string(first[n % 8]) + last[(n / 8 + n) % 8] +
           (n >= 64 ? " " + std::to_string(n / 64 + 1) : "");
}
}  // namespace

int Society::calling_practice(int i) {
    return i >= 0 && i < static_cast<int>(std::size(practices)) ? practices[i] : -1;
}

std::string Society::calling_work(int i) {
    if (i == speaker) return "the art of council";
    if (i == oracle) return "the rites of the river";
    if (i == pilot) return "open-water seamanship";
    if (i == bridgewright) return "the building of bridges";
    return culture::practice_name(calling_practice(i));
}

std::string Society::next_name(size_t n) { return given_name(n); }

bool Society::charter_candidate(const Group &g) {
    return !g.survival.mobile() && g.culture.uses(culture::kGranaries) && g.food_year >= 0.8;
}

std::vector<int32_t> Society::charter_members(int32_t id) const {
    const auto *host = group(id);
    if (!host || !charter_candidate(*host)) return {};
    auto pledged = [&](int32_t member) {
        return std::any_of(reserve_charters.begin(), reserve_charters.end(), [&](const ReserveCharter &charter) {
            return season < charter.until && std::find(charter.members.begin(), charter.members.end(), member) != charter.members.end();
        });
    };
    if (pledged(id)) return {};
    std::vector<int32_t> members{id};
    for (const auto &link : links) {
        if (link.a != id && link.b != id) continue;
        const auto *g = group(link.a == id ? link.b : link.a);
        if (!g || g->people != host->people || !charter_candidate(*g) || pledged(g->id) ||
            std::find(members.begin(), members.end(), g->id) != members.end()) continue;
        members.push_back(g->id);
        if (members.size() == 4) break;
    }
    if (members.size() < 2) return {};
    return members;
}

int Society::envoy_options(const Contact &c) {
    if (!c.current || c.war) return 0;
    int mask = 0;
    if (c.culture.familiar < 0.75) mask |= 1 << 8;
    if (c.culture.grudge_a > 0 || c.culture.grudge_b > 0) mask |= 1 << 9;
    return mask;
}

int Society::inspiration_options(const Group &g, const People *p, int missions) const {
    int options = 0;
    if (can_pay_acumen(cost(0)) && lives.size() < max_lives) {
        // Lives are chronological. Only the most recent generation can still be teaching.
        auto it = lives.rbegin();
        for (; it != lives.rend() && it->age(season) < GreatPerson::lifetime; ++it)
            if (it->group == g.id) break;
        if (it == lives.rend() || it->age(season) >= GreatPerson::lifetime) {
            for (int i = 0; i < Society::options; ++i)
                if (is_birth(i) && can_pay_acumen(cost(i))) options |= 1 << i;
        }
    }
    if (p && can_pay_acumen(cost(3)))
        for (int i = 3; i < 5; ++i)
            if (p->culture.belief[rites[i - 3]] < culture::kBeliefHeld) options |= 1 << i;
    if (p && can_pay_acumen(cost(8))) options |= missions;
    return options;
}

bool Society::can_inspire(int id, int choice) const {
    if (choice < 0 || choice >= options) return false;
    if (choice >= HarvestFeast) return can_pay_acumen(cost(choice)) && plan_project(id, choice).ready;
    if (choice == trade_lens_instrument) return !trade_lens && can_pay_acumen(cost(choice));
    if (choice == reserve_charter) return can_pay_acumen(cost(choice)) && reserve_charters.size() < 64 && !charter_members(id).empty();
    const auto *g = group(id);
    if (!g) return false;
    int missions = 0;
    if (choice == 8 || choice == 9)
        for (const auto &c : contacts)
            if (partner(c, g->people)) missions |= envoy_options(c);
    return inspiration_options(*g, people_of(g->people), missions) & (1 << choice);
}

void Society::inspire(int id, int choice, const HexGrid &grid, double now) {
    if (!can_inspire(id, choice)) return;
    if (choice >= HarvestFeast) {
        begin_project(id, choice, grid, now);
        return;
    }
    pay_acumen(cost(choice));
    RecordEntry e;
    e.kind = RecordKind::Intervention;
    e.years = now;
    e.cause = free_play() ? "Your choice (an experiment or Sandbox: free)." : "You spent " + std::to_string(cost(choice)) + " Acumen.";
    if (choice == trade_lens_instrument) {
        trade_lens = true;
        e.title = "The trade lens";
        e.text = "You can now read the last cargo, its stops and its losses when you inspect a trade route.";
        add(e);
        return;
    }
    const Group &g = *group(id);
    e.has_place = true;
    e.place = grid.center(g.cell);
    if (choice == reserve_charter) {
        auto members = charter_members(id);
        e.title = "A reserve charter at " + detail::town(g);
        e.text = std::to_string(members.size()) + " settlements promise to send spare grain to one another for a generation. "
                 "Each donor keeps at least six months of food.";
        reserve_charters.push_back({season + 100, add(e).id, std::move(members)});
        return;
    } else if (is_birth(choice)) {
        lives.push_back({id, g.cell, choice, season, given_name(lives.size()), detail::town_in(g)});
        e.title = lives.back().name + " is born";
        e.text = "At " + detail::town_in(g) + ", a child will grow up to teach " +
                 calling_work(choice) + ". Their first pupils will be their own neighbours.";
    } else if (choice >= 8) {
        int changed = 0;
        for (auto &c : contacts) {
            if (!partner(c, g.people) || !(envoy_options(c) & (1 << choice))) continue;
            if (choice == 8) c.culture.familiar = 0.75;
            else c.culture.grudge_a = c.culture.grudge_b = 0;
            ++changed;
        }
        e.title = choice == 8 ? "A school of interpreters" : "Old debts forgiven";
        e.text = "At " + detail::town_in(g) + ", envoys from " + std::to_string(changed) +
                 (choice == 8 ? " neighbouring peoples learn a shared trade language." :
                                " neighbouring peoples agree to set aside their grievances.");
    } else {
        const int b = rites[choice - 3];
        people_of(g.people)->culture.belief[b] = 1.0f;
        e.title = culture::belief_name(b);
        e.text = "A vow made at " + detail::town_in(g) + " spreads among their people. " + culture::belief_does(b);
    }
    e.cause = free_play() ? "Your choice (an experiment or Sandbox: free)." : "You spent " + std::to_string(cost(choice)) + " Acumen.";
    add(e);
}

void Society::remember(SocietyWorld &world, double now) {
    for (auto &v : lives) {
        if ((season - v.born) % people::kSeasons) continue;
        const auto age = v.age(season);
        if (age != 16 && age != 32 && age != 52 && age != 72 && age != 100 && age != 500 && age != 1000) continue;
        const int p = calling_practice(v.calling);
        const Group *home = group(v.group);
        const bool teaching = age < GreatPerson::lifetime;
        RecordEntry e;
        e.kind = RecordKind::Milestone;
        e.years = now;
        e.has_place = true;
        e.place = world.grid().center(age < 52 && home ? home->cell : v.cell);
        const std::string work = calling_work(v.calling);
        if (teaching) {
            int pupils = 0, works = 0;
            for (Group &g : groups) {
                // First at home, then among their people, finally across borders near the birthplace.
                if (g.id != v.group && !(age >= 32 && home && g.people == home->people) &&
                    !(age == 52 && world.distance_km(g.cell, v.cell) <= GreatPerson::reach_km)) continue;
                if (v.calling == pilot || v.calling == bridgewright) continue;
                if (p < 0) {
                    auto *people = people_of(g.people);
                    if (!people) continue;
                    auto &c = people->culture;
                    if (v.calling == speaker && c.coordination < 0.85) {
                        c.coordination = 0.85;
                        ++pupils;
                    } else if (v.calling == oracle && c.belief[culture::kRiverGives] < 1.0f) {
                        c.belief[culture::kRiverGives] = 1.0f;
                        ++pupils;
                    }
                    continue;
                }
                auto &gc = g.culture;
                const int32_t from_annal = home ? home->culture.annal[static_cast<size_t>(p)] : -1;
                if (detail::teach_with_annal(*this, world, g, p, home ? home->people : g.people, v.cell, from_annal, now,
                                             g.id == v.group))
                    ++pupils;
                const auto &land = world.land(g.cell);
                const bool fits = v.calling == curer ? (land.river || land.coast || land.lake_shore) :
                                  g.way == Way::Farming && (p != culture::kCanals || land.river);
                if (v.calling < 10 && !g.survival.mobile() && fits && gc.use[p] < 1.0f) {
                    gc.use[p] = 1.0f;
                    ++works;
                }
            }
            // For society-wide teachings, count gatherings, including renewals.
            if (age == 52 && pupils > 0 && home)
                challenges.witness_event(challenges::Board::Lesson, home->id, v.cell, world);
            v.taught += pupils;
            e.title = v.name + " at " + std::to_string(age);
            const char *lesson[] = {
                "Seed grain now sleeps above the damp earth, sealed away from pests.",
                "Ditches take floodwater into the fields. Banks hold the rest back.",
                "A furrow runs through ground once too heavy to turn by hand."
            };
            e.text = age == 16 ? "The first lessons begin at home. " :
                     age == 32 ? "Pupils carry the teaching among their people. " :
                                 "At the birthplace, neighbours gather from across old borders. ";
            e.text += "Lessons in " + work + " reached " + counted(pupils, "new community", "new communities") + ". " +
                     counted(works, "puts", "put") + " the work into full use.";
            if (v.calling == curer && works) e.text += " Fish hangs above the smoke, safe for the lean season.";
            else if (works) e.text += std::string(" ") + lesson[v.calling];
            if (v.calling == pilot || v.calling == bridgewright) {
                e.text = v.calling == pilot ? "The pilot helps ports with timber and fibre learn open-water seamanship faster."
                    : "The bridgewright helps nearby settlements plan crossings where traffic and materials can support one.";
            } else if (p < 0) {
                e.text = v.calling == speaker ?
                    counted(pupils, "council now pools", "councils now pool") + " labour for common works. " +
                        (pupils == 1 ? "Its authority depends on what it achieves." : "Their authority depends on what they achieve.") :
                    counted(pupils, "people renews its", "peoples renew their") +
                        " river rites. Floods teach them to work together to protect their fields.";
            }
            if (!home) e.text += " The community of their childhood is gone.";
        } else if (v.calling == pilot || v.calling == bridgewright) {
            e.title = age == GreatPerson::lifetime ? v.name + " dies at 72" : "Remembering " + v.name;
            e.text = "Born at " + v.place + ", " + v.name + " taught " + work + ".";
        } else {
            e.title = age == GreatPerson::lifetime ? v.name + " dies at 72" :
                      std::to_string(age) + " years since the birth of " + v.name;
            const auto using_now = std::count_if(groups.begin(), groups.end(),
                [&](const Group &g) {
                    if (p >= 0) return g.culture.uses(p);
                    auto *pp = people_of(g.people);
                    return pp && (v.calling == speaker ? pp->culture.coordination >= culture::kEldersFrom :
                                  pp->culture.belief[culture::kRiverGives] >= culture::kBeliefHeld);
                });
            e.text = "Born at " + v.place + ", " + v.name + " taught " + work + " to " +
                     (p < 0 ? counted(v.taught, "gathering") : counted(v.taught, "community", "communities")) +
                     " in all. In year " + thousands(std::floor(now) + 1.0) + ", " +
                     (p < 0 ? counted(static_cast<double>(using_now), "community", "communities") + " kept the tradition."
                            : counted(static_cast<double>(using_now), "community", "communities") + " used the practice.");
        }
        add(e);
    }
}

void Society::save_lives(ByteWriter &w) const {
    w.put(acumen);
    w.put<uint32_t>(static_cast<uint32_t>(lives.size()));
    for (const auto &v : lives) {
        w.put(v.group);
        w.put(v.cell);
        w.put(v.calling);
        w.put(v.born);
        w.put_string(v.place);
        w.put(v.taught);
    }
}

bool Society::load_lives(ByteReader &r, int cells) {
    uint32_t count;
    if (!r.get(acumen) || acumen < 0 || acumen > 100000000 || !r.get(count) || count > max_lives) return false;
    lives.clear();
    for (uint32_t i = 0; i < count; ++i) {
        GreatPerson v{};
        if (!r.get(v.group) || v.group < 0 || v.group >= next_group ||
            !r.get(v.cell) || v.cell < 0 || v.cell >= cells ||
            !r.get(v.calling) || v.calling < 0 || v.calling >= options || !is_birth(v.calling) ||
            !r.get(v.born) || v.born < 0 || v.born > season || (i && v.born < lives.back().born) ||
            !r.get_string(v.place, 4096) || !r.get(v.taught) || v.taught < 0 ||
            v.taught > 3 * std::max(cells, 0)) return false;
        v.name = given_name(i);
        lives.push_back(v);
    }
    return true;
}

void Society::save_acumen_works(ByteWriter &w) const {
    w.put<uint8_t>(trade_lens);
    w.put<uint32_t>(static_cast<uint32_t>(reserve_charters.size()));
    for (const auto &charter : reserve_charters) {
        w.put(charter.until);
        w.put(charter.record);
        detail::put_ids(w, charter.members);
    }
    for (const auto &route : routes) {
        w.put(route.cargo_years);
        w.put(route.cargo_sent);
        w.put(route.cargo_arrived);
    }
}

bool Society::load_acumen_works(ByteReader &r, bool before_people) {
    uint32_t count = 0;
    if (!detail::get_bool(r, trade_lens) || !r.get(count) || count > 64 || (before_people && (trade_lens || count))) return false;
    reserve_charters.resize(count);
    std::vector<int32_t> seen;
    for (auto &charter : reserve_charters) {
        if (!r.get(charter.until) || charter.until <= season || charter.until - season > 100 ||
            !r.get(charter.record) || charter.record < 0 || charter.record >= next_record ||
            !detail::get_ids(r, charter.members) || charter.members.size() < 2 || charter.members.size() > 4) return false;
        for (int member : charter.members) {
            if (member < 0 || member >= next_group || std::find(seen.begin(), seen.end(), member) != seen.end()) return false;
            seen.push_back(member);
        }
    }
    for (auto &route : routes)
        if (!detail::get_finite(r, route.cargo_years) || route.cargo_years < -1.0 ||
            !detail::get_finite(r, route.cargo_sent) || route.cargo_sent < 0.0 ||
            !detail::get_finite(r, route.cargo_arrived) || route.cargo_arrived < 0.0 || route.cargo_arrived > route.cargo_sent)
            return false;
    return true;
}
}  // namespace societas
