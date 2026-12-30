#include "societas/sim/street_life.h"

#include <algorithm>
#include <cmath>

#include "societas/sim/society.h"

namespace societas::street {

namespace {

// Why they are short: the trouble they belong to says so, or the year's own losses do.
Cause food_cause(const Society &s, const Group &g) {
    if (const Problem *p = s.problem(g.problem); p && p->stage != ProblemStage::Over) {
        switch (p->kind) {
            case ProblemKind::Drought: return Cause::Drought;
            case ProblemKind::Flood: return Cause::Flood;
            case ProblemKind::Cold: return Cause::Cold;
            case ProblemKind::Crowding: return Cause::Crowding;
        }
    }
    const double most = std::max({g.outlook_dry, g.outlook_flood, g.outlook_cold});
    if (most >= 0.08) return most == g.outlook_dry ? Cause::Drought : most == g.outlook_flood ? Cause::Flood : Cause::Cold;
    return Cause::Hunger;
}

// A storm that took something from them within a year. A gale that cost them nothing is weather, not a blow.
bool costly(const storm_lore::Strike &k, const Group &g, double now) {
    return k.group == g.id && k.cell == g.cell && k.years <= now && now - k.years <= kMendYears &&
           (k.dead >= 1.0f || k.lost >= 0.01 * g.population || k.crop >= 0.05f);
}

// The last such storm, or null.
const storm_lore::Strike *last_strike(const Society &s, const Group &g, double now) {
    for (auto it = s.stormlore.recent.rbegin(); it != s.stormlore.recent.rend(); ++it) {
        if (costly(*it, g, now)) return &*it;
    }
    return nullptr;
}

}  // namespace

StormHomes storm_homes(const Society &s, const Group &g, double now) {
    StormHomes out;
    if (g.survival.mobile()) return out;
    for (const storm_lore::Strike &k : s.stormlore.recent) {
        if (!costly(k, g, now)) continue;
        // A quarter of the homes at 41 m/s and nearly all at 60. Stone and brick hold better, as they do in what
        // rebuilding costs (storm_lore::damage).
        const double blow = std::clamp((k.wind_ms - storm_lore::kLossMs) / (storm_lore::kGreatMs - storm_lore::kLossMs), 0.0, 1.0);
        const double share = 0.9 * std::pow(blow, 1.35) * (g.culture.uses(culture::kMasonry) ? 0.55 : 1.0);
        if (share <= out.share) continue;
        out.share = share;
        out.season = std::clamp(static_cast<int32_t>((now - k.years) / kMendYears * 4.0), 0, 3);
        out.storm = static_cast<uint32_t>(k.storm ^ (k.storm >> 32));
    }
    return out;
}

Reading read(const Society &s, const Group &g, bool on_river, double now) {
    Reading r;
    const ProblemStage stage = group_trouble_stage(g);
    r.hungry = stage == ProblemStage::Crisis;
    r.short_of_food = r.hungry || stage == ProblemStage::Warning;
    r.dry = g.season_rain < 0.7 || (on_river && g.season_river < 0.7);
    if (!g.above_flood() && g.season_river > kHighRiver && (on_river || g.last_food.flood > 0.0))
        r.high_water = std::clamp((g.season_river - kHighRiver) / (kTopRiver - kHighRiver), 0.05, 1.0);
    r.harvest = g.way == Way::Farming && s.season_of_year() == people::kHarvestSeason && g.grown > 0.0;
    r.crop = std::clamp(g.harvest_outlook, 0.0, 2.0);

    const storm_lore::Strike *storm = last_strike(s, g, now);
    const double storm_ago = storm ? now - storm->years : 1e9;
    const double raid_ago = now >= g.raided_years ? now - g.raided_years : 1e9;
    const double n = std::max(g.population, 1.0);
    const double storm_harm = storm ? std::clamp(3.0 * (storm->lost + storm->dead) / n + storm->crop, 0.2, 1.0) : 0.0;

    // A blow in the last season comes before everything: people act on it first. Of two, the later.
    if (raid_ago <= kFreshYears && raid_ago <= storm_ago) {
        r.condition = Condition::Struck;
        r.cause = Cause::Raid;
        r.strength = 0.8;
        r.since_years = raid_ago;
        return r;
    }
    if (storm_ago <= kFreshYears) {
        r.condition = Condition::Struck;
        r.cause = Cause::Storm;
        r.strength = storm_harm;
        r.since_years = storm_ago;
        return r;
    }
    if (r.high_water > 0.0 && g.season_river >= kFloodRiver) {
        r.condition = Condition::Struck;
        r.cause = Cause::Flood;
        r.strength = r.high_water;
        return r;
    }
    // Hunger now is worse than anything still to be put right; a warning is not.
    if (r.hungry) {
        r.condition = Condition::Lean;
        r.cause = food_cause(s, g);
        r.strength = std::clamp(0.5 + g.hunger, 0.5, 1.0);
        return r;
    }
    if (std::min(storm_ago, raid_ago) <= kMendYears) {
        const bool raid = raid_ago <= storm_ago;
        r.condition = Condition::Mending;
        r.cause = raid ? Cause::Raid : Cause::Storm;
        r.since_years = std::min(storm_ago, raid_ago);
        r.strength = (raid ? 0.8 : storm_harm) * (1.0 - r.since_years / kMendYears);
        return r;
    }
    const double drowned = std::max(g.year_flood, g.harvest_flood);
    if (on_river && !g.above_flood() && drowned >= kFloodLoss) {
        r.condition = Condition::Mending;
        r.cause = Cause::Flood;
        r.strength = std::clamp(2.0 * drowned, 0.0, 1.0);
        return r;
    }
    if (r.short_of_food) {
        r.condition = Condition::Lean;
        r.cause = food_cause(s, g);
        r.strength = std::clamp(1.0 - std::min(g.food_year, g.ration_ahead), 0.15, 0.5);
        return r;
    }
    if (g.ate_recent < kAteShort) {
        r.condition = Condition::Mending;
        r.cause = Cause::Hunger;
        r.strength = std::clamp(3.0 * (1.0 - g.ate_recent), 0.0, 1.0);
        return r;
    }
    if (!g.survival.mobile() && stage == ProblemStage::Over && g.well_seasons >= kThriveSeasons && g.hunger <= 0.0 &&
        g.food_year >= kThriveFood && g.trade_avg >= kThriveTrade * n) {
        r.condition = Condition::Thriving;
        r.strength = std::clamp(g.trade_avg / n / 1.5, 0.25, 1.0);
    }
    return r;
}

}  // namespace societas::street
