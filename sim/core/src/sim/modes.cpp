// Sandbox and Chronicles: the modes' rules, their saves, the interventions
// the game follows, and the generation's jump (sim/modes.h, sim/play.h).
#include "societas/sim/modes.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>

#include "societas/sim/play.h"
#include "society_internal.h"

namespace societas {

using namespace detail;

const char *play_mode_name(PlayMode m) {
    switch (m) {
        case PlayMode::Sandbox: return "Sandbox";
        case PlayMode::Chronicles: return "Chronicles";
        default: return "Unchosen";
    }
}

ModeRules mode_rules(PlayMode m) {
    ModeRules r;
    r.top_speed = society::kLastSpeedIndex;
    switch (m) {
        case PlayMode::Sandbox:
            r.pays = false;
            r.broad_land = true;
            r.edit_stocks = true;
            r.chosen = true;
            break;
        case PlayMode::Chronicles:
            r.top_speed = modes::kChroniclesTopSpeed;
            r.earned_jump = true;
            r.chosen = true;
            break;
        default:
            break;
    }
    return r;
}

const char *resource_kind_name(ResourceKind k) {
    switch (k) {
        case ResourceKind::Forest: return "forest";
        case ResourceKind::Deposit: return "deposit";
        case ResourceKind::Salt: return "salt";
        case ResourceKind::Fish: return "fishing ground";
        case ResourceKind::Wild: return "wild kind";
        case ResourceKind::Soil: return "soil";
        case ResourceKind::Game: return "game";
        case ResourceKind::Kept: return "kept kind";
        default: return "goods";
    }
}

double Society::pay(double cost) {
    if (free_play() || !(cost > 0.0)) return 0.0;
    const double taken = std::min(mana, cost);
    mana = std::max(0.0, mana - cost);
    return taken;
}

std::string paid_words(const Society &s, double cost) {
    if (s.free_play()) return "free in Sandbox";
    return mana_text(cost) + " mana";
}

// --- Saves -----------------------------------------------------------------------------------

namespace {
constexpr uint32_t kMaxSaved = 100000;

void put_change(ByteWriter &w, const JumpChange &c) {
    w.put(c.kind);
    w.put_string(c.title);
    w.put_string(c.text);
    w.put_string(c.voice);
    w.put_string(c.speaker);
    w.put<uint8_t>(c.has_place ? 1 : 0);
    put_vec(w, c.place);
    w.put(c.group);
    w.put(c.record);
    w.put<uint8_t>(c.hopeful ? 1 : 0);
}

bool get_change(ByteReader &r, JumpChange &c) {
    return r.get(c.kind) && c.kind >= 0 && c.kind <= kChangeShrank && r.get_string(c.title, 4096) && r.get_string(c.text, 16384) &&
           r.get_string(c.voice, 4096) && r.get_string(c.speaker, 256) && get_bool(r, c.has_place) && get_vec(r, c.place) &&
           r.get(c.group) && r.get(c.record) && get_bool(r, c.hopeful);
}
}  // namespace

void ResourceEdit::save(ByteWriter &w) const {
    w.put(id);
    w.put(cell);
    w.put(static_cast<int32_t>(kind));
    w.put(good);
    w.put<uint8_t>(add ? 1 : 0);
    w.put(amount);
    w.put(rings);
    w.put(group);
    w.put(years);
    w.put(cost);
    w.put(record);
    w.put_string(place);
    w.put<uint8_t>(static_cast<uint8_t>((found_told ? 1 : 0) | (trade_told ? 2 : 0) | (short_told ? 4 : 0)));
    put_ids(w, cells);
}

bool ResourceEdit::load(ByteReader &r, int n_cells) {
    int32_t k = 0;
    uint8_t told = 0;
    if (!r.get(id) || !r.get(cell) || cell < 0 || cell >= n_cells || !r.get(k) || k < 0 || k > kLastResourceKind ||
        !r.get(good) || !get_bool(r, add) || !get_finite(r, amount) || !r.get(rings) || rings < 0 || rings > resources::kMaxRings ||
        !r.get(group) || !get_finite(r, years) || !get_finite(r, cost) || cost < 0.0 || !r.get(record) ||
        !r.get_string(place, 4096) || !r.get(told) || !get_ids(r, cells))
        return false;
    kind = static_cast<ResourceKind>(k);
    found_told = told & 1;
    trade_told = told & 2;
    short_told = told & 4;
    for (const int32_t c : cells)
        if (c < 0 || c >= n_cells) return false;
    switch (kind) {
        case ResourceKind::Deposit: return economy::is_mineral(good);
        case ResourceKind::Wild: return good >= 0 && good < living::kWildKinds;
        case ResourceKind::Kept: return good >= 0 && good < living::kKinds;
        case ResourceKind::Stock: return good >= 0 && good < economy::kKinds && std::fabs(amount) <= resources::kStockMax;
        default: return std::fabs(amount) <= 4.0;
    }
}

void ModesState::save(ByteWriter &w) const {
    w.put(static_cast<uint32_t>(watches.size()));
    for (const Watch &v : watches) {
        w.put(v.record);
        w.put(v.group);
        w.put(v.cell);
        w.put(v.season);
        w.put(v.people);
        w.put_string(v.place);
        w.put_string(v.what);
        w.put(v.state);
        w.put_string(v.outcome);
        w.put(v.judged_years);
        w.put(static_cast<uint8_t>(v.aim));
        w.put(v.target);
        w.put(v.other);
        w.put(v.span);
        w.put<uint8_t>(v.need ? 1 : 0);
        w.put(v.years);
        w.put(v.fed);
        w.put(v.harvest);
        w.put(v.made);
        w.put(v.trade);
        w.put(v.reach_km);
        w.put(v.credit);
        w.put(v.practices);
        w.put(v.keepers);
        put_ids(w, v.cells);
        w.put_string(v.question);
    }
    w.put(ready_record);
    w.put(jumps);
    w.put(jump.from_years);
    w.put(jump.to_years);
    w.put(jump.record);
    w.put(jump.watch_record);
    const JumpBefore &b = jump.before;
    w.put(static_cast<uint32_t>(b.places.size()));
    for (const JumpBefore::Place &p : b.places) {
        w.put(p.id);
        w.put(p.cell);
        w.put(p.rank);
        w.put(p.level);
        w.put(p.people);
        w.put(p.population);
        w.put(p.practices);
        w.put_string(p.name);
    }
    put_ids(w, b.practice_use);
    w.put(b.next_route);
    w.put(b.next_record);
    w.put(b.next_myth);
    w.put(b.next_voice);
    w.put(b.next_group);
    w.put(b.population);
    w.put(static_cast<uint32_t>(jump.report.size()));
    for (const JumpChange &c : jump.report) put_change(w, c);
    w.put(jump.report_from);
    w.put(jump.report_years);
    w.put(jump.report_people_before);
    w.put(jump.report_people_after);
    w.put(static_cast<uint32_t>(edits.size()));
    for (const ResourceEdit &e : edits) e.save(w);
    w.put(next_edit);
}

bool ModesState::load(ByteReader &r, int cells, int32_t next_record) {
    uint32_t n = 0;
    if (!r.get(n) || n > modes::kMaxWatches * 4) return false;
    watches.assign(n, Watch{});
    for (Watch &v : watches) {
        uint8_t aim = 0;
        if (!r.get(v.record) || v.record >= next_record || !r.get(v.group) || !r.get(v.cell) || v.cell < -1 || v.cell >= cells ||
            !r.get(v.season) || !get_finite(r, v.people) || !r.get_string(v.place, 4096) || !r.get_string(v.what, 4096) ||
            !r.get(v.state) || v.state > 2 || !r.get_string(v.outcome, 8192) || !get_finite(r, v.judged_years) ||
            !r.get(aim) || aim > kLastAim || !r.get(v.target) || !r.get(v.other) || !r.get(v.span) || v.span < 1 ||
            v.span > modes::kTeachSeasons || !get_bool(r, v.need) || !get_finite(r, v.years) || !get_finite(r, v.fed) ||
            !get_finite(r, v.harvest) || !get_finite(r, v.made) || !get_finite(r, v.trade) || !get_finite(r, v.reach_km) || !get_finite(r, v.credit) ||
            !r.get(v.practices) || !r.get(v.keepers) || !get_ids(r, v.cells) || !r.get_string(v.question, 4096))
            return false;
        v.aim = static_cast<Aim>(aim);
        for (const int32_t c : v.cells)
            if (c < 0 || c >= cells) return false;
    }
    if (!r.get(ready_record) || ready_record >= next_record || !r.get(jumps) || jumps < 0 || !get_finite(r, jump.from_years) ||
        !get_finite(r, jump.to_years) || !r.get(jump.record) || !r.get(jump.watch_record))
        return false;
    JumpBefore &b = jump.before;
    if (!r.get(n) || n > kMaxSaved || n > r.remaining() / 28) return false;
    b.places.assign(n, JumpBefore::Place{});
    for (JumpBefore::Place &p : b.places)
        if (!r.get(p.id) || !r.get(p.cell) || p.cell < -1 || p.cell >= cells || !r.get(p.rank) || !r.get(p.level) ||
            !r.get(p.people) || !r.get(p.population) || !std::isfinite(p.population) || !r.get(p.practices) ||
            !r.get_string(p.name, 1024))
            return false;
    double pop = 0.0;
    if (!get_ids(r, b.practice_use) || !r.get(b.next_route) || !r.get(b.next_record) || !r.get(b.next_myth) ||
        !r.get(b.next_voice) || !r.get(b.next_group) || !get_finite(r, pop))
        return false;
    b.population = pop;
    if (!r.get(n) || n > modes::kMaxReport * 4) return false;
    jump.report.assign(n, JumpChange{});
    for (JumpChange &c : jump.report)
        if (!get_change(r, c)) return false;
    if (!get_finite(r, jump.report_from) || !get_finite(r, jump.report_years) || !get_finite(r, jump.report_people_before) ||
        !get_finite(r, jump.report_people_after))
        return false;
    if (!r.get(n) || n > modes::kMaxEdits) return false;
    edits.assign(n, ResourceEdit{});
    for (ResourceEdit &e : edits)
        if (!e.load(r, cells)) return false;
    return r.get(next_edit) && next_edit >= 0;
}

void Society::save_play(ByteWriter &w) const {
    w.put(static_cast<uint8_t>(mode));
    play.save(w);
}

bool Society::load_play(ByteReader &r, int cells) {
    uint8_t m = 0;
    if (!r.get(m) || m > kLastPlayMode) return false;
    mode = static_cast<PlayMode>(m);
    return play.load(r, cells, next_record);
}

// --- Interventions followed -----------------------------------------------------------------

namespace {

std::string name_of(const Group &g) { return g.name.empty() ? g.place : g.name; }

const char *level_word(int level) {
    static const char *words[] = {"farmstead", "hamlet", "village", "town", "city", "great city"};
    return words[std::clamp(level, 0, kLastSettlementLevel)];
}

int level_of(const Group &g, SocietyWorld &world, double now) {
    if (g.rank >= static_cast<int32_t>(SettlementLevel::Town)) return g.rank;
    return static_cast<int>(settlement_level(g, world.land(g.cell), now));
}

// The group nearest a cell within `km` (its own cell or its footprint).
const Group *nearest_group(const Society &s, SocietyWorld &world, int cell, double km) {
    const Vec3 at = world.grid().center(cell);
    const Group *best = nullptr;
    double best_km = km;
    for (const Group &g : s.groups) {
        double d = world.distance_km(at, world.grid().center(g.cell));
        for (const int32_t c : g.extent) d = std::min(d, world.distance_km(at, world.grid().center(c)));
        if (d <= best_km) {
            best_km = d;
            best = &g;
        }
    }
    return best;
}

// The latest voice from a group since `since_voice` (id), as words and a speaker.
void voice_from(const Society &s, int32_t group, int32_t since_voice, std::string &text, std::string &speaker) {
    for (auto it = s.voices.rbegin(); it != s.voices.rend(); ++it) {
        if (it->id < since_voice) break;
        if (it->group != group || it->text.empty()) continue;
        text = it->text;
        speaker = it->speaker + ", " + voice_role_name(it->role) + " at " + it->where;
        return;
    }
}

int voices_this_season(const Society &s, double now) {
    return static_cast<int>(std::count_if(s.voices.begin(), s.voices.end(), [&](const Voice &v) { return v.years == now; }));
}

void speak(Ctx &x, const Group &g, VoiceRole role, VoiceTopic topic, const std::string &text, const std::string &truth,
           uint64_t salt) {
    Society &s = x.s;
    Voice v;
    v.id = s.next_voice++;
    v.years = x.now;
    v.people = g.people;
    v.group = g.id;
    v.place = x.world.grid().center(g.cell);
    v.where = name_of(g);
    v.role = role;
    v.topic = topic;
    v.speaker = person_name(x.world.seed(), key_of(x.world.seed(), g.id, salt, 0x5EED));
    v.text = text;
    v.truth = truth;
    s.voices.push_back(std::move(v));
    if (s.voices.size() > chronicles::kKept) s.voices.erase(s.voices.begin());
}

// The good an edit is about, for its trade and its shortages.
int good_of(const ResourceEdit &e) {
    switch (e.kind) {
        case ResourceKind::Forest: return economy::kTimber;
        case ResourceKind::Salt: return economy::kSalt;
        case ResourceKind::Fish: return economy::kFish;
        case ResourceKind::Deposit: return e.good;
        case ResourceKind::Stock: return e.good;
        case ResourceKind::Soil: return economy::kGrain;
        case ResourceKind::Game: return economy::kWild;
        case ResourceKind::Wild:
        case ResourceKind::Kept:
            if (living::is_fibre(e.good)) return economy::kFiber;
            return living::is_animal(e.good) ? economy::kLivestock : economy::kGrain;
    }
    return -1;
}

// The groups whose land an edit touched: living on its cells or beside them.
std::vector<const Group *> groups_at(const Society &s, const SocietyWorld &world, const std::vector<int32_t> &cells) {
    std::vector<int32_t> near = cells;
    const HexGrid &g = world.grid();
    for (const int32_t c : cells)
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) near.push_back(g.neighbor(e));
    std::sort(near.begin(), near.end());
    near.erase(std::unique(near.begin(), near.end()), near.end());
    std::vector<const Group *> out;
    for (const Group &grp : s.groups)
        if (std::binary_search(near.begin(), near.end(), grp.cell)) out.push_back(&grp);
    return out;
}

}  // namespace

