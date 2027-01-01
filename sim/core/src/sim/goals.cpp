// What an act is for (sim/modes.h, Aim; sim/play.h, goal_of): worked out before anything is paid
// for, shown in every preview, followed from the moment of the act, and judged by the same numbers.
#include <algorithm>
#include <cmath>
#include <map>

#include "societas/sim/play.h"
#include "society_internal.h"

namespace societas {

using namespace detail;

namespace {

std::string name_of(const Group &g) { return g.name.empty() ? g.place : g.name; }

double cell_km(const SocietyWorld &world) {
    return 1.0746 * std::sqrt(4.0 * kPi / world.grid().cell_count()) * world.radius_km();
}

// The group nearest a cell within `km` (its own cell or its footprint).
const Group *nearest_group(const Society &s, const SocietyWorld &world, int cell, double km) {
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
    for (const Group *g : groups_at(s, world, cells)) made += g->econ.last->made[static_cast<size_t>(good)];
    return made;
}

// Places within `km` of a cell that keep a living kind.
int keepers_near(const Society &s, const SocietyWorld &world, int cell, double km, int kind) {
    if (cell < 0 || kind < 0 || kind >= living::kWildKinds) return 0;
    const Vec3 at = world.grid().center(cell);
    int n = 0;
    for (const Group &g : s.groups)
        if ((g.tamed >> kind) & 1u && world.distance_km(at, world.grid().center(g.cell)) <= km) ++n;
    return n;
}

bool war_since(const Society &s, int32_t people, double years) {
    for (const Contact &c : s.contacts)
        if (c.war && c.war_since >= years && (c.a == people || c.b == people)) return true;
    return false;
}

std::string good_word(int good) { return good >= 0 && good < economy::kKinds ? economy::good_name(good) : "it"; }

// "9,139", and a goal, which is never rounded down to less than it asks.
std::string whole(double n) { return thousands(std::round(n)); }
std::string at_least(double n) { return thousands(std::ceil(n - 1e-6)); }

// The numbers a goal asks for: the goal sentences and the judgements both read these.
double harvest_goal(double harvest) { return modes::kHarvestGain * harvest; }
double people_goal(double people) { return modes::kGrowth * people; }

// A small share, with a decimal: "0.4%".
std::string short_pct(double share) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f%%", 100.0 * share);
    return text;
}

// "up 4.8%", "down 12%", "unchanged".
std::string change_words(double now, double before) {
    if (before <= 0.0) return now > 0.0 ? "none before" : "unchanged";
    const double c = 100.0 * (now / before - 1.0);
    if (std::fabs(c) < 0.05) return "unchanged";
    char text[32];
    std::snprintf(text, sizeof(text), std::fabs(c) < 10.0 ? "%.1f" : "%.0f", std::fabs(c));
    return std::string(c > 0.0 ? "up " : "down ") + text + "%";
}

// The goods carried over some districts in a full year.
double goods_through(const Society &s, const std::vector<int32_t> &cells) {
    double n = 0.0;
    for (const Route &r : s.routes)
        if (r.open && r.sent_last > 0.0 && runs_through(r.path, cells)) n += r.sent_last;
    return n;
}

// Cargoes that reached or left a place in the season just past.
int cargoes_of(const Society &s, int32_t group) {
    return static_cast<int>(std::count_if(s.routes.begin(), s.routes.end(), [&](const Route &r) {
        return r.open && (r.carried_bits & 1u) && (r.from == group || r.to == group);
    }));
}

double bridge_reach_km(const SocietyWorld &world) {
    return crossings::kBridgeReachCells * std::sqrt(4.0 * kPi / world.grid().cell_count()) * world.radius_km();
}

// The goods a year over the busiest crossing by raft or ferry near a place.
double busiest_crossing(const Society &s, SocietyWorld &world, int cell) {
    const CrossingServices services = services_of(s, world);
    std::map<int32_t, double> traffic;
    for (const Route &r : s.routes) {
        if (r.sent_last <= 0.0) continue;
        for (const RiverCrossing &c : world.crossings_along(r.path, r.modes, &services))
            if ((c.kind == CrossingKind::Raft || c.kind == CrossingKind::Ferry) && world.distance_km(cell, c.cell) <= bridge_reach_km(world))
                traffic[c.cell] += r.sent_last;
    }
    double most = 0.0;
    for (const auto &[c, goods] : traffic) most = std::max(most, goods);
    return most;
}

// --- Whether an act answers the trouble a place is in -------------------------------------------

// What an act does about trouble: the kinds it is meant for, and the people its food could feed.
struct Answer {
    uint32_t kinds = 0;  // 1 << ProblemKind
    double feeds = 0.0;
};
constexpr uint32_t meant_for(ProblemKind k) { return 1u << static_cast<int>(k); }

std::string trouble_line(const Society &s, SocietyWorld &world, const Group &g, const Answer &a) {
    if (group_trouble_stage(g) == ProblemStage::Over) return "";
    const Problem *open = s.problem(g.problem);
    if (!open || open->stage == ProblemStage::Over) return "";
    const std::string at = name_of(g);
    if (open->kind == ProblemKind::Crowding) {
        const double land = culture_land(world, g), gap = 1.05 * g.population - normal_food(world, g);
        std::string t = at + "'s trouble is crowding: its land feeds about " + whole(land) + " of its " + people_words(g.population) + ". ";
        if (a.feeds < 1.0) return t + "This adds no food there, so it will not answer that.";
        t += "This could feed about " + whole(a.feeds) + " more: ";
        return t + (a.feeds >= gap ? "enough to answer it, if they have the hands to work it." : "some help, but not enough to answer it.");
    }
    std::string t = at + "'s trouble is " + (open->kind == ProblemKind::Flood ? "a flood" : open->kind == ProblemKind::Cold ? "a cold year" : "a drought") + ". ";
    if (a.kinds & meant_for(open->kind)) return t + "This is meant to answer it.";
    if (a.feeds >= 1.0)
        return t + "This does not change the weather, but it could feed about " + whole(a.feeds) + " more in an ordinary year.";
    return t + "This will not answer it.";
}

// --- The goals ------------------------------------------------------------------------------------

std::string growth_goal(const Watch &w) {
    const std::string people = "its people grow from " + whole(w.people) + " to " + at_least(people_goal(w.people));
    if (w.harvest < 1.0) return people + " while they eat well (it brings in no harvest)";
    return "its harvest grows from " + whole(w.harvest) + " to " + at_least(harvest_goal(w.harvest)) + " a year, or " + people;
}

// A sentence that says what the game will look for, with the numbers as they stand and the numbers it asks.
// Nothing at all is on the books for a place's last whole year: it has not lived one yet.
bool uncounted(const Society &s, const Watch &w) {
    const Group *g = s.group(w.group);
    if (w.made >= 0.5 || !g) return false;
    for (const double made : g->econ.last->made)
        if (made > 0.0) return false;
    return true;
}

std::string goal_words(const Society &s, const Watch &w) {
    const std::string &at = w.place;
    switch (w.aim) {
        case Aim::Weather:
            return "When the weather and any harvest settle, " + at + " must gain at least " + pct(modes::kWeatherGain) +
                   " of a year's food compared with the same seasons without it. Food must rise overall, including downwind.";
        case Aim::Relief:
        case Aim::River:
            if (w.group < 0) return "Someone comes to live by it, and gains by it, within two years.";
            if (w.need)
                return "In two years " + at + " eats at least " + pct(modes::kCameThrough) + " of its need (" + pct(w.fed) +
                       " last year) and still has " + at_least(modes::kSteadyShare * w.people) + " of its " + people_words(w.people) + ".";
            return "Within two years at " + at + ", " + growth_goal(w) + ".";
        case Aim::Goods: {
            // This sentence stays in the watch as later harvests come in.
            const std::string start = uncounted(s, w) ? "No whole year has been counted there yet."
                                                     : "Starting output was " + whole(w.made) + " a year.";
            if (w.other == 1) {
                const std::string gain = modes::kGoodsGain * w.made > w.made + 1.0
                                             ? "at least " + pct(modes::kGoodsGain - 1.0)
                                             : "more than 1 unit";
                return "Within two years, annual " + good_word(w.target) + " output there rises by " + gain + ". " + start;
            }
            return "Within two years, the places there make at most " + whole(modes::kGoodsLoss * w.made) + " " + good_word(w.target) +
                   " a year and live on without it. " + start;
        }
        case Aim::Find: return "Someone finds the " + good_word(w.target) + " within fifteen years. No one knows of it now.";
        case Aim::Taken:
            return "Within fifteen years, one more place near " + at + " keeps the " + std::string(living::kind(w.target).name) + ". " +
                   (w.keepers == 0 ? "None does now." : counted(w.keepers, "place does", "places do") + " now.");
        case Aim::Trade:
            return "Within two years, trade at " + at + (w.other == 1 ? " rises from " : " falls from ") + whole(w.trade) + " to " +
                   at_least((w.other == 1 ? 1.0 + modes::kTradeChange : 1.0 - modes::kTradeChange) * w.trade) + " goods a year.";
        case Aim::Pass: {
            const std::string years = whole(static_cast<double>(w.span) / people::kSeasons) + " years";
            if (w.other == 1)
                return w.base < 1.0 ? "Within " + years + ", someone carries goods through it. No one does now."
                                    : "Within " + years + ", at least " + at_least(modes::kGoodsGain * w.base) +
                                          " goods a year pass through it. " + whole(w.base) + " do now.";
            return w.base < 1.0 ? "Within " + years + ", fewer goods pass through it. None do now, so there is nothing to stop."
                                : "Within " + years + ", at most " + whole(modes::kGoodsLoss * w.base) + " goods a year pass through it. " +
                                      whole(w.base) + " do now.";
        }
        case Aim::Fair:
            return "Next season, at least " + thousands(modes::kFairCargoes) + " cargoes reach or leave the fair at " + at + ". " +
                   counted(w.keepers, "cargo", "cargoes") + " did last season. If too few come, the Acumen is returned.";
        case Aim::Harm:
            return "Within two years, " + at + " has lost at least " + pct(1.0 - modes::kHarmLoss) + " of its " + people_words(w.people) +
                   (w.harvest < 1.0 ? "." : ", or of its harvest (" + whole(w.harvest) + " a year now).");
        case Aim::People:
            return "In two years " + at + " is fed, at peace and has at least " + at_least(modes::kSteadyShare * w.people) + " of its " +
                   people_words(w.people) + ", and has gained by one of these: trade of " + at_least(std::max(1.05 * w.trade, w.trade + 1.0)) +
                   " goods a year (" + whole(w.trade) + " now), " + at_least(1.03 * w.people) + " people, or a new practice in use (" +
                   thousands(w.practices) + " now)" +
                   (w.fed <= 0.95 ? ", or " + pct(w.fed + 0.05) + " of its need eaten (" + pct(w.fed) + " last year)." : ".");
        case Aim::Teach: {
            const std::string name = w.what.empty() ? "The child" : w.what;
            const std::string born = name + ", born today at " + at + ", ";
            if (w.other == Society::bridgewright)
                return born + "teaches from the age of 16, and a bridge is built within " + whole(w.reach_km) +
                       " km in the ten years after. " + (w.base < 1.0 ? "None stands there" : counted(w.base, "stands", "stand") + " there") + " now.";
            if (w.other == Society::pilot)
                return born + "teaches from the age of 16, and their people sail out of sight of land within ten years after.";
            return born + "teaches from the age of 16, and by 32 has brought " + (w.detail.empty() ? "the lesson" : w.detail) +
                   " to at least one community that does not have it. " +
                   (w.amount < 1.0 ? "None of their people's communities lacks it"
                                   : counted(w.amount, "of their people's communities lacks", "of their people's communities lack") + " it") +
                   " now.";
        }
        case Aim::Peace: return "The two peoples stay at peace for two years.";
        default: break;
    }
    (void)s;
    return at + " still stands in two years, with at least " + at_least(modes::kHoldShare * w.people) + " of its " + people_words(w.people) + ".";
}

// Fills a goal in from the world as it stands: whose it is, the numbers now, how long it has, and the words.
Watch finish(const Society &s, SocietyWorld &world, Watch w, const Answer &a, double now) {
    if (!world.ready() || w.cell < 0) return Watch{};
    w.season = s.season;
    w.years = now;
    switch (w.aim) {
        case Aim::Weather: break;  // the cast sets its own duration
        case Aim::Find:
        case Aim::Taken: w.span = modes::kFindSeasons; break;
        case Aim::Pass: w.span = modes::kPassSeasons; break;
        case Aim::Fair: w.span = 1; break;
        case Aim::Teach:
            w.span = (w.other == Society::bridgewright || w.other == Society::pilot ? 26 : 32) * people::kSeasons;
            break;
        default: w.span = modes::kHoldSeasons; break;
    }
    if (w.cells.empty()) w.cells.push_back(w.cell);
    const Group *g = s.group(w.group);
    if (!g) g = nearest_group(s, world, w.cell, 3.0 * cell_km(world));
    if (g) {
        w.group = g->id;
        w.people = g->population;
        w.place = name_of(*g);
        w.fed = g->ate_recent;
        w.harvest = g->last_harvest;
        w.trade = g->trade_avg;
        w.practices = practices_of(*g);
        w.need = in_want(*g);
        if (w.aim == Aim::Weather) {
            // The cast refreshes the outlook, so take the warning from before it.
            const auto stage = group_trouble_stage(*g);
            w.need = stage == ProblemStage::Warning || stage == ProblemStage::Crisis;
        }
        if (w.aim == Aim::River) w.base = culture_land(world, *g);
    } else {
        w.place = world.place_of(w.cell);
    }
    if (w.aim == Aim::Goods) {
        w.made = made_near(s, world, w.cells, w.target);
        if (groups_at(s, world, w.cells).empty()) w.caveat = "No one lives on or beside this land, so no one can use it yet.";
        else if (w.other == 1 && economy::is_food(w.target) && uncounted(s, w))
            w.caveat = "Counting starts from nothing, so meeting this goal will not show that the change added to their food.";
    }
    if (w.aim == Aim::Taken) w.keepers = keepers_near(s, world, w.cell, w.reach_km, w.target);
    if (!g && w.caveat.empty() && (w.aim == Aim::Relief || w.aim == Aim::River || w.aim == Aim::Weather))
        w.caveat = "No one lives near enough to gain by it yet.";
    w.goal = goal_words(s, w);
    if (g)
        if (const std::string t = trouble_line(s, world, *g, a); !t.empty()) w.caveat += (w.caveat.empty() ? "" : " ") + t;
    return w;
}

}  // namespace

