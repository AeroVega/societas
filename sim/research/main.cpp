// The research runner (docs/research-station.md): one bounded, deterministic experiment on the
// simulation core, with no Godot. It prints JSON lines: progress while it runs, then the measurements.
//   societas_research --identity
//   societas_research --seed 1 --years 100 [--grid-level 6] [--sample-every 25] [--threads 2]
//       [--sow-people 1.45] [--split-crowding 1]  (research-only rules: people::ResearchRules)
//       [--metrics population,settlements,technology] [--data game/assets/terrain/worn_land.bin]
//       [--max-seconds n] [--max-memory-mb n] [--heartbeat]
//       [--stop-after-s n] [--stop-at-memory-mb n]
// --metrics also takes exploration, subsistence, cultures, supply and health (sim/research/instruments.h),
// which add the run's history and a state hash for each sample; and expansion, which adds the theoretical
// frontier and the screening figures (protocol 3). established adds the footholds a settled place holds, with
// expansion (protocol 4). mobility adds how people move, settle and part, and lets --rounds 1 and --fission 1 be
// set (protocol 6, sim/mobility.h).
// early adds what the first centuries looked like, and takes --dawn ground, ground+branch, ground+gradual, all or refined: an
// experimental world (protocol 7, sim/dawn.h, level 8 only).
// --save-start, --save-end: also write the world as a save the game can open (tools/dawn-demo.ps1), as it stands when
// its people appear and at the last year.
// --audit <prefix>: with --dawn, also write <prefix>-communities.csv, -looks.csv, -seasons.csv and -land.csv (sim/research/audit.h).
// --heartbeat: stop unless a line arrives on stdin at least every 10 s (the worker's dead man's switch).
// --stop-after-s, --stop-at-memory-mb: past these, stop at once and give the samples taken so far, with
// "stopped" saying why. The --max- limits end the process and give nothing.
// Exit codes: 0 done, 2 bad arguments, 3 bad data or world, 4 heartbeat lost, 5 time limit, 6 memory limit.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "audit.h"
#include "early.h"
#include "instruments.h"
#include "societas/sim/carved.h"
#include "societas/sim/simulation.h"
#include "societas/util/binary_io.h"
#include "societas/util/parallel.h"
#include "societas_research_info.h"

// After the simulation's headers: windows.h defines `far` and `near`, which are names there.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
// psapi.h needs windows.h first.
#include <psapi.h>
#else
#include <sys/resource.h>
#endif

using namespace societas;

