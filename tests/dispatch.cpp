#include "prepare.hpp"
#include "simulation.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

#define REQUIRE(x)                                                                                     \
    do {                                                                                               \
        if (!(x)) {                                                                                    \
            std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #x);                                \
            std::exit(1);                                                                              \
        }                                                                                              \
    } while (false)

static State fly(State s, int ticks, Controls c = {}) {
    for (int i = 0; i < ticks; ++i)
        s = update(s, c);
    return s;
}

static void phone() {
    auto start = dispatch();
    REQUIRE(prepare(start).phoneDocked);
    // The work order survives changes to the ship, the depot and the delivery state.
    auto other = start;
    other.job = Job::Arrived;
    other.position = vec_scale(padNormal(Depot::NorthRidge), (moon.radius + eyeHeight));
    other.ground.parking = true;
    other.ground.engines = false;
    other.ground.shutter = {true, doorTime};
    other.ground.airstair = {true, doorTime};
    other.ground.bridges[1] = {bridgeOpen, true};
    REQUIRE(prepare(update(other, {})).phone == prepare(start).phone);
    REQUIRE(opening().phone.assignment == Assignment::Delivery);
    auto s = update(start, {.phone = PhoneAction::Toggle});
    REQUIRE(s.phone.held && !prepare(s).phoneDocked);
    REQUIRE(phoneHit(170, 12, s.phone) == PhoneAction::None);
    REQUIRE(phoneHit(120, 370, s.phone) == PhoneAction::None);
    s = update(s, {.phone = phoneHit(65, 93, s.phone)});
    REQUIRE(s.phone.page == PhonePage::Gigs && s.phone.held);
    s = update(s, {.phone = PhoneAction::Toggle});
    REQUIRE(!prepare(s).phoneDocked);
    s = fly(s, phoneTicks);
    REQUIRE(prepare(s).phoneDocked);
    s = update(s, {.phone = PhoneAction::Toggle});
    REQUIRE(s.phone.page == PhonePage::Gigs && s.phone.held);
    s = update(s, {.phone = phoneHit(65, 193, s.phone)});
    REQUIRE(s.phone.page != PhonePage::Gigs);
    s = update(s, {.phone = PhoneAction::Toggle});
    REQUIRE(prepare(fly(s, phoneTicks)).phoneDocked && !s.phone.held);
    auto look = update(s, {.panX = 60});
    REQUIRE(prepare(look).cabinToView != prepare(s).cabinToView);
    s = update(s, {.wheel = 20});
    s = fly(s, 30, {.thrustAxes = up});
    auto coast = update(s, {});
    s = update(s, {.mouseX = 50, .mouseY = 30, .wheel = -6, .phone = PhoneAction::Toggle});
    REQUIRE(s.position == coast.position && s.rate == coast.rate && s.throttle == coast.throttle);
    s = update(s, {.phone = phoneHit(120, 530, s.phone)});
    REQUIRE(s.phone.held && !prepare(s).phoneDocked);
    s = update(s, {.phone = PhoneAction::Toggle});
    REQUIRE(!s.phone.held && prepare(fly(s, phoneTicks)).phoneDocked);
    REQUIRE(start == dispatch());
}

static void vehicleAccess() {
    auto s = opening();
    REQUIRE(liftEnabled(s) && prepare(s).phoneDocked);
    Controls combined{.thrustAxes = forward, .rotation = vec_scale(up, -1)};
    auto locked = s;
    locked.phone.licence = {ShipRating::A, false};
    locked = fly(locked, 120, combined);
    REQUIRE(!liftEnabled(locked) && locked.bay.lifts[size_t(Depot::Central)].truck.speed == 0);
    REQUIRE(locked.bay.lifts[size_t(Depot::Central)].lift == .09);
    auto raised = fly(update(s, {.phone = PhoneAction::Toggle}), phoneTicks, combined);
    REQUIRE(!prepare(raised).phoneDocked && !raised.bay.lifts[size_t(Depot::Central)].truck.speed);
    raised = update(raised, {.phone = PhoneAction::Home});
    auto tile = appTile(int(App::Licence));
    raised = update(raised, {.phone = phoneHit(tile.x+44, tile.y+30, raised.phone)});
    REQUIRE(raised.phone.app == App::Licence && raised.phone.order == s.phone.order);
    auto lowering = update(raised, {.phone = PhoneAction::Toggle});
    REQUIRE(!liftEnabled(lowering));
    auto docked = fly(lowering, phoneTicks);
    REQUIRE(liftEnabled(docked) && fly(docked, 60, combined).bay.lifts[size_t(Depot::Central)].truck.speed > 0);

    auto crash = dispatch();
    crash.phase = Phase::Crashed;
    auto rescue = update(crash, {.reset = true});
    REQUIRE(liftEnabled(rescue) && rescue.phone.app == App::Licence);
    REQUIRE(rescue.phone.licence.ship == ShipRating::T);
    REQUIRE(update(rescue, {.reset = true}).phone.licence == rescue.phone.licence);
    REQUIRE(update(rescue, {.restart = true}).phone.licence.ship == ShipRating::C);
    REQUIRE(rescue.phone.licence.flightRevoked);

    auto pilot = dispatch();
    pilot.ground.engines = false;
    pilot.ground.parking = true;
    pilot.cockpit.steering = Steering::Taxi;
    Controls park{}, arm{};
    park.clicks.set(size_t(Switch::Parking));
    arm.clicks.set(size_t(Switch::Engines));
    pilot.phone.licence = {ShipRating::None,true};
    REQUIRE(prepare(pilot).hud.engines.parkLock == "T REQ");
    REQUIRE(update(pilot,park).ground.parking && !update(pilot,arm).ground.engines);
    pilot.phone.licence = rescue.phone.licence;
    REQUIRE(prepare(pilot).hud.engines.parkLock.empty());
    REQUIRE(prepare(pilot).hud.engines.thrustLock == "C REQ");
    REQUIRE(!update(pilot,arm).ground.engines);
    pilot.throttle = pilot.actualThrottle = 1;
    REQUIRE(fly(pilot,180,{up}).output == EngineOutput{});

    // A mechanic can move even an interplanetary ship. The dock reads the
    // licence on release, including the interval while the handset is lowering.
    pilot.ship.required = ShipRating::A;
    pilot.phone.licence.forklift = false;
    auto loweringPhone = pilot;
    loweringPhone.player.phoneLift = 3;
    REQUIRE(update(loweringPhone,park).ground.parking);
    REQUIRE(prepare(loweringPhone).hud.engines.parkLock == "DOCK PHONE");
    auto released = update(pilot,park);
    REQUIRE(!released.ground.parking && !update(released,arm).ground.engines);
    auto moving = fly(update(released,{.phone=PhoneAction::Toggle}),120,{forward});
    REQUIRE(!phoneDocked(moving) && moving.ground.gear.speed>0 && !moving.ground.parking);
    REQUIRE(prepare(moving).hud.engines.parkLock.empty());
    moving = update(moving,{.phone=PhoneAction::Toggle});
    REQUIRE(!phoneDocked(moving) && update(moving,park).ground.parking);

    for (auto rating : {ShipRating::C,ShipRating::B,ShipRating::A}) {
        pilot.phone.licence = {rating,false};
        REQUIRE(!update(pilot,park).ground.parking);
        for (auto required : {ShipRating::C,ShipRating::B,ShipRating::A}) {
            pilot.ship.required = required;
            REQUIRE(update(pilot,arm).ground.engines == (rating >= required));
        }
    }
    pilot.cockpit.steering = Steering::Rcs;
    pilot.player.phoneLift = 5;
    REQUIRE(!update(pilot,arm).ground.engines);
    pilot = update(fly(pilot,phoneTicks),arm);
    REQUIRE(pilot.ground.engines);
    pilot = update(pilot,{.phone=PhoneAction::Toggle});
    REQUIRE(!phoneDocked(pilot) && prepare(pilot).hud.engines.thrustLock.empty());
    REQUIRE(prepare(pilot).hud.canLift);
    pilot = fly(pilot,180,{up});
    REQUIRE(pilot.phase == Phase::Flying && pilot.output.lift>0);
    pilot = update(pilot,{.phone=PhoneAction::Toggle});
    pilot = update(pilot,arm);
    REQUIRE(!pilot.ground.engines && !update(pilot,arm).ground.engines);
    REQUIRE(update(fly(pilot,phoneTicks),arm).ground.engines);
}

