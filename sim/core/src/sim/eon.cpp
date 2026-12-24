#include "societas/sim/eon.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <queue>
#include <utility>

#include "societas/planet/planet.h"
#include "societas/sim/ages.h"
#include "societas/sim/fate.h"
#include "societas/sim/hardships.h"
#include "societas/sim/life.h"
#include "societas/sim/simulation.h"
#include "societas/sim/start.h"
#include "societas/util/rng.h"

namespace societas {

namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();

std::string fmt(const char *format, double v) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), format, v);
    return buf;
}

void put_vec(ByteWriter &w, const Vec3 &v) {
    w.put(v.x);
    w.put(v.y);
    w.put(v.z);
}

bool get_vec(ByteReader &r, Vec3 &v) {
    return r.get(v.x) && r.get(v.y) && r.get(v.z) && std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

// A seeded factor between 0.9 and 1.1 for one thing (a cell, an interval).
double jitter(uint64_t seed, uint64_t what) {
    uint64_t s = hash64(seed ^ (what * 0xA24BAED4963EE407ull));
    return 0.9 + 0.2 * (static_cast<double>(splitmix64(s) >> 11) * (1.0 / 9007199254740992.0));
}

// What the world offers, per climate (coarse) cell.
struct WorldFacts {
    const HexGrid *grid = nullptr;
    double radius_km = constants::kEarthRadiusKm;
    std::vector<uint8_t> land;      // land share at least a half
    std::vector<uint8_t> coastal;   // land with a sea neighbour
    std::vector<uint8_t> ice;       // an ice sheet (annual mean below -10 C)
    std::vector<float> temp_c;      // annual mean of the surface the cell is
    std::vector<float> rain_mm;     // annual
    std::vector<float> food;        // 0 to 1
    std::vector<double> sea_km;     // distance to the nearest sea cell
    std::vector<int> landmass;      // component id of land cells, -1 at sea
    std::vector<double> landmass_area;  // steradians per component
    double land_area = 0.0;         // steradians
    int big_landmasses = 0;         // components with at least 2% of the land
    double shelf_share = 0.0;       // sea under kShelfDepthM, of all sea (fine grid)
    double peak_m = 0.0;            // highest land above the sea
    double fertile_share = 0.0;     // land with food >= 0.3, of all land (by area)
    double desert_share = 0.0;      // land with food < 0.1
};

// Shortest paths over the coarse grid from seeds (cell, starting cost) with a
// cost for stepping into each cell per km.
std::vector<double> shortest(const HexGrid &g, const std::vector<std::pair<int, double>> &seeds, double radius_km,
                             const std::function<double(int)> &cost_per_km) {
    std::vector<double> best(g.cell_count(), kInf);
    using Item = std::pair<double, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    for (const auto &s : seeds) {
        if (s.second < best[s.first]) {
            best[s.first] = s.second;
            open.push({s.second, s.first});
        }
    }
    while (!open.empty()) {
        const auto [d, c] = open.top();
        open.pop();
        if (d > best[c]) continue;
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
            const int n = g.neighbor(e);
            const double per_km = cost_per_km(n);
            if (!std::isfinite(per_km)) continue;
            const double nd = d + g.neighbor_distance(e) * radius_km * per_km;
            if (nd < best[n]) {
                best[n] = nd;
                open.push({nd, n});
            }
        }
    }
    return best;
}

WorldFacts gather_facts(const Simulation &sim) {
    WorldFacts f;
    const Climate &cl = sim.climate();
    const HexGrid &g = cl.coarse();
    const int n = g.cell_count();
    f.grid = &g;
    f.radius_km = sim.params().radius_km;
    f.land.assign(n, 0);
    f.coastal.assign(n, 0);
    f.ice.assign(n, 0);
    f.temp_c.assign(n, 0.0f);
    f.rain_mm.assign(n, 0.0f);
    f.food.assign(n, 0.0f);
    const auto &share = cl.land_share();
    const auto &tl = cl.annual_land_temperature();
    const auto &to = cl.annual_ocean_temperature();
    const auto &pr = cl.annual_precipitation();
    const auto extremes = std::minmax_element(share.begin(), share.end());
    // An isolated islet or inland sea can be smaller than one climate
    // district. Keep one representative district for the film in that case.
    const int island = *extremes.second > 0.0f && *extremes.second < 0.5f
                           ? static_cast<int>(extremes.second - share.begin()) : -1;
    const int inland_sea = *extremes.first >= 0.5f && *extremes.first < 1.0f
                               ? static_cast<int>(extremes.first - share.begin()) : -1;
    for (int c = 0; c < n; ++c) {
        f.land[c] = (share[c] >= 0.5f || c == island) && c != inland_sea;
        f.temp_c[c] = f.land[c] ? tl[c] : to[c];
        f.rain_mm[c] = static_cast<float>(pr[c] * constants::kDaysPerYear);
        f.ice[c] = f.land[c] && tl[c] < -10.0f ? 1 : 0;
        f.food[c] = f.land[c] && !f.ice[c] ? static_cast<float>(food_index(f.temp_c[c], f.rain_mm[c])) : 0.0f;
    }
    std::vector<std::pair<int, double>> seas;
    for (int c = 0; c < n; ++c) {
        if (!f.land[c]) {
            seas.push_back({c, 0.0});
            continue;
        }
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e)
            if (!f.land[g.neighbor(e)]) f.coastal[c] = 1;
    }
    f.sea_km = shortest(g, seas, f.radius_km, [](int) { return 1.0; });

    // Landmasses: connected land cells.
    f.landmass.assign(n, -1);
    for (int c = 0; c < n; ++c) {
        if (!f.land[c] || f.landmass[c] >= 0) continue;
        const int id = static_cast<int>(f.landmass_area.size());
        double area = 0.0;
        std::vector<int> stack{c};
        f.landmass[c] = id;
        while (!stack.empty()) {
            const int k = stack.back();
            stack.pop_back();
            area += g.area(k);
            for (int e = g.neighbor_begin(k); e < g.neighbor_end(k); ++e) {
                const int m = g.neighbor(e);
                if (f.land[m] && f.landmass[m] < 0) {
                    f.landmass[m] = id;
                    stack.push_back(m);
                }
            }
        }
        f.landmass_area.push_back(area);
        f.land_area += area;
    }
    for (double a : f.landmass_area)
        if (a >= 0.02 * f.land_area) ++f.big_landmasses;
    double fertile = 0.0, desert = 0.0;
    for (int c = 0; c < n; ++c) {
        if (!f.land[c]) continue;
        if (f.food[c] >= 0.3f) fertile += g.area(c);
        if (f.food[c] < 0.1f) desert += g.area(c);
    }
    f.fertile_share = f.land_area > 0.0 ? fertile / f.land_area : 0.0;
    f.desert_share = f.land_area > 0.0 ? desert / f.land_area : 0.0;

    // Shelf and peak on the fine grid.
    const auto &elev = sim.elevation();
    const double sea = sim.params().ocean_level_m;
    const HexGrid &fine = sim.grid();
    double shelf = 0.0, ocean = 0.0, peak = -1e9;
    for (int c = 0; c < fine.cell_count(); ++c) {
        const double h = elev[c];
        if (h <= sea) {
            ocean += fine.area(c);
            if (h > sea - eon::kShelfDepthM) shelf += fine.area(c);
        } else {
            peak = std::max(peak, h - sea);
        }
    }
    f.shelf_share = ocean > 0.0 ? shelf / ocean : 0.0;
    f.peak_m = std::max(0.0, peak);
    return f;
}

double steadiness(const Simulation &sim) { return moon_steadiness(sim.fate().moon_mass); }

Vec3 coarse_center(const Simulation &sim, int c) { return sim.climate().coarse().center(c); }

// The land fine cell nearest to a coarse cell's centre (the cell itself if
// it is land).
int land_cell_near(const Simulation &sim, int coarse) {
    const GridMapping &m = sim.climate().mapping();
    const auto &elev = sim.elevation();
    const double sea = sim.params().ocean_level_m;
    const Vec3 at = coarse_center(sim, coarse);
    int best = -1;
    int low = -1;
    double best_d = kInf;
    double low_d = kInf;
    for (int e = m.child_begin(coarse); e < m.child_end(coarse); ++e) {
        const int f = m.child(e);
        if (elev[f] <= sea) continue;
        const double d = angle_between(at, m.fine().center(f));
        if (d < low_d) {
            low_d = d;
            low = f;
        }
        if (elev[f] <= sea + 20.0) continue;
        if (d < best_d) {
            best_d = d;
            best = f;
        }
    }
    return best >= 0 ? best : low >= 0 ? low : m.fine().cell_at(at);
}

// How well an annual mean temperature suits a first thinking species (1 at
// 19 C, falling off by 9 C either side): neither the cold nor the hot extreme.
double mildness(double temp_c) { return std::exp(-std::pow((temp_c - 19.0) / 9.0, 2.0)); }

