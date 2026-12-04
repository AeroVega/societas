#include "societas/sim/fate.h"

#include <algorithm>
#include <cmath>

namespace societas {

namespace {
double smooth(double a, double b, double x) {
    const double t = std::clamp((x - a) / (b - a), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}
double ramp(double a, double b, double x) { return std::clamp((x - a) / (b - a), 0.0, 1.0); }
}  // namespace

namespace fate {

double runaway_forcing_wm2(double mean_c) {
    if (!std::isfinite(mean_c)) return 0.0;
    const double onset = smooth(kHotForcingStartC, kHotForcingStartC + 6.0, mean_c);
    return std::min(400.0, 3.0 * std::exp((mean_c - 34.0) / 4.0) * onset);
}

double water_escape_m_per_myr(double mean_c) {
    if (!std::isfinite(mean_c)) return 0.0;
    return std::min(1e5, 60.0 * std::exp((mean_c - 40.0) / 5.0) * smooth(kHotAlarmC - 2.0, kHotAlarmC + 4.0, mean_c));
}

double co2_frost_cap_bar(double mean_c) {
    // Sublimation pressure of CO2 ice: 1 atm at 194.7 K, Clausius-Clapeyron
    // with a sublimation heat of 25.2 kJ/mol (B = 3030 K).
    const double trap_k = std::max(60.0, mean_c + 273.15 - kColdTrapK);
    return std::exp(15.56 - 3030.0 / trap_k) * 1.01325;
}

}  // namespace fate

double event_shown(double since_years, double speed_years_per_s) {
    if (since_years <= 0.0) return 1.0;
    const double fade = std::max(sky::kRealFadeYears, sky::kLingerSeconds * std::max(speed_years_per_s, 0.0));
    return std::clamp(1.0 - since_years / fade, 0.0, 1.0);
}

bool event_slowed(double speed_years_per_s) {
    return sky::kLingerSeconds * speed_years_per_s > sky::kRealFadeYears;
}

int FateState::erupting_count() const {
    int n = 0;
    for (const VolcanicAge &a : ages) n += a.erupting() ? 1 : 0;
    return n;
}

double FateState::volcanic_years_left() const {
    double most = 0.0;
    for (const VolcanicAge &a : ages) most = std::max(most, a.years_left);
    return most;
}

void FateState::save(ByteWriter &w) const {
    w.put(water_added_m);
    w.put(water_lost_m);
    w.put(ice_reference_m);
    w.put(sea_shift_m);
    w.put(static_cast<uint32_t>(ages.size()));
    for (const VolcanicAge &a : ages) {
        w.put(a.center.x);
        w.put(a.center.y);
        w.put(a.center.z);
        w.put(a.start_years);
        w.put(a.years_left);
        w.put(a.end_years);
    }
    w.put(static_cast<uint32_t>(strikes.size()));
    for (const Strike &k : strikes) {
        w.put(k.center.x);
        w.put(k.center.y);
        w.put(k.center.z);
        w.put(k.years);
    }
    w.put(impact_heat_wm2);
    w.put(lost);
    w.put(lost_years);
    w.put(comets);
    w.put(volcanic_ages);
    w.put(moon_mass);
    w.put(moon_distance);
    w.put(moon_years);
    w.put(wander_origin_years);
}

bool FateState::load(ByteReader &r) {
    FateState s;
    if (!r.get(s.water_added_m) || !r.get(s.water_lost_m) || !r.get(s.ice_reference_m) || !r.get(s.sea_shift_m))
        return false;
    auto finite_dir = [](const Vec3 &v) {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) && length(v) > 0.5 && length(v) < 1.5;
    };
    uint32_t count = 0;
    if (!r.get(count) || count > 100000) return false;
    s.ages.resize(count);
    for (VolcanicAge &a : s.ages) {
        if (!r.get(a.center.x) || !r.get(a.center.y) || !r.get(a.center.z) || !r.get(a.start_years) ||
            !r.get(a.years_left) || !r.get(a.end_years))
            return false;
        if (!finite_dir(a.center) || !std::isfinite(a.start_years) || !std::isfinite(a.years_left) ||
            !std::isfinite(a.end_years) || a.years_left < 0.0)
            return false;
    }
    if (!r.get(count) || count > kMaxStrikes) return false;
    s.strikes.resize(count);
    for (Strike &k : s.strikes) {
        if (!r.get(k.center.x) || !r.get(k.center.y) || !r.get(k.center.z) || !r.get(k.years)) return false;
        if (!finite_dir(k.center) || !std::isfinite(k.years)) return false;
    }
    if (!r.get(s.impact_heat_wm2) || !r.get(s.lost) || !r.get(s.lost_years) ||
        !r.get(s.comets) || !r.get(s.volcanic_ages) || !r.get(s.moon_mass) || !r.get(s.moon_distance) ||
        !r.get(s.moon_years) || !r.get(s.wander_origin_years))
        return false;
    if (!std::isfinite(s.moon_mass) || s.moon_mass < 0.0 || s.moon_mass > 0.5 || !std::isfinite(s.moon_distance) ||
        !std::isfinite(s.moon_years) || !std::isfinite(s.wander_origin_years))
        return false;
    for (double v : {s.water_added_m, s.water_lost_m, s.ice_reference_m, s.sea_shift_m, s.impact_heat_wm2,
                     s.lost_years})
        if (!std::isfinite(v)) return false;
    if (s.lost < 0 || s.lost > 2 || s.comets < 0 || s.volcanic_ages < 0) return false;
    *this = s;
    return true;
}

namespace {
const char *kHotSigns[] = {"", "The oceans steam: the air is warm and wet.",
                           "The air is thick with water vapour, trapping more heat.",
                           "The oceans are boiling off: water is leaking to space.",
                           "Runaway greenhouse: the oceans are boiling away."};
const char *kColdSigns[] = {"", "Ice is creeping across the seas.", "Most of the ocean is frozen over.",
                            "Snowball: carbon dioxide is frosting out on the ice, so the air cannot warm it.",
                            "Runaway freeze: the planet is locked in ice and its air is thinning."};
}  // namespace

double moon_tide(double moon_mass, double distance_radii) {
    if (moon_mass <= 0.0 || distance_radii <= 0.0) return 0.0;
    const double d = distance_radii / moon::kEarthMoonDistance;
    return moon_mass / moon::kEarthMoonMass / (d * d * d);
}

double moon_steadiness(double moon_mass) { return std::clamp(moon_mass / moon::kSteadyMass, 0.0, 1.0); }

MoonImpact design_moon(double moon_mass, double distance_radii, double escape_velocity_kms) {
    MoonImpact m;
    const double mass = std::clamp(moon_mass, moon::kMinMass, moon::kMaxMass);
    const double d = std::clamp(distance_radii, moon::kMinDistance, moon::kMaxDistance);
    const double rm = mass / moon::kEarthMoonMass, rd = d / moon::kEarthMoonDistance;
    // Most of the impactor's mass joins the planet: the moon is about an
    // eighth of it (the canonical Theia, 0.1 Earth masses, for the Moon).
    m.impactor_mass = 8.1 * mass;
    // A farther moon needs more angular momentum: a faster, more glancing blow.
    m.speed_kms = escape_velocity_kms * (1.0 + 0.12 * std::log2(std::max(rd, 0.25)) + 0.05 * (rm - 1.0));
    m.angle_deg = std::clamp(45.0 + 18.0 * std::log2(std::max(rd, 0.25)), 15.0, 75.0);
    // The day it leaves, after the moon's early tides have braked the spin:
    // a heavier or farther moon has taken more of it (Earth's Moon: 24 h).
    m.day_hours = std::clamp(24.0 * std::pow(rm, 0.3) * std::sqrt(rd), 10.0, 60.0);
    // A harder, more glancing blow tips the planet further.
    m.tilt_deg = std::clamp(23.4 * std::sqrt(rm) * (m.angle_deg / 45.0), 2.0, 60.0);
    m.tide = moon_tide(mass, d);
    return m;
}

void apply_lost(FateReading &f, Runaway side) {
    f.stage = FateStage::Lost;
    f.side = side;
    f.sign = side == Runaway::Hot ? kHotSigns[4] : kColdSigns[4];
    (side == Runaway::Hot ? f.hot : f.cold) = 1.0;
}

FateReading assess_fate(double mean_c, double liquid_share, double co2_bar, double ice_locked_m) {
    using namespace fate;
    FateReading f;
    f.mean_c = mean_c;
    f.liquid_share = liquid_share;
    f.vapour_forcing_wm2 = runaway_forcing_wm2(mean_c);
    f.escape_m_per_myr = water_escape_m_per_myr(mean_c);
    f.co2_cap_bar = co2_frost_cap_bar(mean_c);
    f.co2_capped = co2_bar >= 0.9 * f.co2_cap_bar;
    f.ice_locked_m = ice_locked_m;

    // The dials: a mild planet reads near zero on both.
    f.hot = std::pow(ramp(22.0, kHotLostC, mean_c), 1.3);
    const double cold_t = ramp(kColdSignC + 6.0, kColdLostC, mean_c);
    const double cold_ice = ramp(0.75, 0.0, liquid_share) * 0.8;
    f.cold = std::clamp(std::max(cold_t, cold_ice), 0.0, 1.0);

    auto hot_stage = [&] {
        if (mean_c >= kHotLostC) return FateStage::Lost;
        if (mean_c >= kHotAlarmC) return FateStage::Alarm;
        if (mean_c >= kHotWarningC) return FateStage::Warning;
        if (mean_c >= kHotSignC) return FateStage::FirstSign;
        return FateStage::Calm;
    }();
    auto cold_stage = [&] {
        if (mean_c <= kColdLostC) return FateStage::Lost;
        if (mean_c <= kColdAlarmC || liquid_share <= kColdAlarmLiquid || (f.co2_capped && mean_c < 0.0))
            return FateStage::Alarm;
        if (mean_c <= kColdWarningC || liquid_share <= kColdWarningLiquid) return FateStage::Warning;
        if (mean_c <= kColdSignC || liquid_share <= kColdSignLiquid) return FateStage::FirstSign;
        return FateStage::Calm;
    }();
    if (hot_stage >= cold_stage && hot_stage != FateStage::Calm) {
        f.stage = hot_stage;
        f.side = Runaway::Hot;
        f.sign = kHotSigns[static_cast<int>(hot_stage)];
    } else if (cold_stage != FateStage::Calm) {
        f.stage = cold_stage;
        f.side = Runaway::Cold;
        f.sign = kColdSigns[static_cast<int>(cold_stage)];
    }
    return f;
}

}  // namespace societas
