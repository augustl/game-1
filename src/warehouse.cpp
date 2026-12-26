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

LiftPose liftPose(const Lift &lift) {
    const auto &tip = lift.tip;
    if (!tip.angle) return {};
    Rotation yaw = turn(up * -lift.truck.heading);
    Vec pivot = tip.side ? right * (tip.side * (forklift.track / 2 + .15))
                         : forward * (forklift.wheelbase / 2) + up * forklift.radius;
    Vec axis = tip.side ? forward * tip.side : right * -1;
    return {lift.truck.position + yaw.apply(pivot), turn(yaw.apply(axis) * tip.angle)};
}

// Compare the overturning moment with the restoring moment at each
// support edge. A brief brake tap need not roll the truck all the way over.
static void balance(Lift &lift, const Vehicle &before, Payload load, double offset,
                    double gravity, double seconds) {
    auto &tip = lift.tip;
    const auto &v = lift.truck;
    const double mass = forklift.massKg + load.massKg;
    const double height = (forklift.massKg * forklift.centreHeight + load.massKg * load.height) / mass;
    // The iron counterweight puts the unloaded centre 14 cm behind the midpoint.
    const double ahead = (load.massKg * load.ahead - forklift.massKg * .14) / mass;
    const double across = load.massKg * offset / mass;
    const double braking = (before.speed - v.speed) / seconds;
    const double outward = -v.speed * (v.heading - before.heading) / seconds;
    const double front = forklift.wheelbase / 2 - ahead;
    const double half = forklift.track / 2;
    if (!tip.angle) {
        double pitch = braking * height - gravity * front;
        double roll = outward * height + gravity * across;
        if (pitch <= 0 && std::abs(roll) <= gravity * half) return;
        tip.side = std::abs(roll) - gravity * half > pitch ? (roll > 0 ? 1 : -1) : 0;
    }
    const double arm = tip.side ? half - tip.side * across : front;
    const double push = tip.side ? tip.side * outward : braking;
    const double c = std::cos(tip.angle), s = std::sin(tip.angle);
    double moment = push * (height*c + arm*s) - gravity * (arm*c - height*s);
    // Approximate inertia about the edge with a distributed truck body.
    double inertia = .46 + height*height + arm*arm;
    const double previousAngle = tip.angle;
    tip.rate += (moment / inertia - .48 * tip.rate) * seconds;
    tip.angle += tip.rate * seconds;
    if (tip.angle <= 0) {
        tip = {};
        return;
    }

    // The tines or the leading runner catch the floor. Lowering the
    // carriage then puts weight back on the rear wheels.
    double limit = 90 * rad;
    if (!tip.side) {
        double floor = overDeck(lift) ? deck : 0;
        auto contact = [&](double above, double ahead) {
            double y = above - forklift.radius, x = ahead - forklift.wheelbase / 2;
            return std::atan2(y, x) + std::asin((forklift.radius - floor) / std::hypot(x, y));
        };
        limit = contact(lift.lift - .08, forkReach + 1.01);
        if (load.massKg)
            limit = std::min(limit, contact(lift.lift - slot, load.ahead + .73));
    }
    if (limit <= 0) {
        tip = {};
        return;
    }
    // The raised mast or the far edge of the load can reach a side
    // wall before the truck reaches the floor. Check the swept corners.
    Rotation yaw = turn(up * -v.heading);
    auto touchesWall = [&](double angle) {
        Lift trial = lift;
        trial.tip.angle = angle;
        auto pose = liftPose(trial);
        auto outside = [&](Vec point) {
            Vec p = pose.apply(v.position + yaw.apply(point));
            return std::abs(p.x) > 9.5 || p.z > 15;
        };
        for (double side : {-1., 1.}) {
            if (outside({side * .74, lift.lift + 2.9, -.96})) return true;
            if (load.massKg && outside({offset + side * 1.02, load.height + .8, -load.ahead - .73}))
                return true;
        }
        return false;
    };
    if (touchesWall(std::min(limit, tip.angle))) {
        double hi = std::min(limit, tip.angle);
        double lo = previousAngle < hi && !touchesWall(previousAngle) ? previousAngle : 0;
        for (int i = 0; i < 12; ++i) {
            double mid = .5 * (lo + hi);
            if (touchesWall(mid)) hi = mid;
            else lo = mid;
        }
        limit = lo;
    }
    tip.grounded = tip.angle >= limit;
    if (tip.grounded) {
        tip.angle = limit;
        tip.rate = 0;
    }
}

Warehouse drive(Warehouse w, Depot site, bool secured, double pedal, double steer, double lever,
                bool brake, double gravity, double seconds) {
    auto &lift = w.lifts[site];
    if (lift.onSide()) return w;
    double payloadKg = 0;
    for (const auto &p : w.pallets)
        if (p.site == site && p.support == Support::Forks) payloadKg = grossKg(p);
    bool loaded = payloadKg > 0;
    const Vehicle previousTruck = lift.truck;
    Warehouse next = w;
    auto &truck = next.lifts[site].truck;
    // A raised rear axle cannot steer. A grounded skid drags on the floor.
    if (lift.tip.side && lift.tip.angle > 30 * rad) lever = 0;
    bool dragging = lift.tip.grounded || lift.tip.angle > 30 * rad;
    truck = roll(previousTruck, forklift, forklift.massKg + payloadKg, gravity,
                 loaded ? 1.8 : 2.8, dragging ? 0 : pedal, steer, brake || dragging, seconds);
    if (!lift.tip.side && lift.tip.angle > .01) {
        truck.heading = previousTruck.heading;
        truck.position = previousTruck.position + facing(truck.heading) * (.5 * (truck.speed + previousTruck.speed) * seconds);
    }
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
    double offset = 0;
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
        else {
            Vec delta = p.position - lift.truck.position;
            Vec ahead = facing(lift.truck.heading);
            payload = {grossKg(p), p.position.y + .8, dot(delta, ahead)};
            offset = dot(delta, cross(ahead, up));
        }
    }
    if (height != travelTo) lift.liftSpeed = 0;
    lift.lift = height;
    std::array<double, 4> ground;
    Rotation yaw = turn(up * -lift.truck.heading);
    for (int i = 0; i < 4; ++i)
        ground[i] = floorHeight(lift.truck.position.z + yaw.apply(wheelCentre(forklift, i)).z);
    lift.truck = suspend(lift.truck, previousTruck, forklift, payload, gravity, ground, seconds);
    const Tip previousTip = lift.tip;
    balance(lift, previousTruck, payload, offset, gravity, seconds);
    if (lift.tip.grounded && !previousTip.grounded) {
        double strike = std::abs(previousTip.rate) * (lift.tip.side ? 2.7 : forkReach);
        for (auto &p : w.pallets)
            if (p.site == site && p.support == Support::Forks) shock(p, strike);
    }
    if (lift.onSide()) lift.truck.speed = lift.truck.torque = lift.liftSpeed = 0;
    return w;
}
