#include "society_internal.h"

#include <algorithm>

namespace societas {
namespace {
constexpr int practices[] = {culture::kGranaries, culture::kCanals, culture::kPlough, -1, -1, -1, -1, culture::kDrying};
constexpr int speaker = 5, oracle = 6, curer = 7;
std::string calling_work(int i) {
    if (i == speaker) return "the art of council";
    if (i == oracle) return "the rites of the river";
    return culture::practice_name(practices[i]);
}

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

int Society::envoy_options(const Contact &c) {
    if (!c.current || c.war) return 0;
    int mask = 0;
    if (c.culture.familiar < 0.75) mask |= 1 << 8;
    if (c.culture.grudge_a > 0 || c.culture.grudge_b > 0) mask |= 1 << 9;
    return mask;
}

int Society::inspiration_options(const Group &g, const People *p, int missions) const {
    int options = 0;
    if (acumen >= cost(0) && lives.size() < max_lives) {
        // Lives are chronological. Only the most recent generation can still be teaching.
        auto it = lives.rbegin();
        for (; it != lives.rend() && it->age(season) < GreatPerson::lifetime; ++it)
            if (it->group == g.id) break;
        if (it == lives.rend() || it->age(season) >= GreatPerson::lifetime) options = 7 | (1 << speaker) | (1 << oracle) | (1 << curer);
    }
    if (p && acumen >= cost(3))
        for (int i = 3; i < 5; ++i)
            if (p->culture.belief[rites[i - 3]] < culture::kBeliefHeld) options |= 1 << i;
    if (p && acumen >= cost(8)) options |= missions;
    return options;
}

bool Society::can_inspire(int id, int choice) const {
    if (choice < 0 || choice >= options) return false;
    const auto *g = group(id);
    if (!g) return false;
    int missions = 0;
    if (choice >= 8)
        for (const auto &c : contacts)
            if (partner(c, g->people)) missions |= envoy_options(c);
    return inspiration_options(*g, people_of(g->people), missions) & (1 << choice);
}

void Society::inspire(int id, int choice, const HexGrid &grid, double now) {
    if (!can_inspire(id, choice)) return;
    const Group &g = *group(id);
    acumen -= cost(choice);
    RecordEntry e;
    e.kind = RecordKind::Intervention;
    e.years = now;
    e.has_place = true;
    e.place = grid.center(g.cell);
    if (is_birth(choice)) {
        lives.push_back({id, g.cell, choice, season, given_name(lives.size()), g.place});
        e.title = lives.back().name + " is born";
        e.text = "At " + g.place + ", a child will grow up to teach " +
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
        e.text = "At " + g.place + ", envoys from " + std::to_string(changed) +
                 (choice == 8 ? " neighbouring peoples learn a shared trade language." :
                                " neighbouring peoples agree to set aside their grievances.");
    } else {
        const int b = rites[choice - 3];
        people_of(g.people)->culture.belief[b] = 1.0f;
        e.title = culture::belief_name(b);
        e.text = "A vow made at " + g.place + " spreads among their people. " + culture::belief_does(b);
    }
    e.cause = "You spent " + std::to_string(cost(choice)) + " Acumen.";
    add(e);
}

void Society::remember(SocietyWorld &world, double now) {
    for (auto &v : lives) {
        if ((season - v.born) % people::kSeasons) continue;
        const auto age = v.age(season);
        if (age != 16 && age != 32 && age != 52 && age != 72 && age != 100 && age != 500 && age != 1000) continue;
        const int p = practices[v.calling];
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
                if (!gc.knows(p)) {
                    ++pupils;
                    gc.known |= 1u << p;
                    gc.from[p] = home ? home->people : g.people;
                    gc.heard[p] = 1.0f;
                }
                const auto &land = world.land(g.cell);
                const bool fits = v.calling == curer ? (land.river || land.coast || land.lake_shore) :
                                  g.way == Way::Farming && (p != culture::kCanals || land.river);
                if (!g.survival.mobile() && fits && gc.use[p] < 1.0f) {
                    gc.use[p] = 1.0f;
                    ++works;
                }
            }
            // For society-wide teachings, count gatherings, including renewals.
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
            e.text += "Lessons in " + work + " reached " + std::to_string(pupils) +
                     " new communities. " + std::to_string(works) + " put the work into full use.";
            if (v.calling == curer && works) e.text += " Fish hangs above the smoke, safe for the lean season.";
            else if (works) e.text += std::string(" ") + lesson[v.calling];
            if (p < 0) {
                e.text = std::to_string(pupils) + (v.calling == speaker ?
                    " councils now pool labour for common works. Their authority depends on what they achieve." :
                    " peoples renew their river rites. Floods teach them to work together to protect their fields.");
            }
            if (!home) e.text += " The community of their childhood is gone.";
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
                     std::to_string(v.taught) + (p < 0 ? " gatherings." : " communities.") + " Across the world today, " +
                     std::to_string(using_now) + " use the practice.";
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
            v.taught > 3 * people::kMaxGroups) return false;
        v.name = given_name(i);
        lives.push_back(v);
    }
    return true;
}
}  // namespace societas
