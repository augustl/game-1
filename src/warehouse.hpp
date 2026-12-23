#pragma once
#include "math.hpp"

constexpr double forkReach = 2.1, slot = .18, deck = 1.05, hatch = -8;
enum class Support { Floor, Forks, Ship };

struct Warehouse {
    Vec truck{0, 0, 9};
    double heading{}, speed{}, lift{.09};
    double liftSpeed{}; // Carriage speed in metres per second, positive upwards.
    Vec pallet{0, 0, 3.5};
    double palletAngle{};
    Support support{Support::Floor};
    bool operator==(const Warehouse &) const = default;
};

enum class LoadStatus { Waiting, Aligned, Carrying, AtHatch, Secured };
LoadStatus loadStatus(const Warehouse &w);
Warehouse drive(Warehouse w, double pedal, double steer, double lever, bool brake, double seconds);