namespace {

constexpr int kProtocolVersion = 7;  // the newest the runner accepts (protocol.py's VERSION)

struct Options {
    bool identity = false, heartbeat = false;
    long long seed = -1, years = 0, sample_every = 0, grid_level = 6, threads = 1;
    long long max_seconds = 0, max_memory_mb = 0;
    long long stop_after_s = 0, stop_at_memory_mb = 0;
    bool population = false, settlements = false, technology = false;
    bool exploration = false, subsistence = false, cultures = false, supply = false, health = false, expansion = false;
    bool established = false, adoption = false, mobility = false, early = false;
    bool instruments() const { return exploration || subsistence || cultures || supply || health || expansion || established || adoption || mobility || early; }
    people::ResearchRules rules;
    dawn::Rules dawn;
    std::string data = "game/assets/terrain/worn_land.bin", save_start, save_end, audit;
};

[[noreturn]] void fail(int code, const std::string &why) {
    std::fprintf(stderr, "societas_research: %s\n", why.c_str());
    std::fflush(stdout);
    std::_Exit(code);  // the watchdog calls this too: no static destructors under a running simulation
}

long long whole(const char *flag, const char *text, long long least, long long most) {
    char *end = nullptr;
    const long long v = std::strtoll(text, &end, 10);
    if (!*text || *end || v < least || v > most)
        fail(2, std::string(flag) + " takes a whole number from " + std::to_string(least) + " to " + std::to_string(most));
    return v;
}

double real(const char *flag, const char *text) {
    char *end = nullptr;
    const double v = std::strtod(text, &end);
    if (!*text || *end || !std::isfinite(v)) fail(2, std::string(flag) + " takes a number");
    return v;
}

Options parse(int argc, char **argv) {
    Options o;
    std::string metrics = "population,settlements,technology";
    for (int i = 1; i < argc; ++i) {
        const std::string flag = argv[i];
        if (flag == "--identity") {
            o.identity = true;
            continue;
        }
        if (flag == "--heartbeat") {
            o.heartbeat = true;
            continue;
        }
        if (i + 1 >= argc) fail(2, "unknown argument or missing value: " + flag);
        const char *value = argv[++i];
        if (flag == "--seed") o.seed = whole("--seed", value, 0, (1LL << 53) - 1);
        else if (flag == "--years") o.years = whole("--years", value, 1, 2000);
        else if (flag == "--sample-every") o.sample_every = whole("--sample-every", value, 1, 2000);
        else if (flag == "--grid-level") o.grid_level = whole("--grid-level", value, 5, 8);
        else if (flag == "--threads") o.threads = whole("--threads", value, 1, 2);
        else if (flag == "--max-seconds") o.max_seconds = whole("--max-seconds", value, 1, 3600);
        else if (flag == "--max-memory-mb") o.max_memory_mb = whole("--max-memory-mb", value, 64, 4096);
        else if (flag == "--stop-after-s") o.stop_after_s = whole("--stop-after-s", value, 1, 3600);
        else if (flag == "--stop-at-memory-mb") o.stop_at_memory_mb = whole("--stop-at-memory-mb", value, 64, 4096);
        else if (flag == "--metrics") metrics = value;
        else if (flag == "--data") o.data = value;
        else if (flag == "--save-start") o.save_start = value;
        else if (flag == "--save-end") o.save_end = value;
        else if (flag == "--audit") o.audit = value;
        else if (flag == "--sow-people") o.rules.sow_people = real("--sow-people", value);
        else if (flag == "--plots") o.rules.plots = real("--plots", value);
        else if (flag == "--rounds") o.rules.rounds = whole("--rounds", value, 0, 1) != 0;
        else if (flag == "--fission") o.rules.fission = whole("--fission", value, 0, 1) != 0;
        else if (flag == "--dawn") {
            const std::string v = value;
            if (v == "ground") o.dawn = {true, false, false};
            else if (v == "ground+branch") o.dawn = {true, true, false};
            else if (v == "ground+gradual") o.dawn = {true, false, true};
            else if (v == "all") o.dawn = {true, true, true};
            else if (v == "refined") o.dawn = {true, true, true, true};
            else fail(2, "--dawn takes ground, ground+branch, ground+gradual, all or refined");
        }
        else if (flag == "--split-crowding") o.rules.split_crowding = real("--split-crowding", value);
        else fail(2, "unknown argument: " + flag);
    }
    for (size_t from = 0; from <= metrics.size();) {
        const size_t comma = std::min(metrics.find(',', from), metrics.size());
        const std::string name = metrics.substr(from, comma - from);
        if (name == "population") o.population = true;
        else if (name == "settlements") o.settlements = true;
        else if (name == "technology") o.technology = true;
        else if (name == "exploration") o.exploration = true;
        else if (name == "subsistence") o.subsistence = true;
        else if (name == "cultures") o.cultures = true;
        else if (name == "supply") o.supply = true;
        else if (name == "health") o.health = true;
        else if (name == "expansion") o.expansion = true;
        else if (name == "adoption") o.adoption = true;
        else if (name == "established") o.established = true;
        else if (name == "mobility") o.mobility = true;
        else if (name == "early") o.early = true;
        else fail(2, "unknown metric: " + name);
        from = comma + 1;
    }
    if (!o.identity && (o.seed < 0 || o.years < 1)) fail(2, "--seed and --years are needed");
    if (o.rules.plots != 0 && (!o.rules.valid() || !o.adoption)) fail(2, "invalid plot experiment");
    if ((o.rules.rounds || o.rules.fission) && (!o.rules.valid() || !o.mobility))
        fail(2, "--rounds and --fission go with the mobility metric and the game's own bars");
    if (!o.rules.valid()) fail(2, "--sow-people takes 1.45 to 12 and --split-crowding 0.1 to 1: nothing else has been studied");
    const people::ResearchRules own;
    if (o.dawn.any() && (!o.early || o.grid_level != 8 || o.rules.plots != 0 || o.rules.rounds || o.rules.fission ||
                         o.rules.sow_people != own.sow_people || o.rules.split_crowding != own.split_crowding))
        fail(2, "--dawn goes with the early metric, level 8 and the game's own rules");
    if (!o.audit.empty() && !o.dawn.any()) fail(2, "--audit goes with --dawn");
    if (o.sample_every == 0 || o.sample_every > o.years) o.sample_every = std::max(1LL, o.years);
    return o;
}

double peak_memory_mb() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS c{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &c, sizeof(c))) return 0.0;
    return static_cast<double>(c.PeakWorkingSetSize) / (1024.0 * 1024.0);