namespace detail {

// The groups whose land some districts are part of: living on or beside them, or working them.
std::vector<const Group *> groups_at(const Society &s, const SocietyWorld &world, const std::vector<int32_t> &cells) {
    std::vector<int32_t> near = cells;
    const HexGrid &g = world.grid();
    for (const int32_t c : cells)
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) near.push_back(g.neighbor(e));
    std::sort(near.begin(), near.end());
    near.erase(std::unique(near.begin(), near.end()), near.end());
    const auto on = [&](int32_t c) { return std::binary_search(near.begin(), near.end(), c); };
    std::vector<const Group *> out;
    for (const Group &grp : s.groups)
        if (on(grp.cell) || std::any_of(grp.extent.begin(), grp.extent.end(), on)) out.push_back(&grp);
    return out;
}

const Group *community(const Society &s, const Watch &w) {
    if (const Group *g = s.group(w.group)) return g;
    if (w.cell >= 0)
        for (const Group &other : s.groups)
            if (other.cell == w.cell) return &other;
    return nullptr;
}

}  // namespace detail

int resource_good(ResourceKind kind, int good) {
    switch (kind) {
        case ResourceKind::Forest: return economy::kTimber;
        case ResourceKind::Salt: return economy::kSalt;
        case ResourceKind::Fish: return economy::kFish;
        case ResourceKind::Deposit:
        case ResourceKind::Stock: return good;
        case ResourceKind::Soil: return economy::kGrain;
        case ResourceKind::Game: return economy::kWild;
        case ResourceKind::Wild:
        case ResourceKind::Kept:
            if (living::is_fibre(good)) return economy::kFiber;
            return living::is_animal(good) ? economy::kLivestock : economy::kGrain;
    }
    return -1;
}

