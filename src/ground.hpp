#pragma once
#include "flight.hpp"

// The gear midpoint is the reference for both rolling and flight.
constexpr double tailArm = 4.9, berth = hatch - tailArm;
constexpr double warehouseEnd = 21, terminalEnd = padOffset + warehouseEnd;
constexpr Vec warehouseScreen{0, 1.52, warehouseEnd - .10};
constexpr double stairX = -2.15;
constexpr double dockStop = padOffset + hatch, depotFace = padOffset + bridgeThreshold;
// A sprung pickup reaches the data rail before the sill hits the buffers.
// The powered bridge can follow the pickup across the same range.
constexpr double contactTravel = .75, lateralTolerance = .60, angleTolerance = 6 * rad;
constexpr double heightTolerance = .12;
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
// The two aisles turn around the cargo bulkhead before the flight deck.
constexpr double bulkheadZ = hatch - 6.39, bulkheadHalfWidth = 1.56;
constexpr double doorwayZ = pilotSeat.z + .71, doorwayHalfWidth = 1.21;
// The 2.05 m door swings past horizontal before the tip reaches the floor.
constexpr double stepRun = 1.76, swingReach = 2.05;
constexpr Vec pilotEye{0, deck + 1.49, pilotSeat.z};
// The aisle wall faces starboard. The hatch controls face aft.
constexpr Vec stairPanel{-2.58, deck + 1.50, hatch - 2.05};
constexpr Vec leverPivot{-1.16, deck + .43, hatch - .14};
// The camera keys sit below the glass. DOCK sits beside the door panel.
constexpr Vec aisleScreen{stairPanel.x+.018,stairPanel.y+.382,stairPanel.z};
inline Vec aisleKey(int i) {
    return i < 3 ? vec_add(aisleScreen, Vec{.016,-.126,(1-i)*.111})
                 : vec_add(stairPanel, Vec{.034,-.08,-.434});
}
constexpr double leverThrow = .17;
inline Vec palletGrip(bool secured) {
    return vec_add(leverPivot, vec_scale(up, (secured ? -leverThrow : leverThrow)));
}
constexpr Vec servicePanel{-1.45, 1.65, hatch + .29};
constexpr double servicePitch = .21, buttonOffset = .073, capRadius = .053;
constexpr int dockButton = 8;
constexpr int buttonReturn = 10, buttonStroke = 5, buttonCycle = buttonStroke + 8 + buttonReturn;
constexpr int rearButton(Switch sw, bool inside) {
    if (sw == Switch::BridgeRequest) return dockButton;
    if (sw < Switch::OpenHatch || sw > Switch::CloseStair) return -1;
    return (inside ? 4 : 0) + int(sw) - int(Switch::OpenHatch);
}
inline Vec serviceButton(int i, bool inside = false) {
    Vec centre = inside ? stairPanel : servicePanel;
    Vec across = inside ? forward : right;
    return vec_sub(vec_add(centre, vec_scale(across, (i % 2 ? buttonOffset : -buttonOffset))), vec_scale(up, (servicePitch * (i / 2))));
}
constexpr int doorTime = 180;
// Spindle centres on the two pressure doors when shut. +Z faces the warehouse.
constexpr Vec hatchSpindle{-.98, 1.70, hatch+.01};
constexpr Vec stairSpindle{stairX+.09, deck+1.45, hatch-.04};
constexpr double handleLength = .19;
inline double lockAngle(Actuator door) {
    double t = double(door.bolts) / lockTicks;
    return 90*rad * t*t*(3-2*t);
}
inline double handleDepth(Actuator door) {
    // The grip lifts out of its recess during the quarter turn.
    return .047 + .058 * std::sin(2*lockAngle(door));
}
double gapPressureFraction(const Ground &g, const Bridge &b);
constexpr VehicleSpec undercarriage{
    .massKg = freighter.referenceKg, .centreHeight = 2.8,
    .wheelbase = 2 * freighter.gearHalfLength, .track = 2 * freighter.gearHalfWidth,
    .radius = .43, .steeringLock = 26 * rad, .steeringRate = 38 * rad,
    .rearSteer = false, .motorTorque = 4400, .regenTorque = 1250, .brakeTorque = 15000,
    .motorResponse = .22, .grip = .68, .spring = 300000, .damping = 45000, .travel = .26};

State newGame(const Shift &content = openingShift());
State warehouseStart(const Shift &content = openingShift());
State opening(const Shift &content = openingShift());
State receiving(const Shift &content = openingShift());
void recordLanding(State *s, Vec normal);
bool atBerth(const State &s);
bool onFlightPad(const State &s);
bool forksClear(const Lift &lift);
bool hatchClear(const Warehouse &w, Depot site);
bool hitsDepot(Vec start, Vec end, Body body);
bool blockedByTerminal(const State &s, Vec position);
void groundControls(State *s, const Controls &c);
struct SeatChange {
    Place destination{};
    Vec feet{};
    double heading{};
    bool spare{};
};
std::optional<SeatChange> seatChange(const State &s);
void walk(State *s, const Controls &c);
void taxi(State *s, Vec applied);
