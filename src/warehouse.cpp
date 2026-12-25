#include "warehouse.hpp"
#include <algorithm>

static Vec facing(double angle) {
    return {std::sin(angle), 0, -std::cos(angle)};
}
static Vec tines(const Lift &lift) {
    return lift.truck.position + facing(lift.truck.heading) * forkReach;
}

static bool aligned(const Lift &lift, const Pallet &p) {
    Vec offset = p.position - tines(lift);
    Vec f = facing(lift.truck.heading);
    return std::abs(dot(offset, f)) < .35 && std::abs(dot(offset, cross(f, up))) < .24 &&
           std::abs(std::sin(lift.truck.heading - p.angle)) < .19;
}

static double halfDepth(const Pallet &p) {
    return .73 * std::abs(std::cos(p.angle)) + 1.02 * std::abs(std::sin(p.angle));
}

bool palletOutside(const Pallet &p) {
    return p.position.z - halfDepth(p) > hatch + .1;
}

bool bridgeClear(const Warehouse &w, Depot site) {
    const auto &lift = w.lifts[site];
    Vec f = facing(lift.truck.heading);
    Vec tip = tines(lift) + f * 1.1;
    for (const auto &p : w.pallets)
        if (p.site == site && p.support != Support::Ship && p.position.z - halfDepth(p) <= bridgeThreshold)
            return false;
    return lift.truck.position.z - 1.45 > bridgeThreshold && tip.z - .7 * std::abs(f.x) > bridgeThreshold;
}

static bool inHold(const Pallet &p) {
    return p.position.z + halfDepth(p) < hatch && std::abs(p.position.x) < .8 &&
           std::abs(std::sin(p.angle)) < .23;
}

static bool overPallet(const Lift &lift, const Pallet &p) {
    Vec offset = p.position - tines(lift), f = facing(lift.truck.heading);
    return std::abs(dot(offset, f)) < 1.7 && std::abs(dot(offset, cross(f, up))) < 1.5;
}

static bool overDeck(const Lift &lift) {
    return tines(lift).z - std::abs(std::cos(lift.truck.heading)) < hatch;
}

bool onDeck(const Warehouse &w) {
    return std::any_of(w.pallets.begin(), w.pallets.end(), [](auto &p) { return p.support == Support::Ship; });
}

double deckKg(const Warehouse &w) {
    double mass = 0;
    for (const auto &p : w.pallets)
        if (p.support == Support::Ship) mass += grossKg(p);
    return mass;
}

void shock(Pallet &p, double speed) {
    if (p.tag && p.tag->kind == Freight::Gas && speed > 1.25) p.leaking = true;
}

bool carrying(const Warehouse &w, Depot site) {
    for (const auto &p : w.pallets)
        if (p.site == site && p.support == Support::Forks) return true;
    return false;
}

LoadStatus loadStatus(const Warehouse &w, Depot site) {
    const auto &lift = w.lifts[site];
    for (const auto &p : w.pallets)
        if (p.support == Support::Forks && p.site == site)
            return inHold(p) ? LoadStatus::AtHatch : LoadStatus::Carrying;
    if (onDeck(w)) return LoadStatus::OnDeck;
    for (const auto &p : w.pallets)
        if (p.site == site && aligned(lift, p) && lift.lift <= slot) return LoadStatus::Aligned;
    return LoadStatus::Waiting;
}

static bool entersWall(Vec p, double margin) {
    if (hitsCounter(p, margin)) return true;
    if (p.z - margin < bridgeThreshold && std::abs(p.x) + margin > freightPort.width / 2) return true;
    return std::abs(p.x) + margin > 9.5 || p.z + margin > 15;
}

