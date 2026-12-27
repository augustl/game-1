#include "warehouse.hpp"
#include <algorithm>

static void chargeTruck(Lift *lift, double seconds) {
    if (lift->charger >= 0) lift->charge = std::min(1., lift->charge + seconds/900.);
    if (lift->booster) {
        double amount = std::min({*lift->booster, seconds/30., (1.-lift->charge)/boostCapacity});
        *lift->booster -= amount;
        lift->charge += amount*boostCapacity;
    }
}

void chargeTrucks(Warehouse *w, double seconds) {
    for (auto &lift : w->lifts) chargeTruck(&lift, seconds);
    for (auto &pool : w->pools) {
        if (pool.benchPack) *pool.benchPack = std::min(1., *pool.benchPack + seconds/60.);
        if (pool.spare) chargeTruck(&*pool.spare, seconds);
    }
}

static Vec facing(double angle) {
    return {std::sin(angle), 0, -std::cos(angle)};
}
static Vec tines(const Lift &lift) {
    return vec_add(lift.truck.position, vec_scale(facing(lift.truck.heading), forkReach));
}

static bool aligned(const Lift &lift, const Pallet &p) {
    Vec offset = vec_sub(p.position, tines(lift));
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
    auto clear = [](const Lift &lift) {
        Vec f = facing(lift.truck.heading);
        Vec tip = vec_add(tines(lift), vec_scale(f, 1.1));
        return lift.truck.position.z - 1.45 > bridgeThreshold && tip.z - .7 * std::abs(f.x) > bridgeThreshold;
    };
    for (const auto &p : w.pallets)
        if (p.site == site && p.support != Support::Ship && p.position.z - halfDepth(p) <= bridgeThreshold)
            return false;
    auto *other = parkedLift(w, site);
    return clear(w.lifts[size_t(site)]) && (!other || clear(*other));
}

static double halfWidth(const Pallet &p) {
    return 1.02 * std::abs(std::cos(p.angle)) + .73 * std::abs(std::sin(p.angle));
}

static bool inHold(const Pallet &p) {
    return std::abs(p.position.z-crateSeat.z) + halfDepth(p) <= matHalfDepth &&
           std::abs(p.position.x) + halfWidth(p) <= matHalfWidth;
}

// Opposed shoes narrow the available rectangle. First the sides contact
// the corners, then tapered end dogs register the flange fore and aft.
static void rollAxis(double *position, double *speed, double centre, double gap, double acceleration, double seconds) {
    *speed = (*speed - acceleration*seconds) / (1 + .65*seconds);
    double next = *position + *speed*seconds;
    *position = std::clamp(next, centre-gap, centre+gap);
    if (next != *position) *speed *= -.12;
}

void rollCargo(Warehouse *w, double stroke, Vec acceleration, double seconds) {
    const double slide = std::min(1.,stroke/.85);
    const double dogs = std::clamp((stroke-.35)/.5,0.,1.);
    const double width = std::lerp(matHalfWidth,1.02,slide);
    const double depth = std::lerp(matHalfDepth,.73,dogs);
    for (auto &p : w->pallets) {
        if (p.support != Support::Ship) continue;
        // A crate can enter either end first. Rotate only as far as the
        // corners touching the jaws require, without turning the label round.
        const double yaw = std::remainder(p.angle,180*rad);
        if (halfDepth(p) > depth || halfWidth(p) > width) {
            const double corner = std::hypot(1.02,.73);
            const double room = std::asin(depth/corner) - std::asin(.73/corner);
            const double side = width >= corner ? room : std::asin(width/corner) - std::asin(1.02/corner);
            const double limit = std::min(side,room);
            p.angle += std::clamp(yaw,-limit,limit)-yaw;
        }
        const double x = std::max(0.,width-halfWidth(p));
        const double z = std::max(0.,depth-halfDepth(p));
        rollAxis(&p.position.x,&p.rollVelocity.x,0,x,acceleration.x,seconds);
        rollAxis(&p.position.z,&p.rollVelocity.z,crateSeat.z,z,acceleration.z,seconds);
        if (slide == 1) p.rollVelocity = {};
    }
}

