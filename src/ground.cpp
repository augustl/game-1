#include "ground.hpp"
#include "freight.hpp"
#include <algorithm>

bool forksClear(const Lift &w) {
    Vec tip = w.truck.position + turn(up * -w.truck.heading).apply(forward * (forkReach + 1.1));
    return tip.z > hatch + .45;
}

bool hatchClear(const Warehouse &w, Depot site) {
    for (const auto &p : w.pallets)
        if (p.site == site && p.support != Support::Ship && !palletOutside(p)) return false;
    return forksClear(w.lifts[site]);
}

bool onFlightPad(const State &s) {
    if (s.body == practice) return true;
    Vec at = unit(s.position);
    return surfaceDistance(moon, at, up) <= padRadius || surfaceDistance(moon, at, padNormal(NorthRidge)) <= padRadius;
}

Approach approach(const State &s) {
    if (s.body == practice) return {};
    const Depot site = nearestDepot(s.position);
    const Rotation frame = terminalFrame(site);
    Vec nose = s.attitude.apply(forward);
    Vec sill = terminalPoint(s.position - nose * tailArm, site);
    double gap = dockStop - sill.z;
    double yaw = std::atan2(dot(nose, frame.apply(right)), dot(nose, frame.apply(forward)));
    bool contact = s.phase == Phase::Parked && s.ship.type.port == freightPort &&
                   std::abs(gap) <= contactTravel && std::abs(sill.x) <= lateralTolerance &&
                   std::abs(yaw) <= angleTolerance && std::abs(sill.y - eyeHeight) <= contactTravel;
    return {gap, sill.x, yaw, contact};
}

bool atBerth(const State &s) {
    return approach(s).contact && s.ground.bridges[nearestDepot(s.position)].stroke == bridgeOpen;
}

// Both docks have fixed buffers under the sill. Back up against them to
// make electrical contact. The bellows travel between the buffers.
bool blockedByTerminal(const State &s, Vec position) {
    if (s.body == practice) return false;
    const Depot site = nearestDepot(s.position);
    Vec p = terminalPoint(position, site);
    if (p.z < dockStop - 11 || p.z > 110 || std::abs(p.x) > 27 || p.y > 15 || p.y < -15) return false;
    Rotation frame = terminalFrame(site);
    Vec nose = s.attitude.apply(forward);
    double x = std::abs(dot(nose, frame.apply(right)));
    double z = std::abs(dot(nose, frame.apply(forward)));
    double w = 6.63 * z + 6.1 * x, l = 6.15 * z + 6.63 * x;
    if (p.z - l > 99 || std::abs(p.x) > 16 + w) return false;
    if (p.z + l >= depotFace) return true;
    if (std::abs(p.x) > freightPort.width / 2 + w || p.y > eyeHeight + freightPort.height) return false;
    if (s.phase == Phase::Flying) return p.z + l >= dockStop;
    return p.z + tailArm * z + freightPort.width / 2 * x > dockStop + 1.e-6;
}

static Vec beside(const Lift &w, double side) {
    return w.truck.position + turn(up * -w.truck.heading).apply({side * 1.38,0,.34});
}

static bool canStand(const State &s, Vec p) {
    const auto &g = s.ground;
    const Depot site = nearestDepot(s.position);
    const auto &w = s.bay.lifts[site];
    if (hitsCounter(p, .26)) return false;
    if (std::abs(p.x) > 9.1 || p.z > 18 || p.z < -19.9) return false;
    Vec truck = turn(up * w.truck.heading).apply(p - w.truck.position);
    if (std::abs(truck.x) < 1.14 && truck.z > -3.33 && truck.z < 1.65) return false;
    for (const auto &load : s.bay.pallets) {
        if (!present(load, site)) continue;
        Vec box = turn(up * load.angle).apply(p - load.position);
        if (std::abs(box.x) < 1.26 && std::abs(box.z) < .98) return false;
    }
    bool stair = std::abs(p.x - stairX) <= .38;
    if (p.z < bridgeThreshold + .27 && std::abs(p.x) > freightPort.width / 2 - .27) return false;
    if (p.z > hatch + .3) {
        if (p.z < hatch + swingReach + .25 && std::abs(p.x - stairX) < .87 && g.airstair.travel)
            return stair && g.airstair.travel == doorTime;
        return true;
    }
    if (p.y < .1) return false;
    if (p.z > hatch - .24 && g.airstair.travel != doorTime) return false;
    if (p.z > hatch - 6.66)
        return stair || (std::abs(p.x + stairX) <= .38 && p.z < hatch - .49);
    // Cross behind the seat, then enter the narrower flight deck.
    if (p.z < pilotSeat.z - .44 || std::abs(p.x) > (p.z < pilotSeat.z + .94 ? 1.12 : 2.43)) return false;
    return p.x < -.92 || p.x > .7 || p.z > pilotSeat.z + .68;
}

