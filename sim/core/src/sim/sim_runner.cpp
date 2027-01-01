#include "societas/sim/sim_runner.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <system_error>

#include "societas/sim/land_tools.h"
#include "societas/util/half.h"
#include "societas/util/noise.h"
#include "societas/util/parallel.h"
#include "societas/util/rng.h"
#include "societas/util/thread_scratch.h"

namespace societas {

namespace {

Snapshot::HardshipChange greatest_hardship_change(const HardshipSurvey &before, const HardshipSurvey &after) {
    if (before.grid != after.grid) return {};
    std::array<double, kHardshipCount> change{};
    std::array<Snapshot::HardshipChange, kHardshipCount> peak{};
    for (size_t c = 0; c < after.cells.size(); ++c) {
        if (before.cells[c].score[0] < 0.0f || after.cells[c].score[0] < 0.0f) continue;
        for (int h = 0; h < kHardshipCount; ++h) {
            const float diff = after.cells[c].score[h] - before.cells[c].score[h];
            change[h] += diff * diff;
            if (std::fabs(diff) > std::fabs(peak[h].amount)) peak[h] = {h, static_cast<int>(c), diff};
        }
    }
    const auto largest = std::max_element(change.begin(), change.end());
    return *largest > 1e-5 ? peak[largest - change.begin()] : Snapshot::HardshipChange{};
}

}  // namespace

namespace {
using Clock = std::chrono::steady_clock;
double ms_since(Clock::time_point t0) { return std::chrono::duration<double, std::milli>(Clock::now() - t0).count(); }
}  // namespace

// The cell whose ice each sea cell shows: a few hundred kilometres off at most, by slow noise.
std::shared_ptr<const std::vector<int32_t>> ice_read_from(const HexGrid &grid, int threads) {
    static std::mutex mutex;
    static std::shared_ptr<const std::vector<int32_t>> kept;
    std::lock_guard<std::mutex> lock(mutex);
    const int n = grid.cell_count();
    if (kept && kept->size() == static_cast<size_t>(n)) return kept;
    auto from = std::make_shared<std::vector<int32_t>>(static_cast<size_t>(n));
    const GradientNoise drift(0x1CEull);
    parallel_for(n, threads, [&](int begin, int end) {
        for (int c = begin; c < end; ++c) {
            const Vec3 at = grid.center(c), q = at * 3.4;
            const Vec3 push{drift.fbm(q, 4), drift.fbm(q + Vec3{5.3, 1.7, 8.8}, 4), drift.fbm(q + Vec3{2.9, 7.4, 3.6}, 4)};
            (*from)[static_cast<size_t>(c)] = grid.cell_at(normalize(at + push * 0.10));
        }
    });
    return kept = std::move(from);
}

std::shared_ptr<Snapshot> build_snapshot(const Simulation &sim, uint64_t version, int threads,
                                         std::shared_ptr<Snapshot> reuse, const Snapshot *prev,
                                         bool refresh_seasonal_ad) {
    auto s = std::make_shared<Snapshot>();
    const uint64_t soc_serial = sim.society_serial();
    const uint64_t derived_key =
        sim.locked()
            ? (hash64(soc_serial ^ (sim.society_view_cached().key * 0x9E3779B97F4A7C15ull) ^ sim.terrain_serial() ^
                      (static_cast<uint64_t>(sim.grid_generation()) << 32)) |
               1u)
            : 0;
    const bool reuse_soc_match = (reuse && reuse->society_serial == soc_serial && soc_serial != 0);
    const bool reuse_derived_match = (sim.locked() && reuse && reuse->society_derived_key == derived_key && derived_key != 0);
    const bool prev_derived_match =
        (!reuse_derived_match && sim.locked() && prev && prev->society_derived_key == derived_key && derived_key != 0);
    if (reuse) {
        // Same sizes keep their storage: resizing to them clears nothing.
        s->elevation.swap(reuse->elevation);
        s->climate = std::move(reuse->climate);
        s->texture_a.swap(reuse->texture_a);
        s->texture_b.swap(reuse->texture_b);
        s->texture_c.swap(reuse->texture_c);
        s->texture_d.swap(reuse->texture_d);
        s->texture_e.swap(reuse->texture_e);
        s->texture_ad_key = reuse->texture_ad_key;  // what the lent elevation, climate and A to D hold
        s->texture_c_key = reuse->texture_c_key;
        s->texture_e_key = reuse->texture_e_key;
        s->texture_e_build_key = reuse->texture_e_build_key;
        s->settlement_levels.swap(reuse->settlement_levels);
        s->ordinary_foods.swap(reuse->ordinary_foods);
        s->people_looks.swap(reuse->people_looks);
        s->looks_key = reuse->looks_key;
        s->settlement_footprints.swap(reuse->settlement_footprints);
        s->footprints_serial = reuse->footprints_serial;
        s->texture_f.swap(reuse->texture_f);
        s->texture_f_key = reuse->texture_f_key;  // what the lent buffer holds
        s->texture_g.swap(reuse->texture_g);
        s->texture_g_cells.swap(reuse->texture_g_cells);
        s->texture_g_key = reuse->texture_g_key;
        s->texture_h.swap(reuse->texture_h);
        s->texture_h_cells.swap(reuse->texture_h_cells);
        s->texture_h_key = reuse->texture_h_key;
        s->texture_known.swap(reuse->texture_known);
        s->texture_known_key = reuse->texture_known_key;
        s->texture_lake.swap(reuse->texture_lake);
        s->texture_lake_key = reuse->texture_lake_key;
        s->lake_water = std::move(reuse->lake_water);
        s->terrain_mask = std::move(reuse->terrain_mask);
        s->terrain_tiles = std::move(reuse->terrain_tiles);
        s->terrain_grid_generation = reuse->terrain_grid_generation;
    }
    const auto t0 = Clock::now();
    s->version = version;
    s->has_planet = true;
    s->tick = sim.tick();
    s->time_years = sim.time_years();
    s->era_years = sim.era_years();
    s->speed_index = sim.speed_index();
    s->paused = sim.paused();
    s->annual_climate = sim.annual_climate();
    s->grid_generation = sim.grid_generation();
    s->terrain_serial = sim.terrain_serial();
    s->grid = sim.grid_ptr();
    s->climate_level = sim.climate_level();
    s->config = sim.config();
    s->summary = sim.summary();
    s->params = sim.params();
    s->presets = sim.presets();
    s->band_center = sim.band_center();
    s->developer_mode = sim.developer_mode();
    s->limits = sim.limits();
    s->relief = sim.relief();
    s->stroke_limited = sim.stroke_limited();
    s->undo_count = sim.undo_count();
    s->redo_count = sim.redo_count();
    s->fine = sim.craft().fine;
    s->craft = sim.craft_view();
    s->craft_serial = sim.craft_serial();
    s->undo_label = sim.undo_label();
    s->redo_label = sim.undo_label(true);
    s->shaping_refusal = sim.shaping_refusal();
    s->nature_outdated = sim.nature_outdated();
    s->physics = sim.physics();

    const Orbit orbit = sim.orbit();
    s->year_days = orbit.year_days();
    s->solar_day_hours = orbit.solar_day_years() * constants::kHoursPerYear;
    s->sunlight_relative = orbit.orbit_mean_flux() / constants::kSolarConstant;
    s->sun = sim.sun();
    s->year_earth_years = orbit.year_years();
    s->flux_now_wm2 = s->sun.flux_wm2;
    s->distance_au = s->sun.distance_au;
    s->semi_major_axis_au = orbit.semi_major_axis_au();
    s->perihelion_au = orbit.perihelion_au();
    s->aphelion_au = orbit.aphelion_au();
    s->zone_inner_au = s->params.zone_distance_au * min_orbit_ratio();
    s->zone_outer_au = s->params.zone_distance_au * max_orbit_ratio();

    s->partial_bar = sim.atmosphere().partial_bar;
    s->total_bar = sim.atmosphere().total_bar();
    s->greenhouse_wm2 = sim.greenhouse().forcing_wm2;

    const Climate &climate = sim.climate();
    s->global_mean_temperature_c = climate.global_mean_temperature();
    s->annual_mean_temperature_c = climate.global_annual_mean_temperature();
    {
        const auto &hist_samples = sim.history().samples();
        uint64_t hist_k = kFnvOffset;
        const uint64_t hvals[3] = {sim.tick(), static_cast<uint64_t>(hist_samples.size()),
                                   static_cast<uint64_t>(sim.grid_generation())};
        fnv1a(hist_k, hvals, sizeof(hvals));
        hist_k |= 1u;
        if (reuse && reuse->history_key == hist_k && reuse->history.size() == hist_samples.size())
            s->history.swap(reuse->history);
        else if (prev && prev->history_key == hist_k && prev->history.size() == hist_samples.size())
            s->history = prev->history;
        else
            s->history = hist_samples;
        s->history_key = hist_k;
    }
    s->ocean_share = climate.ocean_area_share();
    s->liquid_ocean_share = climate.liquid_ocean_share();
    s->fate = sim.fate();
    s->fate_reading = sim.fate_reading();
    s->plates = sim.tectonic_view();
    s->plate_field = sim.tectonic_field_ptr();
    s->tectonic_serial = sim.tectonic_serial();
    s->plate_refusal = sim.plate_refusal();
    if (sim.locked()) {
        uint64_t gs_k = kFnvOffset;
        const double gs_era = s->era_years == 0.0 ? 0.0 : s->era_years;
        const uint64_t gs_u[5] = {soc_serial, s->tectonic_serial, s->terrain_serial,
                                  static_cast<uint64_t>(s->grid_generation), sim.society_world().generation()};
        fnv1a(gs_k, gs_u, sizeof(gs_u));
        fnv1a(gs_k, &gs_era, sizeof(gs_era));
        gs_k |= 1u;
        if (reuse && reuse->ground_sights_key == gs_k)
            s->ground_sights.swap(reuse->ground_sights);
        else if (prev && prev->ground_sights_key == gs_k)
            s->ground_sights = prev->ground_sights;
        else
            s->ground_sights = sim.ground_sights();
        s->ground_sights_key = gs_k;
    } else {
        s->ground_sights.clear();
        s->ground_sights_key = 0;
    }
    s->tilt_wander_deg = sim.tilt_wander_deg();
    s->escape_velocity_kms = sim.physics().escape_velocity_kms;
    s->ages.reserve(sim.fate().ages.size());
    for (const VolcanicAge &a : sim.fate().ages)
        s->ages.push_back({a.center, a.start_years, a.years_left, sim.age_shown(a), a.erupting()});
    s->strikes.reserve(sim.fate().strikes.size());
    for (const Strike &k : sim.fate().strikes) s->strikes.push_back({k.center, k.years, sim.strike_shown(k), sim.strike_severity(k)});
    s->events_slowed = sim.events_slowed();
    s->era = sim.era();
    s->max_speed_index = sim.max_speed_index();
    s->playtest = sim.playtest();
    s->last_stop = sim.last_stop();
    s->edit_reply = sim.edit_reply();
    s->speed_years_per_second = sim.speed_years_per_second();
    s->earth_units = sim.earth_units();
    s->commit_years = sim.eon().commit_years;
    s->oxygen_years = sim.eon().oxygen_years;
    s->pressure_before_bar = sim.eon().pressure_before_bar;
    s->pressure_after_bar = sim.eon().pressure_after_bar;
    s->milestones = sim.eon().milestones;
    s->chapters = sim.eon().chapters;
    if (const std::vector<uint8_t> &kept = sim.eon().survival; !kept.empty()) {
        uint64_t key = kFnvOffset;
        const int generation = sim.grid_generation();
        fnv1a(key, &generation, sizeof(generation));
        fnv1a(key, kept.data(), kept.size());
        s->texture_survival_key = key | 1u;
        if (prev && prev->texture_survival_key == s->texture_survival_key) s->texture_survival = prev->texture_survival;
        else {
            const GridMapping &m = climate.mapping();
            const int cells = sim.grid().cell_count(), width = Snapshot::kTextureWidth;
            auto out = std::make_shared<std::vector<uint8_t>>(2 * static_cast<size_t>(width) * ((cells + width - 1) / width), uint8_t(255));
            for (int c = 0; c < cells; ++c) {
                double share = 0.0, ice = 0.0;
                for (int k = 0; k < 3; ++k) {
                    const uint8_t v = kept[static_cast<size_t>(m.interp_cell(c, k))];
                    share += m.interp_weight(c, k) * (v & 127) / 127.0;
                    ice += m.interp_weight(c, k) * (v & 128 ? 1.0 : 0.0);
                }
                (*out)[2 * static_cast<size_t>(c)] = static_cast<uint8_t>(std::lround(255.0 * std::clamp(share, 0.0, 1.0)));
                (*out)[2 * static_cast<size_t>(c) + 1] = static_cast<uint8_t>(std::lround(255.0 * std::clamp(ice, 0.0, 1.0)));
            }
            s->texture_survival = std::move(out);
        }
    }
    if (sim.in_ages()) {
        const AgesState &a = sim.ages();
        s->journey.stage = a.stage;
        s->journey.edits = a.edits;
        s->journey.shaped = a.shaped;
        s->journey.settling = sim.age_settling();
        s->journey.has_checkpoint = !a.checkpoint.empty();
        s->journey.refusal = a.refusal;
        s->journey.note = a.note;
        s->journey.green_share = green_share(sim);
    }
    s->refuge = sim.refuge();
    s->herd_range = sim.herd_range();
    s->glacial_kind = sim.glacial_kind();
    s->glacial_from = sim.glacial_from();
    s->glacial_to = sim.glacial_to();
    s->glacial_shelf = sim.glacial_shelf();
    s->film = sim.eon().film;
    s->seeds = sim.eon().seeds;
    s->species = sim.species();
    if (reuse) s->society = std::move(reuse->society);
    if (!reuse_soc_match) s->society = sim.society();
    s->society_serial = soc_serial;
    s->events.reserve(s->society.events.size());
    for (const WeatherEvent &e : s->society.events) {
        Snapshot::EventView v;
        v.id = e.id;
        v.tool = static_cast<int32_t>(e.tool);
        v.player = e.player();
        v.center = e.center;
        v.radius_km = e.radius_km;
        v.start_years = e.start_years;
        v.end_years = e.end_years;
        v.rain_mm = e.rain_mm;
        v.hold_share = e.hold_share;
        v.shown = event_shown(e, sim.era_years(), sim.speed_years_per_second());
        v.ground = event_ground_shown(e, sim.era_years(), sim.speed_years_per_second());
        s->events.push_back(v);
    }
    // Sprint 9: the land each people uses, for the map's outlines.
    // (worked out by the society each season; a game just loaded has none yet)
    if (sim.locked() && s->grid && s->society.land.cell.empty() && !s->society.groups.empty()) {
        if (prev_derived_match && !prev->society.land.cell.empty())
            s->society.land = prev->society.land;
        else
            s->society.land = land_use(s->society.groups, *s->grid, sim.elevation(), sim.society().sea_level_m);
    }
    if (reuse_derived_match || prev_derived_match) {
        auto copy_derived_scalars = [&](const Snapshot &src) {
            if (src.score.detailed) {
                s->score = src.score;
                s->score.years = s->era_years;
            } else {
                const SocietyWorld *sw = sim.locked() && sim.society_world().ready() ? &sim.society_world() : nullptr;
                s->score = score_now(s->society, sw, s->era_years);
            }
            s->score_era_years = s->era_years;
            s->land_use_key = src.land_use_key;
            s->routes_key = src.routes_key;
            s->routes_open = src.routes_open;
            s->routes_by_sea = src.routes_by_sea;
            s->river_geometry_key = src.river_geometry_key;
            s->river_passage_key = src.river_passage_key;
            s->river_colour_key = src.river_colour_key;
            s->river_populated_key = src.river_populated_key;
            s->voice_key = src.voice_key;
            s->recurring_key = src.recurring_key;
            s->record_key = src.record_key;
            s->trouble_key = src.trouble_key;
            s->drifting_key = src.drifting_key;
            s->marks_key = src.marks_key;
            s->myths_key = src.myths_key;
            s->contacts_key = src.contacts_key;
            s->problems_key = src.problems_key;
            s->deposits_key = src.deposits_key;
            s->society_derived_key = derived_key;
        };
        if (reuse_derived_match) {
            s->rivers = std::move(reuse->rivers);
            s->crossings = std::move(reuse->crossings);
            s->river_populated = std::move(reuse->river_populated);
            s->river_homes = std::move(reuse->river_homes);
            s->fishing_water = std::move(reuse->fishing_water);
            copy_derived_scalars(*reuse);
        } else {
            s->rivers = prev->rivers;
            s->crossings = prev->crossings;
            s->river_populated = prev->river_populated;
            s->river_homes = prev->river_homes;
            s->fishing_water = prev->fishing_water;
            copy_derived_scalars(*prev);
        }
    } else if (sim.locked()) {
        const auto &world = sim.society_world();
        s->score = score_now(s->society, world.ready() ? &world : nullptr, s->era_years);
        s->score_era_years = s->era_years;
        s->rivers = sim.society_view_cached().rivers;
        s->crossings = sim.society_view_cached().crossings;
        const auto &drain = world.drainage();
        const auto &grid = world.grid();
        s->river_homes.reserve(s->society.groups.size());
        s->fishing_water.reserve(s->society.groups.size());
        for (const auto &g : s->society.groups) {
            s->river_homes.push_back(drain.river(g.cell));
            bool shore = false;
            for (int i = grid.neighbor_begin(g.cell); i < grid.neighbor_end(g.cell); ++i) {
                const int nb = grid.neighbor(i);
                if (!drain.land[nb] || drain.lake[nb]) {
                    shore = true;
                    break;
                }
            }
            s->fishing_water.push_back(shore);
        }

        // Precompute view change keys off the main thread.
        const Society &so = s->society;
        const LandUse &lu = so.land;
        uint64_t lu_key = lu.cell.size();
        for (size_t i = 0; i < lu.cell.size(); ++i) {
            lu_key = lu_key * 1000003u + static_cast<uint64_t>(lu.cell[i]) * 131u +
                     static_cast<uint64_t>(lu.people[i]) * 7u +
                     static_cast<uint64_t>(static_cast<int64_t>(lu.other[i]));
        }
        s->land_use_key = lu_key;

        uint64_t rkey = so.routes.size() * 1000003u + static_cast<uint64_t>(so.next_route);
        int ropen = 0, rsea = 0;
        for (const Route &r : so.routes) {
            rkey = rkey * 31u + static_cast<uint64_t>(r.id) * 7u + (r.open ? 1u : 0u) +
                   static_cast<uint64_t>(std::log1p(std::max(0.0, r.arrived_last)) * 2.0) * 3u + r.path.size() * 13u;
            if (r.river > 0.0) {
                rkey = rkey * 31u + (r.carried_bits & 1u) +
                       static_cast<uint64_t>(std::log1p(std::max(0.0, r.arrived)) * 2.0);
                for (size_t i = 0; i < r.modes.size(); ++i)
                    rkey = rkey * 31u + static_cast<uint64_t>(r.path[i]) * 3u + static_cast<uint8_t>(r.modes[i]);
                if (!r.path.empty()) rkey = rkey * 31u + static_cast<uint64_t>(r.path.back());
            }
            ropen += r.open ? 1 : 0;
            rsea += r.open && r.sea > 0.0 ? 1 : 0;
        }
        s->routes_key = rkey;
        s->routes_open = ropen;
        s->routes_by_sea = rsea;

        const int cell_count = s->grid ? s->grid->cell_count() : 0;
        uint64_t rpass = kFnvOffset, rcol = kFnvOffset, rgeo = kFnvOffset, rpop = kFnvOffset;
        s->river_populated.clear();
        s->river_populated.reserve(s->rivers.size());
        for (const auto &r : s->rivers) {
            if (r.cell < 0 || r.cell >= cell_count || r.to < 0 || r.to >= cell_count) continue;
            const uint8_t popb = r.populated ? 1 : 0;
            s->river_populated.push_back(popb);
            fnv1a(rpop, &popb, 1);
            fnv1a(rgeo, &r.cell, sizeof(r.cell));
            fnv1a(rgeo, &r.to, sizeof(r.to));
            const uint8_t pbyte = static_cast<uint8_t>(r.passage);
            fnv1a(rpass, &pbyte, 1);
            fnv1a(rcol, &r.ratio, sizeof(r.ratio));
            fnv1a(rcol, &pbyte, 1);
        }
        s->river_geometry_key = rgeo;
        s->river_passage_key = rpass;
        s->river_colour_key = rcol;
        s->river_populated_key = rpop | 1u;

        uint64_t vkey = static_cast<uint64_t>(so.next_voice);
        for (const auto &v : so.voices) vkey = vkey * 31u + (v.resolved ? 1u : 0u);
        s->voice_key = vkey;

        uint64_t reckey = 0;
        for (const auto &voice : so.recurring_voices)
            if (voice.active)
                reckey = reckey * 1000003u + static_cast<uint64_t>(voice.key.cell) * 3u +
                         static_cast<uint64_t>(voice.key.role) + 1u;
        s->recurring_key = reckey;

        uint64_t rec_key = so.record.size();
        for (const auto &e : so.record)
            rec_key = rec_key * 1000003u + static_cast<uint64_t>(e.id) * 31u +
                      static_cast<uint64_t>(static_cast<int64_t>(e.updated_years * 4.0)) + (e.open ? 7u : 0u);
        s->record_key = rec_key;

        uint64_t tkey = kFnvOffset, dkey = kFnvOffset;
        for (const auto &g : so.groups) {
            if (g.problem >= 0) {
                const int stage = static_cast<int>(group_trouble_stage(g));
                if (stage == 1 || stage == 2) {
                    const int64_t vals[6] = {
                        g.id, g.cell, g.problem, stage, g.hungry_seasons,
                        static_cast<int64_t>(std::llround(g.food_year * 100.0)) ^
                            (static_cast<int64_t>(std::llround(g.harvest_outlook * 100.0)) << 16)};
                    fnv1a(tkey, vals, sizeof(vals));
                    fnv1a(tkey, g.place.data(), g.place.size());
                }
            }
            if (g.apart_since >= 0.0 && g.diverged_since >= 0.0) {
                const int64_t vals[5] = {
                    g.id, g.cell, g.people, static_cast<int64_t>(std::llround(g.population)),
                    static_cast<int64_t>(std::llround(g.divergence * 100.0))};
                fnv1a(dkey, vals, sizeof(vals));
                fnv1a(dkey, g.place.data(), g.place.size());
            }
        }
        for (const auto &p : so.problems) {
            const int64_t vals[6] = {
                p.id, static_cast<int64_t>(p.kind), static_cast<int64_t>(p.stage), p.people, p.quiet,
                static_cast<int64_t>(p.groups.size()) ^ (static_cast<int64_t>(p.deaths) << 16) ^
                    (static_cast<int64_t>(p.left) << 32)};
            fnv1a(tkey, vals, sizeof(vals));
            fnv1a(tkey, p.place.data(), p.place.size());
            fnv1a(tkey, p.cause.data(), p.cause.size());
            fnv1a(tkey, p.advice.data(), p.advice.size());
        }
        for (const auto &p : so.peoples) {
            fnv1a(dkey, &p.id, sizeof(p.id));
            fnv1a(dkey, p.name.data(), p.name.size());
        }
        s->trouble_key = tkey | 1u;
        s->drifting_key = dkey | 1u;

        uint64_t mkey = kFnvOffset;
        const size_t n_marks = so.marks.size();
        fnv1a(mkey, &n_marks, sizeof(n_marks));
        for (const auto &m : so.marks) {
            const int64_t mv[10] = {static_cast<int64_t>(m.kind), m.cell, m.toward, m.people, m.group,
                                    static_cast<int64_t>(m.cause), m.burned ? 1 : 0, m.material, m.homes,
                                    m.later_people};
            fnv1a(mkey, mv, sizeof(mv));
            fnv1a(mkey, &m.years, sizeof(m.years));
            fnv1a(mkey, &m.later_years, sizeof(m.later_years));
            fnv1a(mkey, &m.works, sizeof(m.works));
            fnv1a(mkey, &m.level, sizeof(m.level));
            fnv1a(mkey, &m.myth, sizeof(m.myth));
            fnv1a(mkey, &m.record, sizeof(m.record));
            fnv1a(mkey, m.clue.data(), m.clue.size());
        }
        for (const auto &p : so.peoples) {
            fnv1a(mkey, &p.id, sizeof(p.id));
            fnv1a(mkey, p.name.data(), p.name.size());
        }
        s->marks_key = mkey | 1u;

        uint64_t mykey = kFnvOffset;
        const size_t n_myths = so.myths.size();
        fnv1a(mykey, &n_myths, sizeof(n_myths));
        for (const auto &m : so.myths) {
            const int64_t mv[5] = {m.id, m.people, static_cast<int64_t>(m.kind), m.blessed ? 1 : 0, m.followers};
            fnv1a(mykey, mv, sizeof(mv));
            fnv1a(mykey, &m.years, sizeof(m.years));
            fnv1a(mykey, m.title.data(), m.title.size());
        }
        s->myths_key = mykey | 1u;

        uint64_t ckey = kFnvOffset;
        const size_t n_contacts = so.contacts.size();
        fnv1a(ckey, &n_contacts, sizeof(n_contacts));
        for (const auto &c : so.contacts) {
            const int64_t cv[12] = {c.a, c.b, static_cast<int64_t>(c.state), c.current ? 1 : 0, c.war ? 1 : 0,
                                    c.war_cells, c.war_seasons, c.raids, static_cast<int64_t>(c.path.size()),
                                    Society::envoy_options(c), c.sea ? 1 : 0, c.reunions};
            fnv1a(ckey, cv, sizeof(cv));
            const double cd[8] = {c.carried_last, c.food_ab, c.food_ba, c.food_total, c.salt_ab, c.salt_ba,
                                  c.war_deaths_a, c.war_deaths_b};
            fnv1a(ckey, cd, sizeof(cd));
            if (c.war) {
                fnv1a(ckey, &c.war_strength_a, sizeof(c.war_strength_a));
                fnv1a(ckey, &c.war_strength_b, sizeof(c.war_strength_b));
            }
        }
        s->contacts_key = ckey | 1u;

        uint64_t pkey = kFnvOffset;
        const size_t n_probs = so.problems.size();
        fnv1a(pkey, &n_probs, sizeof(n_probs));
        for (const auto &p : so.problems) {
            const int64_t pv[9] = {p.id, static_cast<int64_t>(p.kind), static_cast<int64_t>(p.stage), p.people,
                                   p.deaths, p.left, p.quiet, p.returns, static_cast<int64_t>(p.groups.size())};
            fnv1a(pkey, pv, sizeof(pv));
            const double pd[3] = {p.food_year, p.harvest_outlook, p.ended_years};
            fnv1a(pkey, pd, sizeof(pd));
            fnv1a(pkey, p.cause.data(), p.cause.size());
        }
        s->problems_key = pkey | 1u;

        uint64_t depkey = kFnvOffset;
        const size_t n_deps = so.deposits.size();
        fnv1a(depkey, &n_deps, sizeof(n_deps));
        for (const auto &dp : so.deposits) {
            const int64_t dv[4] = {dp.id, dp.cell, dp.record, dp.use_record};
            fnv1a(depkey, dv, sizeof(dv));
        }
        s->deposits_key = depkey | 1u;
        s->society_derived_key = derived_key;
    }
    // The player's weather: its rain on the view's fields while it falls, and
    // the rain clear skies hold back. The climate's own fields are
    // untouched (the society's weather works on its own copy; decision log).
    struct RainShape {
        WeatherEvent e;
        double cos_reach, shown, ground;
    };
    std::vector<RainShape> rain_shapes;
    for (const WeatherEvent &e : sim.society().events) {
        const double shown = event_shown(e, sim.era_years(), sim.speed_years_per_second()),
                     ground = event_ground_shown(e, sim.era_years(), sim.speed_years_per_second());
        // Powers That Grow: weather over years shows in the fields and rivers it
        // changes (texture G), not as a decade of cloud over the view.
        if ((shown > 0.0 || ground > 0.0) && (e.rain_mm > 0.0 || e.hold_share > 0.0) && !long_weather(e.tool))
            rain_shapes.push_back({e, std::cos(e.radius_km / s->params.radius_km), shown, ground});
    }
    const int n = sim.grid().cell_count();
    // Sprint 12: the elevation, the fine climate and textures A to D change only
    // when the climate shown, the terrain or the grid does (Part 2's frozen
    // climate between its weekly seasons, and anything paused), or while the
    // player's weather shows on them (key 0). A lent buffer that already holds
    // this key keeps them: no downscale, no packing, and the view skips the upload.
    {
        uint64_t key = hash64(climate.shown_serial() * 0x9E3779B97F4A7C15ull ^ sim.terrain_serial());
        key = hash64(key ^ (static_cast<uint64_t>(sim.grid_generation()) << 32));
        key = rain_shapes.empty() ? (key | 1u) : 0;
        const size_t texels = static_cast<size_t>(Snapshot::kTextureWidth) *
                              ((n + Snapshot::kTextureWidth - 1) / Snapshot::kTextureWidth);
        // When Part 2 seasonal downscale is throttled to match the GPU upload cadence,
        // reuse the previous snapshot's downscaled seasonal textures (zero downscale, and
        // zero copy once pool spares hold the same key).
        if (!refresh_seasonal_ad && key != 0 && prev && prev->texture_ad_key != 0 &&
            prev->terrain_serial == s->terrain_serial && prev->grid_generation == s->grid_generation &&
            prev->annual_climate == s->annual_climate &&
            prev->elevation.size() == static_cast<size_t>(n) &&
            prev->climate.temperature_c.size() == static_cast<size_t>(n) &&
            prev->texture_a.size() == texels * 4 && prev->texture_b.size() == texels * 4 &&
            prev->texture_d.size() == texels * 4) {
            key = prev->texture_ad_key;
        }
        bool fresh = key == 0 || key != s->texture_ad_key || s->elevation.size() != static_cast<size_t>(n) ||
                     s->climate.temperature_c.size() != static_cast<size_t>(n) ||
                     s->texture_a.size() != texels * 4 || s->texture_b.size() != texels * 4 ||
                     s->texture_d.size() != texels * 4;
        if (fresh && key != 0 && prev && prev->texture_ad_key == key &&
            prev->elevation.size() == static_cast<size_t>(n) &&
            prev->climate.temperature_c.size() == static_cast<size_t>(n) &&
            prev->texture_a.size() == texels * 4 && prev->texture_b.size() == texels * 4 &&
            prev->texture_d.size() == texels * 4) {
            s->elevation = prev->elevation;
            s->climate = prev->climate;
            s->texture_a = prev->texture_a;
            s->texture_b = prev->texture_b;
            s->texture_d = prev->texture_d;
            fresh = false;
        }
        s->texture_ad_key = key;
        if (fresh) {
            s->elevation = sim.elevation();
            climate.downscale(s->elevation, s->params.ocean_level_m, s->climate, threads);
        }
        s->texture_ad_fresh = fresh;

        uint64_t c_key = hash64(climate.annual_serial() * 0x9E3779B97F4A7C15ull ^ sim.terrain_serial());
        c_key = hash64(c_key ^ (static_cast<uint64_t>(sim.grid_generation()) << 32)) | 1u;
        bool fresh_c = c_key != s->texture_c_key || s->texture_c.size() != texels * 4;
        if (fresh_c && prev && prev->texture_c_key == c_key && prev->texture_c.size() == texels * 4) {
            s->texture_c = prev->texture_c;
            fresh_c = false;
        }
        s->texture_c_key = c_key;
        s->texture_c_fresh = fresh_c;
    }

    const int w = Snapshot::kTextureWidth;
    s->texture_height = (n + w - 1) / w;
    const size_t texels = static_cast<size_t>(w) * s->texture_height;
    // Every texel of a cell is written below; the padding past the last
    // cell is never read.
    s->texture_a.resize(texels * 4);
    s->texture_b.resize(texels * 4);
    s->texture_c.resize(texels * 4);
    s->texture_d.resize(texels * 4);
    s->texture_e.resize(texels * 4);
    const std::vector<float> &arrival = sim.eon().arrival_myr;
    const bool has_arrival = arrival.size() == static_cast<size_t>(climate.coarse().cell_count());
    const std::vector<float> &land_share = climate.land_share();
    // Texture F is rebuilt only when its key changes: a lent buffer that
    // already holds this key's texture is kept as it is.
    bool fresh_f = true;
    {
        // Part 1 has no life to show, so F is built once per planet and grid
        // (a brush stroke doesn't rebuild it); Part 2 follows the terrain over
        // the frozen climate's year (sprint 12: no yearly rebuild).
        uint64_t key = hash64(sim.eon_serial() * 0x9E3779B97F4A7C15ull ^ static_cast<uint64_t>(sim.grid_generation()));
        if (sim.locked()) key = hash64(key ^ sim.terrain_serial());
        // In the ages its growth follows what the player does to the land and the climate.
        if (sim.in_ages()) key = hash64(key ^ sim.terrain_serial() ^ (climate.annual_serial() * 0xC2B2AE3D27D4EB4Full));
        key = rain_shapes.empty() ? (key | 1u) : 0;
        fresh_f = key == 0 || key != s->texture_f_key || s->texture_f.size() != texels * 4;
        if (fresh_f && key != 0 && prev && prev->texture_f_key == key && prev->texture_f.size() == texels * 4) {
            s->texture_f = prev->texture_f;
            fresh_f = false;
        }
        s->texture_f_key = key;
    }
    s->texture_f.resize(texels * 4);
    // Texture G (Part 2): the society's last season on the known land.
    if (sim.locked()) {
        const SocietyView &view = sim.society_view_cached();
        if (view.key != s->texture_g_key || s->texture_g.size() != texels * 4) {
            if (prev && prev->texture_g_key == view.key && prev->texture_g.size() == texels * 4) {
                s->texture_g = prev->texture_g;
                s->texture_g_cells = prev->texture_g_cells;
                s->texture_g_key = view.key;
            } else {
                constexpr uint8_t kDefaultG[4] = {128, 0, 128, 0};
                if (s->texture_g.size() == texels * 4 && !s->texture_g_cells.empty()) {
                    for (int32_t c : s->texture_g_cells) {
                        if (c >= 0 && static_cast<size_t>(c) < texels)
                            std::copy_n(kDefaultG, 4, &s->texture_g[4 * static_cast<size_t>(c)]);
                    }
                } else {
                    s->texture_g.resize(texels * 4);
                    uint32_t *dst32 = reinterpret_cast<uint32_t *>(s->texture_g.data());
                    uint32_t def32 = 0;
                    std::memcpy(&def32, kDefaultG, 4);
                    std::fill_n(dst32, texels, def32);
                }
                s->texture_g_cells = view.cells;
                for (size_t i = 0; i < view.cells.size(); ++i)
                    std::copy_n(&view.rgba[4 * i], 4, &s->texture_g[4 * static_cast<size_t>(view.cells[i])]);
                s->texture_g_key = view.key;
            }
        }
    } else {
        s->texture_g.clear();
        s->texture_g_cells.clear();
        s->texture_g_key = 0;
    }
    // Texture H (Part 2): per-hex culture ID, night lights (Capabilities You Can See; this was
    // the secondary culture ID, which no shader read), population density, and flags.
    if (sim.locked()) {
        if (reuse_derived_match && s->texture_h_key != 0 && s->texture_h.size() == texels * 4) {
            // Kept via reuse->texture_h swap.
        } else if (prev_derived_match && prev->texture_h_key != 0 && prev->texture_h.size() == texels * 4) {
            if (s->texture_h_key != prev->texture_h_key || s->texture_h.size() != texels * 4) {
                s->texture_h = prev->texture_h;
                s->texture_h_cells = prev->texture_h_cells;
                s->texture_h_key = prev->texture_h_key;
            }
        } else {
            const Society &so = s->society;
            constexpr double kPopNormDenom = 10.819778284410283;  // log(1 + 50000)
            auto density = [&](const Group &g) {
                const double dens = std::clamp(std::log1p(std::max(g.population, 0.0)) / kPopNormDenom, 0.0, 1.0);
                return static_cast<uint8_t>(std::lround(dens * 255.0));
            };
            // Capabilities You Can See: the lights a place shows at night, from orbit
            // (channel G): its people, and what it knows how to do. Kilns make the
            // lamps, smiths and kilns burn late, and dressed stone and roads mark the
            // towns that gather people after dark. A band's fire is a spark; a city
            // with kilns, forges, masons and roads is a blaze.
            auto lights = [&](const Group &g) {
                if (g.survival.mobile()) return static_cast<uint8_t>(0);
                using namespace culture;
                const auto &u = g.culture.use;
                const double craft = 0.3 + 0.2 * u[kPottery] + 0.15 * u[kMasonry] +
                                     0.15 * std::max({u[kCopperWork], u[kBronze], u[kIronWork]}) + 0.1 * u[kRoads] +
                                     0.1 * u[kWheel];
                const double dens = std::clamp(std::log1p(std::max(g.population, 0.0)) / kPopNormDenom, 0.0, 1.0);
                return static_cast<uint8_t>(std::lround(std::clamp(dens * std::min(1.0, craft), 0.0, 1.0) * 255.0));
            };
            // Sprint 12 (F6.4): keyed on exactly what it holds, so it is rebuilt
            // and uploaded when a byte would change, not every season.
            uint64_t h_key = 0xcbf29ce484222325ull;
            const SocietyView &surface = sim.society_view_cached();
            fnv1a(h_key, surface.signs.data(), surface.signs.size());
            const LandUse &lk = so.land;
            fnv1a(h_key, lk.cell.data(), lk.cell.size() * sizeof(int32_t));
            fnv1a(h_key, lk.people.data(), lk.people.size() * sizeof(int32_t));
            fnv1a(h_key, lk.other.data(), lk.other.size() * sizeof(int32_t));
            fnv1a(h_key, lk.edge_inside.data(), lk.edge_inside.size() * sizeof(int32_t));
            for (const auto &g : so.groups) {
                const int32_t v[4] = {g.cell, g.people, density(g), lights(g)};
                fnv1a(h_key, v, sizeof(v));
                fnv1a(h_key, g.extent.data(), g.extent.size() * sizeof(int32_t));
            }
            for (const auto &c : so.contacts)
                if (c.war && c.current) {
                    const int32_t v[2] = {c.a, c.b};
                    fnv1a(h_key, v, sizeof(v));
                }
            h_key = hash64(h_key ^ sim.society_world().generation());  // another planet, or reshaped land
            h_key |= 1u;
            if (h_key != s->texture_h_key || s->texture_h.size() != texels * 4) {
                if (s->texture_h.size() == texels * 4 && !s->texture_h_cells.empty()) {
                    for (int32_t c : s->texture_h_cells) {
                        if (c >= 0 && static_cast<size_t>(c) < texels)
                            std::memset(&s->texture_h[4 * static_cast<size_t>(c)], 0, 4);
                    }
                    s->texture_h_cells.clear();
                } else {
                    s->texture_h.assign(texels * 4, static_cast<uint8_t>(0));
                    s->texture_h_cells.clear();
                }
                auto encode_id = [](int32_t pid) -> uint8_t {
                    return pid < 0 ? 0 : static_cast<uint8_t>((pid % 254) + 1);
                };
                const LandUse &lu = so.land;
                s->texture_h_cells.reserve(lu.cell.size() + lu.edge_inside.size() + so.groups.size() * 2 + surface.signs.size());
                for (size_t i = 0; i < lu.cell.size(); ++i) {
                    const int cell = lu.cell[i];
                    if (cell < 0 || cell >= n) continue;
                    uint8_t *px = &s->texture_h[4 * static_cast<size_t>(cell)];
                    px[0] = encode_id(lu.people[i]);
                    px[3] |= static_cast<uint8_t>(1u | (lu.other[i] >= 0 ? 4u : 0u));
                    s->texture_h_cells.push_back(cell);
                }
                for (const int32_t bc : lu.edge_inside) {
                    if (bc >= 0 && bc < n) {
                        s->texture_h[4 * static_cast<size_t>(bc) + 3] |= 2u;
                        s->texture_h_cells.push_back(bc);
                    }
                }
                auto pack_pair = [](int32_t a, int32_t b) -> uint64_t {
                    if (a > b) std::swap(a, b);
                    return (static_cast<uint64_t>(static_cast<uint32_t>(a)) << 32) | static_cast<uint32_t>(b);
                };
                std::vector<uint64_t> war_pairs;
                for (const auto &c : so.contacts) {
                    if (c.war && c.current && c.a != c.b && c.a >= 0 && c.b >= 0) war_pairs.push_back(pack_pair(c.a, c.b));
                }
                if (!war_pairs.empty()) {
                    std::sort(war_pairs.begin(), war_pairs.end());
                    war_pairs.erase(std::unique(war_pairs.begin(), war_pairs.end()), war_pairs.end());
                    const auto is_war = [&](int32_t a, int32_t b) {
                        return std::binary_search(war_pairs.begin(), war_pairs.end(), pack_pair(a, b));
                    };
                    const bool has_more = lu.more_begin.size() == lu.cell.size() + 1;
                    std::vector<int32_t> cell_peoples;
                    for (size_t i = 0; i < lu.cell.size(); ++i) {
                        const int cell = lu.cell[i];
                        if (cell < 0 || cell >= n) continue;
                        const int32_t p0 = lu.people[i];
                        const int32_t p1 = lu.other[i];
                        if (p1 < 0 && (!has_more || lu.more_begin[i] >= lu.more_begin[i + 1])) continue;
                        bool any_war = (p0 >= 0 && p1 >= 0 && p0 != p1 && is_war(p0, p1));
                        if (!any_war && has_more && lu.more_begin[i] < lu.more_begin[i + 1]) {
                            cell_peoples.clear();
                            if (p0 >= 0) cell_peoples.push_back(p0);
                            if (p1 >= 0) cell_peoples.push_back(p1);
                            for (int32_t m = lu.more_begin[i]; m < lu.more_begin[i + 1]; ++m) {
                                if (lu.more[static_cast<size_t>(m)] >= 0)
                                    cell_peoples.push_back(lu.more[static_cast<size_t>(m)]);
                            }
                            for (size_t a = 0; a < cell_peoples.size() && !any_war; ++a) {
                                for (size_t b = a + 1; b < cell_peoples.size(); ++b) {
                                    if (cell_peoples[a] != cell_peoples[b] && is_war(cell_peoples[a], cell_peoples[b])) {
                                        any_war = true;
                                        break;
                                    }
                                }
                            }
                        }
                        if (any_war) s->texture_h[4 * static_cast<size_t>(cell) + 3] |= 8u;
                    }
                }
                for (const auto &g : so.groups) {
                    if (g.cell < 0 || g.cell >= n) continue;
                    uint8_t *px = &s->texture_h[4 * static_cast<size_t>(g.cell)];
                    if (px[0] == 0) px[0] = encode_id(g.people);
                    const uint8_t val = density(g);
                    if (val > px[2]) px[2] = val;
                    px[3] |= 1u;
                    s->texture_h_cells.push_back(g.cell);
                    // A town's lights spread over its footprint.
                    const uint8_t lit = lights(g);
                    if (lit > px[1]) px[1] = lit;
                    for (const int32_t c : g.extent)
                        if (c >= 0 && c < n) {
                            uint8_t &e = s->texture_h[4 * static_cast<size_t>(c) + 1];
                            e = std::max(e, static_cast<uint8_t>(lit * 0.85));
                            s->texture_h_cells.push_back(c);
                        }
                }
                // Only surface weathering crosses to the renderer. Low four bits remain territory flags.
                for (size_t i = 0; i < surface.signs.size(); ++i) {
                    if (surface.signs[i] != 0) {
                        const int32_t sc = surface.cells[i];
                        s->texture_h[4 * static_cast<size_t>(sc) + 3] |= surface.signs[i] << 4;
                        s->texture_h_cells.push_back(sc);
                    }
                }
                s->texture_h_key = h_key;
            }
        }
    } else {
        s->texture_h.clear();
        s->texture_h_cells.clear();
        s->texture_h_key = 0;
    }
    if (sim.locked() && s->grid) {
        const Society &so = s->society;
        uint64_t kn_key = 0xcbf29ce484222325ull;
        const int64_t kn_vals[4] = {sim.grid_generation(), static_cast<int64_t>(std::llround(so.known_km * 100.0)),
                                    so.known_count, static_cast<int64_t>(so.known.size())};
        fnv1a(kn_key, kn_vals, sizeof(kn_vals));
        fnv1a(kn_key, &s->species.origin, sizeof(s->species.origin));
        kn_key |= 1u;
        if ((!s->terrain_tiles || s->terrain_grid_generation != s->grid_generation) && prev && prev->terrain_tiles &&
            prev->terrain_grid_generation == s->grid_generation) {
            s->terrain_tiles = prev->terrain_tiles;
            s->terrain_mask = prev->terrain_mask;
            s->terrain_grid_generation = prev->terrain_grid_generation;
        }
        if (!s->terrain_tiles || s->terrain_grid_generation != s->grid_generation) {
            auto mask = std::make_shared<std::vector<uint8_t>>(
                build_terrain_mask(*s->grid, s->elevation, s->params.ocean_level_m));
            s->terrain_tiles = std::make_shared<KnownTileGrid>(build_known_tile_grid(*s->grid, *mask));
            s->terrain_mask = std::move(mask);
            s->terrain_grid_generation = s->grid_generation;
        }
        if (kn_key != s->texture_known_key || s->texture_known.size() != texels) {
            if (prev && prev->texture_known_key == kn_key && prev->texture_known.size() == texels) {
                s->texture_known = prev->texture_known;
                s->texture_known_key = kn_key;
            } else {
                std::vector<uint8_t> raw_mask =
                    build_known_mask(*s->grid, so.known, s->species.origin, so.known_km, s->params.radius_km);
                s->texture_known.assign(texels, static_cast<uint8_t>(0));
                std::copy_n(raw_mask.data(), std::min(raw_mask.size(), texels), s->texture_known.data());
                s->texture_known_key = kn_key;
            }
        }
        // Build the lake & inland sea GPU texture (RGBAH) whenever drainage changes.
        const Drainage &drain = sim.society_world().drainage();
        std::vector<int32_t> beds;  // (where a mirror basin arose the ground is level for good)
        uint64_t beds_key = 0;
        for (const wonders::Region &r : so.wonders.regions) {
            beds.insert(beds.end(), r.floor.begin(), r.floor.end());
            if (!r.floor.empty()) fnv1a(beds_key, r.floor.data(), r.floor.size() * sizeof(int32_t));
        }
        const uint64_t lake_key = drain.built() ? ((drain.fingerprint() ^ beds_key) | 1u) : 0u;
        if (lake_key == 0u) {
            s->texture_lake.clear();
            s->texture_lake_key = 0;
            s->lake_water.reset();
        } else if (lake_key != s->texture_lake_key || s->texture_lake.size() != texels * 4) {
            if (prev && prev->texture_lake_key == lake_key && prev->texture_lake.size() == texels * 4) {
                s->texture_lake = prev->texture_lake;
                s->lake_water = prev->lake_water;
                s->texture_lake_key = lake_key;
            } else {
                const HexGrid &g = *s->grid;
                auto water = std::make_shared<LakeWater>(
                    build_lake_water(g, sim.society_world().elevation(), drain, sim.params().radius_km, beds));
                s->texture_lake = pack_lake_texture(g, s->elevation, drain, *water, texels);
                s->lake_water = std::move(water);
                s->texture_lake_key = lake_key;
            }
        }
    } else {
        s->texture_known.clear();
        s->texture_known_key = 0;
        // Part 1's water and streamed ground come from the runner's own survey (follow_water).
        s->texture_lake.clear();
        s->texture_lake_key = 0;
        s->lake_water.reset();
        s->terrain_tiles.reset();
        s->terrain_mask.reset();
        s->terrain_grid_generation = -1;
        s->society.sea_level_m = s->params.ocean_level_m;
    }
    const std::vector<float> &slope_e = climate.fine_slope_east();
    const std::vector<float> &slope_n = climate.fine_slope_north();
    const FineClimate &f = s->climate;
    const bool fresh_ad = s->texture_ad_fresh;
    const bool fresh_c = s->texture_c_fresh;
    const GridMapping &mapping = climate.mapping();
    const std::vector<float> &ash = sim.aerosols().ash();
    const std::vector<float> &haze = sim.aerosols().haze();
    const bool air = !sim.aerosols().clear_sky() && ash.size() == static_cast<size_t>(climate.coarse().cell_count());
    // Steam too faint to show in 8 bits doesn't make the texture change.
    const bool steaming = f.has_steam;
    // E as the lent buffer holds it (key and size) is kept like A to D.
    const uint64_t e_key = air || steaming ? 0 : (sim.terrain_serial() | (1ull << 63));
    s->texture_e_key = e_key;
    const double mean_ash_val = sim.aerosols().mean_ash() == 0.0 ? 0.0 : sim.aerosols().mean_ash();
    const double mean_haze_val = sim.aerosols().mean_haze() == 0.0 ? 0.0 : sim.aerosols().mean_haze();
    uint64_t e_build_k = kFnvOffset;
    const uint64_t e_u[9] = {
        air ? sim.tick() : 0ull, sim.terrain_serial(), static_cast<uint64_t>(sim.grid_generation()), s->texture_ad_key,
        static_cast<uint64_t>(air ? 1 : 0), static_cast<uint64_t>(steaming ? 1 : 0),
        static_cast<uint64_t>(sim.fate().ages.size()), static_cast<uint64_t>(sim.fate().strikes.size()),
        static_cast<uint64_t>(ash.size())};
    fnv1a(e_build_k, e_u, sizeof(e_u));
    fnv1a(e_build_k, &mean_ash_val, sizeof(mean_ash_val));
    fnv1a(e_build_k, &mean_haze_val, sizeof(mean_haze_val));
    e_build_k |= 1u;
    bool fresh_e = fresh_ad || s->texture_ad_key == 0 || s->texture_e.size() != texels * 4 ||
                   s->texture_e_build_key != e_build_k;
    if (fresh_e && !fresh_ad && s->texture_ad_key != 0 && prev && prev->texture_e_build_key == e_build_k &&
        prev->texture_e.size() == texels * 4) {
        s->texture_e = prev->texture_e;
        fresh_e = false;
    }
    s->texture_e_build_key = e_build_k;
    {
        uint64_t sky_k = kFnvOffset;
        const uint64_t cs = climate.shown_serial();
        const double sky_d[5] = {
            s->total_bar == 0.0 ? 0.0 : s->total_bar,
            sim.physics().gravity_ms2 == 0.0 ? 0.0 : sim.physics().gravity_ms2,
            s->annual_mean_temperature_c == 0.0 ? 0.0 : s->annual_mean_temperature_c,
            mean_ash_val,
            mean_haze_val};
        fnv1a(sky_k, &cs, sizeof(cs));
        fnv1a(sky_k, sky_d, sizeof(sky_d));
        sky_k |= 1u;
        if (reuse && reuse->sky_key == sky_k) {
            s->sky = reuse->sky;
        } else if (prev && prev->sky_key == sky_k) {
            s->sky = prev->sky;
        } else {
            // The sky reading: the share of the surface under ice and snow.
            const HexGrid &cg = climate.coarse();
            const auto &lf = climate.land_share();
            const auto &sea_ice = climate.sea_ice();
            const auto &snow = climate.snow();
            double iced = 0.0, area = 0.0;
            for (int c = 0; c < cg.cell_count(); ++c) {
                iced += cg.area(c) * (lf[c] * snow[c] + (1.0f - lf[c]) * sea_ice[c]);
                area += cg.area(c);
            }
            s->sky = read_sky(s->total_bar, sim.physics().gravity_ms2, s->annual_mean_temperature_c,
                              sim.aerosols().mean_ash(), sim.aerosols().mean_haze(), area > 0.0 ? iced / area : 0.0);
        }
        s->sky_key = sky_k;
    }
    // Pack in parallel chunks; each thread writes only its own cells.
    const double sea_level = s->params.ocean_level_m;
    // The sea's ice ends in the climate's coarse cells, whose corners would show in its edge. As drawn it thins
    // out over a few cells, and the shaders break that into floes and bays.
    // Fused double-buffered smoothing over only sea cells within 7 hops of non-zero ice (bit-identical).
    const float *ice_shown_ptr = f.ice.data();
    const float *ice_season_shown_ptr = f.ice_season.data();
    if (fresh_ad) {
        struct IceScratch {
            std::vector<float> now_a, next_a, now_b, next_b;
            std::vector<uint8_t> seen;
            std::vector<int32_t> active, prev_active, frontier, next_frontier;
        };
        static const ThreadScratch<IceScratch> ice_scratch;
        IceScratch &sc = ice_scratch.get();
        if (static_cast<int>(sc.now_a.size()) != n) {
            sc.now_a.assign(static_cast<size_t>(n), 0.0f);
            sc.next_a.assign(static_cast<size_t>(n), 0.0f);
            sc.now_b.assign(static_cast<size_t>(n), 0.0f);
            sc.next_b.assign(static_cast<size_t>(n), 0.0f);
            sc.seen.assign(static_cast<size_t>(n), 0);
            sc.prev_active.clear();
        } else {
            for (const int32_t c : sc.prev_active) {
                sc.now_a[static_cast<size_t>(c)] = 0.0f;
                sc.next_a[static_cast<size_t>(c)] = 0.0f;
                sc.now_b[static_cast<size_t>(c)] = 0.0f;
                sc.next_b[static_cast<size_t>(c)] = 0.0f;
                sc.seen[static_cast<size_t>(c)] = 0;
            }
        }
        sc.active.clear();
        sc.frontier.clear();
        const HexGrid &g = *s->grid;
        const auto kept_from = ice_read_from(g, std::max(1, threads));
        const std::vector<int32_t> &ice_from = *kept_from;
        const float *elev_ptr = s->elevation.data();
        const float *src_a = f.ice.data();
        const float *src_b = f.ice_season.data();
        // Its edge follows the climate's lines of latitude: read from a place some way off, it has capes and bights.
        for (int c = 0; c < n; ++c) {
            if (elev_ptr[c] > sea_level) continue;
            const int from_c = ice_from[static_cast<size_t>(c)];
            const int read_c = elev_ptr[from_c] <= sea_level ? from_c : c;
            const float va = src_a[read_c];
            const float vb = src_b[read_c];
            if (va != 0.0f || vb != 0.0f) {
                sc.now_a[static_cast<size_t>(c)] = va;
                sc.now_b[static_cast<size_t>(c)] = vb;
                sc.seen[static_cast<size_t>(c)] = 1;
                sc.active.push_back(c);
                sc.frontier.push_back(c);
            }
        }
        for (int hop = 0; hop < 7 && !sc.frontier.empty(); ++hop) {
            sc.next_frontier.clear();
            for (const int32_t c : sc.frontier) {
                const int eb = g.neighbor_begin(c), ee = g.neighbor_end(c);
                for (int e = eb; e < ee; ++e) {
                    const int o = g.neighbor(e);
                    if (sc.seen[static_cast<size_t>(o)] || elev_ptr[o] > sea_level) continue;
                    sc.seen[static_cast<size_t>(o)] = 1;
                    sc.active.push_back(o);
                    sc.next_frontier.push_back(o);
                }
            }
            sc.frontier.swap(sc.next_frontier);
        }
        const int na = static_cast<int>(sc.active.size());
        if (na > 0) {
            const int32_t *act = sc.active.data();
            const int nt = std::max(1, threads);
            for (int pass = 0; pass < 7; ++pass) {
                const float *na_ptr = sc.now_a.data();
                float *xa_ptr = sc.next_a.data();
                const float *nb_ptr = sc.now_b.data();
                float *xb_ptr = sc.next_b.data();
                auto smooth_range = [&](int begin, int end) {
                    for (int i = begin; i < end; ++i) {
                        const int c = act[i];
                        float sum_a = 0.0f, sum_b = 0.0f;
                        int count = 0;
                        const int eb = g.neighbor_begin(c), ee = g.neighbor_end(c);
                        for (int e = eb; e < ee; ++e) {
                            const int o = g.neighbor(e);
                            if (elev_ptr[o] > sea_level) continue;
                            sum_a += na_ptr[o];
                            sum_b += nb_ptr[o];
                            ++count;
                        }
                        if (count > 0) {
                            const float fc = static_cast<float>(count);
                            xa_ptr[c] = 0.25f * na_ptr[c] + 0.75f * sum_a / fc;
                            xb_ptr[c] = 0.25f * nb_ptr[c] + 0.75f * sum_b / fc;
                        } else {
                            xa_ptr[c] = na_ptr[c];
                            xb_ptr[c] = nb_ptr[c];
                        }
                    }
                };
                if (na >= 2048 && nt > 1) parallel_for(na, nt, smooth_range, 256);
                else smooth_range(0, na);
                sc.now_a.swap(sc.next_a);
                sc.now_b.swap(sc.next_b);
            }
        }
        sc.prev_active.swap(sc.active);
        ice_shown_ptr = sc.now_a.data();
        ice_season_shown_ptr = sc.now_b.data();
    }
    auto pack = [&](int begin, int end) {
    for (int c = begin; c < end; ++c) {
        // Paid rain over this cell: its share of the peak, and how it shows.
        double rain_wet = 0.0, rain_mm_yr = 0.0, clear = 0.0;
        for (const RainShape &r : rain_shapes) {
            const Vec3 &at = s->grid->center(c);
            if (dot(at, normalize(r.e.center)) < r.cos_reach) continue;
            const double fall = event_falloff(r.e, at, s->params.radius_km);
            if (r.e.rain_mm > 0.0) {
                rain_wet = std::max(rain_wet, r.ground * fall);
                rain_mm_yr += r.shown * r.e.rain_mm * fall / std::max(1e-6, r.e.end_years - r.e.start_years);
            } else {
                clear = std::max(clear, r.shown * std::min(1.0, 1.4 * fall) * r.e.hold_share);
            }
        }
        if (fresh_ad) {
            // The clouds (texture D) stay the climate's own: a cast's sky is drawn close to the land (air_view.gd).
            if (clear > 0.0) rain_mm_yr -= f.precipitation_mm_yr[c] * clear;
            const bool is_sea = s->elevation[c] <= sea_level;
            uint16_t *a = &s->texture_a[4 * static_cast<size_t>(c)];
            a[0] = float_to_half(s->elevation[c]);
            a[1] = float_to_half(f.temperature_c[c]);
            a[2] = float_to_half(static_cast<float>(f.precipitation_mm_yr[c] + rain_mm_yr));
            a[3] = float_to_half(is_sea ? ice_shown_ptr[c] : f.ice[c]);
            uint16_t *b = &s->texture_b[4 * static_cast<size_t>(c)];
            b[0] = float_to_half(static_cast<float>(f.biome[c]));
            b[1] = float_to_half(f.wind_east[c]);
            b[2] = float_to_half(f.wind_north[c]);
            b[3] = float_to_half(f.annual_temperature_c[c]);
            uint16_t *d = &s->texture_d[4 * static_cast<size_t>(c)];
            d[0] = float_to_half(f.cloud[c]);
            d[1] = float_to_half(f.current_east[c]);
            d[2] = float_to_half(f.current_north[c]);
            d[3] = float_to_half(is_sea ? ice_season_shown_ptr[c] : f.ice_season[c]);
        }
        if (fresh_c) {
            uint16_t *t = &s->texture_c[4 * static_cast<size_t>(c)];
            t[0] = float_to_half(slope_e[c]);
            t[1] = float_to_half(slope_n[c]);
            t[2] = float_to_half(f.annual_precipitation_mm[c]);
            t[3] = 0;
        }
        if (fresh_f) {
            // Texture F: life's arrival, its potential cover, the wet ground.
            uint8_t *t = &s->texture_f[4 * static_cast<size_t>(c)];
            const bool land = s->elevation[c] > sea_level;
            uint32_t code = 65535;
            if (has_arrival) {
                double sum = 0.0, wsum = 0.0;
                for (int k = 0; k < 3; ++k) {
                    const int cc = mapping.interp_cell(c, k);
                    if ((land_share[cc] >= 0.5f) != land) continue;
                    sum += mapping.interp_weight(c, k) * arrival[cc];
                    wsum += mapping.interp_weight(c, k);
                }
                const double myr = wsum > 1e-6 ? sum / wsum : arrival[mapping.parent(c)];
                if (myr < eon::kNeverMyr * 0.5)
                    code = static_cast<uint32_t>(std::clamp(std::lround(myr * Snapshot::kFArrivalPerMyr), 0l, 65534l));
            }
            t[0] = static_cast<uint8_t>(code >> 8);
            t[1] = static_cast<uint8_t>(code & 0xFF);
            double cover = 0.0;
            // Sprint 12: the ice of the year (from the annual temperature), not
            // the season the texture happened to be built in.
            const double ta = f.annual_temperature_c[c];
            if (land) {
                const double year_ice = ta < -10.0 ? 1.0 : std::clamp((0.5 - ta) / 6.0, 0.0, 1.0);
                cover = food_index(ta, f.annual_precipitation_mm[c]) * (1.0 - year_ice);
            } else {
                // Sea life gathers where the sea is shallow and where cold
                // currents bring up nutrients.
                const double year_ice = std::clamp((-1.0 - ta) / 8.0, 0.0, 1.0);
                const double depth = sea_level - s->elevation[c];
                const double shallow = 1.0 - std::clamp((depth - 100.0) / 1400.0, 0.0, 1.0);
                const double upwelling = std::clamp(-f.current_heat[c] / 20.0, 0.0, 1.0);
                cover = std::clamp(0.15 + 0.55 * shallow + 0.5 * upwelling, 0.0, 1.0) * (1.0 - year_ice);
            }
            t[2] = static_cast<uint8_t>(std::lround(std::clamp(cover, 0.0, 1.0) * 255.0));
            t[3] = static_cast<uint8_t>(std::lround(std::clamp(rain_wet, 0.0, 1.0) * 255.0));
        }
        if (!fresh_e) continue;
        uint8_t *e = &s->texture_e[4 * static_cast<size_t>(c)];
        double a_c = 0.0, h_c = 0.0;
        if (air) {
            for (int k = 0; k < 3; ++k) {
                const int cc = mapping.interp_cell(c, k);
                const double w = mapping.interp_weight(c, k);
                a_c += w * ash[cc];
                h_c += w * haze[cc];
            }
        }
        auto byte = [](double v) { return static_cast<uint8_t>(std::lround(std::clamp(v, 0.0, 1.0) * 255.0)); };
        e[0] = byte(a_c / Snapshot::kEAshMax);
        e[1] = byte(h_c / Snapshot::kEHazeMax);
        e[2] = byte(f.steam[c]);
        // The heat is signed: 127 is none, 0 and 254 the cold and warm ends.
        e[3] = static_cast<uint8_t>(std::lround(127.0 + 127.0 * std::clamp(f.current_heat[c] / Snapshot::kEHeatMax, -1.0, 1.0)));
    }
    };
    if (!fresh_ad && !fresh_c && !fresh_f && !fresh_e) {
        s->layer_times = sim.last_layer_times();
        s->publish_ms = ms_since(t0);
        return s;
    }
    parallel_for(n, std::max(1, threads), pack, 1);
    s->layer_times = sim.last_layer_times();
    s->publish_ms = ms_since(t0);
    return s;
}

SimRunner::SimRunner() : sim_(std::make_unique<Simulation>()) {
    latest_ = std::make_shared<Snapshot>();
    latest_preview_ = std::make_shared<PreviewSnapshot>();
    worker_threads_.store(parallel_threads());
}

void SimRunner::set_worker_threads(int n) {
    n = std::max(1, n);
    worker_threads_.store(n);
    set_parallel_threads(n);
}

SimRunner::~SimRunner() { stop(); }

void SimRunner::start() {
    if (running_.exchange(true)) return;
    water_stop_ = false;
    water_thread_ = std::thread([this] { water_loop(); });
    storms_stop_ = false;
    storms_thread_ = std::thread([this] { storms_loop(); });
    outlook_stop_ = false;
    outlook_thread_ = std::thread([this] { outlook_loop(); });
    thread_ = std::thread([this] { loop(); });
}

void SimRunner::stop() {
    if (!running_.exchange(false)) return;
    {
        std::lock_guard<std::mutex> lock(wake_mutex_);
    }
    wake_.notify_all();
    if (thread_.joinable()) thread_.join();
    {
        std::lock_guard<std::mutex> lock(water_mutex_);
        water_stop_ = true;
    }
    water_wake_.notify_all();
    if (water_thread_.joinable()) water_thread_.join();
    {
        std::lock_guard<std::mutex> lock(storms_mutex_);
        storms_stop_ = true;
    }
    storms_wake_.notify_all();
    if (storms_thread_.joinable()) storms_thread_.join();
    {
        std::lock_guard<std::mutex> lock(outlook_mutex_);
        outlook_stop_ = true;
    }
    outlook_wake_.notify_all();
    if (outlook_thread_.joinable()) outlook_thread_.join();
    drain_retired();
    // A save asked for just before stopping (Save, then Quit) must still land.
    finish_saves();
}

void SimRunner::enqueue(Request req) {
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        if (req.kind == Request::NewPlanet || req.kind == Request::Load) busy_.store(true);
        queue_.push_back(std::move(req));
        queued_.fetch_add(1);
    }
    std::lock_guard<std::mutex> lock(wake_mutex_);
    wake_.notify_all();
}