// The share of the land (by area) that grows less than this cell does.
double share_below(const WorldFacts &f, int cell) {
    const HexGrid &g = *f.grid;
    double below = 0.0;
    for (int c = 0; c < g.cell_count(); ++c)
        if (f.land[c] && f.food[c] < f.food[cell]) below += g.area(c);
    return f.land_area > 0.0 ? below / f.land_area : 0.0;
}

// Land where wild grain grows thin in a normal year: warm enough, not
// barren, and short of the grain's need by at least a wet year's margin.
bool is_dry_plain(const WorldFacts &f, int c) {
    return f.land[c] && !f.ice[c] && f.temp_c[c] >= 6.0f && f.temp_c[c] <= 32.0f && f.rain_mm[c] >= 150.0f &&
           f.rain_mm[c] <= eon::kPlainShare * eon::kGrainNeedMm;
}

std::string land_words(double rain_mm, double temp_c) {
    std::string t = temp_c >= 20.0 ? "warm" : temp_c >= 10.0 ? "mild" : temp_c >= 0.0 ? "cool" : "cold";
    std::string w = rain_mm >= 1500.0 ? "wet" : rain_mm >= 700.0 ? "green" : rain_mm >= 300.0 ? "dry" : "arid";
    return t + ", " + w;
}

}  // namespace

bool homeland_forest(double annual_temp_c, double annual_rain_mm) {
    return forest_biome(land_biome(annual_temp_c, annual_rain_mm));
}

double plant_growth(double annual_c, double annual_mm) {
    if (annual_c < -10.0) return 0.0;  // an ice sheet
    const double by_warmth = 3000.0 / (1.0 + std::exp(1.315 - 0.119 * annual_c));
    const double by_rain = 3000.0 * (1.0 - std::exp(-0.000664 * std::max(0.0, annual_mm)));
    return std::min(by_warmth, by_rain);
}

double food_index(double annual_c, double annual_mm) { return std::clamp(plant_growth(annual_c, annual_mm) / 2000.0, 0.0, 1.0); }

// --- Words ------------------------------------------------------------------------

std::string thousands(double v) {
    const long long n = std::llround(v);
    std::string s = std::to_string(n < 0 ? -n : n);
    std::string out;
    while (s.size() > 3) {
        out = "," + s.substr(s.size() - 3) + out;
        s.resize(s.size() - 3);
    }
    return (n < 0 ? "-" : "") + s + out;
}

std::string counted(double n, const std::string &one, const std::string &many) {
    return thousands(n) + " " + (std::llround(n) == 1 ? one : many.empty() ? one + "s" : many);
}

std::string years_text(double years) {
    const double y = std::fabs(years);
    if (y >= 1e9) {
        std::string s = fmt("%.1f", y / 1e9);
        if (s.size() > 2 && s.compare(s.size() - 2, 2, ".0") == 0) s.resize(s.size() - 2);
        return s + " billion years";
    }
    if (y >= 1e6) return fmt("%.0f", y / 1e6) + " million years";
    if (y >= 1e4) return thousands(y) + " years";
    if (y >= 2.0) return fmt("%.0f", y) + " years";
    return y >= 1.0 ? "a year" : "less than a year";
}

std::string place_text(const Vec3 &dir) {
    const Vec3 d = normalize(dir);
    const double lat = std::asin(std::clamp(d.z, -1.0, 1.0)) * kRadToDeg;
    const double lon = std::atan2(d.y, d.x) * kRadToDeg;
    return fmt("%.0f", std::fabs(lat)) + "°" + (lat >= 0.0 ? "N" : "S") + ", " + fmt("%.0f", std::fabs(lon)) + "°" +
           (lon >= 0.0 ? "E" : "W");
}

std::string bearing_text(const Vec3 &from, const Vec3 &to) {
    const Vec3 a = normalize(from);
    Vec3 east = cross(Vec3{0.0, 0.0, 1.0}, a);
    if (length(east) < 1e-9) east = Vec3{1.0, 0.0, 0.0};
    east = normalize(east);
    const Vec3 north = cross(a, east);
    const Vec3 v = normalize(to) - a;
    const double bearing = std::atan2(dot(v, east), dot(v, north)) * kRadToDeg;
    static const char *names[8] = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"};
    const int k = static_cast<int>(std::lround((bearing < 0.0 ? bearing + 360.0 : bearing) / 45.0)) % 8;
    return names[k];
}

// --- The lock list ----------------------------------------------------------------

const char *lock_for_param(uint32_t bit) {
    switch (bit) {
        case kParamRadius: return "size";
        case kParamZoneDistance: return "star";
        case kParamOrbitRatio:
        case kParamEccentricity: return "orbit";
        case kParamTilt: return "tilt";
        case kParamDayLength:
        case kParamTidallyLocked: return "day";
        case kParamOceanLevel: return "water";
        default: return "";
    }
}

namespace {

// What is set once the age of life begins. The land is not in it: the ages leave it to the player
// until the first people come (sim/ages.h tool_rule).
std::vector<LockItem> lock_list(const Simulation &sim) {
    const PlanetParams &p = sim.params();
    const Orbit orbit = sim.orbit();
    std::vector<LockItem> out;
    out.push_back({"size", "Planet size",
                   thousands(p.radius_km) + " km radius, gravity " + fmt("%.1f", sim.physics().gravity_ms2) + " m/s²"});
    out.push_back({"star", "The star",
                   fmt("%.2f", p.zone_distance_au * p.zone_distance_au) + " times the Sun's brightness"});
    out.push_back({"orbit", "The orbit",
                   fmt("%.2f", p.semi_major_axis_au()) + " AU, eccentricity " + fmt("%.2f", p.eccentricity) +
                       ", a year of " + thousands(orbit.year_days()) + " days"});
    out.push_back({"day", "The day",
                   p.tidally_locked ? std::string("tidally locked: one side always faces the star")
                                    : fmt("%.1f", p.day_length_hours) + " hours"});
    out.push_back({"tilt", "The tilt", fmt("%.1f", p.axial_tilt_deg) + "°"});
    const FateState &fate = sim.fate();
    out.push_back({"moon", "The moon",
                   fate.has_moon() ? fmt("%.1f", 100.0 * fate.moon_mass) + "% of the planet's mass, " +
                                         fmt("%.0f", fate.moon_distance) + " planet radii away"
                                   : std::string("none")});
    out.push_back({"water", "Total water",
                   fmt("%.0f", 100.0 * sim.climate().ocean_area_share()) + "% of the surface is sea"});
    const AtmosphereState &air = sim.atmosphere();
    const int co2 = gas_index("carbon_dioxide");
    const int n2 = gas_index("nitrogen");
    out.push_back({"air", "The air's makeup",
                   fmt("%.2f", air.total_bar()) + " bar: nitrogen " + fmt("%.2f", n2 >= 0 ? air.partial_bar[n2] : 0.0) +
                       " bar, carbon dioxide " + thousands(co2 >= 0 ? air.partial_bar[co2] * 1e6 : 0.0) +
                       " µbar. Life will add oxygen"});
    return out;
}

std::vector<StorySeed> story_seeds(const Simulation &sim, const WorldFacts &f) {
    std::vector<StorySeed> out;
    const FateState &fate = sim.fate();
    const double steady = steadiness(sim);
    if (sim.params().tidally_locked) {
        out.push_back({"steady", "One face to the star",
                       "The planet keeps one side to its star, so the climate never turns with day and night. Life "
                       "will gather in the band between the hot and the frozen side.",
                       false});
    } else if (steady >= 0.5) {
        out.push_back({"steady", "A steady climate",
                       "Your moon (" + fmt("%.1f", 100.0 * fate.moon_mass) + "% of the planet's mass) holds the tilt at " +
                           fmt("%.0f", sim.params().axial_tilt_deg) +
                           "°, so the seasons keep their shape for millions of years. Complex life should come sooner.",
                       true});
    } else {
        out.push_back({"steady", "A restless tilt",
                       std::string(fate.has_moon() ? "Your small moon cannot hold the tilt: it " : "With no moon to hold it, the tilt ") +
                           "wanders by up to " + fmt("%.0f", moon::kWanderDeg * (1.0 - steady)) +
                           "° over millions of years, and the climate with it. Complex life will take longer.",
                       false});
    }
    out.push_back({"fertile", f.fertile_share >= 0.4 ? "Fertile land" : "Thin land",
                   fmt("%.0f", 100.0 * f.fertile_share) +
                       "% of the land gets enough rain and warmth to grow forest or grassland, and " +
                       fmt("%.0f", 100.0 * f.desert_share) +
                       "% is desert or ice. The richest land will feed the first thinking species.",
                   f.fertile_share >= 0.4});
    {
        std::string title = f.big_landmasses <= 1 ? "One great landmass" : thousands(f.big_landmasses) + " landmasses";
        std::string text = f.big_landmasses <= 1
                               ? "Life that comes ashore can walk everywhere; nothing but deserts and mountains divides the land."
                               : "Life that comes ashore on one must cross the sea slowly to reach the others, and their "
                                 "peoples may grow apart.";
        text += " The highest peaks reach " + thousands(f.peak_m) + " m.";
        out.push_back({"barriers", title, text, f.big_landmasses <= 1});
    }
    out.push_back({"shelf", f.shelf_share >= eon::kEarthShelfShare ? "Wide shallow seas" : "Deep seas",
                   fmt("%.1f", 100.0 * f.shelf_share) +
                       "% of the sea is sunlit shelf under 200 m deep (Earth: about 7.5%). The first oxygen makers will "
                       "live there, so " +
                       (f.shelf_share >= eon::kEarthShelfShare ? "oxygen will come sooner." : "oxygen will come later."),
                   f.shelf_share >= eon::kEarthShelfShare});
    return out;
}

}  // namespace

