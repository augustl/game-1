#pragma once
#include <cmath>
#include <numbers>

constexpr double rad = std::numbers::pi / 180;

struct Vec {
    double x{}, y{}, z{};
    bool operator==(const Vec &) const = default;
};

inline Vec vec_add(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec vec_sub(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec vec_scale(Vec v, double s) { return {v.x * s, v.y * s, v.z * s}; }

inline double dot(Vec a, Vec b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline Vec cross(Vec a, Vec b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double length(Vec v) {
    return std::sqrt(dot(v, v));
}
inline Vec unit(Vec v) {
    return vec_scale(v, (1 / length(v)));
}

constexpr Vec right{1, 0, 0}, up{0, 1, 0}, forward{0, 0, -1};

// Unit quaternion. Multiplying on the right applies a body-space rotation.
struct Rotation {
    double w{1};
    Vec v{};
    bool operator==(const Rotation &) const = default;
};

inline Rotation compose(Rotation a, Rotation b) {
    Vec v = vec_add(vec_add(vec_scale(b.v, a.w), vec_scale(a.v, b.w)), cross(a.v, b.v));
    double w = a.w * b.w - dot(a.v, b.v);
    double scale = 1 / std::sqrt(w * w + dot(v, v));
    return {w * scale, vec_scale(v, scale)};
}
inline Vec rotate(Rotation q, Vec p) {
    Vec t = vec_add(vec_scale(p, q.w), cross(q.v, p));
    return vec_add(p, vec_scale(cross(q.v, t), 2));
}

inline Rotation turn(Vec rotation) {
    double angle = length(rotation);
    if (angle == 0) return {};
    return {std::cos(angle / 2), vec_scale(rotation, (std::sin(angle / 2) / angle))};
}