static void verticalLift() {
    // Compare steady lift on the two worlds at the same initial mass.
    auto lunar = dispatch();
    State planet{};
    for (auto *s : {&lunar, &planet}) {
        s->throttle = s->actualThrottle = s->output.lift = 1;
        *s = update(*s, {up});
    }
    REQUIRE(std::abs(lunar.load - 1.25) < 1e-6 && planet.load == lunar.load);
    const double lunarG = lunar.velocity.y / (dt * g);
    const double planetG = planet.velocity.y / (dt * g);
    REQUIRE(std::abs(lunarG - 1.09) < .001 && std::abs(planetG - .25) < .001);
    for (auto ship : {lunar, planet}) {
        auto coast = fly(fly(ship, 119, {up}), 30);
        REQUIRE(coast.phase == Phase::Flying && coast.load == 0);
    }
    std::printf("Full lift %.2fg felt, %.2fg up on moon, %.2fg up on practice planet\n", lunar.load,
                lunarG, planetG);
}

static void liftSettings() {
    State planet{};
    auto lunar = dispatch();
    REQUIRE(lunar.ship == planet.ship && lunar.ship.type == freighter);
    REQUIRE(lunar.ship.owner == "CENTRAL FREIGHT");
    REQUIRE(lunar.throttle == 0 && planet.throttle == 0);
    for (auto s : {lunar, planet}) {
        const auto h = prepare(s).hud;
        REQUIRE(!h.engines.zeroThrottle && !h.canLift);
        auto raised = update(s, {.wheel = 3});
        auto lowered = update(raised, {.thrustAxes = up, .wheel = -15, .fine = true});
        REQUIRE(lowered.throttle == 0 && prepare(lowered).hud.engines.zeroThrottle);
        for (auto axis : {up, forward}) {
            auto idle = update(s, {axis});
            REQUIRE(idle.phase == Phase::Parked && idle.output == EngineOutput{});
            REQUIRE(prepare(idle).hud.engines.zeroThrottle);
            REQUIRE(!prepare(update(idle, {})).hud.engines.zeroThrottle);
            auto powered = update(idle, {.thrustAxes = axis, .wheel = 1});
            REQUIRE(!prepare(powered).hud.engines.zeroThrottle && powered.output != EngineOutput{});
        }
        REQUIRE(std::round(100 * h.lunarLift) == 13);
        REQUIRE(std::round(100 * h.terrestrialLift) == 80);
        const double level = s.body == moon ? .128 : .8;
        REQUIRE(std::abs(h.localLift - level) < .0001);
        s.throttle = level - .01;
        REQUIRE(fly(s, 720, {up}).phase == Phase::Parked);
        s.throttle = level + .01;
        REQUIRE(fly(s, 720, {up}).phase == Phase::Flying);
    }

    // From idle, holding lift can't get ahead of the actuator on either world.
    lunar.throttle = .15;
    planet.throttle = .85;
    REQUIRE(fly(lunar, 240, {up}).phase == Phase::Parked);
    REQUIRE(fly(lunar, 276, {up}).phase == Phase::Flying);
    REQUIRE(fly(planet, 360, {up}).phase == Phase::Parked);
    REQUIRE(fly(planet, 396, {up}).phase == Phase::Flying);

    // Additional cargo changes the gauge and braking, but the printed plate stays put.
    auto heavy = planet;
    heavy.ship.massKg *= 1.1;
    auto h = prepare(heavy).hud;
    REQUIRE(std::abs(h.localLift - .88) < .0001);
    REQUIRE(h.terrestrialLift == prepare(planet).hud.terrestrialLift);
    heavy.throttle = .8;
    REQUIRE(!prepare(heavy).hud.canLift);
    REQUIRE(fly(heavy, 720, {up}).phase == Phase::Parked);
    heavy.throttle = planet.throttle = 1;
    REQUIRE(std::abs(fly(heavy, 960, {up}).load - 1.25 / 1.1) < 1e-6);
    heavy.phase = planet.phase = Phase::Flying;
    heavy.velocity = planet.velocity = vec_scale(up, -4);
    REQUIRE(prepare(heavy).hud.stop.value() > prepare(planet).hud.stop.value());
}

static void fullPowerApproach() {
    // Even flying straight off the stand puts the blast wall in the way.
    auto s = fly(update(dispatch(), {.wheel = 20}), 240, {.thrustAxes = up});
    s = fly(s, 600, {.thrustAxes = forward});
    const auto h = prepare(s).hud;
    REQUIRE(s.phase == Phase::Flying && s.throttle == 1);
    REQUIRE(std::abs(h.speed - 248.00) < .1);
    REQUIRE(h.padDistance / h.speed < 6);
    s = fly(s, 720);
    REQUIRE(prepare(s).hud.padAhead < 0 && s.job == Job::Dispatch);
    while (s.phase == Phase::Flying && s.tick < 3600)
        s = update(s, {});
    REQUIRE(s.phase == Phase::Crashed && s.impactDrift > safeDrift);
    REQUIRE(altitude(s.position, moon) > 10 && s.fuelKg > 0);
    auto atWall = rotate(turn(vec_scale(right, (routeLength / moon.radius))), s.position);
    REQUIRE(std::abs(atWall.z - ridgeWall.centre.z) < ridgeWall.halfSize.z + 4);
    REQUIRE(driving(fly(s, 360)));
    std::printf("Full power: %.1f km/h after 5 s, impact at %.2f s after lift command\n", h.speed * 3.6,
                (s.tick - 1) * dt);
}