CommitPreview preview_commit(const Simulation &sim) {
    CommitPreview p;
    const WorldFacts f = gather_facts(sim);
    p.locks = lock_list(sim);
    p.seeds = story_seeds(sim, f);
    if (sim.locked()) {
        p.reason = "The age of life has already begun.";
    } else if (sim.fate().lost != 0 || sim.fate_reading().stage >= FateStage::Alarm) {
        p.reason = "The planet is in a runaway. Bring it back to a calm climate first.";
    } else if (sim.climate().ocean_area_share() <= 0.0 || f.land_area <= 0.0) {
        p.reason = "This world needs both sea and land for the age of life.";
    } else {
        p.ready = true;
        // Where the story begins: a chosen start must meet the floor.
        // (In the ages the people simply begin at the nearest ground that does.)
        p.start_chosen = sim.has_chosen_start();
        if (p.start_chosen && sim.era() != Era::Ages) {
            p.start = sim.chosen_start();
            const StartReading r = sim.start_assessor()->read(p.start);
            if (!r.passes) {
                p.ready = false;
                p.reason = "The place you chose cannot begin the story. " + r.failure +
                           (r.nearest_text.empty() ? std::string() : " " + r.nearest_text);
            }
        }
    }
    return p;
}

// --- The plan ------------------------------------------------------------------------

// Sprint 12 (review F11): the brush strokes still standing: the log replayed
// through undo and redo as the simulation groups them (a drag between
// BeginStroke and EndStroke is one step, a lone stroke one, a settings
// change one), so strokes the player undid don't count as land they shaped.
std::vector<const Command *> standing_brushes(const std::vector<RecordedCommand> &log) {
    std::vector<std::vector<const Command *>> done, undone;
    std::vector<const Command *> open;
    bool in_stroke = false;
    auto push = [&](std::vector<const Command *> step) {
        done.push_back(std::move(step));
        if (done.size() > Simulation::kUndoDepth) done.erase(done.begin());
        undone.clear();
    };
    auto close = [&] {
        if (!in_stroke) return;
        in_stroke = false;
        if (!open.empty()) push(std::move(open));
        open.clear();
    };
    for (const RecordedCommand &rc : log) {
        const Command &c = rc.command;
        switch (c.type) {
            case CommandType::BeginStroke:
                close();
                in_stroke = true;
                break;
            case CommandType::Act:
                close();
                if (c.act == static_cast<int>(ActKind::Erode) || c.act == static_cast<int>(ActKind::Drift)) push({});
                break;
            case CommandType::EndStroke:
            case CommandType::SetDeveloperMode:
                close();
                break;
            case CommandType::Brush:
                if (in_stroke)
                    open.push_back(&c);
                else
                    push({&c});
                break;
            case CommandType::SetParams:
                close();
                push({});
                break;
            case CommandType::Undo:
                close();
                if (!done.empty()) {
                    undone.push_back(std::move(done.back()));
                    done.pop_back();
                }
                break;
            case CommandType::Redo:
                close();
                if (!undone.empty()) {
                    done.push_back(std::move(undone.back()));
                    undone.pop_back();
                }
                break;
            default:
                break;
        }
    }
    close();
    std::vector<const Command *> out;
    for (const auto &step : done) out.insert(out.end(), step.begin(), step.end());
    return out;
}

// --- What the film dwells on -----------------------------------------------------------

namespace {

const char *film_title(int hardship, int feature) {
    static const char *climate[] = {"The long cold", "The long heat", "Sunlight that swings hard", "Long lean seasons",
                                    "A wandering sky"};
    static const char *isolation[] = {"Seas between the lands", "Mountains that divide", "Ice that bars the way",
                                      "A desert between peoples"};
    switch (hardship) {
        case kFertileLand: return "A thin land";
        case kClimateSwing: return climate[std::clamp(feature, 0, 4)];
        case kIsolation: return isolation[std::clamp(feature, 0, 3)];
        case kPoorSoil: return "Soil that will not hold";
        case kSaltAccess: return "Salt far from the people";
        case kFloods: return "Rivers that drown the plain";
        case kDroughts: return "Years without rain";
        case kVolcanicRisk: return "A belt of fire";
        default: return "Few good places to begin";
    }
}

// What the reading will ask of the people, in the rules Part 2 plays by.
const char *film_asks(int hardship, int feature) {
    static const char *climate[] = {"Winters here will cost the people food and warmth.",
                                    "The heat will cost the people water and working days.",
                                    "The light will swing far, and food must be stored through the lean time.",
                                    "Lean seasons will come, and food must be stored through them.",
                                    "The seasons will not stay the same from age to age."};
    static const char *isolation[] = {"Peoples will stay apart until someone crosses the water.",
                                      "Mountains will keep peoples apart.", "Cold will make every crossing costly.",
                                      "Dry ground will keep peoples apart."};
    switch (hardship) {
        case kFertileLand: return "Wild harvests stay thin, so bands stay small.";
        case kClimateSwing: return climate[std::clamp(feature, 0, 4)];
        case kIsolation: return isolation[std::clamp(feature, 0, 3)];
        case kPoorSoil: return "Fields here will not hold their yield.";
        case kSaltAccess: return "Salt will be a long trade or a long walk away.";
        case kFloods: return "High water will take what grows on the floodplain.";
        case kDroughts: return "A dry year will cut the harvest.";
        case kVolcanicRisk: return "The ground here is not safe to settle.";
        default: return "A lean year will leave little food or shelter.";
    }
}

// A reading is dominant at or past its line (film::kDominantScore, or the volcanic line).
double film_line(int hardship) { return hardship == kVolcanicRisk ? film::kVolcanicLine : film::kDominantScore; }

std::string percent(double v) { return fmt("%.0f", 100.0 * v) + "%"; }

// The hardest reading among some of the nine, for a dial's story.
// The survey reads the climate of a tidally locked world from where each land lies, not from seasons
// (the star never moves), so its seasonal causes are not repeated for one.
std::string locked_climate_cause(const HardshipReading &r) {
    return "One face to the star, with the light fixed overhead: the survey reads its climate " + percent(r.score) +
           " of the way to the hardest";
}

std::string dial_story(const HardshipScores &stage, std::initializer_list<int> family, const char *none, bool locked) {
    int best = -1;
    for (int i : family)
        if (best < 0 || stage.readings[i].score / film_line(i) > stage.readings[best].score / film_line(best)) best = i;
    if (best < 0 || stage.readings[best].score < film_line(best) || stage.readings[best].cell < 0) return none;
    const HardshipReading &r = stage.readings[best];
    return std::string(hardship_short_name(best)) + " holds it back most (" + percent(r.score) + "): " +
           (locked && best == kClimateSwing ? std::string("one face to the star") : r.cause) +
           ", at its worst near " + r.place + ".";
}

}  // namespace

