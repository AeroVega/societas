#include "society_internal.h"

#include <algorithm>
#include <cmath>

namespace societas {

int Flame::Trial::score() const {
    int n = 0;
    for (int i = 0; i < horizon; ++i) n += (meals >> i) & 1;
    return n;
}

bool Flame::new_camp() const {
    if (trial.forecast < 0) return false;
    const auto next = std::upper_bound(branches.begin(), branches.end(), trial.start,
                                       [](int t, const Branch &b) { return t < b.born; });
    return next != branches.end() && next->born <= trial.start + horizon;
}

void Flame::Trial::save(ByteWriter &w) const {
    w.put(forecast);
    if (forecast < 0) return;
    w.put(start);
    w.put(meals);
    w.put(record);
    w.put_string(place);
    if (!place.empty()) detail::put_vec(w, site);
}

bool Flame::Trial::load(ByteReader &r, const Society &s) {
    if (!r.get(forecast) || forecast < -1 || forecast >= horizon) return false;
    if (forecast == -1) return true;
    const auto &f = s.flame;
    if (f.branches.size() < 2 || !r.get(start) || start < f.branches[1].born ||
        start > duration - horizon || start > f.elapsed || !r.get(meals) ||
        !r.get(record) || !r.get_string(place, 256)) return false;
    if (!place.empty() && (!detail::get_vec(r, site) || std::abs(length(site) - 1.0) > 1e-5)) return false;
    const int seasons = std::min(horizon, f.elapsed - start);
    if (meals < 0 || meals >= (1 << seasons) || score() > f.fed || seasons - score() > f.elapsed - f.fed) return false;
    if (seasons < horizon && f.active()) return record == -1;
    return record > f.origin && std::any_of(s.record.begin(), s.record.end(), [&](const RecordEntry &e) {
        return e.id == record && e.kind == RecordKind::Milestone && e.cause_record == f.origin;
    });
}

int Flame::shared() const {
    return static_cast<int>(std::count_if(branches.begin(), branches.end(),
                                          [](const Branch &b) { return b.carried >= people::kSeasons; }));
}

int Flame::index(int id) const {
    const auto it = std::lower_bound(branches.begin(), branches.end(), id,
                                     [](const Branch &b, int value) { return b.id < value; });
    return it != branches.end() && it->id == id ? static_cast<int>(it - branches.begin()) : -1;
}

void Flame::include(const Group &g, int parent, int born) {
    branches.push_back({g.id, parent, g.cell, born, g.population, detail::town(g)});
}

bool Society::can_light(int id, bool pass) const {
    if (id < 0 || !group(id)) return false;
    if (!pass) return !flame.active();
    return flame.active() && id != flame.bearer && flame.index(id) >= 0 &&
           (flame.elapsed >= flame.ready || !group(flame.bearer));
}

void Society::light(int id, bool pass, const Vec3 &at, double now) {
    if (!can_light(id, pass)) return;
    const auto &g = *group(id);
    RecordEntry e;
    e.kind = RecordKind::Intervention;
    e.has_place = true;
    e.place = at;
    e.years = now;
    if (!pass) {
        flame = {};
        flame.include(g, -1, 0);
        e.title = "The first flame at " + detail::town(g);
        e.text = "For a generation, follow these people and the new bands they send out. For " + std::to_string(Flame::goal) + " of 100 seasons, "
                 "let every branch eat at least nine tenths of what it needs.";
    } else {
        e.cause_record = flame.origin;
        e.title = "The flame passes to " + detail::town(g);
        const auto *old = group(flame.bearer);
        if (old) e.text = "Those at " + detail::town_in(*old) + " must manage without its warmth. ";
    }
    if (!e.text.empty() && e.text.back() != ' ') e.text += " ";
    e.text += "The fire cuts one group's need for food by a fifth. It stays with them for at least four seasons.";
    flame.bearer = id;
    flame.ready = flame.elapsed + people::kSeasons;
    const int entry_id = add(e).id;
    if (!pass) flame.origin = entry_id;
}

// Count the groups that actually ate this season. A new band starts its
// own tally next season. A parent disappearing cannot erase a hungry season.
bool Society::finish_flame_season(bool hungry, double now, const Vec3 &home) {
    if (!flame.active()) return false;
    ++flame.elapsed;
    if (!hungry) ++flame.fed;
    auto &trial = flame.trial;
    const bool measuring = trial.running();
    const int step = flame.elapsed - trial.start;
    if (measuring && !hungry) trial.meals |= 1 << (step - 1);
    if ((!measuring || step < Flame::horizon) && flame.elapsed < Flame::duration && group(flame.bearer))
        return false;
    int alive = 0;
    double population_now = 0;
    for (const auto &g : groups) {
        if (flame.index(g.id) < 0) continue;
        ++alive;
        population_now += g.population;
    }
    const bool resolved = measuring && (step == Flame::horizon || !alive);
    if (resolved) {
        RecordEntry result;
        result.kind = RecordKind::Milestone;
        result.has_place = true;
        const bool expected = !trial.place.empty();
        result.place = expected && !flame.new_camp() ? trial.site : home;
        result.years = now;
        result.cause_record = flame.origin;
        const int actual = trial.score();
        result.title = !alive ? "No hearth remains" : actual > trial.forecast ? "A third path" :
                       actual == trial.forecast ? "As foreseen" : "A leaner path";
        result.text = "Staying put or passing the flame promised at best " + std::to_string(trial.forecast) +
                      " well-fed seasons in eight. The family managed " + std::to_string(actual) + ".";
        if (flame.new_camp())
            result.next = expected ? "A new band set out, as one could foresee." :
                                                "Neither future showed a new band leaving. One did.";
        else if (expected)
            result.next = "One forecast showed a band setting out for " + trial.place +
                          ". In these eight seasons no new band left the family.";
        if (alive && actual > trial.forecast) {
            ++acumen;
            result.text += " You earned 1 Acumen.";
        }
        trial.record = add(result).id;
    }
    if (alive && flame.elapsed < Flame::duration) return resolved;
    RecordEntry e;
    e.kind = RecordKind::Milestone;
    e.has_place = true;
    e.place = home;
    e.years = now;
    e.cause_record = flame.origin;
    const auto &first = flame.branches.front();
    const bool kept = alive && flame.fed >= Flame::goal;
    e.title = std::string(kept ? "A generation fed at " : "The last ember of ") + first.place;
    e.text = "You began with " + detail::people_words(first.population) + ". " +
             counted(static_cast<double>(flame.branches.size()) - 1.0, "new band") + " set out. " +
             counted(alive, "community remains", "communities remain") + " with " + detail::people_words(population_now) +
             " between them. All ate enough in " + counted(flame.fed, "season") +
             ". The goal was " + std::to_string(Flame::goal) + " and a surviving community.";
    e.text += " " + std::to_string(flame.shared()) + " carried the flame for a year or more.";
    if (kept) {
        acumen += reward;
        e.text += " You earned " + std::to_string(reward) + " Acumen.";
    }
    if (kept && flame.shared() >= Flame::share_goal) {
        mana += Flame::reward;
        e.text += " You earned " + std::to_string(static_cast<int>(Flame::reward)) + " mana for sharing the fire.";
    }
    SharedFire legacy;
    for (const auto &b : flame.branches)
        if (b.carried >= people::kSeasons && group(b.id)) legacy.homes.push_back(b.id);
    if (legacy.homes.size() >= 2) {
        e.next = "The spare bowl. For the next generation, homes that kept the fire for a year will offer food "
                 "to one another in lean years, even where they have never traded. The way must still be open.";
    }
    flame.verdict = add(e).id;
    if (legacy.homes.size() >= 2) {
        legacy.ends = season + 1 + Flame::duration;
        legacy.source = flame.verdict;
        shared_fire = std::move(legacy);
    }
    return true;
}

void Flame::save(ByteWriter &w) const {
    w.put<uint32_t>(static_cast<uint32_t>(branches.size()));
    if (branches.empty()) return;
    w.put(bearer);
    w.put(elapsed);
    w.put(ready);
    w.put(fed);
    w.put(origin);
    w.put(verdict);
    for (const auto &b : branches) {
        w.put(b.id);
        w.put(b.parent);
        w.put(b.cell);
        w.put(b.born);
        w.put(b.population);
        w.put_string(b.place);
        w.put(b.hungry);
        w.put(b.carried);
    }
}

bool Flame::load(ByteReader &r, int cells, const Society &s) {
    uint32_t n;
    if (!r.get(n) || n > static_cast<uint32_t>(std::max(cells, 0)) * (duration + 1)) return false;
    *this = {};
    if (!n) return true;
    if (!r.get(bearer) || !r.get(elapsed) || elapsed < 0 || elapsed > duration || elapsed > s.season ||
        !r.get(ready) || ready < people::kSeasons || ready > elapsed + people::kSeasons ||
        !r.get(fed) || fed < 0 || fed > elapsed || !r.get(origin) || !r.get(verdict)) return false;
    auto recorded = [&](int id, RecordKind kind) {
        return std::any_of(s.record.begin(), s.record.end(), [&](const RecordEntry &e) {
            return e.id == id && e.has_place && e.kind == kind;
        });
    };
    if (origin < 0 || !recorded(origin, RecordKind::Intervention) ||
        (verdict != -1 && (verdict <= origin || !recorded(verdict, RecordKind::Milestone))) ||
        (elapsed == duration && verdict == -1)) return false;
    int carried = 0;
    for (uint32_t i = 0; i < n; ++i) {
        Branch b{};
        if (!r.get(b.id) || b.id < 0 || b.id >= s.next_group || (i && b.id <= branches.back().id) ||
            !r.get(b.parent) || (i ? index(b.parent) < 0 : b.parent != -1) ||
            !r.get(b.cell) || b.cell < 0 || b.cell >= cells || !r.get(b.born) ||
            b.born > elapsed || (i ? b.born < std::max(1, branches.back().born) : b.born != 0) ||
            !detail::get_finite(r, b.population) || b.population <= 0 || !r.get_string(b.place, 4096) ||
            !r.get(b.hungry) || b.hungry < 0 || b.hungry > elapsed - b.born ||
            !r.get(b.carried) || b.carried < 0 || b.carried > elapsed - b.born) return false;
        if (const Group *g = s.group(b.id); i && g && g->parent != b.parent) return false;
        carried += b.carried;
        branches.push_back(std::move(b));
    }
    return index(bearer) >= 0 && carried <= elapsed;
}

bool SharedFire::member(int id) const {
    return std::binary_search(homes.begin(), homes.end(), id);
}

void SharedFire::save(ByteWriter &w) const {
    detail::put_ids(w, homes);
    if (homes.empty()) return;
    w.put(ends);
    w.put(source);
    w.put(record);
    w.put(from);
    w.put(to);
    w.put(route);
    w.put(gifts);
    w.put(sent);
    w.put(arrived);
    if (!gifts) return;
    detail::put_ids(w, path);
    w.put_string(sender);
    w.put_string(receiver);
    w.put(first_sent);
    w.put(first_arrived);
}

bool SharedFire::load(ByteReader &r, int cells, const Society &s) {
    *this = {};
    if (!detail::get_ids(r, homes)) return false;
    if (homes.empty()) return true;
    if (homes.size() < 2 || homes.size() > static_cast<size_t>(std::max(cells, 0)) || homes.front() < 0 ||
        homes.back() >= s.next_group || !std::is_sorted(homes.begin(), homes.end()) ||
        std::adjacent_find(homes.begin(), homes.end()) != homes.end()) return false;
    if (!r.get(ends) || ends < Flame::duration || ends - Flame::duration > s.season ||
        !r.get(source) || source < 0 || !r.get(record) || !r.get(from) || !r.get(to) || !r.get(route) ||
        !r.get(gifts) || gifts < 0 || gifts > 3 * std::max(cells, 0) * Flame::duration ||
        !detail::get_finite(r, sent) || !detail::get_finite(r, arrived) || arrived > sent) return false;
    bool history = false, delivery = false;
    for (const auto &e : s.record) {
        if (e.id == source && e.kind == RecordKind::Milestone) history = true;
        if (e.id == record && e.kind == RecordKind::Trade && e.cause_record == source) delivery = true;
    }
    if (!history) return false;
    if (!gifts) return record == -1 && from == -1 && to == -1 && route == -1 && sent == 0 && arrived == 0;
    if (!detail::get_ids(r, path) || path.empty() ||
        std::any_of(path.begin(), path.end(), [cells](int c) { return c < 0 || c >= cells; }) ||
        !r.get_string(sender, 4096) || !r.get_string(receiver, 4096) ||
        !detail::get_finite(r, first_sent) || !detail::get_finite(r, first_arrived) ||
        first_arrived <= 0 || first_arrived > first_sent || first_sent > sent || first_arrived > arrived) return false;
    return delivery && source < record && member(from) && member(to) && from != to &&
           route >= 0 && route < s.next_route && arrived > 0;
}

}  // namespace societas