uint64_t SimRunner::new_planet(const WorldConfig &config) {
    Request r{Request::NewPlanet, config, {}, {}, {}, {}, {}, 0};
    r.serial = requested_serial_.fetch_add(1) + 1;
    const uint64_t serial = r.serial;
    enqueue(std::move(r));
    return serial;
}

uint64_t SimRunner::load(std::vector<uint8_t> bytes) {
    Request r{Request::Load, WorldConfig{}, std::move(bytes), {}, {}, {}, {}, 0};
    r.serial = requested_serial_.fetch_add(1) + 1;
    const uint64_t serial = r.serial;
    enqueue(std::move(r));
    return serial;
}

void SimRunner::save_to_file(const std::string &path, const SaveInfo &info, const std::string &previous_path) {
    enqueue(Request{Request::Save, WorldConfig{}, {}, path, previous_path, info, {}, 0});
}

void SimRunner::write_save(const Request &req) {
    namespace fs = std::filesystem;
    std::vector<uint8_t> bytes;
    {
        std::lock_guard<std::mutex> lock(sim_mutex_);
        if (has_planet_) bytes = sim_->save(req.info);
    }
    ++saves_done_;
    last_save_path_ = req.path;
    last_save_ok_ = false;
    if (bytes.empty()) {
        last_save_message_ = "Nothing to save yet.";
        return;
    }
    const fs::path target = fs::u8path(req.path);
    const fs::path tmp = fs::u8path(req.path + ".tmp");
    std::error_code ec;
    if (target.has_parent_path()) fs::create_directories(target.parent_path(), ec);
    bool written = false;
    {
        // A path-based stream opens wide (Unicode) paths on Windows too.
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        out.close();
        written = static_cast<bool>(out);
    }
    if (!written) {
        fs::remove(tmp, ec);
        last_save_message_ = "Could not write " + req.path;
        return;
    }
    // The old file stays until the new one is complete: never lose a save.
    if (!req.previous_path.empty() && fs::exists(target, ec)) fs::rename(target, fs::u8path(req.previous_path), ec);
    fs::rename(tmp, target, ec);
    if (ec) {
        last_save_message_ = "Could not replace " + req.path + ": " + ec.message();
        return;
    }
    last_save_ok_ = true;
    last_save_message_ = "Saved";
}

