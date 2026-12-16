// Powers That Grow: mana earned and spent across a long game, with a player
// script that spends whenever it can (run with --no-skip). SOCIETAS_SEED
// (default 1), SOCIETAS_YEARS (default 1500), SOCIETAS_EVERY (default 100).
// The script: once a season, rain on the hungriest village while it can pay
// the price there (the price before Powers That Grow was flat). With
// SOCIETAS_POWERS=1 it also spends on a wet decade over the hungriest when it
// can pay for it, saving for one and raining only on places about to go
// hungry (under half a year's food) meanwhile; never on a blight or plague
// (they are not help). The income column is the yearly income's share of what was earned.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

double env_or(const char *name, double fallback) {
    const char *v = std::getenv(name);
    return v && *v ? std::atof(v) : fallback;
}

// The hungriest group (lowest food for the year ahead), the largest on a tie.
const Group *neediest(const Society &s) {
    const Group *best = nullptr;
    for (const Group &g : s.groups)
        if (!best || g.food_year < best->food_year - 1e-9 ||
            (std::fabs(g.food_year - best->food_year) <= 1e-9 && g.population > best->population))
            best = &g;
    return best;
}

}  // namespace

TEST_CASE("mana curve over a long game (diagnostic)" * doctest::skip()) {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = static_cast<uint64_t>(env_or("SOCIETAS_SEED", 1.0));
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double years = env_or("SOCIETAS_YEARS", 1500.0);
    const double every = env_or("SOCIETAS_EVERY", 100.0);
    const bool powers_on = env_or("SOCIETAS_POWERS", 0.0) > 0.5;
    double earned = 0.0, spent = 0.0, earned_all = 0.0, spent_all = 0.0, income0 = 0.0;
    int decades = 0;
    int casts = 0, refused = 0;
    double next_print = every;
    int64_t last_season = -1;
    const auto clock0 = std::chrono::steady_clock::now();
    std::printf("seed %llu\n", static_cast<unsigned long long>(cfg.seed));
    std::printf("%6s %10s %6s %8s %8s %8s %8s %5s %5s %7s\n", "year", "people", "groups", "earned", "income", "spent", "balance", "casts",
                "decs", "minutes");
    while (sim.era_years() < years) {
        const double m0 = sim.society().mana;
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
        const double m1 = sim.society().mana;
        if (m1 > m0) earned += m1 - m0;
        // The player: once a season, spend while anything can be bought.
        const Society &s = sim.society();
        if (s.season != last_season && !s.groups.empty()) {
            last_season = s.season;
            for (int tries = 0; tries < 8; ++tries) {
                const double before = sim.society().mana;
                const Group *g = neediest(sim.society());
                if (!g) break;
                const Vec3 at = sim.society_world().grid().center(g->cell);
                const double price = weather_cost(sim.society(), sim.society_world_mut(), WeatherTool::Rain, at, 0);
                if (before < price) break;
                if (powers_on) {
                    // Saves for a wet decade over the hungriest, unless they go hungry now.
                    const double decade = weather_cost(sim.society(), sim.society_world_mut(), WeatherTool::WetDecade, at, 0);
                    if (before < decade && g->food_year >= 0.5) break;
                    if (before >= decade) {
                        sim.apply(Command::climate(static_cast<int>(WeatherTool::WetDecade), at, 0));
                        if (sim.society().mana < before) {
                            spent += before - sim.society().mana;
                            ++decades;
                            continue;
                        }
                    }
                }
                sim.apply(Command::rain(at));
                const double after = sim.society().mana;
                if (after < before) {
                    spent += before - after;
                    ++casts;
                } else {
                    ++refused;
                    break;
                }
            }
        }
        const double age = sim.era_years();
        if (age < next_print) continue;
        next_print += every;
        earned_all += earned;
        spent_all += spent;
        const double minutes = std::chrono::duration<double>(std::chrono::steady_clock::now() - clock0).count() / 60.0;
        const double income = sim.society().income_total - income0;
        income0 = sim.society().income_total;
        std::printf("%6.0f %10.0f %6zu %8.1f %8.1f %8.1f %8.1f %5d %5d %7.1f\n", age, sim.society().population(), sim.society().groups.size(),
                    earned, income, spent, sim.society().mana, casts, decades, minutes);
        std::fflush(stdout);
        earned = spent = 0.0;
        casts = decades = 0;
    }
    std::printf("total: earned %.1f (income %.1f), spent %.1f, left %.1f, refused %d\n", earned_all + earned,
                sim.society().income_total, spent_all + spent, sim.society().mana, refused);
}