static void fuel() {
    auto s = dispatch();
    s.phase = Phase::Flying;
    s.position.y += 200;
    s.throttle = 1;
    REQUIRE(prepare(s).hud.fuelFraction == openingShift().fuelKg / cellCapacityKg);
    REQUIRE(!prepare(State{}).hud.fuelFraction);
    auto coast = fly(s, 120);
    REQUIRE(coast.fuelKg == s.fuelKg && coast.ship.massKg == s.ship.massKg);
    auto turn = fly(s, 120, {.rotation = up});
    REQUIRE(turn.fuelKg < s.fuelKg && fly(turn, 120).fuelKg == turn.fuelKg);
    auto waste = fly(s, 12 * 120, {.thrustAxes = forward});
    REQUIRE(waste.fuelKg == 0 && waste.phase == Phase::Flying && waste.pilot.unconsciousTicks == 0);
    REQUIRE(std::abs(waste.ship.massKg - (s.ship.massKg - openingShift().fuelKg)) < 1e-6);

    // A puff of aft thrust opposes the fading main burn. Both draw fuel.
    auto firing = fly(s, 120, {forward});
    auto opposing = update(firing, {vec_scale(forward, -1)});
    REQUIRE(opposing.output.main > 0 && opposing.output.jets.z == 1);
    double spent = (opposing.output.main * freighter.mainN + freighter.jetN) * dt / exhaustSpeed;
    REQUIRE(std::abs(firing.fuelKg - opposing.fuelKg - spent) < 1e-10);

    // The same fuel can arrest this descent only if lift is already at full thrust.
    auto low = s;
    low.velocity = vec_scale(up, -10);
    low.fuelKg = 1.16;
    REQUIRE(!prepare(low).hud.stop);
    low.actualThrottle = low.output.lift = 1;
    REQUIRE(prepare(low).hud.stop);

    // Half a tick of fuel must give every firing engine half its usual impulse.
    auto type = s.ship.type;
    const double impulse = (type.liftN + type.mainN + 2 * type.jetN) * dt;
    s.actualThrottle = s.output.lift = s.output.main = 1;
    s.fuelKg = .5 * impulse / exhaustSpeed;
    s.velocity = vec_scale(up, -10);
    REQUIRE(!prepare(s).hud.stop);
    auto last = update(s, {.thrustAxes = vec_add(vec_add(up, forward), right), .rotation = up});
    REQUIRE(last.fuelKg == 0 && last.output.main == .5 && last.output.lift == .5);
    REQUIRE(last.output.jets.x == .5 && std::abs(last.rate.y - .5 * type.angularAccel * dt) < 1e-10);
    REQUIRE(std::abs(last.output.steering.y - .5) < 1e-10);
    auto dry = update(last, {.thrustAxes = vec_add(vec_add(up, forward), right), .rotation = up});
    auto falling = update(last, {});
    REQUIRE(dry.velocity == falling.velocity && dry.position == falling.position);
    REQUIRE(dry.rate == last.rate && dry.attitude == falling.attitude && dry.output == EngineOutput{});
    REQUIRE(!prepare(dry).hud.canLift && !prepare(dry).hud.stop && prepare(dry).hud.fuelFraction == 0);
    auto crash = fly(dry, 12 * 120, {.thrustAxes = up});
    REQUIRE(crash.phase == Phase::Crashed && driving(fly(crash, 360)));
    REQUIRE(update(dry, {.reset = true}).fuelKg == openingShift().fuelKg);
}

static void blackout() {
    auto start = dispatch();
    // A full test cell outlasts the pilot. The dispatch ration runs dry first.
    start.fuelKg = cellCapacityKg;
    start.throttle = 1;
    start.position.y += 10000;
    start.phase = Phase::Flying;
    start.load = 0;
    const Controls burn{.thrustAxes = forward};
    auto brief = fly(start, 5 * 120, burn);
    REQUIRE(prepare(brief).visionLoss == 0 && brief.pilot.unconsciousTicks == 0);
    auto tunnel = fly(brief, 7 * 120, burn);
    REQUIRE(prepare(tunnel).visionLoss > 0 && prepare(tunnel).visionLoss < 1);
    REQUIRE(prepare(tunnel, View::Chase).visionLoss == prepare(tunnel).visionLoss);
    REQUIRE(fly(tunnel, 9 * 120).pilot.strain == 0);

    // Seat load, not speed or planetary gravity, drives the effect.
    auto coast = start;
    coast.velocity = vec_scale(forward, 5000);
    REQUIRE(fly(coast, 20 * 120).pilot == Pilot{});
    auto upright = start;
    upright.ship.type.liftN = upright.ship.type.mainN;
    REQUIRE(fly(upright, 5 * 120, {.thrustAxes = up}).pilot.strain > brief.pilot.strain);
    auto out = tunnel;
    while (out.tick < 19 * 120 && !out.pilot.unconsciousTicks)
        out = update(out, burn);
    REQUIRE(out.tick > 16 * 120);
    REQUIRE(out.pilot.unconsciousTicks == 720 && prepare(out).visionLoss == 1);
    REQUIRE(update(out, {.reset = true}).pilot == Pilot{});

    out.rate = vec_scale(up, .1);
    out.stickX = .5;
    auto drifting = fly(out, 5 * 120,
                        {.thrustAxes = vec_add(up, forward),
                         .rotation = right,
                         .mouseX = 45,
                         .wheel = -1,
                         .phone = PhoneAction::Toggle});
    REQUIRE(drifting == fly(out, 5 * 120));
    REQUIRE(drifting.load == 0 && drifting.rate == out.rate && drifting.attitude != out.attitude);
    REQUIRE(length(vec_sub(drifting.position, out.position)) > 4000 && !drifting.phone.held);
    REQUIRE(prepare(drifting).visionLoss == .5);
    auto awake = fly(drifting, 120);
    REQUIRE(awake.pilot.unconsciousTicks == 0 && prepare(awake).visionLoss == 0);
    REQUIRE(fly(awake, 120, burn).load > 5);
    // A lighter ship and residual strain bring the second blackout forward.
    REQUIRE(fly(awake, 12 * 120, burn).pilot.unconsciousTicks > 0);

    // An unconscious pilot can still hit the surface. Only Dispatch 17 leads to a rescue.
    out.position = vec_scale(up, (moon.radius + eyeHeight + .01));
    out.velocity = vec_scale(up, -10);
    auto impact = update(out, {.thrustAxes = up});
    REQUIRE(impact.phase == Phase::Crashed);
    auto rescue = fly(impact, 360);
    REQUIRE(driving(rescue) && rescue.pilot == Pilot{});
    REQUIRE(prepare(rescue).visionLoss == 0 && rescue.job == Job::Dispatch);
    REQUIRE(rescue.phone.licence.ship == ShipRating::T && rescue.phone.licence.forklift);
    REQUIRE(rescue.phone.app == App::Licence && rescue.phone.order == opening().phone.order);
    out.job = Job::Arrived;
    auto later = fly(out, 361);
    REQUIRE(later.phase == Phase::Crashed && !driving(later));
}

static void firstRun() {
    auto s = dispatch();
    REQUIRE(std::abs(prepare(s).hud.padDistance - 2000) < .001 && !prepare(s).hud.onPad);
    REQUIRE(std::abs(s.load - .16) < 1e-6 && prepare(s).hud.atCentral);
    REQUIRE(prepare(s).hud.padAhead > 1980 && prepare(s).hud.padRight > 240);
    REQUIRE(prepare(s).phoneDocked && !prepare(s).orderClosed);
    // A short hop back to A is neither a delivery nor a crash.
    s = update(s, {.wheel = 20});
    auto lift = fly(s, 42, {.thrustAxes = up});
    REQUIRE(lift.phase == Phase::Flying);
    auto hop = fly(lift, 300);
    REQUIRE(hop.job == Job::Dispatch && hop.phase == Phase::Parked);
    REQUIRE(hop.throttle == 1);
    s = fly(s, 252, {.thrustAxes = up});
    // Set hover early so the throttle settles before the cruise burn.
    s = update(s, {.wheel = -17});
    s = update(s, {.wheel = -2, .fine = true});
    // Turn right and cancel the yaw during the climb.
    s = fly(s, 120, {.rotation = vec_scale(up, -1)});
    s = fly(s, 120, {.rotation = up});
    s = fly(s, 580);
    REQUIRE(std::abs(prepare(s).hud.padRight) < .01 && length(s.rate) < 1e-6);
    REQUIRE(altitude(s.position, s.body) > 40);
    REQUIRE(std::abs(s.throttle - .13) < .001);
    const auto aligned = s;
    for (bool reverse : {true, false}) {
        if (reverse) {
            s = fly(aligned, 1229, {.thrustAxes = vec_add(up, forward)});
            s = update(s, {.thrustAxes = up, .toggleReverser = true});
            while (s.reverser.ticksLeft && s.tick < 2500)
                s = update(s, {up});
            REQUIRE(prepare(s).hud.engines.mode == "REV DEPLOYED");
            s = fly(s, 5265, {.thrustAxes = vec_add(up, forward)});
        } else {
            s = fly(aligned, 1532, {.thrustAxes = vec_add(up, forward)});
            s = fly(s, 600, {.thrustAxes = up, .rotation = up});
            s = fly(s, 600, {.thrustAxes = up, .rotation = vec_scale(up, (-1))});
            s = fly(s, 1532, {.thrustAxes = vec_add(up, forward)});
        }
        s = fly(s, 36, {up}); // Let the main engine wind down.
        REQUIRE(prepare(s).hud.onPad && s.job == Job::Dispatch);
        s = update(s, {.wheel = 18});
        while (s.phase == Phase::Flying && s.tick < 10000) {
            auto h = prepare(s).hud;
            s = update(s, {h.climb < -1 && h.stop.value() + .5 > h.clearance ? up : Vec{}});
        }
        REQUIRE(s.job == Job::Arrived && s.phase == Phase::Parked);
        REQUIRE(fly(s, 60).phase == Phase::Parked);
        REQUIRE(prepare(s).hud.onPad && !prepare(s).orderClosed);
        const double used = 1 - s.fuelKg / openingShift().fuelKg;
        REQUIRE(used > .45 && used < .55);
        std::printf("Lunar landing with %s: %.2f m from centre, %.1f%% of starting fuel used\n",
                    reverse ? "reversers" : "turnaround", prepare(s).hud.padDistance, 100 * used);
    }
    auto restarted = update(s, {.restart = true});
    REQUIRE(restarted.job == Job::Dispatch && restarted.tick == s.tick + 1);
    REQUIRE(restarted.fuelKg == openingShift().fuelKg && restarted.attitude == dispatch().attitude);
}

