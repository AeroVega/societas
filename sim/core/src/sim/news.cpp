#include "societas/sim/news.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "societas/sim/culture.h"
#include "societas/sim/ledger.h"
#include "societas/sim/society.h"
#include "society_internal.h"

namespace societas::news {

namespace {

std::string count_word(int32_t n) {
    static const char *small[] = {
        "zero", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve"
    };
    if (n >= 0 && n <= 12) return small[n];
    return std::to_string(n);
}

std::string cap_first(std::string s) {
    if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 'a' + 'A');
    return s;
}

std::string villages_word(int32_t n) {
    return n == 1 ? "1 village" : std::to_string(n) + " villages";
}

bool group_in_problem_followed(const Society &s, int32_t problem_id) {
    if (problem_id < 0 || s.follows.empty()) return false;
    const Problem *p = s.problem(problem_id);
    if (!p) return false;
    for (const int32_t gid : p->groups) {
        if (ledger::follows(s, ledger::FollowKind::Place, gid)) return true;
        if (const Group *g = s.group(gid))
            if (ledger::follows(s, ledger::FollowKind::People, g->people)) return true;
    }
    return false;
}

// Whether trouble strikes what the player is waiting on: a community whose act is being followed,
// a downwind neighbour losing food from an open weather cast, a family departing from one,
// a home of the family that carries the flame, or anyone the player's own act brought it to.
bool at_stake(const Society &s, const Event &ev) {
    const auto open_watch = [&](int32_t gid) {
        if (gid < 0) return false;
        if (s.flame.active() && s.flame.index(gid) >= 0) return true;
        for (const Watch &w : s.play.watches) {
            if (w.state != 0) continue;
            if (w.group == gid) return true;
            if (w.aim == Aim::Weather) {
                for (const WeatherTrace &t : s.weather_traces) {
                    if (t.record != w.record) continue;
                    for (const auto &c : t.changes)
                        if (c.group == gid && c.downwind < -0.5) return true;
                }
            }
        }
        return false;
    };
    const auto concerns = [&](int32_t gid) {
        if (open_watch(gid)) return true;
        if (const Group *g = s.group(gid); g && g->parent >= 0 && open_watch(g->parent)) return true;
        return false;
    };
    if (concerns(ev.group_id)) return true;
    const Problem *p = ev.problem >= 0 ? s.problem(ev.problem) : nullptr;
    return p && (p->cause_record >= 0 || std::any_of(p->groups.begin(), p->groups.end(), concerns));
}

}  // namespace

void FeedItem::save(ByteWriter &w) const {
    w.put(id);
    w.put(years);
    w.put(first_years);
    w.put(kind);
    w.put(static_cast<int32_t>(tier));
    w.put(weight);
    w.put(threshold);
    w.put<uint8_t>(followed ? 1 : 0);
    w.put<uint8_t>(acted ? 1 : 0);
    w.put<uint8_t>(paused ? 1 : 0);
    w.put<uint8_t>(slowed ? 1 : 0);
    w.put<uint8_t>(summary ? 1 : 0);
    w.put(count);
    w.put(people);
    w.put(bucket_decade);
    w.put(static_cast<int32_t>(bucket));
    w.put(bucket_scope);
    w.put(bucket_subkind);
    w.put_string(place_name);
    w.put_string(title);
    w.put<uint8_t>(has_place ? 1 : 0);
    detail::put_vec(w, place);
    w.put(problem);
    w.put(group_id);
    w.put(people_id);
}

