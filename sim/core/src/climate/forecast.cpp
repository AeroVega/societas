#include "societas/climate/forecast.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "societas/planet/planet.h"

namespace societas::forecast {

namespace {

using storms::cell_dir;
using storms::kCells;
using storms::kLat;
using storms::kLon;
using storms::kSeasons;

constexpr double kDeg = kPi / 180.0;

double cell_weight(int cell) { return std::cos(((cell / kLon) + 0.5) * kPi / kLat - kPi / 2); }
size_t base_of(int period) { return static_cast<size_t>(period) * kCells; }

int cell_of(const Vec3 &dir) {
    const int y = std::clamp(static_cast<int>((std::asin(std::clamp(dir.z, -1.0, 1.0)) + kPi / 2) * kLat / kPi), 0, kLat - 1);
    const int x = (static_cast<int>(std::floor((std::atan2(dir.y, dir.x) + kPi) * kLon / kTwoPi)) % kLon + kLon) % kLon;
    return y * kLon + x;
}

void east_north(const Vec3 &at, Vec3 &east, Vec3 &north) {
    east = std::fabs(at.z) > 0.999999 ? Vec3{0.0, 1.0, 0.0} : normalize(Vec3{-at.y, at.x, 0.0});
    north = cross(at, east);
}

Vec3 moved(const Vec3 &at, double east_km, double north_km, double radius_km) {
    Vec3 e, n;
    east_north(at, e, n);
    const double far = std::hypot(east_km, north_km) / radius_km;
    if (far < 1e-12) return at;
    const Vec3 way = normalize(e * east_km + n * north_km);
    return normalize(at * std::cos(far) + way * std::sin(far));
}

// "north", "southwest": the way a vector of (east, north) points.
const char *compass(double east, double north) {
    static const char *names[8] = {"east", "northeast", "north", "northwest", "west", "southwest", "south", "southeast"};
    const double a = std::atan2(north, east);
    return names[(static_cast<int>(std::lround(a / (kPi / 4.0))) % 8 + 8) % 8];
}

std::string number(double v, int decimals = 0) {
    char raw[48];
    std::snprintf(raw, sizeof(raw), "%.*f", decimals, std::fabs(v));
    std::string s = raw;
    // Thousands are set off with commas.
    size_t end = s.find('.');
    if (end == std::string::npos) end = s.size();
    for (size_t i = end; i > 3; i -= 3) s.insert(i - 3, ",");
    const bool zero = s.find_first_not_of("0.,") == std::string::npos;
    return (v < 0.0 && !zero ? "\xE2\x88\x92" : "") + s;  // a true minus sign
}

std::string place(const Vec3 &dir) {
    const double lat = std::asin(std::clamp(dir.z, -1.0, 1.0)) / kDeg, lon = std::atan2(dir.y, dir.x) / kDeg;
    const auto round10 = [](double v) { return static_cast<int>(std::lround(v / 10.0)) * 10; };
    const int la = round10(lat), lo = round10(lon);
    std::string out = std::to_string(std::abs(la)) + "\xC2\xB0 " + (la > 0 ? "N" : la < 0 ? "S" : "");
    out += ", " + std::to_string(std::abs(lo)) + "\xC2\xB0 " + (lo > 0 && lo < 180 ? "E" : lo < 0 && lo > -180 ? "W" : "");
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

// The orbit's phase in the middle of a clock quarter (0: perihelion, the northern winter solstice).
int orbit_quarter(const Summary &s, int season) {
    double p = s.phase0 + (season + 0.5) / 4.0;
    p -= std::floor(p);
    return static_cast<int>(p * 4.0) % 4;
}

// The season a clock quarter is at a place: "winter", "spring", "summer" or "autumn".
const char *local_season(const Summary &s, int season, double latitude_sign) {
    static const char *north[4] = {"winter", "spring", "summer", "autumn"};
    const int q = orbit_quarter(s, season);
    return north[latitude_sign >= 0.0 ? q : (q + 2) % 4];
}

bool exposed_coast(const Summary &s, int cell) {
    if (s.land[cell] < 0.05) return false;
    if (s.land[cell] < 0.9) return true;
    const int row = cell / kLon, col = cell % kLon;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            const int y = std::clamp(row + dy, 0, kLat - 1), x = (col + dx + kLon) % kLon;
            if (s.land[y * kLon + x] < 0.5) return true;
        }
    return false;
}

std::string once_in(double chance) {
    if (chance >= 0.75) return "in most years";
    if (chance >= 0.4) return "about every second year";
    return "about once in " + number(std::round(1.0 / chance)) + " years";
}

}  // namespace

std::string why_no_cyclones(const Summary &s) {
    if (s.cyclones_year >= 0.5) return "";
    const std::string none = "No tropical cyclones form here: ";
    if (s.locked) return none + "a planet that keeps one face to its star turns too slowly to wind a storm up.";
    if (s.day_hours > 48.0) return none + "the day lasts " + number(s.day_hours) + " hours, too slow a spin to wind a storm up.";
    double warmest = -100.0, sea = 0.0;
    for (int c = 0; c < kCells; ++c) {
        if (s.land[c] > 0.5f) continue;
        sea += cell_weight(c);
        for (int q = 0; q < kSeasons; ++q) warmest = std::max(warmest, static_cast<double>(s.sea_c[base_of(q) + c]));
    }
    double whole = 0.0;
    for (int c = 0; c < kCells; ++c) whole += cell_weight(c);
    if (sea < 0.08 * whole) return none + "there is too little sea to feed one.";
    if (warmest < s.cyclone_sea_c) return none + "no sea is warm enough (" + number(s.cyclone_sea_c, 1) + " \xC2\xB0""C here).";
    return none + "the warm seas lie where the winds aloft tear storms apart, or where the spin cannot wind them up.";
}

std::string period_name(const Summary &s, int period) {
    if (period >= kYear) return "Year";
    static const char *quarter[4] = {"N winter \xC2\xB7 S summer", "N spring \xC2\xB7 S autumn", "N summer \xC2\xB7 S winter",
                                     "N autumn \xC2\xB7 S spring"};
    return quarter[orbit_quarter(s, period)];
}

Summary summarize(const storms::Regime &regime) {
    Summary s;
    s.key = regime.key();
    s.seed = regime.seed();
    s.radius_km = regime.radius_km();
    s.phase0 = regime.phase0();
    s.year_days = regime.year_days();
    s.day_hours = regime.day_hours();
    s.locked = regime.locked();
    s.cyclone_sea_c = regime.cyclone_sea_c();
    s.land = regime.land;
    s.height_m = regime.height_m;
    const size_t all = static_cast<size_t>(kPeriods) * kCells;
    for (std::vector<float> *f : {&s.wind_east, &s.wind_north, &s.air_c, &s.sea_c, &s.rain_mm, &s.passes, &s.severe, &s.births, &s.fronts,
                                  &s.thunder})
        f->assign(all, 0.0f);

    const storms::Normals &n = regime.normals();
    constexpr int kParts = 3;  // samples a quarter
    for (int q = 0; q < kSeasons; ++q) {
        const size_t base = base_of(q);
        for (int k = 0; k < kParts; ++k) {
            double phase = regime.phase0() + (q + (k + 0.5) / kParts) / kSeasons;
            phase = (phase - std::floor(phase)) * storms::kMonths;
            const size_t m0 = static_cast<size_t>(phase) % storms::kMonths, m1 = (m0 + 1) % storms::kMonths;
            const float w = static_cast<float>(phase - std::floor(phase));
            for (int c = 0; c < kCells; ++c) {
                const auto at = [&](const std::vector<float> &f) {
                    return f[m0 * kCells + c] * (1.0f - w) + f[m1 * kCells + c] * w;
                };
                s.wind_east[base + c] += at(regime.wind_east) / kParts;
                s.wind_north[base + c] += at(regime.wind_north) / kParts;
                s.air_c[base + c] += at(regime.air_c) / kParts;
                s.sea_c[base + c] += at(regime.sea_c) / kParts;
                s.rain_mm[base + c] += at(regime.rain_mm_day) * static_cast<float>(s.year_days / kSeasons) / kParts;
            }
        }
        // Empty fields of the normals read as nothing.
        const auto take = [&](const std::vector<float> &from, std::vector<float> &to) {
            if (from.size() < base + kCells) return false;
            bool any = false;
            for (int c = 0; c < kCells; ++c) {
                to[base + c] = from[base + c];
                any = any || from[base + c] > 0.0f;
            }
            return any;
        };
        s.has_passes = take(n.passes, s.passes) || s.has_passes;
        take(n.severe, s.severe);
        s.has_births = take(n.births, s.births) || s.has_births;
        s.has_fronts = take(n.fronts, s.fronts) || s.has_fronts;
        s.has_thunder = take(n.thunder, s.thunder) || s.has_thunder;
    }
    const size_t year = base_of(kYear);
    for (int c = 0; c < kCells; ++c) {
        double clear = 1.0, clear_severe = 1.0;
        for (int q = 0; q < kSeasons; ++q) {
            const size_t i = base_of(q) + c;
            s.wind_east[year + c] += s.wind_east[i] / kSeasons;
            s.wind_north[year + c] += s.wind_north[i] / kSeasons;
            s.air_c[year + c] += s.air_c[i] / kSeasons;
            s.sea_c[year + c] += s.sea_c[i] / kSeasons;
            s.rain_mm[year + c] += s.rain_mm[i];
            s.births[year + c] += s.births[i] / kSeasons;
            s.fronts[year + c] += s.fronts[i];
            s.thunder[year + c] += s.thunder[i];
            clear *= 1.0 - std::clamp(static_cast<double>(s.passes[i]), 0.0, 1.0);
            clear_severe *= 1.0 - std::clamp(static_cast<double>(s.severe[i]), 0.0, 1.0);
        }
        s.passes[year + c] = static_cast<float>(1.0 - clear);
        s.severe[year + c] = static_cast<float>(1.0 - clear_severe);
    }
    s.cyclones_year = n.a_year[0];
    double sea_w = 0.0, land_w = 0.0, all_w = 0.0, trop_w = 0.0;
    for (int c = 0; c < kCells; ++c) {
        const double w = cell_weight(c), land = s.land[c], sea = 1.0 - land;
        all_w += w;
        sea_w += w * sea;
        land_w += w * land;
        s.land_air_c += w * land * s.air_c[year + c];
        s.land_rain_mm += w * land * s.rain_mm[year + c];
        if (std::fabs(cell_dir(c).z) < 0.5) {
            s.tropical_sea_c += w * sea * s.sea_c[year + c];
            trop_w += w * sea;
        }
    }
    s.sea_share = all_w > 0.0 ? sea_w / all_w : 0.0;
    if (land_w > 0.0) s.land_air_c /= land_w, s.land_rain_mm /= land_w;
    if (trop_w > 0.0) s.tropical_sea_c /= trop_w;
    return s;
}

double change(const Summary &a, const Summary &b) {
    if (a.key == b.key) return 0.0;
    double v = 0.0;
    v = std::max(v, std::fabs(a.cyclones_year - b.cyclones_year) / 4.0);
    v = std::max(v, std::fabs(a.tropical_sea_c - b.tropical_sea_c) / 0.15);
    v = std::max(v, std::fabs(a.land_air_c - b.land_air_c) / 0.2);
    v = std::max(v, std::fabs(a.land_rain_mm - b.land_rain_mm) / std::max(10.0, 0.02 * a.land_rain_mm));
    v = std::max(v, std::fabs(a.sea_share - b.sea_share) / 0.005);
    return v;
}

Upwind upwind(const Summary &s, int period, int cell) {
    Upwind out;
    const size_t base = base_of(period);
    Vec3 at = cell_dir(cell);
    const double step_km = 1.5 * kDeg * s.radius_km, own = std::max(0.0f, s.height_m[cell]);
    double top = own, far = 0.0;
    Vec3 top_at = at;
    const storms::Spot here = storms::spot(at);
    const double e0 = here.of(s.wind_east, base), n0 = here.of(s.wind_north, base);
    out.from = std::hypot(e0, n0) < 0.5 ? "" : compass(-e0, -n0);
    for (int i = 0; i < 40; ++i) {
        const storms::Spot sp = storms::spot(at);
        const double e = sp.of(s.wind_east, base), n = sp.of(s.wind_north, base), speed = std::hypot(e, n);
        if (speed < 0.5) break;
        at = moved(at, -e / speed * step_km, -n / speed * step_km, s.radius_km);
        far += step_km;
        const storms::Spot next = storms::spot(at);
        const double h = next.of(s.height_m);
        if (h > top) top = h, top_at = at;
        if (next.of(s.land) < 0.35) {
            out.sea = true;
            out.km = far;
            break;
        }
    }
    out.barrier_m = top - own;
    out.barrier_at = top_at;
    return out;
}

std::vector<std::string> notes(const Summary &before, const Summary &after, int most) {
    struct Scored {
        double score;
        std::string text;
    };
    std::vector<Scored> found;
    const double sea_up = after.tropical_sea_c - before.tropical_sea_c;
    const bool slower = after.day_hours > before.day_hours * 1.15, faster = after.day_hours < before.day_hours / 1.15;
    const std::string sea_words = std::fabs(sea_up) >= 0.4 ? " The tropical seas are " + number(std::fabs(sea_up), 1) +
                                                                 " \xC2\xB0""C " + (sea_up > 0.0 ? "warmer." : "cooler.")
                                                           : "";
    bool sea_told = false;
    const double was = std::round(before.cyclones_year), now = std::round(after.cyclones_year);
    if (std::fabs(now - was) >= std::max(3.0, 0.15 * std::max(now, was))) {
        std::string text;
        if (now < 1.0 && slower) {
            text = "Too slow a spin for cyclones: the air no longer turns round a low. There were " + number(was) + " a year.";
        } else {
            text = "Tropical cyclones a year: " + number(now) + ", was " + number(was) + ".";
            if (slower && now < was) text += " The slower spin bends the winds less, so fewer lows wind up.";
            else if (faster && now > was) text += " The faster spin bends the winds more, so more lows wind up.";
            if (!sea_words.empty() && (sea_up > 0.0) == (now > was)) text += sea_words, sea_told = true;
        }
        found.push_back({3.0 + std::fabs(now - was) / std::max(1.0, was), text});
    }
    if (before.locked != after.locked) {
        found.push_back({2.5, after.locked ? "The planet now keeps one face to its star: one side is always day, and the winds "
                                             "run from it to the night side."
                                           : "The planet turns under its star again, so day and night pass over every place."});
    } else if (slower || faster) {
        std::string text = "The day lasts " + number(after.day_hours) + " hours, was " + number(before.day_hours) + ". ";
        text += slower ? "A slower spin bends the winds less, so the wind belts are fewer and broader."
                       : "A faster spin bends the winds more, so the wind belts are more and narrower.";
        found.push_back({2.5, text});
    }
    if (!sea_told && !sea_words.empty()) found.push_back({1.0 + std::fabs(sea_up) / 2.0, sea_words.substr(1)});
    const double land_up = after.land_air_c - before.land_air_c;
    if (std::fabs(land_up) >= 0.5) {
        found.push_back({1.0 + std::fabs(land_up) / 2.0, "Land is " + number(std::fabs(land_up), 1) + " \xC2\xB0""C " +
                                                             (land_up > 0.0 ? "warmer" : "cooler") + " on average."});
    }
    const double sea_now = after.sea_share * 100.0, sea_was = before.sea_share * 100.0;
    if (std::fabs(sea_now - sea_was) >= 1.0) {
        found.push_back({1.5 + std::fabs(sea_now - sea_was) / 10.0,
                         "The sea covers " + number(sea_now) + "% of the planet, was " + number(sea_was) + "%. " +
                             (sea_now > sea_was ? "More water lies near the land, to feed its rain."
                                                : "Less water lies near the land to feed its rain.")});
    }

    // Rain: the place that changed most, preferably where new high ground stands upwind.
    const size_t year = base_of(kYear);
    std::vector<float> diff(kCells, 0.0f);
    for (int c = 0; c < kCells; ++c) {
        const int row = c / kLon, col = c % kLon;
        double sum = 0.0, w = 0.0;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const int i = std::clamp(row + dy, 0, kLat - 1) * kLon + (col + dx + kLon) % kLon;
                if (before.land[i] < 0.5f || after.land[i] < 0.5f) continue;
                sum += after.rain_mm[year + i] - before.rain_mm[year + i];
                w += 1.0;
            }
        diff[c] = w >= 4.0 ? static_cast<float>(sum / w) : 0.0f;
    }
    int shadow = -1, biggest = -1;
    double shadow_score = 0.0, biggest_score = 0.0;
    Upwind shadow_up;
    for (int c = 0; c < kCells; ++c) {
        if (std::fabs(diff[c]) < 120.0f) continue;
        if (std::fabs(diff[c]) * cell_weight(c) > biggest_score) biggest_score = std::fabs(diff[c]) * cell_weight(c), biggest = c;
        if (diff[c] > 0.0f) continue;
        const double score = -diff[c] * cell_weight(c);
        if (score <= shadow_score) continue;
        const Upwind u = upwind(after, kYear, c);
        if (u.barrier_m < 600.0) continue;
        const double raised = storms::spot(u.barrier_at).of(after.height_m) - storms::spot(u.barrier_at).of(before.height_m);
        if (raised < 500.0) continue;
        shadow_score = score, shadow = c, shadow_up = u;
    }
    if (shadow >= 0) {
        Vec3 e, n;
        const Vec3 crest = shadow_up.barrier_at, land = cell_dir(shadow);
        east_north(crest, e, n);
        const Vec3 off = land - crest * dot(land, crest);
        found.push_back({4.0, "High ground near " + place(crest) + " now keeps rain from the land " + compass(dot(off, e), dot(off, n)) +
                                  " of it: " + number(std::round(-diff[shadow] / 10.0) * 10.0) + " mm less a year there."});
    } else if (biggest >= 0) {
        const double d = diff[biggest];
        const Upwind a = upwind(after, kYear, biggest), b = upwind(before, kYear, biggest);
        std::string why;
        const storms::Spot at = storms::spot(cell_dir(biggest));
        if (a.sea && b.sea && a.from != b.from) why = " The wind there now comes from the " + a.from + ".";
        else if (a.sea && !b.sea && d > 0.0) why = " The wind there now comes off the sea.";
        else if (!a.sea && b.sea && d < 0.0) why = " The wind there no longer comes off the sea.";
        else if (std::fabs(at.of(after.height_m) - at.of(before.height_m)) > 500.0)
            why = at.of(after.height_m) > at.of(before.height_m) ? " The ground there is higher." : " The ground there is lower.";
        else if (std::fabs(sea_up) >= 0.4 && (sea_up > 0.0) == (d > 0.0))
            why = sea_up > 0.0 ? " Warmer seas give the air more to carry." : " Cooler seas give the air less to carry.";
        else if (slower || faster) why = " The wind belts have moved with the new spin.";
        found.push_back({std::min(2.4, 1.2 + std::fabs(d) / 500.0), "Near " + place(cell_dir(biggest)) + ": " + number(std::round(std::fabs(d) / 10.0) * 10.0) +
                                                         " mm " + (d > 0.0 ? "more" : "less") + " rain a year." + why});
    }

