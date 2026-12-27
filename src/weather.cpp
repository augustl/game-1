#include "weather.hpp"
#include "flight.hpp"
#include <algorithm>
#include <random>

NoisePair weatherNoise(int x, int z) {
    static const auto tile = [] {
        std::mt19937 rng(17);
        std::array<uint8_t, 256 * 256> values{};
        for (auto &value : values) value = uint8_t(rng());
        return values;
    }();
    auto sample = [](int x, int z) { return tile[(z & 255) * 256 + (x & 255)]; };
    return {sample(x, z), sample(x + 37, z + 17)};
}

namespace {
// Match field() in cloud-banks.glsl, including interpolation across tile edges.
using vec3 = Vec;
float smoothstep(double a, double b, double x) {
    double t = std::clamp((x - a) / (b - a), 0., 1.);
    return float(t * t * (3 - 2 * t));
}

double column(int x, int z, double v) {
    auto pair = weatherNoise(x, z);
    return std::lerp(pair.lower, pair.upper, v) / 255.;
}

float field(Vec p) {
    int x = int(std::floor(p.x)), y = int(std::floor(p.y)), z = int(std::floor(p.z));
    double u = smoothstep(x, x + 1, p.x), v = smoothstep(y, y + 1, p.y), w = smoothstep(z, z + 1, p.z);
    x += 37 * y;
    z += 17 * y;
    return float(std::lerp(std::lerp(column(x, z, v), column(x + 1, z, v), u),
                           std::lerp(column(x, z + 1, v), column(x + 1, z + 1, v), u), w));
}

using std::cos;
using std::sin;
#include "../shaders/regions.glsl"
} // namespace

double rainfall(const State &s) {
    if (s.body == moon || s.weather == Weather::Clear || s.weather == Weather::Fog) return 0;
    double fade = std::clamp((cloudBase + 450 - altitude(s.position, s.body)) / 450., 0., 1.);
    if (!fade || s.weather == Weather::Rain) return fade;
    Vec surface = vec_scale(unit(s.position), (s.body.radius * .001));
    float seconds = float(s.tick * dt);
    return fade * shower(windPosition(surface, seconds), seconds);
}

// Tangent velocity in m/s. Follow the two rotations of the low banks,
// with stronger gusts near convection and no wind above the atmosphere.
Vec localWind(const State &s) {
    if (s.body == moon || s.wind == Wind::Calm) return {};
    double height = altitude(s.position, s.body);
    if (height >= 18000) return {};
    double time = s.tick * dt;
    Vec normal = unit(s.position);
    Vec spin{spinX * std::cos(time * spinZ), spinX * std::sin(time * spinZ), spinZ};
    Vec flow = vec_scale(cross(spin, normal), s.body.radius);
    Vec region = windPosition(vec_scale(normal, (s.body.radius * .001)), float(time));
    double storm = s.weather == Weather::Rain ? 1. : 0.;
    if (s.weather == Weather::Clouds) storm = smoothstep(.61, .81, convection(region, float(time)));
    double phase = dot(normal, Vec{63, 39, -82});
    double gust = std::sin(1.7 * time + phase) * .6 + std::sin(.83 * time - phase) * .4;
    double across = std::sin(2.3 * time - phase) * std::cos(.53 * time);
    double strength = .32 + .36 * storm;
    constexpr double scale[] = {0, .24, .72, 1.55};
    double speed = scale[int(s.wind)] * (1. + .35 * storm) * (1. - smoothstep(3500, 18000, height));
    return vec_scale((vec_add(vec_scale(flow, (1. + strength * gust)), vec_scale(cross(normal, flow), (strength * across)))), speed);
}
