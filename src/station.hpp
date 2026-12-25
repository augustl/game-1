#pragma once
#include "ground.hpp"

// Two freight terminals share a circular track half a revolution apart.
// In berth coordinates the ship backs along +Z. Zero is the sealed flange.
constexpr double trackRadius = moon.radius + 12000;
constexpr double slide = 2.5, captureRadius = 1.25, captureSpeed = .8;
constexpr double crossSpeed = .24, captureAngle = 6 * rad, captureSpin = 2 * rad;
constexpr int strokeTicks = int(5 / dt);
constexpr Vec stern{0, freightPort.height / 2 - eyeHeight, tailArm};

struct Station {
    int number;
    Rotation frame;
    Vec position, velocity, spin;
};
struct Relative {
    Vec point, velocity, angle, spin;
    bool operator==(const Relative &) const = default;
};

// Port frame dimensions shared by the collision sweep and exterior renderer.
enum class Module { Hub, Loft, Beam, Solar, Tank };
struct Section {
    Vec centre, half;
    Module kind;
};
constexpr Section yard[] = {
    {{0,0,11},{9,6,6},Module::Hub},
    {{0,7,10},{6.7,1.5,4},Module::Loft},
    {{0,0,14},{35,1.3,1.4},Module::Beam},
    {{-13,0,10},{3.1,4.2,5.5},Module::Tank},
    {{13,0,10},{3.1,4.2,5.5},Module::Tank},
    {{-27,0,14},{9,11,.35},Module::Solar},
    {{27,0,14},{9,11,.35},Module::Solar}
};

Station stationAt(uint64_t tick, int number);
Station nearestStation(uint64_t tick, Vec position);
Relative relativeMotion(const State &s, const Station &station);
State orbitalStart(uint64_t tick = 0, const Shift &content = openingShift());
bool followCollar(State &s, bool press);
void stationContact(State &s, Vec previous, Rotation attitude);
inline bool attached(Capture mode) {
    return mode == Capture::Drawing || mode == Capture::Locked || mode == Capture::Releasing;
}