void SimRunner::keep_safe_point(const std::string &path, const std::string &name) {
    std::lock_guard<std::mutex> lock(safe_mutex_);
    safe_path_ = path;
    safe_name_ = name;
}

void SimRunner::watch_fate() {
    Request save{Request::Save, WorldConfig{}, {}, {}, {}, {}, {}, 0};
    {
        std::lock_guard<std::mutex> lock(sim_mutex_);
        if (!has_planet_) return;
        const int before = fate_stage_;
        fate_stage_ = static_cast<int>(sim_->fate_reading().stage);
        const bool first = before == static_cast<int>(FateStage::Calm) && fate_stage_ > before;
        // A blow that brings the alarm at once leaves the safe point from before it.
        if (!first || fate_stage_ >= static_cast<int>(FateStage::Alarm)) return;
    }
    {
        std::lock_guard<std::mutex> lock(safe_mutex_);
        if (safe_path_.empty()) return;
        save.path = safe_path_;
        save.info.name = safe_name_;
    }
    const std::time_t now = std::time(nullptr);
    char text[32];
    if (std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S", std::localtime(&now)) > 0) save.info.saved_at = text;
    write_save(save);
    safe_point_ = last_save_ok_;
}

void SimRunner::finish_saves() {
    std::deque<Request> pending;
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        pending.swap(queue_);
        queued_.store(0);
    }
    // In order: a command made before the save is in it. A new planet or a
    // load asked for while quitting is dropped (and what follows it with it).
    for (const Request &req : pending) {
        if (req.kind == Request::NewPlanet || req.kind == Request::Load) break;
        if (req.kind == Request::Save) {
            write_save(req);
        } else if (req.kind == Request::Apply) {
            std::lock_guard<std::mutex> lock(sim_mutex_);
            if (has_planet_) sim_->apply(req.command);
        }
    }
}