#else
    rusage u{};
    getrusage(RUSAGE_SELF, &u);
    return static_cast<double>(u.ru_maxrss) / 1024.0;  // Linux counts in KiB
#endif
}

double cpu_seconds() {
#ifdef _WIN32
    FILETIME made, ended, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &made, &ended, &kernel, &user)) return 0.0;
    const auto s = [](const FILETIME &t) {
        return static_cast<double>((static_cast<unsigned long long>(t.dwHighDateTime) << 32) | t.dwLowDateTime) / 1e7;
    };
    return s(kernel) + s(user);
#else
    rusage u{};
    getrusage(RUSAGE_SELF, &u);
    const auto s = [](const timeval &t) { return static_cast<double>(t.tv_sec) + static_cast<double>(t.tv_usec) / 1e6; };
    return s(u.ru_utime) + s(u.ru_stime);
#endif
}

long long now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// Ends the process when a limit is passed or the worker stops answering, even in the middle of a tick.
void watch(const Options &o) {
    static std::atomic<long long> heard{0};
    heard = now_ms();
    if (o.heartbeat)
        std::thread([] {
            for (int c; (c = std::getchar()) != EOF;)
                if (c == '\n') heard = now_ms();
            fail(4, "the worker closed the heartbeat");
        }).detach();
    const long long began = now_ms();
    std::thread([o, began] {
        for (;;) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            if (o.heartbeat && now_ms() - heard > 10000) fail(4, "no heartbeat for 10 s");
            if (o.max_seconds && now_ms() - began > 1000 * o.max_seconds) fail(5, "over the time limit");
            if (o.max_memory_mb && peak_memory_mb() > static_cast<double>(o.max_memory_mb)) fail(6, "over the memory limit");
        }
    }).detach();
}

// The worn country the land is drawn under: it changes the simulation, so it must be the build's own file.
void use_worn_land(const std::string &path) {
    static std::vector<unsigned char> bytes;
    std::FILE *f = std::fopen(path.c_str(), "rb");
    if (!f) fail(3, "cannot read " + path);
    unsigned char block[65536];
    for (size_t n; (n = std::fread(block, 1, sizeof(block), f)) > 0;) bytes.insert(bytes.end(), block, block + n);
    std::fclose(f);
    uint64_t h = 0xCBF29CE484222325ull;
    fnv1a(h, bytes.data(), bytes.size());
    if (h != SOCIETAS_WORN_LAND_FNV) fail(3, path + " is not the file this runner was built with (is it a Git LFS pointer?)");
    if (!WornLand::use(bytes.data(), bytes.size())) fail(3, "the simulation refused " + path);
}

