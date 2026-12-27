// The climate and weather preview (climate/forecast.h) for game/scripts/ui/weather_preview.gd. Everything
// here reads the storms' regime of the newest snapshot: nothing in the simulation changes because of it.
#include "sim_core.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/time.hpp>

#include "societas/climate/forecast.h"

using namespace godot;
using namespace societas_bindings;
namespace core = societas;
namespace forecast = societas::forecast;
namespace storms = societas::storms;

namespace {

String words(const std::string &s) { return String::utf8(s.c_str()); }

// The streams as ribbons for flow_line.gdshader, as SimCore::flow_lines makes them: UV the distance along
// in line spacings and across; COLOR speed, a neutral warmth, the distance from an end, a phase.
Array ribbons(const std::vector<forecast::Stream> &streams, double height) {
    const double spacing = 0.075, fast = 13.0;
    PackedVector3Array vertices, normals;
    PackedVector2Array uvs;
    PackedColorArray colours;
    PackedInt32Array indices;
    int32_t first = 0;
    for (size_t l = 0; l < streams.size(); ++l) {
        const forecast::Stream &line = streams[l];
        const int n = static_cast<int>(line.points.size());
        double along = 0.0;
        const float phase = static_cast<float>(std::fmod(l * 0.6180339887, 1.0));
        for (int i = 0; i < n; ++i) {
            const core::Vec3 &p = line.points[i];
            const core::Vec3 &before = line.points[std::max(0, i - 1)], &after = line.points[std::min(n - 1, i + 1)];
            if (i > 0) along += core::length(p - before) / spacing;
            const core::Vec3 side = core::normalize(core::cross(p, after - before));
            const double speed = std::clamp(line.speed[i] / fast, 0.0, 1.0);
            const double end = std::min(i, n - 1 - i) / std::max(1.0, n * 0.35);
            const double wide = spacing * (0.022 + 0.055 * std::sqrt(speed)) * std::sqrt(std::clamp(end, 0.0, 1.0));
            const Color colour(static_cast<float>(speed), 0.5f, static_cast<float>(std::clamp(end, 0.0, 1.0)), phase);
            for (int k = 0; k < 2; ++k) {
                vertices.push_back(to_godot(core::normalize(p + side * (k ? wide : -wide)) * (1.0 + height)));
                normals.push_back(to_godot(p));
                uvs.push_back(Vector2(static_cast<real_t>(along), k ? 1.0f : -1.0f));
                colours.push_back(colour);
            }
            if (i + 1 < n) {
                const int32_t q = first + 2 * i;
                for (const int32_t v : {q, q + 1, q + 2, q + 1, q + 3, q + 2}) indices.push_back(v);
            }
        }
        first += 2 * n;
    }
    Array arrays;
    if (vertices.is_empty()) return arrays;
    arrays.resize(Mesh::ARRAY_MAX);
    arrays[Mesh::ARRAY_VERTEX] = vertices;
    arrays[Mesh::ARRAY_NORMAL] = normals;
    arrays[Mesh::ARRAY_TEX_UV] = uvs;
    arrays[Mesh::ARRAY_COLOR] = colours;
    arrays[Mesh::ARRAY_INDEX] = indices;
    return arrays;
}

}  // namespace

int64_t SimCore::forecast_key() const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    return snap && snap->has_planet && snap->storms ? static_cast<int64_t>(snap->storms->key()) : 0;
}

void SimCore::forecast_hold(bool hold) {
    std::lock_guard<std::mutex> lock(forecast_mu_);
    forecast_held_ = hold ? forecast_now_ : nullptr;
}

void SimCore::forecast_forget() {
    std::lock_guard<std::mutex> lock(forecast_mu_);
    forecast_now_.reset();
    forecast_held_.reset();
}