void SimRunner::release() {
    if (!clock_held_.exchange(false)) return;
    force_publish_.store(true);
    std::lock_guard<std::mutex> lock(wake_mutex_);
    wake_.notify_all();
}

void SimRunner::push(const Command &command) {
    Request r{Request::Apply, WorldConfig{}, {}, {}, {}, {}, command, 0};
    enqueue(std::move(r));
}

std::shared_ptr<const Snapshot> SimRunner::latest() const {
    std::lock_guard<std::mutex> lock(snapshot_mutex_);
    return latest_;
}

std::shared_ptr<const PreviewSnapshot> SimRunner::latest_preview() const {
    std::lock_guard<std::mutex> lock(preview_snap_mutex_);
    return latest_preview_;
}

void SimRunner::retire(std::shared_ptr<const Snapshot> snap) {
    if (!snap) return;
    std::lock_guard<std::mutex> lock(retire_mutex_);
    retired_snapshots_.push_back(std::move(snap));
}

void SimRunner::retire(std::shared_ptr<const PreviewSnapshot> pv) {
    if (!pv) return;
    std::lock_guard<std::mutex> lock(retire_mutex_);
    retired_previews_.push_back(std::move(pv));
}

void SimRunner::drain_retired() {
    std::vector<std::shared_ptr<const Snapshot>> snaps;
    std::vector<std::shared_ptr<const PreviewSnapshot>> pvs;
    {
        std::lock_guard<std::mutex> lock(retire_mutex_);
        snaps.swap(retired_snapshots_);
        pvs.swap(retired_previews_);
    }
}