static bool blocked(const Warehouse &w, Depot site, const Pallet *carried, int &hit) {
    const auto &lift = w.lifts[site];
    Vec fork = tines(lift), tip = fork + facing(lift.truck.heading);
    if (entersWall(lift.truck.position, 1.45) || entersWall(tip, .7) || lift.truck.position.z < hatch + 1.06)
        return true;
    if (overDeck(lift) && (lift.lift < deck + .08 || std::abs(tip.x) > 1.5)) return true;
    for (int i = 0; i < int(w.pallets.size()); ++i) {
        const auto &p = w.pallets[i];
        if (!present(p, site)) continue;
        if (p.support == Support::Forks) {
            if (entersWall(p.position, 1.2)) return true;
            if (p.position.z - halfDepth(p) < hatch) {
                double width = 1.02 * std::abs(std::cos(p.angle)) + .73 * std::abs(std::sin(p.angle));
                if (p.position.y < deck || std::abs(p.position.x) + width > 1.94) return true;
            }
        } else {
            Vec delta = p.position - lift.truck.position;
            if (std::hypot(delta.x, delta.z) < 1.94 ||
                (overPallet(lift, p) && lift.lift > p.position.y + slot && lift.lift < p.position.y + 1.66)) {
                hit = i;
                return true;
            }
            // Keep the lifted skid clear of other loads, even with the tines above them.
            if (carried && std::hypot(carried->position.x - p.position.x,
                                      carried->position.z - p.position.z) < 2.1) {
                hit = i;
                return true;
            }
        }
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

Warehouse drive(Warehouse w, Depot site, bool secured, double pedal, double steer, double lever,
                bool brake, double gravity, double seconds) {
    auto &lift = w.lifts[site];
    double payloadKg = 0;
    for (const auto &p : w.pallets)
        if (p.site == site && p.support == Support::Forks) payloadKg = grossKg(p);
    bool loaded = payloadKg > 0;
    const Vehicle previousTruck = lift.truck;
    Warehouse next = w;
    auto &truck = next.lifts[site].truck;
    truck = roll(previousTruck, forklift, forklift.massKg + payloadKg, gravity,
                 loaded ? 1.8 : 2.8, pedal, steer, brake, seconds);
    Pallet *carried = nullptr;
    for (auto &p : next.pallets) {
        if (p.site != site || p.support != Support::Forks) continue;
        double angle = truck.heading - previousTruck.heading;
        p.position = truck.position + turn(up * (-angle)).apply(p.position - previousTruck.position);
        p.angle += angle;
        carried = &p;
    }
    int hit = -1;
    if (!blocked(next, site, carried, hit))
        w = next;
    else {
        const double speed = std::abs(previousTruck.speed);
        if (hit >= 0) shock(w.pallets[hit], speed);
        for (auto &p : w.pallets)
            if (p.site == site && p.support == Support::Forks) shock(p, speed);
        lift.truck.speed = lift.truck.torque = 0;
        lift.truck.steering = truck.steering;
        lift.truck.braking = truck.braking;
        for (int i = 0; i < 4; ++i) lift.truck.wheels[i].angle = truck.wheels[i].angle;
    }

    // A loaded carriage rises more slowly. Closing the valve takes a few cm.
    double rate = lever > 0 ? .70 / (1 + (.70 / .55 - 1) * payloadKg / palletKg)
                            : (loaded ? .64 : .59);
    double response = lever == 0 ? .062 : (loaded && lever > 0 ? .16 : .105);
    double previous = lift.liftSpeed;
    lift.liftSpeed += (lever * rate - previous) * (1 - std::exp(-seconds / response));
    if (lever == 0 && std::abs(lift.liftSpeed) < .001) lift.liftSpeed = 0;
    double travelTo = lift.lift + .5 * (previous + lift.liftSpeed) * seconds;
    double height = std::clamp(travelTo, .09, 2.25);
    if (overDeck(lift)) height = std::max(height, deck + .08);
    Payload payload{};
    for (auto &p : w.pallets) {
        if (!present(p, site)) continue;
        if (!loaded && overPallet(lift, p)) {
            const double pocket = p.position.y + slot;
            if (lift.lift >= p.position.y + 1.66) height = std::max(height, p.position.y + 1.66);
            if (height > pocket && lift.lift <= pocket) {
                if (aligned(lift, p) && !(p.support == Support::Ship && secured)) {
                    p.support = Support::Forks;
                    p.site = site;
                    loaded = true;
                } else height = pocket;
            }
        }
        if (p.support != Support::Forks) continue;
        if (p.position.z - halfDepth(p) < hatch && !inHold(p)) height = std::max(height, deck + slot);
        const double surface = inHold(p) ? deck : 0;
        p.position.y = std::max(surface, height - slot);
        if (height <= surface + slot) p.support = inHold(p) ? Support::Ship : Support::Floor;
        else payload = {grossKg(p), p.position.y + .8, dot(p.position - lift.truck.position, facing(lift.truck.heading))};
    }
    if (height != travelTo) lift.liftSpeed = 0;
    lift.lift = height;
    std::array<double, 4> ground;
    Rotation yaw = turn(up * -lift.truck.heading);
    for (int i = 0; i < 4; ++i)
        ground[i] = floorHeight(lift.truck.position.z + yaw.apply(wheelCentre(forklift, i)).z);
    lift.truck = suspend(lift.truck, previousTruck, forklift, payload, gravity, ground, seconds);
    return w;
}