// The film's plan from the survey of the world the player built and the start
// they chose (or the eons' pick): pure, like the rest of the plan.
static FilmPlan plan_film(const HardshipSurvey &survey, const StartReading &start, const Species &sp, bool locked) {
    FilmPlan film;
    const HardshipScores &stage = survey.stage;
    film.time_years = stage.years;
    std::vector<int> order;
    for (int i = 0; i < kHardshipCount; ++i)
        if (i != kFirstHomes && stage.readings[i].cell >= 0 && stage.readings[i].score >= film_line(i))
            order.push_back(i);
    std::stable_sort(order.begin(), order.end(),
                     [&](int a, int b) { return stage.readings[a].score / film_line(a) > stage.readings[b].score / film_line(b); });
    if (static_cast<int>(order.size()) > film::kMaxBeats) order.resize(film::kMaxBeats);
    for (int i : order) {
        const HardshipReading &r = stage.readings[i];
        FilmBeat b;
        b.hardship = i;
        b.feature = survey.cells[r.cell].feature[i];
        b.score = r.score;
        b.place = survey.grid->center(r.cell);
        b.title = film_title(i, b.feature);
        b.where = r.place;
        if (locked && i == kClimateSwing) {
            b.title = "One face to the star";
            b.cause = locked_climate_cause(r) + ". The light never changes here, so the land's place on the planet decides what it asks of the people.";
        } else {
            b.cause = r.cause + ". " + film_asks(i, b.feature);
        }
        film.beats.push_back(std::move(b));
    }

    const double extra = stage.years - kKindWorldYears;
    film.dials.push_back({"Ease", stage.ease,
                          dial_story(stage, {kFertileLand, kIsolation, kPoorSoil, kSaltAccess, kFirstHomes},
                                     "Nothing in the land holds the people back much.", locked)});
    film.dials.push_back({"Steadiness", stage.steadiness,
                          dial_story(stage, {kClimateSwing, kFloods, kDroughts, kVolcanicRisk},
                                     "Nothing in the weather or the ground swings hard against the people.", locked)});
    film.dials.push_back({"Time", stage.years,
                          fmt("%.2f", stage.years / 1e9) + " billion years to the first tool users, " +
                              fmt("%.2f", std::max(0.0, extra) / 1e9) + " more than the shortest, " +
                              fmt("%.2f", kKindWorldYears / 1e9) + ": the harder the world, the longer it took."});
    std::string asks;
    int named = 0;
    std::vector<int> hard(kHardshipCount);
    for (int i = 0; i < kHardshipCount; ++i) hard[i] = i;
    std::sort(hard.begin(), hard.end(), [&](int a, int b) { return start.area.readings[a].score > start.area.readings[b].score; });
    for (int i : hard) {
        const HardshipReading &rd = start.area.readings[i];
        if (rd.score < film_line(i) || named >= 2) break;
        asks += (named++ == 0 ? "" : "; ") + std::string(hardship_short_name(i)) + ": " +
                (locked && i == kClimateSwing ? std::string("one face to the star") : rd.cause);
    }
    film.dials.push_back({"The start", start.area.difficulty,
                          "The " + sp.start_kind + " at " + place_text(sp.origin) + ". " +
                              (asks.empty() ? std::string("It asks little of the people.") : "It asks of them: " + asks + ".")});

    // One result of a Part 1 choice that the simulation supports at the start.
    for (const char *id : {"hand", "steady", "seasons", "coast"}) {
        const auto it = std::find_if(sp.circumstances.begin(), sp.circumstances.end(),
                                     [&](const Circumstance &c) { return c.id == id && c.your_choice; });
        if (it == sp.circumstances.end()) continue;
        film.choice_title = it->title;
        film.choice_text = it->text;
        break;
    }
    return film;
}

namespace {

// What has already happened when the plan is made in the ages, after the player
// shaped a chapter: nothing, for a world not yet committed or never shaped.
struct AgesPast {
    const Simulation *sim = nullptr;
    ChapterKind at = ChapterKind::World;
    explicit AgesPast(const Simulation &s) {
        if (s.era() != Era::Ages || !s.ages().shaped) return;
        sim = &s;
        at = s.eon().chapters[static_cast<size_t>(s.ages().stage)].kind;
    }
    bool any() const { return sim != nullptr; }
    // When the chapter the player shaped was (the simulation's own clock may stand at the commit).
    double years() const { return sim->eon().chapters[static_cast<size_t>(sim->ages().stage)].years; }
    bool done(ChapterKind k) const { return sim && static_cast<int32_t>(k) <= static_cast<int32_t>(at); }
    const Milestone &milestone(MilestoneKind k) const { return sim->eon().milestones[static_cast<size_t>(k)]; }
    // Whether a climate cell was land when life last had its way with it.
    bool was_land(int c) const { return sim->ages().ground[static_cast<size_t>(c)] != 0; }
    double arrival(int c) const { return static_cast<double>(sim->eon().arrival_myr[static_cast<size_t>(c)]) * 1e6; }
    // What was to come, before this change to the land.
    bool ahead(ChapterKind k) const { return sim && !done(k); }
    const Species &species() const { return sim->ages().species; }
    // The least time still to pass before the first tool users.
    double gap() const {
        return at == ChapterKind::Pressure ? ages::kMinPressureGap : at == ChapterKind::TakesRoot ? ages::kMinRootsGap : ages::kMinAshoreGap;
    }
};

}  // namespace