std::string number(double v) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.10g", std::isfinite(v) ? v : -1.0);
    return text;
}

// One measurement of the world, as a JSON object.
std::string sample(const Simulation &sim, const Options &o, double year, research::Instruments *more) {
    const Society &s = sim.society();
    double population = 0.0, largest = 0.0;
    int villages = 0, bands = 0, peoples = 0, known_here = 0;
    std::array<int, culture::kPractices> known{}, used{};
    for (const Group &g : s.groups) {
        if (g.merged || !(g.population > 0.0)) continue;
        population += g.population;
        largest = std::max(largest, g.population);
        ++(g.survival.mobile() ? bands : villages);
        for (int p = 0; p < culture::kPractices; ++p) {
            known[static_cast<size_t>(p)] += g.culture.knows(p);
            used[static_cast<size_t>(p)] += g.culture.uses(p);
        }
    }
    for (const People &p : s.peoples) peoples += p.population > 0.0;

    std::string out = "{\"year\":" + number(std::round(year * 1000.0) / 1000.0);
    if (o.population) out += ",\"population\":{\"total\":" + number(std::round(population)) + "}";
    if (o.settlements)
        out += ",\"settlements\":{\"villages\":" + std::to_string(villages) + ",\"bands\":" + std::to_string(bands) +
               ",\"peoples\":" + std::to_string(peoples) + ",\"largest\":" + number(std::round(largest)) + "}";
    if (o.technology) {
        std::string each;
        for (int p = 0; p < culture::kPractices; ++p) {
            const size_t i = static_cast<size_t>(p);
            if (!known[i] && !used[i]) continue;
            ++known_here;
            each += std::string(each.empty() ? "" : ",") + "\"" + culture::practice_short(p) + "\":{\"known\":" +
                    std::to_string(known[i]) + ",\"used\":" + std::to_string(used[i]) + "}";
        }
        out += ",\"technology\":{\"practices\":" + std::to_string(known_here) + ",\"settlements_by_practice\":{" + each + "}}";
    }
    const SocietyWorld &w = sim.society_world();
    if (o.exploration) out += "," + more->exploration(s, w, year);
    if (o.subsistence) out += "," + more->subsistence(s, w, year);
    if (o.cultures) out += "," + more->cultures(s, w, year);
    if (o.supply) out += "," + more->supply(s, w);
    if (o.health) out += "," + more->health(s, w);
    if (o.expansion) out += "," + more->expansion(s, w);
    if (o.adoption) out += "," + more->adoption(w);
    if (o.established) out += "," + more->established(s, w);
    if (o.mobility) out += "," + more->mobility(s, w);
    if (o.early) out += "," + research::early(s, w);
    return out + "}";
}

std::string hash_text(uint64_t h) {
    char text[20];
    std::snprintf(text, sizeof(text), "%016llx", static_cast<unsigned long long>(h));
    return text;
}

}  // namespace