static void approaches() {
    auto s = dispatch();
    s.phase = Phase::Flying;
    const auto local = turn(vec_scale(right, (-routeLength / moon.radius)));
    // Touch down just outside the painted area. A hard landing dead centre still fails.
    s.position = rotate(local, {padRadius + 1, moon.radius + eyeHeight + .001, 0});
    s.velocity = vec_scale(padNormal(Depot::NorthRidge), (-1));
    auto miss = update(s, {});
    REQUIRE(miss.phase == Phase::Parked && miss.job == Job::Dispatch && !prepare(miss).hud.onPad);
    s.position = vec_scale(padNormal(Depot::NorthRidge), (moon.radius + eyeHeight + .001));
    s.velocity = vec_scale(padNormal(Depot::NorthRidge), (-4));
    auto impact = update(s, {});
    REQUIRE(impact.phase == Phase::Crashed && impact.job == Job::Dispatch);
    REQUIRE(fly(impact, 359).job == Job::Dispatch);
    REQUIRE(driving(fly(impact, 360)));
    REQUIRE(driving(update(impact, {.reset = true})));

    // Cross the entire wall in one tick. Its top and ends are real limits.
    s.position = rotate(local, {0, moon.radius + eyeHeight + 90, -70});
    s.velocity = rotate(local, vec_scale(forward, 6000));
    REQUIRE(update(s, {}).phase == Phase::Crashed);
    s.position = rotate(local, {0, moon.radius + eyeHeight + 130, -70});
    REQUIRE(update(s, {}).phase == Phase::Flying);
    s.position = rotate(local, {310, moon.radius + eyeHeight + 90, -70});
    REQUIRE(update(s, {}).phase == Phase::Flying);
    s.position = {0, moon.radius + eyeHeight + 90, -70};
    s.velocity = vec_scale(forward, 6000);
    REQUIRE(update(s, {}).phase == Phase::Flying);

    // A soft descent onto Pad 02 cannot complete the job while spinning.
    for (Vec axis : {up, right, forward}) {
        auto spin = s;
        spin.position = vec_scale(padNormal(Depot::NorthRidge), (moon.radius + eyeHeight + .001));
        spin.attitude = local;
        spin.velocity = vec_scale(padNormal(Depot::NorthRidge), (-1));
        spin.rate = vec_scale(axis, (360 * rad));
        auto crash = update(spin, {});
        REQUIRE(crash.phase == Phase::Crashed && crash.job == Job::Dispatch);
        REQUIRE(driving(fly(crash, 360)));
    }

    // Sweep through a shed in a single tick at either base.
    for (auto frame : {Rotation{}, local}) {
        s.position = rotate(frame, {-30, moon.radius + eyeHeight + 5, -50});
        s.velocity = rotate(frame, vec_scale(right, (-8000)));
        REQUIRE(update(s, {}).phase == Phase::Crashed);
    }
}

static void freeLook() {
    // A preset replaces earlier drags, then yields to free look on the next tick.
    Exchange e{};
    e.latest = std::make_shared<Snapshot>(Snapshot{dispatch(), Clock::now()});
    double remainder = 0;
    send(&e, {.panX=50, .zoomWheel=4}, true, false);
    send(&e, {.pilotView=PilotView::Overhead}, true, false);
    simulateFrame(&e, &remainder, dt);
    auto overhead = readSnapshot(&e)->state;
    REQUIRE(overhead.cabLook.x == 0 && overhead.cabLook.y < -1 && overhead.cabLook.zoom == 1);
    REQUIRE(cockpitHit(prepare(overhead), 150, 96) == Switch::Parking);
    REQUIRE(cockpitHit(prepare(overhead), 350, 96) == Switch::Engines);
    send(&e, {.panX=20}, true, false);
    simulateFrame(&e, &remainder, dt * 2);
    REQUIRE(readSnapshot(&e)->state.cabLook.x > 0);
    auto computer = update(overhead, {.pilotView=PilotView::Computer});
    REQUIRE(computer.cabLook.x > 1 && computer.cabLook.y > 0 && computer.cabLook.zoom == 3);
    REQUIRE((tabletHit(prepare(computer), 0, -115) == NavTap{NavKey::Tab, int(Page::Legs)}));
    REQUIRE(update(computer, {.pilotView=PilotView::Forward}).cabLook == Look{});
    for (auto other : {opening(), update(dispatch(), {.seat=true})})
        REQUIRE(update(other, {.pilotView=PilotView::Computer}).cabLook == other.cabLook);

    for (auto start : {dispatch(), opening()}) {
        auto glance = update(start, {.panX = -320, .panY = 160});
        REQUIRE(fly(glance, 60).cabLook.x == glance.cabLook.x);
        REQUIRE(fly(glance, 60).cabLook.y == glance.cabLook.y);
        auto zoomed = fly(update(glance, {.zoomWheel = 5}), 60);
        REQUIRE(prepare(zoomed).zoom > 1 && prepare(zoomed, View::Chase).zoom == 1);
        auto midway = fly(update(zoomed, {.recenterView = true}), 14);
        REQUIRE(midway.cabLook.zoom > 1 && midway.cabLook.zoom < zoomed.cabLook.zoom);
        REQUIRE(glance.cabLook.x < midway.cabLook.x && midway.cabLook.x < 0);
        REQUIRE(glance.cabLook.y > midway.cabLook.y && midway.cabLook.y > 0);
        REQUIRE(prepare(midway).viewForward != prepare(start).viewForward);
        auto held = update(midway, {.look = true});
        REQUIRE(held.cabLook.x == midway.cabLook.x && held.cabLook.y == midway.cabLook.y);
        auto resumed = update(held, {.panX = 20});
        REQUIRE(std::abs(resumed.cabLook.x - midway.cabLook.x - .06 / midway.cabLook.zoom) < 1e-9);
        auto back = fly(update(resumed, {.recenterView = true}), 60);
        REQUIRE(prepare(back).viewForward == prepare(start).viewForward);
        REQUIRE(back.cabLook.returning == LookReturn{} && back.cabLook.zoom == 1);
        REQUIRE(prepare(update(midway, {.reset = true})).viewForward == prepare(start).viewForward);
    }
}

