// Myths (sprint 7): see sim/myths.h.
#include "societas/sim/myths.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "society_internal.h"
#include "societas/sim/eon.h"
#include "societas/sim/ruins.h"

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

void drawn_by_story(Ctx &x, const Group &g);
void avoided_by_story(Ctx &x, int32_t people, int cell);

bool flood_ground(SocietyWorld &world, int cell) {
    const LandYield &y = world.land(cell);
    return y.river && y.floodplain > 0.0;
}

// The people's calendar: the society's times count the planet's years from
// the emergence (sprint 12, decision 4), year 1 the first.
int year_number(const Ctx &, double years) { return static_cast<int>(std::floor(years)) + 1; }

double story_pull(const Society &s, SocietyWorld &world, int32_t people, int cell) {
    double pull = 1.0;
    for (const Myth &m : s.myths) {
        if (m.people != people) continue;
        if (world.distance_km(m.place, world.grid().center(cell)) > m.radius_km) continue;
        // A flood story keeps them off the flood ground only (sprint 8; sprint 7 kept them out of the whole valley).
        if (m.kind == MythKind::Flood && !flood_ground(world, cell)) continue;
        // A storm that took a village keeps them off the low shore, not the country behind it.
        if (m.kind == MythKind::Storm && !m.blessed && !world.land(cell).coast) continue;
        pull *= m.blessed ? myths::kBlessedPull : myths::kCursedPull;
    }
    return pull * storm_lore::shun(s, world, people, cell);
}

namespace {

// The flood story of a people that covers a cell of flood ground, if any.
const Myth *flood_memory(const Society &s, SocietyWorld &world, int32_t people, int cell) {
    if (!flood_ground(world, cell)) return nullptr;
    for (const Myth &m : s.myths)
        if (m.people == people && m.kind == MythKind::Flood &&
            world.distance_km(m.place, world.grid().center(cell)) <= m.radius_km)
            return &m;
    return nullptr;
}

// The side a village builds toward to get above the flood line: the
// cell's highest neighbour on land.
int32_t uphill_of(SocietyWorld &world, int cell) {
    const HexGrid &grid = world.grid();
    int32_t best = -1;
    float best_h = -1e30f;
    for (int e = grid.neighbor_begin(cell); e < grid.neighbor_end(cell); ++e) {
        const int k = grid.neighbor(e);
        const float h = world.elevation()[k];
        if (h <= world.sea()) continue;
        if (h > best_h) {
            best_h = h;
            best = k;
        }
    }
    return best;
}

}  // namespace