namespace {

// A community in want, or about to be: in trouble as the game warns of it (a
// warning or a crisis, not only signs), hungry, short of food, or facing a bad year.
bool in_want(const Group &g) {
    const ProblemStage stage = group_trouble_stage(g);
    return stage == ProblemStage::Warning || stage == ProblemStage::Crisis || g.hunger > 0.02 || g.ate_recent < modes::kNeedFed ||
           std::max({g.outlook_dry, g.outlook_flood, g.outlook_cold}) >= 0.1;
}

int practices_of(const Group &g) {
    int n = 0;
    for (int k = 0; k < culture::kPractices; ++k) n += g.culture.uses(k) ? 1 : 0;
    return n;
}

// A good made in a year by the places on or beside some districts.
double made_near(const Society &s, const SocietyWorld &world, const std::vector<int32_t> &cells, int good) {
    if (good < 0 || good >= economy::kKinds) return 0.0;
    double made = 0.0;
    for (const Group *g : groups_at(s, world, cells)) made += g->econ.last.made[static_cast<size_t>(good)];
    return made;
}

// Places within `km` of a cell that keep a living kind.
int keepers_near(const Society &s, SocietyWorld &world, int cell, double km, int kind) {
    if (cell < 0 || kind < 0 || kind >= living::kWildKinds) return 0;
    const Vec3 at = world.grid().center(cell);
    int n = 0;
    for (const Group &g : s.groups)
        if ((g.tamed >> kind) & 1u && world.distance_km(at, world.grid().center(g.cell)) <= km) ++n;
    return n;
}

const Group *community(const Society &s, const Watch &w) {
    if (const Group *g = s.group(w.group)) return g;
    if (w.cell >= 0)
        for (const Group &other : s.groups)
            if (other.cell == w.cell) return &other;
    return nullptr;
}

bool war_since(const Society &s, int32_t people, double years) {
    for (const Contact &c : s.contacts)
        if (c.war && c.war_since >= years && (c.a == people || c.b == people)) return true;
    return false;
}

std::string good_word(int good) { return good >= 0 && good < economy::kKinds ? economy::good_name(good) : "it"; }

std::string question_of(const Society &s, const Watch &w) {
    const std::string &at = w.place;
    switch (w.aim) {
        case Aim::Weather:
            return "Will the weather give " + at + " more food than the seasons would have without it?";
        case Aim::Relief:
            return w.need ? "Will " + at + " come through its lean time fed?"
                          : at + " was not in want. Will its harvest or its people grow?";
        case Aim::Goods:
            return w.other == 1 ? "Will the places there make more " + good_word(w.target) + "?"
                                : "Will they make less " + good_word(w.target) + " there, and live on without it?";
        case Aim::Find: return "Will anyone find the " + good_word(w.target) + " within fifteen years?";
        case Aim::Taken:
            return "Will a place near " + at + " come to keep the " + std::string(living::kind(w.target).name) +
                   " within fifteen years?";
        case Aim::Trade: return w.other == 1 ? "Will trade at " + at + " grow?" : "Will trade at " + at + " fall?";
        case Aim::Harm: return "Will it take hold at " + at + "?";
        case Aim::People: return "Will " + at + " stay fed and at peace, and gain by it?";
        case Aim::Teach:
            return w.target >= 0 && static_cast<size_t>(w.target) < s.lives.size()
                       ? "Will " + s.lives[static_cast<size_t>(w.target)].name + " live to teach at 16?"
                       : "Will they live to teach?";
        case Aim::Peace: return "Will the peace hold for two years?";
        default: return "Will " + at + " still stand two years on?";
    }
}

}  // namespace