const char *verdict_words(const Watch &w) {
    const bool taking = (w.aim == Aim::Goods || w.aim == Aim::Pass || w.aim == Aim::Trade) && w.other == 0;
    switch (w.state) {
        case kMet: return w.aim == Aim::Harm ? "took hold" : "met its goal";
        case kNoChange: return w.aim == Aim::Harm ? "did not take hold" : "made no measurable change";
        case kFellShort: return taking ? "had an effect, but fell short of its goal" : "helped, but fell short of its goal";
        case kMissed: return "did not meet its goal";
        default: return "is still under way";
    }
}

Watch goal_of(const Society &s, SocietyWorld &world, const ToolPreview &plan, double now) {
    if (!plan.valid || !world.ready()) return {};
    Watch w;
    w.aim = Aim::Weather;
    const double elapsed = (now - s.season_start_years) / s.season_years;
    w.span = std::max(1, static_cast<int>(std::ceil(elapsed + tool_rules(plan.tool).years * people::kSeasons - 1e-9)));
    w.cell = world.grid().cell_at(plan.center);
    Answer a;
    switch (plan.tool) {
        case WeatherTool::Rain:
        case WeatherTool::Mist:
        case WeatherTool::Monsoon:
        case WeatherTool::WetDecade: a.kinds = meant_for(ProblemKind::Drought); break;
        case WeatherTool::ClearSkies:
        case WeatherTool::DryDecade: a.kinds = meant_for(ProblemKind::Flood); break;
        case WeatherTool::Thaw:
        case WeatherTool::WarmDecade: a.kinds = meant_for(ProblemKind::Cold); break;
        default: break;
    }
    return finish(s, world, std::move(w), a, now);
}

