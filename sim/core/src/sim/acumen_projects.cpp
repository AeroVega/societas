#include "society_internal.h"

#include <algorithm>

namespace societas {
namespace {

bool permanent(int kind) {
    return (kind >= Society::CensusRoll && kind <= Society::Seismograph) || kind == Society::SettlementAtlas;
}

bool trading(const Contact &contact, double now) {
    return contact.current && !contact.war && now - contact.last_trade_years < peoples::kTradeYears &&
           now - contact.last_raid_years >= peoples::kRaidYears;
}

constexpr int truce_seasons = 16;
constexpr double station_reach_km = 400.0;

}  // namespace

const char *Society::project_name(int kind) {
    switch (kind) {
    case HarvestFeast: return "Harvest feast";
    case MarketTruce: return "Market truce";
    case TradeFair: return "Trade fair";
    case CensusRoll: return "Census roll";
    case RiverWatcher: return "River watcher";
    case LongerForecast: return "Longer forecast";
    case Seismograph: return "Seismograph";
    case FloodStair: return "Flood stair";
    case StoneCircle: return "Stone circle of seasons";
    case Beacon: return "Beacon on the point";
    case BridgeNames: return "Bridge of names";
    case SharedGrainHouse: return "The house of shared grain";
    case Pilgrimage: return "Pilgrimage";
    case MarriageAlliance: return "Alliance by marriage";
    case SeedFleet: return "Seed fleet";
    case WaterCouncil: return "Joint water council";
    case CommonHarbour: return "Common harbour";
    case TideCharts: return "Return of the tide charts";
    case RefugeCompact: return "Refuge compact";
    case OrchardKeeper: return "Orchard keeper";
    case KeeperOfWeights: return "Keeper of weights";
    case NamesOfDead: return "Names of the dead";
    case SeedExchange: return "Seed exchange";
    case SacredGrove: return "Sacred grove";
    case SpringInspection: return "Spring inspection";
    case BridgeAid: return "Mutual aid at the bridge";
    case SettlementAtlas: return "Settlement atlas";
    default: return "";
    }
}

const Society::AcumenProject *Society::project(int kind) const {
    const auto it = std::find_if(projects.begin(), projects.end(), [kind](const auto &p) { return kind == p.kind; });
    return it == projects.end() ? nullptr : &*it;
}

bool Society::market_truce(int32_t a, int32_t b) const {
    if (a > b) std::swap(a, b);
    return std::any_of(projects.begin(), projects.end(), [&](const AcumenProject &p) {
        return p.kind == MarketTruce && p.a == a && p.b == b && season - p.started < truce_seasons;
    });
}

Society::ProjectPlan Society::plan_project(int32_t id, int kind) const {
    if (kind < HarvestFeast || kind >= options || projects.size() >= 256) return {};
    if (kind >= OrchardKeeper && kind != SettlementAtlas) return plan_craft(id, kind);
    if (kind >= FloodStair && kind < OrchardKeeper) return plan_work(id, kind);
    if (permanent(kind)) {
        if (project(kind)) return {false, -1, -1, "Already acquired."};
        if (kind == SettlementAtlas) return {!groups.empty(), -1, -1, "Survey the known land next season and keep it for comparison."};
        if (kind == Seismograph) {
            const auto *host = group(id);
            return {host && !host->survival.mobile(), host ? host->cell : -1, -1,
                    "Set up a station at a settled community to monitor ground signs within 400 km."};
        }
        if (kind == RiverWatcher)
            return {gauge_active && gauge_improved, gauge_cell, -1, "Requires a river gauge that has learned from high water."};
        if (kind == LongerForecast)
            return {flame.active() && flame.elapsed >= Flame::horizon && flame.branches.size() >= 2, -1, -1,
                    "Requires two homes and at least eight observed seasons in Carry the Flame."};
        return {!groups.empty(), -1, -1, "Count every living community now and at each harvest."};
    }
    const auto *host = group(id);
    if (!host || host->population <= 0.0 || host->survival.mobile())
        return {false, -1, -1, "Choose a settled community."};
    for (const auto &p : projects)
        if (p.kind == kind && p.site == id)
            return {false, -1, -1, kind == TradeFair && p.reading == 0 ? "You have called one here: it gathers next season."
                                                                       : "This town has held one within the last year."};
    if (kind == HarvestFeast) {
        const double grain = host->population / 48.0;
        const bool ready = host->rank >= static_cast<int>(SettlementLevel::Town) &&
                           season_of_year() == (people::kHarvestSeason + 1) % people::kSeasons &&
                           host->hunger <= 0.05 && host->econ.stock[economy::kGrain] >= grain &&
                           host->stores - grain >= host->population * 0.75;
        return {ready, -1, -1, "Choose a town just after harvest with a week's grain to spare and nine months in reserve."};
    }
    if (kind == MarketTruce) {
        for (const auto &c : contacts) {
            if (c.group_a != id && c.group_b != id) continue;
            if (trading(c, season_start_years) && !market_truce(c.a, c.b)) {
                const auto *other = group(c.group_a == id ? c.group_b : c.group_a);
                if (other) return {true, c.a, c.b, "Convene a four-year truce with the traders at " + detail::town(*other) + "."};
            }
        }
        return {false, -1, -1, "Requires peaceful trade with another people at this market."};
    }
    int cargoes = 0;
    for (const auto &r : routes) {
        if (!r.open || !(r.carried_bits & 1u) || (r.from != id && r.to != id)) continue;
        if (++cargoes >= 2) return {true, -1, -1, "Invite this town's traders to gather next season."};
    }
    return {false, -1, -1, "Requires at least two working cargo routes this season."};
}

void Society::survey_districts() {
    census.clear();
    census.reserve(groups.size());
    for (const auto &g : groups)
        census.push_back({g.id, g.cell, g.population, g.population > 0.0 ? g.stores / g.population : 0.0,
                          g.name.empty() ? g.place : g.name});
    census_season = season;
}

void Society::begin_project(int32_t id, int kind, const HexGrid &grid, double now) {
    const auto plan = plan_project(id, kind);
    if (!plan.ready || !can_pay_acumen(cost(kind))) return;
    pay_acumen(cost(kind));
    Group *host = permanent(kind) ? nullptr : group(id);
    RecordEntry e;
    e.kind = RecordKind::Intervention;
    e.years = now;
    e.title = project_name(kind);
    e.text = plan.text;
    e.cause = free_play() ? "Your choice (free in Sandbox)." : "You spent " + std::to_string(cost(kind)) + " Acumen.";
    if (host) {
        e.has_place = true;
        e.place = grid.center(host->cell);
        e.people = host->people;
    }
    if (kind == HarvestFeast) {
        const double used = host->population / 48.0;
        double &grain = host->econ.stock[economy::kGrain];
        auto &imports = host->econ.flow.write().imported_stock[economy::kGrain];
        imports *= (grain - used) / grain;
        grain -= used;
        host->stores -= used;
        host->econ.year.write().used[economy::kGrain] += used;
        for (auto &contact : contacts)
            if ((contact.group_a == id || contact.group_b == id) && trading(contact, now))
                contact.culture.familiar = std::min(1.0, contact.culture.familiar + 0.04);
        e.text = "The feast at " + detail::town_in(*host) + " used " + detail::mana_text(used * 12.0) +
                 " person-months of grain. The town kept " + detail::months_words(host->stores / host->population) +
                 " in store.";
    } else if (kind == CensusRoll) {
        survey_districts();
        e.text = "The first census counts " + counted(static_cast<double>(census.size()), "community", "communities") + ". See the latest totals in the ledger.";
    } else if (kind == RiverWatcher) {
        e.has_place = true;
        e.place = grid.center(plan.a);
        e.text = "The gauge will report severe flow and the inhabited districts further down this river.";
    } else if (kind == Seismograph) {
        e.has_place = true;
        e.place = grid.center(plan.a);
        e.text = "The station begins observing faults and volcanoes within 400 km.";
    }
    projects.push_back({kind, host ? id : -1, plan.a, plan.b, add(e).id, season, 0});
}

void Society::season_projects(SocietyWorld &world, double now, bool harvest, Species *species) {
    if (projects.empty()) return;
    if (harvest && project(CensusRoll)) survey_districts();
    auto log = [&](const AcumenProject &p, std::string title, std::string text, int cell) {
        RecordEntry e;
        e.kind = RecordKind::Milestone;
        e.years = now;
        e.title = std::move(title);
        e.text = std::move(text);
        e.cause_record = p.record;
        e.has_place = cell >= 0;
        if (e.has_place) e.place = world.grid().center(cell);
        add(e);
    };
    projects.erase(std::remove_if(projects.begin(), projects.end(), [&](AcumenProject &p) {
        if (p.kind >= OrchardKeeper) return season_craft(p, world, now, harvest, species);
        if (p.kind >= FloodStair) return season_work(p, world, now, harvest, species);
        const auto age = season - p.started;
        const Group *host = group(p.site);
        if (p.kind == HarvestFeast) return age >= people::kSeasons;
        if (p.kind == MarketTruce) {
            const auto it = std::find_if(contacts.begin(), contacts.end(), [&](const auto &c) { return c.a == p.a && c.b == p.b; });
            const bool broken = it == contacts.end() || !it->current || it->war;
            if (!broken && it->season_ab + it->season_ba > 0.0) ++p.reading;
            if (!broken && age < truce_seasons) return false;
            log(p, broken ? "The market truce ends early" : "The market truce expires",
                counted(p.reading, "season") + " saw food reach one side of the market from the other.", host ? host->cell : -1);
            return true;
        }
        if (p.kind == TradeFair && p.reading == 0 && age >= 1) {
            int cargoes = 0;
            double delivered = 0.0;
            for (const auto &r : routes) {
                if (r.cargo_years != now || (r.from != p.site && r.to != p.site)) continue;
                ++cargoes;
                delivered += r.cargo_arrived;
            }
            for (Watch &w : play.watches)  // what the fair is judged by (goals.cpp)
                if (w.record == p.record && w.aim == Aim::Fair) {
                    w.made = cargoes >= modes::kFairCargoes && host ? cargoes : -1.0;
                    w.amount = delivered;
                }
            if (cargoes >= modes::kFairCargoes && host) {
                for (const auto &r : routes) {
                    if (r.cargo_years != now || (r.from != p.site && r.to != p.site)) continue;
                    challenges.witness_event(challenges::Board::Fair, p.site, host->cell, world,
                                             r.from == p.site ? r.to : r.from);
                }
                for (auto &c : contacts)
                    if ((c.group_a == p.site || c.group_b == p.site) && trading(c, now))
                        c.culture.familiar = std::min(1.0, c.culture.familiar + 0.08);
                log(p, "The trade fair gathers", std::to_string(cargoes) + " cargoes brought " +
                    detail::mana_text(delivered) + " units of goods to and from " + detail::town_in(*host) + ".", host->cell);
            } else {
                // A season without enough real cargo never turns into a paid fair.
                acumen = std::min(100000000, acumen + cost(TradeFair));
                log(p, "The trade fair could not gather", "Too few cargoes reached the town's routes. The Acumen was returned.",
                    host ? host->cell : -1);
            }
            p.reading = 1;
        }
        if (p.kind == TradeFair) return age >= people::kSeasons;
        if (p.kind == RiverWatcher) {
            const auto &d = world.drainage();
            const int reading = d.river(p.a) ? (gauge_last_flow > 1.5 ? 1 : gauge_last_flow < 0.55 ? -1 : 0) : 0;
            if (reading != 0 && reading != p.reading) {
                std::vector<int32_t> cells;
                for (int c = d.receiver[p.a]; c >= 0 && d.river(c); c = d.receiver[c]) cells.push_back(c);
                std::sort(cells.begin(), cells.end());
                int districts = 0;
                for (const auto &g : groups) if (std::binary_search(cells.begin(), cells.end(), g.cell)) ++districts;
                log(p, reading > 0 ? "River watcher reports high water" : "River watcher reports low water",
                    counted(districts, "occupied district lies", "occupied districts lie") + " downstream on the measured reach.", p.a);
            }
            p.reading = reading;
        }
        if (p.kind == Seismograph) {
            int32_t reading = 0;
            std::string names;
            for (const auto &site : ground_sights(*this, world, now, known_km + station_reach_km)) {
                if (!site.stirring || world.distance_km(p.a, world.grid().cell_at(site.at)) > station_reach_km) continue;
                if (!names.empty()) names += ", ";
                names += site.name;
                ++reading;
            }
            if (reading > 0 && reading != p.reading)
                log(p, "The seismograph records unrest", "Signs are showing at " + names + ".", p.a);
            p.reading = reading;
        }
        return false;
    }), projects.end());
}

void Society::save_projects(ByteWriter &w) const {
    w.put<uint32_t>(static_cast<uint32_t>(projects.size()));
    for (const auto &p : projects) {
        w.put(p.kind); w.put(p.site); w.put(p.a); w.put(p.b); w.put(p.record); w.put(p.started); w.put(p.reading);
    }
    w.put(census_season);
    w.put<uint32_t>(static_cast<uint32_t>(census.size()));
    for (const auto &d : census) {
        w.put(d.id); w.put(d.cell); w.put(d.population); w.put(d.reserves); w.put_string(d.name);
    }
}

bool Society::load_projects(ByteReader &r, int cells, bool before_people) {
    uint32_t n = 0;
    if (!r.get(n) || n > 256 || (before_people && n != 0)) return false;
    for (uint32_t i = 0; i < n; ++i) {
        AcumenProject p;
        if (!r.get(p.kind) || p.kind < HarvestFeast || p.kind >= options || !r.get(p.site) ||
            !r.get(p.a) || !r.get(p.b) || !r.get(p.record) || p.record < 0 || p.record >= next_record ||
            !r.get(p.started) || p.started < 0 || p.started > season || !r.get(p.reading) || p.reading < -1 ||
            p.reading > (p.kind >= FloodStair ? 10000 : p.kind == Seismograph ? cells : truce_seasons)) return false;
        if (permanent(p.kind) ? (p.site != -1 || project(p.kind)) : (p.site < 0 || p.site >= next_group)) return false;
        if (p.kind == MarketTruce && (p.a < 0 || p.b <= p.a || p.b >= next_people)) return false;
        if ((p.kind == RiverWatcher || p.kind == Seismograph) && (p.a < 0 || p.a >= cells)) return false;
        if (landmark_kind(p.kind) ? (p.a < 0 || p.a >= cells || p.reading < 0 || p.reading > 2)
                                 : (p.kind >= Pilgrimage && p.kind <= RefugeCompact &&
                                    (p.a < 0 || p.a >= next_group || p.b < 0 || p.b >= cells))) return false;
        if (p.kind == NamesOfDead && (p.b < 0 || p.b >= next_record)) return false;
        if ((p.kind == KeeperOfWeights || p.kind == SeedExchange || p.kind == BridgeAid) &&
            (p.a < 0 || p.a >= next_group || p.b < 0 || p.b >= cells)) return false;
        projects.push_back(p);
    }
    if (!r.get(census_season) || census_season < -1 || census_season > season ||
        !r.get(n) || n > static_cast<uint32_t>(cells) || (census_season == -1 && n != 0) ||
        (census_season >= 0 && !project(CensusRoll))) return false;
    census.resize(n);
    int previous = -1;
    for (auto &d : census) {
        if (!r.get(d.id) || d.id <= previous || d.id >= next_group || !r.get(d.cell) || d.cell < 0 || d.cell >= cells ||
            !detail::get_finite(r, d.population) || d.population < 0.0 ||
            !detail::get_finite(r, d.reserves) || d.reserves < 0.0 || !r.get_string(d.name, 4096)) return false;
        previous = d.id;
    }
    return true;
}

}  // namespace societas
