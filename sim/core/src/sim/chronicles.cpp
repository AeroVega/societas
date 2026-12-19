// Living chronicles (sprint 7): see sim/chronicles.h.
#include "societas/sim/chronicles.h"

#include <algorithm>
#include <cmath>

#include "society_internal.h"

namespace societas {

using namespace detail;

const char *voice_role_name(VoiceRole r) {
    switch (r) {
        case VoiceRole::Farmer: return "a farmer";
        case VoiceRole::Herder: return "a herder";
        case VoiceRole::Fisher: return "a fisher";
        case VoiceRole::Hunter: return "a hunter";
        case VoiceRole::Elder: return "an elder";
        case VoiceRole::Trader: return "a trader";
        case VoiceRole::Mother: return "a mother";
        case VoiceRole::Landing: return "the landing";
        case VoiceRole::Granary: return "the granary";
    }
    return "a farmer";
}

const char *voice_topic_name(VoiceTopic t) {
    switch (t) {
        case VoiceTopic::Dry: return "the rain";
        case VoiceTopic::LowRiver: return "the river";
        case VoiceTopic::Flood: return "the flood";
        case VoiceTopic::Wet: return "the wet";
        case VoiceTopic::Cold: return "the cold";
        case VoiceTopic::Crowded: return "the land";
        case VoiceTopic::Hunger: return "hunger";
        case VoiceTopic::Salt: return "salt";
        case VoiceTopic::Trade: return "trade";
        case VoiceTopic::RouteFlood: return "the way";
        case VoiceTopic::RaidFear: return "the neighbours";
        case VoiceTopic::Raided: return "the raid";
        case VoiceTopic::Myth: return "a story";
        case VoiceTopic::River: return "the river's course";
        case VoiceTopic::Plenty: return "good years";
    }
    return "the rain";
}

void Voice::save(ByteWriter &w) const {
    w.put(id);
    w.put(years);
    w.put(people);
    w.put(group);
    put_vec(w, place);
    w.put_string(where);
    w.put(static_cast<int32_t>(role));
    w.put(static_cast<int32_t>(topic));
    w.put_string(speaker);
    w.put_string(text);
    w.put_string(truth);
    w.put<uint8_t>(misleading ? 1 : 0);
    w.put(problem);
    w.put<uint8_t>(resolved ? 1 : 0);
    w.put(resolved_years);
}

bool Voice::load(ByteReader &r) {
    int32_t ro = 0, to = 0;
    if (!r.get(id) || !get_finite(r, years) || !r.get(people) || !r.get(group) || !get_vec(r, place) ||
        !r.get_string(where, 4096) || !r.get(ro) || ro < 0 || ro > kLastVoiceRole || !r.get(to) || to < 0 ||
        to > kLastVoiceTopic || !r.get_string(speaker, 256) || !r.get_string(text, 4096) || !r.get_string(truth, 4096) ||
        !get_bool(r, misleading) || !r.get(problem) || !get_bool(r, resolved) || !get_finite(r, resolved_years))
        return false;
    role = static_cast<VoiceRole>(ro);
    topic = static_cast<VoiceTopic>(to);
    return true;
}

void RecurringVoice::save(ByteWriter &w) const {
    w.put(key.cell);
    w.put(static_cast<int32_t>(key.role));
    w.put_string(label);
    w.put<uint8_t>(active ? 1 : 0);
    w.put<uint32_t>(static_cast<uint32_t>(history.size()));
    for (const Voice &v : history) v.save(w);
    w.put<uint32_t>(static_cast<uint32_t>(changes.size()));
    for (const RecurringVoiceChange &change : changes) {
        w.put(change.years);
        w.put_string(change.text);
    }
}

bool RecurringVoice::load(ByteReader &r, int cells) {
    int32_t role = 0;
    uint8_t on = 0;
    uint32_t count = 0;
    if (!r.get(key.cell) || key.cell < 0 || key.cell >= cells || !r.get(role) || role < 0 || role > 1 ||
        !r.get_string(label, 256) || !r.get(on) || on > 1 || !r.get(count) || count > 120) return false;
    key.role = static_cast<RecurringRole>(role);
    active = on != 0;
    history.resize(count);
    for (Voice &v : history) if (!v.load(r)) return false;
    if (!r.get(count) || count > 120) return false;
    changes.resize(count);
    for (RecurringVoiceChange &change : changes)
        if (!get_finite(r, change.years) || !r.get_string(change.text, 4096)) return false;
    return true;
}

std::vector<RecurringVoiceKey> recurring_voice_roles(const Society &s) {
    std::vector<RecurringVoiceKey> keys;
    for (const Group &g : s.groups)
        if (g.cell >= 0 && g.culture.uses(culture::kGranaries))
            keys.push_back({g.cell, RecurringRole::Granary});
    for (const Route &r : s.routes) {
        if (!r.open || r.path.size() != r.modes.size() + 1) continue;
        for (size_t i = 0; i < r.modes.size();) {
            if (r.modes[i] != TravelMode::River) { ++i; continue; }
            const size_t first = i;
            while (i < r.modes.size() && r.modes[i] == TravelMode::River) ++i;
            if (r.path[first] >= 0) keys.push_back({r.path[first], RecurringRole::RiverLanding});
            if (r.path[i] >= 0) keys.push_back({r.path[i], RecurringRole::RiverLanding});
        }
    }
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    return keys;
}

namespace {

struct Candidate {
    double priority = 0.0;
    uint64_t key = 0;
    Voice v;
    bool can_mislead = false;
    std::string neighbours;  // for misleading words that blame them
    int32_t myth = -1;       // a story being told
};

VoiceRole role_for(SocietyWorld &world, const Group &g) {
    switch (g.way) {
        case Way::Farming: return VoiceRole::Farmer;
        case Way::Herding: return VoiceRole::Herder;
        case Way::Foraging: break;
    }
    const LandYield &y = world.land(g.cell);
    return y.forage_water >= 0.5 * y.forage && y.forage_water > 0.0 ? VoiceRole::Fisher : VoiceRole::Hunter;
}

std::string share_of_usual(double ratio) {
    if (ratio < 0.2) return "a trickle of what it should be";
    if (ratio < 0.3) return "a quarter of what it should be";
    if (ratio < 0.4) return "a third of what it should be";
    if (ratio < 0.6) return "half what it should be";
    if (ratio < 0.75) return "two thirds of what it should be";
    if (ratio < 0.9) return "lower than it should be";
    if (ratio < 1.3) return "about as it should be";
    if (ratio < 1.8) return "half again higher than it should be";
    if (ratio < 2.5) return "twice what it should be";
    return "three times what it should be";
}

const std::string &pick(const std::vector<std::string> &options, uint64_t key) { return options[key % options.size()]; }

// What a person says about a trouble, as they see it (true to its cause).
std::string say(VoiceTopic t, VoiceRole r, uint64_t key, const Group &g, const std::string &neighbours, int season = 1) {
    const bool hungry = g.hunger > society::kCrisisHunger;
    switch (t) {
        case VoiceTopic::Dry:
            if (r == VoiceRole::Herder)
                return pick({"The grass is brown a month early. The animals walk farther every day for less.",
                             "No rain since the spring. We drive the herds to the last green hollows, and so does everyone."},
                            key);
            if (r == VoiceRole::Hunter || r == VoiceRole::Fisher)
                return pick({"The game has gone to wetter country. We walk for days and come back with nothing.",
                             "The springs are dry. The animals have left, and the roots are hard as stone."},
                            key);
            if (hungry || r == VoiceRole::Mother)
                return pick({"The jars are empty and the harvest is far off. The children ask and we have nothing to give.",
                             "We have started on the seed grain. If the rain does not come, there is nothing to sow."},
                            key);
            if (season == 0)
                return pick({"The ground is too hard to sow. We wait for a rain that does not come.",
                             "We sowed into dust. If the rain holds off, the seed is lost."},
                            key);
            if (season == people::kSeasons - 1)
                return pick({"The granaries are emptying, and still no rain for the sowing.",
                             "Last year's harvest was thin, and the jars won't last to the next one."},
                            key);
            return pick({"Not a drop since the sowing. The grain stands yellow at knee height.",
                         "The rain went somewhere else this year. We are digging into the stores early.",
                         "Every morning the sky is clear, and every evening the fields are paler.",
                         "The furrows are cracked wide enough to lose a hand in.",
                         "The clouds come over the hills and go on past. Not one has stopped for us since spring."},
                        key);
        case VoiceTopic::LowRiver:
            if (r == VoiceRole::Fisher || r == VoiceRole::Hunter)
                return "The river is so low the fish crowd into the pools, and die there.";
            return pick({"The river is " + share_of_usual(g.season_river) + ". The fields at the water's edge should be drowned by now, and they are cracking.",
                         "The flood did not come this year. Without it the low fields are dust, though it has rained here.",
                         "The river is " + share_of_usual(g.season_river) + ", and our fields live on its flood, not on the rain.",
                         "A child can wade the river where boats crossed last year. The flood fields are bare."},
                        key);
        case VoiceTopic::Flood:
            if (r == VoiceRole::Mother || hungry)
                return "We carried what we could to the high ground. The rest is under the river.";
            return pick({"The river took the low fields and the seed in them.",
                         "The river is " + share_of_usual(g.season_river) + ". Water to the knees in the fields: the grain will rot standing."},
                        key);
        case VoiceTopic::Wet:
            return pick({"It rains and rains. The fields are mud and the seed rots in it.",
                         "Too much rain: the furrows are ponds, and the grain is yellow at the root."},
                        key);
        case VoiceTopic::Cold:
            return pick({"Frost in the growing months. The grain will not ripen before the winter.",
                         "The summer never came. The ears are still green, and the nights are cold already."},
                        key);
        case VoiceTopic::Crowded:
            if (r == VoiceRole::Mother) return "Too many mouths. The stores never fill any more, even in a good year.";
            return pick({"Every field from here to the hills is worked, and still it is not enough.",
                         "My sons will have no land of their own. There is nothing left here to clear."},
                        key);
        case VoiceTopic::Hunger:
            return pick({"The children are thin. We have eaten the seed grain.",
                         "I have seen hunger before. This is worse."},
                        key);
        case VoiceTopic::Salt:
            return pick({"The meat spoils before the cold months. We have nothing to cure it with.",
                         "Fish and meat both rot by midwinter. On the coast, they say, they rub it with salt."},
                        key);
        case VoiceTopic::Trade:
            return pick({"Grain came from " + neighbours + " this season. We will eat until the harvest.",
                         "We gave hides and the grain came back along the way from " + neighbours + ". Good neighbours in a bad year."},
                        key);
        case VoiceTopic::RouteFlood:
            return "The river is up. No one can cross to " + neighbours + " until it falls.";
        case VoiceTopic::RaidFear:
            if (r == VoiceRole::Hunter || r == VoiceRole::Herder || r == VoiceRole::Farmer)
                return pick({sentence(neighbours) + " have grain to spare, a few days away. Why should our children starve?",
                             "The granaries of " + neighbours + " are full. Ours are empty. The young men are talking."},
                            key);
            return pick({"The children of " + neighbours + " are thin, and our granaries are full. They will come.",
                         "Keep the dogs loose at night. " + sentence(neighbours) + " are hungry."},
                        key);
        case VoiceTopic::Raided:
            return pick({"They came at night and took the grain. The houses burned.",
                         sentence(neighbours) + " burned our village. We will not forget it."},
                        key);
        case VoiceTopic::River:
        case VoiceTopic::Myth:
        case VoiceTopic::Plenty: break;
    }
    return "";
}

// A voice that misreads its trouble, or wants what would harm them, and why it was wrong.
std::string mislead(VoiceTopic t, uint64_t key, const std::string &neighbours, std::string &truth) {
    switch (t) {
        case VoiceTopic::LowRiver:
            if (key % 2 == 0 && !neighbours.empty()) {
                truth = "Nobody took the water: the rains had failed far upstream, in the river's own hills.";
                return "The river is low because " + neighbours + " upriver are taking our water.";
            }
            truth = "Their fields drink the river's flood, not the rain: rain over their own fields helped little; rain over the river's upper reaches would have raised it.";
            return "If it would only rain here, on our own fields, we would be saved.";
        case VoiceTopic::Dry:
            if (key % 2 == 0 && !neighbours.empty()) {
                truth = "The rains failed over a wide land; " + neighbours + " had nothing to do with it.";
                return "It is " + neighbours + " and their herds: they ate the grass, and the rain went with it.";
            }
            truth = "The dry year came from the weather, over a wide land; a river nearby would not have stopped it, and the rain returned the next year.";
            return "This land is cursed with dry years. We should leave it for good.";
        case VoiceTopic::Flood:
            truth = "More rain upstream would have raised the river higher still: the flood came from too much rain in its hills. Clear skies there would have brought it down.";
            return "A good rain upstream would wash the flood out to the sea.";
        case VoiceTopic::Wet:
            truth = "The soil was not worn out: a very wet year had waterlogged the fields, and they recovered when it dried.";
            return "The soil is worn out. We should leave for new land.";
        case VoiceTopic::Cold:
            truth = "The rain was ordinary: the summer was cold, too short for the grain to ripen.";
            return "The rain rotted the grain this year. Too much rain.";
        case VoiceTopic::Crowded:
            truth = "The rains were ordinary: there were more people than the land could feed. Rain only put off the day some had to leave.";
            return "The rains fail us year after year. If only it would rain as it used to.";
        case VoiceTopic::Salt:
            truth = "The heat was ordinary: they had no salt to cure meat with. Salt from the coast, or a salt lake, would have kept their stores.";
            return "It is the heat that spoils the meat. The summers are hotter than they were.";
        case VoiceTopic::RaidFear:
            truth = sentence(neighbours) + " were well fed: no raid was coming.";
            return sentence(neighbours) + " will come for our grain. Everyone says so.";
        default: break;
    }
    truth.clear();
    return "";
}

VoiceTopic topic_of(SocietyWorld &world, const Problem &p, const Group &g) {
    switch (p.kind) {
        case ProblemKind::Drought:
            return world.land(g.cell).river && g.way == Way::Farming && g.season_river < std::min(0.85, g.season_rain)
                       ? VoiceTopic::LowRiver
                       : VoiceTopic::Dry;
        case ProblemKind::Flood:
            return world.land(g.cell).river && g.season_river > 1.4 ? VoiceTopic::Flood : VoiceTopic::Wet;
        case ProblemKind::Cold: return VoiceTopic::Cold;
        case ProblemKind::Crowding: return VoiceTopic::Crowded;
    }
    return VoiceTopic::Dry;
}

// A neighbour people, by name, for voices that speak of them (the nearest contact's other side).
std::string neighbour_of(Ctx &x, int32_t people) {
    for (const Contact &c : x.s.contacts)
        if (c.current && (c.a == people || c.b == people)) return who(x, c.a == people ? c.b : c.a);
    return "";
}

bool spoke_lately(const Society &s, int32_t group, VoiceTopic t, double now, double years) {
    for (auto it = s.voices.rbegin(); it != s.voices.rend() && now - it->years < years; ++it)
        if (it->group == group && it->topic == t) return true;
    return false;
}

Voice base(Ctx &x, const Group &g, VoiceTopic t, VoiceRole r, uint64_t key) {
    Voice v;
    v.years = x.now;
    v.people = g.people;
    v.group = g.id;
    v.place = x.world.grid().center(g.cell);
    v.where = g.place;
    v.role = r;
    v.topic = t;
    v.speaker = person_name(x.world.seed(), key);
    return v;
}

}  // namespace

namespace detail {

void reconcile_recurring_voices(Ctx &x, const std::vector<RecurringVoiceKey> &roles) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    // End a role as soon as its place no longer has the underlying work.
    for (RecurringVoice &voice : s.recurring_voices) {
        const bool exists = std::binary_search(roles.begin(), roles.end(), voice.key);
        if (voice.active == exists) continue;
        voice.active = exists;
        if (exists) {
            RecordEntry returned;
            returned.years = x.now;
            returned.kind = voice.key.role == RecurringRole::Granary ? RecordKind::Culture : RecordKind::Trade;
            returned.title = voice.label + " returns";
            returned.text = voice.key.role == RecurringRole::Granary
                ? "The village uses raised granaries here again."
                : "An open trade route uses this river landing again.";
            returned.has_place = true;
            returned.place = world.grid().center(voice.key.cell);
            voice.changes.push_back({x.now, returned.text});
            if (voice.changes.size() > 120) voice.changes.erase(voice.changes.begin());
            s.add(std::move(returned));
            continue;
        }
        RecordEntry e;
        e.years = x.now;
        e.kind = voice.key.role == RecurringRole::Granary ? RecordKind::Culture : RecordKind::Trade;
        e.title = voice.label + " falls quiet";
        e.text = voice.key.role == RecurringRole::Granary
            ? "The granary practice is no longer used at this place."
            : "No open trade route uses this river landing any longer.";
        if (voice.key.role == RecurringRole::Granary) {
            const bool village_here = std::any_of(s.groups.begin(), s.groups.end(),
                [&](const Group &g) { return g.cell == voice.key.cell; });
            e.cause = village_here ? "The village no longer uses raised granaries."
                                   : "The village is no longer at this place.";
        } else {
            e.cause = "No current open route uses a river segment ending here.";
            for (const Route &route : s.routes) {
                if (route.open || route.closed_why.empty() || route.closed_years < 0.0 ||
                    x.now - route.closed_years < 0.0 || x.now - route.closed_years > 1.0 ||
                    route.path.size() != route.modes.size() + 1) continue;
                bool ended_here = false;
                for (size_t i = 0; i < route.modes.size(); ++i) {
                    if (route.modes[i] != TravelMode::River) continue;
                    ended_here = ended_here || (route.path[i] == voice.key.cell &&
                        (i == 0 || route.modes[i - 1] != TravelMode::River));
                    ended_here = ended_here || (route.path[i + 1] == voice.key.cell &&
                        (i + 1 == route.modes.size() || route.modes[i + 1] != TravelMode::River));
                }
                if (!ended_here) continue;
                e.cause += " A route closed because " + route.closed_why + ".";
                break;
            }
        }
        e.has_place = true;
        e.place = world.grid().center(voice.key.cell);
        voice.changes.push_back({x.now, e.text + " " + e.cause});
        if (voice.changes.size() > 120) voice.changes.erase(voice.changes.begin());
        s.add(std::move(e));
    }

}

void seasonal_voices(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const uint64_t seed = world.seed();
    const double repeat = chronicles::kRepeatYears;
    std::vector<Candidate> cands;

    // Troubles: each group in one speaks of it, as it sees it.
    // (Simulation Pace, path 3: no voice comes from an aggregate's villages.)
    for (const Group &g : s.groups) {
        if (g.merged) continue;
        const Problem *p = s.problem(g.problem);
        if (!p || p->stage == ProblemStage::Over) continue;
        const VoiceTopic t = topic_of(world, *p, g);
        const bool signs = p->stage == ProblemStage::Signs;
        if (spoke_lately(s, g.id, t, x.now, signs ? chronicles::kSignsRepeatYears : repeat)) continue;
        const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g.id), static_cast<uint64_t>(t));
        VoiceRole r = role_for(world, g);
        if (g.hunger > society::kCrisisHunger && unit(key ^ 0x3u) < 0.4) r = VoiceRole::Mother;
        Candidate c;
        c.key = key;
        c.priority = (1.0 + static_cast<double>(p->stage)) * (1.0 + std::log10(std::max(10.0, g.population)));
        c.v = base(x, g, t, r, key);
        c.neighbours = neighbour_of(x, g.people);
        const int season = s.season_of_year();
        c.v.text = say(t, r, key >> 8, g, c.neighbours, season);
        // A place doesn't say the same words twice in a row.
        for (auto it = s.voices.rbegin(); it != s.voices.rend(); ++it)
            if (it->group == g.id && it->topic == t) {
                for (uint64_t k = 1; k < 6 && it->text == c.v.text; ++k)
                    c.v.text = say(t, r, (key >> 8) + k, g, c.neighbours, season);
                break;
            }
        c.v.truth = p->cause;
        c.v.problem = p->id;
        c.can_mislead = true;
        cands.push_back(std::move(c));
    }
    // A raid's victims, and hunger beside full stores on either side of a route.
    for (const Group &g : s.groups) {
        if (g.merged || x.now - g.raided_years > 1.0 || spoke_lately(s, g.id, VoiceTopic::Raided, x.now, 2.0)) continue;
        const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g.id), 0x5A1Dull);
        Candidate c;
        c.key = key;
        c.priority = 9.0;
        c.v = base(x, g, VoiceTopic::Raided, unit(key) < 0.5 ? VoiceRole::Elder : VoiceRole::Mother, key);
        c.v.text = say(VoiceTopic::Raided, c.v.role, key >> 8, g, who(x, g.raided_by));
        c.v.truth = "Raiders from " + who(x, g.raided_by) + " took their stores.";
        cands.push_back(std::move(c));
    }
    for (const Contact &ct : s.contacts) {
        if (!ct.current) continue;
        for (int side = 0; side < 2; ++side) {
            const int threat = side == 0 ? ct.threat_ab : ct.threat_ba;
            const int32_t raider = side == 0 ? ct.a : ct.b, target = side == 0 ? ct.b : ct.a;
            const Group *gr = s.group(side == 0 ? ct.group_a : ct.group_b);
            const Group *gt = s.group(side == 0 ? ct.group_b : ct.group_a);
            if (threat <= 0 || !gr || !gt) continue;
            for (const Group *g : {gt, gr}) {
                if (spoke_lately(s, g->id, VoiceTopic::RaidFear, x.now, repeat)) continue;
                const bool raiders_side = g == gr;
                const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g->id), 0xFEA2ull);
                Candidate c;
                c.key = key;
                c.priority = 8.0;
                c.v = base(x, *g, VoiceTopic::RaidFear, raiders_side ? role_for(world, *g) : VoiceRole::Elder, key);
                c.v.text = say(VoiceTopic::RaidFear, c.v.role, key >> 8, *g, who(x, raiders_side ? target : raider));
                c.v.truth = sentence(who(x, raider)) + " were going hungry beside " + who(x, target) + "'s full stores.";
                cands.push_back(std::move(c));
            }
        }
        // Trade this season, and a way cut by a flood.
        const Group *gb = s.group(ct.group_b);
        const Group *ga = s.group(ct.group_a);
        if (ga && gb && x.now - ct.last_trade_years < 1e-6 && ct.food_ab + ct.food_ba >= 1.0) {
            const Group *g = ct.food_ab >= ct.food_ba ? gb : ga;
            if (!spoke_lately(s, g->id, VoiceTopic::Trade, x.now, 3.0)) {
                const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g->id), 0x7AADull);
                Candidate c;
                c.key = key;
                c.priority = 4.0;
                c.v = base(x, *g, VoiceTopic::Trade, VoiceRole::Trader, key);
                c.v.text = say(VoiceTopic::Trade, VoiceRole::Trader, key >> 8, *g, who(x, g == gb ? ct.a : ct.b));
                c.v.truth = "Food came along the way from " + who(x, g == gb ? ct.a : ct.b) + ".";
                cands.push_back(std::move(c));
            }
        }
        if (ga && !spoke_lately(s, ga->id, VoiceTopic::RouteFlood, x.now, 2.0)) {
            for (const int32_t cell : ct.path) {
                if (!world.drainage().river(cell)) continue;
                const SeasonWeather w = world.season_weather(cell, s.year_index(), s.season, s.season_start_years,
                                                             s.season_end_years(), s.events);
                if (w.river <= 1.5) continue;
                const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(ga->id), 0xF100Dull);
                Candidate c;
                c.key = key;
                c.priority = 5.0;
                c.v = base(x, *ga, VoiceTopic::RouteFlood, VoiceRole::Trader, key);
                c.v.text = say(VoiceTopic::RouteFlood, VoiceRole::Trader, key >> 8, *ga, who(x, ct.b));
                c.v.truth = "A river on the way to " + who(x, ct.b) + " was in flood, at " + pct(w.river) + " of its usual flow.";
                cands.push_back(std::move(c));
                break;
            }
        }
    }
    // A people without salt.
    for (const People &p : s.peoples) {
        if (p.salt || p.salt_traded || p.groups == 0) continue;
        const Group *g = nullptr;
        for (const Group &gg : s.groups)
            if (gg.people == p.id && (!g || gg.population > g->population)) g = &gg;
        if (!g || spoke_lately(s, g->id, VoiceTopic::Salt, x.now, 10.0)) continue;
        const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g->id), 0x5A17ull);
        Candidate c;
        c.key = key;
        c.priority = 1.5;
        c.v = base(x, *g, VoiceTopic::Salt, role_for(world, *g) == VoiceRole::Farmer ? VoiceRole::Mother : role_for(world, *g), key);
        c.v.text = say(VoiceTopic::Salt, c.v.role, key >> 8, *g, "");
        c.v.truth = sentence(who(x, p.id)) + " have no salt of their own, and none reaches them by trade.";
        c.can_mislead = true;
        cands.push_back(std::move(c));
    }
    // A river moved: those whose fields it left, and those it came to.
    for (const RiverMove &m : s.river_moves) {
        if (x.now - m.years > 30.0) continue;
        for (const Group &g : s.groups) {
            const bool dried = std::find(m.dried.begin(), m.dried.end(), g.cell) != m.dried.end();
            const bool watered = std::find(m.watered.begin(), m.watered.end(), g.cell) != m.watered.end();
            if ((!dried && !watered) || spoke_lately(s, g.id, VoiceTopic::River, x.now, 8.0)) continue;
            const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g.id), 0x217Eull);
            Candidate c;
            c.key = key;
            c.priority = 6.0;
            c.v = base(x, g, VoiceTopic::River, g.way == Way::Farming ? VoiceRole::Farmer : VoiceRole::Elder, key);
            c.v.text = dried ? pick({"The river left us. The old bed is stones and cracked mud, and the low fields are dust.",
                                     "One flood season the river went away and did not come back. We dig wells now."},
                                    key >> 8)
                             : pick({"The river came to us. The dry ground drinks, and the low fields are green.",
                                     "My father grazed goats where the river runs now. We sow its flood plain."},
                                    key >> 8);
            c.v.truth = dried ? "The river was moved away from their fields." : "The river was moved to their land.";
            cands.push_back(std::move(c));
        }
    }
    // Stories: an elder near the place a story is about tells it now and then.
    for (const Myth &m : s.myths) {
        if (x.now - m.told_years < 12.0) continue;
        const Group *g = nullptr;
        for (const Group &gg : s.groups)
            if (gg.people == m.people && world.distance_km(m.place, world.grid().center(gg.cell)) <= m.radius_km + 150.0 &&
                (!g || gg.population > g->population))
                g = &gg;
        if (!g || spoke_lately(s, g->id, VoiceTopic::Myth, x.now, 6.0)) continue;
        const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(m.id), 0x3717ull);
        Candidate c;
        c.key = key;
        c.priority = 3.0;
        c.v = base(x, *g, VoiceTopic::Myth, VoiceRole::Elder, key);
        c.v.text = m.story;
        c.v.truth = m.effect;
        c.myth = m.id;
        cands.push_back(std::move(c));
    }

    if (s.aggregates.any)
        cands.erase(std::remove_if(cands.begin(), cands.end(), [&](const Candidate &c) {
                        const Group *g = s.group(c.v.group);
                        return g && g->merged;
                    }),
                    cands.end());
    const auto roles = recurring_voice_roles(s);
    reconcile_recurring_voices(x, roles);

    // A real trouble, told by several voices: now and then one of them misreads it.
    std::sort(cands.begin(), cands.end(), [](const Candidate &a, const Candidate &b) {
        return a.priority != b.priority ? a.priority > b.priority : a.key < b.key;
    });
    std::vector<int32_t> misled_problem;
    for (size_t i = 0; i < cands.size(); ++i) {
        Candidate &c = cands[i];
        if (!c.can_mislead) continue;
        // Only where others have already spoken truly of the same trouble, more of them than
        // spoke wrongly (or no trouble stands behind it): a wrong voice is never alone.
        // (Sprint 11: counted among voices spoken, not this season's candidates, which may not speak.)
        int others = 0, wrong = 0;
        for (const Voice &v : s.voices)
            if (c.v.problem >= 0 && v.problem == c.v.problem) (v.misleading ? wrong : others) += 1;
        if (c.v.problem >= 0 && others < wrong + 1) continue;
        if (c.v.problem >= 0 && std::find(misled_problem.begin(), misled_problem.end(), c.v.problem) != misled_problem.end())
            continue;
        // At most one wrong voice a trouble in a few years, and only for some troubles.
        bool misled_lately = false;
        for (const Voice &v : s.voices)
            misled_lately = misled_lately || (v.misleading && x.now - v.years < chronicles::kMisleadEveryYears &&
                                              v.problem == c.v.problem &&
                                              (c.v.problem >= 0 || (v.people == c.v.people && v.topic == c.v.topic)));
        if (misled_lately) continue;
        const uint64_t window = static_cast<uint64_t>(std::floor(x.now / chronicles::kMisleadEveryYears));
        const uint64_t which = c.v.problem >= 0 ? key_of(seed, 0x9A1E5ull, static_cast<uint64_t>(c.v.problem), window) : c.key;
        if (unit(which) >= chronicles::kMisleadShare) continue;
        std::string truth;
        const std::string text = mislead(c.v.topic, c.key >> 16, c.neighbours, truth);
        if (text.empty()) continue;
        c.v.text = text;
        c.v.truth = truth;
        c.v.misleading = true;
        if (c.v.problem >= 0) misled_problem.push_back(c.v.problem);
    }
    std::sort(cands.begin(), cands.end(), [](const Candidate &a, const Candidate &b) {
        return a.priority != b.priority ? a.priority > b.priority : a.key < b.key;
    });
    std::vector<int32_t> spoke;
    // A first-of-its-kind voice this season (culture.cpp, tell_practice) takes one of the places.
    int added = static_cast<int>(std::count_if(s.voices.begin(), s.voices.end(), [&](const Voice &v) { return v.years == x.now; }));
    for (Candidate &c : cands) {
        if (added >= chronicles::kPerSeason) break;
        if (c.v.text.empty() || std::find(spoke.begin(), spoke.end(), c.v.group) != spoke.end()) continue;
        spoke.push_back(c.v.group);
        // Reuse a selected chronicle slot; no extra utterance is added.
        const Group *g = s.group(c.v.group);
        RecurringVoiceKey role;
        bool has_role = false;
        if (g) {
            const bool river_topic = c.v.topic == VoiceTopic::LowRiver || c.v.topic == VoiceTopic::Flood ||
                                     c.v.topic == VoiceTopic::Trade || c.v.topic == VoiceTopic::RouteFlood;
            role = {g->cell, river_topic ? RecurringRole::RiverLanding : RecurringRole::Granary};
            const bool stores_topic = c.v.topic == VoiceTopic::Dry || c.v.topic == VoiceTopic::Hunger;
            has_role = (river_topic || stores_topic) && std::binary_search(roles.begin(), roles.end(), role);
        }
        if (has_role) {
            auto it = std::find_if(s.recurring_voices.begin(), s.recurring_voices.end(),
                                   [&](const RecurringVoice &v) { return v.key == role; });
            if (it == s.recurring_voices.end() && s.recurring_voices.size() < 4096) {
                RecurringVoice voice;
                voice.key = role;
                std::string place = g->place;
                if (place.size() > 220) {
                    place.resize(220);
                    while (!place.empty() && (static_cast<unsigned char>(place.back()) & 0xC0) == 0x80) place.pop_back();
                    if (!place.empty() && static_cast<unsigned char>(place.back()) >= 0xC0) place.pop_back();
                }
                voice.label = (role.role == RecurringRole::Granary ? "The granary at " : "The landing at ") + place;
                s.recurring_voices.push_back(std::move(voice));
                it = s.recurring_voices.end() - 1;
            }
            if (it != s.recurring_voices.end() &&
                (it->history.empty() || x.now - it->history.back().years >= chronicles::kRecurringEvery)) {
                it->active = true;
                c.v.speaker = it->label;
                c.v.role = role.role == RecurringRole::Granary ? VoiceRole::Granary : VoiceRole::Landing;
                if (!c.v.misleading && role.role == RecurringRole::Granary) {
                    const double grain = g->econ.stock[economy::kGrain];
                    if (grain < 0.5 * g->population)
                        c.v.text = pick({"The grain stores hold less than half a year of food.",
                                         "There is less than half a year's grain left in the stores."}, c.key);
                    else if (grain < g->population)
                        c.v.text = pick({"The grain stores hold less than a year of food.",
                                         "The grain put by would not feed the village for a whole year."}, c.key);
                    else
                        c.v.text = pick({"The grain stores hold at least a year of food.",
                                         "There is enough grain put by to feed the village for a year."}, c.key);
                }
                if (!c.v.misleading && role.role == RecurringRole::RiverLanding) {
                    if (c.v.topic == VoiceTopic::LowRiver)
                        c.v.text = "The river is low at the landing, " + share_of_usual(g->season_river) + ". The boats' way runs through here.";
                    else if (c.v.topic == VoiceTopic::Flood)
                        c.v.text = "The river is high at the landing, " + share_of_usual(g->season_river) + ". The boats' way runs through here.";
                }
                c.v.id = s.next_voice++;
                it->history.push_back(c.v);
                if (it->history.size() > 120) it->history.erase(it->history.begin());
            } else {
                c.v.id = s.next_voice++;
            }
        } else {
            c.v.id = s.next_voice++;
        }
        for (Myth &m : s.myths)
            if (m.id == c.myth) m.told_years = x.now;
        s.voices.push_back(std::move(c.v));
        ++added;
    }
    // Calm times: an elder remembers, now and then, so the land is never silent for long.
    double last_calm = -1e9;
    for (const Voice &v : s.voices)
        if (v.topic == VoiceTopic::Plenty) last_calm = std::max(last_calm, v.years);
    // (The largest village in full: an aggregate's villages speak no voices.)
    const Group *calm = nullptr;
    for (const Group &gg : s.groups)
        if (!gg.merged && (!calm || gg.population > calm->population)) calm = &gg;
    if (added == 0 && x.now - last_calm >= chronicles::kQuietEvery && calm) {
        const Group *g = calm;
        const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g->id), 0xCA1Bull);
        Voice v = base(x, *g, VoiceTopic::Plenty, VoiceRole::Elder, key);
        const bool full = g->food_year >= 1.2;
        v.text = full ? pick({"Good years. The granaries are full and the children are fat. It never lasts.",
                              "My grandmother said the harvests were never this good. We will see."},
                             key >> 8)
                      : pick({"Nothing to spare and nothing missing. A year like any other.",
                              "They say the land was emptier when my grandmother was young. Now every valley has its smoke."},
                             key >> 8);
        v.truth = full ? "Their stores were full." : "An ordinary year.";
        v.id = s.next_voice++;
        s.voices.push_back(std::move(v));
    }
    if (s.voices.size() > chronicles::kKept) s.voices.erase(s.voices.begin(), s.voices.end() - chronicles::kKept);

    // Troubles that are over: their misleading voices can be explained now.
    for (Voice &v : s.voices) {
        if (v.resolved) continue;
        const Problem *p = v.problem >= 0 ? s.problem(v.problem) : nullptr;
        const bool over = v.problem >= 0 ? (!p || p->stage == ProblemStage::Over)
                                         : x.now - v.years >= chronicles::kResolveYears;
        if (over) {
            v.resolved = true;
            v.resolved_years = x.now;
        }
    }
    for (RecurringVoice &voice : s.recurring_voices)
        for (Voice &v : voice.history) {
            if (v.resolved) continue;
            const Problem *p = v.problem >= 0 ? s.problem(v.problem) : nullptr;
            if (v.problem >= 0 ? (!p || p->stage == ProblemStage::Over)
                               : x.now - v.years >= chronicles::kResolveYears) {
                v.resolved = true;
                v.resolved_years = x.now;
            }
        }
    // The voice of a trouble that just stopped time goes with it.
    if (s.interrupt.years == x.now && s.interrupt.problem >= 0 && s.interrupt.voice < 0)
        for (auto it = s.voices.rbegin(); it != s.voices.rend() && it->years == x.now; ++it)
            if (it->problem == s.interrupt.problem && !it->misleading) s.interrupt.voice = it->id;
}

}  // namespace detail

}  // namespace societas
