#include "society_internal.h"

#include <algorithm>

namespace societas {
namespace {

bool ready_home(const Group *g) { return g && !g->survival.mobile() && g->population > 0.0; }
bool fed(const Group *g) { return ready_home(g) && g->food_year >= 0.9 && g->hunger <= 0.1; }

bool connects(const Route &r, int a, int b) {
    return (r.from == a && r.to == b) || (r.from == b && r.to == a);
}

bool sacred_destination(const Society &s, const Group &g) {
    return g.flood_myth >= 0 || std::any_of(s.projects.begin(), s.projects.end(), [&](const auto &site) {
        return Society::landmark_kind(site.kind) && site.site == g.id && site.reading == 1;
    });
}

const Contact *peaceful_contact(const Society &s, int a, int b) {
    if (a > b) std::swap(a, b);
    const auto it = std::find_if(s.contacts.begin(), s.contacts.end(), [&](const auto &c) {
        return c.a == a && c.b == b && c.current && !c.war &&
               s.season_start_years - c.last_raid_years >= peoples::kRaidYears;
    });
    return it == s.contacts.end() ? nullptr : &*it;
}

bool found_refuge(const Society &s, const Group &g) {
    return std::any_of(s.marks.begin(), s.marks.end(), [&](const Mark &m) {
        return m.group == g.id && m.cell != g.cell && s.season_start_years - m.years <= 5.0 &&
               (m.cause == RuinCause::War || m.cause == RuinCause::Flood || m.cause == RuinCause::Raid);
    });
}

bool spend_stock(Group &g, int good, double amount) {
    if (amount <= 0.0 || g.econ.stock[good] < amount) return false;
    const double before = g.econ.stock[good];
    g.econ.stock[good] -= amount;
    g.econ.flow.write().imported_stock[good] *= g.econ.stock[good] / before;
    g.econ.year.write().used[good] += amount;
    if (economy::is_food(good)) g.stores -= amount;
    return true;
}

}  // namespace

bool Society::landmark_kind(int kind) {
    return (kind >= FloodStair && kind <= SharedGrainHouse) || kind == CommonHarbour || kind == NamesOfDead || kind == SacredGrove;
}

Society::ProjectPlan Society::plan_work(int32_t id, int kind) const {
    const auto *host = group(id);
    if (!fed(host)) return {false, -1, -1, "Choose a settled community with secure food."};
    if (std::any_of(projects.begin(), projects.end(), [&](const auto &p) { return p.site == id && p.kind == kind; }))
        return {false, -1, -1, "This community already has this work or agreement."};
    const auto &g = *host;
    const auto *p = people_of(g.people);
    if (!p) return {};
    const bool masons = g.culture.uses(culture::kMasonry);
    const bool sacred = std::any_of(myths.begin(), myths.end(), [&](const Myth &m) { return m.people == g.people && m.blessed; });
    const bool harbour = std::any_of(routes.begin(), routes.end(), [&](const Route &r) {
        return (r.from == id || r.to == id) && r.open && r.by_sea() && r.total > 0.0;
    });
    if (kind == Pilgrimage) {
        for (const auto &link : links) {
            if (link.a != id && link.b != id) continue;
            const auto *other = group(link.a == id ? link.b : link.a);
            if (link.sea == 0.0 && fed(other) && g.people == other->people && sacred_destination(*this, *other))
                return {true, other->id, g.cell, "Walk to the sacred site at " + detail::town(*other) + "."};
        }
    }
    if (kind == RefugeCompact && g.stores > 0.75 * g.population && g.econ.stock[economy::kGrain] > 0.0) {
        // An old link can still identify displaced households while their travelling band has no trade route.
        for (const auto &link : links) {
            if (link.a != id && link.b != id) continue;
            const auto *other = group(link.a == id ? link.b : link.a);
            if (!other || !other->survival.mobile() || !found_refuge(*this, *other) ||
                (g.people != other->people && !peaceful_contact(*this, g.people, other->people))) continue;
            return {true, other->id, g.cell, "Offer these displaced households grain and a safe place near " + detail::town(g) + "."};
        }
    }
    if (landmark_kind(kind)) {
        const double timber = std::max(1.0, 0.01 * g.population);
        if (g.econ.stock[economy::kTimber] < timber)
            return {false, -1, -1, "The builders need timber and secure food until the next harvest."};
        if (kind == FloodStair) return {masons && g.above_flood(), g.cell, -1, "Requires masons and a living memory of high water."};
        if (kind == StoneCircle) return {masons && sacred, g.cell, -1, "Requires masons and a people with a sacred place."};
        if (kind == Beacon) return {harbour, g.cell, -1, "Requires a harbour that has handled sea cargo."};
        if (kind == SharedGrainHouse)
            return {!charter_members(id).empty() && masons, g.cell, -1, "Requires masons and connected granary settlements."};
        if (kind == BridgeNames) {
            for (const auto &r : routes) {
                const auto *other = group(r.from == id ? r.to : r.from);
                if (!masons || (r.from != id && r.to != id) || !r.open || !fed(other) ||
                    !peaceful_contact(*this, g.people, other->people)) continue;
                for (const auto &bridge : bridges)
                    if (std::find(r.path.begin(), r.path.end(), bridge.cell) != r.path.end())
                        return {true, bridge.cell, other->id, "Dedicate the existing crossing together after harvest."};
            }
            return {false, -1, -1, "Requires a bridge carrying peaceful trade between two peoples and a village with masons."};
        }
        if (kind == CommonHarbour) {
            for (const auto &r : routes) {
                const auto *other = group(r.from == id ? r.to : r.from);
                if ((r.from == id || r.to == id) && r.open && r.by_sea() && r.total > 0.0 && fed(other) &&
                    peaceful_contact(*this, g.people, other->people))
                    return {true, g.cell, other->id, "Build a shared landing for the ships already trading on this passage."};
            }
            return {false, -1, -1, "Requires an existing sea passage shared with another people."};
        }
    }

    for (const auto &r : routes) {
        if (!r.open || !(r.carried_bits & 0xfu) || (r.from != id && r.to != id)) continue;
        const auto *other = group(r.from == id ? r.to : r.from);
        if (!ready_home(other)) continue;
        const auto *c = peaceful_contact(*this, g.people, other->people);
        if (g.people != other->people && !c) continue;
        switch (kind) {
        case Pilgrimage:
            if (g.people == other->people && sacred_destination(*this, *other))
                return {true, other->id, g.cell, "Follow the road to the sacred site at " + detail::town(*other) + "."};
            break;
        case MarriageAlliance:
            if (c && c->culture.familiar >= 0.3 && fed(other))
                return {true, other->id, g.cell, "Arrange reciprocal visits and hospitality with " + detail::town(*other) + "."};
            break;
        case TideCharts:
            if (c && r.by_sea() && p->sail_since >= 0)
                return {true, other->id, g.cell, "Send pilots on the working passage to " + detail::town(*other) + "."};
            break;
        case WaterCouncil:
            if (c && r.river > 0 && g.culture.uses(culture::kCanals) && other->culture.uses(culture::kCanals))
                return {true, other->id, g.cell, "Maintain waterworks on both ends of the river route."};
            break;
        case SeedFleet:
            if (r.from == id && r.by_sea() && r.good == economy::kGrain && g.crop >= 0 && !(other->tamed & (1u << g.crop)))
                return {true, other->id, g.cell, "Send real seed grain to " + detail::town(*other) + " if the crop fits its land."};
            break;
        case RefugeCompact:
            if (r.from == id && r.good == economy::kGrain && found_refuge(*this, *other))
                return {true, other->id, g.cell, "Support the displaced households now living at " + detail::town(*other) + "."};
            break;
        }
    }
    return {false, -1, -1, "Requires a working route to a community that can share this agreement."};
}

bool Society::season_work(AcumenProject &p, SocietyWorld &world, double now, bool harvest, Species *species) {
    Group *host = group(p.site);
    Group *other = group(landmark_kind(p.kind) ? p.b : p.a);
    const auto age = season - p.started;
    auto log = [&](std::string title, std::string text, int c) {
        RecordEntry e;
        e.kind = RecordKind::Milestone;
        e.years = now;
        e.title = std::move(title);
        e.text = std::move(text);
        e.cause_record = p.record;
        e.has_place = c >= 0;
        if (e.has_place) e.place = world.grid().center(c);
        add(e);
    };
    auto failed = [&](int cell) {
        acumen = std::min(100000000, acumen + cost(p.kind));
        log(std::string(project_name(p.kind)) + " could not begin", "The conditions lapsed before the work began. Acumen returned.", cell);
        return true;
    };
    if (landmark_kind(p.kind)) {
        const bool crossing = p.kind == BridgeNames && std::any_of(bridges.begin(), bridges.end(),
            [&](const auto &b) { return b.cell == p.a; });
        const bool inhabited = ready_home(host) && (p.kind == BridgeNames ? crossing : host->cell == p.a);
        if (p.reading == 0 && (harvest || !inhabited)) {
            const bool sacred_site = p.kind != StoneCircle || (host && std::any_of(myths.begin(), myths.end(), [&](const Myth &m) {
                return m.people == host->people && m.blessed &&
                       world.distance_km(m.place, world.grid().center(p.a)) <= std::max(1.0, m.radius_km);
            }));
            if (!inhabited || !fed(host) ||
                !sacred_site ||
                (p.b >= 0 && (!fed(other) || !peaceful_contact(*this, host->people, other->people))) ||
                !spend_stock(*host, economy::kTimber, std::max(1.0, 0.01 * host->population)))
                return failed(p.a);
            p.reading = 1;
            if (p.kind == SharedGrainHouse) {
                auto members = charter_members(p.site);
                if (!members.empty() && reserve_charters.size() < 64)
                    reserve_charters.push_back({season + 100, p.record, std::move(members)});
            }
            log(std::string(project_name(p.kind)) + " stands",
                "The builders at " + detail::town_in(*host) + " finished the work with timber from their stores." +
                (other ? " They share the landmark with " + detail::town_in(*other) + "." : ""), p.a);
        } else if (p.reading == 1 && !inhabited) {
            p.reading = 2;
            log("The ruins of " + std::string(project_name(p.kind)), "The builders have left. The landmark remains.", p.a);
        } else if (p.reading == 1 && harvest && host) {
            if (p.kind == FloodStair && host->year_flood > 0.0)
                log("A new high-water mark", "The flood stair is used to compare this flood with remembered high water.", p.a);
            if (p.kind == StoneCircle)
                log("A year read in stone", "Observers recorded the harvest at " + detail::pct(host->last_harvest_ratio) + " of usual.", p.a);
            if ((p.kind == Beacon || p.kind == CommonHarbour) &&
                std::any_of(routes.begin(), routes.end(), [&](const Route &r) {
                    return r.by_sea() && r.open && r.cargo_years >= now - 1.0 && (r.from == p.site || r.to == p.site);
                }) && spend_stock(*host, economy::kTimber, std::max(0.1, host->population / 4000.0)))
                log(p.kind == Beacon ? "The beacon is lit" : "The shared landing is in use",
                    "The harbour set aside timber while ships carried real cargo on its approaches.", p.a);
        }
        return false;
    }
    if (p.kind == SeedFleet || p.kind == RefugeCompact) {
        if (p.reading > 0) return age >= 8;
        return age >= 8 ? failed(p.b) : false;
    }
    if (!ready_home(host) || !ready_home(other) ||
        (host->people != other->people && !peaceful_contact(*this, host->people, other->people))) {
        if (p.reading == 0) return failed(p.b);
        log(std::string(project_name(p.kind)) + " ends", "The communities can no longer keep the agreement.", p.b);
        return true;
    }
    if (!harvest) return false;
    const auto trip = std::find_if(routes.begin(), routes.end(), [&](const Route &r) {
        return connects(r, p.site, p.a) && r.open && r.cargo_years >= now - 1.0 &&
               (p.kind != TideCharts || r.by_sea()) && (p.kind != WaterCouncil || r.river > 0.0);
    });
    bool road_open = trip != routes.end();
    if (!road_open && species && p.kind == Pilgrimage && sacred_destination(*this, *other)) {
        detail::Ctx x{*this, world, *species, {}, now};
        road_open = std::any_of(links.begin(), links.end(), [&](const TradeLink &link) {
            return link.sea == 0.0 && ((link.a == p.site && link.b == p.a) || (link.b == p.site && link.a == p.a)) &&
                   detail::link_closed(x, link).empty();
        });
    }
    if (!road_open || !fed(host) || !fed(other)) {
        if (age >= 12 && p.reading == 0) return failed(p.b);
        return age >= 100;
    }
    const double grain = std::max(0.05, host->population / 960.0);
    const double timber = std::max(0.1, std::min(host->population, other->population) / 4000.0);
    if (p.kind == WaterCouncil) {
        if (host->econ.stock[economy::kTimber] < timber || other->econ.stock[economy::kTimber] < timber)
            return age >= 100;
        spend_stock(*host, economy::kTimber, timber);
        spend_stock(*other, economy::kTimber, timber);
        for (auto *community : {host, other})
            if (community->culture.knows(culture::kCanals))
                community->culture.use[culture::kCanals] = std::min(1.0f, community->culture.use[culture::kCanals] + 0.04f);
    } else if (host->stores - grain < 0.75 * host->population || !spend_stock(*host, economy::kGrain, grain)) {
        return age >= 100;
    }
    ++p.reading;
    if (p.kind == TideCharts) {
        if (auto *people = people_of(other->people); people && people->sail_since < 0)
            people->boat_years += 1.0;
    }
    if (p.kind == MarriageAlliance || p.kind == Pilgrimage) {
        for (auto *community : {host, other}) {
            if (auto *people = people_of(community->people))
                people->culture.belief[culture::kGuestRight] = std::min(1.0f, people->culture.belief[culture::kGuestRight] + 0.04f);
        }
        for (auto &c : contacts)
            if ((c.a == host->people && c.b == other->people) || (c.b == host->people && c.a == other->people))
                c.culture.familiar = std::min(1.0, c.culture.familiar + 0.05);
    }
    log(project_name(p.kind), detail::town_in(*host) + " and " + detail::town_in(*other) +
        (p.kind == WaterCouncil ? " drew timber from both stores to tend their canals."
                               : " received a party that carried provisions along their working route."), other->cell);
    return age >= 100;
}

}  // namespace societas
