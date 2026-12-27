#include "central.hpp"
#include "ground.hpp"
#include "freight.hpp"
#include <algorithm>
#include <utility>

bool forksClear(const Lift &w) {
    Vec tip = vec_add(w.truck.position, rotate(turn(vec_scale(up, -w.truck.heading)), vec_scale(forward, (forkReach + 1.1))));
    return tip.z > hatch + .45;
}

static bool allForksClear(const Warehouse &w, Depot site) {
    auto *other = parkedLift(w, site);
    return forksClear(w.lifts[size_t(site)]) && (!other || forksClear(*other));
}

bool hatchClear(const Warehouse &w, Depot site) {
    for (const auto &p : w.pallets)
        if (p.site == site && p.support != Support::Ship && !palletOutside(p)) return false;
    return allForksClear(w, site);
}

bool onFlightPad(const State &s) {
    if (s.body == practice) return true;
    Vec at = unit(s.position);
    return surfaceDistance(moon, at, up) <= padRadius || surfaceDistance(moon, at, padNormal(Depot::NorthRidge)) <= padRadius;
}

Approach approach(const State &s) {
    if (s.body != moon) return {};
    const Depot site = nearestDepot(s.position);
    const Rotation frame = terminalFrame(site);
    Vec nose = rotate(s.attitude, forward);
    Vec sill = terminalPoint(vec_sub(s.position, vec_scale(nose, tailArm)), site);
    double gap = dockStop - sill.z;
    double yaw = std::atan2(dot(nose, rotate(frame, right)), dot(nose, rotate(frame, forward)));
    bool contact = s.phase == Phase::Parked && s.ship.type.port == freightPort &&
                   std::abs(gap) <= contactTravel && std::abs(sill.x) <= lateralTolerance &&
                   std::abs(yaw) <= angleTolerance && std::abs(sill.y - eyeHeight) <= heightTolerance;
    return {gap, sill.x, yaw, contact};
}

bool atBerth(const State &s) {
    return approach(s).contact && s.ground.bridges[size_t(nearestDepot(s.position))].stroke == bridgeOpen;
}

// Both docks have fixed buffers behind the sprung data connector.
bool blockedByTerminal(const State &s, Vec position) {
    if (s.body == practice) return false;
    const Depot site = nearestDepot(s.position);
    Vec p = terminalPoint(position, site);
    if (p.z < dockStop - 11 || p.z > terminalEnd + 11 || std::abs(p.x) > 27 || p.y > 15 || p.y < -15) return false;
    Rotation frame = terminalFrame(site);
    Vec nose = rotate(s.attitude, forward);
    double x = std::abs(dot(nose, rotate(frame, right)));
    double z = std::abs(dot(nose, rotate(frame, forward)));
    double w = 6.63 * z + 6.1 * x, l = 6.15 * z + 6.63 * x;
    if (p.z - l > terminalEnd || std::abs(p.x) > 16 + w) return false;
    if (p.z + l >= depotFace) return true;
    if (std::abs(p.x) > freightPort.width / 2 + w || p.y > eyeHeight + freightPort.height) return false;
    if (s.phase == Phase::Flying) return p.z + l >= dockStop;
    return p.z + tailArm * z + freightPort.width / 2 * x > dockStop + 1.e-6;
}

static Vec beside(const Lift &w, double side) {
    return vec_add(w.truck.position, rotate(turn(vec_scale(up, -w.truck.heading)), {side * 1.38,0,.34}));
}

