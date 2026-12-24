#include "world.hpp"
#include <algorithm>
#include <cstdint>

namespace {
using vec3 = Vec;
using uint = std::uint32_t;
using std::abs;
using std::floor;
float mix(float a, float b, float t) { return a + t * (b - a); }
float smoothstep(float a, float b, float value) {
    float t = std::clamp((value - a) / (b - a), 0.f, 1.f);
    return t * t * (3 - 2 * t);
}
#include "../shaders/terrain.glsl"
} // namespace

double groundHeight(Vec position, Body body) {
    if (body != practice) return 0;
    return std::max(0., 1000. * relief(unit(position) * (body.radius * .001)));
}
