#include "societas/sim/society.h"

#include <algorithm>
#include <cmath>

#include "societas/util/rng.h"

namespace societas {

namespace {

double smooth01(double x) {
    x = std::clamp(x, 0.0, 1.0);
    return x * x * (3.0 - 2.0 * x);
}

void put_vec(ByteWriter &w, const Vec3 &v) {
    w.put(v.x);
    w.put(v.y);
    w.put(v.z);
}

bool get_vec(ByteReader &r, Vec3 &v) {
    return r.get(v.x) && r.get(v.y) && r.get(v.z) && std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

}  // namespace

double rain_total_mm(const Vec3 &center, const Vec3 &at, double planet_radius_km) {
    const double d_km = angle_between(normalize(center), normalize(at)) * planet_radius_km;
    if (d_km >= society::kRainRadiusKm) return 0.0;
    const double q = 1.0 - (d_km / society::kRainRadiusKm) * (d_km / society::kRainRadiusKm);
    return society::kRainPeakMm * q * q;
}

double rain_clouds_shown(const RainEvent &rain, double now) {
    if (now < rain.start_years || now > rain.end_years + society::kRampYears) return 0.0;
    const double in = smooth01((now - rain.start_years) / society::kRampYears);
    const double out = 1.0 - smooth01((now - rain.end_years) / society::kRampYears);
    return std::min(in, out);
}

double rain_wet_shown(const RainEvent &rain, double now) {
    if (now < rain.start_years) return 0.0;
    const double in = smooth01((now - rain.start_years) / (3.0 * society::kRampYears));
    if (now <= rain.end_years) return in;
    return in * (1.0 - smooth01((now - rain.end_years) / society::kWetLingerYears));
}

double rain_share_between(const RainEvent &rain, double from, double to) {
    const double span = rain.end_years - rain.start_years;
    if (span <= 0.0 || to <= from) return 0.0;
    const double overlap = std::min(to, rain.end_years) - std::max(from, rain.start_years);
    return std::clamp(overlap / span, 0.0, 1.0);
}

double weather_factor(uint64_t seed, int32_t year_index) {
    uint64_t s = hash64(seed * 0x9E3779B97F4A7C15ull ^ (static_cast<uint64_t>(year_index) + 0x51ED270Bull));
    const double u = static_cast<double>(splitmix64(s) >> 11) * (1.0 / 9007199254740992.0);
    const double v = static_cast<double>(splitmix64(s) >> 11) * (1.0 / 9007199254740992.0);
    if (v < society::kWetYearChance) return 1.45 + 0.25 * u;
    return 0.80 + 0.35 * u;
}

Harvest evaluate_harvest(const Species &species, const std::vector<RainEvent> &rains, uint64_t seed,
                         int32_t year_index, double year_start, double year_end, double planet_radius_km) {
    Harvest h;
    h.years = year_end;
    h.year_index = year_index;
    h.need_mm = species.grain_need_mm;
    h.natural_mm = species.plain_rain_mm * weather_factor(seed, year_index);
    for (const RainEvent &r : rains)
        h.player_mm += rain_total_mm(r.center, species.plain, planet_radius_km) * rain_share_between(r, year_start, year_end);
    return h;
}

void Harvest::save(ByteWriter &w) const {
    w.put(years);
    w.put(year_index);
    w.put(natural_mm);
    w.put(player_mm);
    w.put(need_mm);
}

bool Harvest::load(ByteReader &r) {
    return r.get(years) && r.get(year_index) && r.get(natural_mm) && r.get(player_mm) && r.get(need_mm) &&
           std::isfinite(years) && std::isfinite(natural_mm) && std::isfinite(player_mm) && std::isfinite(need_mm);
}

void ChronicleEntry::save(ByteWriter &w) const {
    w.put(years);
    w.put(static_cast<int32_t>(kind));
    w.put_string(title);
    w.put_string(text);
}

bool ChronicleEntry::load(ByteReader &r) {
    int32_t k = 0;
    if (!r.get(years) || !r.get(k) || !r.get_string(title, 4096) || !r.get_string(text, 1 << 14)) return false;
    if (k < 0 || k > kLastChronicleKind || !std::isfinite(years)) return false;
    kind = static_cast<ChronicleKind>(k);
    return true;
}

void Society::add(const ChronicleEntry &entry) {
    if (chronicle.size() >= society::kMaxChronicle) chronicle.erase(chronicle.begin() + 1);  // the arrival stays
    chronicle.push_back(entry);
}

void Society::save(ByteWriter &w) const {
    w.put(mana);
    w.put(year_index);
    w.put(next_harvest_years);
    w.put(first_harvest_years);
    w.put(bountiful);
    w.put<uint32_t>(static_cast<uint32_t>(rains.size()));
    for (const RainEvent &e : rains) {
        put_vec(w, e.center);
        w.put(e.start_years);
        w.put(e.end_years);
    }
    w.put<uint32_t>(static_cast<uint32_t>(harvests.size()));
    for (const Harvest &h : harvests) h.save(w);
    w.put<uint32_t>(static_cast<uint32_t>(chronicle.size()));
    for (const ChronicleEntry &c : chronicle) c.save(w);
}

bool Society::load(ByteReader &r) {
    uint32_t n = 0;
    if (!r.get(mana) || !r.get(year_index) || !r.get(next_harvest_years) || !r.get(first_harvest_years) ||
        !r.get(bountiful) || !std::isfinite(mana) || mana < 0.0 || year_index < 0 || bountiful < 0)
        return false;
    if (!r.get(n) || n > 1024) return false;
    rains.resize(n);
    for (RainEvent &e : rains)
        if (!get_vec(r, e.center) || !r.get(e.start_years) || !r.get(e.end_years)) return false;
    if (!r.get(n) || n > 1024) return false;
    harvests.resize(n);
    for (Harvest &h : harvests)
        if (!h.load(r)) return false;
    if (!r.get(n) || n > 1024) return false;
    chronicle.resize(n);
    for (ChronicleEntry &c : chronicle)
        if (!c.load(r)) return false;
    return true;
}

}  // namespace societas
