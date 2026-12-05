// Myths (sprint 7): see sim/myths.h.
#include "societas/sim/myths.h"

#include <algorithm>
#include <cmath>

#include "society_internal.h"

namespace societas {

using namespace detail;

void Myth::save(ByteWriter &w) const {
    w.put(id);
    w.put(people);
    w.put(years);
    w.put(static_cast<int32_t>(kind));
    w.put<uint8_t>(blessed ? 1 : 0);
    put_vec(w, place);
    w.put(radius_km);
    w.put_string(title);
    w.put_string(story);
    w.put_string(effect);
    w.put(record);
    w.put(act_record);
    w.put(followers);
    w.put(told_years);
}

bool Myth::load(ByteReader &r) {
    int32_t k = 0;
    if (!r.get(id) || !r.get(people) || !get_finite(r, years) || !r.get(k) || k < 0 || k > kLastMythKind ||
        !get_bool(r, blessed) || !get_vec(r, place) || !get_finite(r, radius_km) || !r.get_string(title, 4096) ||
        !r.get_string(story, 4096) || !r.get_string(effect, 4096) || !r.get(record) || !r.get(act_record) ||
        !r.get(followers) || !get_finite(r, told_years))
        return false;
    kind = static_cast<MythKind>(k);
    return radius_km >= 0.0;
}

namespace detail {

double story_pull(const Society &s, const SocietyWorld &world, int32_t people, int cell) {
    double pull = 1.0;
    for (const Myth &m : s.myths) {
        if (m.people != people) continue;
        if (world.distance_km(m.place, world.grid().center(cell)) > m.radius_km) continue;
        pull *= m.blessed ? myths::kBlessedPull : myths::kCursedPull;
    }
    return pull;
}

void inherit_stories(Society &s, int32_t from, int32_t to) {
    const size_t n = s.myths.size();
    for (size_t i = 0; i < n; ++i) {
        if (s.myths[i].people != from) continue;
        Myth m = s.myths[i];
        m.id = s.next_myth++;
        m.people = to;
        m.followers = 0;
        s.myths.push_back(m);
    }
}

}  // namespace detail

}  // namespace societas
