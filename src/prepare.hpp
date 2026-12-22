#pragma once
#include "flight.hpp"
#include <optional>

enum class Warning { None, TooLow, NoBraking };
struct Instruments {
    double clearance{}, climb{}, speed{}, bankTilt{};
    double padDistance{}, padRight{}, padAhead{};
    double driftRight{}, driftAhead{};
    double heading{}, pitch{}, bank{};
    std::optional<double> stop;
    Warning warning{};
    bool onPad{}, canLift{};
    bool operator==(const Instruments &) const = default;
};

struct Scene {
    Instruments hud;
    Vec eye, viewRight, viewUp, viewForward;
    Vec rates, direction; // degrees/s and velocity direction in view coordinates
    Phase phase;
    Mouse mode;
    double throttle, load, stickX, stickY;
    double sink, drift, tiltAtImpact;
    bool looking, fine;
    bool operator==(const Scene &) const = default;
};

std::optional<double> stoppingDistance(double sink, double braking);
Scene prepare(const State &s, bool downView = false);