int resource_good(const ResourceEdit &e) { return good_of(e); }

void follow_intervention(Society &s, SocietyWorld &world, int32_t record, Watch w, double now) {
    const RecordEntry *e = s.entry(record);
    if (!e || !e->has_place || !world.ready()) return;
    const int cell = world.grid().cell_at(e->place);
    w.record = record;
    w.cell = cell;
    w.season = s.season;
    w.years = now;
    w.what = e->title;
    w.state = 0;
    w.span = w.aim == Aim::Find || w.aim == Aim::Taken ? modes::kFindSeasons
             : w.aim == Aim::Teach                     ? modes::kTeachSeasons
                                                       : modes::kHoldSeasons;
    if (w.cells.empty()) w.cells.push_back(cell);
    const Group *g = nullptr;
    if (w.aim == Aim::Teach && w.target >= 0 && static_cast<size_t>(w.target) < s.lives.size())
        g = s.group(s.lives[static_cast<size_t>(w.target)].group);
    if (!g) g = nearest_group(s, world, cell, 3.0 * 1.0746 * std::sqrt(4.0 * kPi / world.grid().cell_count()) * world.radius_km());
    if (g) {
        w.group = g->id;
        w.people = g->population;
        w.place = name_of(*g);
        w.fed = g->ate_recent;
        w.harvest = g->last_harvest;
        w.trade = g->trade_avg;
        w.practices = practices_of(*g);
        w.need = in_want(*g);
    } else {
        w.place = world.place_of(cell);
    }
    if (w.aim == Aim::Goods) w.made = made_near(s, world, w.cells, w.target);
    if (w.aim == Aim::Taken) w.keepers = keepers_near(s, world, cell, w.reach_km, w.target);
    w.question = question_of(s, w);
    // The oldest settled ones make room first, then the oldest followed.
    while (s.play.watches.size() >= modes::kMaxWatches) {
        auto old = std::find_if(s.play.watches.begin(), s.play.watches.end(), [](const Watch &v) { return v.state != 0; });
        s.play.watches.erase(old != s.play.watches.end() ? old : s.play.watches.begin());
    }
    s.play.watches.push_back(std::move(w));
}

