#include "society_internal.h"

#include <algorithm>
#include <map>

namespace societas {
namespace {

bool secure(const Group *g) { return g && !g->survival.mobile() && g->food_year >= 0.85 && g->hunger <= 0.10; }
bool connected(const Route &r, int a, int b) {
    return (r.from == a && r.to == b) || (r.from == b && r.to == a);
}

bool timber(Group &g, double amount) {
    auto &stock = g.econ.stock[economy::kTimber];
    if (stock < amount) return false;
    g.econ.flow.write().imported_stock[economy::kTimber] *= (stock - amount) / stock;
    stock -= amount;
    g.econ.year.write().used[economy::kTimber] += amount;
    return true;
}

}  // namespace

bool Society::active_project(int kind, int32_t group) const {
    return std::any_of(projects.begin(), projects.end(), [&](const auto &p) {
        return p.kind == kind && p.site == group && p.reading == 1;
    });
}

bool Society::common_measure(int32_t a, int32_t b) const {
    return std::any_of(projects.begin(), projects.end(), [&](const auto &p) {
        return p.kind == KeeperOfWeights && p.reading == 1 &&
               ((p.site == a && p.a == b) || (p.site == b && p.a == a));
    });
}

Society::ProjectPlan Society::plan_craft(int32_t id, int kind) const {
    const auto *g = group(id);
    if (!secure(g)) return {false, -1, -1, "Choose a settled community with secure food."};
    if (std::any_of(projects.begin(), projects.end(), [&](const auto &p) { return p.kind == kind && p.site == id; }))
        return {false, -1, -1, "This community already has this work."};
    switch (kind) {
    case OrchardKeeper:
        return {g->crop >= 0 && g->way == Way::Farming, g->cell, -1,
                "Train growers to select stock adapted to their climate. New strains travel with grain trade."};
    case SpringInspection:
        return {g->culture.uses(culture::kCanals), g->cell, -1, "Set aside timber each spring to service existing canals."};
    case SacredGrove:
        return {g->flood_myth >= 0 || std::any_of(myths.begin(), myths.end(), [&](const auto &m) {
                    return m.people == g->people && m.blessed;
                }), g->cell, -1, "A community with a sacred story can spare a stand if its district has woodland."};
    case NamesOfDead:
        for (auto it = record.rbegin(); it != record.rend(); ++it) {
            if (it->open || !it->has_place || it->people != g->people) continue;
            const auto lost = std::find_if(problems.begin(), problems.end(), [&](const auto &p) {
                return p.record == it->id && p.deaths > 0.0;
            });
            if (it->kind == RecordKind::War || lost != problems.end())
                return {true, g->cell, it->id, "Keep a memorial to " + it->title + " at " + detail::town(*g) + "."};
        }
        return {false, -1, -1, "Requires an ended war or a recorded loss of life."};
    }
    for (const auto &route : routes) {
        if (!route.open || !(route.carried_bits & 0xfu) || (route.from != id && route.to != id)) continue;
        const Group *other = group(route.from == id ? route.to : route.from);
        if (!secure(other)) continue;
        if (std::any_of(projects.begin(), projects.end(), [&](const auto &p) {
            return p.kind == kind && p.site == other->id && p.a == id;
        })) continue;
        if (kind == KeeperOfWeights)
            return {true, other->id, g->cell, "Teach a common measure with the traders at " + detail::town(*other) + "."};
        if (kind == SeedExchange && g->way == Way::Farming && other->way == Way::Farming &&
            g->crop >= 0 && other->crop >= 0 && g->crop != other->crop &&
            !(g->tamed & (1u << other->crop)) && !(other->tamed & (1u << g->crop)))
            return {true, other->id, g->cell, "At harvest, trade actual planting stocks with " + detail::town(*other) + "."};
        if (kind == BridgeAid)
            for (const auto &bridge : bridges)
                if (std::find(route.path.begin(), route.path.end(), bridge.cell) != route.path.end())
                    return {true, other->id, bridge.cell, "Set aside timber together to keep the crossing usable."};
    }
    return {false, -1, -1, "Requires a working route and a partner able to take part."};
}

bool Society::season_craft(AcumenProject &p, SocietyWorld &world, double now, bool harvest, Species *species) {
    Group *g = group(p.site);
    const auto age = season - p.started;
    auto log = [&](std::string title, std::string text, int cell) {
        RecordEntry e;
        e.kind = RecordKind::Milestone;
        e.years = now;
        e.title = std::move(title);
        e.text = std::move(text);
        e.cause_record = p.record;
        e.has_place = cell >= 0;
        e.people = g ? g->people : -1;
        if (e.has_place) e.place = world.grid().center(cell);
        add(e);
    };
    auto cancel = [&](int cell) {
        acumen = std::min(100000000, acumen + cost(p.kind));
        log(std::string(project_name(p.kind)) + " could not begin", "The conditions changed before work began. Acumen returned.", cell);
        return true;
    };
    if (p.kind == SettlementAtlas) {
        if (atlas_season < 0) {
            atlas = survey_atlas(world.grid(), world.elevation());
            atlas_season = season;
            p.reading = 1;
        }
        return false;
    }
    if (p.kind == NamesOfDead || p.kind == SacredGrove) {
        if (!g || g->cell != p.a) {
            if (p.reading == 0) return cancel(p.a);
            if (p.reading == 1) {
                p.reading = 2;
                log("The old " + std::string(project_name(p.kind)), "The settlement is gone. Its place of memory remains.", p.a);
            }
            return false;
        }
        if (p.reading == 0 && harvest) {
            const auto &land = world.land(g->cell);
            if (p.kind == SacredGrove) {
                const auto site = world.grid().center(p.a);
                const bool sacred = g->flood_myth >= 0 || std::any_of(myths.begin(), myths.end(), [&](const auto &m) {
                    return m.people == g->people && m.blessed &&
                           world.distance_km(m.place, site) <= std::max(1.0, m.radius_km);
                });
                if (!sacred || land.forest < 0.30) return cancel(p.a);
            }
            p.reading = 1;
            log(project_name(p.kind), p.kind == SacredGrove
                ? "The community spares a fifth of the timber it could cut here."
                : "The memorial keeps the account from the Record, including the other side where it is known.", p.a);
        }
        if (p.reading == 1 && p.kind == NamesOfDead && harvest && age % 20 < 4) {
            const auto story = std::find_if(record.begin(), record.end(), [&](const auto &e) { return e.id == p.b; });
            if (story != record.end()) {
                Voice v;
                v.id = next_voice++;
                v.years = now;
                v.people = g->people;
                v.group = g->id;
                v.place = world.grid().center(p.a);
                v.where = detail::town(*g);
                v.role = VoiceRole::Elder;
                v.topic = VoiceTopic::Myth;
                v.speaker = person_name(world.seed(), detail::key_of(world.seed(), g->id, p.record, age / 20));
                v.text = "We still tell this at the memorial. " + story->text;
                v.truth = story->text;
                if (voices.size() >= chronicles::kKept) voices.erase(voices.begin());
                voices.push_back(std::move(v));
            }
        }
        return false;
    }
    if (!g || g->survival.mobile()) return p.reading == 0 ? cancel(p.b >= 0 ? p.b : p.a) : true;
    if (p.kind == OrchardKeeper) {
        if (harvest && age >= 12 && g->crop >= 0 && secure(g) && p.reading == 0) {
            p.reading = 1;
            log("The orchard keeper starts selecting seed", "Local strains can now adapt faster and travel with grain.", g->cell);
        }
        return age >= 100;
    }
    if (p.kind == SpringInspection) {
        if (season_of_year() == 0 && secure(g) && g->culture.uses(culture::kCanals) &&
            timber(*g, std::max(0.1, g->population / 2400.0))) {
            g->culture.use[culture::kCanals] = std::min(1.0f, g->culture.use[culture::kCanals] + 0.035f);
            p.reading = 1;
            log("The spring inspection", detail::town_in(*g) + " supplied timber and labour to its existing canals.", g->cell);
        }
        return age >= 48;
    }
    Group *other = group(p.a);
    if (!other || other->survival.mobile()) return p.reading == 0 ? cancel(p.b) : true;
    if (!harvest) return false;
    const bool trade = std::any_of(routes.begin(), routes.end(), [&](const auto &r) {
        return r.open && r.cargo_years >= now - 1.0 && connected(r, p.site, p.a);
    });
    if (p.kind == KeeperOfWeights) {
        if (trade && !p.reading) log("A common measure", "The partners use the same weights, reducing handling losses.", g->cell);
        if (trade) p.reading = 1;
        else if (p.reading == 1) p.reading = 2;
    } else if (p.kind == SeedExchange && trade && species) {
        const int a = g->crop, b = other->crop;
        if (g->way != Way::Farming || other->way != Way::Farming || a < 0 || b < 0 || a == b ||
            ((g->tamed & living::bit(b)) && (other->tamed & living::bit(a))) ||
            detail::kind_factor(world, *g, a, other->cell, 0) < 0.45 ||
            detail::kind_factor(world, *other, b, g->cell, 0) < 0.45) return cancel(p.b);
        const double grain = std::max(0.1, std::min(g->population, other->population) / 960.0);
        if (g->econ.stock[economy::kGrain] < grain || other->econ.stock[economy::kGrain] < grain ||
            g->stores - grain < 0.75 * g->population || other->stores - grain < 0.75 * other->population) return cancel(p.b);
        for (Group *d : {g, other}) {
            double &stock = d->econ.stock[economy::kGrain];
            d->econ.flow.write().imported_stock[economy::kGrain] *= (stock - grain) / stock;
            stock -= grain;
            d->stores -= grain;
            d->econ.year.write().used[economy::kGrain] += grain;
        }
        detail::Ctx x{*this, world, *species, {}, now};
        detail::tame(x, *other, a, false, nullptr, g->adapt[a]);
        detail::tame(x, *g, b, false, nullptr, other->adapt[b]);
        log("Two farmers exchange seed", "Each sent real planting grain along a working route. Both strains suit their new soil.", g->cell);
        return true;
    } else if (p.kind == BridgeAid) {
        const double amount = std::max(0.1, std::min(g->population, other->population) / 2400.0);
        if (secure(g) && secure(other) && world.drainage().river(p.b) && !world.drainage().lake[p.b] &&
            g->econ.stock[economy::kTimber] >= amount && other->econ.stock[economy::kTimber] >= amount) {
            timber(*g, amount);
            timber(*other, amount);
            p.reading = 1;
            if (std::none_of(bridges.begin(), bridges.end(), [&](const auto &b) { return b.cell == p.b; })) {
                const int32_t record_id = next_record;
                log("The bridge is restored", "Both communities supplied timber and workers to reopen their crossing.", p.b);
                bridges.push_back({p.b, g->id, g->people, now, record_id});
            } else {
                log("The bridge crews meet", "The partners supplied timber to improve the approaches and reduce cargo losses.", p.b);
            }
        } else if (p.reading == 1) p.reading = 2;
    }
    if (p.kind == SeedExchange && age >= 8) return cancel(p.b);
    return age >= 48;
}

std::vector<Society::AtlasSite> Society::survey_atlas(const HexGrid &grid, const std::vector<float> &elevation) const {
    std::map<int32_t, AtlasSite> map;
    auto put = [&](int c, uint8_t feature) -> AtlasSite & {
        auto &r = map[c];
        r.cell = c;
        r.features |= feature;
        return r;
    };
    for (const auto &g : groups)
        put(g.cell, AtlasHome).name = g.name.empty() ? g.place : g.name;
    for (const auto &r : roads) put(r.cell, AtlasRoad);
    for (const auto &m : marks) put(m.cell, AtlasRuin);
    for (const auto &p : projects)
        if (landmark_kind(p.kind) && p.reading == 2) put(p.a, AtlasRuin);
    for (int cell = 0; cell < static_cast<int>(known.size()) && cell < grid.cell_count(); ++cell) {
        if (!(known[cell] & kKnown) || elevation[cell] <= sea_level_m) continue;
        for (int e = grid.neighbor_begin(cell); e < grid.neighbor_end(cell); ++e)
            if (elevation[grid.neighbor(e)] <= sea_level_m) {
                put(cell, AtlasCoast);
                break;
            }
    }
    std::vector<AtlasSite> rows;
    rows.reserve(map.size());
    for (auto &[cell, row] : map) {
        (void)cell;
        rows.push_back(std::move(row));
    }
    return rows;
}

void Society::save_atlas(ByteWriter &w) const {
    w.put(atlas_season);
    w.put<uint32_t>(static_cast<uint32_t>(atlas.size()));
    for (const auto &row : atlas) {
        w.put(row.cell); w.put(row.features); w.put_string(row.name);
    }
}

bool Society::load_atlas(ByteReader &r, int cells) {
    uint32_t count = 0;
    if (!r.get(atlas_season) || atlas_season < -1 || atlas_season > season ||
        !r.get(count) || count > static_cast<uint32_t>(cells) ||
        (atlas_season < 0 && count != 0) || (atlas_season >= 0 && !project(SettlementAtlas))) return false;
    atlas.resize(count);
    int previous = -1;
    for (auto &row : atlas) {
        if (!r.get(row.cell) || row.cell <= previous || row.cell >= cells || !r.get(row.features) ||
            row.features == 0 || row.features > 15 || !r.get_string(row.name, 4096)) return false;
        previous = row.cell;
    }
    return true;
}

}  // namespace societas
