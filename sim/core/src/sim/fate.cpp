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

void FateState::save(ByteWriter &w) const {
    w.put(water_added_m);
    w.put(water_lost_m);
    w.put(ice_reference_m);
    w.put(sea_shift_m);
    w.put(volcanic_years_left);
    w.put(impact_heat_wm2);
    w.put(lost);
    w.put(lost_years);
    w.put(comets);
    w.put(volcanic_ages);
}

bool FateState::load(ByteReader &r) {
    FateState s;
    if (!r.get(s.water_added_m) || !r.get(s.water_lost_m) || !r.get(s.ice_reference_m) || !r.get(s.sea_shift_m) ||
        !r.get(s.volcanic_years_left) || !r.get(s.impact_heat_wm2) || !r.get(s.lost) || !r.get(s.lost_years) ||
        !r.get(s.comets) || !r.get(s.volcanic_ages))
        return false;
    for (double v : {s.water_added_m, s.water_lost_m, s.ice_reference_m, s.sea_shift_m, s.volcanic_years_left,
                     s.impact_heat_wm2, s.lost_years})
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
