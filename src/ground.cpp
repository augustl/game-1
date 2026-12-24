#include "ground.hpp"
#include <algorithm>

Rotation terminalFrame(bool ridge) {
    // The receiving bay is east of Pad 02, outside the inbound flight path.
    return ridge ? turn(right * (-routeLength / moon.radius)) * turn(up * (90 * rad))
                 : turn(up * (7.2 * rad));
}

Vec terminalPoint(Vec p, bool ridge) {
    Rotation q = terminalFrame(ridge);
    Vec local = Rotation{q.w, q.v * -1}.apply(p);
    local.y -= moon.radius;
    return local;
}

State opening(Job job) {
    State s = dispatch();
    s.job = job;
    if (job == Job::Warehouse) s.phone.assignment = Assignment::Loading;
    s.cockpit.steering = Steering::Taxi;
    s.position = unit(terminalFrame(false).apply({0, moon.radius, padOffset + berth})) * (moon.radius + eyeHeight);
    s.ship.massKg -= palletKg;
    auto &g = s.ground;
    g.shift = true;
    g.place = Place::Forklift;
    g.secured = g.engines = false;
    g.shutter = {true, doorTime};
    g.parking = true;
    return s;
}

bool forksClear(const Warehouse &w) {
    Vec tip = w.truck.position + turn(up * -w.truck.heading).apply(forward * (forkReach + 1.1));
    return tip.z > hatch + .45;
}

bool hatchClear(const Warehouse &w) {
    return forksClear(w) && (w.support == Support::Ship || palletOutside(w));
}

bool onFlightPad(const State &s) {
    if (s.job == Job::Practice) return true;
    Vec at = unit(s.position);
    return surfaceDistance(moon, at, up) <= padRadius || surfaceDistance(moon, at, destination()) <= padRadius;
}

bool atBerth(const State &s) {
    if (s.job == Job::Practice) return false;
    Vec p = terminalPoint(s.position, false);
    return std::abs(p.x) < .25 && std::abs(p.z - padOffset - berth) < .25 &&
           dot(s.attitude.apply(forward), terminalFrame(false).apply(forward)) > .999;
}

static bool ridgeSide(const State &s) { return s.position.z < -.5 * routeLength; }

bool inTerminal(const State &s) {
    if (s.job == Job::Practice) return false;
    Vec p = terminalPoint(s.position, ridgeSide(s));
    return std::abs(p.x) < 16 && p.z > outerGate && p.z < 99 && p.y < 12;
}

// Expand the walls by the vehicle's projected half extents, including the nozzles.
bool blockedByTerminal(const State &s, Vec position) {
    if (s.job == Job::Practice) return false;
    bool ridge = ridgeSide(s);
    Vec p = terminalPoint(position, ridge);
    if (p.z < outerGate - 10 || p.z > 109 || std::abs(p.x) > 26 || p.y > 15) return false;
    Vec nose = s.attitude.apply(forward);
    double x = std::abs(dot(nose, terminalFrame(ridge).apply(right)));
    double z = std::abs(dot(nose, terminalFrame(ridge).apply(forward)));
    double w = 6.63 * z + 6.1 * x, l = 6.15 * z + 6.63 * x;
    if (p.z + l < outerGate || p.z - l > 99 || std::abs(p.x) > 16 + w) return false;
    if (s.phase == Phase::Flying || p.y > 8) return true;
    if (p.z + l > 99 || std::abs(p.x) + w > (p.z - l < innerGate ? 9.5 : 9.6)) return true;
    int stroke = s.ground.locks[ridge].stroke;
    return (std::abs(p.z - innerGate) <= l && stroke != 0) ||
           (std::abs(p.z - outerGate) <= l && stroke != 1200);
}

static Vec beside(const Warehouse &w, double side) {
    return w.truck.position + turn(up * -w.truck.heading).apply({side * 1.38,0,.34});
}

