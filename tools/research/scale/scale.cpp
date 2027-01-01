#include "common.h"

int main(int argc, char **argv) {
    if (argc != 3 || (std::string(argv[1]) != "7" && std::string(argv[1]) != "9")) {
        std::fprintf(stderr, "usage: society_scale 7|9 new-output-prefix\n");
        return 2;
    }
    const std::string prefix = argv[2];
    set_parallel_threads(2);
    const auto worn = read_bytes("game/assets/terrain/worn_land.bin");
    if (!WornLand::use(worn.data(), worn.size())) return 3;
    Simulation sim;
    WorldConfig config;
    config.seed = std::atoi(argv[1]);
    config.use_presets = true;
    config.grid_level = 8;
    config.climate_level = 8 - kClimateLevelOffset;
    std::string error;
    if (!sim.create(config, error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 3;
    }
    sim.apply(Command::of(CommandType::Commit));
    if (!sim.locked() || !sim.begin_dawn({true, true, true, true})) return 3;
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));

    const double first = sim.era_years();
    const Society &s = sim.society();
    std::puts("year,cpu_s,peak_mib,pop,groups,capacity,contacts,links,routes,record,annals,events,dead,hunger_dead,hash");
    for (int year = 0; year <= 1000; year += 50) {
        const double t = cpu();
        while (sim.era_years() - first < year - 1e-6) {
            if (sim.paused()) sim.apply(Command::set_paused(false));
            const double before = sim.era_years();
            sim.step();
            if (sim.era_years() <= before) return 3;
        }
        const double elapsed = cpu() - t;
        std::printf("%d,%.6f,%.2f,%.0f,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%.2f,%.2f,%016llx\n",
                    year, elapsed, peak(), s.population(), s.groups.size(), s.groups.capacity(), s.contacts.size(),
                    s.links.size(), s.routes.size(), s.record.size(), s.annals.size(), s.dawn.events.size(),
                    s.dawn.counts.dead, s.dawn.counts.died, static_cast<unsigned long long>(sim.state_hash()));
        std::fflush(stdout);
        if (year >= 500 && year % 250 == 0) {
            if (!write_new(prefix + "-" + std::to_string(year) + ".societas", sim.save())) return 4;
        }
    }
}
