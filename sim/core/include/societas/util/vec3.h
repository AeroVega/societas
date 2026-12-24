#pragma once
#include <algorithm>
#include <cmath>

namespace societas {

// Small double-precision 3D vector for geometry. Sim data fields use float
// arrays; geometry uses doubles so grid construction stays exact enough.
struct Vec3 {
    double x = 0.0, y = 0.0, z = 0.0;

    constexpr Vec3() = default;
    constexpr Vec3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}

    constexpr Vec3 operator+(const Vec3 &o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(const Vec3 &o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator-() const { return {-x, -y, -z}; }
    constexpr Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
    constexpr Vec3 operator/(double s) const { return {x / s, y / s, z / s}; }
    Vec3 &operator+=(const Vec3 &o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3 &operator-=(const Vec3 &o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3 &operator*=(double s) { x *= s; y *= s; z *= s; return *this; }
};

inline constexpr Vec3 operator*(double s, const Vec3 &v) { return v * s; }
inline constexpr double dot(const Vec3 &a, const Vec3 &b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline constexpr Vec3 cross(const Vec3 &a, const Vec3 &b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double length(const Vec3 &v) { return std::sqrt(dot(v, v)); }
inline Vec3 normalize(const Vec3 &v) {
    double l = length(v);
    return l > 0.0 ? v / l : Vec3{0.0, 0.0, 1.0};
}
// Great-circle angle between two unit vectors, robust for small angles.
inline double angle_between(const Vec3 &a, const Vec3 &b) {
    return std::atan2(length(cross(a, b)), dot(a, b));
}

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;
constexpr double kDegToRad = kPi / 180.0;
constexpr double kRadToDeg = 180.0 / kPi;

// The unit vector pointing east at a direction (any one at a pole).
inline Vec3 east_at(const Vec3 &d) {
    const Vec3 e = cross(Vec3{0.0, 0.0, 1.0}, d);
    const double l = length(e);
    return l < 1e-12 ? Vec3{0.0, 1.0, 0.0} : e / l;
}

inline double smooth01(double x) {
    x = std::clamp(x, 0.0, 1.0);
    return x * x * (3.0 - 2.0 * x);
}

inline double smoothstep(double e0, double e1, double x) {
    return smooth01((x - e0) / (e1 - e0));
}

}  // namespace societas