bool FeedItem::load(ByteReader &r) {
    int32_t t = 0, b = 0;
    if (!r.get(id) || !detail::get_finite(r, years) || !detail::get_finite(r, first_years) ||
        !r.get(kind) || kind < 0 || kind >= kKinds ||
        !r.get(t) || t < 0 || t > static_cast<int32_t>(Tier::Headline) ||
        !detail::get_finite(r, weight) || !detail::get_finite(r, threshold) ||
        !detail::get_bool(r, followed) || !detail::get_bool(r, acted) ||
        !detail::get_bool(r, paused) || !detail::get_bool(r, slowed) ||
        !detail::get_bool(r, summary) ||
        !r.get(count) || count < 1 || !detail::get_finite(r, people) ||
        !r.get(bucket_decade) || !r.get(b) || b < 0 || b > static_cast<int32_t>(Bucket::Upheaval) ||
        !r.get(bucket_scope) || !r.get(bucket_subkind) ||
        !r.get_string(place_name) || !r.get_string(title) ||
        !detail::get_bool(r, has_place) || !detail::get_vec(r, place) ||
        !r.get(problem) || !r.get(group_id) || !r.get(people_id)) {
        return false;
    }
    tier = static_cast<Tier>(t);
    bucket = static_cast<Bucket>(b);
    return true;
}

void State::clear() {
    always_mask = 0;
    never_mask = 0;
    kind_counts.fill(0);
    last_kind_years.fill(-1e9);
    next_id = 1;
    feed_key = 0;
    first_uses_seen = 0;
    feed.clear();
}

Override State::override_of(int32_t kind) const {
    if (kind < 0 || kind >= kKinds) return Override::Auto;
    const uint32_t bit = 1u << static_cast<uint32_t>(kind);
    if (never_mask & bit) return Override::Never;
    if (always_mask & bit) return Override::Always;
    return Override::Auto;
}

bool State::set_override(int32_t kind, Override mode) {
    if (kind == -1) {
        if (always_mask == 0 && never_mask == 0) return false;
        always_mask = 0;
        never_mask = 0;
        return true;
    }
    if (kind < 0 || kind >= kKinds) return false;
    const uint32_t bit = 1u << static_cast<uint32_t>(kind);
    const uint32_t old_a = always_mask, old_n = never_mask;
    always_mask &= ~bit;
    never_mask &= ~bit;
    if (mode == Override::Always) always_mask |= bit;
    else if (mode == Override::Never) never_mask |= bit;
    return always_mask != old_a || never_mask != old_n;
}

void State::save(ByteWriter &w) const {
    w.put(always_mask);
    w.put(never_mask);
    for (int i = 0; i < kKinds; ++i) w.put(kind_counts[i]);
    for (int i = 0; i < kKinds; ++i) w.put(last_kind_years[i]);
    w.put(next_id);
    w.put(static_cast<uint32_t>(first_uses_seen));
    w.put(static_cast<uint32_t>(feed.size()));
    for (const FeedItem &item : feed) item.save(w);
}

bool State::load(ByteReader &r) {
    clear();
    uint32_t seen = 0, n = 0;
    if (!r.get(always_mask) || !r.get(never_mask)) return false;
    always_mask &= (1u << kKinds) - 1u;
    never_mask &= (1u << kKinds) - 1u;
    never_mask &= ~always_mask;  // never ambiguous
    for (int i = 0; i < kKinds; ++i)
        if (!r.get(kind_counts[i]) || kind_counts[i] < 0) return false;
    for (int i = 0; i < kKinds; ++i)
        if (!detail::get_finite(r, last_kind_years[i])) return false;
    if (!r.get(next_id) || next_id < 1 || !r.get(seen) || !r.get(n) || n > kMaxFeed) return false;
    first_uses_seen = static_cast<size_t>(seen);
    feed.resize(n);
    for (FeedItem &item : feed)
        if (!item.load(r)) return false;
    feed_key = 1;
    return true;
}

// The bar that rises with the world's size (population and settlement count).
// Early camp (300 people, 3 places)      -> ~24.8
// Growing region (50k people, 100 places)-> ~38.8
// Continental (1M people, 800 places)    -> ~47.4
// Planetwide (7.5M people, 2200 places)  -> ~52.8
double threshold(double world_population, size_t place_count) {
    const double pop_ratio = std::max(1.0, world_population / 200.0);
    const double places = static_cast<double>(std::max<size_t>(1, place_count));
    return 24.0 + 5.2 * std::log10(pop_ratio) + 1.5 * std::log10(places);
}

