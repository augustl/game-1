#pragma once
#include "math.hpp"
#include <array>

// Ground coordinates use metres. Local -Z is forward and +X is right.
// Wheels are front left, front right, rear left, rear right.
struct VehicleSpec {
    double massKg, centreHeight;
    double wheelbase, track, radius, steeringLock, steeringRate;
    bool rearSteer;
    double motorTorque, regenTorque, brakeTorque; // Total at the wheels, Nm
    double motorResponse, grip;
    double reverseTorque{}; // Optional negative wheel torque limit for the inverter.
    double spring, damping, travel; // N/m, Ns/m and metres per corner
};

struct Payload {
    double massKg{}, height{}, ahead{}; // Position relative to the axle midpoint
};

struct Wheel {
    double angle{}, spin{}; // Steering and rotation in radians
    double ground{}, rise{}, rate{}; // Contact height and sprung motion from unloaded rest
    bool operator==(const Wheel &) const = default;
};

struct Vehicle {
    Vec position{};
    double heading{}, speed{}, steering{}, torque{};
    bool braking{};
    std::array<Wheel, 4> wheels{};
    bool operator==(const Vehicle &) const = default;
};

struct Ride {
    double heave{};
    Rotation tilt{};
    bool operator==(const Ride &) const = default;
};

Vec wheelCentre(const VehicleSpec &spec, int index);
Vehicle roll(Vehicle v, const VehicleSpec &spec, double mass, double gravity, double speedLimit,
             double pedal, double steer, bool brake, double seconds);
Vehicle suspend(Vehicle v, const Vehicle &previous, const VehicleSpec &spec, Payload load,
                double gravity, const std::array<double, 4> &ground, double seconds);
Ride ride(const Vehicle &v, const VehicleSpec &spec);
