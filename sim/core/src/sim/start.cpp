#include "societas/sim/start.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "societas/climate/climate.h"
#include "societas/sim/eon.h"
#include "societas/sim/peoples.h"
#include "societas/sim/simulation.h"
#include "societas/util/half.h"
#include "society_internal.h"

namespace societas {

double start_mana_scale(double difficulty) {
    const double t = std::clamp((difficulty - start::kEasyDifficulty) / (start::kHardDifficulty - start::kEasyDifficulty), 0.0, 1.0);
    return 1.0 + (start::kManaScaleMax - 1.0) * t;
}

double start_opening_mana(double difficulty) {
    const double t = std::clamp((difficulty - start::kEasyDifficulty) / (start::kHardDifficulty - start::kEasyDifficulty), 0.0, 1.0);
    return society::kStartMana + start::kOpeningManaMax * t * t;
}

std::vector<OpeningBand> opening_bands(SocietyWorld &world, int origin, bool chosen) {
    std::vector<int> cells{origin};
    for (int b = 1; b < people::kStartBands; ++b) {
        int best = -1;
        double best_k = 0.0;
        for (const int c : world.rings(origin, 2)) {
            const LandYield &y = world.land(c);
            if (!y.land || !y.settle || std::find(cells.begin(), cells.end(), c) != cells.end()) continue;
            if (y.forage > best_k) {
                best_k = y.forage;
                best = c;
            }
        }
        if (best >= 0) cells.push_back(best);
    }
    const double shares[3] = {0.5, 0.25, 0.25};
    std::vector<OpeningBand> out;
    for (size_t i = 0; i < cells.size(); ++i) {
        const LandYield &y = world.land(cells[i]);
        OpeningBand b;
        b.cell = cells[i];
        const double want = people::kStartPopulation * shares[std::min<size_t>(i, 2)];
        b.population = std::max(people::kMinGroup, std::min(want, people::kStartShareOfLand * y.forage));
        double stores_years = 0.0;
        detail::survival_opening(world, b.cell, b.survival, stores_years, b.winter, chosen);
        b.stores = b.population * stores_years;
        out.push_back(b);
    }
    return out;
}

namespace {

std::string lower(std::string s) {
    for (char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// What the place is, in the player's words: the biome, and what its water and
// height add.
std::string kind_words(SocietyWorld &world, int cell) {
    const LandYield &y = world.land(cell);
    const double high = world.elevation()[cell] - world.sea();
    const std::string biome = lower(biome_name(y.biome));
    const Drainage &d = world.drainage();
    if (y.biome == kBiomeIceSheet) return "ice sheet";
    if (y.temp_c < 0.0 && y.coast) return "polar coast";
    if (y.coast && y.river) return "river mouth on the " + biome;
    if (high > 1500.0 && (y.biome == kBiomeColdDesert || y.biome == kBiomeTemperateDesert || y.biome == kBiomeHotDesert))
        return "high desert";
    if (high > 1500.0 && y.biome == kBiomeGrassland) return "high steppe";
    if (high > 1500.0 && y.river) return "mountain valley";
    if (high > 1500.0) return "mountain " + biome;
    if (y.river && d.floodplain_share(cell) > 0.05) return "river valley";
    if (y.coast) return "coast on the " + biome;
    if (y.lake_shore) return "lake shore on the " + biome;
    return biome;
}

std::string km_words(double km) {
    return km < 1.5 ? "right beside it" : thousands(std::max(1.0, std::round(km))) + " km away";
}

}  // namespace

StartAssessor::StartAssessor(const Simulation &sim, std::shared_ptr<const HardshipSurvey> survey)
    : owned_(std::make_unique<SocietyWorld>()), survey_(std::move(survey)) {
    // The normals the commit will freeze: the climate as the eons will leave it.
    const auto grid = sim.grid_ptr();
    const int n = grid->cell_count();
    const double sea = sim.params().ocean_level_m;
    std::vector<uint16_t> temp, rain;
    sim.settled_land_normals(temp, rain);
    owned_->build(grid, sim.elevation(), sea, sim.params().radius_km, sim.config().seed, temp, rain, {0.0, 0.0, 1.0},
                  with_guides(sim.craft().guides, sim.elevation()), {});
    owned_->set_ore_rule(sim.config().ore_rule);
    // The riches the player placed are there from the start.
    Society endowed;
    endowed.play.edits = endowment_edits(sim.craft(), *grid, sim.elevation(), sea, sim.params().radius_km, 1);
    owned_->set_sources(source_edits(endowed));
    world_ = owned_.get();
    memo_.assign(n, -1);
    fresh_.assign(n, 0);
}

StartAssessor::StartAssessor(SocietyWorld &world, std::shared_ptr<const HardshipSurvey> survey)
    : world_(&world), survey_(std::move(survey)) {
    memo_.assign(world.grid().cell_count(), -1);
    fresh_.assign(world.grid().cell_count(), 0);
}

// The nearest fresh water within `reach_km` by straight line, and what it is.
// Snow and ice count where the year's mean is below freezing: a band melts
// them over its fire (the cold lands' camps do).
double StartAssessor::fresh_within(int cell, double reach_km, std::string *source) {
    SocietyWorld &w = *world_;
    const HexGrid &g = w.grid();
    const Drainage &d = w.drainage();
    const LandYield &here = w.land(cell);
    if (here.land && here.temp_c <= 0.0) {
        if (source) *source = "snow and ice, melted over a fire";
        return 0.0;
    }
    const double cell_km = 1.0746 * std::sqrt(4.0 * kPi / g.cell_count()) * w.radius_km();
    const int rings = std::max(1, static_cast<int>(std::ceil(reach_km / cell_km)) + 1);
    double best = std::numeric_limits<double>::infinity();
    std::string what;
    for (const int c : w.rings(cell, rings)) {
        if (!d.land[c]) continue;
        uint8_t &known = fresh_[c];
        if (known == 0) {
            const LandYield &y = w.land(c);
            known = ((y.river && !d.lake[c]) || (d.lake[c] && !y.salt)) ? 2 : 1;
        }
        if (known != 2) continue;
        const double km = c == cell ? 0.0 : w.distance_km(cell, c);
        if (km < best) {
            best = km;
            what = d.lake[c] ? "a lake" : "a river";
        }
    }
    if (source) *source = what;
    return best;
}

StartAssessor::Floor StartAssessor::floor_of(int cell) {
    Floor f;
    SocietyWorld &w = *world_;
    f.land = w.drainage().land[cell] != 0;
    if (!f.land) return f;
    const LandYield &y = w.land(cell);
    f.settle = y.settle;
    if (!f.settle) return f;
    f.water_km = fresh_within(cell, start::kWaterWalkKm, &f.water_source);
    f.water_ok = std::isfinite(f.water_km) && f.water_km <= start::kWaterWalkKm;
    f.food = opening_band_food(w, cell);
    f.food_ok = f.food >= start::kFoodFloor;
    return f;
}

bool StartAssessor::passes(int cell) {
    if (cell < 0 || cell >= static_cast<int>(memo_.size())) return false;
    int8_t &m = memo_[cell];
    if (m < 0) {
        const Floor f = floor_of(cell);
        m = f.land && f.settle && f.water_ok && f.food_ok ? 1 : 0;
    }
    return m == 1;
}

int StartAssessor::nearest_valid(int cell, double *km) {
    SocietyWorld &w = *world_;
    const HexGrid &g = w.grid();
    const int n = g.cell_count();
    std::vector<int> seen_at(n, -1);
    std::vector<int> frontier{cell}, next;
    seen_at[cell] = 0;
    // A place just over the floor can fall under it once the eons have warmed
    // the air a little, so a place offered or picked for the player is the
    // nearest with a margin (start::kFoodMargin); a bare pass only when no
    // place nearby has one.
    int best = -1, bare = -1;
    double best_km = std::numeric_limits<double>::infinity(), bare_km = best_km;
    const double cell_km = 1.0746 * std::sqrt(4.0 * kPi / n) * w.radius_km();
    for (int ring = 0; ring <= start::kSearchCells && !frontier.empty(); ++ring) {
        // Cells in a later ring are never closer than the ring before it by
        // more than a cell's width: stop once the best is clearly nearer.
        if (best >= 0 && ring * cell_km * 0.8 > best_km) break;
        for (const int c : frontier) {
            if (passes(c)) {
                const double d = w.distance_km(cell, c);
                if (d < bare_km) {
                    bare_km = d;
                    bare = c;
                }
                if (d < best_km && floor_of(c).food >= start::kFoodFloor + start::kFoodMargin) {
                    best_km = d;
                    best = c;
                }
            }
            for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
                const int k = g.neighbor(e);
                if (seen_at[k] >= 0) continue;
                seen_at[k] = ring + 1;
                next.push_back(k);
            }
        }
        frontier.swap(next);
        next.clear();
    }
    if (best < 0) {
        best = bare;
        best_km = bare_km;
    }
    if (km) *km = best_km;
    return best;
}

std::vector<uint8_t> StartAssessor::floor_map(int width, int height) {
    std::vector<uint8_t> out(static_cast<size_t>(width) * height * 2, 0);
    SocietyWorld &w = *world_;
    const HexGrid &g = w.grid();
    for (int y = 0; y < height; ++y) {
        const double lat = kPi * (0.5 - (y + 0.5) / height);
        for (int x = 0; x < width; ++x) {
            const double lon = kTwoPi * ((x + 0.5) / width - 0.5);
            const int cell = g.cell_at({std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)});
            if (!passes(cell)) continue;
            const size_t at = 2 * (static_cast<size_t>(y) * width + x);
            out[at] = static_cast<uint8_t>(std::lround(255.0 * std::clamp(opening_band_food(w, cell), 0.0, 1.0)));
            out[at + 1] = 255;
        }
    }
    return out;
}

StartReading StartAssessor::read(const Vec3 &direction) {
    StartReading r;
    SocietyWorld &w = *world_;
    const HexGrid &g = w.grid();
    r.cell = g.cell_at(direction);
    r.place = g.center(r.cell);
    r.region = region_name(w.seed(), r.place) + " · " + place_text(r.place);
    r.area = survey_->area(r.place);
    r.area_grid = survey_->grid;
    r.mana_scale = start_mana_scale(r.area.difficulty);
    r.opening_mana = start_opening_mana(r.area.difficulty);
    const Floor f = floor_of(r.cell);
    r.land = f.land;
    if (!f.land) {
        r.failure = "This is the sea. The first people need land to begin on.";
        r.kind = "sea";
        return r;
    }
    r.kind = kind_words(w, r.cell);
    const LandYield &y = w.land(r.cell);
    if (!f.settle) {
        r.failure = y.biome == kBiomeIceSheet || y.temp_c <= -4.0
                        ? "Ice and snow all year, and nothing that grows: a band cannot find food here."
                        : "This ground is a lake: a band cannot camp on it.";
        r.food_text = "no wild food";
        r.water_text = "";
    } else {
        r.water_km = f.water_km;
        r.water_source = f.water_source;
        r.water_ok = f.water_ok;
        r.food_share = f.food;
        r.food_ok = f.food_ok;
        if (f.water_ok) {
            r.water_text = "Fresh water: " + (f.water_source.empty() ? std::string("snow and ice") : f.water_source) + ", " +
                           km_words(f.water_km) + ".";
        } else {
            std::string source;
            const double far = fresh_within(r.cell, 600.0, &source);
            r.water_km = far;
            r.water_text = std::isfinite(far) ? "Fresh water is " + thousands(std::round(far)) + " km away (" + source +
                                                    "); a band can walk " + thousands(start::kWaterWalkKm) + " km."
                                              : "There is no fresh water within 600 km; a band can walk " +
                                                    thousands(start::kWaterWalkKm) + " km.";
        }
        r.food_text = "In a bad year (one in twenty) wild food feeds " + thousands(std::round(100.0 * f.food)) +
                      "% of the band's need; they need " + thousands(std::round(100.0 * start::kFoodFloor)) + "%.";
        if (!f.water_ok && !f.food_ok)
            r.failure = "Fails on water and food. " + r.water_text + " " + r.food_text;
        else if (!f.water_ok)
            r.failure = "Fails on water. " + r.water_text;
        else if (!f.food_ok)
            r.failure = "Fails on food. " + r.food_text;
    }
    r.passes = f.land && f.settle && f.water_ok && f.food_ok;
    if (!r.passes) {
        double km = 0.0;
        const int near = nearest_valid(r.cell, &km);
        if (near >= 0) {
            r.has_nearest = true;
            r.nearest_cell = near;
            r.nearest = g.center(near);
            r.nearest_km = km;
            r.nearest_text = "The nearest place that passes is " + thousands(std::max(1.0, std::round(km))) + " km " +
                             bearing_text(r.place, r.nearest) + ": " + w.place_of(near) + ".";
        } else {
            r.nearest_text = "No place within " + thousands(std::round(start::kSearchCells * 28.0)) + " km passes.";
        }
        return r;
    }
    // What the people will start with.
    const std::vector<OpeningBand> bands = opening_bands(w, r.cell, true);
    double people = 0.0, stores = 0.0, winter = 0.0;
    for (const OpeningBand &b : bands) {
        people += b.population;
        stores += b.stores;
        winter = std::max(winter, b.winter);
    }
    r.begins.push_back({"People", detail::people_words(people) + " in " + thousands(static_cast<double>(bands.size())) +
                                      " bands of foragers, with " + thousands(std::round(12.0 * stores / people * 10.0) / 10.0) +
                                      " months of food in hand."});
    r.begins.push_back({"Water", r.water_text});
    const double water_share = y.forage > 0.0 ? y.forage_water / y.forage : 0.0;
    r.begins.push_back({"Food", std::string(water_share > 0.5 ? "Mostly fish, shellfish and fowl from the water" :
                                            water_share > 0.15 ? "Wild plants and game, and fish from the water" :
                                                                  "Wild plants and game") +
                                    ". " + r.food_text});
    r.begins.push_back({"Warmth", winter > 0.9 ? "Winters here are brutal: they carry extra food for them, and without fuel, hides and shelter in time they will not last."
                                  : winter > 0.35 ? "Winters here are hard: they carry extra food for them, and must bank their shelters and keep a fire."
                                  : winter > 0.15 ? "Winters are cool: a hearth and some shelter will see them through."
                                                  : "The cold is mild; they need little more than shelter."});
    r.begins.push_back({"Shelter", "Carried shelters; they sleep where the band stops."});
    // Salt, stone & ore, and neighbours. Tell the player honestly what lies near and what must be traded for.
    r.begins.push_back({"Salt", r.area.readings[kSaltAccess].cause + (r.area.readings[kSaltAccess].place.empty()
                                                                       ? std::string()
                                                                       : " (" + r.area.readings[kSaltAccess].place + ")")});
    {
        const double cell_km = 1.0746 * std::sqrt(4.0 * kPi / g.cell_count()) * w.radius_km();
        const int near_rings = std::max(2, static_cast<int>(std::ceil(220.0 / cell_km)));
        const int trade_rings = std::max(near_rings + 1, static_cast<int>(std::ceil(650.0 / cell_km)));
        uint32_t near_ore = 0, trade_ore = 0;
        for (const int c : w.rings(r.cell, trade_rings)) {
            if (!w.drainage().land[c]) continue;
            const auto rock = w.outcrop(c);
            if (!economy::is_mineral(rock.good)) continue;
            const double d = w.distance_km(r.cell, c);
            if (d <= 220.0) near_ore |= 1u << rock.good;
            else if (d <= 650.0) trade_ore |= 1u << rock.good;
        }
        auto list_ores = [](uint32_t mask) {
            std::vector<std::string> names;
            for (const int k : {economy::kCopper, economy::kIron, economy::kTin, economy::kCoal, economy::kLead,
                                economy::kSilver, economy::kGold, economy::kObsidian, economy::kLodestone, economy::kSulfur})
                if ((mask >> k) & 1u) names.push_back(economy::good_name(k));
            std::string out;
            for (size_t i = 0; i < names.size(); ++i)
                out += (i ? (i + 1 == names.size() ? " and " : ", ") : "") + names[i];
            return out;
        };
        const uint32_t only_trade = trade_ore & ~near_ore;
        std::string ore_text;
        if (near_ore) ore_text = "Near the homeland: " + list_ores(near_ore) + ".";
        else ore_text = "No metal or coal beds lie close to the homeland.";
        if (!((near_ore >> economy::kCopper) & 1u))
            ore_text += ((only_trade >> economy::kCopper) & 1u) ? " Copper lies within trading range."
                                                               : " No copper lies nearby; smiths will have to trade far for it.";
        if (only_trade) ore_text += " Within wider reach: " + list_ores(only_trade) + ".";
        r.begins.push_back({"Stone and ore", ore_text});
    }
    r.begins.push_back({"Neighbours", "None yet: no other people. " + r.area.readings[kIsolation].cause + "."});
    return r;
}

}  // namespace societas