    std::stable_sort(found.begin(), found.end(), [](const Scored &a, const Scored &b) { return a.score > b.score; });
    std::vector<std::string> out;
    for (const Scored &f : found)
        if (static_cast<int>(out.size()) < most) out.push_back(f.text);
    return out;
}

std::string words_at(const Summary &s, View view, int period, const Vec3 &dir, const Summary *before) {
    period = std::clamp(period, 0, kYear);
    const storms::Spot sp = storms::spot(dir);
    const size_t base = base_of(period);
    const int cell = cell_of(dir);
    const std::string when = period == kYear ? "a year" : std::string("in local ") + local_season(s, period, dir.z);
    const auto change_of = [&](double now, double then, int decimals, const char *unit, const char *up, const char *down) {
        const double d = now - then;
        const double shown = std::pow(10.0, -decimals);
        if (std::fabs(d) < shown * 0.5) return std::string("No change.");
        return number(std::fabs(d), decimals) + unit + " " + (d > 0.0 ? up : down) + " than before.";
    };
    switch (view) {
        case View::Winds: {
            const double e = sp.of(s.wind_east, base), n = sp.of(s.wind_north, base), speed = std::hypot(e, n);
            std::string out = speed < 0.5 ? "Calm." : "Wind " + number(speed) + " m/s from the " + std::string(compass(-e, -n)) + ".";
            if (before) {
                const double e0 = sp.of(before->wind_east, base), n0 = sp.of(before->wind_north, base), was = std::hypot(e0, n0);
                out += was < 0.5 ? " It was calm." : " It was " + number(was) + " m/s from the " + std::string(compass(-e0, -n0)) + ".";
            }
            return out;
        }
        case View::Temperature: {
            const double t = sp.of(s.air_c, base);
            std::string out = number(t) + " \xC2\xB0""C on average" + (period == kYear ? "." : " " + when + ".");
            if (before) out += " " + change_of(t, sp.of(before->air_c, base), 1, " \xC2\xB0""C", "warmer", "cooler");
            return out;
        }
        case View::Rain: {
            const double mm = sp.of(s.rain_mm, base);
            std::string out = number(std::round(mm / 10.0) * 10.0) + " mm of rain " + when + ".";
            if (before) return out + " " + change_of(mm, sp.of(before->rain_mm, base), 0, " mm", "more", "less");
            if (sp.of(s.land) < 0.5) return out;
            const Upwind u = upwind(s, period, cell);
            if (u.from.empty()) return out + " The air here is still.";
            if (u.sea) out += " The wind brings it from the sea " + number(std::round(u.km / 50.0) * 50.0) + " km to the " + u.from + ".";
            else out += " The wind comes over land from the " + u.from + ", far from any sea.";
            if (u.barrier_m >= 800.0)
                out += " High ground " + number(std::round(u.barrier_m / 100.0) * 100.0) + " m above here stands in the way.";
            return out;
        }
        case View::Sea: {
            if (sp.of(s.land) > 0.6) return "Land. Point at the sea for its warmth.";
            const double t = sp.of(s.sea_c, base);
            std::string out = "The sea is " + number(t, 1) + " \xC2\xB0""C" + (period == kYear ? " on average." : " " + when + ".");
            if (s.cyclones_year >= 0.5 && t >= s.cyclone_sea_c) out += " Warm enough to feed cyclones.";
            if (before) out += " " + change_of(t, sp.of(before->sea_c, base), 1, " \xC2\xB0""C", "warmer", "cooler");
            return out;
        }
        case View::Cyclones: {
            if (!s.has_passes) {
                const std::string why = why_no_cyclones(s);
                return why.empty() ? "No cyclone passes are counted on this planet." : why;
            }
            const double p = sp.of(s.passes, base);
            std::string out;
            if (p < 0.02) out = "Cyclones rarely or never reach here.";
            else {
                out = "Cyclone gales reach here " + once_in(p);
                if (period == kYear) {
                    int peak = 0;
                    for (int q = 1; q < kSeasons; ++q)
                        if (sp.of(s.passes, base_of(q)) > sp.of(s.passes, base_of(peak))) peak = q;
                    out += std::string(", mostly in ") + local_season(s, peak, dir.z) + ".";
                } else {
                    out += " " + std::string("in this season.");
                }
                const double severe = sp.of(s.severe, base);
                if (severe >= 0.02) out += " Great storms: " + once_in(severe) + ".";
                if (exposed_coast(s, cell)) out += " This coast is exposed.";
            }
            if (s.has_births && sp.of(s.births, base) > 0.6) out += " Cyclones are born here.";
            if (before) {
                const double was = sp.of(before->passes, base);
                if (std::fabs(was - p) >= 0.03) out += was < 0.02 ? " Before, they rarely or never came." : " Before: " + once_in(was) + ".";
            }
            return out;
        }
        case View::Fronts:
        case View::Thunder: {
            const bool fronts = view == View::Fronts;
            const std::vector<float> &f = fronts ? s.fronts : s.thunder;
            if (!(fronts ? s.has_fronts : s.has_thunder)) return fronts ? "No front days are counted." : "No thunderstorm days are counted.";
            const double days = sp.of(f, base);
            std::string out = "About " + number(days) + " days " + when + (fronts ? " under a front's cloud." : " with organized thunderstorms.");
            if (days < 0.5) out = fronts ? "Fronts rarely pass here." : "Thunderstorms are rare here.";
            if (before) out += " " + change_of(days, sp.of(fronts ? before->fronts : before->thunder, base), 0, " days", "more", "fewer");
            return out;
        }
    }
    return "";
}

