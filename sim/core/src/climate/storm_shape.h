#pragma once
// The simulation's reading of game/assets/shaders/storm_shape.gdshaderinc: the shader language's few names,
// so that the one file says what a storm looks like inside to the drawing and to the weather on the ground.
#include <algorithm>
#include <cmath>

namespace societas::storms::shape {

struct vec2 {
    float x, y;
    vec2(double a, double b) : x(static_cast<float>(a)), y(static_cast<float>(b)) {}
};
struct vec4 {
    float x, y, z, w;
    vec4(double a, double b, double c, double d)
        : x(static_cast<float>(a)), y(static_cast<float>(b)), z(static_cast<float>(c)), w(static_cast<float>(d)) {}
};
inline float sin(double v) { return static_cast<float>(std::sin(v)); }
inline float cos(double v) { return static_cast<float>(std::cos(v)); }
inline float exp(double v) { return static_cast<float>(std::exp(v)); }
inline float log(double v) { return static_cast<float>(std::log(v)); }
inline float sqrt(double v) { return static_cast<float>(std::sqrt(v)); }
inline float atan(double y, double x) { return static_cast<float>(std::atan2(y, x)); }
inline float fract(double v) { return static_cast<float>(v - std::floor(v)); }
inline float floor(double v) { return static_cast<float>(std::floor(v)); }
inline float abs(double v) { return static_cast<float>(std::fabs(v)); }
inline float min(double a, double b) { return static_cast<float>(a < b ? a : b); }
inline float max(double a, double b) { return static_cast<float>(a > b ? a : b); }
inline float clamp(double v, double lo, double hi) { return static_cast<float>(v < lo ? lo : v > hi ? hi : v); }
inline float mix(double a, double b, double t) { return static_cast<float>(a + (b - a) * t); }
inline float smoothstep(double a, double b, double v) {
    const double t = clamp((v - a) / (b - a), 0.0, 1.0);
    return static_cast<float>(t * t * (3.0 - 2.0 * t));
}
inline float length(const vec2 &p) { return std::sqrt(p.x * p.x + p.y * p.y); }

#include "../../../../game/assets/shaders/storm_shape.gdshaderinc"

}  // namespace societas::storms::shape