void build_above_flood(Ctx &x, Group &g) {
    const Myth *m = flood_memory(x.s, x.world, g.people, g.cell);
    if (!m) {
        g.above_flood_years = -1.0;
        g.uphill = g.flood_myth = -1;
        return;
    }
    if (g.above_flood() && g.flood_myth >= 0) return;  // already there
    g.above_flood_years = x.now;
    g.uphill = uphill_of(x.world, g.cell);
    g.flood_myth = m->id;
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

namespace {

const Myth *tell_story(Ctx &x, int32_t people, MythKind kind, bool blessed, const Vec3 &place, const std::string &where,
                       const std::string &old_where, int32_t act_record, const BeastStory *beast = nullptr) {
    Society &s = x.s;
    if (!s.people_of(people)) return nullptr;
    int count = 0;
    for (const Myth &m : s.myths) {
        if (m.people != people) continue;
        ++count;
        // Sprint 8: one flood, one story (a flood that comes back and ends twice was told twice).
        if (kind == MythKind::Flood && m.kind == kind && act_record >= 0 && m.act_record == act_record) return nullptr;
        // A story of the same kind about the same place is retold, not told anew.
        if (m.blessed == blessed && x.world.distance_km(m.place, place) < myths::kNearKm) return nullptr;
    }
    if (count >= myths::kMaxPerPeople) return nullptr;
    const std::string them = who(x, people);
    Myth m;
    m.id = s.next_myth++;
    m.people = people;
    m.years = x.now;
    m.kind = kind;
    m.blessed = blessed;
    m.place = place;
    m.radius_km = beast ? beast->radius_km : blessed ? myths::kBlessedKm : myths::kCursedKm;
    switch (kind) {
        case MythKind::Rain:
            m.title = "The rain that came to " + where;
            m.story = "In the year the grain withered at " + where +
                      ", clouds came from nowhere and the rain fell for half a year. The grain stood up again. The old ones say that land is kind to " +
                      them + ".";
            break;
        case MythKind::ClearSkies:
            m.title = "The summer the sky cleared over " + where;
            m.story = "The year the water rose and the rain would not stop, the sky over " + where +
                      " cleared, and the fields came up out of the mud. The old ones say the sun keeps that land.";
            break;
        case MythKind::RiverCame:
            m.title = "The river that came to " + where;
            m.story = "Once the river ran elsewhere. Then one flood season it broke from its bed and came to " + where +
                      ", and the dry ground grew green. The old ones say the river chose that land.";
            break;
        case MythKind::RiverLeft:
            m.title = "The river that left " + old_where;
            m.story = "The river left the fields of " + old_where + " one flood season and went to " + where +
                      ". The old ones say: where the river goes, follow it.";
            break;
        case MythKind::Founding:
            m.title = "How the first people came through at " + where;
            m.story = "When the first people came to " + where + ", the winters were long and the food was thin, and some did not see the spring. Those who did kept to the land and learned it. The old ones say the place tests the ones it keeps.";
            break;
        case MythKind::Flood:
            // Sprint 8: named for its place, so two floods' stories can be told apart.
            m.title = "The year the river rose at " + where;
            m.story = "At " + where + " the river rose over the fields and took the houses, and the people in them. " +
                      sentence(them) + " build above the flood line there now, and will not live on the river's flood ground.";
            break;
        case MythKind::Beast:
        case MythKind::Storm:
            m.title = beast->title;
            m.story = beast->story;
            break;
    }
    m.effect = beast ? beast->effect
               : kind == MythKind::Founding ? "They remember " + where + " as the place they began, and new settlements draw toward it."
               : blessed                  ? "They settle near " + where + ", which they think blessed."
               : kind == MythKind::Flood ? "They will not live on the flood ground at " + where +
                                               ": their villages there stand above the flood line, and new ones settle drier land."
                                         : "They will not settle in " + where + ", which they think cursed.";
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Myth;
    e.title = "A story " + them + " tell: " + m.title;
    e.text = m.story;
    const RecordEntry *act = s.entry(act_record);
    e.cause = act ? "It grew from: " + act->title + "." : "It grew from what happened there.";
    e.cause_record = act_record;
    e.effect = m.effect;
    e.next = "Stories travel with a people: a people that splits from " + them + " will tell it too." +
             (beast ? "" : " Nobody in it knows anyone did anything.");
    e.has_place = true;
    e.place = place;
    e.people = people;
    m.record = s.add(e).id;
    m.act_record = act_record;
    s.myths.push_back(m);
    award(x, kEarnedMyth, "A story is told: " + m.title + ". Stories are history remembered.", &m.place);
    news::Event ev;
    ev.kind = kInterruptMyth;
    ev.text = e.title;
    ev.has_place = true;
    ev.place = place;
    ev.people_id = people;
    notify_event(x, std::move(ev));
    return &s.myths.back();
}

std::string short_place(SocietyWorld &world, const Vec3 &at) { return world.place_of(world.grid().cell_at(at)); }

}  // namespace

int32_t tell_beast_story(Ctx &x, int32_t people, bool blessed, const Vec3 &place, const BeastStory &story, int32_t record) {
    const Myth *m = tell_story(x, people, MythKind::Beast, blessed, place, "", "", record, &story);
    return m ? m->id : -1;
}

int32_t tell_storm_story(Ctx &x, int32_t people, bool blessed, const Vec3 &place, const BeastStory &story, int32_t record) {
    const Myth *m = tell_story(x, people, MythKind::Storm, blessed, place, "", "", record, &story);
    return m ? m->id : -1;
}

// The start sprint: the first people's story of the place they began in, told
// when a hard start's first generation comes through a lean time.
void founding_story(Ctx &x) {
    Society &s = x.s;
    if (s.peoples.empty()) return;
    const Vec3 place = x.species.origin;
    tell_story(x, s.peoples.front().id, MythKind::Founding, true, place, short_place(x.world, place), "", s.start_record);
}

void weather_story(Ctx &x, const WeatherEvent &e, const RecordEntry &act) {
    Society &s = x.s;
    double reached = 0.0;
    Group *lead = nullptr;
    for (const int32_t id : e.helped_groups)
        if (Group *g = s.group(id)) {
            reached += g->population;
            if (!lead || g->population > lead->population) lead = g;
        }
    if (!lead) return;
    const bool wet = e.rain_mm > 0.0 || e.hold_share < 0.0;
    const std::string where = short_place(x.world, e.center);

    // Repeated wet rescues become stories of unusually wet years, even without a single
    // dramatic crisis rescue, and deepen an existing rain story into a memory of wet years.
    if (wet && e.helped >= 0.5 * myths::kMinFood) {
        int wet_casts = 0;
        for (const RecordEntry &rec : s.record) {
            if (rec.kind != RecordKind::Intervention || !rec.has_place) continue;
            if (x.now - rec.years > 30.0) continue;
            if (x.world.distance_km(rec.place, e.center) > myths::kNearKm) continue;
            if (rec.title.rfind("Rain", 0) == 0 || rec.title.rfind("Monsoon", 0) == 0 ||
                rec.title.rfind("A wet decade", 0) == 0 || rec.title.rfind("Sea mist", 0) == 0)
                ++wet_casts;
        }
        if (wet_casts >= 2) {
            // Encourage storage habits as the community learns to keep the wet years' bounty.
            lead->culture.need[culture::kGranaries] = std::min(100.0f, lead->culture.need[culture::kGranaries] + 0.35f);
            for (Myth &m : s.myths) {
                if (m.people != lead->people || m.kind != MythKind::Rain) continue;
                if (x.world.distance_km(m.place, e.center) >= myths::kNearKm) continue;
                if (m.title.rfind("The wet years", 0) != 0) {
                    const std::string them = who(x, lead->people);
                    m.title = "The wet years of " + where;
                    m.story = "Season after season the clouds lingered over " + where +
                              " and filled the granaries beyond memory. The old ones still speak of the wet years, and say that valley favours " +
                              them + ".";
                    RecordEntry re;
                    re.years = x.now;
                    re.kind = RecordKind::Myth;
                    re.title = "A story retold by " + them + ": " + m.title;
                    re.text = m.story;
                    re.cause = "Repeated wet harvests turned an earlier memory into a story of the wet years.";
                    re.cause_record = act.id;
                    re.effect = m.effect;
                    re.next = "Nobody in the valley knows anyone sent the rain: they remember the skies and the harvests.";
                    re.has_place = true;
                    re.place = m.place;
                    re.people = lead->people;
                    s.add(re);
                }
                return;
            }
            if (const Myth *created = tell_story(x, lead->people, MythKind::Rain, true, e.center, where, "", act.id)) {
                for (Myth &m : s.myths) {
                    if (m.id != created->id) continue;
                    const std::string them = who(x, lead->people);
                    m.title = "The wet years of " + where;
                    m.story = "Season after season the clouds lingered over " + where +
                              " and filled the granaries beyond memory. The old ones still speak of the wet years, and say that valley favours " +
                              them + ".";
                    if (RecordEntry *re = s.entry(m.record)) {
                        re->title = "A story " + them + " tell: " + m.title;
                        re->text = m.story;
                    }
                    break;
                }
            }
            return;
        }
    }

    // An answer to a warning that kept hunger away (or ended it), for many of the people it reached.
    if (act.problem < 0 || e.helped < myths::kMinFood) return;
    const Problem *p = s.problem(act.problem);
    if (p && p->stage == ProblemStage::Crisis) return;
    if (e.helped < myths::kMinShare * reached) return;
    tell_story(x, lead->people, wet ? MythKind::Rain : MythKind::ClearSkies, true, e.center,
               where, "", act.id);
}

namespace {

std::string lost_words(const Problem &p) {
    std::string lost;
    if (p.deaths >= 1.0) lost = people_words(p.deaths) + " died of hunger after it";
    if (p.left >= 1.0) lost += (lost.empty() ? "" : ", and ") + people_words(p.left) + " left for new land";
    return lost.empty() ? std::string("no one died") : lost;
}

// Sprint 8: the villages the flood reached, of the people who tell its
// story, move above the flood line where they stand on its flood ground.
// (Their other villages that it didn't reach keep their ways; new villages
// of theirs near there build above the flood line from the start.) Each
// village leaves its old site on the riverbank, which the land keeps.
void move_above_flood(Ctx &x, const Myth &m, const Problem &p) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    std::vector<size_t> moved;
    for (size_t i = 0; i < s.groups.size(); ++i) {
        Group &g = s.groups[i];
        if (g.people != m.people || g.above_flood()) continue;
        if (std::find(p.groups.begin(), p.groups.end(), g.id) == p.groups.end()) continue;
        build_above_flood(x, g);
        if (g.above_flood()) moved.push_back(i);
    }
    if (moved.empty()) return;
    const std::string them = who(x, m.people);
    const int flood_year = year_number(x, p.began_years);
    // Why the river rose there, when the record traces it to a moved river: for the
    // record, the flood's; for each old site, only where the move watered that land.
    std::string river;
    const RiverMove *move = nullptr;
    if (const RecordEntry *act = s.entry(p.cause_record))
        if (act->kind == RecordKind::River) {
            river = " The river ran there because it was moved in year " + thousands(year_number(x, act->years)) + ".";
            for (const RiverMove &rm : s.river_moves)
                if (rm.record == act->id) move = &rm;
        }
    // The record names the moved river only when it ran through one of these villages' land.
    bool watered_here = false;
    for (const size_t i : moved)
        watered_here = watered_here || (move && std::find(move->watered.begin(), move->watered.end(), s.groups[i].cell) != move->watered.end());
    if (!watered_here) river.clear();
    // The village the flood hit hardest first (the biggest), then the others.
    std::stable_sort(moved.begin(), moved.end(),
                     [&](size_t a, size_t b) { return s.groups[a].population > s.groups[b].population; });
    const std::string first = s.groups[moved.front()].place;
    const size_t others = moved.size() - 1;
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Settled;
    e.title = "Above the flood line: " + them + " rebuild uphill at " + first +
              (others == 0 ? std::string() : others == 1 ? " and one other village" : " and " + thousands(others) + " other villages");
    std::string all;
    for (size_t k = 0; k < moved.size(); ++k)
        all += (k == 0 ? "" : k + 1 == moved.size() ? " and " : ", ") + s.groups[moved[k]].place;
    e.text = "At " + all + ", " + them +
             " rebuild their homes and granaries uphill within the same district and still farm the flood ground below. " +
             (others == 0 ? "The old village by the river stands empty." : "The old villages by the river stand empty.");
    e.cause = "They tell of " + m.title + ": " + lost_words(p) + "." + river;
    e.cause_record = m.record;
    e.effect = "In the next flood, their granaries will stay dry. New villages of theirs pass by the flood ground there, the richest land, for drier land.";
    e.next = "The old village site stays on the riverbank. Nobody tells them to keep away from the water: they remember.";
    e.has_place = true;
    e.place = world.grid().center(s.groups[moved.front()].cell);
    e.people = m.people;
    const int32_t entry = s.add(e).id;
    for (const size_t i : moved) {
        const Group &g = s.groups[i];
        Mark mk = ruin_mark(x, g, RuinCause::Flood, false, MarkKind::OldVillage);
        mk.toward = g.uphill;
        mk.myth = m.id;
        mk.record = entry;
        const bool moved_here = move && std::find(move->watered.begin(), move->watered.end(), g.cell) != move->watered.end();
        mk.clue = "The old village of " + g.place + ", on the river's flood ground. In year " + thousands(flood_year) +
                  " the river rose here: " + lost_words(p) + "." +
                  (moved_here ? " The river ran here because it was moved in year " +
                                    thousands(year_number(x, move->years)) + "."
                              : std::string()) +
                  " Its people rebuilt above the flood line, on the valley side. They tell of " + m.title + ".";
        ruins::add_mark(s, std::move(mk));
    }
}

}  // namespace