static void orbitCamera() {
    for (auto start : {dispatch(), opening()}) {
        start = update(start, {.panX = 200, .zoomWheel = 3});
        Vec pivot = driving(start) ? vec_add(start.bay.lifts[size_t(Depot::Central)].truck.position, vec_scale(up, 1.45)) : start.position;
        auto rest = prepare(start, View::Chase);
        double radius = length(vec_sub(rest.eye, pivot));
        auto moved = update(start, {.panX = 550, .panY = 100, .orbit = true});
        auto side = prepare(moved, View::Chase);
        REQUIRE(side.eye.y > rest.eye.y && side.eye.z < pivot.z);
        REQUIRE(length(vec_sub(vec_add(side.eye, vec_scale(side.viewForward, radius)), pivot)) < 1e-8);
        REQUIRE(moved.cabLook == start.cabLook && moved.rate == start.rate);
        REQUIRE(prepare(moved).viewForward == prepare(start).viewForward);
        REQUIRE(fly(moved, 60).orbit == moved.orbit);
        auto circle = update(moved, {.panX = 360 * rad / .003, .orbit = true});
        REQUIRE(length(vec_sub(prepare(circle, View::Chase).eye, side.eye)) < 1e-8);
        auto zoom = update(moved, {.zoomWheel = 4, .orbit = true});
        REQUIRE(prepare(zoom, View::Chase).zoom > 1 && zoom.throttle == start.throttle);
        auto back = fly(update(zoom, {.recenterView = true, .orbit = true}), 60);
        REQUIRE(back.orbit == Look{} && back.cabLook == start.cabLook);
        REQUIRE(prepare(back, View::Chase).eye == rest.eye);
        REQUIRE(update(moved, {.reset = true}).orbit == Look{});
        auto low = update(start, {.panY = -2000, .orbit = true});
        REQUIRE(prepare(low, View::Chase).eye.y > (driving(start) ? 0 : start.body.radius));
        if (driving(start)) {
            low.bay.lifts[size_t(Depot::Central)].truck.position.x = -8;
            auto wall = prepare(low, View::Chase);
            REQUIRE(wall.eye.x >= -9 && wall.eye.y > 5);
            Vec pivot = vec_add(wall.eye, vec_scale(wall.viewForward, radius));
            Vec truck = low.bay.lifts[size_t(Depot::Central)].truck.position;
            REQUIRE(length(vec_sub(vec_sub(pivot, truck), vec_scale(up, 1.45))) < 1e-8);
        }
    }
}

static Vec movedCamera(Vec position, Vec pivot) {
    Vec v = vec_sub(position, pivot);
    return vec_add(pivot, Vec{-v.z, v.y + 1, v.x});
}

static void liftCameras() {
    auto s = dispatch();
    REQUIRE(!prepare(s).liftCameras);
    REQUIRE(!liftMonitorVisible(prepare(s), 1280, 720));
    auto shift = opening();
    REQUIRE(liftMonitorVisible(prepare(shift), 1280, 720));
    shift.cabLook.x = 180 * rad;
    REQUIRE(!liftMonitorVisible(prepare(shift), 1280, 720));
    shift.cabLook = {.25, 0, 3};
    REQUIRE(!liftMonitorVisible(prepare(shift), 1280, 720));
    REQUIRE(liftMonitorVisible(prepare(shift), 2560, 720));

    // The front of the display still works on foot. Looking through its
    // back from the other side of the mast needs neither camera.
    shift.ground.place = Place::Foot;
    shift.ground.feet = vec_add(forkliftParking, Vec{-.5, 0, 2});
    shift.cabLook = {};
    REQUIRE(liftMonitorVisible(prepare(shift), 1280, 720));
    shift.ground.feet.z -= 5;
    shift.cabLook.x = 180 * rad;
    REQUIRE(!liftMonitorVisible(prepare(shift), 1280, 720));

    s = opening();
    REQUIRE(prepare(s, View::Chase).liftCameras == prepare(s).liftCameras);
    auto start = prepare(s).liftCameras.value();
    REQUIRE(start.mast.y > s.bay.pallets[0].position.y + 1.58);
    REQUIRE(start.leftTip.x < s.bay.lifts[size_t(Depot::Central)].truck.position.x && start.leftTip.y < s.bay.lifts[size_t(Depot::Central)].lift);
    REQUIRE(start.leftTip.z < s.bay.lifts[size_t(Depot::Central)].truck.position.z - forkReach - 1);

    // Turn right a quarter turn and lift one metre. Both lenses stay on the truck.
    s.bay.lifts[size_t(Depot::Central)].truck.heading = 90 * rad;
    s.bay.lifts[size_t(Depot::Central)].lift += 1;
    REQUIRE(liftMonitorVisible(prepare(s), 1280, 720));
    auto now = prepare(s).liftCameras.value();
    Vec pivot = s.bay.lifts[size_t(Depot::Central)].truck.position;
    REQUIRE(length(vec_sub(now.mast, movedCamera(start.mast, pivot))) < 1e-9);
    REQUIRE(length(vec_sub(now.leftTip, movedCamera(start.leftTip, pivot))) < 1e-9);
}

