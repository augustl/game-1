#pragma once
#include "flight.hpp"

// Both origins use the same non-rotating axes. The Moon translates around
// the home planet, carrying the surface, stations and parked vehicles.
struct Motion {
    Vec position, velocity;
};
constexpr double lunarOrbit = 4000000;
constexpr double lunarFrame = 600000;
Motion moonAt(uint64_t tick);
Motion inertialMotion(const State &s);
bool directSun(const State &s, Vec direction);
Vec flightGravity(Vec position, Body body, uint64_t tick);
void updateOrigin(State &s);
State transferStart(const Shift &content = openingShift(), bool approach = false);
