#pragma once
#include "flight.hpp"

// Bay coordinates have their origin on the loading lane, 78 m aft of the pad.
// The gear midpoint is the reference for both rolling and flight.
constexpr double padOffset = 78, tailArm = 4.9, berth = hatch - tailArm;
constexpr double stairX = -2.15;
constexpr double dockStop = padOffset + hatch, depotFace = padOffset + bridgeThreshold;
constexpr double contactTravel = .12, lateralTolerance = .16, angleTolerance = 2 * rad;
// The same actuator sequence runs backwards on release. Times are cumulative ticks.
// The clamps hold for half a second while only the gap at the seal changes pressure.
constexpr int extended = 360, clamped = extended + 60, sealEqualized = clamped + 60;
constexpr int bridgeOpen = sealEqualized + 240;
struct Approach {
    double gap{}, offset{}, yaw{};
    bool contact{};
    bool operator==(const Approach &) const = default;
};
Approach approach(const State &s);
constexpr Vec pilotSeat{0, deck, hatch - 9.0};
// The 2.05 m door swings past horizontal before the tip reaches the floor.
constexpr double stepRun = 1.76, swingReach = 2.05;
constexpr Vec pilotEye{0, deck + 1.49, pilotSeat.z};
constexpr Vec stairPanel{-1.46, deck + 1.39, hatch - .25};
constexpr Vec servicePanel{-1.45, 1.65, hatch + .29};
constexpr double servicePitch = .21, buttonOffset = .073, capRadius = .053;
inline Vec stairButton(bool shut) {
    return stairPanel + right * (shut ? -buttonOffset : buttonOffset);
}
inline Vec serviceButton(int i) {
    return servicePanel + Vec{i % 2 ? buttonOffset : -buttonOffset, -servicePitch * (i / 2), 0};
}
constexpr int doorTime = 180;
constexpr VehicleSpec undercarriage{
    .massKg = freighter.referenceKg, .centreHeight = 2.8,
    .wheelbase = 2 * freighter.gearHalfLength, .track = 2 * freighter.gearHalfWidth,
    .radius = .43, .steeringLock = 26 * rad, .steeringRate = 38 * rad,
    .rearSteer = false, .motorTorque = 4400, .regenTorque = 1250, .brakeTorque = 15000,
    .motorResponse = .22, .grip = .68, .spring = 300000, .damping = 45000, .travel = .26};

State opening(Job job = Job::Dispatch);
Rotation terminalFrame(bool ridge);
Vec terminalPoint(Vec p, bool ridge);
bool atBerth(const State &s);
bool onFlightPad(const State &s);
bool forksClear(const Warehouse &w);
bool hatchClear(const Warehouse &w);
bool hitsDepot(Vec start, Vec end, Body body);
bool blockedByTerminal(const State &s, Vec position);
void groundControls(State &s, const Controls &c);
void walk(State &s, const Controls &c);
void taxi(State &s, Vec applied);
