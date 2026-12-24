#include "warehouse.hpp"
#include <algorithm>

static Vec facing(double angle) {
    return {std::sin(angle), 0, -std::cos(angle)};
}
static Vec tines(const Warehouse &w) {
    return w.truck.position + facing(w.truck.heading) * forkReach;
}

static bool aligned(const Warehouse &w) {
    Vec offset = w.pallet - tines(w);
    Vec f = facing(w.truck.heading);
    return std::abs(dot(offset, f)) < .35 && std::abs(dot(offset, cross(f, up))) < .24 &&
           std::abs(std::sin(w.truck.heading - w.palletAngle)) < .19;
}

// Project the pallet footprint onto the loading lane.
static double halfDepth(const Warehouse &w) {
    return .73 * std::abs(std::cos(w.palletAngle)) + 1.02 * std::abs(std::sin(w.palletAngle));
}

bool palletOutside(const Warehouse &w) {
    return w.pallet.z - halfDepth(w) > hatch + .1;
}

bool bridgeClear(const Warehouse &w) {
    // The whole retracting floor must be empty, including the tips of the forks.
    Vec f = facing(w.truck.heading);
    Vec tip = tines(w) + f * 1.1;
    return w.truck.position.z - 1.45 > bridgeThreshold && tip.z - .7 * std::abs(f.x) > bridgeThreshold &&
           (w.support == Support::Ship || w.pallet.z - halfDepth(w) > bridgeThreshold);
}

static bool inHold(const Warehouse &w) {
    return w.pallet.z + halfDepth(w) < hatch && std::abs(w.pallet.x) < .8 &&
           std::abs(std::sin(w.palletAngle)) < .23;
}

static bool overPallet(const Warehouse &w) {
    Vec offset = w.pallet - tines(w), f = facing(w.truck.heading);
    return std::abs(dot(offset, f)) < 1.7 && std::abs(dot(offset, cross(f, up))) < 1.5;
}

static bool overDeck(const Warehouse &w) {
    return tines(w).z - std::abs(std::cos(w.truck.heading)) < hatch;
}

LoadStatus loadStatus(const Warehouse &w) {
    if (w.support == Support::Ship) return LoadStatus::OnDeck;
    if (w.support == Support::Forks) return inHold(w) ? LoadStatus::AtHatch : LoadStatus::Carrying;
    return aligned(w) && w.lift <= slot ? LoadStatus::Aligned : LoadStatus::Waiting;
}

static bool entersWall(Vec p, double margin) {
    if (p.z - margin < bridgeThreshold && std::abs(p.x) + margin > freightPort.width / 2) return true;
    return std::abs(p.x) + margin > 9.5 || p.z + margin > 15;
}

static bool blocked(const Warehouse &w) {
    Vec fork = tines(w), tip = fork + facing(w.truck.heading);
    if (entersWall(w.truck.position, 1.45) || entersWall(tip, .7) || w.truck.position.z < hatch + 1.06) return true;
    if (overDeck(w) && (w.lift < deck + .08 || std::abs(tip.x) > 1.5)) return true;
    Vec delta = w.pallet - w.truck.position;
    delta.y = 0;
    if (w.support == Support::Forks) {
        if (entersWall(w.pallet, 1.2)) return true;
        if (w.pallet.z - halfDepth(w) < hatch) {
            double width =
                1.02 * std::abs(std::cos(w.palletAngle)) + .73 * std::abs(std::sin(w.palletAngle));
            if (w.pallet.y < deck || std::abs(w.pallet.x) + width > 1.94) return true;
        }
    } else {
        if (length(delta) < 1.94) return true;
        // Low forks can slide into the pallet pockets. Raised forks hit the load.
        if (overPallet(w) && w.lift > w.pallet.y + slot && w.lift < w.pallet.y + 1.66) return true;
    }
    return false;
}

// Narrow expansion strips cross the concrete every four metres. A tyre
// rolls up and down the rounded edge over a longer distance than the strip.
static double floorHeight(double z) {
    double u = std::remainder(z - 7., 4.) / .16;
    constexpr double jointHeight = .004;
    return std::abs(u) < 1 ? .5 * jointHeight * (1 + std::cos(u * std::numbers::pi)) : 0;
}

Warehouse drive(Warehouse w, double pedal, double steer, double lever, bool brake,
                double gravity, double seconds) {
    bool loaded = w.support == Support::Forks;
    const Vehicle previousTruck = w.truck;
    Warehouse next = w;
    next.truck = roll(w.truck, forklift, forklift.massKg + (loaded ? palletKg : 0), gravity,
                      loaded ? 1.8 : 2.8, pedal, steer, brake, seconds);
    double turnAngle = next.truck.heading - w.truck.heading;
    if (loaded) {
        next.pallet = next.truck.position + turn(up * (-turnAngle)).apply(w.pallet - w.truck.position);
        next.palletAngle += turnAngle;
    }
    if (!blocked(next))
        w = next;
    else {
        // A collision stops the wheels. The steering linkage can still move.
        w.truck.speed = w.truck.torque = 0;
        w.truck.steering = next.truck.steering;
        w.truck.braking = next.truck.braking;
        for (int i = 0; i < 4; ++i) w.truck.wheels[i].angle = next.truck.wheels[i].angle;
    }

    // The pump raises a loaded carriage more slowly. On the way down the
    // valve meters the return flow. Closing it arrests travel in a few cm.
    double rate = lever > 0 ? (loaded ? .55 : .70) : (loaded ? .64 : .59);
    double response = lever == 0 ? .062 : (loaded && lever > 0 ? .16 : .105);
    double previous = w.liftSpeed;
    w.liftSpeed += (lever * rate - previous) * (1 - std::exp(-seconds / response));
    if (lever == 0 && std::abs(w.liftSpeed) < .001) w.liftSpeed = 0;
    double travelTo = w.lift + .5 * (previous + w.liftSpeed) * seconds;
    double height = std::clamp(travelTo, .09, 2.25);
    if (overDeck(w)) height = std::max(height, deck + .08);
    if (!loaded && overPallet(w) && w.lift >= w.pallet.y + 1.66)
        height = std::max(height, w.pallet.y + 1.66);
    if (!loaded && height > w.lift && w.lift <= w.pallet.y + slot && height >= w.pallet.y + slot) {
        if (aligned(w) && w.support == Support::Floor) {
            w.support = Support::Forks;
            loaded = true;
        } else if (overPallet(w))
            height = w.pallet.y + slot;
    }
    if (loaded) {
        // The skid must clear the sill until the entire load is on the cargo deck.
        if (w.pallet.z - halfDepth(w) < hatch && !inHold(w)) height = std::max(height, deck + slot);
        const double surface = inHold(w) ? deck : 0;
        w.pallet.y = std::max(surface, height - slot);
        if (height <= surface + slot) w.support = inHold(w) ? Support::Ship : Support::Floor;
    }
    // A stop or an obstruction takes the load. Do not store motion against it.
    if (height != travelTo) w.liftSpeed = 0;
    w.lift = height;

    Payload payload{};
    if (w.support == Support::Forks)
        payload = {palletKg, w.pallet.y + .8, dot(w.pallet - w.truck.position, facing(w.truck.heading))};
    std::array<double, 4> ground;
    Rotation yaw = turn(up * -w.truck.heading);
    for (int i = 0; i < 4; ++i)
        ground[i] = floorHeight(w.truck.position.z + yaw.apply(wheelCentre(forklift, i)).z);
    w.truck = suspend(w.truck, previousTruck, forklift, payload, gravity, ground, seconds);
    return w;
}