Watch goal_of(const Society &s, SocietyWorld &world, const RiverPlan &plan, double now) {
    if (!plan.valid || !world.ready()) return {};
    Watch w;
    w.aim = Aim::River;
    w.cell = plan.target;
    // Judged where it brings the most, if anywhere.
    Answer a;
    for (const RiverPlan::Effect &fx : plan.effects)
        if (fx.after - fx.before > a.feeds) {
            a.feeds = fx.after - fx.before;
            w.group = fx.group;
        }
    w.lasting = "The river now runs through " + world.place_of(plan.target) + ", and its old bed is dry.";
    return finish(s, world, std::move(w), a, now);
}

Watch goal_of(const Society &s, SocietyWorld &world, const ShapePlan &plan, double now) {
    if (!plan.valid || !world.ready()) return {};
    Watch w;
    w.aim = Aim::Relief;
    w.cell = plan.center;
    w.lasting = std::string("The ground at ") + plan.place + " stays " + (plan.raise ? "raised." : "lowered.");
    return finish(s, world, std::move(w), {}, now);
}

Watch goal_of(const Society &s, SocietyWorld &world, const EasePlan &plan, double now) {
    if (!plan.valid || !world.ready()) return {};
    Watch w;
    w.aim = Aim::Relief;
    w.cell = world.grid().cell_at(plan.at);
    return finish(s, world, std::move(w), {}, now);
}

Watch goal_of(const Society &s, SocietyWorld &world, const RevealPlan &plan, double now) {
    if (!plan.valid || !world.ready()) return {};
    Watch w;
    w.aim = Aim::Goods;
    w.target = economy::kSalt;
    w.other = 1;
    w.cell = plan.cell;
    w.lasting = "The salt there stays within reach.";
    return finish(s, world, std::move(w), {}, now);
}

Watch goal_of(const Society &s, SocietyWorld &world, const PowerPlan &plan, double now) {
    if (!plan.valid || !world.ready()) return {};
    Watch w;
    w.cell = plan.cell;
    Answer a;
    switch (plan.tool) {
        case powers::kPlagueTool:
        case powers::kBlightTool:
            w.aim = Aim::Harm;
            if (!plan.effects.empty()) w.group = plan.effects.front().group;
            break;
        case powers::kPassTool: {
            w.aim = Aim::Pass;
            w.other = plan.open ? 1 : 0;
            w.cells = plan.cells;
            w.base = goods_through(s, plan.cells);
            // The way it changes most, for the judgement if no one has carried anything by then.
            for (const PowerPlan::Effect &fx : plan.effects)
                if (fx.loses != plan.open) {
                    w.amount = fx.before < 0.0 || fx.after < 0.0 ? 80.0 : std::fabs(fx.before - fx.after);
                    const auto way = [](double d) { return d < 0.0 ? std::string("more than 80 days") : counted(d, "day"); };
                    w.detail = "the way between " + fx.place + " takes " + way(fx.after) + " where it took " + way(fx.before);
                    break;
                }
            w.lasting = plan.open ? "The pass stays open." : "The pass stays blocked.";
            if (plan.open && w.detail.empty() && w.base < 1.0)
                w.caveat = "This pass is far from anyone who would use it: no two places would find a shorter way yet. It stays open for "
                           "whoever comes later.";
            break;
        }
        case powers::kSpreadTool:
            w.aim = Aim::Taken;
            w.target = plan.kind;
            w.reach_km = living::kSpreadRadiusKm;
            w.lasting = std::string("The wild ") + living::kind(plan.kind).name + " grows there now.";
            break;
        default:  // a great spring
            w.aim = Aim::Relief;
            for (const PowerPlan::Effect &fx : plan.effects)
                if (fx.after - fx.before > a.feeds) {
                    a.feeds = fx.after - fx.before;
                    w.group = fx.group;
                }
            w.lasting = "The spring still flows.";
            break;
    }
    return finish(s, world, std::move(w), a, now);
}