static void groundVehicles() {
    State start = opening();
    Controls gas{.thrustAxes = forward}, reverse{.thrustAxes = vec_scale(forward, -1)}, brake{.thrustAxes = up};
    auto first = update(start, gas);
    auto accelerating = fly(start, 120, gas);
    auto &truck = accelerating.bay.lifts[size_t(Depot::Central)].truck;
    REQUIRE(first.bay.lifts[size_t(Depot::Central)].truck.torque > 0 && first.bay.lifts[size_t(Depot::Central)].truck.torque < .1 * forklift.motorTorque);
    REQUIRE(truck.torque > .99 * forklift.motorTorque);
    REQUIRE(truck.speed > 1 && prepare(accelerating).chassis.tilt.v.x > 0);
    double distance = start.bay.lifts[size_t(Depot::Central)].truck.position.z - truck.position.z;
    for (auto wheel : truck.wheels)
        REQUIRE(std::abs(wheel.spin * forklift.radius - distance) < 1e-8);
    auto released = fly(accelerating, 30);
    auto braked = fly(accelerating, 30, brake);
    REQUIRE(released.bay.lifts[size_t(Depot::Central)].truck.torque < 0 && released.bay.lifts[size_t(Depot::Central)].truck.speed < truck.speed);
    REQUIRE(braked.bay.lifts[size_t(Depot::Central)].truck.speed < released.bay.lifts[size_t(Depot::Central)].truck.speed);
    REQUIRE(braked.bay.lifts[size_t(Depot::Central)].truck.braking && !truck.braking);
    REQUIRE((truck.speed - braked.bay.lifts[size_t(Depot::Central)].truck.speed) / (30 * dt) <= moon.surfaceG * forklift.grip + 1e-8);
    REQUIRE(prepare(braked).chassis.tilt.v.x < 0);
    auto stopped = fly(braked, 240);
    REQUIRE(stopped.bay.lifts[size_t(Depot::Central)].truck.speed == 0 && stopped.bay.lifts[size_t(Depot::Central)].truck.torque == 0);
    REQUIRE(fly(stopped, 60).bay.lifts[size_t(Depot::Central)].truck.position == stopped.bay.lifts[size_t(Depot::Central)].truck.position);
    REQUIRE(fly(accelerating, 240).bay.lifts[size_t(Depot::Central)].truck.speed == 0);
    auto changing = accelerating;
    while (changing.bay.lifts[size_t(Depot::Central)].truck.speed > 0 && changing.tick < 400) changing = update(changing, reverse);
    REQUIRE(changing.bay.lifts[size_t(Depot::Central)].truck.speed == 0 && update(changing, reverse).bay.lifts[size_t(Depot::Central)].truck.speed < 0);

    // Steer at rest, then drive through the turn. The inner rear wheel
    // steers farther. The platform rolls outwards as the outer tyres load.
    auto lock = fly(start, 60, {.thrustAxes = right});
    REQUIRE(lock.bay.lifts[size_t(Depot::Central)].truck.steering == forklift.steeringLock);
    REQUIRE(lock.bay.lifts[size_t(Depot::Central)].truck.heading == 0 && lock.bay.lifts[size_t(Depot::Central)].truck.position == start.bay.lifts[size_t(Depot::Central)].truck.position);
    REQUIRE(lock.bay.lifts[size_t(Depot::Central)].truck.wheels[0].angle == 0 && lock.bay.lifts[size_t(Depot::Central)].truck.wheels[1].angle == 0);
    REQUIRE(lock.bay.lifts[size_t(Depot::Central)].truck.wheels[3].angle < lock.bay.lifts[size_t(Depot::Central)].truck.wheels[2].angle);
    auto turn = fly(lock, 105, {.thrustAxes = vec_add(forward, right)});
    REQUIRE(turn.bay.lifts[size_t(Depot::Central)].truck.heading > 0 && prepare(turn).chassis.tilt.v.z > 0);
    REQUIRE(turn.bay.lifts[size_t(Depot::Central)].truck.wheels[0].spin > turn.bay.lifts[size_t(Depot::Central)].truck.wheels[1].spin);
    REQUIRE(fly(lock, 105, {.thrustAxes = vec_sub(right, forward)}).bay.lifts[size_t(Depot::Central)].truck.heading < 0);
    REQUIRE(fly(lock, 60).bay.lifts[size_t(Depot::Central)].truck.steering == 0);
    auto frontSteer = forklift;
    frontSteer.rearSteer = false;
    auto buggy = roll({}, frontSteer, frontSteer.massKg, moon.surfaceG, 8, 1, 1, false, dt);
    REQUIRE(buggy.wheels[0].angle > 0 && buggy.wheels[2].angle == 0);

    // One wheel crosses a raised joint. The spring compresses, rebounds
    // and settles without driving the other wheels off the flat floor.
    Vehicle v{};
    auto raised = suspend(v, v, forklift, {}, moon.surfaceG, {.012, 0, 0, 0}, dt);
    REQUIRE(raised.wheels[0].rise > 0 && raised.wheels[0].rise < .012);
    REQUIRE(ride(raised, forklift).tilt.v.z < 0 && ride(raised, forklift).tilt.v.x > 0);
    for (int i = 0; i < 360; ++i)
        raised = suspend(raised, raised, forklift, {}, moon.surfaceG, {}, dt);
    REQUIRE(std::abs(raised.wheels[0].rise) < 1e-7 && std::abs(raised.wheels[0].rate) < 1e-6);
    auto crossing = fly(start, 180, gas);
    REQUIRE(crossing.bay.lifts[size_t(Depot::Central)].truck.wheels[0].ground > 0 && crossing.bay.lifts[size_t(Depot::Central)].truck.wheels[2].ground == 0);
    auto loaded = start;
    loaded.bay.pallets[0].position.z = loaded.bay.lifts[size_t(Depot::Central)].truck.position.z - forkReach;
    loaded = fly(loaded, 190, {.rotation = vec_scale(up, -1)});
    REQUIRE(loaded.bay.pallets[0].support == Support::Forks && prepare(loaded).chassis.tilt.v.x < 0);
    REQUIRE(fly(loaded, 120, gas).bay.lifts[size_t(Depot::Central)].truck.speed < truck.speed);
    REQUIRE(fly(loaded, 1, {.reset = true}).bay.lifts[size_t(Depot::Central)].truck == start.bay.lifts[size_t(Depot::Central)].truck);
}

static void brakingPitch() {
    // Measure the whole swing, including rebound and any static trim from cargo.
    auto check = [](State s, double maxSwing) {
        const auto &vehicle = driving(s) ? s.bay.lifts[size_t(Depot::Central)].truck : s.ground.gear;
        const auto &spec = driving(s) ? forklift : undercarriage;
        double high = 0, low = 0;
        for (int i = 0; i < 420; ++i) {
            s = update(s, {.thrustAxes = i < 150 ? forward : up});
            double pitch = std::asin(rotate(ride(vehicle, spec).tilt, forward).y) / rad;
            high = std::max(high, pitch);
            low = std::min(low, pitch);
            if (i == 149) REQUIRE(vehicle.speed > 1);
        }
        REQUIRE(vehicle.speed == 0 && high > 0 && low < 0 && high - low < maxSwing);
    };
    auto truck = opening();
    check(truck, .7);
    truck.bay.pallets[0].position = vec_add(vec_add(truck.bay.lifts[size_t(Depot::Central)].truck.position, vec_scale(forward, forkReach)), vec_scale(up, 1.1));
    truck.bay.lifts[size_t(Depot::Central)].lift = 1.1 + slot;
    truck.bay.pallets[0].support = Support::Forks;
    check(truck, 1.);

    auto ship = dispatch();
    ship.ground.engines = false;
    ship.cockpit.steering = Steering::Taxi;
    check(ship, 1.2);
}

static void seatedDriver() {
    State s = opening();
    auto start = fly(s, 60, {.thrustAxes = forward});
    REQUIRE(start.rider.lean.x > 0);
    auto braking = fly(start, 14, {.thrustAxes = up});
    REQUIRE(braking.rider.lean.x < 0);
    auto turning = fly(start, 30, {.thrustAxes = vec_add(forward, right)});
    REQUIRE(turning.rider.lean.z > 0);

    // Run into the pallet, then allow the driver's body to settle.
    auto moving = fly(s, 240, {.thrustAxes = forward});
    REQUIRE(moving.bay.lifts[size_t(Depot::Central)].truck.speed > 2);
    while (moving.bay.lifts[size_t(Depot::Central)].truck.speed > 0 && moving.tick < 400)
        moving = update(moving, {.thrustAxes = forward});
    REQUIRE(moving.bay.lifts[size_t(Depot::Central)].truck.speed == 0);
    auto bump = fly(moving, 8);
    auto still = fly(moving, 180);
    REQUIRE(bump == fly(moving, 8));
    REQUIRE(bump.rider.lean.x < -rad && length(still.rider.lean) < 1e-6);
    REQUIRE(prepare(bump).eye.z < prepare(still).eye.z);
    // Nose dives under impact. The seat is behind the centre of pitch.
    REQUIRE(prepare(bump).chassis.tilt.v.x < 0);
    REQUIRE(prepare(bump).eye.y > prepare(still).eye.y);
    // The tines strike the floor and lift the back wheels briefly.
    REQUIRE(bump.bay.lifts[size_t(Depot::Central)].tip.angle > 0 && !still.bay.lifts[size_t(Depot::Central)].tip.angle);
    auto mast = prepare(still).liftCameras->mast;
    REQUIRE(prepare(bump).liftCameras->mast == transformPoint(liftPose(bump.bay.lifts[size_t(Depot::Central)]), mast));
    REQUIRE(prepare(bump, View::Chase).eye.y > prepare(still, View::Chase).eye.y);
    REQUIRE(update(bump, {.reset = true}).rider == SeatedBody{});
}

