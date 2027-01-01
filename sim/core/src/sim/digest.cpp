#include "societas/sim/digest.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>
#include <unordered_map>

#include "societas/grid/hex_grid.h"
#include "societas/sim/ledger.h"

namespace societas::digest {

double kind_weight(RecordKind kind) {
    switch (kind) {
        case RecordKind::War:          return 6.0;
        case RecordKind::Upheaval:
        case RecordKind::Settlement:
        case RecordKind::Beast:        return 4.5;
        case RecordKind::Harvest:      return 4.5;
        case RecordKind::Arrival:
        case RecordKind::People:       return 4.0;
        case RecordKind::Raid:
        case RecordKind::Culture:      return 3.5;
        case RecordKind::Mana:         return 3.5;  // told without its payment (tells)
        case RecordKind::Contact:
        case RecordKind::River:
        case RecordKind::Storm:        return 3.5;
        case RecordKind::Problem:
        case RecordKind::Intervention:
        case RecordKind::Ground:
        case RecordKind::Myth:         return 3.0;
        case RecordKind::Deposit:      return 2.5;
        case RecordKind::Trade:        return 1.5;
        case RecordKind::Settled:      return 1.5;
        case RecordKind::Moved:        return 1.0;
        default:                       return 1.0;
    }
}

constexpr double kRoutineSettlement = 2.0;

bool tells(const RecordEntry &e) {
    return e.kind != RecordKind::Mana || e.title.rfind("Mana +", 0) == 0;
}

namespace {

template <class F> void each(const Society &s, F &&f) {
    s.archive.for_each(f);
    for (const RecordEntry &e : s.record) f(e);
}

// Whom and where the explorer follows, as the simulation has them now.
struct Followed {
    std::vector<int32_t> peoples, cells, groups;
    bool any = false;

    explicit Followed(const Society &s) {
        for (const ledger::Follow &f : s.follows) {
            if (f.kind == ledger::FollowKind::People) {
                peoples.push_back(f.id);
                for (const Group &g : s.groups)
                    if (g.people == f.id) cells.push_back(g.cell);
            } else if (const Group *g = s.group(f.id)) {
                groups.push_back(f.id);
                cells.push_back(g->cell);
            }
        }
        any = !s.follows.empty();
        std::sort(cells.begin(), cells.end());
    }