static bool canStand(const State &s, Vec p) {
    const auto &g = s.ground;
    const auto &w = s.bay;
    if (std::abs(p.x) > 9.1 || p.z > 18 || p.z < -19.9) return false;
    Vec truck = turn(up * w.truck.heading).apply(p - w.truck.position);
    if (std::abs(truck.x) < 1.14 && truck.z > -3.33 && truck.z < 1.65) return false;
    Vec box = turn(up * w.palletAngle).apply(p - w.pallet);
    if (std::abs(box.x) < 1.26 && std::abs(box.z) < .98) return false;
    if (std::abs(std::abs(p.x) - 7.) < .4 && std::abs(p.z + 6.6) < .4) return false;
    bool stair = std::abs(p.x - stairX) <= .38;
    if (p.y < .1 && p.z < hatch - 11.35) return true;
    if (p.z > hatch + .3) {
        if (p.z < hatch + swingReach + .25 && std::abs(p.x - stairX) < .87 && g.airstair.travel)
            return stair && g.airstair.travel == doorTime;
        return true;
    }
    if (std::abs(p.x) > 6.95) return p.y < .1;
    if (p.y < .1) return false;
    if (p.z > hatch - .24 && g.airstair.travel != doorTime) return false;
    if (p.z > hatch - 6.66)
        return stair || (std::abs(p.x + stairX) <= .38 && p.z < hatch - .49);
    // Cross behind the seat, then enter the narrower flight deck.
    if (p.z < pilotSeat.z - .44 || std::abs(p.x) > (p.z < pilotSeat.z + .94 ? 1.12 : 2.43)) return false;
    return p.x < -.92 || p.x > .7 || p.z > pilotSeat.z + .68;
}

static void changeSeat(State &s, Place place, Vec feet, double heading) {
    s.ground.place = place;
    s.ground.feet = feet;
    s.cabLook = {heading};
    s.orbit = {};
    s.rider = {};
    s.stickX = s.stickY = 0;
}

void walk(State &s, const Controls &c) {
    if (s.phone.held) return;
    auto &g = s.ground;
    auto &w = s.bay;
    if (driving(s)) {
        if (!c.seat || std::abs(w.truck.speed) > .02 || std::abs(w.liftSpeed) > .02) return;
        for (double side : {-1., 1.}) {
            Vec feet = beside(w, side);
            if (canStand(s, feet)) {
                changeSeat(s, Place::Foot, feet, w.truck.heading);
                return;
            }
        }
    } else if (g.place == Place::Pilot) {
        if (c.seat && s.phase == Phase::Parked && g.shift && atBerth(s) && g.parking && !g.engines && !g.gear.speed)
            changeSeat(s, Place::Foot, {-1, deck, pilotSeat.z}, 2.34);
    } else {
        if (c.seat) {
            for (double side : {-1., 1.})
                if (length(g.feet - beside(w, side)) < 1.1) {
                    changeSeat(s, Place::Forklift, {}, 0);
                    return;
                }
            if (s.job == Job::Dispatch && length(g.feet - pilotSeat) < 1.36) {
                changeSeat(s, Place::Pilot, {}, 0);
                return;
            }
        }
        Vec motion{c.thrustAxes.x, 0, c.thrustAxes.z};
        Vec d = turn(up * -s.cabLook.x).apply(motion) * (dt * (c.fine ? 1.1 : 2.25) / std::max(1.,length(motion)));
        // Slide along obstacles and follow the treads. No automatic boarding.
        for (Vec step : {right * d.x, forward * -d.z}) {
            Vec p = g.feet + step;
            if (!canStand(s, p)) continue;
            if ((std::abs(p.x - stairX) < .4 && p.z > hatch && g.airstair.travel == doorTime) || g.feet.y > 0)
                p.y = deck * std::clamp(std::ceil((hatch + stepRun - p.z) * 6 / stepRun), 0., 6.) / 6.;
            g.feet = p;
        }
    }
}