static void loadedDriving() {
    auto pump = [](double height) {
        State s = opening();
        auto &lift = s.bay.lifts[size_t(Depot::Central)];
        lift.lift = height;
        lift.truck.position = {0,0,7};
        s.bay.pallets[0] = {vec_add(vec_add(lift.truck.position, vec_scale(forward, forkReach)), vec_scale(up, (height-slot))),0,Support::Forks};
        return s;
    };
    // From travel height to the top rack, all four tyres should stay down
    // throughout acceleration, lift-off regen, service braking and reversal.
    for (double height : {.26,.8,1.35,2.25}) {
        auto check = [](State *s, int ticks, Vec axes) {
            for (int i=0; i<ticks; ++i) {
                *s = update(*s,{.thrustAxes=axes});
                REQUIRE(s->bay.lifts[size_t(Depot::Central)].tip == Tip{});
            }
        };
        auto start = pump(height);
        check(&start,260,forward);
        REQUIRE(start.bay.lifts[size_t(Depot::Central)].truck.speed > 1.75);
        auto coast = start, brake = start;
        check(&coast,540,{});
        check(&brake,540,up);
        const auto &v = brake.bay.lifts[size_t(Depot::Central)].truck, &released = coast.bay.lifts[size_t(Depot::Central)].truck;
        REQUIRE(v.speed == 0 && released.speed == 0 && v.position.z > released.position.z);
        REQUIRE(start.bay.lifts[size_t(Depot::Central)].truck.position.z - v.position.z < 3.);
        check(&start,580,vec_scale(forward, -1));
        REQUIRE(start.bay.lifts[size_t(Depot::Central)].truck.speed < -.5);
        auto backing = pump(height);
        check(&backing,260,vec_scale(forward, -1));
        REQUIRE(backing.bay.lifts[size_t(Depot::Central)].truck.speed < -1.);
        check(&backing,200,up);
        REQUIRE(!backing.bay.lifts[size_t(Depot::Central)].truck.speed);
    }

    auto s = update(pump(2.25),{.wheel=-2});
    REQUIRE(!s.bay.lifts[size_t(Depot::Central)].truck.speed && prepare(s).truckLimitKmh < 4);
    s = fly(s,300,{.thrustAxes=forward,.fine=true});
    auto slow = prepare(s);
    REQUIRE(slow.bay.creep && slow.bay.travelSetting == 3);
    auto corner = fly(s,640,{.thrustAxes=vec_add(forward, right),.fine=true});
    REQUIRE(corner.bay.lifts[size_t(Depot::Central)].truck.heading > .8 && corner.bay.lifts[size_t(Depot::Central)].tip == Tip{});
    REQUIRE(std::abs(slow.bay.truck.speed-.36) < .01 && slow.truckLimitKmh < 1.3);
    s = fly(s,250,{.thrustAxes=forward});
    REQUIRE(!prepare(s).bay.creep && std::abs(s.bay.lifts[size_t(Depot::Central)].truck.speed-1.08) < .01);
    auto lower = update(s,{.wheel=-100});
    REQUIRE(lower.bay.lifts[size_t(Depot::Central)].travelSetting == 1 && lower.bay.lifts[size_t(Depot::Central)].truck.speed > 1.);
    REQUIRE(update(s,{.wheel=100}).bay.lifts[size_t(Depot::Central)].travelSetting == 5);
    REQUIRE(update(s,{.zoomWheel=1}).bay.lifts[size_t(Depot::Central)].travelSetting == 3);
    auto phone = update(s,{.phone=PhoneAction::Toggle});
    REQUIRE(update(phone,{.wheel=1}).bay.lifts[size_t(Depot::Central)].travelSetting == 3);
    auto empty = update(opening(),{.wheel=-4});
    REQUIRE(prepare(empty).truckLimitKmh > 2 && prepare(empty).truckLimitKmh < 2.1);
}

static void stability() {
    auto pickIron = [](double reach) {
        auto s = opening();
        auto &iron = s.bay.pallets[3];
        // Test tipping beside the wall, clear of the overhead shelf beam.
        iron.position.z = 13.45;
        // Leave room behind the counterweight for the recovery manoeuvre.
        s.bay.pools[size_t(Depot::Central)].spare->truck.position = liftStand;
        s.bay.lifts[size_t(Depot::Central)].truck.position = vec_sub(iron.position, vec_scale(right, reach));
        s.bay.lifts[size_t(Depot::Central)].truck.heading = iron.angle;
        return fly(s, 720, {.rotation = vec_scale(up, -1)});
    };
    auto steady = pickIron(forkReach);
    REQUIRE(carrying(steady.bay, Depot::Central) && !steady.bay.lifts[size_t(Depot::Central)].tip.angle);
    auto nose = pickIron(forkReach + .32);
    const auto &lift = nose.bay.lifts[size_t(Depot::Central)];
    REQUIRE(lift.tip.grounded && !lift.tip.side && lift.tip.angle > 20 * rad);
    Vec edge = transformPoint(liftPose(lift), vec_add(vec_add(nose.bay.pallets[3].position, vec_scale(right, .73)), vec_scale(up, 1.6)));
    REQUIRE(edge.x <= 9.5 && edge.x > 9.49);
    REQUIRE(prepare(nose).pallets[3].position == transformPoint(liftPose(lift), nose.bay.pallets[3].position));
    REQUIRE(fly(nose, 120, {vec_add(forward, right)}).bay.lifts[size_t(Depot::Central)].truck.heading == lift.truck.heading);
    auto recovered = fly(nose, 480, {.rotation = up});
    REQUIRE(recovered.bay.lifts[size_t(Depot::Central)].tip == Tip{} && !carrying(recovered.bay,Depot::Central));
    REQUIRE(fly(recovered, 120, {vec_scale(forward, -1)}).bay.lifts[size_t(Depot::Central)].truck.speed < 0);

    auto turnWithPump = [](double height, int direction, int ticks) {
        auto s = opening();
        auto &lift = s.bay.lifts[size_t(Depot::Central)];
        lift.truck.position = {-2. * direction,0,8};
        lift.truck.speed = 1.8;
        lift.lift = height;
        s.bay.pallets[0] = {vec_add(vec_add(lift.truck.position, vec_scale(forward, forkReach)), vec_scale(up, (height-slot))), 0, Support::Forks};
        return fly(s, ticks, {vec_add(forward, vec_scale(right, direction))});
    };
    for (int side : {-1,1}) {
        auto low = turnWithPump(.25, side, 660);
        REQUIRE(!low.bay.lifts[size_t(Depot::Central)].tip.angle && low.bay.lifts[size_t(Depot::Central)].truck.speed > 1.7);
        auto high = turnWithPump(2.25, side, 660);
        auto &down = high.bay.lifts[size_t(Depot::Central)];
        REQUIRE(onSide(down) && down.tip.side == -side && !down.truck.speed);
        REQUIRE(std::abs(prepare(high).viewRight.y) > .95);
        REQUIRE(fly(high, 120, {forward,up}).bay.lifts[size_t(Depot::Central)] == down);
        REQUIRE(update(high, {.seat = true}).ground.place == Place::Foot);
        REQUIRE(!update(high, {.reset = true}).bay.lifts[size_t(Depot::Central)].tip.angle);
    }
    auto fall = turnWithPump(2.25, 1, 510);
    REQUIRE(!onSide(fall.bay.lifts[size_t(Depot::Central)]) && fall.bay.lifts[size_t(Depot::Central)].tip.angle > 60 * rad);
    fall = update(fall, {.seat = true});
    REQUIRE(fall.ground.place == Place::Foot && onSide(fly(fall, 180).bay.lifts[size_t(Depot::Central)]));
}

