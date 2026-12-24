#pragma once
#include "vehicle.hpp"
#include "world.hpp"

constexpr double forkReach = 2.1, slot = .18, deck = 1.05, hatch = -8;
constexpr double bridgeLength = 3.6, bridgeThreshold = hatch + bridgeLength;
enum class Support { Floor, Forks, Ship };

constexpr VehicleSpec forklift{
    .massKg = 3200, .centreHeight = .73,
    .wheelbase = 1.42, .track = 1.64, .radius = .38,
    .steeringLock = 35 * rad, .steeringRate = 96 * rad, .rearSteer = true,
    .motorTorque = 1570, .regenTorque = 1040, .brakeTorque = 2400,
    .motorResponse = .105, .grip = .93,
    // The solid tyres provide most of the give on a rigid warehouse truck.
    .spring = 360000, .damping = 28500, .travel = .018};
constexpr double palletKg = 720;

struct Warehouse {
    Vehicle truck{.position = forkliftParking};
    double lift{.09};
    double liftSpeed{}; // Carriage speed in metres per second, positive upwards.
    Vec pallet{palletStand};
    double palletAngle{};
    Support support{Support::Floor};
    bool operator==(const Warehouse &) const = default;
};

enum class LoadStatus { Waiting, Aligned, Carrying, AtHatch, OnDeck, Secured };
LoadStatus loadStatus(const Warehouse &w);
bool bridgeClear(const Warehouse &w);
bool palletOutside(const Warehouse &w);
Warehouse drive(Warehouse w, double pedal, double steer, double lever, bool brake, double gravity, double seconds);