std::vector<uint8_t> SimRunner::save() {
    std::lock_guard<std::mutex> lock(sim_mutex_);
    if (!has_planet_) return {};
    return sim_->save();
}

void SimRunner::set_preview(int tool, const Vec3 &where, int turn) {
    {
        std::lock_guard<std::mutex> lock(preview_mutex_);
        preview_tool_ = tool < 0 || tool > powers::kLastTool ? -1 : tool;
        preview_at_ = normalize(where);
        preview_turn_ = turn;
    }
    preview_dirty_.store(true);
    {
        std::lock_guard<std::mutex> lock(wake_mutex_);
    }
    wake_.notify_all();
}

void SimRunner::set_shape_preview(bool raise, double step_m, int rings) {
    {
        std::lock_guard<std::mutex> lock(preview_mutex_);
        preview_raise_ = raise;
        preview_step_m_ = step_m;
        preview_rings_ = rings;
    }
    preview_dirty_.store(true);
    {
        std::lock_guard<std::mutex> lock(wake_mutex_);
    }
    wake_.notify_all();
}

void SimRunner::set_watched_cell(int cell) {
    watched_cell_.store(cell);
    force_publish_.store(true);
    {
        std::lock_guard<std::mutex> lock(wake_mutex_);
    }
    wake_.notify_all();
}