static void hydraulics() {
    State start = opening();
    Controls raise{.rotation = vec_scale(up, -1)}, lower{.rotation = up};
    auto tap = update(start, raise);
    REQUIRE(tap.bay.lifts[size_t(Depot::Central)].liftSpeed > 0 && tap.bay.lifts[size_t(Depot::Central)].liftSpeed < .1);
    auto free = fly(start, 60, raise);
    REQUIRE(free.bay.lifts[size_t(Depot::Central)].liftSpeed > .68);
    auto stop = fly(free, 90);
    REQUIRE(stop.bay.lifts[size_t(Depot::Central)].lift > free.bay.lifts[size_t(Depot::Central)].lift && stop.bay.lifts[size_t(Depot::Central)].lift < free.bay.lifts[size_t(Depot::Central)].lift + .05);
    REQUIRE(stop.bay.lifts[size_t(Depot::Central)].liftSpeed == 0 && fly(stop, 60).bay == stop.bay);
    REQUIRE(update(free, lower).bay.lifts[size_t(Depot::Central)].liftSpeed > 0);
    REQUIRE(fly(free, 24, lower).bay.lifts[size_t(Depot::Central)].liftSpeed < 0);

    auto loaded = start;
    loaded.bay.lifts[size_t(Depot::Central)].truck.position.z = loaded.bay.pallets[0].position.z + forkReach;
    loaded = fly(loaded, 60, raise);
    REQUIRE(loaded.bay.pallets[0].support == Support::Forks && loaded.bay.lifts[size_t(Depot::Central)].liftSpeed < free.bay.lifts[size_t(Depot::Central)].liftSpeed);
    REQUIRE(loaded.bay.lifts[size_t(Depot::Central)].lift < free.bay.lifts[size_t(Depot::Central)].lift);
    REQUIRE(fly(loaded, 60).bay.pallets[0].position.y == fly(loaded, 60).bay.lifts[size_t(Depot::Central)].lift - slot);
    auto top = fly(loaded, 600, raise);
    REQUIRE(top.bay.lifts[size_t(Depot::Central)].lift == 2.25 && top.bay.lifts[size_t(Depot::Central)].liftSpeed == 0);
    auto bottom = fly(top, 600, lower);
    REQUIRE(bottom.bay.lifts[size_t(Depot::Central)].lift == .09 && bottom.bay.lifts[size_t(Depot::Central)].liftSpeed == 0);
    REQUIRE(bottom.bay.pallets[0].support == Support::Floor && bottom.bay.pallets[0].position.y == 0);
    REQUIRE(update(free, {.reset = true}).bay == start.bay);
}

static void warehouse() {
    auto s = fly(update(dispatch(), {.wheel = 20}), 140, {.thrustAxes = up});
    s = fly(s, 800);
    REQUIRE(s.phase == Phase::Crashed && s.job == Job::Dispatch);
    s = fly(s, 360);
    REQUIRE(driving(s) && prepare(s).loadStatus == LoadStatus::Waiting);
    REQUIRE(prepare(s).phoneDocked && !s.phone.held && !prepare(s).orderClosed);
    s = update(s, {.phone = PhoneAction::Toggle});
    REQUIRE(s.phone.held);
    s = update(s, {.phone = PhoneAction::Toggle});
    REQUIRE(!s.phone.held && prepare(s).phoneDocked);
    auto home = s;
    auto away = fly(s, 230, {.thrustAxes = vec_add(forward, right)});
    REQUIRE(away.bay.lifts[size_t(Depot::Central)].truck.position.x > 0 && away.bay.lifts[size_t(Depot::Central)].truck.heading > 0);
    REQUIRE(fly(away, 1, {.reset = true}).bay == home.bay);
    // Empty lift outside the pockets must leave the pallet behind.
    auto raised = fly(s, 200, {.rotation = vec_scale(up, (-1))});
    REQUIRE(raised.bay.pallets[0].support == Support::Floor);
    REQUIRE(raised.bay.pallets[0].position == s.bay.pallets[0].position);
    auto over = fly(fly(s, 400, {.rotation = vec_scale(up, (-1))}), 400, {.thrustAxes = forward});
    over = fly(over, 400, {.rotation = up});
    REQUIRE(over.bay.lifts[size_t(Depot::Central)].lift > 1.6 && over.bay.pallets[0].support == Support::Floor);
    s = fly(s, 400, {.thrustAxes = forward});
    REQUIRE(prepare(s).loadStatus == LoadStatus::Aligned);
    auto before = s.bay.pallets[0].position;
    s = fly(s, 70, {.rotation = vec_scale(up, (-1))});
    REQUIRE(s.bay.pallets[0].support == Support::Forks && s.bay.pallets[0].position.z == before.z);
    auto cameras = prepare(s).liftCameras.value();
    REQUIRE(cameras.leftTip.z < s.bay.pallets[0].position.z - .73);
    REQUIRE(cameras.mast.y > s.bay.pallets[0].position.y + 1.58);
    auto lowered = fly(s, 70, {.rotation = up});
    REQUIRE(lowered.bay.pallets[0].support == Support::Floor && lowered.bay.pallets[0].position == before);
    s = fly(s, 1400, {.thrustAxes = forward});
    REQUIRE(s.bay.pallets[0].position.z > hatch && s.bay.pallets[0].support == Support::Forks);
    s = fly(s, 200, {.rotation = vec_scale(up, (-1))});
    auto partial = fly(s, 120, {.thrustAxes = forward});
    REQUIRE(partial.bay.pallets[0].position.z < hatch + .73 && partial.bay.pallets[0].position.z > hatch - .73);
    partial = fly(partial, 300, {.rotation = up});
    REQUIRE(partial.bay.pallets[0].position.y >= deck && partial.bay.pallets[0].support == Support::Forks);
    s = fly(s, 350, {.thrustAxes = forward});
    REQUIRE(prepare(s).loadStatus == LoadStatus::AtHatch);
    s = fly(s, 300, {.rotation = up});
    REQUIRE(prepare(s).loadStatus == LoadStatus::OnDeck);
    REQUIRE(s.bay.pallets[0].position.y == deck && !prepare(s).orderClosed);
    auto loaded = s.bay.pallets[0].position;
    s = fly(s, 300, {.thrustAxes = vec_scale(forward, (-1))});
    REQUIRE(s.bay.lifts[size_t(Depot::Central)].truck.position.z > hatch + 4 && s.bay.pallets[0].position == loaded);
    s = fly(s, 400, {.thrustAxes = up});
    s = update(s, {.seat = true});
    REQUIRE(s.ground.place == Place::Foot);
    for (int i = 0; i < 900 && s.ground.feet.z > -5.6; ++i) s = update(s, {.thrustAxes = forward});
    Controls lock{};
    lock.clicks.set(size_t(Switch::PalletLever));
    s = update(s, lock);
    s = fly(s,clampTicks);
    REQUIRE(prepare(s).loadStatus == LoadStatus::Secured && !prepare(s).orderClosed);
    Controls shut{};
    shut.clicks.set(size_t(Switch::CloseHatch));
    s = fly(update(s, shut), doorTime);
    REQUIRE(!prepare(s).orderClosed && s.phone == home.phone);
    REQUIRE(s.job == Job::Dispatch && !s.ground.shutter.travel);
    Controls board{};
    board.clicks.set(size_t(Switch::OpenStair));
    REQUIRE(update(s, board).ground.airstair.open);
    auto restarted = update(s, {.restart = true});
    REQUIRE(restarted.job == Job::Dispatch && restarted.tick == s.tick + 1);
}

int main() {
    phone();
    vehicleAccess();
    verticalLift();
    liftSettings();
    fullPowerApproach();
    fuel();
    blackout();
    firstRun();
    approaches();
    freeLook();
    orbitCamera();
    liftCameras();
    groundVehicles();
    brakingPitch();
    seatedDriver();
    loadedDriving();
    stability();
    hydraulics();
    warehouse();
    std::puts("Dispatch and warehouse checks passed");
}