void groundControls(State &s, const Controls &c) {
    auto &g = s.ground;
    bool ridge = ridgeSide(s);
    Vec p = terminalPoint(s.position, ridge);
    auto &lock = g.locks[ridge];
    auto hit = [&](Switch sw) { return !s.phone.held && c.clicks[size_t(sw)]; };
    const bool stopped = s.phase == Phase::Parked && !g.gear.speed;
    if (g.shift && stopped && !g.engines && g.parking) {
        // The forklift and any pallet left on it stay at Central.
        const bool docked = atBerth(s);
        // A weatherproof button requests one direction. Only the overhead toggles.
        auto command = [&](bool &state, Switch rocker, Switch start, Switch stop) {
            if (g.place == Place::Pilot && hit(rocker)) state = !state;
            if (g.place == Place::Foot) {
                if (hit(start)) state = true;
                if (hit(stop)) state = false;
            }
        };
        if (s.bay.support == Support::Ship && (!docked || forksClear(s.bay)))
            command(g.secured, Switch::Restraints, Switch::Lock, Switch::Unlock);
        // SHUT only operates the shutter. The cargo locks have their own switch.
        if (!docked || hatchClear(s.bay))
            command(g.shutter.open, Switch::Shutter, Switch::OpenHatch, Switch::CloseHatch);
        bool clear = g.place != Place::Foot || std::abs(g.feet.x - stairX) > .87 ||
                     g.feet.z > hatch + swingReach + .25 || g.feet.z < hatch - .45;
        if (g.place == Place::Foot && s.job == Job::Dispatch && clear) {
            if (hit(Switch::OpenStair)) g.airstair.open = true;
            if (hit(Switch::CloseStair)) g.airstair.open = false;
        }
    }
    for (auto a : {&g.shutter, &g.airstair})
        a->travel = std::clamp(a->travel + (a->open ? 1 : -1), 0, doorTime);
    if (!inBay(s) && s.phase == Phase::Parked) {
        if (hit(Switch::Parking)) g.parking = !g.parking;
        if (hit(Switch::Engines) && stopped && (g.engines || onFlightPad(s)))
            g.engines = !g.engines;
        if (hit(Switch::Cycle) && g.parking && stopped && !g.engines && s.job != Job::Practice &&
            std::abs(p.x) < 3 && (lock.stroke == 0 || lock.stroke == 1200)) {
            bool call = lock.stroke == 0 ? (p.z < outerGate - 7 && p.z > -26) : p.z > innerGate + 7;
            if (insideAirlock(p) || call) lock.outbound = !lock.outbound;
        }
    }
    lock.stroke = std::clamp(lock.stroke + (lock.outbound ? 1 : -1), 0, 1200);
}

void taxi(State &s, Vec applied) {
    auto &ground = s.ground;
    auto &gear = ground.gear;
    double speed = gear.speed;
    Vec normal = unit(s.position);
    Vec across = unit(cross(s.attitude.apply(forward), normal));
    Vec ahead = cross(normal, across);
    const double weight = std::max(0., -dot(applied + gravity(s.position, s.body), normal));
    Vehicle before = gear;
    before.position = {};
    before.heading = 0;
    Vehicle next = roll(before, undercarriage, s.ship.massKg, weight, 20 / 3.6,
                        -ground.taxiStick.y, ground.taxiStick.x,
                        ground.parking || ground.serviceBrake, dt);
    Vec point = s.position + across * next.position.x - ahead * next.position.z;
    point = unit(point) * (s.body.radius + eyeHeight + groundHeight(point, s.body));
    if (blockedByTerminal(s, point) || hitsDepot(s.position, point, s.body)) {
        next = before;
        next.speed = next.torque = 0;
        next.braking = true;
    } else {
        // The two skid shoes at the end of the stair rub on the ground.
        if (ground.airstair.travel == doorTime) {
            Vec tip{stairX, 0, tailArm + stepRun};
            Vec travel = next.position + (turn(up * -next.heading).apply(tip) - tip);
            ground.stairDragMetres += length(travel);
        }
        s.position = point;
        s.attitude = turn(normal * -next.heading) * s.attitude;
    }
    gear = suspend(next, before, undercarriage, {}, weight, {}, dt);
    gear.position = {};
    gear.heading = 0;
    s.velocity = (ahead * std::cos(next.heading) + across * std::sin(next.heading)) * gear.speed;
    s.load = std::hypot(weight, (gear.speed - speed) / dt) / g;
}