EonPlan plan_eons(const Simulation &sim, bool suggest) {
    EonPlan plan;
    const CommitPreview pre = preview_commit(sim);
    if (!pre.ready) {
        plan.reason = pre.reason;
        return plan;
    }
    const WorldFacts f = gather_facts(sim);
    const Climate &cl = sim.climate();
    const HexGrid &g = cl.coarse();
    const HexGrid &fine = sim.grid();
    const int n = g.cell_count();
    const double R = sim.params().radius_km;
    const uint64_t seed = sim.config().seed;
    const AgesPast past(sim);
    const double now = past.any() ? past.years() : sim.time_years();
    const double t0 = past.any() ? sim.eon().commit_years : now;
    const std::shared_ptr<const HardshipSurvey> survey = survey_hardships(sim);
    double t_end = t0 + survey->stage.years;
    if (past.any() && std::fabs(t_end - past.species().emerged_years) < ages::kKeepsYears) t_end = past.species().emerged_years;
    const double tools_gap = eon::kEarthToolsAfterAshoreYears * jitter(seed, 3);
    double t_ashore = t_end - tools_gap;
    if (past.done(ChapterKind::LifeAshore)) {
        t_ashore = past.milestone(MilestoneKind::LifeAshore).years;
        t_end = std::max(t_end, now + past.gap());
    } else if (past.any()) {
        const double soonest = now + (past.done(ChapterKind::Oxygen) ? 2.0 : 4.0) * eon::kMinGapYears;
        if (t_ashore < soonest) {
            t_ashore = soonest;
            t_end = t_ashore + tools_gap;
        }
    }
    const double steady = steadiness(sim);
    const FateState &fate = sim.fate();
    const double tide = moon_tide(fate.moon_mass, fate.moon_distance);
    EonHistory &h = plan.history;
    h.seeds = pre.seeds;

    // First life: when it happened, or when the chemistry will finish at the
    // world's pace, at the best cradle (life.h).
    const LifeState &life = sim.life();
    const LifeOdds &odds = sim.life_odds();
    if (life.present()) {
        plan.first_life_years = life.first_life_years;
        plan.first_life_cell = life.first_life_cell;
    } else {
        const double myr = (1.0 - life.progress) / std::max(1e-12, odds.progress_per_myr);
        plan.first_life_years = t0 + std::min(700.0, myr) * 1e6;
        plan.first_life_cell =
            first_life_cell(cl, sim.shores(), sim.elevation(), sim.params().ocean_level_m, odds);
        if (plan.first_life_cell < 0)
            plan.first_life_cell = static_cast<int>(std::min_element(sim.elevation().begin(), sim.elevation().end()) -
                                                     sim.elevation().begin());
    }
    const Vec3 cradle = fine.center(plan.first_life_cell);
    const bool shore_route = plan.first_life_cell < static_cast<int>(sim.shores().fine.size()) &&
                             sim.shores().fine[plan.first_life_cell];

    // Oxygen: sunlit shallow seas host the oxygen makers.
    const double shelf_factor = std::clamp(std::sqrt(eon::kEarthShelfShare / std::max(f.shelf_share, 0.005)), 0.6, 1.6);
    const double oxygen_gap = eon::kEarthOxygenAfterLifeYears * shelf_factor * jitter(seed, 1);
    const double ashore_gap = eon::kEarthAshoreAfterOxygenYears * (1.2 - 0.2 * steady) * jitter(seed, 2);
    const double first = std::max(t0, plan.first_life_years);
    double t_oxygen = first + (t_ashore - first) * oxygen_gap / (oxygen_gap + ashore_gap);
    if (past.done(ChapterKind::Oxygen)) t_oxygen = sim.eon().oxygen_years;
    else if (past.any()) t_oxygen = std::max(t_oxygen, now + eon::kMinGapYears);
    h.oxygen_years = t_oxygen;
    h.shelf_share = f.shelf_share;

    // Sea life spreads from the cradle over the connected seas before oxygen
    // builds up, so the seas fill with it as the air changes.
    std::vector<double> sea_arrival(n, kInf);
    {
        const int start = cl.mapping().parent(plan.first_life_cell);
        const double wave_start = std::max({t_oxygen - eon::kSeaWaveYears, plan.first_life_years, t0});
        std::vector<std::pair<int, double>> seeds{{start, 0.0}};
        const auto km = shortest(g, seeds, R, [&](int c) { return f.land[c] ? kInf : 1.0; });
        for (int c = 0; c < n; ++c) {
            if (f.land[c]) continue;
            sea_arrival[c] = std::isfinite(km[c]) ? wave_start + km[c] / eon::kSeaLifeSpeed * 1e6
                                                  : t_oxygen + 0.5 * eon::kSeaWaveYears;  // a sea cut off from the cradle
            // The seas are full of life already: new water fills from beside it.
            if (past.done(ChapterKind::Oxygen)) sea_arrival[c] = past.was_land(c) ? std::max(now, sea_arrival[c]) : past.arrival(c);
        }
    }

    // Life ashore: at the coast that grows the most, after an ozone layer and
    // complex life; a steady moon brings it sooner.
    int landing = -1;
    {
        double best = -1.0;
        const auto worth = [&](int c) {
            return f.coastal[c] ? (0.01 + f.food[c]) * (1.0 + 0.3 * std::min(tide, 2.0)) * jitter(seed, 1000 + c) : -1.0;
        };
        for (int c = 0; c < n; ++c) {
            const double s = worth(c);
            if (s > best) {
                best = s;
                landing = c;
            }
        }
        if (past.ahead(ChapterKind::LifeAshore)) {
            const int was = g.cell_at(past.milestone(MilestoneKind::LifeAshore).place);
            plan.kept.landing = best > 0.0 ? worth(was) / best : 0.0;
            if (landing >= 0 && plan.kept.landing >= ages::kKeepsPlace * sim.ages().drift.landing) landing = was;
        }
    }
    if (landing < 0) {
        plan.reason = "No coast could take life ashore.";
        return plan;
    }
    std::vector<double> land_arrival;
    {
        // Life ashore goes on from wherever it already stands.
        std::vector<std::pair<int, double>> shores{{landing, 0.0}};
        const bool spread = past.done(ChapterKind::LifeAshore);
        auto green = [&](int c) { return spread && f.land[c] && past.was_land(c) && past.arrival(c) <= now + 1.0; };
        if (spread) {
            shores.clear();
            for (int c = 0; c < n; ++c)
                if (green(c)) shores.push_back({c, 0.0});
            if (shores.empty()) shores.push_back({landing, 0.0});  // what it had is under the sea: it lands again
            else landing = shores.front().first;
            for (const auto &c : shores)
                if (past.arrival(c.first) < past.arrival(landing)) landing = c.first;
        }
        const auto myr = shortest(g, shores, R, [&](int c) {
            double speed = eon::kSeaCrossSpeed;
            if (f.land[c]) speed = f.ice[c] ? eon::kIceSpeed : eon::kLandSpeedBase + eon::kLandSpeedFood * f.food[c];
            return 1.0 / speed;
        });
        land_arrival.resize(n);
        for (int c = 0; c < n; ++c) land_arrival[c] = green(c) ? past.arrival(c) : (spread ? now : t_ashore) + myr[c] * 1e6;
    }

    // The first tool users: where life has long been established, the best mix
    // of food, a mosaic of forest and open land, a mild climate and a coast
    // within reach.
    // Around each land cell: the mosaic (land within 450 km, the share that
    // is closed forest) and whether a dry plain lies in reach.
    std::vector<float> mosaic(n, 0.0f);
    std::vector<uint8_t> dry_near(n, 0);
    std::vector<int> stamp(n, -1);
    std::vector<int> stack;
    for (int c = 0; c < n; ++c) {
        if (!f.land[c] || f.food[c] < 0.05f) continue;
        double closed = 0.0, all = 0.0;
        stack.assign(1, c);
        stamp[c] = c;
        while (!stack.empty()) {
            const int k = stack.back();
            stack.pop_back();
            if (f.land[k]) {
                all += g.area(k);
                if (homeland_forest(f.temp_c[k], f.rain_mm[k])) closed += g.area(k);
                if (is_dry_plain(f, k) && angle_between(g.center(c), g.center(k)) * R >= eon::kPlainMinKm)
                    dry_near[c] = 1;
            }
            for (int e = g.neighbor_begin(k); e < g.neighbor_end(k); ++e) {
                const int m = g.neighbor(e);
                if (stamp[m] == c) continue;
                stamp[m] = c;
                if (angle_between(g.center(c), g.center(m)) * R > eon::kPlainMaxKm) continue;
                stack.push_back(m);
            }
        }
        const double share = all > 0.0 ? closed / all : 0.0;
        mosaic[c] = static_cast<float>(4.0 * share * (1.0 - share));
    }
    int origin = -1;
    double origin_score = 0.0;
    const auto home_worth = [&](int c, int pass) {
        if (!f.land[c] || f.ice[c]) return 0.0;
        if (pass == 0 && (cl.land_share()[c] < 0.6f || f.temp_c[c] < 10.0f || f.temp_c[c] > 30.0f ||
                          f.food[c] < 0.2f || land_arrival[c] > t_end - 1.5e8))
            return 0.0;
        if (pass == 1 && (f.food[c] < 0.05f || land_arrival[c] > t_end)) return 0.0;
        const double coast = std::clamp(1.0 - (f.sea_km[c] - 150.0) / 650.0, 0.0, 1.0);
        return std::pow(f.food[c], 0.7) * (0.55 + 0.45 * mosaic[c]) * (0.6 + 0.4 * coast) *
               (0.5 + 0.5 * mildness(f.temp_c[c])) * (0.75 + 0.25 * dry_near[c]) * jitter(seed, 50000 + c);
    };
    for (int pass = 0; pass < 2 && origin < 0; ++pass) {
        for (int c = 0; c < n; ++c) {
            const double s = home_worth(c, pass);
            if (s > origin_score) {
                origin_score = s;
                origin = c;
            }
        }
    }
    if (origin < 0) {
        // The eons' pick wherever it has a choice. On an unusually harsh
        // world it takes the best available land (the floor below decides
        // whether the people can begin there).
        origin = landing;
        for (int c = 0; c < n; ++c)
            if (f.land[c] && f.food[c] > f.food[origin] && land_arrival[c] <= t_end) origin = c;
    }

    // Where the story begins (sim/start.h): the player's choice, checked
    // against the floor, or, when none was made (or only the suggestion is
    // asked for), the eons' pick moved to the nearest place that passes it.
    const bool chosen = !suggest && sim.has_chosen_start();
    const std::shared_ptr<StartAssessor> assessor = sim.start_assessor();
    int start_fine = -1;
    if (chosen) {
        start_fine = fine.cell_at(sim.chosen_start());
        if (!assessor->passes(start_fine) && sim.era() == Era::Ages) {
            // The land has changed since the choice: the nearest ground that will do, and say so.
            const int near = assessor->nearest_valid(start_fine);
            if (near >= 0) {
                plan.note = "The place you chose for the first people can no longer feed and water a band. They would begin " +
                            thousands(std::round(angle_between(fine.center(start_fine), fine.center(near)) * R / 10.0) * 10.0) +
                            " km to the " + bearing_text(fine.center(start_fine), fine.center(near)) + ", at " +
                            place_text(fine.center(near)) + ".";
                start_fine = near;
            }
        }
        if (!assessor->passes(start_fine)) {
            plan.reason = "The place you chose cannot begin the story.";
            return plan;
        }
    } else {
        start_fine = land_cell_near(sim, origin);
        if (past.any() && !suggest) {
            // Their place may be the nearest that would do to the land that drew them.
            const int was = past.species().origin_cell, home = g.cell_at(fine.center(was));
            double worth = home_worth(home, 1);
            if (worth > 0.0)
                for (int c = 0; c < n; ++c)
                    if (angle_between(g.center(c), fine.center(was)) * R <= eon::kHomelandRadiusKm) worth = std::max(worth, home_worth(c, 1));
            plan.kept.home = origin_score > 0.0 ? worth / origin_score : 0.0;
            if (plan.kept.home >= ages::kKeepsPlace * sim.ages().drift.home && assessor->passes(was)) start_fine = was;
        }
        if (!assessor->passes(start_fine)) start_fine = assessor->nearest_valid(start_fine);
        if (start_fine < 0) {
            plan.reason = "No land on this world can feed and water a first band. Raise fertile land near fresh water and try again.";
            return plan;
        }
    }
    origin = g.cell_at(fine.center(start_fine));
    // Life has reached the people's land: where the spread had not come by
    // the time they appear, it is there a good while before them.
    {
        const Vec3 at = fine.center(start_fine);
        const double reached = t_end - 1.5e8;
        for (int c = 0; c < n; ++c)
            if (f.land[c] && angle_between(g.center(c), at) * R <= eon::kHomelandRadiusKm) land_arrival[c] = std::min(land_arrival[c], reached);
    }

    // Arrival per climate cell, for the view: sea life at sea, life ashore on land.
    h.arrival_myr.resize(n);
    for (int c = 0; c < n; ++c) {
        const double t = f.land[c] ? land_arrival[c] : sea_arrival[c];
        h.arrival_myr[c] = std::isfinite(t) ? static_cast<float>(std::min(t * 1e-6, eon::kNeverMyr)) : static_cast<float>(eon::kNeverMyr);
    }

    // The air: oxygen at Earth's ratio to nitrogen.
    const AtmosphereState &air = sim.atmosphere();
    const int n2 = gas_index("nitrogen"), o2 = gas_index("oxygen");
    plan.oxygen_bar = n2 >= 0 ? eon::kOxygenPerNitrogen * air.partial_bar[n2] : 0.0;
    h.pressure_before_bar = air.total_bar();
    h.pressure_after_bar = air.total_bar() - (o2 >= 0 ? air.partial_bar[o2] : 0.0) + plan.oxygen_bar;

    // The species and its homeland.
    Species &sp = plan.species;
    sp.emerged_years = t_end;
    sp.origin_cell = start_fine;
    sp.origin = fine.center(sp.origin_cell);
    sp.start_chosen = chosen;
    const StartReading start_reading = assessor->read(sp.origin);
    sp.start_difficulty = start_reading.area.difficulty;
    sp.start_kind = start_reading.kind;
    const Explanation home = cl.explain(sp.origin_cell, sim.elevation(), sim.params().ocean_level_m);

    // The dry plain: land 120 to 450 km away (farther if there is none) that
    // gets less than the grain needs in a normal year, the closest to enough.
    bool truly_dry = true;
    {
        int pick = -1;
        double need = eon::kGrainNeedMm;
        double reach = eon::kPlainMaxKm;
        auto in_range = [&](int c) {
            const double d = angle_between(g.center(c), sp.origin) * R;
            return f.land[c] && !f.ice[c] && d >= eon::kPlainMinKm && d <= reach && f.temp_c[c] >= 6.0f &&
                   f.temp_c[c] <= 32.0f;
        };
        for (; pick < 0 && reach <= 2.0 * eon::kPlainMaxKm + 1.0; reach += 0.5 * eon::kPlainMaxKm) {
            double pick_rain = 0.0;
            for (int c = 0; c < n; ++c) {  // the wettest of the dry
                if (!in_range(c) || !is_dry_plain(f, c)) continue;
                if (f.rain_mm[c] > pick_rain) {
                    pick_rain = f.rain_mm[c];
                    pick = c;
                }
            }
        }
        reach = eon::kPlainMaxKm;
        if (pick < 0) {  // all wetter: the driest, which still needs a wet year
            truly_dry = false;
            double lo = kInf;
            for (int c = 0; c < n; ++c)
                if (in_range(c) && f.rain_mm[c] >= 150.0f && f.rain_mm[c] < lo) {
                    lo = f.rain_mm[c];
                    pick = c;
                }
        }
        if (pick < 0) {  // all arid: the wettest, which only paid rain can water
            double hi = -1.0;
            for (int c = 0; c < n; ++c)
                if (in_range(c) && f.rain_mm[c] > hi) {
                    hi = f.rain_mm[c];
                    pick = c;
                }
        }
        if (pick < 0) pick = origin;  // a small island: the homeland itself
        // The plain itself: the driest low land in that climate cell, by the
        // fine grid's own rain (rain shadows and windward slopes included).
        {
            const GridMapping &m = cl.mapping();
            const auto &elev = sim.elevation();
            const double sea = sim.params().ocean_level_m;
            sp.plain_cell = -1;
            sp.plain_rain_mm = kInf;
            for (int e = m.child_begin(pick); e < m.child_end(pick); ++e) {
                const int c = m.child(e);
                if (elev[c] <= sea + 20.0 || elev[c] > sea + 1500.0) continue;
                const double mm = cl.explain(c, elev, sea).annual_precipitation_mm;
                if (mm < sp.plain_rain_mm) {
                    sp.plain_rain_mm = mm;
                    sp.plain_cell = c;
                }
            }
            if (sp.plain_cell < 0) {
                sp.plain_cell = land_cell_near(sim, pick);
                sp.plain_rain_mm = cl.explain(sp.plain_cell, elev, sea).annual_precipitation_mm;
            }
            sp.plain_rain_mm = std::max(0.0, sp.plain_rain_mm);
        }
        sp.plain = fine.center(sp.plain_cell);
        need = std::clamp(eon::kGrainNeedMm, eon::kNeedOverNormalMin * sp.plain_rain_mm,
                          eon::kNeedOverNormalMax * sp.plain_rain_mm);
        sp.grain_need_mm = std::max(10.0, need);
        truly_dry = sp.plain_rain_mm <= eon::kPlainShare * eon::kGrainNeedMm;
        const double d = angle_between(sp.origin, sp.plain) * R;
        const std::string kind = truly_dry ? "a dry plain" : "an open plain";
        sp.plain_where = d < 60.0 ? "the homeland's own " + kind.substr(kind.find(' ') + 1)
                                  : kind + " " + thousands(std::round(d / 10.0) * 10.0) + " km to the " +
                                        bearing_text(sp.origin, sp.plain);
    }

    // What the species inherits, with the cause of each.
    {
        auto &cs = sp.circumstances;
        const double rain = home.annual_precipitation_mm, temp = home.annual_temperature_c;
        if (chosen) {
            // What the choice asks of them: the hardest of the place's own readings.
            std::vector<int> order(kHardshipCount);
            for (int i = 0; i < kHardshipCount; ++i) order[i] = i;
            std::sort(order.begin(), order.end(),
                      [&](int a, int b) { return start_reading.area.readings[a].score > start_reading.area.readings[b].score; });
            std::string asks;
            int named = 0;
            for (int i : order) {
                const HardshipReading &rd = start_reading.area.readings[i];
                if (rd.score < 0.45 || named >= 3) break;
                asks += (named++ == 0 ? "" : "; ") + std::string(hardship_short_name(i)) + ": " + rd.cause;
            }
            cs.push_back({"start", "You chose where they begin",
                          "You chose the " + sp.start_kind + " at " + place_text(sp.origin) + ". " +
                              (asks.empty() ? std::string("It asks little of them.") : "It asks of them: " + asks + ".") +
                              " The first people begin here, and you will not choose again.",
                          start_reading.area.difficulty < start::kHardStart, true});
        }
        const double richer_than = share_below(f, origin);
        cs.push_back({"food", richer_than >= 0.75 ? "Rich land" : "Enough to eat",
                      thousands(rain) + " mm of rain and " + fmt("%.0f", temp) +
                          " °C on average a year: plants grow about " + thousands(plant_growth(temp, rain)) +
                          " g per square metre a year, more than on " + fmt("%.0f", 100.0 * richer_than) +
                          "% of the planet's land.",
                      true, false});
        if (mosaic[origin] >= 0.4f)
            cs.push_back({"mosaic", "Forest beside open land",
                          "Within 450 km, forest meets grassland and scrub: food and shelter of both kinds within a walk.",
                          true, false});
        const double coast_km = f.sea_km[origin];
        if (coast_km <= 300.0) {
            const bool tides = tide >= 0.3;
            cs.push_back({"coast", tides ? "A tidal coast" : "The coast nearby",
                          "The sea is about " + thousands(std::max(10.0, std::round(coast_km / 10.0) * 10.0)) +
                              " km away: fish, shellfish and fresh water at the river mouths" +
                              (tides ? std::string(", and your moon's tides bare the shore twice a day.") : std::string(".")),
                          true, tides});
        }
        // Seasons: the swing of sunlight between summer and winter here, set
        // by the tilt the player chose.
        const PlanetParams &pp = sim.params();
        if (pp.tidally_locked) {
            cs.push_back({"seasons", "No seasons",
                          "The planet keeps one face to its star: the light here never changes, so there is no "
                          "winter to plan for.",
                          false, true});
        } else {
            const Orbit orbit = sim.orbit();
            const double lat = std::asin(std::clamp(sp.origin.z, -1.0, 1.0));
            const double decl = std::min(pp.axial_tilt_deg, 90.0) * kDegToRad;
            const double flux = orbit.orbit_mean_flux();
            const double q1 = daily_mean_insolation(flux, lat, decl), q2 = daily_mean_insolation(flux, lat, -decl);
            const double hi = std::max(q1, q2), lo = std::min(q1, q2);
            const bool strong = hi - lo >= 150.0;
            cs.push_back({"seasons", strong ? "Hard winters" : "Gentle seasons",
                          "Your tilt of " + fmt("%.0f", pp.axial_tilt_deg) + "° swings the daily sunlight here from " +
                              thousands(lo) + " to " + thousands(hi) + " W/m² over the year" +
                              (strong ? std::string(": food must be stored for winter.")
                                      : std::string(": food can be found all year.")),
                          !strong, true});
        }
        // Barriers: high mountains near the homeland.
        {
            const auto &elev = sim.elevation();
            const double sea = sim.params().ocean_level_m;
            double top = 0.0;
            Vec3 top_at = sp.origin;
            for (int c = 0; c < fine.cell_count(); ++c) {
                if (elev[c] - sea <= top) continue;
                if (angle_between(fine.center(c), sp.origin) * R > 600.0) continue;
                top = elev[c] - sea;
                top_at = fine.center(c);
            }
            if (top >= 2500.0)
                cs.push_back({"barrier", "Mountains to the " + bearing_text(sp.origin, top_at),
                              "Peaks up to " + thousands(std::round(top / 100.0) * 100.0) +
                                  " m wall the homeland in on that side: a shelter, and a barrier to wandering.",
                              false, false});
        }
        cs.push_back({"plain", truly_dry ? "A dry plain" : "A plain that needs a wet year",
                      "Wild grain grows thin on " + sp.plain_where + ": " + thousands(sp.plain_rain_mm) +
                          " mm of rain in a normal year, where " +
                          (truly_dry ? "it needs about " + thousands(sp.grain_need_mm) + " mm to seed a full harvest."
                                     : "only a year of about " + thousands(sp.grain_need_mm) +
                                           " mm would make it seed thick enough to store.") +
                          " A wet year could feed many.",
                      false, false});
        // The player's hand: strokes and acts near the homeland.
        {
            int raised = 0, lowered = 0, other = 0;
            int ages = 0, comets = 0;
            for (const Command *c : standing_brushes(sim.command_log())) {
                const double d = angle_between(normalize(c->brush.center), sp.origin) * R;
                if (d > 600.0 + c->brush.radius_km) continue;
                if (c->brush.kind == BrushKind::Raise) ++raised;
                else if (c->brush.kind == BrushKind::Lower) ++lowered;
                else ++other;
            }
            for (const RecordedCommand &rc : sim.command_log()) {
                const Command &c = rc.command;
                const double d = angle_between(normalize(c.brush.center), sp.origin) * R;
                if (c.type == CommandType::Act && d <= 900.0) {
                    if (c.act == static_cast<int32_t>(ActKind::VolcanicAge)) ++ages;
                    else if (c.act == static_cast<int32_t>(ActKind::Comet)) ++comets;
                }
            }
            const int strokes = raised + lowered + other;
            if (ages > 0)
                cs.push_back({"hand", "Your volcanic age",
                              std::string("The volcanic age you began nearby raised a basalt plateau of ") +
                                  thousands(acts::kProvinceHeightM) + " m here; its lava has long since weathered into the land.",
                              true, true});
            if (strokes >= 3)
                cs.push_back({"hand", "Land you shaped",
                              "You worked this land with " + thousands(strokes) + " brush strokes" +
                                  (raised > lowered ? ", mostly raising it" : lowered > raised ? ", mostly lowering it" : "") +
                                  ": the hills and coasts here are partly yours.",
                              true, true});
            if (comets > 0 && ages == 0 && strokes < 3)
                cs.push_back({"hand", "Your comet",
                              "A comet you sent struck within 900 km of here, long ago.", true, true});
        }
        if (!pp.tidally_locked)
            cs.push_back({"steady", steady >= 0.5 ? "A steady sky" : "A wandering tilt",
                          steady >= 0.5 ? "Your moon has held the tilt steady for billions of years, so these seasons are "
                                          "the ones the species' ancestors knew."
                                        : "With no moon to hold it, the tilt has wandered, and the climate here has "
                                          "swung with it: the species is used to change.",
                          steady >= 0.5, true});
    }

    // The milestones, in time order.
    const std::string life_where = std::string(shore_route ? "a warm, shallow coast at " : "deep-sea vents at ") + place_text(cradle);
    {
        Milestone m;
        m.kind = MilestoneKind::World;
        m.years = t0;
        m.place = cradle;
        m.planet_scale = true;
        m.title = "The world you built";
        m.where = "the whole planet";
        m.cause = life.present()
                      ? "Its size, star, orbit, tilt and moon are set, and life has already begun in the sea."
                      : "Its size, star, orbit, tilt and moon are set. Nothing lives here yet.";
        h.milestones.push_back(m);
    }
    {
        Milestone m;
        m.kind = MilestoneKind::FirstLife;
        m.years = plan.first_life_years;
        m.place = cradle;
        m.title = "First life";
        m.where = life_where;
        m.cause = std::string(life.present() ? "It began while you were still building, " : "The chemistry finished ") +
                  (shore_route ? "where low coast meets mild water (" : "where the planet's inner heat warms the deep (") +
                  fmt("%.0f", odds.sea_temperature_c) + " °C seas" +
                  (shore_route && tide > 0.1 ? ", and your moon's tides leave pools" : "") +
                  "): the best cradle on the planet.";
        h.milestones.push_back(m);
    }
    {
        Milestone m;
        m.kind = MilestoneKind::Oxygen;
        m.years = t_oxygen;
        m.place = cradle;
        m.planet_scale = true;
        m.title = "Oxygen fills the air";
        m.where = "the whole planet, first in the sunlit shallows";
        m.cause = "Life in the shallow seas learned to split water and breathe out oxygen. " +
                  fmt("%.1f", 100.0 * f.shelf_share) + "% of your sea is sunlit shelf (Earth: about 7.5%), so it took " +
                  years_text(t_oxygen - plan.first_life_years) + " after first life (Earth: about 1.4 billion). The air "
                  "thickened from " + fmt("%.2f", h.pressure_before_bar) + " to " + fmt("%.2f", h.pressure_after_bar) + " bar.";
        h.milestones.push_back(m);
    }
    {
        Milestone m;
        m.kind = MilestoneKind::LifeAshore;
        m.years = t_ashore;
        m.place = g.center(landing);
        m.title = "Life comes ashore";
        m.where = "a " + land_words(f.rain_mm[landing], f.temp_c[landing]) + " coast at " + place_text(m.place);
        m.cause = "Oxygen made an ozone layer, and life could leave the water. It took hold first where plants grow "
                  "best: " + thousands(f.rain_mm[landing]) + " mm of rain and " + fmt("%.0f", f.temp_c[landing]) +
                  " °C a year. " +
                  (steady >= 0.5 ? "Your moon kept the climate steady, so it came sooner. "
                                 : "Without a moon to steady the tilt, it came later. ") +
                  "From there it greened the land, fast over fertile ground and slowly across deserts, ice and sea.";
        h.milestones.push_back(m);
    }
    {
        Milestone m;
        m.kind = MilestoneKind::ToolUsers;
        m.years = t_end;
        m.place = sp.origin;
        m.title = "The first tool users";
        m.where = "a " + land_words(home.annual_precipitation_mm, home.annual_temperature_c) + " land at " +
                  place_text(sp.origin);
        std::vector<std::string> mix{"food (" + thousands(home.annual_precipitation_mm) + " mm of rain, " +
                                     fmt("%.0f", home.annual_temperature_c) + " °C)"};
        if (mosaic[origin] >= 0.4f) mix.push_back("forest beside open land");
        if (f.sea_km[origin] <= 300.0) mix.push_back("a coast within reach");
        if (dry_near[origin]) mix.push_back("a dry plain nearby");
        if (mildness(home.annual_temperature_c) >= 0.6) mix.push_back("a climate neither too hot nor too cold");
        std::string listed;
        for (size_t k = 0; k < mix.size(); ++k)
            listed += (k == 0 ? "" : k + 1 == mix.size() ? " and " : ", ") + mix[k];
        m.cause = chosen ? "You chose where they begin: the " + sp.start_kind + ". Life had " +
                                years_text(t_end - land_arrival[origin]) + " to grow here, and the people begin with what it offers: " +
                                listed + "."
                         : "Life had " + years_text(t_end - land_arrival[origin]) +
                               " to grow rich here. Of all the land where life had long been established, this place had the best "
                               "mix of " + listed + ".";
        h.milestones.push_back(m);
    }
    h.film = plan_film(*survey, start_reading, sp, sim.params().tidally_locked);
    if (past.any()) {
        // What has happened stays as it was told.
        const EonHistory &was = sim.eon();
        for (Milestone &m : h.milestones) {
            const ChapterKind k = m.kind == MilestoneKind::ToolUsers ? ChapterKind::ToolUsers : static_cast<ChapterKind>(m.kind);
            if (past.done(k)) m = past.milestone(m.kind);
        }
        h.commit_years = was.commit_years;
        h.seeds = was.seeds;
        if (past.done(ChapterKind::Oxygen)) {
            h.shelf_share = was.shelf_share;
            h.pressure_before_bar = was.pressure_before_bar;
            h.pressure_after_bar = was.pressure_after_bar;
        }
    }
    plan.end_years = t_end;
    plan.valid = true;
    return plan;
}