// `request`: "view" (forecast::View), "period" (0 to 3 a season of the clock year, 4 the year) and "difference".
// Takes a fraction of a second when the climate is new: ask from a worker thread. Empty until there are storms.
Dictionary SimCore::forecast_layer(const Dictionary &request) {
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    if (!snap || !snap->has_planet || !snap->storms) return out;
    const uint64_t t0 = Time::get_singleton()->get_ticks_usec();
    std::shared_ptr<const forecast::Summary> now, held;
    {
        std::lock_guard<std::mutex> lock(forecast_mu_);
        now = forecast_now_;
        held = forecast_held_;
    }
    double moved = 0.0;
    if (!now || now->key != snap->storms->key()) {
        auto made = std::make_shared<const forecast::Summary>(forecast::summarize(*snap->storms));
        if (now && now->seed == made->seed) moved = forecast::change(*now, *made);
        now = made;
        std::lock_guard<std::mutex> lock(forecast_mu_);
        forecast_now_ = now;
    }
    const auto view = static_cast<forecast::View>(std::clamp(static_cast<int>(request.get("view", 0)), 0, forecast::kViews - 1));
    const int period = std::clamp(static_cast<int>(request.get("period", forecast::kYear)), 0, forecast::kYear);
    const bool difference = static_cast<bool>(request.get("difference", false)) && held;
    forecast::Legend legend;
    const std::vector<float> cells = forecast::picture(*now, view, period, difference ? held.get() : nullptr, legend);
    PackedByteArray data;
    data.resize(static_cast<int64_t>(cells.size() * sizeof(float)));
    std::memcpy(data.ptrw(), cells.data(), cells.size() * sizeof(float));
    out["key"] = static_cast<int64_t>(now->key);
    out["width"] = storms::kLon;
    out["height"] = storms::kLat;
    out["data"] = data;
    out["low"] = legend.low;
    out["high"] = legend.high;
    out["root"] = legend.root;
    out["difference"] = difference;
    out["held"] = static_cast<bool>(held);
    out["moved"] = moved;
    out["period"] = period;
    out["period_name"] = words(forecast::period_name(*now, period));
    PackedStringArray season_names;
    for (int p = 0; p < forecast::kPeriods; ++p) season_names.push_back(words(forecast::period_name(*now, p)));
    out["season_names"] = season_names;
    out["year_days"] = now->year_days;
    out["cyclones_year"] = now->cyclones_year;
    out["why_none"] = words(forecast::why_no_cyclones(*now));
    out["empty"] = (view == forecast::View::Cyclones && !now->has_passes) || (view == forecast::View::Fronts && !now->has_fronts) ||
                   (view == forecast::View::Thunder && !now->has_thunder);
    PackedStringArray notes;
    if (held && held->key != now->key)
        for (const std::string &n : forecast::notes(*held, *now)) notes.push_back(words(n));
    out["notes"] = notes;
    if (view == forecast::View::Winds || view == forecast::View::Rain)
        out["ribbons"] = ribbons(forecast::streams(*now, period), view == forecast::View::Winds ? 0.008 : 0.006);
    out["ms"] = (Time::get_singleton()->get_ticks_usec() - t0) / 1000.0;
    return out;
}

String SimCore::forecast_words(const Vector3 &direction, int view, int period, bool difference) const {
    std::shared_ptr<const forecast::Summary> now, held;
    {
        std::lock_guard<std::mutex> lock(forecast_mu_);
        now = forecast_now_;
        held = forecast_held_;
    }
    if (!now || !pointing(direction)) return String();
    return words(forecast::words_at(*now, static_cast<forecast::View>(std::clamp(view, 0, forecast::kViews - 1)), period,
                                    core::normalize(to_core(direction)), difference ? held.get() : nullptr));
}

// The storms alive in the sky (weather_frame's), each with where it has been and where one like it may go:
// {id, kind, at, heading, wind_ms, radius_km, past, ahead, half_km, hours}. The way ahead comes from the
// climate's steering winds, never from the storm's own future.
Array SimCore::forecast_storms() const {
    Array out;
    const auto regime = weather_regime_;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    if (!regime || !snap || !snap->has_planet) return out;
    const double years = weather_clock_.years();
    const double step_years = storms::kStepHours / 24.0 / regime->year_days();
    for (const storms::Now &n : weather_now_) {
        if (static_cast<int>(n.kind) >= storms::kKinds || n.strength < 0.12f) continue;
        Dictionary d;
        d["id"] = static_cast<int64_t>(n.id);
        d["kind"] = String(storms::kind_name(n.kind));
        d["at"] = to_godot(n.at);
        d["heading"] = to_godot(n.heading);
        d["wind_ms"] = n.wind_ms;
        d["strength"] = n.strength;
        d["radius_km"] = n.radius_km;
        PackedVector3Array past, ahead;
        PackedFloat32Array half, hours;
        if (const auto s = regime->find(n.id)) {
            const int last = std::min(static_cast<int>(s->track.size()) - 1, static_cast<int>((years - s->start_years) / step_years));
            for (int i = 0; i <= last; ++i) past.push_back(to_godot(s->track[i].at));
            past.push_back(to_godot(n.at));
        }
        const forecast::Cone c = forecast::cone(*regime, n.at, n.heading, n.kind, years);
        for (size_t i = 0; i < c.mid.size(); ++i) {
            ahead.push_back(to_godot(c.mid[i]));
            half.push_back(c.half_km[i]);
            hours.push_back(c.hours[i]);
        }
        d["past"] = past;
        d["ahead"] = ahead;
        d["half_km"] = half;
        d["hours"] = hours;
        out.push_back(d);
    }
    return out;
}