std::vector<float> picture(const Summary &s, View view, int period, const Summary *before, Legend &legend) {
    period = std::clamp(period, 0, kYear);
    const size_t base = base_of(period);
    const bool season = period != kYear;
    const std::vector<float> *field = nullptr, *then = nullptr;
    float low = 0.0f, high = 1.0f, spread = 1.0f;
    legend.root = false;
    switch (view) {
        case View::Winds: low = 0.0f, high = 15.0f, spread = 5.0f; break;
        case View::Temperature: field = &s.air_c, then = before ? &before->air_c : nullptr, low = -30.0f, high = 35.0f, spread = 6.0f; break;
        case View::Rain:
            field = &s.rain_mm, then = before ? &before->rain_mm : nullptr;
            low = 0.0f, high = season ? 750.0f : 3000.0f, spread = season ? 200.0f : 600.0f;
            legend.root = !before;
            break;
        case View::Sea: field = &s.sea_c, then = before ? &before->sea_c : nullptr, low = -2.0f, high = 32.0f, spread = 4.0f; break;
        case View::Cyclones:
            field = &s.passes, then = before ? &before->passes : nullptr, low = 0.0f, high = 1.0f, spread = 0.4f;
            legend.root = !before;
            break;
        case View::Fronts: field = &s.fronts, then = before ? &before->fronts : nullptr, low = 0.0f, high = season ? 28.0f : 80.0f, spread = season ? 8.0f : 24.0f; break;
        case View::Thunder: field = &s.thunder, then = before ? &before->thunder : nullptr, low = 0.0f, high = season ? 8.0f : 20.0f, spread = season ? 3.0f : 8.0f; break;
    }
    legend.low = before ? -spread : low;
    legend.high = before ? spread : high;

    std::vector<float> value(kCells, 0.0f);
    for (int c = 0; c < kCells; ++c) {
        float v, w = 0.0f;
        if (view == View::Winds) {
            v = std::hypot(s.wind_east[base + c], s.wind_north[base + c]);
            if (before) w = std::hypot(before->wind_east[base + c], before->wind_north[base + c]);
        } else {
            v = (*field)[base + c];
            if (before) w = (*then)[base + c];
        }
        float t;
        if (before) t = std::clamp(0.5f + 0.5f * (v - w) / spread, 0.0f, 1.0f);
        else {
            t = std::clamp((v - low) / (high - low), 0.0f, 1.0f);
            if (legend.root) t = std::sqrt(t);
        }
        value[c] = t;
    }
    // The polar rows close on a point: each is one value there.
    for (const int row : {0, kLat - 1}) {
        float sum = 0.0f;
        for (int x = 0; x < kLon; ++x) sum += value[row * kLon + x];
        for (int x = 0; x < kLon; ++x) value[row * kLon + x] = sum / kLon;
    }

    std::vector<float> out(static_cast<size_t>(kCells) * 2, 0.0f);
    for (int c = 0; c < kCells; ++c) {
        float mark = 0.0f;
        if (!before && view == View::Rain && s.land[c] > 0.5f && s.rain_mm[base + c] < (season ? 110.0f : 450.0f)) {
            if (upwind(s, period, c).barrier_m >= 900.0) mark = 1.0f;
        }
        if (!before && view == View::Cyclones) {
            if (s.has_passes && s.passes[base + c] > 0.05f && exposed_coast(s, c)) mark = 1.0f;
            else if (s.has_births && s.births[base + c] > 0.6f) mark = -1.0f;
        }
        out[2 * c] = value[c];
        out[2 * c + 1] = mark;
    }
    return out;
}

