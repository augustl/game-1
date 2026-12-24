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

struct Lift {
    Vehicle truck{.position = forkliftParking};
    double lift{.09}, liftSpeed{}; // metres and metres per second
    bool operator==(const Lift &) const = default;
};

struct Pallet {
    Vec position;
    double angle{};
    Support support{Support::Floor};
    Depot site{Central}; // Only meaningful off the ship.
    bool operator==(const Pallet &) const = default;
};
constexpr Vec inbound = palletStand, outbound{5.4, 0, 2.2};
struct Warehouse {
    std::array<Lift, depots.size()> lifts{};
    std::array<Pallet, 2> pallets{{{palletStand}, {.position = outbound, .site = NorthRidge}}};
    bool operator==(const Warehouse &) const = default;
};

inline bool present(const Pallet &p, Depot site) {
    return p.support == Support::Ship || p.site == site;
}
bool onDeck(const Warehouse &w);
bool carrying(const Warehouse &w, Depot site);
enum class LoadStatus { Waiting, Aligned, Carrying, AtHatch, OnDeck, Secured };
LoadStatus loadStatus(const Warehouse &w, Depot site);
bool bridgeClear(const Warehouse &w, Depot site);
bool palletOutside(const Pallet &p);
Warehouse drive(Warehouse w, Depot site, bool secured, double pedal, double steer, double lever,
                bool brake, double gravity, double seconds);