double kind_severity(int32_t kind) {
    switch (kind) {
        case kInterruptWar:         return 38.0;
        case kInterruptUpheaval:    return 36.0;
        case kInterruptHarvest:     return 36.0;
        case kInterruptCrisis:      return 30.0;
        case kInterruptPeople:      return 20.0;
        case kInterruptRaid:        return 18.0;
        case kInterruptPeace:       return 16.0;
        case kInterruptStirring:    return 15.0;
        case kInterruptWarning:     return 14.0;
        case kInterruptRaidWarning: return 14.0;
        case kInterruptSettled:     return 13.0;
        case kInterruptMana:        return 13.0;
        case kInterruptContact:     return 11.0;
        case kInterruptMove:        return 10.0;
        case kInterruptCulture:     return 9.0;
        case kInterruptMyth:        return 8.0;
        default:                    return 10.0;
    }
}

ScoreParts score(const Event &ev, double world_population, int32_t kind_count, double years_since_last) {
    ScoreParts out;
    const double pop_share = std::clamp(ev.people / std::max(world_population, 1.0), 0.0, 1.0);
    out.share = 45.0 * std::pow(pop_share, 0.45);
    switch (ev.first) {
        case FirstScope::World:    out.first = 38.0; break;
        case FirstScope::Landmass: out.first = 32.0; break;
        case FirstScope::People:   out.first = 12.0; break;
        case FirstScope::None:     out.first = 0.0;  break;
    }
    out.severity = kind_severity(ev.kind);
    if (ev.first == FirstScope::World || ev.first == FirstScope::Landmass) {
        out.rarity = 8.0;
    } else if (kind_count <= 0) {
        out.rarity = 10.0;
    } else if (years_since_last >= 30.0) {
        out.rarity = 8.0;
    } else if (years_since_last >= 10.0) {
        out.rarity = 4.0;
    } else if (years_since_last >= 3.0) {
        out.rarity = 0.0;
    } else {
        out.rarity = -6.0;
    }
    out.total = out.share + out.first + out.severity + out.rarity;
    return out;
}

bool touches_followed(const Society &s, const Event &ev) {
    if (s.follows.empty()) return false;
    if (ev.group_id >= 0 && ledger::follows(s, ledger::FollowKind::Place, ev.group_id)) return true;
    if (ev.people_id >= 0 && ledger::follows(s, ledger::FollowKind::People, ev.people_id)) return true;
    if (ev.other_people_id >= 0 && ledger::follows(s, ledger::FollowKind::People, ev.other_people_id)) return true;
    if (ev.problem >= 0 && group_in_problem_followed(s, ev.problem)) return true;
    return false;
}