Watch goal_of(const Society &s, SocietyWorld &world, const ResourcePlan &plan, double now) {
    if (!plan.valid || !world.ready()) return {};
    Watch w;
    w.cell = plan.cell;
    w.cells = plan.cells;
    w.other = plan.add ? 1 : 0;
    w.target = resource_good(plan.kind, plan.good);
    w.aim = Aim::Goods;
    Answer a;
    const LandYield &y = world.land(plan.cell);
    const auto local = groups_at(s, world, plan.cells);
    const Group *first = s.group(plan.group);
    const double alongside = first && first->way == Way::Foraging ? 1.0 : people::kGatherAlongside;
    switch (plan.kind) {
        case ResourceKind::Deposit:
            if (plan.add) w.aim = Aim::Find;
            w.lasting = plan.add ? "The " + good_word(plan.good) + " still lies there." : "The ore there is gone.";
            break;
        case ResourceKind::Stock:
            w.aim = Aim::People;  // what a village holds: does it leave them better off?
            w.group = plan.group;
            w.cells.clear();
            if (economy::is_food(plan.good)) a.feeds = plan.amount;
            break;
        case ResourceKind::Wild:
            if (plan.add) {
                w.aim = Aim::Taken;
                w.target = plan.good;
                w.reach_km = resources::kWildRadiusKm * (1 + plan.rings) + 100.0;
            }
            w.lasting = std::string("The wild ") + living::kind(plan.good).name + (plan.add ? " grows there now." : " is gone from there.");
            break;
        case ResourceKind::Soil: {
            // Richer soil shows in what they raise there: grain, or herds where no one sows.
            const auto of = [&](Way way) {
                return std::count_if(local.begin(), local.end(), [&](const Group *g) { return g->way == way; });
            };
            const bool sown = of(Way::Farming) > 0 && made_near(s, world, plan.cells, economy::kGrain) > 0.5;
            if (!sown && of(Way::Herding) > 0) w.target = economy::kLivestock;
            if (!local.empty() && !sown && plan.add)
                w.caveat = of(Way::Herding) > 0   ? "No one here grows grain: they herd, so what counts is their livestock."
                           : of(Way::Farming) > 0 ? "They farm here, but brought in no grain last year."
                                                  : "No one here grows grain or keeps herds, so richer soil helps no one until they do.";
            w.lasting = "The soil there stays " + plan.after + ".";
            const double now_x = world.source(plan.cell) ? world.source(plan.cell)->soil : 0.0;
            if (first && first->way == Way::Farming) a.feeds = y.farm() / std::max(0.1, 1.0 + now_x) * plan.amount;
            if (first && first->way == Way::Herding) a.feeds = y.herd / std::max(0.1, 1.0 + now_x) * plan.amount;
            break;
        }
        case ResourceKind::Fish: {
            w.lasting = "The waters there keep " + plan.after + ".";
            const double now_x = world.source(plan.cell) ? world.source(plan.cell)->fish : 0.0;
            a.feeds = alongside * y.forage_water / std::max(0.1, 1.0 + now_x) * plan.amount;
            break;
        }
        case ResourceKind::Game: {
            w.lasting = "Game there stays " + plan.after + ".";
            const double now_x = world.source(plan.cell) ? world.source(plan.cell)->game : 0.0;
            a.feeds = alongside * std::max(0.0, y.forage - y.forage_water) / std::max(0.1, 1.0 + now_x) * plan.amount;
            break;
        }
        case ResourceKind::Forest: w.lasting = "The land there is now " + plan.after + "."; break;
        case ResourceKind::Salt: w.lasting = plan.add ? "The salt pan is still there." : "The salt there is gone."; break;
        default: break;
    }
    if (w.group < 0) w.group = plan.group;
    return finish(s, world, std::move(w), a, now);
}

Watch goal_of_inspiration(const Society &s, SocietyWorld &world, int32_t group, int choice, double now) {
    if (!world.ready() || choice < 0 || choice >= Society::options) return {};
    const Group *g = s.group(group);
    if (!g) return {};
    Watch w;
    w.cell = g->cell;
    w.group = g->id;
    w.aim = Aim::People;
    if (choice == Society::TradeFair) {
        w.aim = Aim::Fair;
        w.keepers = cargoes_of(s, group);
    } else if (Society::is_birth(choice)) {
        w.aim = Aim::Teach;
        w.target = static_cast<int32_t>(s.lives.size());
        w.other = choice;
        w.what = Society::next_name(s.lives.size());
        w.detail = Society::calling_work(choice);
        const People *p = s.people_of(g->people);
        if (choice == Society::bridgewright) {
            w.reach_km = bridge_reach_km(world);
            w.base = static_cast<double>(std::count_if(s.bridges.begin(), s.bridges.end(), [&](const Bridge &b) {
                return world.distance_km(g->cell, b.cell) <= w.reach_km;
            }));
            const double most = busiest_crossing(s, world, g->cell), needs = 0.75 * crossings::kBridgeTrafficRaft;
            if (most < needs)
                w.caveat = (most < 0.5 ? "No goods cross a river by raft or ferry near here yet"
                                       : "The busiest crossing by raft or ferry near here carries " + whole(most) + " goods a year") +
                           std::string("; a bridge needs about ") + whole(needs) + " a year even with a bridgewright's help.";
        } else if (choice == Society::pilot) {
            if (p && p->sail_since >= 0.0) w.caveat = "Their people sail out of sight of land already, so there is nothing left to learn.";
        } else {
            const int practice = Society::calling_practice(choice);
            if (practice >= 0) {
                w.amount = static_cast<double>(std::count_if(s.groups.begin(), s.groups.end(), [&](const Group &o) {
                    return o.people == g->people && !o.culture.knows(practice);
                }));
                if (w.amount < 1.0) w.caveat = "All of their people know this already, so the lessons may reach no one new.";
            } else {
                w.amount = 1.0;
            }
        }
    }
    return finish(s, world, std::move(w), {}, now);
}

Watch goal_of_council(const Society &s, SocietyWorld &world, int32_t war_record, double now) {
    const int t = s.peace_council_target(war_record);
    if (t < 0 || !world.ready()) return {};
    const Contact &c = s.contacts[static_cast<size_t>(t)];
    Watch w;
    w.aim = Aim::Peace;
    w.target = c.a;
    w.other = c.b;
    w.group = c.group_a;
    if (const Group *g = s.group(c.group_a)) w.cell = g->cell;
    return finish(s, world, std::move(w), {}, now);
}