SimRunner::JumpProgress SimRunner::jump_progress() const {
    std::lock_guard<std::mutex> lock(jump_mutex_);
    return jump_progress_;
}

void SimRunner::update_jump_progress_locked() {
    JumpProgress p;
    p.planet_serial = planet_serial_;
    if (has_planet_ && sim_ && sim_->locked() && sim_->jumping()) {
        const Jump &j = sim_->society().play.jump;
        const auto now = Clock::now();
        if (!jump_wall_active_) {
            jump_wall_active_ = true;
            jump_wall_start_ = now;
            jump_start_era_ = sim_->era_years();
        }
        p.running = true;
        p.era_years = sim_->era_years();
        p.from_years = j.from_years;
        p.to_years = j.to_years;
        p.population = sim_->society().population();
        p.group_count = static_cast<int32_t>(sim_->society().groups.size());
        p.elapsed_seconds = std::chrono::duration<double>(now - jump_wall_start_).count();
        const double done = std::max(0.0, p.era_years - jump_start_era_);
        p.years_per_second = p.elapsed_seconds >= 0.05 ? done / p.elapsed_seconds : 0.0;
    } else {
        jump_wall_active_ = false;
        if (has_planet_ && sim_ && sim_->locked()) {
            p.era_years = sim_->era_years();
            p.population = sim_->society().population();
            p.group_count = static_cast<int32_t>(sim_->society().groups.size());
        }
    }
    std::lock_guard<std::mutex> lock(jump_mutex_);
    p.serial = jump_progress_.serial + 1;
    jump_progress_ = p;
}

Watch SimRunner::act_goal(const Command &command) {
    std::lock_guard<std::mutex> lock(sim_mutex_);
    return has_planet_ ? sim_->act_goal(command) : Watch{};
}

ResourceSite SimRunner::resource_site(const Vec3 &where, int rings) {
    std::lock_guard<std::mutex> lock(sim_mutex_);
    if (!has_planet_) return ResourceSite{};
    return sim_->resource_site(where, rings);
}

FoodAdvice SimRunner::food_advice(int group) {
    std::lock_guard<std::mutex> lock(sim_mutex_);
    if (!has_planet_) return FoodAdvice{};
    return sim_->food_advice(group);
}

RouteStory SimRunner::route_story(int a, int b) {
    std::lock_guard<std::mutex> lock(sim_mutex_);
    if (!has_planet_) return RouteStory{};
    return sim_->route_story(a, b);
}

ResourcePlan SimRunner::plan_resource(int kind, int good, bool add, const Vec3 &where, int rings, double amount, int group) {
    std::lock_guard<std::mutex> lock(sim_mutex_);
    if (!has_planet_) return ResourcePlan{};
    return sim_->plan_resource(kind, good, add, where, rings, amount, group);
}

SaltReading SimRunner::read_salt(int group) {
    std::lock_guard<std::mutex> lock(sim_mutex_);
    if (!has_planet_ || !sim_->locked()) return {};
    return societas::read_salt(sim_->society(), sim_->society_world_mut(), group);
}

Explanation SimRunner::explain(int cell) {
    std::lock_guard<std::mutex> lock(sim_mutex_);
    if (!has_planet_ || cell < 0 || cell >= sim_->grid().cell_count()) return Explanation{};
    return sim_->climate().explain(cell, sim_->elevation(), sim_->params().ocean_level_m);
}

CommitPreview SimRunner::preview_commit() {
    std::lock_guard<std::mutex> lock(sim_mutex_);
    if (!has_planet_) {
        CommitPreview p;
        p.reason = "No planet yet.";
        return p;
    }
    return societas::preview_commit(*sim_);
}

StartReading SimRunner::start_reading(const Vec3 &where) {
    std::lock_guard<std::mutex> lock(sim_mutex_);
    if (!has_planet_ || sim_->era() != Era::Worldbuilding || !std::isfinite(where.x) || !std::isfinite(where.y) || !std::isfinite(where.z) || length(where) < 1e-9) return StartReading{};
    return sim_->start_assessor()->read(normalize(where));
}

std::vector<uint8_t> SimRunner::start_floor_map(int width, int height) {
    std::lock_guard<std::mutex> lock(sim_mutex_);
    if (!has_planet_ || sim_->era() != Era::Worldbuilding || width < 8 || height < 4 || width > 4096 || height > 2048) return {};
    return sim_->start_assessor()->floor_map(width, height);
}

StartReading SimRunner::start_suggestion() {
    std::lock_guard<std::mutex> lock(sim_mutex_);
    if (!has_planet_ || sim_->era() != Era::Worldbuilding) return StartReading{};
    const EonPlan plan = plan_eons(*sim_, true);
    if (!plan.valid) return StartReading{};
    return sim_->start_assessor()->read(plan.species.origin);
}