bool touches_acted(const Society &s, const SocietyWorld &world, const Event &ev, double now_years) {
    if (ev.problem >= 0) {
        if (const Problem *p = s.problem(ev.problem))
            if (p->cause_record >= 0) return true;
    }
    if (ev.group_id >= 0) {
        for (const WeatherEvent &we : s.events) {
            if (!we.player() || now_years - we.end_years > kActedYears) continue;
            for (const int32_t gid : we.helped_groups) if (gid == ev.group_id) return true;
            for (const int32_t gid : we.harmed_groups) if (gid == ev.group_id) return true;
        }
    }
    if (!ev.has_place || !world.ready()) return false;
    for (const WeatherEvent &we : s.events) {
        if (!we.player() || now_years - we.end_years > kActedYears) continue;
        if (world.distance_km(we.center, ev.place) <= we.radius_km + 60.0) return true;
    }
    for (const RiverMove &rm : s.river_moves) {
        if (now_years - rm.years > kActedYears) continue;
        if (ev.group_id >= 0) {
            for (const int32_t gid : rm.losers) if (gid == ev.group_id) return true;
            for (const int32_t gid : rm.gainers) if (gid == ev.group_id) return true;
        }
        if (rm.target >= 0 && world.distance_km(world.grid().center(rm.target), ev.place) <= 250.0) return true;
        if (rm.from >= 0 && world.distance_km(world.grid().center(rm.from), ev.place) <= 250.0) return true;
    }
    for (const LandEdit &le : s.land_edits) {
        if (now_years - le.years > kActedYears) continue;
        if (le.center >= 0 && world.distance_km(world.grid().center(le.center), ev.place) <= 220.0) return true;
    }
    for (const Spring &sp : s.springs) {
        if (now_years - sp.years > kActedYears) continue;
        if (sp.cell >= 0 && world.distance_km(world.grid().center(sp.cell), ev.place) <= 200.0) return true;
    }
    for (const Pass &pa : s.passes) {
        if (now_years - pa.years > kActedYears) continue;
        if (pa.cell >= 0 && world.distance_km(world.grid().center(pa.cell), ev.place) <= 200.0) return true;
    }
    for (const Outbreak &ob : s.outbreaks) {
        if (now_years - ob.start_years > kActedYears) continue;
        if (ev.group_id >= 0 && ob.origin == ev.group_id) return true;
        if (world.distance_km(ob.center, ev.place) <= 250.0) return true;
    }
    return false;
}

std::string summary_title(const FeedItem &item) {
    const int32_t n = item.count;
    const std::string where = item.place_name.empty() ? "" : " in " + item.place_name;
    switch (item.bucket) {
        case Bucket::Trouble: {
            const int pk = item.bucket_subkind;
            if (pk == static_cast<int32_t>(ProblemKind::Drought)) {
                return "A dry decade" + where + ": " + villages_word(n) + " short of food";
            }
            if (pk == static_cast<int32_t>(ProblemKind::Flood)) {
                return "High water" + where + ": " + villages_word(n) + " flooded this decade";
            }
            if (pk == static_cast<int32_t>(ProblemKind::Cold)) {
                return "Cold seasons" + where + ": " + villages_word(n) + " short of food";
            }
            if (pk == static_cast<int32_t>(ProblemKind::Crowding)) {
                return "Crowded fields" + where + ": " + villages_word(n) + " short of food";
            }
            return "Lean seasons" + where + ": " + villages_word(n) + " short of food";
        }
        case Bucket::Settled:
            return cap_first(count_word(n)) + (n == 1 ? " new village settled" : " new villages settled") + where + " this decade";
        case Bucket::Moved:
            return cap_first(count_word(n)) + (n == 1 ? " group moved on" : " groups moved on") + where + " after hunger this decade";
        case Bucket::Culture: {
            if (item.bucket_subkind >= 0 && item.bucket_subkind < culture::kPractices) {
                return cap_first(count_word(n)) + (n == 1 ? " village took up " : " villages took up ") +
                       culture::practice_short(item.bucket_subkind) + " this decade";
            }
            return cap_first(count_word(n)) + (n == 1 ? " new practice or work" : " new practices and works") + " this decade";
        }
        case Bucket::Raid:
            return cap_first(count_word(n)) + (n == 1 ? " raid" : " raids") + where + " this decade";
        case Bucket::Contact:
            return cap_first(count_word(n)) + (n == 1 ? " new contact" : " new contacts") + " between peoples this decade";
        case Bucket::Myth:
            return cap_first(count_word(n)) + (n == 1 ? " new story" : " new stories") + " told this decade";
        case Bucket::Upheaval:
            return cap_first(count_word(n)) + (n == 1 ? " tremor" : " tremors") + where + " this decade";
        case Bucket::None:
        default:
            return item.title;
    }
}