// --- Saving ---------------------------------------------------------------------------

void StorySeed::save(ByteWriter &w) const {
    w.put_string(id);
    w.put_string(title);
    w.put_string(text);
    w.put<uint8_t>(advantage ? 1 : 0);
}

bool StorySeed::load(ByteReader &r) {
    uint8_t a = 0;
    if (!r.get_string(id, 64) || !r.get_string(title, 4096) || !r.get_string(text, 1 << 14) || !r.get(a)) return false;
    advantage = a != 0;
    return true;
}

void Milestone::save(ByteWriter &w) const {
    w.put(static_cast<int32_t>(kind));
    w.put(years);
    put_vec(w, place);
    w.put<uint8_t>(planet_scale ? 1 : 0);
    w.put_string(title);
    w.put_string(where);
    w.put_string(cause);
}

bool Milestone::load(ByteReader &r) {
    int32_t k = 0;
    uint8_t ps = 0;
    if (!r.get(k) || !r.get(years) || !get_vec(r, place) || !r.get(ps) || !r.get_string(title, 4096) ||
        !r.get_string(where, 4096) || !r.get_string(cause, 1 << 14))
        return false;
    if (k < 0 || k > kLastMilestoneKind || !std::isfinite(years)) return false;
    kind = static_cast<MilestoneKind>(k);
    planet_scale = ps != 0;
    return true;
}