void flood_story(Ctx &x, const Problem &p) {
    if (p.kind != ProblemKind::Flood) return;
    for (const RecordEntry &e : x.s.record)
        if ((e.kind == RecordKind::Intervention || e.kind == RecordKind::River) && e.problem == p.id) return;
    Group *lead = nullptr;
    for (const int32_t id : p.groups)
        if (Group *g = x.s.group(id))
            if (!lead || g->population > lead->population) lead = g;
    if (!lead) return;
    const Vec3 at = x.world.grid().center(lead->cell);
    // Repeated floods on the same flood ground teach survivors to move above the flood line
    // and build canals even when each single flood killed fewer than kFloodDeaths.
    int recent_floods = p.returns;
    for (const RecordEntry &e : x.s.record) {
        if (e.id == p.record || e.kind != RecordKind::Problem || !e.has_place) continue;
        if (x.now - e.years > 30.0) continue;
        if (e.title.rfind("The river floods", 0) != 0) continue;
        if (x.world.distance_km(e.place, at) <= 45.0) ++recent_floods;
    }
    const bool deadly = p.deaths >= myths::kFloodDeaths;
    const bool repeated = p.record >= 0 && recent_floods >= 1 && (p.deaths >= 4.0 || p.left >= 10.0);
    if (!deadly && !repeated) return;
    // Sprint 8: the story is about the hardest-hit village's valley (its title names it), not the
    // middle of every place the flood touched.
    const Myth *m = tell_story(x, lead->people, MythKind::Flood, false, at, lead->place, "", p.record);
    if (!m) {
        // Already told: a flood that came back and ended again, or another flood on the same flood
        // ground. The villages it reached that still live on that flood ground move now.
        for (const Myth &old : x.s.myths)
            if (old.people == lead->people && old.kind == MythKind::Flood &&
                ((old.act_record == p.record && p.record >= 0) ||
                 x.world.distance_km(old.place, at) < myths::kNearKm))
                m = &old;
    }
    if (m) {
        const Myth told = *m;  // move_above_flood adds marks and entries, not myths; a copy all the same
        if (repeated) {
            for (const int32_t id : p.groups)
                if (Group *g = x.s.group(id))
                    g->culture.need[culture::kCanals] = std::min(100.0f, g->culture.need[culture::kCanals] + 0.5f);
        }
        move_above_flood(x, told, p);
    }
}