bool SimRunner::handle_queue() {
    bool changed = false;
    for (;;) {
        Request req;
        {
            std::lock_guard<std::mutex> lock(queue_mutex_);
            if (queue_.empty()) break;
            req = std::move(queue_.front());
            queue_.pop_front();
            queued_.fetch_sub(1);
        }
        if (req.kind == Request::Apply) {
            std::lock_guard<std::mutex> lock(sim_mutex_);
            if (has_planet_) {
                sim_->apply(req.command);
                changed = true;
            }
            continue;
        }
        if (req.kind == Request::Save) {
            write_save(req);
            changed = true;
            continue;
        }
        // Build the new world aside, then swap it in, so queries keep
        // working on the old one while this takes seconds.
        auto next = std::make_unique<Simulation>();
        std::string error;
        bool ok = false;
        if (req.kind == Request::NewPlanet) {
            ok = next->create(req.config, error);
            if (!ok) error = "Could not create the planet: " + error;
        } else {
            ok = next->load(req.bytes.data(), req.bytes.size(), error);
            if (!ok) error = "Could not load the save: " + error;
        }
        {
            std::lock_guard<std::mutex> lock(sim_mutex_);
            if (ok) {
                sim_ = std::move(next);
                pool_.clear();  // its buffers' keys describe the planet before
                last_published_.reset();
                has_ad_downscale_wall_ = false;
                cached_looks_serial_ = 0;
                cached_footprints_serial_ = 0;
                cached_settlement_levels_.clear();
                cached_ordinary_foods_.clear();
                cached_settlement_footprints_.clear();
                cached_people_looks_.clear();
                hardships_.reset();
                before_hardship_edit_.reset();
                hardship_change_ = {};
                ground_watch_.reset();
                chapter_green_planet_ = 0;
                chapter_green_stage_ = -1;
                chapter_green_before_ = -1.0;
                {
                    std::lock_guard<std::mutex> wlock(water_mutex_);
                    water_done_.reset();
                }
                {
                    std::lock_guard<std::mutex> olock(outlook_mutex_);
                    outlook_done_.reset();
                    outlook_key_ = 0;
                }
                has_planet_ = true;
                clock_held_.store(req.kind == Request::NewPlanet && req.config.hold);
                fate_stage_ = static_cast<int>(sim_->fate_reading().stage);
                safe_point_ = false;
                last_message_.clear();
                jump_first_published_ = false;
                jump_wall_active_ = false;
            } else {
                last_message_ = error;
            }
            // Answered either way: a failed load leaves the planet before,
            // and the view may trust it again.
            planet_serial_ = req.serial;
            update_jump_progress_locked();
        }
        changed = true;
    }
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        bool planet_pending = false;
        for (const Request &r : queue_)
            if (r.kind == Request::NewPlanet || r.kind == Request::Load) planet_pending = true;
        if (!planet_pending) busy_.store(false);
    }
    return changed;
}

std::shared_ptr<Snapshot> SimRunner::take_spare() {
    // Prefer the most recent spare so reuse_soc_match, reuse_derived_match, and
    // texture_ad_key hit on intra-season snapshots instead of recycling the oldest stale entry.
    for (auto it = pool_.rbegin(); it != pool_.rend(); ++it) {
        // Only the pool holds it: neither latest_ nor any view does, and no
        // one can reach it again.
        if (it->use_count() == 1) {
            // Pairs with the last other holder's release, so its reads of the
            // buffers happen before we write them.
            std::atomic_thread_fence(std::memory_order_acquire);
            std::shared_ptr<Snapshot> spare = std::move(*it);
            pool_.erase(std::next(it).base());
            return spare;
        }
    }
    return nullptr;
}

PreviewSnapshot SimRunner::compute_preview_locked() {
    // The preview's settings are copied out under the preview
    // lock and worked out after it (review F10): the view's
    // set_preview never waits for a plan or a preview.
    int tool = -1, turn = 0;
    Vec3 at{0.0, 0.0, 1.0};
    bool raise = true;
    double step_m = ground::kDefaultStepM;
    int rings = 0;
    {
        std::lock_guard<std::mutex> lock(preview_mutex_);
        tool = preview_tool_;
        turn = preview_turn_;
        at = preview_at_;
        raise = preview_raise_;
        step_m = preview_step_m_;
        rings = preview_rings_;
    }
    PreviewSnapshot pv;
    pv.planet_serial = planet_serial_;
    // What the act would be judged by, beside what it would do.
    const auto keep = [&](const auto &plan) {
        const Watch w = sim_->plan_goal(plan);
        pv.goal = {w.goal, w.caveat};
    };
    if (tool >= 0 && has_planet_ && sim_->locked()) {
        pv.preview_tool = tool;
        if (tool == kRiverToolIndex)
            keep(pv.river_plan = sim_->plan_river(at));
        else if (tool == ground::kShapeToolIndex)
            keep(pv.shape_plan = sim_->plan_shape(at, raise, step_m, rings));
        else if (tool == ground::kRevealToolIndex) {
            keep(pv.reveal_plan = sim_->plan_reveal(at));
            pv.reveal_cells = sim_->reveal_candidates();
        } else if (tool == upheaval::kEaseToolIndex)
            keep(pv.ease_plan = sim_->plan_ease(at));
        else if (tool >= powers::kSpringTool) {
            keep(pv.power_plan = sim_->plan_power(tool, at, raise));  // a pass opens with the brush's "raise"
            if (tool == powers::kPassTool && raise) pv.pass_sites = sim_->pass_candidates(at);
        }
        else if (weather_dock(tool))
            keep(pv.preview = sim_->preview_weather(static_cast<WeatherTool>(weather_index(tool)), at, turn));
    }
    return pv;
}

void SimRunner::publish_preview() {
    auto pv = std::make_shared<PreviewSnapshot>();
    {
        std::lock_guard<std::mutex> lock(sim_mutex_);
        *pv = compute_preview_locked();
    }
    pv->version = ++preview_version_;
    std::lock_guard<std::mutex> lock(preview_snap_mutex_);
    latest_preview_ = std::move(pv);
}

// --- Part 1's water ---------------------------------------------------------------

std::shared_ptr<const PlanetWater> SimRunner::survey(const WaterJob &job) {
    const Snapshot &s = *job.from;
    const size_t texels = static_cast<size_t>(Snapshot::kTextureWidth) * static_cast<size_t>(s.texture_height);
    auto out = std::make_shared<PlanetWater>(survey_water(*s.grid, s.elevation, s.params.ocean_level_m, s.climate.annual_temperature_c,
                                                          s.climate.annual_precipitation_mm, s.params.radius_km, texels,
                                                          s.craft ? s.craft->guides : std::vector<Diversion>{}));
    out->key = job.key;
    out->planet = job.planet;
    out->grid_generation = s.grid_generation;
    return out;
}

// --- The storms of a climate still being shaped --------------------------------------

void SimRunner::storms_loop() {
    std::unique_lock<std::mutex> lock(storms_mutex_);
    for (;;) {
        storms_wake_.wait(lock, [this] { return storms_stop_ || storms_job_; });
        if (storms_stop_) return;
        const std::unique_ptr<Simulation::StormJob> job = std::move(storms_job_);
        const uint64_t planet = storms_job_planet_;
        lock.unlock();
        std::shared_ptr<const storms::Regime> done = job->run();
        lock.lock();
        storms_done_ = std::move(done);
        storms_planet_ = planet;
        storms_busy_ = false;
        force_publish_.store(true);
        {
            std::lock_guard<std::mutex> wake(wake_mutex_);
        }
        wake_.notify_all();
    }
}

void SimRunner::follow_storms(const std::shared_ptr<Snapshot> &snap, uint64_t climate_serial) {
    const double year = std::max(1e-9, sim_->year_earth_years());
    snap->weather_years = sim_->locked() ? sim_->era_years() : sim_->time_years() / year;
    snap->weather_rate = snap->paused ? 0.0 : sim_->speed_years_per_second() / (sim_->locked() ? 1.0 : year);
    if (sim_->locked()) {
        snap->storms = sim_->storms();
        return;
    }
    std::lock_guard<std::mutex> lock(storms_mutex_);
    snap->storms = storms_planet_ == planet_serial_ ? storms_done_ : nullptr;
    // A new planet's at once; after that when the climate has moved on, no more than every other second, and
    // not in the middle of a stroke.
    uint64_t key = kFnvOffset;
    const uint64_t of[3] = {climate_serial, planet_serial_, snap->terrain_serial};
    fnv1a(key, of, sizeof(of));
    if (storms_busy_ || key == storms_climate_ || !running_.load()) return;
    if (snap->storms && (sim_->shaping() || ms_since(storms_asked_) < 2000.0)) return;
    storms_climate_ = key;
    storms_asked_ = Clock::now();
    storms_busy_ = true;
    storms_job_planet_ = planet_serial_;
    storms_job_ = std::make_unique<Simulation::StormJob>(sim_->storm_job());
    storms_wake_.notify_all();
}

void SimRunner::water_loop() {
    std::unique_lock<std::mutex> lock(water_mutex_);
    for (;;) {
        water_wake_.wait(lock, [this] { return water_stop_ || water_job_.from; });
        if (water_stop_) return;
        const WaterJob job = std::move(water_job_);
        water_job_ = {};
        lock.unlock();
        auto done = survey(job);
        lock.lock();
        // A planet asked for meanwhile has its own survey already (follow_water): this one is then too late.
        if (!water_done_ || water_done_->planet <= done->planet) water_done_ = std::move(done);
        water_busy_.store(false);
        // The view hears of it at once, though time may stand still.
        force_publish_.store(true);
        {
            std::lock_guard<std::mutex> wake(wake_mutex_);
        }
        wake_.notify_all();
    }
}

void SimRunner::outlook_loop() {
    std::unique_lock<std::mutex> lock(outlook_mutex_);
    for (;;) {
        outlook_wake_.wait(lock, [this] { return outlook_stop_ || !outlook_job_.world.empty(); });
        if (outlook_stop_) return;
        const OutlookJob job = std::move(outlook_job_);
        outlook_job_ = {};
        lock.unlock();
        auto done = std::make_shared<const AgesOutlook>(look_ahead(job.world, job.green_before));
        lock.lock();
        outlook_done_ = std::move(done);
        outlook_key_ = job.key;
        outlook_busy_ = false;
        force_publish_.store(true);
        {
            std::lock_guard<std::mutex> wake(wake_mutex_);
        }
        wake_.notify_all();
    }
}

void SimRunner::follow_outlook(const std::shared_ptr<Snapshot> &snap) {
    Snapshot::AgesView &j = snap->journey;
    if (j.stage < 0) return;
    if (j.edits == 0) {
        if (chapter_green_planet_ != planet_serial_ || chapter_green_stage_ != j.stage) {
            chapter_green_planet_ = planet_serial_;
            chapter_green_stage_ = j.stage;
            chapter_green_before_ = j.green_share;
        }
        return;
    }
    const double green_hint = (chapter_green_planet_ == planet_serial_ && chapter_green_stage_ == j.stage)
                                  ? chapter_green_before_
                                  : -1.0;
    uint64_t key = kFnvOffset;
    const uint64_t of[4] = {planet_serial_, static_cast<uint64_t>(j.stage), sim_->hardship_edit(), sim_->terrain_serial()};
    fnv1a(key, of, sizeof(of));
    key |= 1u;
    {
        std::lock_guard<std::mutex> lock(outlook_mutex_);
        j.outlook = outlook_done_;
        j.outlook_behind = outlook_key_ != key;
        if (!j.outlook_behind || outlook_busy_ || j.settling || sim_->shaping()) return;
    }
    if (!running_.load()) {
        // Scripted runs have no thread.
        j.outlook = std::make_shared<const AgesOutlook>(look_ahead(sim_->save(), green_hint));
        j.outlook_behind = false;
        std::lock_guard<std::mutex> lock(outlook_mutex_);
        outlook_done_ = j.outlook;
        outlook_key_ = key;
        return;
    }
    std::vector<uint8_t> world = sim_->save();
    std::lock_guard<std::mutex> lock(outlook_mutex_);
    outlook_busy_ = true;
    outlook_job_ = {std::move(world), key, green_hint};
    outlook_wake_.notify_all();
}

void SimRunner::follow_water(const std::shared_ptr<Snapshot> &snap, uint64_t climate_serial) {
    // The land it depends on: its cells, the sea and the planet itself.
    uint64_t key = kFnvOffset;
    const uint64_t land[3] = {snap->terrain_serial, planet_serial_, static_cast<uint64_t>(snap->grid_generation)};
    fnv1a(key, land, sizeof(land));
    std::shared_ptr<const PlanetWater> have;
    {
        std::lock_guard<std::mutex> lock(water_mutex_);
        have = water_done_;
    }
    if (have && (have->planet != planet_serial_ || have->grid_generation != snap->grid_generation || have->drainage.cells != snap->grid->cell_count())) have.reset();
    // New land at once, and a changing climate about once a second.
    const bool behind = !have || have->key != key;
    const bool drifted = have && !snap->paused && climate_serial != 0 && ms_since(water_asked_) > 1200.0;
    const bool rested = snap->paused || !have || ms_since(water_asked_) > 400.0;
    // Without a survey of this planet, one is done here, though the thread may still be busy with the planet before.
    if (!have || (((behind && rested) || drifted) && !water_busy_.load())) {
        WaterJob job{snap, key, planet_serial_};
        water_asked_ = Clock::now();
        if (running_.load() && have) {
            water_busy_.store(true);
            std::lock_guard<std::mutex> lock(water_mutex_);
            water_job_ = std::move(job);
            water_wake_.notify_all();
        } else {
            // A new planet appears with its rivers; and scripted runs have no thread.
            have = survey(job);
            std::lock_guard<std::mutex> lock(water_mutex_);
            water_done_ = have;
        }
    }
    const bool same_water = snap->water == have;
    snap->water = have;
    snap->water_behind = have->key != key;
    if (!same_water || snap->rivers.size() != have->rivers.size() || snap->river_geometry_key != have->river_geometry_key) {
        snap->rivers = have->rivers;
        snap->river_populated.assign(have->rivers.size(), 0);
    }
    snap->river_geometry_key = have->river_geometry_key;
    snap->river_passage_key = snap->river_colour_key = have->river_flow_key;
    snap->lake_water = have->lakes;
    const uint64_t lake_key = have->drainage.fingerprint() | 1u;
    if (snap->texture_lake_key != lake_key || snap->texture_lake.size() != have->lake_texture.size()) {
        snap->texture_lake = have->lake_texture;
        snap->texture_lake_key = lake_key;
    }
    snap->terrain_mask = have->mask;
    snap->terrain_tiles = have->tiles;
    watch_ground(*snap, snap->paused ? 0.05 : std::clamp(snap->speed_years_per_second * 2e-5, 0.5, 12.0));
}