// What became of a good that was to grow by kGoodsGain and didn't. It never says "no more" of a good that rose.
std::string modes::short_of_goal(const std::string &good, double made, double before) {
    const std::string name = sentence(good);
    const double goal = 100.0 * (modes::kGoodsGain - 1.0);
    if (std::round(made) == std::round(before)) return name + " did not change: " + thousands(std::round(made)) + " a year, as when you acted.";
    const std::string amounts = ": " + thousands(std::round(made)) + " a year, from " + thousands(std::round(before)) + ".";
    const double change = before > 0.0 ? 100.0 * std::fabs(made / before - 1.0) : goal;
    const bool rose = made > before, near = change >= 0.9 * goal;
    if (rose && change >= goal) return name + " rose by too little to count" + amounts;  // from next to nothing, by a unit or less
    // One decimal, or two beside the goal, where a near miss must never round up to the goal itself.
    const double unit = rose && near ? 100.0 : 10.0;
    double shown = std::round(change * unit) / unit;
    if (rose && shown >= goal - 1e-9) shown = std::floor(change * unit) / unit;
    char text[32];
    std::snprintf(text, sizeof(text), "%.2f", shown);
    std::string share = text;
    while (share.back() == '0') share.pop_back();
    if (share.back() == '.') share.pop_back();
    share = shown <= 0.0 ? "less than 0.1%" : share + "%";
    if (!rose) return name + " fell " + share + amounts;
    return name + " rose " + share + (near ? ", just short of the " : ", short of the ") + thousands(goal) + "% goal" + amounts;
}