void river_stories(Ctx &x) {
    if (x.s.river_moves.empty()) return;
    const RiverMove m = x.s.river_moves.back();
    const Vec3 to = x.world.grid().center(m.target);
    const std::string where = x.world.place_of(m.target);
    for (const int32_t id : m.gainers)
        if (const Group *g = x.s.group(id)) tell_story(x, g->people, MythKind::RiverCame, true, to, where, "", m.record);
    for (const int32_t id : m.losers)
        if (const Group *g = x.s.group(id))
            tell_story(x, g->people, MythKind::RiverLeft, true, to, where, x.world.place_of(m.from), m.record);
}

void yearly_stories(Ctx &x) {
    // Those who settle a moved river's new plain in the decades after tell of the river that came.
    for (const RiverMove &m : x.s.river_moves) {
        if (x.now - m.years > 60.0) continue;
        for (const Group &g : x.s.groups) {
            if (g.founded_years < m.years) continue;
            if (std::find(m.watered.begin(), m.watered.end(), g.cell) == m.watered.end()) continue;
            if (x.world.land(g.cell).floodplain < myths::kRiverFood) continue;
            tell_story(x, g.people, MythKind::RiverCame, true, x.world.grid().center(m.target), x.world.place_of(m.target), "",
                       m.record);
        }
    }
}