static void changeSeat(State &s, Place place, Vec feet, double heading) {
    // The operator can take one carton or cartridge into the cab.
    const double carriedKg = s.bay.carried >= 0 ? 2. : s.bay.carriedCell.value_or(0.);
    if (place == Place::Pilot) s.ship.massKg += carriedKg;
    if (s.ground.place == Place::Pilot) s.ship.massKg -= carriedKg;
    auto &move = s.player.move;
    const bool leaving = place == Place::Foot;
    const Place seat = leaving ? (driving(s) ? Place::Forklift : Place::Pilot) : place;
    Look next{heading};
    if (move.remaining && move.seat == seat) {
        // A second press retraces the part of the move already completed.
        move.remaining = seatTicks - move.remaining;
        next = leaving ? move.standing : move.seated;
        if (leaving && canStand(s, move.feet)) feet = move.feet;
        if (!leaving) {
            move.standing = s.cabLook;
            move.feet = s.ground.feet;
        }
    } else {
        move = {seat, leaving ? feet : s.ground.feet, leaving ? next : s.cabLook,
                leaving ? s.cabLook : next, seatTicks};
    }
    s.player.grip = 0;
    s.ground.place = place;
    s.ground.feet = feet;
    s.cabLook = next;
    s.orbit = {};
    s.rider = {};
    s.stickX = s.stickY = 0;
}

void walk(State &s, const Controls &c) {
    if (s.phone.held && !scanning(s.phone)) return;
    auto &g = s.ground;
    const auto &w = s.bay.lifts[nearestDepot(s.position)];
    if (driving(s)) {
        if (s.phone.held || !c.seat || std::abs(w.truck.speed) > .02 || std::abs(w.liftSpeed) > .02) return;
        for (double side : {-1., 1.}) {
            Vec feet = beside(w, side);
            if (canStand(s, feet)) {
                changeSeat(s, Place::Foot, feet, w.truck.heading);
                return;
            }
        }
    } else if (g.place == Place::Pilot) {
        if (c.seat && s.phase == Phase::Parked && atBerth(s) && g.parking && !g.engines && !g.gear.speed)
            changeSeat(s, Place::Foot, {-1, deck, pilotSeat.z}, 2.34);
    } else {
        if (c.seat && !s.phone.held) {
            for (double side : {-1., 1.})
                if (length(g.feet - beside(w, side)) < 1.1) {
                    changeSeat(s, Place::Forklift, {}, 0);
                    return;
                }
            if (s.job != Job::Warehouse && length(g.feet - pilotSeat) < 1.36) {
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
    const Depot site = nearestDepot(s.position);
    auto &bridge = g.bridges[site];
    auto hit = [&](Switch sw) { return !s.phone.held && c.clicks[size_t(sw)]; };
    const bool stopped = s.phase == Phase::Parked && !g.gear.speed;
    if (stopped && !g.engines && g.parking) {
        const bool connected = atBerth(s);
        // A weatherproof button requests one direction. Only the overhead toggles.
        auto command = [&](bool &state, Switch rocker, Switch start, Switch stop) {
            if (g.place == Place::Pilot && hit(rocker)) state = !state;
            if (g.place == Place::Foot) {
                if (hit(start)) state = true;
                if (hit(stop)) state = false;
            }
        };
        if (onDeck(s.bay) && (!connected || forksClear(s.bay.lifts[site])))
            command(g.secured, Switch::Restraints, Switch::Lock, Switch::Unlock);
        // SHUT only operates the shutter. The cargo locks have their own switch.
        if (connected && hatchClear(s.bay, site))
            command(g.shutter.open, Switch::Shutter, Switch::OpenHatch, Switch::CloseHatch);
        bool clear = g.place != Place::Foot || std::abs(g.feet.x - stairX) > .87 ||
                     g.feet.z > hatch + swingReach + .25 || g.feet.z < hatch - .45;
        if (g.place == Place::Foot && s.job != Job::Warehouse && clear) {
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
        if (hit(Switch::Dock) && g.parking && stopped && !g.engines && approach(s).contact &&
            !g.shutter.travel && !g.airstair.travel) {
            if (!bridge.stroke) bridge.connecting = true;
            else if (bridge.stroke == bridgeOpen && bridgeClear(s.bay, site))
                bridge.connecting = false;
        }
    }
    // Before a clamp has taken hold the truck can leave the contact shoes.
    if (bridge.connecting && bridge.stroke <= extended && (!g.parking || !approach(s).contact))
        bridge.connecting = false;
    for (auto &b : g.bridges) {
        b.stroke = std::clamp(b.stroke + (b.connecting ? 1 : -1), 0, bridgeOpen);
    }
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
    const bool held = ground.bridges[nearestDepot(s.position)].stroke > extended && approach(s).contact;
    if (held || blockedByTerminal(s, point) || hitsDepot(s.position, point, s.body)) {
        // Even on the buffers the wheels can steer in place.
        next.position = {};
        next.heading = 0;
        for (int i = 0; i < 4; ++i) next.wheels[i].spin = before.wheels[i].spin;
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