static bool canStand(const State &s, Vec p) {
    if (s.district.active) return concourseClear(p, s.district);
    const auto &g = s.ground;
    const Depot site = nearestDepot(s.position);
    const auto &w = s.bay.lifts[size_t(site)];
    if (g.feet.z < hatch && p.z >= hatch && !atBerth(s)) return false;
    if (hitsCounter(p, .26) || underShelf(p,walkerRadius,walkerRadius)) return false;
    if (std::abs(p.x) > 9.1 || p.z > warehouseEnd - walkerRadius || p.z < -19.9) return false;
    if (parkedLift(s.bay, site)) {
        for (int i : {0,1}) {
            Vec d = vec_sub(p, chargingPost(i));
            if (std::abs(d.x)<.61 && std::abs(d.z)<.67) return false;
        }
        if (p.x > 5.32 && p.z > 19.12) return false; // Service bench.
    }
    for (auto *lift : {&w, parkedLift(s.bay, site)}) {
        if (!lift) continue;
        Vec truck = rotate(turn(vec_scale(up, lift->truck.heading)), vec_sub(p, lift->truck.position));
        if (truck.z <= -3.33 || truck.z >= 1.65) continue;
        double reach = (truck.z < -.7 ? lift->lift + 2.92 : 2.8) * std::sin(lift->tip.angle);
        if (std::abs(truck.x) < 1.14 || (truck.x * lift->tip.side > 0 && truck.x * lift->tip.side < 1.14 + reach))
            return false;
    }
    for (const auto &load : s.bay.pallets) {
        if (!present(load, site)) continue;
        Vec centre = load.support == Support::Forks ? transformPoint(liftPose(palletCarrier(s.bay, load)), vec_add(load.position, vec_scale(up, .8))) : load.position;
        Vec box = rotate(turn(vec_scale(up, load.angle)), vec_sub(p, centre));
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

static void changeSeat(State *s, Place place, Vec feet, double heading) {
    auto &move = s->player.move;
    const bool leaving = place == Place::Foot;
    const Place seat = leaving ? (driving(*s) ? Place::Forklift : Place::Pilot) : place;
    Look next{heading};
    if (move.remaining && move.seat == seat) {
        // A second press retraces the part of the move already completed.
        move.remaining = seatTicks - move.remaining;
        next = leaving ? move.standing : move.seated;
        if (leaving && canStand(*s, move.feet)) feet = move.feet;
        if (!leaving) {
            move.standing = s->cabLook;
            move.feet = s->ground.feet;
        }
    } else {
        move = {seat, leaving ? feet : s->ground.feet, leaving ? next : s->cabLook,
                leaving ? s->cabLook : next, seatTicks};
    }
    s->ground.place = place;
    s->ground.feet = feet;
    s->cabLook = next;
    s->orbit = {};
    s->rider = {};
    s->stickX = s->stickY = 0;
}

// Both the F prompt and the seat transition use this physical reach test.
std::optional<SeatChange> seatChange(const State &s) {
    if (s.district.active || s.phase == Phase::Crashed || s.pilot.unconsciousTicks) return {};
    if (s.ground.place == Place::Pilot)
        return SeatChange{Place::Foot, {-1, deck, pilotSeat.z}, -2.34};
    const Depot site = nearestDepot(s.position);
    const auto &w = s.bay.lifts[size_t(site)];
    if (driving(s)) {
        if (s.phone.held || std::abs(w.truck.speed) > .02 || std::abs(w.liftSpeed) > .02) return {};
        for (double side : {-1., 1.}) {
            Vec feet = beside(w,side);
            if (canStand(s,feet)) return SeatChange{Place::Foot, feet, w.truck.heading};
        }
        return {};
    }
    if (!s.phone.held) {
        const Lift *nearest = nullptr;
        double reach = 1.1;
        for (const Lift *lift : {&w, parkedLift(s.bay,site)}) {
            if (!lift) continue;
            for (double side : {-1., 1.}) {
                double distance = length(vec_sub(s.ground.feet, beside(*lift,side)));
                if (distance >= reach) continue;
                nearest = lift;
                reach = distance;
            }
        }
        if (nearest) return SeatChange{Place::Forklift, {}, 0, nearest != &w};
    }
    if (length(vec_sub(s.ground.feet, pilotSeat)) < 1.36) return SeatChange{Place::Pilot};
    return {};
}

void walk(State *s, const Controls &c) {
    auto &g = s->ground;
    if (c.seat) {
        if (auto move = seatChange(*s)) {
            const auto index = size_t(nearestDepot(s->position));
            auto &w = s->bay.lifts[index];
            if (driving(*s)) {
                // The seat switch brakes the unoccupied truck.
                w.truck.speed = w.truck.torque = w.liftSpeed = 0;
                w.creep = false;
            }
            if (move->spare) std::swap(w, *s->bay.pools[index].spare);
            changeSeat(s,move->destination,move->feet,move->heading);
            return;
        }
    }
    if (g.place != Place::Foot) return;
    Vec motion{c.thrustAxes.x, 0, c.thrustAxes.z};
    Vec d = vec_scale(rotate(turn(vec_scale(up, -s->cabLook.x)), motion), (dt * (c.fine ? 1.1 : 2.25) / std::max(1.,length(motion))));
    // Slide along obstacles and follow the treads. No automatic boarding.
    for (Vec step : {vec_scale(right, d.x), vec_scale(forward, -d.z)}) {
        Vec p = vec_add(g.feet, step);
        if (!canStand(*s, p)) continue;
        if ((std::abs(p.x - stairX) < .4 && p.z > hatch && g.airstair.travel == doorTime) || g.feet.y > 0)
            p.y = deck * std::clamp(std::ceil((hatch + stepRun - p.z) * 6 / stepRun), 0., 6.) / 6.;
        // The parcel travels with its carrier across the sill, even
        // when they leave the seat during flight.
        if ((p.z <= hatch) != (g.feet.z <= hatch)) {
            double kg = s->bay.carriedPack ? 8. : s->bay.carried >= 0 ? cartonKg : s->bay.carriedCell.value_or(0.);
            s->ship.massKg += p.z <= hatch ? kg : -kg;
        }
        g.feet = p;
    }
}

double gapPressureFraction(const Ground &g, const Bridge &b) {
    if (b.stroke < clamped) return 0;
    double pressure = std::min(1., double(b.stroke - clamped) / (sealEqualized - clamped));
    // A leaking gasket leaves residual pressure even at full pump stroke.
    if ((!b.connecting && (g.shutter.leaking || g.airstair.leaking)) ||
        (b.connecting && (g.shutter.sealFault || g.airstair.sealFault)))
        pressure = .2 + .8 * pressure;
    return pressure;
}

static void turnHandle(Actuator *door, bool clicked) {
    if (clicked && !door->travel && !door->open && (door->bolts == 0 || door->bolts == lockTicks))
        door->locking = !door->locking;
    door->bolts = std::clamp(door->bolts + (door->locking ? 1 : -1), 0, lockTicks);
}

void groundControls(State *s, const Controls &c) {
    auto &g = s->ground;
    const Depot site = nearestDepot(s->position);
    auto &bridge = g.bridges[size_t(site)];
    const Clicks clicks = s->phone.held ? Clicks{} : c.clicks;
    // Only the initial press sends a command. A blocked door still lets the
    // cap move, and holding it down never retries the command.
    const bool inside = g.feet.z <= hatch;
    int held = g.place == Place::Foot && !s->phone.held ? rearButton(c.heldButton, inside) : -1;
    for (int i = 0; i < int(g.rearButtons.size()); ++i) {
        auto &ticks = g.rearButtons[i];
        if (ticks && !(held == i && ticks == buttonReturn)) --ticks;
    }
    if (g.place == Place::Foot) {
        for (Switch sw : {Switch::OpenHatch, Switch::CloseHatch, Switch::OpenStair,
                          Switch::CloseStair, Switch::BridgeRequest})
            if (clicks[size_t(sw)]) g.rearButtons[rearButton(sw, inside)] = buttonCycle;
        if (clicks[size_t(Switch::HoldCamera)]) g.aisleCamera = FreightCamera::Hold;
        if (clicks[size_t(Switch::RearCamera)]) g.aisleCamera = FreightCamera::Rear;
        if (clicks[size_t(Switch::DockCamera)]) g.aisleCamera = FreightCamera::Dock;
    }
    const bool connected = atBerth(*s);
    const bool canTurn = g.place == Place::Foot && connected && bridge.connecting;
    turnHandle(&g.shutter, canTurn && !inside && clicks[size_t(Switch::HatchLock)]);
    turnHandle(&g.airstair, canTurn && inside && clicks[size_t(Switch::StairLock)]);
    const bool stopped = s->phase == Phase::Parked && !g.gear.speed;
    if (stopped && !g.engines && g.parking) {
        if (g.place == Place::Foot && clicks[size_t(Switch::BridgeRequest)] &&
            !g.shutter.travel && !g.airstair.travel) {
            const auto a = approach(*s);
            if (a.contact && !bridge.stroke) bridge = {0, true, a.gap, a.offset, a.yaw};
            else if (connected && isLocked(g.shutter) && isLocked(g.airstair) && bridgeClear(s->bay, site))
                bridge.connecting = false;
        }
        if (g.place == Place::Foot && clicks[size_t(Switch::PalletLever)] && g.shutter.travel == doorTime &&
            allForksClear(s->bay, site))
            g.clamp.down = !g.clamp.down;
        // The pressure shutter must be clear and the seal held. A release
        // in this tick drops the interlock before either door can open.
        const bool sealed = connected && bridge.connecting;
        if (sealed && hatchClear(s->bay, site)) {
            if (g.place == Place::Foot && !g.shutter.bolts && clicks[size_t(Switch::OpenHatch)]) g.shutter.open = true;
            if (g.place == Place::Foot && clicks[size_t(Switch::CloseHatch)]) g.shutter.open = false;
        }
        bool clear = g.place != Place::Foot || std::abs(g.feet.x - stairX) > .87 ||
                     g.feet.z > hatch + swingReach + .25 || g.feet.z < hatch - .45;
        if (g.place == Place::Foot && clear) {
            if (sealed && !g.airstair.bolts && clicks[size_t(Switch::OpenStair)]) g.airstair.open = true;
            if (clicks[size_t(Switch::CloseStair)]) g.airstair.open = false;
        }
    }
    g.clamp.travel = std::clamp(g.clamp.travel + (g.clamp.down ? 1 : -1), 0, clampTicks);
    for (auto a : {&g.shutter, &g.airstair})
        a->travel = std::clamp(a->travel + (a->open ? 1 : -1), 0, doorTime);
    if (!inBay(*s)) {
        // The dock authorises a switch operation. Removing the phone leaves both switches alone.
        if (s->phase == Phase::Parked && clicks[size_t(Switch::Parking)] && (!g.parking || dockHasRating(*s, ShipRating::T)))
            g.parking = !g.parking;
        if (clicks[size_t(Switch::Engines)]) {
            if (g.engines) g.engines = false;
            else if (dockHasRating(*s, s->ship.required) && cellOnline(*s) &&
                     (s->phase == Phase::Flying || (stopped && onFlightPad(*s))))
                g.engines = true;
        }
    }
    // Before a clamp has taken hold the truck can leave the contact shoes.
    if (bridge.connecting && bridge.stroke <= extended && (!g.parking || !approach(*s).contact))
        bridge.connecting = false;
    for (size_t i = 0; i < depots.size(); ++i) {
        auto &b = g.bridges[i];
        // When the bridge stows, the depot exchanges spent returns. Only
        // cells left in the rack are available to the crew.
        if (b.stroke == 1 && !b.connecting)
            for (auto &cell : s->bay.counters[i].rack)
                if (cell && *cell < spareFuelKg) cell = spareFuelKg;
        b.stroke = std::clamp(b.stroke + (b.connecting ? 1 : -1), 0, bridgeOpen);
        if (!b.connecting && b.stroke == clamped) {
            // Test before releasing any clamp. On failure, refill the gap and
            // reopen the bridge so the crew can reach both sides of the doors.
            g.shutter.sealFault = g.shutter.leaking;
            g.airstair.sealFault = g.airstair.leaking;
            if (gapPressureFraction(g,b) > .01) b.connecting = true;
        }
        if (!b.stroke) b = {};
    }
}

void taxi(State *s, Vec applied) {
    auto &ground = s->ground;
    auto &gear = ground.gear;
    double speed = gear.speed;
    Vec normal = unit(s->position);
    // With weight on the wheels the struts settle after a tilted landing.
    // Keep the pilot's heading. The berth has no part in this correction.
    const Vec lean = cross(rotate(s->attitude, up), normal);
    if (length(lean) > .05 * rad)
        s->attitude = compose(turn(vec_scale(lean, (dt * 8))), s->attitude);
    Vec across = unit(cross(rotate(s->attitude, forward), normal));
    Vec ahead = cross(normal, across);
    const double weight = std::max(0., -dot(vec_add(applied, gravity(s->position, s->body)), normal));
    Vehicle before = gear;
    before.position = {};
    before.heading = 0;
    Vehicle next = roll(before, undercarriage, s->ship.massKg, weight, 20 / 3.6,
                        -ground.taxiStick.y, ground.taxiStick.x,
                        ground.parking || ground.serviceBrake, dt);
    Vec point = vec_sub(vec_add(s->position, vec_scale(across, next.position.x)), vec_scale(ahead, next.position.z));
    point = vec_scale(unit(point), (s->body.radius + eyeHeight + groundHeight(point, s->body)));
    const bool held = ground.bridges[size_t(nearestDepot(s->position))].stroke > extended && approach(*s).contact;
    if (held || blockedByTerminal(*s, point) || hitsDepot(s->position, point, s->body)) {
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
            Vec travel = vec_add(next.position, (vec_sub(rotate(turn(vec_scale(up, -next.heading)), tip), tip)));
            ground.stairDragMetres += length(travel);
        }
        s->position = point;
        s->attitude = compose(turn(vec_scale(normal, -next.heading)), s->attitude);
    }
    gear = suspend(next, before, undercarriage, {}, weight, {}, dt);
    gear.position = {};
    gear.heading = 0;
    s->velocity = vec_scale((vec_add(vec_scale(ahead, std::cos(next.heading)), vec_scale(across, std::sin(next.heading)))), gear.speed);
    s->load = std::hypot(weight, (gear.speed - speed) / dt) / g;
}
