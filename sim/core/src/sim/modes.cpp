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

ModeRules mode_rules(PlayMode m, bool observing, bool experimenting) {
    ModeRules r;
    r.top_speed = society::kLastSpeedIndex;
    switch (m) {
        case PlayMode::Sandbox:
            r.pays = false;
            r.top_speed = modes::kSandboxTopSpeed;
            r.broad_land = true;
            r.edit_stocks = true;
            r.chosen = true;
            break;
        case PlayMode::Chronicles:
            r.top_speed = observing ? society::kLastSpeedIndex : modes::kChroniclesTopSpeed;
            r.earned_jump = !observing;
            r.chosen = true;
            if (observing && experimenting) {
                r.pays = false;
                r.broad_land = true;
                r.edit_stocks = true;
            }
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
    if (s.free_play()) return s.experimenting ? "free as an experiment" : "free in Sandbox";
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
        w.put_string(v.goal);
        w.put(v.base);
        w.put(v.amount);
        w.put_string(v.detail);
        w.put_string(v.caveat);
        w.put_string(v.lasting);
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
        culture::put_known(w, p.practices);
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

bool ModesState::load(ByteReader &r, int cells, int32_t next_record, uint32_t version) {
    uint32_t n = 0;
    if (!r.get(n) || n > modes::kMaxWatches * 4) return false;
    watches.assign(n, Watch{});
    for (Watch &v : watches) {
        uint8_t aim = 0;
        if (!r.get(v.record) || v.record >= next_record || !r.get(v.group) || !r.get(v.cell) || v.cell < -1 || v.cell >= cells ||
            !r.get(v.season) || !get_finite(r, v.people) || !r.get_string(v.place, 4096) || !r.get_string(v.what, 4096) ||
            !r.get(v.state) || v.state > kMissed || !r.get_string(v.outcome, 8192) || !get_finite(r, v.judged_years) ||
            !r.get(aim) || aim > kLastAim || !r.get(v.target) || !r.get(v.other) || !r.get(v.span) || v.span < 1 ||
            v.span > modes::kMaxSeasons || !get_bool(r, v.need) || !get_finite(r, v.years) || !get_finite(r, v.fed) ||
            !get_finite(r, v.harvest) || !get_finite(r, v.made) || !get_finite(r, v.trade) || !get_finite(r, v.reach_km) || !get_finite(r, v.credit) ||
            !r.get(v.practices) || !r.get(v.keepers) || !get_ids(r, v.cells) || !r.get_string(v.goal, 4096))
            return false;
        if (version >= 56) {
            if (!get_finite(r, v.base) || !get_finite(r, v.amount) || !r.get_string(v.detail, 4096) || !r.get_string(v.caveat, 4096) ||
                !r.get_string(v.lasting, 4096))
                return false;
        } else {
            // It was held or not held then, and a Great Person's calling was not kept here.
            if (v.state == kNoChange) v.state = kMissed;
            if (aim == static_cast<uint8_t>(Aim::Teach)) v.span = modes::kMaxSeasons;
        }
        v.aim = static_cast<Aim>(aim);
        for (const int32_t c : v.cells)
            if (c < 0 || c >= cells) return false;
    }
    if (!r.get(ready_record) || ready_record >= next_record || !r.get(jumps) || jumps < 0 || !get_finite(r, jump.from_years) ||
        !get_finite(r, jump.to_years) || !r.get(jump.record) || !r.get(jump.watch_record))
        return false;
    JumpBefore &b = jump.before;
    if (!r.get(n) || n > kMaxSaved || n > r.remaining() / 26) return false;
    b.places.assign(n, JumpBefore::Place{});
    for (JumpBefore::Place &p : b.places)
        if (!r.get(p.id) || !r.get(p.cell) || p.cell < -1 || p.cell >= cells || !r.get(p.rank) || !r.get(p.level) ||
            !r.get(p.people) || !r.get(p.population) || !std::isfinite(p.population))
            return false;
        else if (version >= 68) {
            if (!culture::get_known(r, p.practices) || !r.get_string(p.name, 1024)) return false;
        } else {
            uint32_t old = 0;  // before version 68 the web fit in one word
            if (!r.get(old) || !r.get_string(p.name, 1024)) return false;
            p.practices = culture::Known(old);
        }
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

bool Society::load_play(ByteReader &r, int cells, uint32_t version) {
    uint8_t m = 0;
    if (!r.get(m) || m > kLastPlayMode) return false;
    mode = static_cast<PlayMode>(m);
    return play.load(r, cells, next_record, version);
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
        return say("Make a change and see it meet its goal: then a generation can pass.");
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
    const bool early = next->aim == Aim::Find || next->aim == Aim::Taken || next->aim == Aim::Teach || next->aim == Aim::Peace ||
                       next->aim == Aim::Pass;
    return "Following \"" + next->what + "\" at " + next->place + ". The goal: " + next->goal + " " + (early ? "At most " : "") +
           thousands(static_cast<double>(left)) + (left == 1 ? " season" : " seasons") + " until it shows.";
}

namespace detail {

// Each season: judge the interventions followed, and tell what came of the resource edits.
void season_play(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    for (Watch &w : s.play.watches) {
        if (w.state != 0) continue;
        const int state = judge(s, world, w);
        if (state == 0) continue;
        const bool met = state == kMet;
        const Group *g = community(s, w);
        w.state = static_cast<uint8_t>(state);
        w.judged_years = x.now;
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Milestone;
        e.title = "\"" + w.what + "\" " + verdict_words(w);
        e.text = w.outcome + (w.lasting.empty() ? "" : " What lasts: " + w.lasting);
        e.cause_record = w.record;
        e.has_place = true;
        e.place = world.grid().center(g ? g->cell : std::max(0, w.cell));
        const auto &p = s.promises;
        if (met && w.aim == Aim::Weather && w.need && p.active() && p.current == 0 && w.record > p.origin) {
            if (auto *pledge = s.entry(p.origin); pledge && !pledge->has_place) {
                pledge->has_place = true;
                pledge->place = e.place;
                pledge->updated_years = x.now;
                pledge->effect = "Your weather helped " + w.place + " through a food shortage.";
                e.text += " This counts toward Bread for all.";
            }
        }
        if (met && s.mode == PlayMode::Chronicles) {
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
        if (met && s.mode == PlayMode::Chronicles) {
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
        const int k = resource_good(ed.kind, ed.good);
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
                p.practices.set(static_cast<size_t>(k));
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
    const double whole = std::round(std::max(1.0, years));
    e.title = std::fabs(whole - modes::kJumpYears) < 1.0
                  ? "A generation passes"
                  : (whole == 1.0 ? "A year passes" : thousands(whole) + " years pass");
    e.text = "You let " + thousands(whole) + (whole == 1.0 ? " year" : " years") + " go by without a word from you.";
    if (const RecordEntry *by = s.entry(j.watch_record)) {
        e.cause = "Earned when \"" + by->title + "\" met its goal.";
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
    const double span = std::max(0.0, now - j.from_years);
    const double whole_span = std::round(span);
    const std::string ago = std::fabs(span - modes::kJumpYears) < 1.0
                                ? "a generation ago"
                                : (whole_span == 1.0 ? "a year ago" : thousands(whole_span) + " years ago");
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
            c.text = sentence(name_of(*shrank)) + " was a " + level_word(shrank_from) + " " + ago + "; " +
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
                if (it != then.end() && it->second->practices[static_cast<size_t>(best_p)]) continue;
                if (!adopter || g.population > adopter->population) adopter = &g;
            }
            JumpChange c;
            c.kind = kChangePractice;
            c.title = sentence(culture::practice_name(best_p)) + " spread";
            c.text = sentence(culture::practice_name(best_p)) + ": " + counted(now_use - best_gain, "place") + " " + ago + ", " +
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
            c.text = sentence(name_of(*newest)) + " did not exist " + ago + ". It has " + people_words(newest->population) + ".";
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
            c.text = people_words(left->population) + " lived at " + left->name + " " + ago + ". No one does now.";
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