void story_turned(Ctx &x, const Group &g) {
    const int32_t shunned = x.story_shunned;
    const bool drawn = x.story_chosen == g.cell;
    x.story_chosen = x.story_shunned = -1;
    if (drawn) drawn_by_story(x, g);
    if (shunned >= 0) {
        avoided_by_story(x, g.people, shunned);
        storm_turned(x, g, shunned);
    }
}

void drawn_by_story(Ctx &x, const Group &g) {
    for (Myth &m : x.s.myths) {
        if (m.people != g.people || !m.blessed) continue;
        if (x.world.distance_km(m.place, x.world.grid().center(g.cell)) > m.radius_km) continue;
        if (++m.followers > 1) continue;
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Settled;
        e.title = "Drawn by a story: " + who(x, g.people) + " settle " + town(g);
        e.text = sentence(people_words(g.population)) + " of " + who(x, g.people) + " settle " + town_in(g) + ".";
        e.cause = "They tell of " + m.title + ", and chose the land near it over land as good elsewhere.";
        e.cause_record = m.record;
        e.has_place = true;
        e.place = x.world.grid().center(g.cell);
        e.people = g.people;
        x.s.add(e);
    }
}

void avoided_by_story(Ctx &x, int32_t people, int cell) {
    for (Myth &m : x.s.myths) {
        if (m.people != people || m.blessed) continue;
        if (x.world.distance_km(m.place, x.world.grid().center(cell)) > m.radius_km) continue;
        if (m.kind == MythKind::Flood && !flood_ground(x.world, cell)) continue;
        if (++m.followers > 1) continue;
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Settled;
        e.title = "Kept away by a story: " + who(x, people) + " pass by " + x.world.place_of(cell);
        e.text = "The best land within their reach lay at " + x.world.place_of(cell) + ", and " + who(x, people) +
                 " settled elsewhere.";
        e.cause = "They tell of " + m.title + ", and will not live " +
                  (m.kind == MythKind::Flood ? "on the river's flood ground there." : "there.");
        e.cause_record = m.record;
        e.has_place = true;
        e.place = x.world.grid().center(cell);
        e.people = people;
        x.s.add(e);
    }
}

}  // namespace detail

}  // namespace societas
