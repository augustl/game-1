#pragma once
#include "math.hpp"

constexpr double g = 9.81;
struct Body {
    double radius, surfaceG;
    bool operator==(const Body &) const = default;
};

inline double surfaceDistance(Body body, Vec normal, Vec target) {
    return body.radius * std::atan2(length(cross(normal, target)), dot(normal, target));
}
inline Vec gravity(Vec p, Body body) {
    return vec_scale(unit(p), (-body.surfaceG * body.radius * body.radius / dot(p, p)));
}