// Counts the ground that changed, so that the view draws those tiles again and no others.
void SimRunner::watch_ground(Snapshot &snap, double tolerance_m) {
    ground_watch_.look(snap.grid, snap.elevation, snap.params.ocean_level_m, snap.fine, snap.lake_water, tolerance_m,
                       snap.terrain_serial);
    snap.ground_counts = ground_watch_.counts();
}

void SimRunner::publish(double tick_ms) {
    std::shared_ptr<Snapshot> snap;
    std::shared_ptr<PreviewSnapshot> pv_out;
    preview_dirty_.store(false);
    {
        std::lock_guard<std::mutex> lock(sim_mutex_);
        if (has_planet_) {
            if (sim_->locked()) (void)sim_->society_view();
            bool refresh_ad = true;
            if (sim_->locked() && !sim_->paused() && last_published_ && last_published_->texture_ad_key != 0 &&
                has_ad_downscale_wall_ && last_ad_terrain_serial_ == sim_->terrain_serial() &&
                last_ad_grid_generation_ == sim_->grid_generation() && last_ad_annual_ == sim_->annual_climate()) {
                const double min_ms = sim_->speed_years_per_second() >= 2.5 ? 550.0 : 300.0;
                refresh_ad = ms_since(last_ad_downscale_wall_) >= min_ms;
            }
            snap = build_snapshot(*sim_, ++version_, worker_threads_.load(), take_spare(), last_published_.get(),
                                  refresh_ad);
            if (snap->texture_ad_fresh || !has_ad_downscale_wall_ || snap->texture_ad_key == 0) {
                last_ad_downscale_wall_ = Clock::now();
                has_ad_downscale_wall_ = true;
                last_ad_terrain_serial_ = snap->terrain_serial;
                last_ad_grid_generation_ = snap->grid_generation;
                last_ad_annual_ = snap->annual_climate;
            }
            const auto survey_start = Clock::now();
            // A drag is one edit (like undo). Between edits, let the annual
            // climate settle and update the survey at a slower cadence than
            // the animated surface, including on faster time settings.
            if (!sim_->locked()) {
                const uint64_t edit = sim_->hardship_edit();
                if (!hardships_ || (!sim_->shaping() && (hardship_edit_ != edit ||
                    (!sim_->paused() && sim_->tick() - hardship_tick_ >= 45)))) {
                    auto next = survey_hardships(*sim_);
                    if (hardships_ && hardship_edit_ != edit) {
                        before_hardship_edit_ = hardships_;
                        hardship_change_ = greatest_hardship_change(*hardships_, *next);
                    }
                    hardships_ = std::move(next);
                    hardship_key_ = version_;
                    hardship_edit_ = edit;
                    hardship_tick_ = sim_->tick();
                }
                snap->hardships = hardships_;
                snap->before_hardship_edit = before_hardship_edit_;
                snap->hardship_change = hardship_change_;
                snap->hardship_key = hardship_key_;
                snap->hardship_edit = hardship_edit_;
            } else {
                hardships_.reset();
                before_hardship_edit_.reset();
                hardship_change_ = {};
            }
            if (!sim_->locked()) follow_water(snap, sim_->climate().annual_serial());
            else watch_ground(*snap, 0.05);
            follow_storms(snap, sim_->climate().annual_serial());
            follow_outlook(snap);
            snap->publish_ms += ms_since(survey_start);
            if (sim_->locked()) {
                const uint64_t sser = sim_->society_serial();
                const double sera = sim_->era_years();
                if (cached_looks_serial_ != sser || cached_looks_era_ != sera) {
                    cached_settlement_levels_ = sim_->settlement_levels();
                    cached_ordinary_foods_ = sim_->ordinary_foods();
                    cached_people_looks_ = sim_->people_looks();
                    cached_looks_serial_ = sser;
                    cached_looks_era_ = sera;
                }
                if (cached_footprints_serial_ != sser) {
                    cached_settlement_footprints_ = sim_->settlement_footprints();
                    cached_footprints_serial_ = sser;
                }
                uint64_t lkey = kFnvOffset;
                const double sera_n = sera == 0.0 ? 0.0 : sera;
                fnv1a(lkey, &sser, sizeof(sser));
                fnv1a(lkey, &sera_n, sizeof(sera_n));
                lkey |= 1u;
                if (snap->looks_key != lkey) {
                    snap->settlement_levels = cached_settlement_levels_;
                    snap->ordinary_foods = cached_ordinary_foods_;
                    snap->people_looks = cached_people_looks_;
                    snap->looks_key = lkey;
                }
                if (snap->footprints_serial != sser || sser == 0) {
                    snap->settlement_footprints = cached_settlement_footprints_;
                    snap->footprints_serial = sser;
                }
            } else {
                snap->settlement_levels.clear();
                snap->ordinary_foods.clear();
                snap->settlement_footprints.clear();
                snap->people_looks.clear();
                snap->looks_key = 0;
                snap->footprints_serial = 0;
            }
            {
                PreviewSnapshot pv = compute_preview_locked();
                snap->preview_tool = pv.preview_tool;
                snap->preview = pv.preview;
                snap->river_plan = pv.river_plan;
                snap->shape_plan = pv.shape_plan;
                snap->reveal_plan = pv.reveal_plan;
                snap->reveal_cells = pv.reveal_cells;
                snap->pass_sites = pv.pass_sites;
                snap->ease_plan = pv.ease_plan;
                snap->power_plan = pv.power_plan;
                snap->goal = pv.goal;
                pv_out = std::make_shared<PreviewSnapshot>(std::move(pv));
            }
            pool_.push_back(snap);
            if (pool_.size() > 6) pool_.erase(pool_.begin());
            const int watched = watched_cell_.load();
            if (watched >= 0 && watched < sim_->grid().cell_count())
                snap->watched = sim_->climate().explain(watched, sim_->elevation(), sim_->params().ocean_level_m);
        } else {
            snap = std::make_shared<Snapshot>();
            snap->version = ++version_;
            pv_out = std::make_shared<PreviewSnapshot>();
            pv_out->planet_serial = planet_serial_;
        }
    }
    if (pv_out) {
        pv_out->version = ++preview_version_;
        std::shared_ptr<const PreviewSnapshot> old_pv;
        {
            std::lock_guard<std::mutex> lock(preview_snap_mutex_);
            old_pv = std::move(latest_preview_);
            latest_preview_ = std::move(pv_out);
        }
    }
    snap->held = clock_held_.load();
    snap->paused = snap->paused || snap->held;
    snap->busy = busy_.load();
    snap->planet_serial = planet_serial_;
    snap->message = last_message_;
    snap->saves_done = saves_done_;
    snap->safe_point = safe_point_;
    snap->last_save_ok = last_save_ok_;
    snap->last_save_path = last_save_path_;
    snap->last_save_message = last_save_message_;
    if (tick_ms > 0.0) last_tick_ms_ = tick_ms;
    snap->tick_ms = last_tick_ms_;
    snap->achieved_years_per_second = snap->paused ? -1.0 : pace_.achieved;
    if (has_planet_) last_published_ = snap;
    else last_published_.reset();
    std::shared_ptr<const Snapshot> old_latest;
    {
        std::lock_guard<std::mutex> lock(snapshot_mutex_);
        old_latest = std::move(latest_);
        latest_ = std::move(snap);
    }
}

// The pace time keeps: the clock's advance over at least a second of wall time.
// Reset whenever time stops, the speed changes or the clock jumps (a load, a
// new planet), so the figure always describes the speed now chosen.
void SimRunner::measure_pace(bool time_runs) {
    const double clock = sim_->locked() ? sim_->era_years() : sim_->time_years();
    const auto now = Clock::now();
    const int speed = sim_->speed_index();
    const bool changed = !time_runs || speed != pace_.speed || clock < pace_.clock;
    if (changed || !pace_.open) {
        pace_.open = time_runs;
        pace_.speed = speed;
        pace_.clock = clock;
        pace_.wall = now;
        if (changed) pace_.achieved = -1.0;
        return;
    }
    const double seconds = std::chrono::duration<double>(now - pace_.wall).count();
    if (seconds < 1.0) return;
    pace_.achieved = (clock - pace_.clock) / seconds;
    pace_.clock = clock;
    pace_.wall = now;
}

void SimRunner::loop() {
    const auto period = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / kTickHz));
    auto next = Clock::now();
    double tick_ms = 0.0;
    bool was_busy = false;
    while (running_.load()) {
        drain_retired();
        // An early wake solely for a tool preview updates only the lightweight
        // PreviewSnapshot without running an extra tick or full build_snapshot().
        if (Clock::now() < next && queued_.load() == 0 && !force_publish_.load() && !busy_.load()) {
            if (preview_dirty_.exchange(false)) publish_preview();
            std::unique_lock<std::mutex> lock(wake_mutex_);
            wake_.wait_until(lock, next, [this] {
                return !running_.load() || queued_.load() > 0 || force_publish_.load() || preview_dirty_.load();
            });
            continue;
        }
        if (busy_.load() && !was_busy) publish();  // let the view show progress
        was_busy = busy_.load();
        bool changed = handle_queue();
        bool time_runs = false, settles = false;
        bool jumping_now = false, just_started_jump = false;
        uint64_t tick = 0;
        {
            std::lock_guard<std::mutex> lock(sim_mutex_);
            if (has_planet_ && !clock_held_.load()) {
                const bool was_running = !sim_->paused();
                const bool was_jumping = sim_->jumping();
                // A chapter's climate settles though its clock stands: shown every other step.
                settles = sim_->age_settling() && sim_->ages().settling % kPublishInterval == 0;
                const bool settling = sim_->age_settling();
                const auto t0 = Clock::now();
                sim_->step();
                tick_ms = ms_since(t0);
                if (settling && !sim_->age_settling()) changed = true;
                time_runs = !sim_->paused();
                tick = sim_->tick();
                jumping_now = sim_->jumping();
                if (was_jumping && !jumping_now) changed = true;
                if (jumping_now && !jump_first_published_) {
                    just_started_jump = true;
                    jump_first_published_ = true;
                    changed = true;
                }
                if (!jumping_now) jump_first_published_ = false;
                if (was_jumping || jumping_now || jump_wall_active_) update_jump_progress_locked();
                measure_pace(time_runs);
                // The simulation stopped time itself (Part 2's attention): the
                // view must see the pause, though no command asked for it.
                if (was_running && !time_runs) changed = true;
            }
        }
        watch_fate();
        if (force_publish_.exchange(false)) changed = true;
        // During an active Time Jump, skip intermediate heavy snapshots and the
        // 30 Hz wall-clock sleep so the simulation runs at full CPU speed while
        // the view reads lightweight jump_progress() every frame without hitches.
        // The first jump tick still publishes once and yields one frame so the
        // UI transitions cleanly into the jumping state.
        if (changed || (!jumping_now && (settles || (time_runs && tick % kPublishInterval == 0)))) {
            publish(tick_ms);
        } else if (!jumping_now && preview_dirty_.exchange(false)) {
            publish_preview();
        }
        if (jumping_now && !just_started_jump) {
            next = Clock::now();
            continue;
        }
        next += period;
        const auto now = Clock::now();
        if (next < now - period) next = now;  // fell behind: do not try to catch up
        // Sprint 12 (review F10): new work or a preview wakes the thread at
        // once (the predicate used to check only for stopping, so every wake
        // went back to sleep until the next tick).
        std::unique_lock<std::mutex> lock(wake_mutex_);
        wake_.wait_until(lock, next, [this] {
            return !running_.load() || queued_.load() > 0 || force_publish_.load() || preview_dirty_.load();
        });
    }
}

void SimRunner::run_ticks_now(int n) {
    handle_queue();
    for (int i = 0; i < std::max(n, 1); ++i) {
        {
            std::lock_guard<std::mutex> lock(sim_mutex_);
            if (has_planet_ && !clock_held_.load() && i < n) sim_->step();
        }
        watch_fate();
    }
    publish();
}

}  // namespace societas