void follow_intervention(Society &s, int32_t record, Watch w) {
    const RecordEntry *e = s.entry(record);
    if (!e || !e->has_place || w.goal.empty()) return;
    w.record = record;
    w.what = e->title;
    w.state = kFollowed;
    // The oldest settled ones make room first, then the oldest followed.
    while (s.play.watches.size() >= modes::kMaxWatches) {
        auto old = std::find_if(s.play.watches.begin(), s.play.watches.end(), [](const Watch &v) { return v.state != kFollowed; });
        s.play.watches.erase(old != s.play.watches.end() ? old : s.play.watches.begin());
    }
    s.play.watches.push_back(std::move(w));
}

// --- The judgements -------------------------------------------------------------------------------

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

namespace detail {

int judge(Society &s, SocietyWorld &world, Watch &w) {
    const int64_t age = s.season - w.season;
    const bool due = age >= w.span;
    const Group *g = community(s, w);
    const std::string at = g ? name_of(*g) : w.place;
    const auto out = [&](int state, std::string text) {
        w.outcome = std::move(text);
        return state;
    };
    const std::string years = counted(std::max(1.0, std::round(static_cast<double>(age) / people::kSeasons)), "year");
    const std::string after = years + " after";
    // The goals that don't wait for a community, or can be met early.
    switch (w.aim) {
        case Aim::Weather: {
            double net = 0.0;
            bool found = false;
            for (const WeatherEvent &e : s.events) {
                if (e.record != w.record) continue;
                if (!e.settled) return kFollowed;
                found = true;
                net += (e.helped - e.harmed) * 12.0;
            }
            // In older saves the events may have faded while the watch was still waiting.
            if (!found)
                for (const WeatherTrace &t : s.weather_traces)
                    if (t.record == w.record)
                        for (const auto &c : t.changes) net += c.local + c.downwind;
            const Group *target = s.group(w.group);
            if (!target || target->population < modes::kHoldShare * w.people)
                return out(w.group < 0 ? kNoChange : kMissed, w.group < 0 ? "No community was in reach when you acted."
                           : w.place + " lost too many people before the weather settled.");
            const double part = w.credit / (std::max(1.0, w.people) * 12.0);
            const std::string comparison = "Against the same seasons without it, " + w.place;
            if (std::fabs(w.credit) < 1e-9) return out(kNoChange, comparison + " saw no change in food.");
            const std::string local = comparison + (part > 0 ? " gained " : " lost ") + short_pct(std::fabs(part)) +
                                      " of a year's food. ";
            if (part < 0) return out(kMissed, local);
            if (part < modes::kWeatherGain) return out(kFellShort, local + "They needed " + pct(modes::kWeatherGain) + ".");
            if (net <= 1e-9) return out(kMissed, local + "Losses elsewhere, including downwind, wiped out the gain.");
            return out(kMet, local + "Even counting losses downwind, there was more food overall.");
        }
        case Aim::Find:
            for (const Society::Find &f : s.finds)
                if (f.good == w.target && std::find(w.cells.begin(), w.cells.end(), f.cell) != w.cells.end())
                    return out(kMet, "The " + good_word(w.target) + " you laid at " + w.place + " was found, " + after + ".");
            return due ? out(kNoChange, "No one found the " + good_word(w.target) + " at " + w.place + " in fifteen years.") : 0;
        case Aim::Taken: {
            const int n = keepers_near(s, world, w.cell, w.reach_km, w.target);
            const std::string kind = living::kind(w.target).name;
            if (n > w.keepers)
                return out(kMet, counted(n, "place") + " near " + w.place + (n == 1 ? " keeps the " : " keep the ") + kind + " now (" +
                                     thousands(w.keepers) + " when you acted).");
            return due ? out(kNoChange, "No other place near " + w.place + " took up the " + kind + " in fifteen years.") : 0;
        }
        case Aim::Teach: {
            if (w.target < 0 || static_cast<size_t>(w.target) >= s.lives.size()) return out(kMissed, "They did not live to teach.");
            const GreatPerson &p = s.lives[static_cast<size_t>(w.target)];
            if (!s.group(p.group)) return out(kMissed, sentence(p.name) + "'s home at " + p.place + " is gone.");
            const int64_t old = p.age(s.season);
            if (old < 16) return 0;
            if (p.calling == Society::bridgewright) {
                const double taught_from = w.years + 16.0 * people::kSeasons * s.season_years;
                for (const Bridge &b : s.bridges)
                    if (b.years >= taught_from - 1e-6 && world.distance_km(p.cell, b.cell) <= bridge_reach_km(world))
                        return out(kMet, "A bridge was built near " + world.place_of(b.cell) + ", within reach of " + p.name + "'s teaching at " +
                                             at + ".");
                if (!due) return 0;
                return out(kNoChange, sentence(p.name) + " has taught at " + at + " for ten years, but no bridge was built within " +
                                          whole(bridge_reach_km(world)) + " km. The busiest crossing by raft or ferry there carries " +
                                          whole(busiest_crossing(s, world, p.cell)) + " goods a year; a bridge needs about " +
                                          whole(0.75 * crossings::kBridgeTrafficRaft) + ".");
            }
            if (p.calling == Society::pilot) {
                const People *folk = s.people_of(s.group(p.group)->people);
                if (folk && folk->sail_since >= w.years)
                    return out(kMet, sentence(p.name) + "'s people sail out of sight of land now, " + after + " the birth.");
                if (!due) return 0;
                return out(kNoChange, sentence(p.name) + " has taught for ten years, but " +
                                          (folk && folk->sail_since >= 0.0 ? "their people sailed already."
                                                                           : "their people do not sail out of sight of land yet. That takes a port "
                                                                             "with timber and fibre to spare."));
            }
            const std::string work = Society::calling_work(p.calling);
            if (p.taught > 0)
                return out(kMet, sentence(p.name) + " has brought " + work + " to " +
                                     (Society::calling_practice(p.calling) < 0 ? counted(p.taught, "gathering")
                                                                               : counted(p.taught, "community", "communities")) +
                                     " that did not have it, by the age of " + thousands(static_cast<double>(old)) + ".");
            return due ? out(kNoChange, sentence(p.name) + " has taught " + work + " at " + at +
                                            " and among their people, but every community the lessons reached had it already.")
                       : 0;
        }
        case Aim::Peace: {
            for (const Contact &c : s.contacts)
                if (c.a == w.target && c.b == w.other && c.war)
                    return out(kMissed, "War broke out between them again, " + after + " the council.");
            return due ? out(kMet, "The peace between them has held for two years.") : 0;
        }
        case Aim::Fair:
            // Counted as the fair gathers (acumen_projects.cpp).
            if (w.made < 0.0) return out(kMissed, "Too few cargoes reached the fair at " + at + ", so it did not gather. The Acumen was returned.");
            if (w.made > 0.0)
                return out(kMet, "The fair at " + at + " drew " + counted(w.made, "cargo", "cargoes") + ": " + mana_text(w.amount) +
                                     " units of goods came and went.");
            return due ? out(kNoChange, "The fair at " + at + " did not gather.") : 0;
        case Aim::Pass: {
            const double goods = goods_through(s, w.cells);
            if (w.other == 1) {
                if (w.base < 1.0) {
                    for (const Route &r : s.routes)
                        if (r.open && r.cargo_years > w.years && r.cargo_sent > 0.0 && runs_through(r.path, w.cells)) {
                            const Group *from = s.group(r.from), *to = s.group(r.to);
                            return out(kMet, sentence(good_word(r.good)) + " goes through it now" +
                                                 (from && to ? ", from " + name_of(*from) + " to " + name_of(*to) : "") + ", " + after + ".");
                        }
                } else if (goods >= modes::kGoodsGain * w.base) {
                    return out(kMet, whole(goods) + " goods a year pass through it, from " + whole(w.base) + " when you acted.");
                }
                if (!due) return 0;
                if (w.base >= 1.0 && goods > 1.01 * w.base)
                    return out(kFellShort, whole(goods) + " goods a year pass through it, from " + whole(w.base) + " when you acted (" +
                                               change_words(goods, w.base) + ", goal 10%).");
                if (w.amount >= 0.5)
                    return out(kFellShort, sentence(w.detail) + ", but " +
                                               (w.base < 1.0 ? "no one has carried goods through it in " + years + "."
                                                             : "no more goods pass through it than before."));
                return out(kNoChange, "No one has carried goods through it in " + years + ", and no two places have a shorter way by it.");
            }
            if (w.base >= 1.0 && age >= people::kSeasons && goods <= modes::kGoodsLoss * w.base)
                return out(kMet, whole(goods) + " goods a year pass there now, from " + whole(w.base) + " when you acted.");
            if (!due) return 0;
            if (w.base >= 1.0 && goods < 0.99 * w.base)
                return out(kFellShort, whole(goods) + " goods a year still pass there, from " + whole(w.base) + " when you acted (goal " +
                                           whole(modes::kGoodsLoss * w.base) + ").");
            return out(kNoChange, w.base < 1.0 ? "No one carried goods through it before, and no one does now."
                                               : "As many goods pass there as when you acted: " + whole(goods) + " a year.");
        }
        default:
            break;
    }
    if (!due) return 0;
    if (w.aim == Aim::Harm) {
        if (!g) return out(kMet, "No one lives at " + w.place + " now.");
        const bool hurt = (w.people > 0.0 && g->population <= modes::kHarmLoss * w.people) ||
                          (w.harvest > 0.0 && g->last_harvest <= modes::kHarmLoss * w.harvest);
        std::string t = sentence(at) + (hurt ? " has " : " shrugged it off: ") + people_words(g->population) + " now, " +
                        people_words(w.people) + " when you acted";
        if (w.harvest >= 1.0) t += "; its harvest is " + whole(g->last_harvest) + " a year, from " + whole(w.harvest);
        return out(hurt ? kMet : kNoChange, t + ".");
    }
    if (w.aim == Aim::Goods) {
        const double made = made_near(s, world, w.cells, w.target);
        const std::string k = good_word(w.target);
        const std::string amounts = whole(made) + " a year, from " + whole(w.made) + " when you acted";
        if (w.other == 1) {
            if (made >= modes::kGoodsGain * w.made && made > w.made + 1.0)
                return out(kMet, "The places there make more " + k + ": " + amounts + ".");
            const bool same = std::round(made) == std::round(w.made) || (w.made > 0.0 && std::fabs(made / w.made - 1.0) < 0.005);
            return out(same ? kNoChange : made > w.made ? kFellShort : kMissed, modes::short_of_goal(k, made, w.made));
        }
        if (w.made <= 1.0) return out(kNoChange, "No one there made " + k + ", so taking it changed nothing for anyone.");
        if (!g) return out(kMissed, "They make " + amounts + ", but no one lives at " + w.place + " now.");
        if (g->population < modes::kHoldShare * w.people)
            return out(kMissed, sentence(at) + " did not live on without it: " + people_words(g->population) + " are left of " + people_words(w.people) + ".");
        if (made <= modes::kGoodsLoss * w.made)
            return out(kMet, "They make less " + k + " there (" + amounts + "), and " + at + " lives on: " + people_words(g->population) +
                                 " (" + people_words(w.people) + " when you acted).");
        if (made < 0.995 * w.made)
            return out(kFellShort, "They make less " + k + " there, but not a quarter less: " + amounts + ".");
        return out(kNoChange, "They make as much " + k + " there as before: " + amounts + ".");
    }
    if (!g)
        return w.group < 0 ? out(kNoChange, "No one lived near enough to gain by it, and no one has come since.")
                           : out(kMissed, "No one lives at " + w.place + " two years on.");
    const double share = w.people > 0.0 ? g->population / w.people : 1.0;
    const std::string then = " (" + people_words(w.people) + " when you acted)";
    if (share < modes::kHoldShare)
        return out(kMissed, sentence(at) + " shrank to " + people_words(g->population) + " from " + people_words(w.people) + " within two years.");
    switch (w.aim) {
        case Aim::Relief:
        case Aim::River: {
            const std::string harvest = w.harvest < 1.0 && g->last_harvest < 1.0
                                            ? std::string("It brings in no harvest")
                                            : "Harvest: " + whole(g->last_harvest) + " a year, from " + whole(w.harvest) + " (" +
                                                  change_words(g->last_harvest, w.harvest) + ", goal 15%)";
            const std::string people = "People: " + whole(g->population) + ", from " + whole(w.people) + " (" +
                                       change_words(g->population, w.people) + ", goal 6%)";
            std::string water;
            bool wetter = false;
            if (w.aim == Aim::River) {
                const double land = culture_land(world, *g);
                wetter = land > 1.01 * w.base;
                water = "Water: " + at + "'s land can feed " + whole(land) + " now, from " + whole(w.base) + ". ";
            }
            if (w.need) {
                const std::string ate = "they ate " + pct(g->ate_recent) + " of their need last year (" + pct(w.fed) + " when you acted, goal " +
                                        pct(modes::kCameThrough) + "), and number " + people_words(g->population) + then + ".";
                if (share < modes::kSteadyShare) return out(kMissed, water + sentence(at) + " lost people all the same: " + ate);
                if (g->ate_recent >= modes::kCameThrough) return out(kMet, water + sentence(at) + " came through its lean time: " + ate);
                if (g->ate_recent >= w.fed + 0.01) return out(kFellShort, water + sentence(at) + " eats better, but still goes short: " + ate);
                return out(wetter ? kFellShort : kMissed, water + sentence(at) + " went hungry all the same: " + ate);
            }
            const double grew = w.harvest > 0.0 ? g->last_harvest / w.harvest : 1.0;
            const std::string told = water + (w.aim == Aim::River ? "" : sentence(at) + ". ") + harvest + ". " + people + ".";
            if (grew >= modes::kHarvestGain || (share >= modes::kGrowth && g->ate_recent >= 0.9)) return out(kMet, told);
            if (share >= modes::kGrowth)
                return out(kFellShort, told + " They grew, but ate only " + pct(g->ate_recent) + " of their need last year.");
            if (grew >= 1.01 || share >= 1.01) return out(kFellShort, told);
            if (wetter) return out(kFellShort, told + " It has not yet improved harvests.");
            return out(grew <= 0.99 || share <= 0.99 ? kMissed : kNoChange, told);
        }
        case Aim::Trade: {
            const bool opened = w.other == 1;
            const double want = (opened ? 1.0 + modes::kTradeChange : 1.0 - modes::kTradeChange) * w.trade;
            const bool moved = opened ? g->trade_avg >= want && g->trade_avg > w.trade + 1.0 : g->trade_avg <= want && w.trade > 1.0;
            const bool same = std::fabs(g->trade_avg - w.trade) <= std::max(0.5, 0.01 * w.trade);
            const bool right = (g->trade_avg > w.trade) == opened;
            return out(moved ? kMet : same ? kNoChange : right ? kFellShort : kMissed,
                       "Trade at " + at + ": " + whole(g->trade_avg) + " goods a year, from " + whole(w.trade) + " (" +
                           change_words(g->trade_avg, w.trade) + ", goal 10%).");
        }
        case Aim::People: {
            if (share < modes::kSteadyShare || g->ate_recent < 0.9)
                return out(kMissed, sentence(at) + " did not stay steady: they ate " + pct(g->ate_recent) + " of their need, and number " +
                                        people_words(g->population) + then + ".");
            if (war_since(s, g->people, w.years)) return out(kMissed, sentence(at) + "'s people went to war since.");
            std::string gain;
            if (g->trade_avg >= 1.05 * w.trade && g->trade_avg > w.trade + 1.0)
                gain = "its trade grew to " + whole(g->trade_avg) + " goods a year, from " + whole(w.trade);
            else if (practices_of(*g) > w.practices)
                gain = "it took up a new practice";
            else if (share >= 1.03)
                gain = "it grew to " + people_words(g->population) + " from " + people_words(w.people);
            else if (g->ate_recent >= w.fed + 0.05)
                gain = "it eats better (" + pct(g->ate_recent) + " of its need, from " + pct(w.fed) + ")";
            if (!gain.empty()) return out(kMet, sentence(at) + " is steady, and " + gain + ".");
            const std::string now_words = "trade of " + whole(g->trade_avg) + " goods a year (" + change_words(g->trade_avg, w.trade) + "), " +
                                          people_words(g->population) + " (" + change_words(g->population, w.people) + ") and no new practice";
            const bool some = share >= 1.01 || (g->trade_avg > 1.01 * w.trade && g->trade_avg > w.trade + 0.5);
            return out(some ? kFellShort : kNoChange, sentence(at) + " is steady, " + (some ? "but gained too little to count: " : "but gained nothing that shows: ") +
                                                          now_words + ".");
        }
        default:
            return out(kMet, sentence(at) + " still stands two years on: " + people_words(g->population) + then + ".");
    }
}

}  // namespace detail

}  // namespace societas