void FilmBeat::save(ByteWriter &w) const {
    w.put(hardship);
    w.put(feature);
    w.put(score);
    put_vec(w, place);
    w.put_string(title);
    w.put_string(where);
    w.put_string(cause);
}

bool FilmBeat::load(ByteReader &r) {
    return r.get(hardship) && r.get(feature) && r.get(score) && get_vec(r, place) && r.get_string(title, 4096) &&
           r.get_string(where, 4096) && r.get_string(cause, 1 << 14) && hardship >= 0 && hardship < kHardshipCount &&
           feature >= 0 && feature < 8 && std::isfinite(score);
}

void FilmDial::save(ByteWriter &w) const {
    w.put_string(name);
    w.put(value);
    w.put_string(story);
}

bool FilmDial::load(ByteReader &r) {
    return r.get_string(name, 256) && r.get(value) && r.get_string(story, 1 << 14) && std::isfinite(value);
}

void FilmPlan::save(ByteWriter &w) const {
    w.put<uint32_t>(static_cast<uint32_t>(beats.size()));
    for (const FilmBeat &b : beats) b.save(w);
    w.put<uint32_t>(static_cast<uint32_t>(dials.size()));
    for (const FilmDial &d : dials) d.save(w);
    w.put(time_years);
    w.put_string(choice_title);
    w.put_string(choice_text);
}

