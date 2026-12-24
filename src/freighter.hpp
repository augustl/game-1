#pragma once
#include "world.hpp"
#include <string_view>

constexpr double cellCapacityKg = 300, exhaustSpeed = 100000; // m/s

struct ShipClass {
    std::string_view model;
    double referenceKg, loadedWithoutFuelKg;
    double mainN, reverseN, liftN, jetN;
    double angularAccel;
    double gearHalfWidth, gearHalfLength; // metres from the ship centre
    PortSize port{freightPort};
    bool operator==(const ShipClass &) const = default;
};

// The same multi-planet freighter operates on both worlds.
constexpr ShipClass freighter{"MF-10", 10000, 9946, 539550, 122625, 122625, 9810, 7.2 * rad, 4.34, 1.7};