Cone cone(const storms::Regime &regime, const Vec3 &at, const Vec3 &heading, storms::Kind kind, double years) {
    Cone out;
    double days = 0.0;
    switch (kind) {
        case storms::Kind::Cyclone: days = 4.0; break;
        case storms::Kind::Front: days = 2.0; break;
        case storms::Kind::Monsoon: days = 2.0; break;
        case storms::Kind::Thunder: days = 0.5; break;
        case storms::Kind::Dust: days = 0.75; break;
    }
    const double step_h = 6.0, radius = regime.radius_km();
    Vec3 p = at;
    for (double h = 0.0; h <= days * 24.0 + 0.1; h += step_h) {
        out.mid.push_back(p);
        out.half_km.push_back(static_cast<float>(40.0 + 150.0 * h / 24.0 * (kind == storms::Kind::Cyclone ? 1.0 : 1.3)));
        out.hours.push_back(static_cast<float>(h));
        const double t = years + h / 24.0 / regime.year_days();
        const storms::Spot sp = storms::spot(p);
        const double we = regime.at(regime.wind_east, sp, t), wn = regime.at(regime.wind_north, sp, t);
        const double shear = regime.at(regime.shear_ms, sp, t), pole = p.z >= 0.0 ? 1.0 : -1.0;
        // The steering of storms.cpp's tracks, without any one storm's own wandering.
        double u = we, v = 0.35 * wn;
        if (kind == storms::Kind::Cyclone) {
            u = 0.85 * we + 0.16 * shear;
            v = 0.25 * wn + pole * (1.4 + 0.05 * shear);
        } else if (kind == storms::Kind::Front) {
            u = 0.6 * we + std::min(14.0, 4.0 + 0.30 * shear);
            v = 0.25 * wn + pole * 1.8;
        }
        if (std::fabs(p.z) > 0.96) v = -pole * std::fabs(v);
        // It sets out the way it is going, and the climate's steering takes over within a day and a half.
        Vec3 e, n;
        east_north(p, e, n);
        const double speed = std::max(2.0, std::hypot(u, v)), keep = std::max(0.0, 1.0 - h / 36.0);
        u = u * (1.0 - keep) + dot(heading, e) * speed * keep;
        v = v * (1.0 - keep) + dot(heading, n) * speed * keep;
        p = moved(p, u * step_h * 3.6, v * step_h * 3.6, radius);
    }
    return out;
}

std::vector<Stream> streams(const Summary &s, int period) {
    std::vector<Stream> out;
    const size_t base = base_of(std::clamp(period, 0, kYear));
    // Seeds spread evenly over the sphere.
    constexpr int kSeeds = 640, kSteps = 9;
    const double step_km = 1.1 * kDeg * s.radius_km;
    for (int i = 0; i < kSeeds; ++i) {
        const double z = 1.0 - 2.0 * (i + 0.5) / kSeeds, r = std::sqrt(1.0 - z * z), a = i * 2.399963229728653;
        Vec3 p{r * std::cos(a), r * std::sin(a), z};
        Stream line;
        for (int k = 0; k < kSteps; ++k) {
            const storms::Spot sp = storms::spot(p);
            const double e = sp.of(s.wind_east, base), n = sp.of(s.wind_north, base), speed = std::hypot(e, n);
            if (speed < 1.0) break;
            line.points.push_back(p);
            line.speed.push_back(static_cast<float>(speed));
            p = moved(p, e / speed * step_km, n / speed * step_km, s.radius_km);
        }
        if (line.points.size() >= 4) out.push_back(std::move(line));
    }
    return out;
}

}  // namespace societas::forecast
