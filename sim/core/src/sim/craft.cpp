#include "societas/sim/craft.h"

#include <algorithm>
#include <cmath>

#include "societas/sim/living.h"
#include "societas/terrain/brush.h"

namespace societas {

namespace {

bool unit(const Vec3 &v) { return std::isfinite(v.x + v.y + v.z) && std::fabs(length(v) - 1.0) < 1e-6; }
void put_vec(ByteWriter &w, const Vec3 &v) {
    w.put(v.x);
    w.put(v.y);
    w.put(v.z);
}
bool get_vec(ByteReader &r, Vec3 &v) { return r.get(v.x) && r.get(v.y) && r.get(v.z) && unit(v); }
bool get_num(ByteReader &r, double &v, double lo, double hi) { return r.get(v) && std::isfinite(v) && v >= lo && v <= hi; }
template <typename E>
bool get_enum(ByteReader &r, E &e, int32_t last) {
    int32_t v = 0;
    if (!r.get(v) || v < 0 || v > last) return false;
    e = static_cast<E>(v);
    return true;
}

constexpr double kLong = 1e13;  // years no clock here reaches

}  // namespace

double Influence::share(double now) const { return strength * std::exp(-std::max(0.0, now - start_years) / fade_years); }

void Influence::save(ByteWriter &w) const {
    w.put(id);
    w.put(static_cast<int32_t>(kind));
    put_vec(w, at);
    w.put(radius_km);
    w.put(strength);
    w.put(start_years);
    w.put(fade_years);
}

bool Influence::load(ByteReader &r) {
    return r.get(id) && get_enum(r, kind, kLastInfluenceKind) && get_vec(r, at) && get_num(r, radius_km, 1.0, 1e5) &&
           get_num(r, strength, 0.0, 1.0) && get_num(r, start_years, -kLong, kLong) && get_num(r, fade_years, 1.0, kLong);
}

void Craft::save(ByteWriter &w) const {
    w.put(rules);
    w.put(next_id);
    fine->save(w);
    w.put<uint32_t>(static_cast<uint32_t>(volcanoes.size()));
    for (const VolcanoSite &v : volcanoes) {
        w.put(v.id);
        w.put(static_cast<int32_t>(v.shape.form));
        put_vec(w, v.shape.at);
        w.put(v.shape.radius_km);
        w.put(v.shape.height_m);
        w.put(v.shape.seed);
        w.put(v.source);
        w.put(v.built);
        w.put(v.span_years);
        w.put(v.start_years);
        w.put(v.quiet_years);
        w.put(v.due);
    }
    w.put<uint32_t>(static_cast<uint32_t>(scars.size()));
    for (const ImpactScar &s : scars) {
        w.put(s.id);
        put_vec(w, s.at);
        w.put(static_cast<int32_t>(s.body.kind));
        w.put(s.body.diameter_km);
        w.put(s.body.speed_kms);
        w.put(s.body.angle_deg);
        w.put(s.body.heading_rad);
        w.put(s.years);
        w.put(s.crater_km);
        w.put(s.depth_m);
        w.put(s.stretch);
        w.put(s.severity);
        w.put<uint8_t>(s.moon ? 1 : 0);
    }
    w.put<uint32_t>(static_cast<uint32_t>(endowments.size()));
    for (const Endowment &e : endowments) {
        w.put(e.id);
        w.put(static_cast<int32_t>(e.kind));
        w.put(e.good);
        w.put<uint8_t>(e.add ? 1 : 0);
        put_vec(w, e.at);
        w.put(e.radius_km);
        w.put(e.amount);
    }
    w.put<uint32_t>(static_cast<uint32_t>(influences.size()));
    for (const Influence &i : influences) i.save(w);
    w.put<uint32_t>(static_cast<uint32_t>(story.size()));
    for (const StoryEntry &e : story) {
        w.put(e.id);
        w.put(e.years);
        w.put(static_cast<int32_t>(e.kind));
        put_vec(w, e.at);
        w.put<uint8_t>(e.placed ? 1 : 0);
        w.put_string(e.title);
        w.put_string(e.text);
    }
    w.put_array(lava);
    w.put_array(fresh);
    w.put_array(ejecta);
    w.put_array(pale);
    w.put(dust_wm2);
    w.put(worn_years);
    w.put<uint32_t>(static_cast<uint32_t>(guides.size()));
    for (const Diversion &g : guides) {
        w.put(g.cell);
        w.put(g.to);
    }
}

bool Craft::load(ByteReader &r, size_t cells) {
    *this = Craft{};
    auto relief = std::make_shared<FineRelief>();
    uint32_t n = 0;
    if (!r.get(rules) || rules < 0 || rules > kLatestRules || !r.get(next_id) || next_id < 1 || !relief->load(r)) return false;
    fine = std::move(relief);
    if (!r.get(n) || n > kMaxVolcanoes) return false;
    volcanoes.resize(n);
    for (VolcanoSite &v : volcanoes)
        if (!r.get(v.id) || !get_enum(r, v.shape.form, kLastVolcanoForm) || !get_vec(r, v.shape.at) ||
            !get_num(r, v.shape.radius_km, 1.0, 5000.0) || !get_num(r, v.shape.height_m, 1.0, 20000.0) || !r.get(v.shape.seed) ||
            !r.get(v.source) || v.source < 0 || v.source > kLastVolcanoSource || !get_num(r, v.built, 0.0, 1.0) ||
            !get_num(r, v.span_years, 1.0, kLong) || !get_num(r, v.start_years, -kLong, kLong) ||
            !get_num(r, v.quiet_years, -kLong, kLong) || !get_num(r, v.due, 0.0, 1.0))
            return false;
    if (!r.get(n) || n > kMaxScars) return false;
    scars.resize(n);
    for (ImpactScar &s : scars) {
        uint8_t moon = 0;
        if (!r.get(s.id) || !get_vec(r, s.at) || !get_enum(r, s.body.kind, kLastImpactorKind) ||
            !get_num(r, s.body.diameter_km, 0.0, 1e4) || !get_num(r, s.body.speed_kms, 0.0, 1e3) ||
            !get_num(r, s.body.angle_deg, 0.0, 90.0) || !get_num(r, s.body.heading_rad, -100.0, 100.0) ||
            !get_num(r, s.years, -kLong, kLong) || !get_num(r, s.crater_km, 0.0, 1e5) || !get_num(r, s.depth_m, 0.0, 1e5) ||
            !get_num(r, s.stretch, 0.5, 10.0) || !r.get(s.severity) || !r.get(moon))
            return false;
        s.moon = moon != 0;
    }
    if (!r.get(n) || n > kMaxEndowments) return false;
    endowments.resize(n);
    for (Endowment &e : endowments) {
        uint8_t add = 0;
        if (!r.get(e.id) || !get_enum(r, e.kind, kLastResourceKind) || !endowment_kind(e.kind) || !r.get(e.good) || !r.get(add) ||
            !get_vec(r, e.at) || !get_num(r, e.radius_km, 0.0, 1e4) || !get_num(r, e.amount, -100.0, 100.0))
            return false;
        e.add = add != 0;
    }
    if (!r.get(n) || n > kMaxInfluences) return false;
    influences.resize(n);
    for (Influence &i : influences)
        if (!i.load(r)) return false;
    if (!r.get(n) || n > kMaxStory) return false;
    story.resize(n);
    for (StoryEntry &e : story) {
        uint8_t placed = 0;
        if (!r.get(e.id) || !get_num(r, e.years, -kLong, kLong) || !get_enum(r, e.kind, kLastStoryKind) || !get_vec(r, e.at) ||
            !r.get(placed) || !r.get_string(e.title, 512) || !r.get_string(e.text, 2048))
            return false;
        e.placed = placed != 0;
    }
    if (!r.get_array(lava, cells) || !r.get_array(fresh, cells) || !r.get_array(ejecta, cells) || !r.get_array(pale, cells)) return false;
    auto whole = [&](size_t size) { return size == 0 || size == cells; };
    if (!whole(lava.size()) || lava.size() != fresh.size() || !whole(ejecta.size()) || !whole(pale.size())) return false;
    if (!get_num(r, dust_wm2, -400.0, 0.0) || !get_num(r, worn_years, -kLong, kLong)) return false;
    if (!r.get(n) || n > kMaxGuides) return false;
    guides.resize(n);
    for (Diversion &g : guides)
        if (!r.get(g.cell) || !r.get(g.to) || g.cell < 0 || g.to < 0 || static_cast<size_t>(g.cell) >= cells ||
            static_cast<size_t>(g.to) >= cells)
            return false;
    return true;
}

void Craft::hash(uint64_t &h) const {
    // Everything but the fine relief's bytes, which its own serial stands for.
    ByteWriter w;
    Craft light = *this;
    light.fine = std::make_shared<FineRelief>();
    light.save(w);
    fnv1a(h, w.bytes().data(), w.bytes().size());
    fine->hash(h);
}

void Craft::follow(const std::vector<std::pair<int32_t, int32_t>> &course) {
    follow_course(guides, course);
    if (guides.size() > kMaxGuides) guides.erase(guides.begin(), guides.end() - static_cast<long>(kMaxGuides));
}

void Craft::tell(StoryKind kind, double years, const Vec3 *at, std::string title, std::string text) {
    if (story.size() >= kMaxStory) story.erase(story.begin());
    StoryEntry e;
    e.id = next_id++;
    e.kind = kind;
    e.years = years;
    e.placed = at != nullptr;
    if (at) e.at = normalize(*at);
    e.title = std::move(title);
    e.text = std::move(text);
    story.push_back(std::move(e));
}

Climate::Regional regional_climate(const Craft &c, const Climate &climate, double radius_km, double now,
                                   const std::vector<float> &ground_albedo, const std::vector<float> &annual_sun) {
    Climate::Regional out;
    if (!c.regional()) return out;
    const HexGrid &g = climate.coarse();
    const size_t n = static_cast<size_t>(g.cell_count());
    out.land_wm2.assign(n, 0.0f);
    out.sea_wm2.assign(n, 0.0f);
    out.moisture_mm_day.assign(n, 0.0f);
    out.rain_gain.assign(n, 1.0f);
    for (const Influence &i : c.influences) {
        const double share = i.share(now);
        if (share < 0.01) continue;
        const BrushFootprint fp = brush_footprint(g, radius_km, i.at, i.radius_km);
        for (size_t k = 0; k < fp.cells.size(); ++k) {
            const size_t at = static_cast<size_t>(fp.cells[k]);
            const double w = share * brush_weight(fp.distance_km[k] / i.radius_km, 0.3);
            const auto heat = static_cast<float>(craft::kInfluenceWm2 * w);
            switch (i.kind) {
                case InfluenceKind::Warmer: out.land_wm2[at] += heat; out.sea_wm2[at] += heat; break;
                case InfluenceKind::Cooler: out.land_wm2[at] -= heat; out.sea_wm2[at] -= heat; break;
                case InfluenceKind::Wetter:
                    out.moisture_mm_day[at] += static_cast<float>(2.6 * w);
                    out.rain_gain[at] *= static_cast<float>(1.0 + 0.8 * w);
                    break;
                case InfluenceKind::Drier: out.rain_gain[at] *= static_cast<float>(1.0 - 0.8 * w); break;
            }
        }
    }
    if (ground_albedo.size() == n && annual_sun.size() == n)
        for (size_t at = 0; at < n; ++at) out.land_wm2[at] -= annual_sun[at] * ground_albedo[at];
    return out;
}

std::vector<float> ground_albedo(const Craft &c, const Climate &climate) {
    if (c.pale.empty() && c.lava.empty()) return {};
    const size_t n = static_cast<size_t>(climate.coarse().cell_count());
    const HexGrid &fine = climate.fine();
    std::vector<double> albedo(n, 0.0), cells(n, 0.0);
    for (int f = 0; f < fine.cell_count(); ++f) {
        const size_t at = static_cast<size_t>(climate.mapping().parent(f));
        cells[at] += 1.0;
        if (!c.pale.empty()) albedo[at] += craft::kPaleAlbedo * c.pale[f];
        if (!c.lava.empty()) albedo[at] += craft::kLavaAlbedo * (c.lava[f] / 255.0) * (c.fresh[f] / 255.0);
    }
    std::vector<float> out(n);
    for (size_t at = 0; at < n; ++at) out[at] = static_cast<float>(albedo[at] / std::max(1.0, cells[at]));
    return out;
}

std::vector<ResourceEdit> endowment_edits(const Craft &c, const HexGrid &grid, const std::vector<float> &elevation, double sea_m,
                                          double radius_km, int32_t first_id) {
    std::vector<ResourceEdit> out;
    for (const Endowment &e : c.endowments) {
        ResourceEdit r;
        r.id = first_id + static_cast<int32_t>(out.size());
        r.cell = grid.cell_at(e.at);
        r.kind = e.kind;
        r.good = e.good;
        r.add = e.add;
        r.amount = e.amount;
        r.found_told = r.trade_told = r.short_told = true;  // the land was made so before anyone was there to be told
        for (int32_t cell : brush_footprint(grid, radius_km, e.at, e.radius_km).cells)
            if (elevation[cell] > sea_m) r.cells.push_back(cell);
        // A small one still belongs to the cell it stands on.
        if (r.cells.empty() && elevation[r.cell] > sea_m) r.cells.push_back(r.cell);
        if (r.cells.empty()) continue;
        std::sort(r.cells.begin(), r.cells.end());
        out.push_back(std::move(r));
    }
    return out;
}

}  // namespace societas