namespace {

// Whether a watch has shown what it was for: 0 not yet, 1 held, 2 did not hold (with the outcome in words).
int judge(Society &s, SocietyWorld &world, Watch &w) {
    const int64_t age = s.season - w.season;
    const bool due = age >= w.span;
    const Group *g = community(s, w);
    const std::string at = g ? name_of(*g) : w.place;
    const auto out = [&](int state, std::string text) {
        w.outcome = std::move(text);
        return state;
    };
    const std::string after = counted(std::max<double>(1.0, std::round((s.season - w.season) / 4.0)), "year");
    switch (w.aim) {
        case Aim::Find:
            for (const Society::Find &f : s.finds)
                if (f.good == w.target && std::find(w.cells.begin(), w.cells.end(), f.cell) != w.cells.end())
                    return out(1, "The " + good_word(w.target) + " you laid at " + w.place + " was found, " + after + " after.");
            return due ? out(2, "No one found the " + good_word(w.target) + " at " + w.place + " in fifteen years.") : 0;
        case Aim::Taken: {
            const int n = keepers_near(s, world, w.cell, w.reach_km, w.target);
            const std::string kind = living::kind(w.target).name;
            if (n > w.keepers)
                return out(1, counted(n, "place") + " near " + w.place + (n == 1 ? " keeps the " : " keep the ") + kind + " now (" +
                                  thousands(w.keepers) + " when you acted).");
            return due ? out(2, "No place near " + w.place + " took up the " + kind + " in fifteen years.") : 0;
        }
        case Aim::Teach: {
            if (w.target < 0 || static_cast<size_t>(w.target) >= s.lives.size()) return out(2, "They did not live to teach.");
            const GreatPerson &p = s.lives[static_cast<size_t>(w.target)];
            if (!s.group(p.group)) return out(2, sentence(p.name) + "'s home at " + p.place + " is gone.");
            if (p.age(s.season) >= 16)
                return out(1, sentence(p.name) + " teaches at " + p.place + " now" +
                                  (p.taught > 0 ? ": " + counted(p.taught, "has", "have") + " learned from them." : "."));
            return due ? out(2, sentence(p.name) + " did not live to teach.") : 0;
        }
        case Aim::Peace: {
            for (const Contact &c : s.contacts)
                if (c.a == w.target && c.b == w.other && c.war)
                    return out(2, "War broke out between them again, " + after + " after the council.");
            return due ? out(1, "The peace between them has held for two years.") : 0;
        }
        default:
            break;
    }
    if (!due) return 0;
    if (w.aim == Aim::Harm) {
        if (!g) return out(1, "No one lives at " + w.place + " now.");
        const bool hurt = (w.people > 0.0 && g->population <= modes::kHarmLoss * w.people) ||
                          (w.harvest > 0.0 && g->last_harvest <= modes::kHarmLoss * w.harvest);
        return out(hurt ? 1 : 2, sentence(at) + (hurt ? " has " : " shrugged it off: ") + people_words(g->population) + " now, " +
                                     people_words(w.people) + " when you acted.");
    }
    if (!g) return out(2, "No one lives at " + w.place + " two years on.");
    const double share = w.people > 0.0 ? g->population / w.people : 1.0;
    const std::string then = " (" + people_words(w.people) + " when you acted)";
    if (share < modes::kHoldShare)
        return out(2, sentence(at) + " shrank to " + people_words(g->population) + " from " + people_words(w.people) + " within two years.");
    switch (w.aim) {
        case Aim::Weather: {
            const double year = std::max(1.0, w.people) * 12.0;  // a year's food for them, in person-months
            const double share = w.credit / year;
            const std::string gave = counted(std::round(std::fabs(w.credit) / 12.0), "person-year") + " of food (" +
                                     pct(std::fabs(share)) + " of a year's need)";
            if (share >= modes::kWeatherGain)
                return out(1, "Against the same seasons without it, the weather gave " + at + " " + gave +
                                  (w.need ? "; they came through eating " + pct(g->ate_recent) + " of their need." : "."));
            if (w.credit < 0.0)
                return out(2, "Against the same seasons without it, the weather cost " + at + " " + gave + ".");
            return out(2, "Against the same seasons without it, the weather made little difference at " + at + ": " + gave + ".");
        }
        case Aim::Relief:
            if (w.need) {
                if (g->ate_recent >= modes::kCameThrough && share >= modes::kSteadyShare)
                    return out(1, sentence(at) + " came through its lean time: they ate " + pct(g->ate_recent) +
                                      " of their need last year, and number " + people_words(g->population) + then + ".");
                return out(2, sentence(at) + (share < modes::kSteadyShare ? " lost people all the same: " : " went hungry all the same: ") +
                                  "they ate " + pct(g->ate_recent) + " of their need last year, and number " +
                                  people_words(g->population) + then + ".");
            }
            if (w.harvest > 0.0 && g->last_harvest >= modes::kHarvestGain * w.harvest)
                return out(1, sentence(at) + " harvests " + pct(g->last_harvest / w.harvest - 1.0) + " more than when you acted.");
            if (share >= modes::kGrowth && g->ate_recent >= 0.9)
                return out(1, sentence(at) + " grew to " + people_words(g->population) + " from " + people_words(w.people) + ".");
            return out(2, sentence(at) + " was not in want when you acted, and nothing changed there that shows: " +
                              people_words(g->population) + " now" + then + ".");
        case Aim::Goods: {
            const double made = made_near(s, world, w.cells, w.target);
            const std::string k = good_word(w.target);
            const std::string amounts = thousands(std::round(made)) + " a year, from " + thousands(std::round(w.made)) + " when you acted";
            if (w.other == 1)
                return made >= modes::kGoodsGain * w.made && made > w.made + 1.0
                           ? out(1, "The places there make more " + k + ": " + amounts + ".")
                           : out(2, modes::short_of_goal(k, made, w.made));
            if (w.made <= 1.0) return out(2, "No one there made " + k + ", so taking it changed nothing for anyone.");
            return made <= modes::kGoodsLoss * w.made
                       ? out(1, "They make less " + k + " there (" + amounts + "), and " + at + " lives on: " +
                                    people_words(g->population) + then + ".")
                       : out(2, "They still make " + k + " there: " + amounts + ".");
        }
        case Aim::Trade: {
            const bool opened = w.other == 1;
            const bool moved = opened ? g->trade_avg >= (1.0 + modes::kTradeChange) * w.trade && g->trade_avg > w.trade + 1.0
                                      : g->trade_avg <= (1.0 - modes::kTradeChange) * w.trade && w.trade > 1.0;
            const std::string amounts = thousands(std::round(g->trade_avg)) + " goods a year, from " + thousands(std::round(w.trade));
            return out(moved ? 1 : 2, "Trade at " + at + (moved ? (opened ? " grew: " : " fell: ") : " hardly changed: ") + amounts + ".");
        }
        case Aim::People: {
            if (share < modes::kSteadyShare || g->ate_recent < 0.9)
                return out(2, sentence(at) + " did not stay steady: they ate " + pct(g->ate_recent) + " of their need, and number " +
                                  people_words(g->population) + then + ".");
            if (war_since(s, g->people, w.years)) return out(2, sentence(at) + "'s people went to war since.");
            std::string gain;
            if (g->trade_avg >= 1.05 * w.trade && g->trade_avg > w.trade + 1.0)
                gain = "its trade grew to " + thousands(std::round(g->trade_avg)) + " goods a year";
            else if (practices_of(*g) > w.practices)
                gain = "it took up a new practice";
            else if (share >= 1.03)
                gain = "it grew to " + people_words(g->population);
            else if (g->ate_recent >= w.fed + 0.05)
                gain = "it eats better (" + pct(g->ate_recent) + " of its need)";
            return gain.empty() ? out(2, sentence(at) + " is steady, but nothing it gained shows yet" + then + ".")
                                : out(1, sentence(at) + " is steady, and " + gain + ".");
        }
        default:
            return out(share >= modes::kHoldShare ? 1 : 2,
                       sentence(at) + " still stands two years on: " + people_words(g->population) + then + ".");
    }
}

}  // namespace

bool can_jump(const Society &s, std::string *why) {
    auto say = [&](const char *t) {
        if (why) *why = t;
        return false;
    };
    if (s.play.jump.running()) return say("A generation is already passing.");
    if (s.groups.empty()) return say("No one lives on the world to follow.");
    if (s.flame.active()) return say("The Flame is being carried: a generation can pass once its trial is over.");
    if (s.rules().earned_jump && !s.play.jump_ready())
        return say("Make an intervention and see it hold for two years: then a generation can pass.");
    return true;
}

std::string jump_qualification(const Society &s) {
    if (!s.rules().earned_jump || s.play.jump_ready()) return "";
    const Watch *next = nullptr;
    for (const Watch &w : s.play.watches)
        if (w.state == 0 && (!next || w.season + w.span < next->season + next->span)) next = &w;
    if (!next)
        return "Change something for a community (spend Mana on the land or Acumen on its people) and see it make the "
               "difference you made it for. Then you may let a generation pass.";
    const int64_t left = std::max<int64_t>(0, next->season + next->span - s.season);
    const bool early = next->aim == Aim::Find || next->aim == Aim::Taken || next->aim == Aim::Teach || next->aim == Aim::Peace;
    return "Following \"" + next->what + "\" at " + next->place + ". " + next->question + " " + (early ? "At most " : "") +
           thousands(static_cast<double>(left)) + (left == 1 ? " season" : " seasons") + " until it shows.";
}