    bool touches(const Society &s, const RecordEntry &e, int cell) const {
        if (!any) return false;
        if (e.people >= 0 && std::find(peoples.begin(), peoples.end(), e.people) != peoples.end()) return true;
        if (cell >= 0 && std::binary_search(cells.begin(), cells.end(), cell)) return true;
        if (e.problem >= 0)
            if (const Problem *p = s.problem(e.problem))
                for (const int32_t id : p->groups)
                    if (std::find(groups.begin(), groups.end(), id) != groups.end()) return true;
        return false;
    }
};

struct Gathering {
    Moment m;
    double lead_weight = -1.0;
};

// (what is shared, which one, of what kind)
using Key = std::tuple<int, int64_t, int>;

}  // namespace

const RecordEntry *find(const Society &s, int32_t id) {
    for (const RecordEntry &e : s.record)
        if (e.id == id) return &e;
    return s.archive.find(id);
}

std::vector<const RecordEntry *> grew_from(const Society &s, int32_t id, int most, bool *missing) {
    std::vector<const RecordEntry *> out;
    if (missing) *missing = false;
    const RecordEntry *at = find(s, id);
    while (at && at->cause_record >= 0 && static_cast<int>(out.size()) < most) {
        // A cause is older than what came of it; anything else is a mistake that would go round.
        if (at->cause_record >= at->id) break;
        at = find(s, at->cause_record);
        if (at) out.push_back(at);
        else if (missing) *missing = true;
    }
    return out;
}

std::vector<const RecordEntry *> led_to(const Society &s, int32_t id, int most) {
    std::vector<const RecordEntry *> out;
    each(s, [&](const RecordEntry &e) {
        if (e.cause_record == id && tells(e)) out.push_back(&e);
    });
    std::sort(out.begin(), out.end(), [](const RecordEntry *a, const RecordEntry *b) { return a->id < b->id; });
    if (static_cast<int>(out.size()) > most) out.resize(static_cast<size_t>(std::max(most, 0)));
    return out;
}

Chronicle chronicle(const Society &s, const HexGrid &grid, const Query &q) {
    Chronicle out;
    std::vector<const RecordEntry *> all;
    all.reserve(s.record.size() + s.archive.size());
    each(s, [&](const RecordEntry &e) { all.push_back(&e); });
    out.held = static_cast<int>(all.size());
    out.dropped = s.archive.dropped();
    out.dropped_lasting = s.archive.dropped_lasting();
    const uint64_t accounted = static_cast<uint64_t>(all.size()) + out.dropped;
    const uint64_t written = static_cast<uint64_t>(std::max<int32_t>(s.next_record, 0));
    out.unrecorded = written > accounted ? written - accounted : 0;
    std::sort(all.begin(), all.end(), [](const RecordEntry *a, const RecordEntry *b) { return a->id < b->id; });
    if (!all.empty()) out.earliest_years = all.front()->years;

    const Followed followed(s);
    std::array<bool, kLastRecordKind + 1> seen{};
    std::vector<Gathering> gatherings;
    std::map<Key, size_t> open;
    for (const RecordEntry *e : all) {
        if (!tells(*e)) continue;
        if (e->years >= q.from_years && e->years <= q.to_years) ++out.span_entries;
        const int kind = static_cast<int>(e->kind);
        const bool first = !seen[static_cast<size_t>(kind)];
        seen[static_cast<size_t>(kind)] = true;
        const int cell = e->has_place ? grid.cell_at(e->place) : -1;
        const bool mine = followed.touches(s, *e, cell);
        // A town reached or a role taken states why; a village joining one or letting land go does not.
        const double base = e->kind == RecordKind::Settlement && e->cause.empty() ? kRoutineSettlement : kind_weight(e->kind);
        double weight = base + (mine ? kFollowedWeight : 0.0) + (first ? kFirstWeight : 0.0);
        if (e->has_before && e->has_after && e->before_people > 0.0)
            weight += std::min(2.0, std::fabs(e->after_people - e->before_people) / e->before_people * 8.0);

        // What it shares with others, strongest first.
        std::vector<Key> keys;
        if (e->problem >= 0) keys.emplace_back(0, e->problem, -1);
        if (e->cause_record >= 0) keys.emplace_back(1, e->cause_record, kind);
        if (cell >= 0) keys.emplace_back(2, cell, kind);
        else if (e->people >= 0) keys.emplace_back(3, e->people, kind);

        size_t at = gatherings.size();
        for (const Key &k : keys) {
            const auto it = open.find(k);
            if (it == open.end()) continue;
            // One problem is one story however long; anything else is a repeat only while recent.
            if (std::get<0>(k) != 0 && e->years - gatherings[it->second].m.last_years > kRepeatYears) continue;
            at = it->second;
            break;
        }
        if (at == gatherings.size()) {
            gatherings.emplace_back();
            gatherings.back().m.first_years = e->years;
            gatherings.back().m.last_years = e->years;
        } else {
            ++gatherings[at].m.count;
        }
        Gathering &g = gatherings[at];
        g.m.last_years = std::max(g.m.last_years, e->years);
        g.m.first_years = std::min(g.m.first_years, e->years);
        g.m.followed = g.m.followed || mine;
        g.m.weight = std::max(g.m.weight, weight);
        if (weight >= g.lead_weight) {
            g.lead_weight = weight;
            g.m.lead = e;
        }
        for (const Key &k : keys) open[k] = at;
    }

    std::vector<const Moment *> matching;
    for (const Gathering &g : gatherings) {
        const Moment &m = g.m;
        if (m.last_years < q.from_years || m.last_years > q.to_years || m.weight < q.min_weight ||
            (q.followed_only && !m.followed))
            continue;
        matching.push_back(&m);
        out.total_entries += m.count;
        out.by_kind[static_cast<size_t>(m.lead->kind)] += m.count;
    }
    out.total_moments = static_cast<int>(matching.size());
    std::sort(matching.begin(), matching.end(), [&](const Moment *a, const Moment *b) {
        if (q.by_weight && a->weight != b->weight) return a->weight > b->weight;
        if (a->last_years != b->last_years) return a->last_years > b->last_years;
        return a->lead->id > b->lead->id;
    });
    const int from = std::clamp(q.offset, 0, out.total_moments);
    const int to = std::min(out.total_moments, from + std::max(q.limit, 0));
    for (int i = from; i < to; ++i) out.moments.push_back(*matching[static_cast<size_t>(i)]);
    return out;
}

}  // namespace societas::digest
