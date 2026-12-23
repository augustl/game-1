#pragma once
#include "flight.hpp"
#include <optional>

enum class Warning { None, TooLow, NoBraking };
struct EnginePanel {
    std::string_view mode, jetLabel;
    bool caution{}, zeroThrottle{};
    EngineOutput output{};
    double jetLevel{};
    bool operator==(const EnginePanel &) const = default;
};

struct Instruments {
    double clearance{}, climb{}, speed{}, bankTilt{};
    double padDistance{}, padRight{}, padAhead{};
    double driftRight{}, driftAhead{};
    Vec motion{}; // horizontal unit direction in x/z, climb or descent sign in y
    EnginePanel engines{};
    double heading{}, pitch{}, bank{};
    // The placard assumes reference mass. The gauge uses the actual load and local gravity.
    double lunarLift{}, terrestrialLift{}, localLift{};
    std::optional<double> fuelFraction; // Practice has no fuel limit.
    std::optional<double> stop;
    Warning warning{};
    bool onPad{}, atCentral{}, canLift{};
    bool operator==(const Instruments &) const = default;
};

// Coordinates on the hand-held device, in a 340 by 656 design space.
struct TouchArea {
    double x, y, w, h;
    bool contains(double u, double v) const { return u >= x && u < x + w && v >= y && v < y + h; }
};
constexpr TouchArea jobTab{21, 117, 149, 42}, billTab{170, 117, 149, 42};
PhoneAction phoneHit(double x, double y);

struct LiftCameras {
    Vec mast, leftTip;
    bool operator==(const LiftCameras &) const = default;
};

struct Scene {
    Instruments hud;
    Vec eye, viewRight, viewUp, viewForward;
    Vec rates; // degrees/s
    Phase phase;
    Mouse mode;
    double throttle, load, stickX, stickY;
    double sink, drift, tiltAtImpact;
    bool fine;
    Job job{};
    Body body{};
    Ship ship{};
    Phone phone{};
    bool showTip{}, showNavigation{}, orderClosed{};
    double zoom{1};
    Rotation cabinToView{};
    Vec cabinEye{}; // Displacement from the resting cockpit view.
    double visionLoss{}, crashFade{};
    bool rescued{};
    Warehouse bay{};
    std::optional<LiftCameras> liftCameras;
    Rotation driverLean{};
    LoadStatus loadStatus{};
    bool operator==(const Scene &) const = default;
};

std::optional<double> stoppingDistance(double sink, double braking);
Scene prepare(const State &s, bool downView = false);
