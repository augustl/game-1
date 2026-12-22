#pragma once
#include "math.hpp"
#include <cstdint>

constexpr double dt = 1.0 / 120, g = 9.81;
constexpr double radius = 600000, eyeHeight = 3, padRadius = 24;
constexpr Vec beacon{13, 22, 4.5}; // x and z offsets, mast height in metres
constexpr double mass = 10000; // kg
// Rated force in newtons for each independently fired thruster group.
constexpr double mainThrust = 539550, liftThrust = 122625, trimThrust = 9810;
constexpr double angularAccel = 7.2 * rad;
constexpr double safeSink = 3, safeDrift = 2, safeTilt = 12 * rad;

enum class Phase { Parked, Flying, Crashed };
enum class Mouse { Stick, Impulse };
struct Controls {
    Vec thrustAxes{}; // right, up, aft
    Vec rotation{};   // pitch up, yaw left, roll left
    double mouseX{}, mouseY{}, wheel{};
    bool fine{}, look{}, center{}, swapMode{}, reset{};
};

struct State {
    uint64_t tick{};
    Vec position{0, radius + eyeHeight, 0}, velocity{};
    Rotation attitude{};
    Vec rate{}; // radians per second about body axes, equal principal moments
    Phase phase{Phase::Parked};
    bool fine{};
    double throttle{1}, load{1};
    Mouse mode{Mouse::Stick};
    double stickX{}, stickY{}, lookX{}, lookY{};
    double impactSink{}, impactDrift{}, impactTilt{};
    bool operator==(const State &) const = default;
};

inline double altitude(Vec p) {
    return length(p) - radius - eyeHeight;
}
inline Vec gravity(Vec p) {
    return unit(p) * (-g * radius * radius / dot(p, p));
}
inline double tilt(const State &s) {
    return std::acos(std::fmin(1., std::fmax(-1., dot(s.attitude.apply(up), unit(s.position)))));
}

State update(State s, Controls c);
