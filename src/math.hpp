#pragma once
#include <cmath>
#include <numbers>

constexpr double rad = std::numbers::pi / 180;

struct Vec {
    double x{}, y{}, z{};
    Vec operator+(Vec b) const { return {x + b.x, y + b.y, z + b.z}; }
    Vec operator-(Vec b) const { return {x - b.x, y - b.y, z - b.z}; }
    Vec operator*(double s) const { return {x * s, y * s, z * s}; }
    bool operator==(const Vec &) const = default;
};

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
    return v * (1 / length(v));
}

constexpr Vec right{1, 0, 0}, up{0, 1, 0}, forward{0, 0, -1};

// Unit quaternion. Multiplying on the right applies a body-space rotation.
struct Rotation {
    double w{1};
    Vec v{};
    Rotation operator*(Rotation b) const {
        Rotation q{w * b.w - dot(v, b.v), b.v * w + v * b.w + cross(v, b.v)};
        double scale = 1 / std::sqrt(q.w * q.w + dot(q.v, q.v));
        return {q.w * scale, q.v * scale};
    }
    Vec apply(Vec p) const { return p + cross(v, p * w + cross(v, p)) * 2; }
    bool operator==(const Rotation &) const = default;
};

inline Rotation turn(Vec rotation) {
    double angle = length(rotation);
    if (angle == 0) return {};
    return {std::cos(angle / 2), rotation * (std::sin(angle / 2) / angle)};
}
