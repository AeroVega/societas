// The storms (climate/storms.h) as the view reads them. The clock here is the sky's, not the world's: it
// moves with the drawn frames and nothing in the simulation reads it.
#include "sim_core.h"

#include <algorithm>
#include <cmath>

#include "societas/climate/storms.h"

using namespace godot;
using namespace societas_bindings;
namespace core = societas;
namespace storms = societas::storms;

Dictionary SimCore::weather_frame(double delta) {
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    PackedFloat32Array data;
    PackedInt64Array ids;
    if (!s.has_planet || !s.storms) {
        weather_regime_.reset();
        weather_before_.reset();
        weather_now_.clear();
    } else {
        if (weather_planet_ != s.planet_serial || !weather_regime_ ||
            std::fabs(weather_regime_->radius_km() - s.storms->radius_km()) > 1.0 ||
            weather_regime_->phase0() != s.storms->phase0()) {
            // Another world, or the same one on another clock: nothing to fade from.
            weather_planet_ = s.planet_serial;
            weather_regime_ = s.storms;
            weather_before_.reset();
            weather_clock_.jump(s.weather_years);
        } else if (weather_regime_ != s.storms && weather_regime_->key() != s.storms->key() && weather_clock_.resample(s.weather_years)) {
            weather_before_ = weather_regime_;
            weather_regime_ = s.storms;
        }
        weather_clock_.advance(delta, s.weather_years, s.weather_rate, weather_regime_->year_days());
        if (weather_clock_.shown() >= 1.0) weather_before_.reset();
        weather_clock_.storms(*weather_regime_, weather_before_.get(), weather_now_);
        // The weather the player called for, in the same picture: on the world's own clock, however fast it runs.
        for (const core::Snapshot::EventView &e : s.events) {
            const bool wet = e.rain_mm > 0.0, dry = e.hold_share > 0.0;
            if (e.shown <= 0.004 || (!wet && !dry)) continue;
            storms::Now n;
            n.id = static_cast<uint64_t>(e.id) | (1ull << 61);
            n.kind = static_cast<storms::Kind>(wet ? storms::kCalled : storms::kCleared);
            n.spin = 0;
            n.at = e.center;
            n.heading = core::normalize(core::Vec3{-e.center.y, e.center.x, 1e-9});
            n.shape = static_cast<float>((e.id * 37 % 100) / 100.0);
            n.strength = static_cast<float>(e.shown * (e.player ? 1.0 : 0.55));
            n.radius_km = static_cast<float>(e.radius_km);
            n.rain_mm_h = wet ? 7.0f : 0.0f;
            n.top = 0.8f;
            weather_now_.push_back(n);
        }
        data.resize(static_cast<int64_t>(weather_now_.size()) * kWeatherStride);
        ids.resize(static_cast<int64_t>(weather_now_.size()));
        float *to = data.ptrw();
        for (size_t i = 0; i < weather_now_.size(); ++i, to += kWeatherStride) {
            const storms::Now &n = weather_now_[i];
            const Vector3 at = to_godot(n.at), way = to_godot(n.heading);
            const float row[kWeatherStride] = {
                static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z),
                static_cast<float>(n.radius_km / s.params.radius_km),
                static_cast<float>(static_cast<int>(n.kind)), static_cast<float>(n.spin), n.at.z >= 0.0 ? 1.0f : -1.0f, n.turned,
                n.strength, n.top, n.lightning, n.rain_mm_h,
                static_cast<float>(way.x), static_cast<float>(way.y), static_cast<float>(way.z), n.shape,
                n.wind_ms, n.age, n.land, static_cast<float>(i)};
            std::copy(row, row + kWeatherStride, to);
            ids.set(static_cast<int64_t>(i), static_cast<int64_t>(n.id));
        }
    }
    out["count"] = static_cast<int64_t>(weather_now_.size());
    out["data"] = data;
    out["ids"] = ids;
    out["years"] = weather_clock_.years();
    out["live"] = weather_clock_.live();        // false: a sample of the season, played slowly (fast time)
    out["fade"] = weather_clock_.shown();
    return out;
}

Dictionary SimCore::weather_at(const Vector3 &direction) const {
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    storms::Local l;
    if (snap->has_planet && pointing(direction))
        l = storms::local(weather_now_, core::normalize(to_core(direction)), snap->params.radius_km);
    out["cloud"] = l.cloud;
    out["clear"] = l.clear;
    out["rain_mm_h"] = l.rain_mm_h;
    out["wind_east"] = l.wind_east;
    out["wind_north"] = l.wind_north;
    out["top"] = l.top;
    out["lightning"] = l.lightning;
    out["dust"] = l.dust;
    out["storm"] = static_cast<int64_t>(l.id);
    out["kind"] = l.kind < 0 ? String() : l.kind >= storms::kKinds ? String("called") : String(storms::kind_name(static_cast<storms::Kind>(l.kind)));
    out["inside"] = l.inside;
    return out;
}

// The whole track of a storm, past and to come: for tools and tests, and for what the player may know of it.
Dictionary SimCore::storm_track(int64_t id) const {
    Dictionary out;
    const auto regime = weather_regime_;
    if (!regime) return out;
    const auto s = regime->find(static_cast<uint64_t>(id));
    if (!s) return out;
    PackedVector3Array at;
    PackedFloat32Array strength, wind;
    for (const storms::Node &n : s->track) {
        at.push_back(to_godot(n.at));
        strength.push_back(n.strength);
        wind.push_back(n.wind_ms);
    }
    out["kind"] = String(storms::kind_name(s->kind));
    out["at"] = at;
    out["strength"] = strength;
    out["wind_ms"] = wind;
    out["start_years"] = s->start_years;
    out["end_years"] = s->end_years;
    out["landfall"] = s->landfall;
    out["peak_ms"] = s->peak_ms;
    return out;
}