namespace detail {

// Each season: judge the interventions followed, and tell what came of the resource edits.
void season_play(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    for (Watch &w : s.play.watches) {
        if (w.state != 0) continue;
        // Weather: the food it gave, against the same seasons without it, as the trace reckons it
        // (copied each season: the oldest traces make way for new casts).
        if (w.aim == Aim::Weather)
            for (const WeatherTrace &t : s.weather_traces)
                if (t.record == w.record)
                    for (const WeatherTrace::Change &c : t.changes)
                        if (c.group == w.group) w.credit = c.local + c.downwind;
        const int state = judge(s, world, w);
        if (state == 0) continue;
        const bool held = state == 1;
        const Group *g = community(s, w);
        w.state = static_cast<uint8_t>(state);
        w.judged_years = x.now;
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Milestone;
        e.title = held ? "\"" + w.what + "\" held" : "\"" + w.what + "\" did not hold";
        e.text = w.outcome;
        e.cause_record = w.record;
        e.has_place = true;
        e.place = world.grid().center(g ? g->cell : std::max(0, w.cell));
        if (held && s.mode == PlayMode::Chronicles) {
            // A plague or a blight can earn a generation's passing, never Acumen.
            if (w.aim != Aim::Harm) {
                s.acumen = std::min(100000000, s.acumen + modes::kHeldAcumen);
                e.effect = "You earned " + std::to_string(modes::kHeldAcumen) + " Acumen.";
            }
            if (!s.play.jump_ready()) {
                s.play.ready_record = w.record;
                e.next = "A generation can pass when you choose: open Generations to let thirty years go by.";
            }
        }
        s.add(e);
        if (s.run_until == RunUntil::Result && x.req.result < 0) {
            x.req.pause = true;
            x.req.result = w.record;
        }
        if (held && s.mode == PlayMode::Chronicles) {
            news::Event ev;
            ev.kind = kInterruptMana;
            ev.text = e.title + ": " + w.outcome;
            ev.has_place = true;
            ev.place = e.place;
            ev.own = true;
            notify_event(x, std::move(ev));
        }
    }
    if (x.req.result >= 0) s.run_until = RunUntil::None;

    // What came of the resource edits: a bed found, trade that changed, a shortage.
    for (ResourceEdit &ed : s.play.edits) {
        if (x.now - ed.years > 40.0 || ed.kind == ResourceKind::Wild || ed.kind == ResourceKind::Kept) continue;
        const int k = good_of(ed);
        if (k < 0) continue;
        const RecordEntry *origin = s.entry(ed.record);
        if (ed.kind == ResourceKind::Deposit && ed.add && !ed.found_told) {
            for (const Society::Find &f : s.finds) {
                if (f.good != ed.good || std::find(ed.cells.begin(), ed.cells.end(), f.cell) == ed.cells.end()) continue;
                ed.found_told = true;
                RecordEntry e;
                e.years = x.now;
                e.kind = RecordKind::Deposit;
                e.people = f.people;
                e.cause_record = ed.record;
                e.has_place = true;
                e.place = world.grid().center(f.cell);
                e.title = sentence(economy::good_name(k)) + " found at " + ed.place;
                e.text = sentence(who(x, f.people)) + " found the " + economy::good_name(k) + " you laid under " + ed.place + ", " +
                         counted(std::max(1.0, std::round(x.now - ed.years)), "year") + " after.";
                e.cause = "They worked the ground near their homes and followed what they saw.";
                e.effect = "Whether they work it, and who buys it, depends on their skills and their neighbours' needs.";
                s.add(e);
                break;
            }
        }
        if (!ed.trade_told) {
            // A route for the good that began after the edit, to or from the places it touched.
            const auto local = groups_at(s, world, ed.cells);
            const Route *best = nullptr;
            for (const Route &r : s.routes) {
                if (!r.open || r.good != k || r.since < ed.years || r.arrived_last <= 0.0) continue;
                const bool touches = std::any_of(local.begin(), local.end(), [&](const Group *g) { return g->id == r.from || g->id == r.to; }) ||
                                     r.from == ed.group || r.to == ed.group;
                if (touches && (!best || r.arrived_last > best->arrived_last)) best = &r;
            }
            const Group *from = best ? s.group(best->from) : nullptr;
            const Group *to = best ? s.group(best->to) : nullptr;
            if (from && to && voices_this_season(s, x.now) + 2 <= chronicles::kPerSeason) {
                ed.trade_told = true;
                RecordEntry e;
                e.years = x.now;
                e.kind = RecordKind::Trade;
                e.people = to->people;
                e.cause_record = ed.record;
                e.has_place = true;
                e.place = world.grid().center(to->cell);
                e.title = sentence(economy::good_name(k)) + " from " + name_of(*from) + " reaches " + name_of(*to);
                e.text = sentence(name_of(*from)) + " now sends " + economy::good_name(k) + " to " + name_of(*to) + ": " +
                         thousands(std::round(best->arrived_last)) + " a year arrives.";
                e.cause = ed.add ? "The " + std::string(resource_kind_name(ed.kind)) + " at " + ed.place + " gave them more than they use."
                                 : "Since the " + std::string(resource_kind_name(ed.kind)) + " at " + ed.place + " was taken away, " +
                                       name_of(*to) + " buys what it once made.";
                e.effect = ed.add ? sentence(name_of(*from)) + " gains a buyer." : sentence(name_of(*from)) + " gains a buyer; " +
                                                                                       name_of(*to) + " pays for what it used to have.";
                const std::string seller = ed.add ? "Since we found more " + std::string(economy::good_name(k)) +
                                                        " than we can use, the people of " + name_of(*to) + " come for it."
                                                  : "The people of " + name_of(*to) + " never bought our " +
                                                        economy::good_name(k) + " before. Now they come every season.";
                const std::string buyer = ed.add ? "We used to go without " + std::string(economy::good_name(k)) + ". Now it comes from " +
                                                       name_of(*from) + "."
                                                 : "Our own " + std::string(economy::good_name(k)) + " is gone. What we use now comes from " +
                                                       name_of(*from) + ", and we pay for it.";
                e.next = buyer + "   /   " + seller;
                s.add(e);
                speak(x, *from, VoiceRole::Trader, VoiceTopic::Trade, seller, e.text, 0x7A0E + ed.id);
                speak(x, *to, ed.add ? VoiceRole::Trader : VoiceRole::Elder, VoiceTopic::Trade, buyer, e.text, 0x7A0F + ed.id);
            }
        }
        if (!ed.add && !ed.short_told && (k == economy::kTimber || k == economy::kSalt)) {
            const Group *g = s.group(ed.group);
            const double met = !g ? 1.0 : k == economy::kTimber ? g->econ.timber_met : g->econ.salt_met;
            if (g && met < 0.85 && voices_this_season(s, x.now) < chronicles::kPerSeason) {
                ed.short_told = true;
                RecordEntry e;
                e.years = x.now;
                e.kind = RecordKind::Survival;
                e.people = g->people;
                e.cause_record = ed.record;
                e.has_place = true;
                e.place = world.grid().center(g->cell);
                e.title = sentence(name_of(*g)) + " runs short of " + economy::good_name(k);
                e.text = sentence(name_of(*g)) + " met " + pct(met) + " of its need for " + economy::good_name(k) + " last year.";
                e.cause = origin ? "Since \"" + origin->title + "\"." : "The land no longer gives it.";
                e.effect = k == economy::kTimber ? "Without timber they store less grain and build less."
                                                 : "Without salt, their meat and fish spoil faster.";
                const std::string said = k == economy::kTimber
                                             ? "The woods we cut for beams are gone. We patch the granary with reeds and hope someone sells us timber."
                                             : "The salt pans are gone. We eat our catch fresh or not at all.";
                e.next = said;
                s.add(e);
                speak(x, *g, VoiceRole::Elder, k == economy::kTimber ? VoiceTopic::Trade : VoiceTopic::Salt, said, e.text, 0x5407 + ed.id);
            }
        }
    }
}

}  // namespace detail