int main(int argc, char **argv) {
    const Options o = parse(argc, argv);
    if (o.identity) {
        std::printf("{\"protocol_version\":%d,\"commit\":\"%s\",\"dirty\":%s,\"platform\":\"%s\",\"compiler\":\"%s\"}\n",
                    kProtocolVersion, SOCIETAS_RESEARCH_COMMIT, SOCIETAS_RESEARCH_DIRTY ? "true" : "false",
                    SOCIETAS_RESEARCH_PLATFORM,
#ifdef __clang__
                    "clang " __clang_version__
#else
                    "gcc " __VERSION__
#endif
        );
        return 0;
    }

    const long long started = now_ms();
    watch(o);
    set_parallel_threads(static_cast<int>(o.threads));
    use_worn_land(o.data);

    Simulation sim;
    WorldConfig config;
    config.seed = static_cast<uint64_t>(o.seed);
    config.use_presets = true;  // Earth-like on every axis
    config.grid_level = static_cast<int>(o.grid_level);
    config.climate_level = static_cast<int>(o.grid_level) - kClimateLevelOffset;
    std::string error;
    if (!sim.create(config, error)) fail(3, "cannot make the world: " + error);
    if (!sim.society_world_mut().set_research_rules(o.rules)) fail(2, "the simulation refused the research rules");
    sim.society_world_mut().measure_food = o.adoption || o.early;
    sim.society_world_mut().mobility.on = o.mobility;
    sim.apply(Command::of(CommandType::Commit));
    if (!sim.locked()) fail(3, "the world did not reach its first people");
    if (o.dawn.any() && !sim.begin_dawn(o.dawn)) fail(2, "the simulation refused the experimental model");
    if (!o.audit.empty()) sim.trace_dawn();
    const Command as_begun[] = {Command::set_attention(static_cast<int32_t>(sim.society().attention)), Command::set_speed(sim.speed_index()),
                                Command::set_paused(true)};
    const auto write_text = [](const std::string &path, const std::string &text) {
        std::FILE *f = std::fopen(path.c_str(), "wb");
        if (!f || std::fwrite(text.data(), 1, text.size(), f) != text.size() || std::fclose(f) != 0) fail(3, "cannot write " + path);
    };
    std::string communities = research::audit_header();
    const auto write_save = [&](const std::string &path) {
        if (path.empty()) return;
        for (const Command &c : as_begun) sim.apply(c);  // (a player's clock, not a run's)
        const std::vector<uint8_t> bytes = sim.save(SaveInfo{});
        std::FILE *f = std::fopen(path.c_str(), "wb");
        if (!f || std::fwrite(bytes.data(), 1, bytes.size(), f) != bytes.size() || std::fclose(f) != 0) fail(3, "cannot write " + path);
    };
    write_save(o.save_start);
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));

    const double first = sim.era_years();
    const long long began = now_ms();
    const double world_s = static_cast<double>(began - started) / 1000.0, world_cpu = cpu_seconds();
    std::unique_ptr<research::Instruments> more;
    std::string samples, hashes, timeline, history, screening, journeys, places, events, hash;
    long long reading_ms = 0;  // spent measuring, not simulating
    double sampled = 0.0;
    const auto take = [&](double year) {
        const long long from = now_ms();
        samples += (samples.empty() ? "" : ",") + sample(sim, o, year, more.get());
        if (!o.audit.empty()) communities += research::audit(sim.society(), sim.society_world_mut(), year);
        sampled = year;
        if (more || o.stop_after_s || o.stop_at_memory_mb) hash = hash_text(sim.state_hash());
        if (more) {
            hashes += (hashes.empty() ? "\"" : ",\"") + hash + "\"";
            history = more->history(sim.society(), sim.society_world());
            if (o.expansion) screening = more->screening(sim.society_world());
            if (o.early) {
                places += (places.empty() ? "[" : ",[") + number(std::floor(year + 1e-6)) + "," + research::places(sim.society(), sim.society_world()) + "]";
                events = research::events(sim.society(), sim.society_world());
            }
            if (o.mobility) journeys = more->journeys(sim.society_world());
        }
        reading_ms += now_ms() - from;
        if (more)
            timeline += (timeline.empty() ? "[" : ",[") + number(std::floor(year + 1e-6)) + "," +
                        number(static_cast<double>(now_ms() - started) / 1000.0) + "," +
                        number(std::round(cpu_seconds() * 100.0) / 100.0) + "," + number(std::round(peak_memory_mb())) + "]";
    };
    if (o.instruments()) more = std::make_unique<research::Instruments>(sim.society(), sim.society_world());
    reading_ms += now_ms() - began;
    take(0.0);
    double next = static_cast<double>(o.sample_every), year = 0.0;
    long long told = now_ms();
    std::string stopped;
    while (year < static_cast<double>(o.years)) {
        if (o.stop_after_s && now_ms() - started >= 1000 * o.stop_after_s) stopped = "time";
        else if (o.stop_at_memory_mb && peak_memory_mb() >= static_cast<double>(o.stop_at_memory_mb)) stopped = "memory";
        if (!stopped.empty()) break;
        if (sim.paused()) sim.apply(Command::set_paused(false));
        const double before = sim.era_years();
        sim.step();
        if (!(sim.era_years() > before)) fail(3, "the clock stopped at year " + number(year));
        year = sim.era_years() - first;
        if (more) {
            const long long from = now_ms();
            more->observe(sim.society(), sim.society_world(), year);
            reading_ms += now_ms() - from;
        }
        if (year >= std::min(next, static_cast<double>(o.years)) - 1e-6) {
            take(year);
            while (next <= year + 1e-6) next += static_cast<double>(o.sample_every);
        }
        if (now_ms() - told >= 1000) {
            told = now_ms();
            std::printf("{\"progress_years\":%s}\n", number(std::floor(year)).c_str());
            std::fflush(stdout);
        }
    }

    // Cut short, it answers for the last sample: the years past it are not in any measurement.
    const double done = stopped.empty() ? year : sampled;
    if (stopped.empty()) hash = hash_text(sim.state_hash());
    if (!o.audit.empty()) {
        write_text(o.audit + "-communities.csv", communities);
        write_text(o.audit + "-looks.csv", research::audit_looks(sim.society(), sim.society_world_mut()));
        write_text(o.audit + "-seasons.csv", research::audit_seasons(sim.society(), 300.0));
        write_text(o.audit + "-land.csv", research::audit_land(sim.society(), sim.society_world_mut(), 1500.0));
    }
    write_save(o.save_end);
    std::printf("{\"years_completed\":%s,\"peak_memory_mb\":%s,\"cpu_s\":%s,\"state_hash\":\"%s\",\"samples\":[%s]",
                number(std::floor(done + 1e-6)).c_str(), number(std::round(peak_memory_mb())).c_str(),
                number(std::round(cpu_seconds() * 100.0) / 100.0).c_str(), hash.c_str(), samples.c_str());
    if (more)
        std::printf(",\"state_hashes\":[%s],\"history\":%s,\"timeline\":[%s],\"world_s\":%s,\"world_cpu_s\":%s,\"measuring_s\":%s",
                    hashes.c_str(), history.c_str(), timeline.c_str(), number(world_s).c_str(),
                    number(std::round(world_cpu * 100.0) / 100.0).c_str(), number(static_cast<double>(reading_ms) / 1000.0).c_str());
    // The rules as the world that was run holds them: what was in effect, not what was asked.
    const people::ResearchRules &effective = sim.society_world().research_rules();
    std::printf(",\"rules\":{\"sow_people\":%.17g,\"split_crowding\":%.17g", effective.sow_people, effective.split_crowding);
    if (o.adoption) std::printf(",\"plots\":%.17g", effective.plots);
    if (o.mobility) std::printf(",\"rounds\":%d,\"fission\":%d", effective.rounds, effective.fission);
    if (o.early) std::printf(",\"dawn\":\"%s\"", dawn::rules_name(sim.society().dawn.rules));
    std::printf("}");
    if (o.early) std::printf(",\"places\":[%s],\"dawn\":%s", places.c_str(), events.c_str());
    if (o.mobility) std::printf(",\"journeys\":%s", journeys.c_str());
    if (o.expansion) std::printf(",\"screening\":%s", screening.c_str());
    if (!stopped.empty()) std::printf(",\"stopped\":\"%s\",\"reached_years\":%s", stopped.c_str(), number(std::floor(year + 1e-6)).c_str());
    std::printf("}\n");
    std::fflush(stdout);
    std::_Exit(0);  // past the watchdog and heartbeat threads
}