namespace {

void push_or_merge(State &st, FeedItem item) {
    if (item.tier == Tier::Feed && item.bucket != Bucket::None) {
        // Search newest-first for an open bucket from the same decade.
        for (auto it = st.feed.rbegin(); it != st.feed.rend(); ++it) {
            if (it->tier == Tier::Feed &&
                it->bucket == item.bucket &&
                it->bucket_decade == item.bucket_decade &&
                it->bucket_scope == item.bucket_scope &&
                it->bucket_subkind == item.bucket_subkind) {
                it->count += item.count;
                it->people += item.people;
                it->years = std::max(it->years, item.years);
                it->weight = std::max(it->weight, item.weight);
                it->summary = it->count > 1;
                if (it->place_name.empty() && !item.place_name.empty()) it->place_name = item.place_name;
                it->title = summary_title(*it);
                // Move updated summary to the back (newest) so the feed reflects recent activity.
                FeedItem updated = *it;
                st.feed.erase(std::next(it).base());
                st.feed.push_back(std::move(updated));
                ++st.feed_key;
                return;
            }
        }
    }
    item.id = st.next_id++;
    if (item.summary) item.title = summary_title(item);
    st.feed.push_back(std::move(item));
    if (st.feed.size() > kMaxFeed) st.feed.erase(st.feed.begin());
    ++st.feed_key;
}

Bucket bucket_for(int32_t kind) {
    switch (kind) {
        case kInterruptWarning:
        case kInterruptCrisis:      return Bucket::Trouble;
        case kInterruptSettled:     return Bucket::Settled;
        case kInterruptMove:        return Bucket::Moved;
        case kInterruptCulture:     return Bucket::Culture;
        case kInterruptRaidWarning:
        case kInterruptRaid:        return Bucket::Raid;
        case kInterruptContact:     return Bucket::Contact;
        case kInterruptMyth:        return Bucket::Myth;
        case kInterruptStirring:    return Bucket::Upheaval;
        default:                    return Bucket::None;
    }
}

}  // namespace

void summarize_capabilities(Society &s, SocietyWorld &world, double now_years) {
    if (s.news.first_uses_seen > s.first_uses.size()) {
        s.news.first_uses_seen = s.first_uses.size();
        return;
    }
    if (s.news.first_uses_seen == s.first_uses.size()) return;
    const int32_t decade = static_cast<int32_t>(std::floor(now_years / 10.0));
    std::array<int32_t, culture::kPractices> counts{};
    std::array<int32_t, culture::kPractices> sample_cell{};
    sample_cell.fill(-1);
    for (size_t i = s.news.first_uses_seen; i < s.first_uses.size(); ++i) {
        const auto &fu = s.first_uses[i];
        if (fu.practice >= 0 && fu.practice < culture::kPractices) {
            ++counts[fu.practice];
            sample_cell[fu.practice] = fu.cell;
        }
    }
    s.news.first_uses_seen = s.first_uses.size();
    const double world_pop = s.population();
    const double bar = threshold(world_pop, s.groups.size());
    for (int p = 0; p < culture::kPractices; ++p) {
        if (counts[p] <= 0) continue;
        // Only summarize village-level spreads when multiple places exist (avoids duplicating single-village opening).
        if (s.groups.size() < 4 && counts[p] < 2) continue;
        FeedItem item;
        item.years = now_years;
        item.first_years = now_years;
        item.kind = kInterruptCulture;
        item.tier = Tier::Feed;
        item.weight = kind_severity(kInterruptCulture);
        item.threshold = bar;
        item.count = counts[p];
        item.summary = true;
        item.bucket_decade = decade;
        item.bucket = Bucket::Culture;
        item.bucket_scope = -1;
        item.bucket_subkind = p;
        if (sample_cell[p] >= 0 && world.ready()) {
            item.has_place = true;
            item.place = world.grid().center(sample_cell[p]);
            item.place_name = world.place_of(sample_cell[p]);
        }
        item.title = summary_title(item);
        push_or_merge(s.news, std::move(item));
    }
}

}  // namespace societas::news