// --- The generation's jump ------------------------------------------------------------------

void begin_jump(Society &s, SocietyWorld &world, double now, double years) {
    Jump &j = s.play.jump;
    j.from_years = now;
    j.to_years = now + std::max(1.0, years);
    j.watch_record = s.rules().earned_jump ? s.play.ready_record : -1;
    if (s.rules().earned_jump) s.play.ready_record = -1;
    JumpBefore &b = j.before;
    b = JumpBefore{};
    b.practice_use.assign(culture::kPractices, 0);
    b.places.reserve(s.groups.size());
    for (const Group &g : s.groups) {
        JumpBefore::Place p;
        p.id = g.id;
        p.cell = g.cell;
        p.rank = g.rank;
        p.level = level_of(g, world, now);
        p.people = g.people;
        p.population = static_cast<float>(g.population);
        for (int k = 0; k < culture::kPractices; ++k)
            if (g.culture.uses(k)) {
                p.practices |= 1u << k;
                ++b.practice_use[static_cast<size_t>(k)];
            }
        p.name = name_of(g);
        b.places.push_back(std::move(p));
    }
    b.next_route = s.next_route;
    b.next_record = s.next_record;
    b.next_myth = s.next_myth;
    b.next_voice = s.next_voice;
    b.next_group = s.next_group;
    b.population = s.population();
    RecordEntry e;
    e.years = now;
    e.kind = RecordKind::Milestone;
    e.title = "A generation passes";
    e.text = "You let " + thousands(std::round(years)) + " years go by without a word from you.";
    if (const RecordEntry *by = s.entry(j.watch_record)) {
        e.cause = "Earned when \"" + by->title + "\" held.";
        e.cause_record = by->id;
    } else {
        e.cause = "Your choice.";
    }
    e.open = true;
    j.record = s.add(e).id;
}

