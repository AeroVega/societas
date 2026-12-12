#include "society_internal.h"

#include <algorithm>

namespace societas {
namespace {
constexpr int practices[] = {culture::kGranaries, culture::kCanals, culture::kPlough};
constexpr int rites[] = {culture::kLeanYears, culture::kGuestRight};
constexpr int max_lives = 4096;

std::string given_name(size_t n) {
    const char *first[] = {"Ama", "Telu", "Sori", "Ira", "Keli", "Nara", "Oru", "Vala"};
    const char *last[] = {"ne", "ya", "ri", "sen", "ma", "vi", "lo", "thi"};
    return std::string(first[n % 8]) + last[(n / 8 + n) % 8] +
           (n >= 64 ? " " + std::to_string(n / 64 + 1) : "");
}
}  // namespace

int Society::inspiration_options(const Group &g, const People *p) const {
    int options = 0;
    if (acumen >= cost(0) && lives.size() < max_lives) {
        // Lives are chronological. Only the most recent generation can still be teaching.
        auto it = lives.rbegin();
        for (; it != lives.rend() && it->age(season) < GreatPerson::lifetime; ++it)
            if (it->group == g.id) break;
        if (it == lives.rend() || it->age(season) >= GreatPerson::lifetime) options = 7;
    }
    if (p && acumen >= cost(3))
        for (int i = 3; i < 5; ++i)
            if (p->culture.belief[rites[i - 3]] < culture::kBeliefHeld) options |= 1 << i;
    return options;
}

bool Society::can_inspire(int id, int choice) const {
    if (choice < 0 || choice >= 5) return false;
    const auto *g = group(id);
    return g && (inspiration_options(*g, people_of(g->people)) & (1 << choice));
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
    if (choice < 3) {
        lives.push_back({id, g.cell, choice, season, given_name(lives.size()), g.place});
        e.title = lives.back().name + " is born";
        e.text = "At " + g.place + ", a child will grow up to teach " +
                 culture::practice_name(practices[choice]) + ". Their first pupils will be their own neighbours.";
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
        const std::string work = culture::practice_name(p);
        if (teaching) {
            int pupils = 0, works = 0;
            for (Group &g : groups) {
                // First at home, then among their people, finally across borders near the birthplace.
                if (g.id != v.group && !(age >= 32 && home && g.people == home->people) &&
                    !(age == 52 && world.distance_km(g.cell, v.cell) <= GreatPerson::reach_km)) continue;
                auto &gc = g.culture;
                if (!gc.knows(p)) {
                    ++pupils;
                    gc.known |= 1u << p;
                    gc.from[p] = home ? home->people : g.people;
                    gc.heard[p] = 1.0f;
                }
                if (!g.survival.mobile() && g.way == Way::Farming &&
                    (p != culture::kCanals || world.land(g.cell).river) && gc.use[p] < 1.0f) {
                    gc.use[p] = 1.0f;
                    ++works;
                }
            }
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
            if (works) e.text += std::string(" ") + lesson[v.calling];
            if (!home) e.text += " The community of their childhood is gone.";
        } else {
            e.title = age == GreatPerson::lifetime ? v.name + " dies at 72" :
                      std::to_string(age) + " years since the birth of " + v.name;
            const auto using_now = std::count_if(groups.begin(), groups.end(),
                [p](const Group &g) { return g.culture.uses(p); });
            e.text = "Born at " + v.place + ", " + v.name + " taught " + work + " to " +
                     std::to_string(v.taught) + " communities. Across the world today, " +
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
            !r.get(v.calling) || v.calling < 0 || v.calling >= 3 ||
            !r.get(v.born) || v.born < 0 || v.born > season || (i && v.born < lives.back().born) ||
            !r.get_string(v.place, 4096) || !r.get(v.taught) || v.taught < 0 ||
            v.taught > 3 * people::kMaxGroups) return false;
        v.name = given_name(i);
        lives.push_back(v);
    }
    return true;
}
}  // namespace societas