namespace societas::detail {

void notify_event(Ctx &x, news::Event ev) {
    Society &s = x.s;
    const int32_t kind = ev.kind;
    if (kind < 0 || kind >= news::kKinds) return;

    // Infer affected population when the caller didn't pass an explicit count.
    if (ev.people <= 0.0) {
        if (ev.problem >= 0) {
            if (const Problem *p = s.problem(ev.problem)) {
                ev.people = p->people;
                if (ev.subkind < 0) ev.subkind = static_cast<int32_t>(p->kind);
                if (ev.place_name.empty()) {
                    const Group *lead = nullptr;
                    for (const int32_t id : p->groups)
                        if (const Group *g = s.group(id); g && (!lead || g->population > lead->population)) lead = g;
                    if (lead && !lead->place.empty()) ev.place_name = lead->place;
                    else if (x.world.ready()) ev.place_name = x.world.place_of(x.world.grid().cell_at(p->center));
                    else ev.place_name = p->place;
                }
            }
        } else if (ev.group_id >= 0) {
            if (const Group *g = s.group(ev.group_id)) {
                ev.people = g->population;
                if (ev.people_id < 0) ev.people_id = g->people;
                if (ev.place_name.empty()) ev.place_name = g->place;
            }
        } else if (ev.people_id >= 0) {
            double pop_a = 0.0, pop_b = 0.0;
            for (const Group &g : s.groups) {
                if (g.people == ev.people_id) pop_a += g.population;
                if (ev.other_people_id >= 0 && g.people == ev.other_people_id) pop_b += g.population;
            }
            ev.people = ev.other_people_id >= 0 ? 2.0 * std::min(pop_a, pop_b) : pop_a;
        }
    }

    const double world_pop = s.population();
    const double bar = news::threshold(world_pop, s.groups.size());
    const int32_t prev_count = s.news.kind_counts[kind];
    const double years_since = x.now - s.news.last_kind_years[kind];
    const news::ScoreParts sc = news::score(ev, world_pop, prev_count, years_since);
    const bool followed = news::touches_followed(s, ev);
    const bool acted = news::touches_acted(s, x.world, ev, x.now);

    s.news.kind_counts[kind] = prev_count + 1;
    s.news.last_kind_years[kind] = x.now;

    // Determine whether this event is a Headline (pauses or slows) vs Feed.
    const news::Override ov = s.news.override_of(kind);

    bool pause = false;
    bool slow = false;
    // Time stops for what matters: a crisis that is large, followed or at stake; a warning of one
    // that the player follows or has at stake; how an act of theirs came out; and the first
    // harvest. Milestones wait in the feed, however near to an old act they happen.
    const bool long_run = s.run_until == RunUntil::Result || s.run_until == RunUntil::Decision;
    const bool stake = news::at_stake(s, ev);
    const bool crisis = kind == kInterruptCrisis || kind == kInterruptWar || kind == kInterruptUpheaval || kind == kInterruptRaid;
    const bool warning = kind == kInterruptWarning || kind == kInterruptRaidWarning;

    if (s.attention == Attention::Never || s.news_never_stops) {
        // Muted: nothing interrupts; everything still enters the feed & record.
        pause = false;
        slow = false;
    } else if (ov == news::Override::Never) {
        pause = false;
        slow = false;
    } else if (ov == news::Override::Always) {
        pause = true;
    } else if (long_run) {
        pause = (crisis && (followed || stake || sc.total >= bar)) || (warning && stake && s.run_until == RunUntil::Decision && s.flame.fed < Flame::goal);
    } else if (s.attention == Attention::Everything) {
        pause = true;
    } else {
        // Scaled mode (Attention::Problems = default, Attention::Crises = higher bar).
        const double effective_bar = (s.attention == Attention::Crises) ? (bar + 10.0) : bar;
        const bool large = sc.total >= effective_bar;
        pause = ev.own || ((crisis || warning || kind == kInterruptMove) && (followed || stake)) ||
                (large && (crisis || kind == kInterruptHarvest)) ||
                (s.run_until == RunUntil::Event && (large || followed));  // asked for: the next event of any kind
        slow = !pause && large;
    }

    // Cooldown & problem repeat rules.
    const bool priority = followed || stake || ev.own || ov == news::Override::Always;
    const bool repeat = ev.problem >= 0 && s.problem(ev.problem) && s.problem(ev.problem)->alerted;
    const bool soon = x.now - s.interrupt.years < society::kQuietYears && kind != kInterruptHarvest;
    const bool bypass_cooldown = kind == kInterruptWar || kind == kInterruptUpheaval ||
                                 kind == kInterruptHarvest || priority;
    if (repeat || (soon && !bypass_cooldown)) {
        pause = false;
        slow = false;
    }

    if (s.run_until == RunUntil::Event) {
        if (!pause) {
            // Fast-forward only stops on a pause; still record into feed below.
            slow = false;
        } else {
            s.run_until = RunUntil::None;
        }
    }

    const bool headline = pause || slow;
    // Build feed item (always recorded in the feed, gathered into summaries when sub-threshold).
    news::FeedItem item;
    item.years = x.now;
    item.first_years = x.now;
    item.kind = kind;
    item.tier = headline ? news::Tier::Headline : news::Tier::Feed;
    item.weight = sc.total;
    item.threshold = bar;
    item.followed = followed;
    item.acted = acted;
    item.paused = pause;
    item.slowed = slow;
    item.count = 1;
    item.people = ev.people;
    item.bucket_decade = static_cast<int32_t>(std::floor(x.now / 10.0));
    item.bucket = headline ? news::Bucket::None : news::bucket_for(kind);
    item.bucket_subkind = ev.subkind;
    if (ev.has_place && x.world.ready()) {
        const int cell = x.world.grid().cell_at(ev.place);
        item.bucket_scope = (item.bucket == news::Bucket::Trouble || item.bucket == news::Bucket::Settled ||
                             item.bucket == news::Bucket::Moved || item.bucket == news::Bucket::Raid ||
                             item.bucket == news::Bucket::Upheaval)
                                ? x.world.region_of(cell)
                                : -1;
        if (ev.place_name.empty()) ev.place_name = x.world.place_of(cell);
    }
    item.place_name = ev.place_name;
    item.title = ev.text;
    item.has_place = ev.has_place;
    item.place = ev.place;
    item.problem = ev.problem;
    item.group_id = ev.group_id;
    item.people_id = ev.people_id;
    news::push_or_merge(s.news, std::move(item));

    if (!headline) return;

    // Leave the event that stopped the clock visible if more happen in this step.
    if (x.req.pause && s.interrupt.paused) return;
    if (ev.problem >= 0)
        for (Problem &p : s.problems)
            if (p.id == ev.problem) p.alerted = true;
    s.interrupt.years = x.now;
    s.interrupt.kind = kind;
    s.interrupt.paused = pause;
    s.interrupt.text = ev.text;
    s.interrupt.has_place = ev.has_place;
    s.interrupt.place = ev.place;
    s.interrupt.problem = ev.problem;
    s.interrupt.voice = -1;
    s.interrupt.weight = sc.total;
    s.interrupt.followed = followed;
    s.interrupt.acted = acted;
    x.req.pause = x.req.pause || pause;
    x.req.slow = x.req.slow || slow;
}

void notify(Ctx &x, int kind, const std::string &text, bool has_place, const Vec3 &place, int32_t problem) {
    news::Event ev;
    ev.kind = kind;
    ev.text = text;
    ev.has_place = has_place;
    ev.place = place;
    ev.problem = problem;
    notify_event(x, std::move(ev));
}

}  // namespace societas::detail