void end_jump(Society &s, SocietyWorld &world, double now) {
    Jump &j = s.play.jump;
    if (!j.running()) return;
    const JumpBefore &b = j.before;
    std::vector<JumpChange> found;
    auto place_of_group = [&](const Group &g) { return world.grid().center(g.cell); };
    auto with_voice = [&](JumpChange &c) {
        if (c.group >= 0) voice_from(s, c.group, b.next_voice, c.voice, c.speaker);
    };
    std::map<int32_t, const JumpBefore::Place *> then;
    for (const JumpBefore::Place &p : b.places) then[p.id] = &p;

    // 1. Where the player acted: the intervention that earned the jump, or the latest one followed.
    const Watch *site = nullptr;
    for (const Watch &w : s.play.watches)
        if (w.record == j.watch_record) site = &w;
    if (!site && !s.play.watches.empty()) site = &s.play.watches.back();
    if (site) {
        JumpChange c;
        c.kind = kChangeSite;
        c.record = site->record;
        const Group *g = s.group(site->group);
        const auto was = then.find(site->group);
        c.title = "Where you acted: " + site->place;
        if (g) {
            const int lvl = level_of(*g, world, now);
            const int lvl0 = was != then.end() ? was->second->level : lvl;
            const double pop0 = was != then.end() ? was->second->population : site->people;
            c.text = "\"" + site->what + "\". " + sentence(name_of(*g)) + " has " + people_words(g->population) + " now (" +
                     people_words(pop0) + " when the generation began)";
            c.text += lvl != lvl0 ? std::string(", and is a ") + level_word(lvl) + " where it was a " + level_word(lvl0) + "."
                                  : std::string(", still a ") + level_word(lvl) + ".";
            c.hopeful = g->population >= pop0 * 0.9;
            c.has_place = true;
            c.place = place_of_group(*g);
            c.group = g->id;
        } else {
            c.text = "\"" + site->what + "\". No one lives at " + site->place + " now.";
            c.hopeful = false;
            c.has_place = site->cell >= 0;
            if (c.has_place) c.place = world.grid().center(site->cell);
        }
        // What the record traced back to it during the jump.
        for (const RecordEntry &e : s.record)
            if (e.id >= b.next_record && e.cause_record == site->record) {
                c.text += " " + e.title + ".";
                break;
            }
        with_voice(c);
        found.push_back(std::move(c));
    }

    // 2. A story told of the player's acts, or any new one.
    {
        const Myth *best = nullptr;
        for (const Myth &m : s.myths)
            if (m.id >= b.next_myth && (!best || (m.act_record >= 0 && best->act_record < 0))) best = &m;
        if (best) {
            JumpChange c;
            c.kind = kChangeMemory;
            c.title = "Remembered: " + best->title;
            c.text = best->story + (best->effect.empty() ? "" : " " + best->effect);
            c.has_place = true;
            c.place = best->place;
            c.record = best->record;
            found.push_back(std::move(c));
        }
    }

    // 3. Trade that began during the jump: the largest new route.
    {
        const Route *best = nullptr;
        for (const Route &r : s.routes)
            if (r.id >= b.next_route && r.open && r.arrived_last > 0.0 && (!best || r.arrived_last > best->arrived_last)) best = &r;
        const Group *from = best ? s.group(best->from) : nullptr;
        const Group *to = best ? s.group(best->to) : nullptr;
        if (from && to) {
            JumpChange c;
            c.kind = kChangeTrade;
            c.title = sentence(economy::good_name(best->good)) + " from " + name_of(*from) + " to " + name_of(*to);
            c.text = "A new route: " + thousands(std::round(best->arrived_last)) + " a year arrives at " + name_of(*to) + ", " +
                     pct(best->delivered) + " of what " + name_of(*from) + " sends.";
            c.has_place = true;
            c.place = place_of_group(*to);
            c.group = to->id;
            with_voice(c);
            found.push_back(std::move(c));
        }
    }

    // 4. The place that grew most, and the one that shrank most.
    {
        const Group *grew = nullptr, *shrank = nullptr;
        int grew_by = 0, shrank_by = 0;
        int grew_from = 0, shrank_from = 0;
        for (const Group &g : s.groups) {
            const auto it = then.find(g.id);
            if (it == then.end()) continue;
            const int lvl = level_of(g, world, now);
            const int d = lvl - it->second->level;
            if (d > grew_by || (d == grew_by && d > 0 && grew && g.population > grew->population)) {
                grew = &g;
                grew_by = d;
                grew_from = it->second->level;
            }
            if (-d > shrank_by) {
                shrank = &g;
                shrank_by = -d;
                shrank_from = it->second->level;
            }
        }
        if (grew) {
            JumpChange c;
            c.kind = kChangeGrew;
            const int lvl = level_of(*grew, world, now);
            int routes = 0;
            for (const Route &r : s.routes)
                if (r.open && (r.from == grew->id || r.to == grew->id)) ++routes;
            c.title = sentence(name_of(*grew)) + " became a " + level_word(lvl);
            c.text = sentence(name_of(*grew)) + " grew from a " + level_word(grew_from) + " into a " + level_word(lvl) + ": " +
                     people_words(grew->population) + ", " + thousands(routes) + (routes == 1 ? " trade route." : " trade routes.");
            c.has_place = true;
            c.place = place_of_group(*grew);
            c.group = grew->id;
            with_voice(c);
            found.push_back(std::move(c));
        }
        if (shrank) {
            JumpChange c;
            c.kind = kChangeShrank;
            const int lvl = level_of(*shrank, world, now);
            c.title = sentence(name_of(*shrank)) + " is a " + level_word(lvl) + " now";
            c.text = sentence(name_of(*shrank)) + " was a " + level_word(shrank_from) + " a generation ago; " +
                     people_words(shrank->population) + " remain.";
            c.has_place = true;
            c.place = place_of_group(*shrank);
            c.group = shrank->id;
            c.hopeful = false;
            with_voice(c);
            found.push_back(std::move(c));
        }
    }

    // 5. A practice that spread.
    {
        int best_p = -1, best_gain = 1, now_use = 0;
        std::vector<int> use(culture::kPractices, 0);
        for (const Group &g : s.groups)
            for (int k = 0; k < culture::kPractices; ++k)
                if (g.culture.uses(k)) ++use[static_cast<size_t>(k)];
        for (int k = 0; k < culture::kPractices; ++k) {
            const int before = k < static_cast<int>(b.practice_use.size()) ? b.practice_use[static_cast<size_t>(k)] : 0;
            if (use[static_cast<size_t>(k)] - before > best_gain) {
                best_gain = use[static_cast<size_t>(k)] - before;
                best_p = k;
                now_use = use[static_cast<size_t>(k)];
            }
        }
        if (best_p >= 0) {
            // A place that took it up (one that had it not), the largest.
            const Group *adopter = nullptr;
            for (const Group &g : s.groups) {
                if (!g.culture.uses(best_p)) continue;
                const auto it = then.find(g.id);
                if (it != then.end() && (it->second->practices >> best_p) & 1u) continue;
                if (!adopter || g.population > adopter->population) adopter = &g;
            }
            JumpChange c;
            c.kind = kChangePractice;
            c.title = sentence(culture::practice_name(best_p)) + " spread";
            c.text = sentence(culture::practice_name(best_p)) + ": " + counted(now_use - best_gain, "place") + " a generation ago, " +
                     thousands(now_use) + " now.";
            if (adopter) {
                c.text += " " + sentence(name_of(*adopter)) + " took them up.";
                c.has_place = true;
                c.place = place_of_group(*adopter);
                c.group = adopter->id;
                with_voice(c);
            }
            found.push_back(std::move(c));
        }
    }

    // 6. A new place, and a place left.
    {
        const Group *newest = nullptr;
        for (const Group &g : s.groups)
            if (g.id >= b.next_group && (!newest || g.population > newest->population)) newest = &g;
        if (newest) {
            JumpChange c;
            c.kind = kChangeFounded;
            c.title = sentence(name_of(*newest)) + " was founded";
            c.text = sentence(name_of(*newest)) + " did not exist a generation ago. It has " + people_words(newest->population) + ".";
            c.has_place = true;
            c.place = place_of_group(*newest);
            c.group = newest->id;
            with_voice(c);
            found.push_back(std::move(c));
        }
        const JumpBefore::Place *left = nullptr;
        for (const JumpBefore::Place &p : b.places)
            if (!s.group(p.id) && (!left || p.population > left->population)) left = &p;
        if (left && left->population >= 20.0f && left->cell >= 0) {
            JumpChange c;
            c.kind = kChangeLeft;
            c.title = sentence(left->name) + " is empty";
            c.text = people_words(left->population) + " lived at " + left->name + " a generation ago. No one does now.";
            for (const RecordEntry &e : s.record)
                if (e.id >= b.next_record && (e.kind == RecordKind::Moved || e.kind == RecordKind::Settlement) &&
                    e.title.find(left->name) != std::string::npos) {
                    c.text += " " + e.text;
                    c.record = e.id;
                    break;
                }
            c.text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(c.text[0])));
            c.has_place = true;
            c.place = world.grid().center(left->cell);
            c.hopeful = false;
            found.push_back(std::move(c));
        }
    }

    if (found.size() > modes::kMaxReport) found.resize(modes::kMaxReport);
    j.report = std::move(found);
    j.report_from = j.from_years;
    j.report_years = now;
    j.report_people_before = b.population;
    j.report_people_after = s.population();
    if (RecordEntry *e = s.entry(j.record)) {
        e->open = false;
        e->updated_years = now;
        e->has_before = e->has_after = true;
        e->before_people = b.population;
        e->after_people = s.population();
        e->effect = people_words(b.population) + " then, " + people_words(s.population()) + " now.";
        e->text = "You let " + thousands(std::round(now - j.from_years)) + " years go by without a word from you.";
    }
    ++s.play.jumps;
    j.from_years = j.to_years = -1.0;
    j.before = JumpBefore{};
}

}  // namespace societas