bool FilmPlan::load(ByteReader &r) {
    uint32_t n = 0;
    if (!r.get(n) || n > 16) return false;
    beats.resize(n);
    for (FilmBeat &b : beats)
        if (!b.load(r)) return false;
    if (!r.get(n) || n > 16) return false;
    dials.resize(n);
    for (FilmDial &d : dials)
        if (!d.load(r)) return false;
    return r.get(time_years) && std::isfinite(time_years) && r.get_string(choice_title, 4096) &&
           r.get_string(choice_text, 1 << 14);
}

void Chapter::save(ByteWriter &w) const {
    w.put(static_cast<int32_t>(kind));
    w.put(years);
    put_vec(w, place);
    put_vec(w, from);
    put_vec(w, to);
    w.put<uint8_t>(planet_scale ? 1 : 0);
    w.put(habitat);
    w.put(detail);
    w.put(amount);
    w.put(share);
    w.put(ice_share);
    w.put_string(title);
    w.put_string(where);
    w.put_string(cause);
}

bool Chapter::load(ByteReader &r) {
    int32_t k = 0;
    uint8_t ps = 0;
    if (!r.get(k) || !r.get(years) || !get_vec(r, place) || !get_vec(r, from) || !get_vec(r, to) || !r.get(ps) || !r.get(habitat) ||
        !r.get(detail) || !r.get(amount) || !r.get(share) || !r.get(ice_share) || !r.get_string(title, 4096) ||
        !r.get_string(where, 4096) || !r.get_string(cause, 1 << 14))
        return false;
    if (k < 0 || k > kLastChapterKind || habitat < 0 || habitat >= kBiomeCount || detail < 0 || detail > 3 || !std::isfinite(years) ||
        !std::isfinite(amount) || !(amount >= 0.0 && amount < 100.0) || !std::isfinite(share) || !std::isfinite(ice_share))
        return false;
    kind = static_cast<ChapterKind>(k);
    planet_scale = ps != 0;
    return true;
}

void EonHistory::save(ByteWriter &w) const {
    w.put(commit_years);
    w.put<uint32_t>(static_cast<uint32_t>(milestones.size()));
    for (const Milestone &m : milestones) m.save(w);
    film.save(w);
    w.put<uint32_t>(static_cast<uint32_t>(seeds.size()));
    for (const StorySeed &s : seeds) s.save(w);
    w.put_array(arrival_myr);
    w.put(oxygen_years);
    w.put(shelf_share);
    w.put(pressure_before_bar);
    w.put(pressure_after_bar);
    w.put<uint32_t>(static_cast<uint32_t>(chapters.size()));
    for (const Chapter &c : chapters) c.save(w);
    w.put_array(survival);
}

bool EonHistory::load(ByteReader &r, size_t coarse_cells, uint32_t version) {
    uint32_t n = 0;
    if (!r.get(commit_years) || !std::isfinite(commit_years) || !r.get(n) || n > 64) return false;
    milestones.resize(n);
    for (Milestone &m : milestones)
        if (!m.load(r)) return false;
    if (!film.load(r)) return false;
    if (!r.get(n) || n > 64) return false;
    seeds.resize(n);
    for (StorySeed &s : seeds)
        if (!s.load(r)) return false;
    if (!r.get_array(arrival_myr, coarse_cells)) return false;
    if (!arrival_myr.empty() && arrival_myr.size() != coarse_cells) return false;
    if (!r.get(oxygen_years) || !r.get(shelf_share) || !r.get(pressure_before_bar) || !r.get(pressure_after_bar)) return false;
    chapters.clear();
    survival.clear();
    if (version < 54) return true;
    if (!r.get(n) || n > 16) return false;
    chapters.resize(n);
    for (size_t i = 0; i < chapters.size(); ++i) {
        if (!chapters[i].load(r)) return false;
        if (i > 0 && (chapters[i].kind <= chapters[i - 1].kind || chapters[i].years < chapters[i - 1].years)) return false;
    }
    return r.get_array(survival, coarse_cells) && (survival.empty() || survival.size() == coarse_cells);
}

void Circumstance::save(ByteWriter &w) const {
    w.put_string(id);
    w.put_string(title);
    w.put_string(text);
    w.put<uint8_t>(advantage ? 1 : 0);
    w.put<uint8_t>(your_choice ? 1 : 0);
}

bool Circumstance::load(ByteReader &r) {
    uint8_t a = 0, y = 0;
    if (!r.get_string(id, 64) || !r.get_string(title, 4096) || !r.get_string(text, 1 << 14) || !r.get(a) || !r.get(y))
        return false;
    advantage = a != 0;
    your_choice = y != 0;
    return true;
}

void Species::save(ByteWriter &w) const {
    w.put(emerged_years);
    w.put(origin_cell);
    put_vec(w, origin);
    w.put_string(name);
    w.put(region_km);
    w.put<uint32_t>(static_cast<uint32_t>(circumstances.size()));
    for (const Circumstance &c : circumstances) c.save(w);
    w.put(plain_cell);
    put_vec(w, plain);
    w.put(plain_rain_mm);
    w.put(grain_need_mm);
    w.put_string(plain_where);
    w.put<uint8_t>(start_chosen ? 1 : 0);
    w.put(start_difficulty);
    w.put_string(start_kind);
}

bool Species::load(ByteReader &r, size_t fine_cells) {
    uint32_t n = 0;
    if (!r.get(emerged_years) || !r.get(origin_cell) || !get_vec(r, origin) || !r.get_string(name, 256) ||
        !r.get(region_km) || !r.get(n) || n > 64)
        return false;
    circumstances.resize(n);
    for (Circumstance &c : circumstances)
        if (!c.load(r)) return false;
    uint8_t chosen = 0;
    if (!r.get(plain_cell) || !get_vec(r, plain) || !r.get(plain_rain_mm) || !r.get(grain_need_mm) ||
        !r.get_string(plain_where, 4096) || !r.get(chosen) || !r.get(start_difficulty) ||
        !r.get_string(start_kind, 256) || !std::isfinite(start_difficulty))
        return false;
    start_chosen = chosen != 0;
    const auto in = [&](int32_t c) { return c >= -1 && c < static_cast<int32_t>(fine_cells); };
    return in(origin_cell) && in(plain_cell) && std::isfinite(emerged_years) && std::isfinite(region_km) &&
           region_km >= 0.0 && std::isfinite(plain_rain_mm) && std::isfinite(grain_need_mm) &&
           (!present() || origin_cell >= 0);
}

}  // namespace societas
