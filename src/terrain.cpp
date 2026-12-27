#include "world.hpp"
#include <algorithm>
#include <cstdint>

namespace {
using vec3 = Vec;
using uint = std::uint32_t;
using std::abs;
using std::floor;
using std::sqrt;
using std::min;
using std::max;
float mix(float a, float b, float t) { return a + t * (b - a); }
float smoothstep(float a, float b, float value) {
    float t = std::clamp((value - a) / (b - a), 0.f, 1.f);
    return t * t * (3 - 2 * t);
}
#include "../shaders/terrain.glsl"
#include "../shaders/lunar.glsl"
} // namespace

double groundHeight(Vec position, Body body) {
    if (body == moon)
        return lunarHeight(vec_scale(unit(position), body.radius), padNormal(Depot::NorthRidge),
                           ridgeWall.centre.z, ridgeWall.halfSize.x, 2);
    if (body != practice) return 0;
    return std::max(0., 1000. * relief(vec_scale(unit(position), (body.radius * .001))));
}

bool seesSun(Vec position, Body body, Vec direction) {
    const double along = dot(position, direction);
    if (along < 0 && length(vec_sub(position, vec_scale(direction, along))) < body.radius) return false;
    if (body != moon) return true;
    // Sample both sides of a grazing ray. Beyond the highest peaks
    // even a low sun shines directly on the ship.
    const double nearest = std::max(0., -along);
    Vec tangent = vec_add(position, vec_scale(direction, nearest));
    for (double distance = 1; distance < 12000; distance *= 1.3) {
        Vec p = vec_add(tangent, vec_scale(direction, distance));
        double height = length(p) - body.radius;
        if (height > 320) break;
        if (height < groundHeight(p, body)) return false;
        if (distance < nearest && height < groundHeight(vec_sub(tangent, vec_scale(direction, distance)), body))
            return false;
    }
    return true;
}