static bool overPallet(const Lift &lift, const Pallet &p) {
    Vec offset = vec_sub(p.position, tines(lift)), f = facing(lift.truck.heading);
    return std::abs(dot(offset, f)) < 1.7 && std::abs(dot(offset, cross(f, up))) < 1.5;
}

static bool overDeck(const Lift &lift) {
    return tines(lift).z - std::abs(std::cos(lift.truck.heading)) < hatch;
}

bool onDeck(const Warehouse &w) {
    for (const auto &p : w.pallets)
        if (p.support == Support::Ship) return true;
    return false;
}

double deckKg(const Warehouse &w) {
    double mass = 0;
    for (const auto &p : w.pallets)
        if (p.support == Support::Ship) mass += grossKg(p);
    return mass;
}

void shock(Pallet *p, double speed) {
    if (p->tag && p->tag->kind == Freight::Gas && speed > 1.25) p->leaking = true;
}

bool carrying(const Warehouse &w, Depot site) {
    for (const auto &p : w.pallets)
        if (p.site == site && onForks(p, w.lifts[size_t(site)])) return true;
    return false;
}

LoadStatus loadStatus(const Warehouse &w, Depot site) {
    const auto &lift = w.lifts[size_t(site)];
    for (const auto &p : w.pallets)
        if (onForks(p, lift) && p.site == site)
            return inHold(p) ? LoadStatus::AtHatch : LoadStatus::Carrying;
    if (onDeck(w)) return LoadStatus::OnDeck;
    for (const auto &p : w.pallets)
        if (p.site == site && p.support != Support::Forks && aligned(lift, p) &&
            lift.lift >= p.position.y && lift.lift <= p.position.y + slot)
            return LoadStatus::Aligned;
    return LoadStatus::Waiting;
}

static bool entersWall(Vec p, double margin, double end) {
    if (hitsCounter(p, margin)) return true;
    if (p.z - margin < bridgeThreshold && std::abs(p.x) + margin > freightPort.width / 2) return true;
    return std::abs(p.x) + margin > 9.5 || p.z + margin > end;
}

// Project the truck, blades or load onto the two axes of the storage rows.
static bool atRack(Vec centre, double yaw, double width, double depth, bool postsOnly = false) {
    double c = std::abs(std::cos(yaw)), s = std::abs(std::sin(yaw));
    double x = width*c + depth*s, z = depth*c + width*s;
    if (!postsOnly) return underShelf(centre,x,z);
    if (!underShelf(centre,x+.1,z+.1)) return false;
    // A blade can sweep past the end of a beam without hitting the upright.
    for (int i=0; i<=binsPerRow; ++i) {
        if (std::abs(centre.z-uprightZ(i)) >= z+.1) continue;
        Vec post{std::copysign(rowX-.84,centre.x),0,uprightZ(i)};
        Vec delta = rotate(turn(vec_scale(up, yaw)), vec_sub(post, centre));
        if (std::abs(delta.x)<width+.1 && std::abs(delta.z)<depth+.1) return true;
    }
    return false;
}

static bool hitsTruck(const Lift &other, Vec point, double margin) {
    Vec q = rotate(turn(vec_scale(up, other.truck.heading)), vec_sub(point, other.truck.position));
    return std::abs(q.x) < (q.z < -1.1 ? .64 : 1.) + margin &&
           q.z > -3.11-margin && q.z < 1.45+margin;
}

