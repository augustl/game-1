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
// Match field() in weather.frag, including interpolation across tile edges.
using vec3 = Vec;
float smoothstep(double a, double b, double x) {
    double t = std::clamp((x - a) / (b - a), 0., 1.);
    return float(t * t * (3 - 2 * t));
}

float field(Vec p) {
    int x = int(std::floor(p.x)), y = int(std::floor(p.y)), z = int(std::floor(p.z));
    double u = smoothstep(x, x + 1, p.x), v = smoothstep(y, y + 1, p.y), w = smoothstep(z, z + 1, p.z);
    auto column = [&](int dx, int dz) {
        auto pair = weatherNoise(x + 37 * y + dx, z + 17 * y + dz);
        return std::lerp(pair.lower, pair.upper, v) / 255.;
    };
    return float(std::lerp(std::lerp(column(0, 0), column(1, 0), u),
                           std::lerp(column(0, 1), column(1, 1), u), w));
}

using std::cos;
using std::sin;
#include "../shaders/regions.glsl"
} // namespace

double rainfall(const State &s) {
    if (s.job != Job::Practice || s.weather == Weather::Clear || s.weather == Weather::Fog) return 0;
    double fade = std::clamp((cloudBase + 450 - altitude(s.position, s.body)) / 450., 0., 1.);
    if (!fade || s.weather == Weather::Rain) return fade;
    Vec surface = unit(s.position) * (s.body.radius * .001);
    float seconds = float(s.tick * dt);
    return fade * shower(windPosition(surface, seconds), seconds);
}