static bool blocked(const Warehouse &w, Depot site, const Pallet *carried, int *hit, bool jawsOut) {
    const auto &lift = w.lifts[size_t(site)];
    Vec fork = tines(lift), tip = vec_add(fork, facing(lift.truck.heading));
    if (auto *other = parkedLift(w, site)) {
        // The counterweight, mast and blades can all hit a parked truck.
        if (hitsTruck(*other, lift.truck.position, 1.17) || hitsTruck(*other, fork, .67) ||
            hitsTruck(*other, tip, .66) || (carried && hitsTruck(*other, carried->position, 1.05)))
            return true;
    }
    const double end = parkedLift(w, site) ? 17.65 : 15.;
    if (entersWall(lift.truck.position, 1.45, end) || entersWall(tip, .7, end) || lift.truck.position.z < hatch + 1.06)
        return true;
    if (overDeck(lift) && (lift.lift < deck + .08 || std::abs(tip.x) > 1.5)) return true;
    const double yaw = lift.truck.heading;
    // The beam crosses the overhead guard. The wider rear counterweight
    // passes below it but must still clear the uprights.
    if (atRack(lift.truck.position,yaw,.86,1.) ||
        atRack(lift.truck.position,yaw,.90,1.41,true)) return true;
    if (atRack(fork,yaw,.56,1.01) && (atRack(fork,yaw,.56,1.01,true) ||
        (lift.lift > shelfBottom && lift.lift < shelfHeight+.08))) return true;
    if (carried && atRack(carried->position,carried->angle,1.02,.73) &&
        (atRack(carried->position,carried->angle,1.02,.73,true) ||
         (carried->position.y < shelfHeight && carried->position.y+palletHeight > shelfBottom))) return true;
    for (int i = 0; i < int(w.pallets.size()); ++i) {
        const auto &p = w.pallets[i];
        if (!present(p, site)) continue;
        if (onForks(p, lift)) {
            if (entersWall(p.position, 1.2, end)) return true;
            if (p.position.z - halfDepth(p) < hatch) {
                if (jawsOut || p.position.y < deck || std::abs(p.position.x) + halfWidth(p) > matHalfWidth ||
                    p.position.z - halfDepth(p) < crateSeat.z - matHalfDepth) return true;
            }
        } else {
            Vec delta = vec_sub(p.position, lift.truck.position);
            if (std::hypot(delta.x, delta.z) < 1.94 ||
                (overPallet(lift, p) && lift.lift > p.position.y + slot && lift.lift < p.position.y + palletHeight)) {
                *hit = i;
                return true;
            }
            // Keep the lifted skid clear of other loads, even with the tines above them.
            if (carried && std::abs(carried->position.y-p.position.y) < palletHeight &&
                std::hypot(carried->position.x - p.position.x, carried->position.z - p.position.z) < 2.1) {
                *hit = i;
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
    Rotation yaw = turn(vec_scale(up, -lift.truck.heading));
    Vec pivot = tip.side ? vec_scale(right, (tip.side * (forklift.track / 2 + .15)))
                         : vec_add(vec_scale(forward, (forklift.wheelbase / 2)), vec_scale(up, forklift.radius));
    Vec axis = tip.side ? vec_scale(forward, tip.side) : vec_scale(right, -1);
    return {vec_add(lift.truck.position, rotate(yaw, pivot)), turn(vec_scale(rotate(yaw, axis), tip.angle))};
}

constexpr double counterweightOffset = .14;

// Use payload mass as a proxy for hydraulic pressure. The controller assumes
// a fully seated pallet. Only the balance model knows the actual load centre.
static VehicleSpec traction(const Lift &lift, double kg, double gravity) {
    auto drive = forklift;
    const double setting = driveSetting(lift);
    drive.motorTorque *= .25 + .15 * setting;
    if (!kg) return drive;
    const double axle = forklift.wheelbase / 2;
    const double margin = forklift.massKg * (axle + counterweightOffset) - kg * (forkReach - axle);
    const double moment = forklift.massKg * forklift.centreHeight + kg * (lift.lift - slot + .8);
    // Backing up and braking forward both unload the rear axle. Keep a
    // minimum output for heavy loads, even when there is no safe margin.
    const double minimum = .07 + .0625 * (setting - 1);
    const double limit = std::max(minimum, gravity * margin / moment) * (forklift.massKg + kg) * forklift.radius;
    drive.reverseTorque = .82 * limit;
    drive.regenTorque = std::min(drive.regenTorque, .76 * limit);
    if (lift.truck.speed > 0) drive.brakeTorque = std::min(drive.brakeTorque, .96 * limit);
    return drive;
}

static double floorContact(double floor, double above, double ahead) {
    double y = above - forklift.radius, x = ahead - forklift.wheelbase / 2;
    return std::atan2(y, x) + std::asin((forklift.radius - floor) / std::hypot(x, y));
}

static bool touchesWall(Lift lift, Payload load, double offset, Rotation yaw, double end, double angle) {
    lift.tip.angle = angle;
    auto pose = liftPose(lift);
    for (double side : {-1., 1.}) {
        Vec mast{side * .74, lift.lift + 2.9, -.96};
        Vec p = transformPoint(pose, vec_add(lift.truck.position, rotate(yaw, mast)));
        if (std::abs(p.x) > 9.5 || p.z > end) return true;
        if (load.massKg) {
            Vec corner{offset + side * 1.02, load.height + .8, -load.ahead - .73};
            p = transformPoint(pose, vec_add(lift.truck.position, rotate(yaw, corner)));
            if (std::abs(p.x) > 9.5 || p.z > end) return true;
        }
    }
    return false;
}

// Compare the overturning moment with the restoring moment at each
// support edge. A brief brake tap need not roll the truck all the way over.
static void balance(Lift *lift, const Vehicle &before, Payload load, double offset,
                    double gravity, double seconds, double end) {
    auto &tip = lift->tip;
    const auto &v = lift->truck;
    const double mass = forklift.massKg + load.massKg;
    const double height = (forklift.massKg * forklift.centreHeight + load.massKg * load.height) / mass;
    // The iron counterweight puts the unloaded centre 14 cm behind the midpoint.
    const double ahead = (load.massKg * load.ahead - forklift.massKg * counterweightOffset) / mass;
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
        double floor = overDeck(*lift) ? deck : 0;
        limit = floorContact(floor, lift->lift - .08, forkReach + 1.01);
        if (load.massKg)
            limit = std::min(limit, floorContact(floor, lift->lift - slot, load.ahead + .73));
    }
    if (limit <= 0) {
        tip = {};
        return;
    }
    // The raised mast or the far edge of the load can reach a side
    // wall before the truck reaches the floor. Check the swept corners.
    Rotation yaw = turn(vec_scale(up, -v.heading));
    double hi = std::min(limit, tip.angle);
    if (touchesWall(*lift, load, offset, yaw, end, hi)) {
        double lo = previousAngle < hi && !touchesWall(*lift, load, offset, yaw, end, previousAngle)
                    ? previousAngle : 0;
        for (int i = 0; i < 12; ++i) {
            double mid = .5 * (lo + hi);
            if (touchesWall(*lift, load, offset, yaw, end, mid)) hi = mid;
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

Warehouse drive(Warehouse w, Depot site, bool jawsOut, double pedal, double steer, double lever,
                bool brake, double gravity, double seconds) {
    auto &lift = w.lifts[size_t(site)];
    if (onSide(lift)) return w;
    double payloadKg = 0;
    for (const auto &p : w.pallets)
        if (p.site == site && onForks(p, lift)) payloadKg = grossKg(p);
    bool loaded = payloadKg > 0;
    const Vehicle previousTruck = lift.truck;
    Warehouse next = w;
    auto &truck = next.lifts[size_t(site)].truck;
    // A raised rear axle cannot steer. A grounded skid drags on the floor.
    if (lift.tip.side && lift.tip.angle > 30 * rad) lever = 0;
    bool dragging = lift.tip.grounded || lift.tip.angle > 30 * rad;
    const auto driveSpec = dragging ? forklift : traction(lift, payloadKg, gravity);
    truck = roll(previousTruck, driveSpec, forklift.massKg + payloadKg, gravity, speedLimit(lift, loaded),
                 dragging ? 0 : pedal, steer, brake || dragging, seconds);
    if (!lift.tip.side && lift.tip.angle > .01) {
        truck.heading = previousTruck.heading;
        truck.position = vec_add(previousTruck.position, vec_scale(facing(truck.heading), (.5 * (truck.speed + previousTruck.speed) * seconds)));
    }
    Pallet *carried = nullptr;
    for (auto &p : next.pallets) {
        if (p.site != site || !onForks(p, lift)) continue;
        double angle = truck.heading - previousTruck.heading;
        p.position = vec_add(truck.position, rotate(turn(vec_scale(up, (-angle))), vec_sub(p.position, previousTruck.position)));
        p.angle += angle;
        carried = &p;
    }
    int hit = -1;
    if (!blocked(next, site, carried, &hit, jawsOut))
        w = next;
    else {
        const double speed = std::abs(previousTruck.speed);
        if (hit >= 0) shock(&w.pallets[hit], speed);
        for (auto &p : w.pallets)
            if (p.site == site && onForks(p, lift)) shock(&p, speed);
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
    if (atRack(tines(lift),lift.truck.heading,.56,1.01)) {
        // Approach either side of the beam. Never snap low forks up through it.
        if (lift.lift < shelfHeight) height = std::min(height,shelfBottom);
        else height = std::max(height,shelfHeight+.08);
    }
    Payload payload{};
    double offset = 0;
    for (auto &p : w.pallets) {
        if (!present(p, site)) continue;
        if (!loaded && p.support != Support::Forks && overPallet(lift, p)) {
            const double pocket = p.position.y + slot;
            if (lift.lift >= p.position.y + palletHeight) height = std::max(height, p.position.y + palletHeight);
            if (height > pocket && lift.lift <= pocket) {
                if (aligned(lift, p) && !(p.support == Support::Ship && jawsOut)) {
                    p.rollVelocity = {};
                    p.support = Support::Forks;
                    p.truckNumber = lift.number;
                    p.site = site;
                    loaded = true;
                } else height = pocket;
            }
        }
        if (!onForks(p, lift)) continue;
        if (p.position.z - halfDepth(p) < hatch && !inHold(p)) height = std::max(height, deck + slot);
        const bool upper = p.position.y >= shelfHeight;
        const bool rack = upper && underShelf(p.position,0,0);
        if (atRack(p.position,p.angle,1.02,.73)) {
            if (!upper) height = std::min(height,shelfBottom-palletHeight+slot);
            else if (!rack) height = std::max(height,shelfHeight+slot+.001);
        }
        const double surface = inHold(p) ? deck : rack ? shelfHeight : 0;
        p.position.y = std::max(surface, height - slot);
        if (height <= surface + slot) p.support = inHold(p) ? Support::Ship : rack ? Support::Rack : Support::Floor;
        else {
            Vec delta = vec_sub(p.position, lift.truck.position);
            Vec ahead = facing(lift.truck.heading);
            payload = {grossKg(p), p.position.y + .8, dot(delta, ahead)};
            offset = dot(delta, cross(ahead, up));
        }
    }
    if (height != travelTo) lift.liftSpeed = 0;
    // About an hour of continuous travel. Lifting also draws from the pack.
    lift.charge = std::max(0.,lift.charge - std::abs(lift.truck.speed)*seconds/10000.
                            - std::max(0.,height-lift.lift)/2400.);
    lift.lift = height;
    std::array<double, 4> ground{};
    Rotation yaw = turn(vec_scale(up, -lift.truck.heading));
    for (int i = 0; i < 4; ++i)
        ground[i] = floorHeight(lift.truck.position.z + rotate(yaw, wheelCentre(forklift, i)).z);
    lift.truck = suspend(lift.truck, previousTruck, forklift, payload, gravity, ground, seconds);
    const Tip previousTip = lift.tip;
    balance(&lift, previousTruck, payload, offset, gravity, seconds, parkedLift(w, site) ? 17.65 : 15.);
    if (lift.tip.grounded && !previousTip.grounded) {
        double strike = std::abs(previousTip.rate) * (lift.tip.side ? 2.7 : forkReach);
        for (auto &p : w.pallets)
            if (p.site == site && onForks(p, lift)) shock(&p, strike);
    }
    if (onSide(lift)) lift.truck.speed = lift.truck.torque = lift.liftSpeed = 0;
    return w;
}
