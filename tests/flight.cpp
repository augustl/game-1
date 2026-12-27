#include "prepare.hpp"
#include "transfer.hpp"
#include "simulation.hpp"
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <type_traits>

// These records travel by value with each snapshot.
static_assert(std::is_trivially_copyable_v<Vehicle>);
static_assert(std::is_trivially_copyable_v<Pallet>);
static_assert(std::is_trivially_copyable_v<Maintenance>);

#define CHECK(condition)                                                                               \
    do {                                                                                               \
        if (!(condition)) {                                                                            \
            std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition);                          \
            std::exit(1);                                                                              \
        }                                                                                              \
    } while (false)
constexpr double radius = practice.radius;
bool near(double a, double b, double eps = 1e-6) {
    return std::abs(a - b) < eps;
}
State airborne(double height) {
    State s{.throttle = 1, .actualThrottle = 1};
    s.position.y += height;
    s.phase = Phase::Flying;
    return s;
}
State burn(State s, Vec thrust, int ticks) {
    for (int i = 0; i < ticks; i++)
        s = update(s, {thrust});
    return s;
}

void physics() {
    CHECK(near(length(gravity(vec_scale(up, radius), practice)), g));
    CHECK(near(gravity(vec_scale(right, (2 * radius)), practice).x, -g / 4));
    CHECK(near(altitude(vec_scale(right, (radius + eyeHeight + 30)), practice), 30));
    State s{.throttle = 1, .actualThrottle = 1};
    CHECK(update(s, {}).phase == Phase::Parked);
    s.output.lift = 1; // Start at steady lift to isolate the gravity calculation.
    auto hop = burn(s, up, 120);
    CHECK(s.tick == 0 && near(altitude(hop.position, practice), 1.22625, .001));
    CHECK(near(hop.velocity.y, 2.4525, .001) && near(hop.load, 1.25));
    auto coast = burn(hop, {}, 35);
    CHECK(near(coast.velocity.y, -.029, .002) && coast.load == 0);
    CHECK(burn(coast, {}, 180).phase == Phase::Crashed);
    auto descent = burn(coast, {}, 25);
    auto brake = burn(descent, up, 119);
    CHECK(brake.phase == Phase::Flying);
    CHECK(burn(brake, {}, 240).phase == Phase::Parked);

    auto flying = airborne(500);
    flying.velocity = {23, 0, 0};
    CHECK(near(burn(flying, {}, 12).velocity.x, 23, 1e-5));
    CHECK(near(burn(flying, {}, 12).load, 0));
    auto fast = airborne(500);
    fast.velocity.z = -10000;
    fast.output.main = 1;
    CHECK(burn(fast, forward, 120).velocity.z < -10053);
    auto spin = airborne(500);
    spin.rate.y = 90 * rad;
    spin.velocity.x = 120;
    spin = burn(spin, {}, 120);
    CHECK(near(spin.rate.y, 90 * rad) && near(rotate(spin.attitude, forward).x, -1));
    CHECK(near(spin.velocity.x, 120, .002));
    // A circular orbit should return to its starting point after one revolution.
    auto orbit = airborne(70000);
    const double r = orbit.position.y;
    orbit.velocity.x = std::sqrt(g * radius * radius / r);
    int ticks = int(std::round(2 * std::numbers::pi * r / orbit.velocity.x / dt));
    auto end = burn(orbit, {}, ticks);
    CHECK(near(length(end.position), r, .001));
    CHECK(length(vec_sub(end.position, orbit.position)) < 10);
}

void seatedPilot() {
    auto idle = airborne(500);
    idle.velocity = vec_scale(forward, 250);
    auto freeFall = burn(idle, {}, 60);
    CHECK(freeFall.rider == SeatedBody{});
    auto inverted = idle;
    inverted.attitude = turn(vec_scale(forward, (180*rad)));
    CHECK(burn(inverted,{},60).rider == SeatedBody{});
    auto negative = burn(idle,vec_scale(up, -1),80);
    CHECK(negative.rider.compression < 0 && negative.rider.compression >= -.038);
    CHECK(prepare(negative).eye.y > negative.position.y);
    CHECK(prepare(negative).player.harness > .99);
    auto walking = update(idle,{.seat=true});
    CHECK(walking.ground.place == Place::Foot && walking.position.z < idle.position.z);
    walking.cabLook = {};
    walking = burn(walking,vec_scale(forward, -1),60);
    auto coast = burn(idle,{},61);
    CHECK(!prepare(walking).showWarehouse && !prepare(walking).liftCameras);
    CHECK(walking.position == coast.position && walking.velocity == coast.velocity);
    CHECK(walking.output == coast.output && walking.ground.feet.z > pilotSeat.z);
    auto pushed = burn(idle, forward, 60);
    auto seated = prepare(pushed);
    CHECK(pushed.rider.lean.x > 0 && length(pushed.rider.lean) <= 2.5 * rad + 1e-9);
    CHECK(seated.eye.z > pushed.position.z && seated.eye.y < pushed.position.y);
    CHECK(seated.viewForward.y > prepare(idle).viewForward.y);
    CHECK(length(vec_sub(seated.eye, pushed.position)) < .03);
    auto chase = prepare(pushed, View::Chase);
    CHECK(chase.eye.z > pushed.position.z && chase.eye.y > pushed.position.y);
    CHECK(chase.viewForward.z < 0 && chase.viewForward.y < 0);
    CHECK(chase.hud == seated.hud && !chase.phoneDocked);
    CHECK(cockpitHit(chase, -523 * cockpitScale, 296 * cockpitScale) == Switch::None);
    auto turned = pushed;
    turned.attitude = turn(vec_scale(up, (90 * rad)));
    turned.cabLook.x = 1.;
    auto rotated = prepare(turned, View::Chase);
    CHECK(near(length(vec_sub(rotated.chaseOffset, chase.chaseOffset)), 0));
    CHECK(near(rotated.viewForward.x, chase.viewForward.z));
    CHECK(length(burn(pushed, {}, 180).rider.lean) < 1e-6);
    auto braking = idle;
    braking.reverser.reverseSelected = true;
    CHECK(burn(braking, forward, 60).rider.lean.x < 0);
    auto lift = burn(idle, up, 60);
    CHECK(lift.rider.compression > 0 && prepare(lift).eye.y < lift.position.y);
    CHECK(update(pushed, {.reset = true}).rider == SeatedBody{});
}

void engineResponse() {
    auto s = airborne(2500);
    s.throttle = s.actualThrottle = 0;
    auto set = update(s, {.wheel = 20});
    auto panel = prepare(set);
    CHECK(panel.throttle == 1 && panel.actualThrottle > 0 && panel.actualThrottle < .05);
    CHECK(set.output == EngineOutput{} && set.load == 0);
    // Count the command tick. The actuator crosses 90% after 2.53 s up or 2.07 s down.
    CHECK(near(burn(set, {}, 119).actualThrottle, .5971, .001));
    CHECK(burn(set, {}, 302).actualThrottle < .9);
    CHECK(burn(set, {}, 303).actualThrottle >= .9);
    auto ready = burn(set, {}, 960);
    CHECK(ready.actualThrottle == 1 && ready.output == EngineOutput{});

    auto start = update(ready, {vec_add(vec_add(forward, up), right)});
    CHECK(start.output.jets == right && start.output.main > 0);
    CHECK(start.output.main < start.output.lift && start.output.lift < .1);
    auto rising = burn(start, vec_add(forward, up), 29);
    CHECK(rising.output.jets == Vec{} && near(rising.output.main, .65, .01));
    CHECK(near(rising.output.lift, .92, .01));
    CHECK(near(rising.load, std::hypot(5.5 * rising.output.main, 1.25 * rising.output.lift)));
    auto full = burn(rising, vec_add(forward, up), 180);
    CHECK(full.output.main == 1 && full.output.lift == 1);
    auto reduced = update(full, {.thrustAxes = vec_add(forward, up), .wheel = -16});
    CHECK(near(reduced.throttle, .2) && reduced.actualThrottle > .9 && reduced.actualThrottle < 1);
    CHECK(reduced.output.main < 1 && reduced.output.main > reduced.actualThrottle);
    auto cut = update(reduced, {});
    CHECK(cut.actualThrottle > .9 && cut.output.lift < .8);
    CHECK(burn(reduced, {}, 247).actualThrottle > .28);
    CHECK(burn(reduced, {}, 248).actualThrottle <= .28);
    auto steady = burn(reduced, vec_add(forward, up), 840);
    CHECK(near(steady.output.main, .2) && near(steady.output.lift, .2));
    auto closing = update(steady, {.thrustAxes = vec_add(forward, up), .wheel = -20});
    CHECK(closing.throttle == 0 && closing.actualThrottle > 0);
    CHECK(closing.output.main > 0 && closing.output.lift > 0);
    auto closed = burn(closing, vec_add(forward, up), 720);
    CHECK(closed.actualThrottle == 0 && closed.output == EngineOutput{});
    auto released = update(steady, {});
    CHECK(released.output.main < .2 && released.output.main > released.output.lift);
    CHECK(released.output.lift > 0 && released.velocity.z < steady.velocity.z);
    CHECK(burn(released, {}, 48).output == EngineOutput{});
    auto reset = update(rising, {.reset = true});
    CHECK(reset.actualThrottle == 0 && reset.throttle == 0 && reset.output == EngineOutput{});
}

void thrusters() {
    auto s = airborne(500);
    // Each engine delivers its full rated force during a steady combined burn.
    auto running = s;
    running.output = {.main = 1, .lift = 1};
    auto combined = update(running, {vec_add(vec_add(up, forward), right)});
    Vec thrustG = vec_scale((vec_sub(combined.velocity, update(s, {}).velocity)), (1 / (g * dt)));
    CHECK(near(thrustG.x, .1) && near(thrustG.y, 1.25) && near(thrustG.z, -5.5));
    CHECK(near(combined.load, std::hypot(5.5, 1.25, .1)));
    for (double setting : {0., .13, 1.}) {
        s.throttle = s.actualThrottle = setting;
        for (Vec axis : {right, vec_scale(right, -1), vec_scale(forward, -1), vec_scale(up, -1)}) {
            State fired = update(s, {axis});
            CHECK(near(fired.load, .1));
            CHECK(near(dot(vec_sub(fired.velocity, update(s, {}).velocity), axis), .1 * g * dt));
            auto panel = prepare(fired).hud.engines;
            CHECK(panel.jetLevel == 1 && !panel.zeroThrottle);
        }
        for (Vec axis : {forward, vec_scale(forward, -1), right, vec_scale(right, -1)}) {
            auto fine = update(s, {.thrustAxes = axis, .fine = true});
            CHECK(near(fine.load, .02) && fine.output.main == 0);
            auto panel = prepare(fine).hud.engines;
            CHECK(near(panel.jetLevel, .2) && !panel.zeroThrottle);
        }
        CHECK(near(update(s, {.thrustAxes = vec_scale(up, -1), .fine = true}).load, .1));
        auto yaw = update(s, {.rotation = up});
        CHECK(near(yaw.rate.y, s.ship.type.angularAccel * dt));
        CHECK(!prepare(yaw).hud.engines.zeroThrottle);
        auto mixed = burn(s, vec_add(vec_add(up, forward), right), 210);
        CHECK(mixed.output.lift == setting && mixed.output.main == setting);
        CHECK(mixed.output.jets == right);
        CHECK(prepare(mixed).hud.engines.zeroThrottle == (setting == 0));
    }
    s.output.lift = 1;
    auto fineLift = update(s, {.thrustAxes = up, .fine = true});
    CHECK(near(fineLift.load, 1.25) && prepare(fineLift).fine);
    s.output = {};
    s.throttle = s.actualThrottle = .8;
    CHECK(near(burn(s, up, 240).load, 1));
    CHECK(near(burn(s, forward, 240).load, 4.4));
    s.throttle = .75;
    CHECK(!prepare(s).hud.canLift);
    s.throttle = s.actualThrottle = 1;
    s.output.main = 1;
    s.attitude = turn(vec_scale(up, (90 * rad)));
    CHECK(near(update(s, {forward}).velocity.x, -5.5 * g * dt));
    s.velocity.y = -10;
    s.output = {.lift = 1};
    CHECK(near(*prepare(s).hud.stop, 50 / (1.25 * g - length(gravity(s.position, practice)))));

    // Stop commanding torque, coast, then counter the original burn.
    for (Vec axis : {up, forward, right}) {
        auto ship = airborne(500);
        for (int i = 0; i < 120; i++)
            ship = update(ship, {.rotation = axis});
        CHECK(near(dot(ship.rate, axis), 7.2 * rad));
        const auto coast = burn(ship, {}, 120);
        CHECK(coast.rate == ship.rate && coast.attitude != ship.attitude);
        ship = coast;
        for (int i = 0; i < 120; i++)
            ship = update(ship, {.rotation = vec_scale(axis, -1)});
        CHECK(near(length(ship.rate), 0));
    }
}

static Scene firing(const State &s, Vec axes, Vec rotation, bool fine = false) {
    return prepare(update(s, {.thrustAxes = axes, .rotation = rotation, .fine = fine}), View::Chase);
}

void exhaust() {
    auto s = airborne(500);
    auto strafe = firing(s, right, {});
    auto yaw = firing(s, {}, up);
    auto pitch = firing(s, {}, right);
    auto roll = firing(s, {}, vec_scale(forward, -1));
    auto trim = firing(s, vec_add(forward, right), {}, true);
    auto down = firing(s, vec_add(vec_scale(up, -1), vec_scale(forward, -1)), {});
    for (int i = 0; i < 4; ++i) {
        bool port = i < 2, aft = i % 2;
        CHECK(strafe.vents[i].x == (port ? 1 : 0));
        CHECK(near(yaw.vents[i].x, port == aft ? 1 : 0));
        CHECK(near(pitch.vents[i].y, aft ? 1 : -1));
        CHECK(near(roll.vents[i].y, port ? 1 : -1));
        CHECK(near(trim.vents[i].x, port ? .2 : 0));
        CHECK(near(trim.vents[i].z, aft ? .2 : 0));
        CHECK(down.vents[i].y == 1 && down.vents[i].z == (aft ? 0 : 1));
    }
    auto turning = update(s, {.rotation = up});
    auto coasting = prepare(update(turning, {}), View::Chase);
    CHECK(coasting.rates.y > 0);
    for (auto vent : coasting.vents) CHECK(vent == Vec{});
    s.phase = Phase::Parked;
    for (auto vent : firing(s, {}, up).vents) CHECK(vent == Vec{});
}

static double launchDensity(State start, Depot site, double x, double z) {
    start.attitude = terminalFrame(site);
    start.position = vec_scale(unit(rotate(start.attitude, {x, moon.radius, z})), (moon.radius + eyeHeight));
    return prepare(burn(start, up, 10)).dust.waves[0].density;
}

void lunarDust() {
    auto s = dispatch();
    CHECK(!prepare(burn(s, up, 40)).dust.count); // Zero throttle.
    s.throttle = s.actualThrottle = .2;
    CHECK(!prepare(burn(s, forward, 10)).dust.count); // Level main exhaust.
    CHECK(!prepare(burn(airborne(0), up, 10)).dust.count); // Atmosphere.
    auto empty = s;
    empty.fuelKg = 0;
    CHECK(!prepare(burn(empty, up, 10)).dust.count);
    auto reverse = s;
    reverse.reverser.reverseSelected = true;
    CHECK(prepare(burn(reverse, forward, 10)).dust.count == 2);

    auto away = s;
    away.phase = Phase::Flying;
    away.position.y += 50;
    CHECK(!prepare(burn(away, up, 10)).dust.count);
    away.position.y -= 45;
    auto high = prepare(burn(away, up, 10)).dust;
    auto pad = prepare(burn(s, up, 10)).dust;
    CHECK(pad.count == 2 && high.count == 2);
    CHECK(high.waves[0].density < pad.waves[0].density);
    away.attitude = turn(vec_scale(right, (180 * rad)));
    CHECK(!prepare(burn(away, up, 10)).dust.count);

    for (Depot site : {Depot::Central, Depot::NorthRidge}) {
        // The same attitude over a curved surface changes bell clearance slightly.
        CHECK(near(launchDensity(s, site, 32, 0), pad.waves[0].density, .0001));
        CHECK(near(launchDensity(s, site, 0, 54), pad.waves[0].density, .0001));
        CHECK(launchDensity(s, site, 64, 0) > 3 * pad.waves[0].density);
    }

    // A short burn leaves a pair of expanding rings. Neither a change of
    // view nor moving the ship carries the strike points along with it.
    auto pulse = burn(burn(s, up, 8), {}, 40);
    CHECK(!pulse.output.lift);
    auto here = prepare(pulse);
    CHECK(here.dust.count == 2);
    CHECK(near(length(vec_sub(here.dust.waves[0].centre, here.dust.waves[1].centre)), 6.24, .001));
    auto centre = [](const Scene &view) {
        const auto &dust = view.dust;
        Vec q = dust.waves[0].centre;
        return vec_add(vec_add(vec_add(view.eye, vec_scale(dust.east, q.x)), vec_scale(dust.vertical, q.y)), vec_scale(cross(dust.east, dust.vertical), q.z));
    };
    CHECK(length(vec_sub(centre(here), centre(prepare(pulse, View::Chase)))) < 1e-6);
    auto later = burn(pulse, {}, 120);
    later.position = vec_add(later.position, vec_scale(right, 8));
    auto cloud = prepare(later);
    CHECK(cloud.dust.count == 2);
    CHECK(near(cloud.dust.waves[0].radius - here.dust.waves[0].radius, 10));
    CHECK(near(centre(here).x, centre(cloud).x, .001));
    CHECK(centre(cloud).y > centre(here).y);
    auto falling = prepare(burn(pulse, {}, 310));
    CHECK(falling.dust.count == 2 && centre(falling).y < centre(cloud).y);
    CHECK(!prepare(burn(pulse, {}, 480)).dust.count);
    CHECK(!prepare(update(pulse, {.reset = true})).dust.count);
}

void reversers() {
    auto s = airborne(1500);
    s.velocity = vec_scale(forward, 42);
    auto firing = update(s, {.thrustAxes = forward, .toggleReverser = true});
    CHECK(firing.reverser == Reverser{} && firing.load > 0);
    firing = burn(firing, forward, 60);
    s = update(firing, {.toggleReverser = true});
    CHECK(prepare(s).hud.engines.mode == "SPOOL DOWN");
    CHECK(prepare(s, View::Chase).reverserExtension == 0);
    CHECK(s.output.main > 0 && s.output.main < firing.output.main);
    auto jets = update(s, {.thrustAxes = vec_add(vec_add(vec_scale(forward, -1), right), up), .toggleReverser = true});
    CHECK(jets.reverser.reverseSelected && jets.output.lift > 0);
    CHECK(jets.output.jets == vec_add(right, vec_scale(forward, -1)));
    for (int i = 0; i < 48 && s.output.main > 0; ++i) {
        CHECK(s.reverser.ticksLeft == 120);
        s = update(s, {forward});
    }
    CHECK(prepare(s).hud.engines.mode == "DEPLOYING" && s.reverser.ticksLeft == 119);
    CHECK(near(prepare(burn(s, forward, 59), View::Chase).reverserExtension, .5));
    CHECK(near(update(s, {.thrustAxes = forward, .fine = true}).load, .02));
    s = burn(s, forward, 119);
    CHECK(s.output.main == 0 && s.load == 0 && s.reverser.ticksLeft == 0);
    CHECK(prepare(s).hud.engines.mode == "REV DEPLOYED");
    CHECK(prepare(s, View::Chase).reverserExtension == 1);
    auto braking = update(s, {forward});
    CHECK(braking.load > 0 && braking.load < 1.25);
    CHECK(near(braking.velocity.z - update(s, {}).velocity.z, braking.load * g * dt));
    braking = burn(braking, forward, 210);
    CHECK(near(braking.load, 1.25));
    auto h = prepare(braking).hud;
    CHECK(h.engines.output.main == -1 && h.motion.z < 0 && h.motion.y < 0);
    auto idle = update(burn(update(s, {.wheel = -20}), {}, 780), {forward});
    CHECK(prepare(idle).hud.engines.zeroThrottle && idle.load == 0);
    auto trim = update(idle, {.thrustAxes = forward, .fine = true});
    CHECK(!prepare(trim).hud.engines.zeroThrottle && near(trim.output.jets.z, -.2));
    CHECK(near(update(idle, {vec_scale(forward, -1)}).load, .1));
    CHECK(update(braking, {.thrustAxes = forward, .toggleReverser = true}).reverser == s.reverser);
    auto aft = update(s, {vec_scale(forward, -1)});
    CHECK(near(aft.load, .1) && aft.velocity.z > s.velocity.z);
    CHECK(prepare(aft).hud.engines.jetLabel == "AFT" && aft.output.main == 0);
    for (double sign : {-1., 1.}) {
        auto fine = update(s, {.thrustAxes = vec_scale(forward, sign), .fine = true});
        CHECK(near(fine.load, .02) && near(fine.output.jets.z, -.2 * sign));
        CHECK(fine.output.main == 0);
    }
    auto partial = update(s, {.thrustAxes = forward, .wheel = -10});
    partial = burn(partial, forward, 720);
    CHECK(near(partial.load, .625) && near(partial.output.main, -.5));
    CHECK(update(partial, {}).output.main < 0);
    s = update(burn(partial, {}, 48), {.toggleReverser = true});
    CHECK(prepare(s).hud.engines.mode == "RETRACTING");
    CHECK(near(prepare(burn(s, forward, 59), View::Chase).reverserExtension, .5));
    s = burn(s, forward, 119);
    CHECK(prepare(s, View::Chase).reverserExtension == 0);
    CHECK(s.load == 0 && s.reverser == Reverser{});
    CHECK(near(burn(s, forward, 210).load, 2.75));
    auto reset = update(braking, {.reset = true});
    CHECK(reset.throttle == 0 && reset.reverser == Reverser{});
}

State turnAround(State s) {
    // Five seconds of yaw, five seconds of counter-yaw. Maintain lift.
    for (int i = 0; i < 1200; i++)
        s = update(s, {.thrustAxes = up, .rotation = vec_scale(up, (i < 600 ? 1 : -1))});
    CHECK(near(length(s.rate), 0));
    return s;
}

void approaches() {
    auto s = airborne(.005);
    s.velocity = {1, -1, 0};
    CHECK(update(s, {}).phase == Phase::Parked);
    s.velocity.x = 2.5;
    CHECK(update(s, {}).phase == Phase::Crashed);
    s.velocity.x = 0;
    s.attitude = turn(vec_scale(forward, (13 * rad)));
    auto crash = update(s, {});
    CHECK(crash.phase == Phase::Crashed);
    CHECK(update(crash, {.reset = true}).phase == Phase::Parked);

    s = airborne(.005);
    s.velocity = {0, -1, 0};
    s.rate.y = 360 * rad;
    CHECK(update(s, {}).phase == Phase::Crashed);

    // A slow yaw is safe until drift pushes one side of the gear over the limit.
    s.rate.y = .3;
    auto gentle = update(s, {});
    CHECK(gentle.phase == Phase::Parked);
    CHECK(near(gentle.impactDrift, .3 * std::hypot(4.34, 1.7)));
    // The gear touches down just before 5 ms, partway through the tick.
    CHECK(near(rotate(gentle.attitude, forward).x, -.3 * .00488, .00001));
    s.velocity.z = -.85;
    auto skid = update(s, {});
    CHECK(skid.phase == Phase::Crashed && prepare(skid).drift > safeDrift);
    // Turn the wider gear axis into the drift and the same approach is safe.
    s.attitude = turn(vec_scale(up, (90 * rad)));
    CHECK(update(s, {}).phase == Phase::Parked);

    // Rolling drives one side down too fast even with little sideways motion.
    s.attitude = {};
    s.velocity = {0, -2, 0};
    s.rate = vec_scale(forward, .3);
    auto roll = update(s, {});
    CHECK(roll.phase == Phase::Crashed && roll.impactDrift < safeDrift);
    CHECK(prepare(roll).sink > safeSink && roll.impactTilt < safeTilt);

    auto mast = airborne(4);
    mast.position.x = beacon.x;
    mast.position.z = beacon.y;
    CHECK(update(mast, {}).phase == Phase::Crashed);
    mast.position.y += 1;
    CHECK(update(mast, {}).phase == Phase::Flying);

    // Climb, hold 80% lift and use the main engine for both acceleration and braking.
    s = burn({.throttle = 1, .actualThrottle = 1}, up, 240);
    s = burn(update(s, {.thrustAxes = up, .wheel = -4}), up, 239);
    s = burn(s, {}, 72);
    for (int leg = 0; leg < 2; ++leg) {
        s = burn(s, vec_add(up, forward), 440);
        s = turnAround(s);
        s = burn(s, vec_add(up, forward), 440);
        s = burn(s, up, 48);
        if (leg == 0) CHECK(prepare(s).hud.padDistance > 2000);
        CHECK(prepare(s).hud.speed < 2);
    }
    std::printf("final z %.3f speed %.3f alt %.3f\n", s.position.z, s.velocity.z,
                altitude(s.position, practice));
    CHECK(prepare(s).hud.onPad);
    CHECK(prepare(s).hud.speed < 2);
    s = update(s, {.wheel = 4});
    while (s.phase == Phase::Flying && s.tick < 9000) {
        const auto hud = prepare(s).hud;
        s = update(s, {hud.climb < -1 && *hud.stop + 1 > hud.clearance ? up : Vec{}});
    }
    CHECK(s.phase == Phase::Parked && prepare(s).hud.onPad);
}

void instruments() {
    auto sideways = airborne(400);
    sideways.velocity = {3, 2, 4};
    auto h = prepare(sideways).hud;
    CHECK(near(h.motion.x, .6) && near(h.motion.z, .8) && h.motion.y == 1);
    sideways.attitude = turn(vec_scale(up, (90 * rad)));
    h = prepare(sideways).hud;
    CHECK(near(h.motion.x, -.8) && near(h.motion.z, .6));
    sideways.velocity = {.01, -.01, 0};
    CHECK(prepare(sideways).hud.motion == Vec{});
    CHECK(stoppingDistance(10, 2) == 25);
    CHECK(!stoppingDistance(10, 0));
    // Compare the cold lift prediction with the height lost in a real burn.
    auto falling = airborne(300);
    falling.actualThrottle = 0;
    falling.velocity = vec_scale(up, -10);
    const double predicted = prepare(falling).hud.stop.value();
    CHECK(predicted > 50 / (.25 * g));
    auto stopped = falling;
    while (stopped.velocity.y < 0 && stopped.tick < 1200) stopped = update(stopped, {up});
    CHECK(stopped.phase == Phase::Flying && stopped.velocity.y >= 0);
    CHECK(near(falling.position.y - stopped.position.y, predicted, .1));

    State s = airborne(4);
    s.velocity = {0, -10, 0};
    CHECK(prepare(s).hud.warning == Warning::TooLow);
    s.throttle = .4;
    CHECK(prepare(s).hud.warning == Warning::NoBraking);
    s.attitude = turn(vec_scale(forward, (90 * rad)));
    CHECK(near(prepare(s).hud.bank, -90 * rad));
    CHECK(near(prepare(s).hud.clearance, 4));
    s.position = vec_scale(right, (radius + eyeHeight + 50));
    s.attitude = turn(vec_scale(forward, (90 * rad)));
    CHECK(near(prepare(s).hud.bank, 0));
    CHECK(near(prepare(s).hud.clearance, 50));
    CHECK(altitude(prepare(s, View::Chase).eye, practice) > 0);
    auto pitch = update(airborne(100), {.mouseX = 11, .mouseY = -100});
    CHECK(pitch.rate.x > 0 && pitch.rate.z == 0 && prepare(pitch).stickX == 0);
    auto roll = update(airborne(100), {.mouseX = -100, .mouseY = 12});
    CHECK(roll.rate.z > 0 && roll.rate.x == 0 && prepare(roll).stickY == 0);
    auto blend = update(pitch, {.mouseX = 9});
    CHECK(near(prepare(blend).stickX, 10. / 150) && blend.rate.z < 0);
    auto diagonal = update(blend, {.mouseX = 20});
    CHECK(near(prepare(diagonal).stickX, 40. / 150));
    CHECK(near(prepare(diagonal).stickY, -100. / 150));
    CHECK(near(update(diagonal, {.center = true}).rate.z, diagonal.rate.z));
    auto stick = update(airborne(100), {.mouseX = 50});
    auto held = update(stick, {});
    CHECK(near(held.rate.z, 2 * stick.rate.z));
    auto neutral = update(held, {.center = true});
    CHECK(near(held.rate.z, neutral.rate.z));
    auto impulse = update(airborne(100), {.mouseX = 50, .swapMode = true});
    CHECK(near(impulse.rate.z, update(impulse, {}).rate.z));
    CHECK(near(update(impulse, {.panY = 100}).rate.x, 0));
}

Controls click(Switch button) {
    Controls c{};
    c.clicks.set(size_t(button));
    return c;
}

static State holdStart(State s, int ticks) {
    for (int i = 0; i < ticks; ++i) s = update(s, {.heldButton = Switch::Start});
    return s;
}

void electricalPower() {
    auto s = coldStart();
    CHECK(!prepare(s).bus && !prepare(s).displays && prepare(s).busAmps == 0);
    CHECK(update(s, {.phone = PhoneAction::Toggle}).phone.held);
    s = update(s, click(Switch::Engines));
    s.throttle = .25;
    s = update(s, click(Switch::Head));
    s = update(s, click(Switch::Feed));
    s = burn(s, up, primeTicks);
    CHECK(!s.ground.engines && s.output == EngineOutput{} && !s.power.pressure);
    CHECK(!prepare(s).headlights && prepare(s).lightSwitches[0]);
    s = update(s, click(Switch::Battery));
    CHECK(prepare(s).headlights && prepare(s).onBattery && !prepare(s).displays);
    s = holdStart(s, startTicks);
    CHECK(s.power.pressure == primeTicks && !s.power.flow && !s.power.starter);
    s = update(s, click(Switch::Coolant));
    s = burn(s, {}, flowTicks);
    auto primed = s;
    s.bay.socket = false;
    s = holdStart(s, startTicks);
    CHECK(!prepare(s).fuelAvailable && !s.power.starter);
    s = primed;
    s = holdStart(s, startTicks - 1);
    CHECK(!cellOnline(s) && s.power.starter == startTicks - 1);
    s = burn(s, {}, startTicks / 2);
    CHECK(!s.power.starter);
    s = holdStart(s, startTicks);
    s = update(s, click(Switch::Battery));
    CHECK(cellOnline(s) && prepare(s).bus && !prepare(s).onBattery);
    s = update(s, click(Switch::Engines));
    s = burn(s, up, 520);
    CHECK(s.phase == Phase::Flying && !prepare(s).displays);
    s = update(s, click(Switch::Avionics));
    CHECK(prepare(s).displays);
    s = update(s, click(Switch::Gear));
    s = update(s, click(Switch::Coolant));
    CHECK(cellOnline(s)); // Residual flow keeps the contactor closed briefly.
    s = burn(s, {}, flowTicks / 8);
    CHECK(!busLive(s) && !s.ground.engines && !prepare(s).displays);
    CHECK(s.output == EngineOutput{});
    int travel = s.cockpit.retractionTicks;
    s = burn(s, {}, 10);
    CHECK(travel > 0 && s.cockpit.retractionTicks == travel);
    s = update(s, click(Switch::Battery));
    CHECK(prepare(s).onBattery && prepare(s).displays && s.cockpit.retractionTicks > travel);
    auto instruments = prepare(s).hud;
    CHECK(!instruments.taxiDisplay && instruments.director && !instruments.director->reverseAvailable);
    s = update(s, click(Switch::Coolant));
    s = burn(s, {}, flowTicks);
    CHECK(!cellOnline(s));
    s = holdStart(s, startTicks);
    CHECK(cellOnline(s) && !s.ground.engines && s.phase == Phase::Flying);
    s = update(s, click(Switch::Engines));
    CHECK(s.ground.engines);
    s = update(s, click(Switch::Stop));
    CHECK(!cellOnline(s) && !s.ground.engines && prepare(s).onBattery);
    s = update(s, click(Switch::Battery));
    CHECK(!prepare(s).bus && !prepare(s).headlights);
}

void gimbals() {
    const auto selectGimbal = click(Switch::Gimbal);
    auto idle = update(airborne(500), selectGimbal);
    CHECK(prepare(idle).steering == Steering::Gimbal);
    CHECK(prepare(update(idle, selectGimbal)).steering == Steering::Gimbal);
    CHECK(update(idle, {.reset = true}).cockpit.steering == Steering::Rcs);
    auto wheels = update(airborne(500), click(Switch::Taxi));
    auto turnStick = update(wheels, {.mouseX = 150, .mouseY = -150});
    CHECK(turnStick.rate == Vec{} && turnStick.nozzles == wheels.nozzles);
    CHECK(turnStick.output.steering == Vec{} && turnStick.fuelKg == wheels.fuelKg);
    auto left = update(idle, {.mouseX = -150});
    CHECK(left.stickX == -1 && left.rate == Vec{} && left.output == EngineOutput{});
    CHECK(left.nozzles[0].main.x > 0 && left.nozzles[0].main.x < std::sin(5 * rad));
    left = burn(left, {}, 20);
    CHECK(left.rate == Vec{} && near(left.nozzles[0].main.x, std::sin(5 * rad)));
    CHECK(left.nozzles[0].lift.z == -left.nozzles[1].lift.z);
    // Full left stick pushes the tail right. Lift alone yaws with opposed nozzles.
    auto main = update(left, {forward});
    auto lift = update(left, {up});
    CHECK(main.rate.y > 0 && main.rate.z == 0 && main.velocity.x > 0);
    CHECK(lift.rate.y > 0 && near(lift.rate.x, 0) && near(lift.velocity.x, 0));
    auto half = left;
    half.throttle = half.actualThrottle = .5;
    CHECK(near(update(half, {forward}).rate.y, main.rate.y * .5, 1e-12));
    auto hover = left;
    hover.throttle = hover.actualThrottle = hover.output.lift = .8;
    hover.velocity.y = -1;
    // At the printed hover setting, yaw diverts enough lift to prevent braking.
    CHECK(!prepare(hover).hud.canLift && !prepare(hover).hud.stop);
    hover.nozzles = {};
    CHECK(prepare(hover).hud.canLift && prepare(hover).hud.stop);
    auto chase = prepare(main, View::Chase);
    CHECK(chase.nozzles == main.nozzles && chase.steering == Steering::Gimbal);
    for (auto vent : chase.vents) CHECK(vent == Vec{});
    // Centre the stick during a burn. The bells take time to follow, then
    // angular velocity holds even while the engines keep pushing.
    auto release = update(main, {.thrustAxes = forward, .center = true});
    CHECK(!release.stickX && release.nozzles[0].main.x < main.nozzles[0].main.x);
    CHECK(release.rate.y > main.rate.y);
    auto centred = burn(release, forward, 20);
    CHECK(centred.nozzles == idle.nozzles && update(centred, {forward}).rate == centred.rate);
    auto rcs = update(left, click(Switch::Rcs));
    CHECK(rcs.rate.z > 0 && rcs.stickX == -1 && rcs.output.steering.z > 0);
    CHECK(burn(rcs, {}, 20).nozzles == idle.nozzles);

    for (Vec engine : {forward, up}) {
        auto pitch = update(idle, {.thrustAxes = engine, .mouseY = -150});
        CHECK(pitch.rate.x > 0 && near(pitch.rate.y, 0) && near(pitch.rate.z, 0));
        auto roll = update(idle, {.thrustAxes = engine, .rotation = up});
        CHECK(roll.rate.z > 0 && near(roll.rate.x, 0) && near(roll.rate.y, 0));
        auto yaw = update(idle, {.thrustAxes = engine, .rotation = forward});
        CHECK(yaw.rate.y < 0 && near(yaw.rate.z, 0));
        auto pulse = update(idle, {.thrustAxes = engine, .mouseX = 30, .swapMode = true});
        CHECK(pulse.rate.y < 0 && update(pulse, {engine}).nozzles == idle.nozzles);
    }
    auto reverse = idle;
    reverse.reverser.reverseSelected = true;
    auto braking = update(reverse, {.thrustAxes = forward, .mouseX = -150});
    CHECK(braking.velocity.z > 0 && braking.rate.y > 0 && braking.velocity.x > 0);
    auto diagonal = update(idle, {.mouseX = 150, .mouseY = 150});
    diagonal = burn(diagonal, {}, 20);
    for (const auto &pair : diagonal.nozzles) {
        CHECK(near(length(pair.main), 1) && near(length(pair.lift), 1));
        CHECK(near(dot(pair.main, forward), std::cos(5 * rad)));
        CHECK(dot(pair.lift, up) >= std::cos(5 * rad) - 1e-9);
    }
    auto fine = left;
    for (int i = 0; i < 20; ++i) fine = update(fine, {.fine = true});
    CHECK(near(fine.nozzles[0].main.x, left.nozzles[0].main.x * .2));

    // Take off on lift alone with the stick already deflected.
    auto pad = update(dispatch(), selectGimbal);
    pad = update(pad, {.mouseX = -150, .wheel = 3});
    CHECK(pad.phase == Phase::Parked && pad.rate == Vec{} && pad.fuelKg == openingShift().fuelKg);
    auto climb = burn(pad, up, 320);
    CHECK(climb.phase == Phase::Flying && climb.rate.y > 0);
    auto straight = burn(update(pad, {.thrustAxes = up, .center = true}), up, 319);
    CHECK(climb.fuelKg == straight.fuelKg && climb.output.steering == Vec{});
    auto full = update(climb, {up});
    climb.fuelKg = climb.output.lift * freighter.liftN * dt / exhaustSpeed * .5;
    auto last = update(climb, {up});
    CHECK(last.fuelKg == 0 && near(last.rate.y - climb.rate.y, (full.rate.y - climb.rate.y) * .5));
    auto dry = update(last, {up});
    CHECK(dry.rate == last.rate && dry.output == EngineOutput{});
}

static Switch powerControlHit(Rotation attitude, const Scene &scene, Vec key) {
    Vec ray = rotate(attitude, vec_sub(key, rotate(cockpitRest, scene.cabinEye)));
    double k = focalLength * cockpitScale * scene.zoom / dot(ray, scene.viewForward);
    double x = k * dot(ray, scene.viewRight), y = -k * dot(ray, scene.viewUp);
    CHECK(k > 0 && std::abs(x) < 640 && std::abs(y) < 360);
    CHECK(!tabletHit(scene, x, y));
    return cockpitHit(scene, x, y);
}

void powerControls() {
    auto s = update(dispatch(), {.pilotView = PilotView::Throttle});
    Vec hand = prepare(s).player.left.hand;
    for (double setting : {0., .5, 1.}) {
        auto moved = update(s, {.wheel = setting * 20});
        auto view = prepare(moved);
        CHECK(view.throttle == setting && (setting == 0 || view.actualThrottle < setting));
        CHECK(moved.output == EngineOutput{} && moved.fuelKg == s.fuelKg);
        CHECK(near(length(vec_sub(view.player.left.hand, hand)), setting * throttleTravel));
        CHECK(powerControlHit(s.attitude, view, vec_add(throttleGrip(setting), throttleDrag)) == Switch::Throttle);
        for (size_t i=0; i<thrustKeys.size(); ++i) {
            if (thrustKeys[i] == Switch::Main) continue;
            CHECK(powerControlHit(s.attitude, view, view.grips[i].centre) == thrustKeys[i]);
            auto pushed = prepare(update(moved,click(thrustKeys[i])));
            CHECK(pushed.grips[i].centre != view.grips[i].centre);
            CHECK(powerControlHit(s.attitude, pushed, pushed.grips[i].centre) == thrustKeys[i]);
        }
        CHECK(powerControlHit(s.attitude, view, {-.297,-.543,-.454}) == Switch::None); // Former panel.
        auto lifting = prepare(update(moved,{up}));
        auto dropping = prepare(update(moved,{vec_scale(up, -1)}));
        auto hinge = [](const Scene &v) { return vec_scale(vec_add(v.grips[2].centre, v.grips[6].centre), .5); };
        CHECK(length(vec_sub(hinge(lifting), hinge(dropping)))<1e-8);
        CHECK(lifting.grips[2].centre.y < dropping.grips[2].centre.y);
        CHECK(lifting.grips[6].centre.y > dropping.grips[6].centre.y);
    }
    for (auto mode : {Steering::Taxi, Steering::Rcs, Steering::Gimbal}) {
        auto ship = s;
        ship.cockpit.steering = mode;
        ship.cabLook = {.86,.58,2.4};
        for(double x : {-1.,0.,1.}) for(double y : {-1.,0.,1.}) {
            auto view = prepare(update(ship,{.mouseX=150*x,.mouseY=150*y}));
            CHECK(powerControlHit(s.attitude, view, view.grips[1].centre) == Switch::Main);
            CHECK(view.grips[2].centre == prepare(ship).grips[2].centre);
        }
    }
    s = airborne(500);
    s.cabLook = {0,.84,1.4};
    for (int side : {-1,1}) {
        auto pedal = side < 0 ? Switch::LeftPedal : Switch::RightPedal;
        CHECK(powerControlHit(s.attitude, prepare(s), pedalFace(side,0)) == pedal);
        for (auto mode : {Steering::Rcs, Steering::Gimbal}) {
            auto ship = s;
            ship.cockpit.steering = mode;
            auto pushed = update(ship, {.thrustAxes = up, .heldButton = pedal});
            CHECK(pushed == update(ship, {.thrustAxes = up, .rotation = vec_scale(up, -side)}));
            auto view = prepare(pushed);
            CHECK(view.leftPedal - view.rightPedal == -side);
            CHECK(powerControlHit(s.attitude, view, pedalFace(side,1)) == pedal);
        }
    }
    auto arrows = prepare(update(s, {.rotation = {1,0,-1}}));
    CHECK(arrows.stickX == 1 && arrows.stickY == -1);
    for (auto [key, axis] : {std::pair{Switch::Main, forward}, {Switch::Lift, up},
                            {Switch::Aft, vec_scale(forward, -1)}, {Switch::Port, vec_scale(right, -1)},
                            {Switch::Starboard, right}, {Switch::Down, vec_scale(up, -1)}}) {
        auto pushed = update(s, {.heldButton = key});
        CHECK(pushed == update(s, {axis}) && pushed == update(s, click(key)));
        CHECK(prepare(pushed).pressedKeys.count() == 1);
        CHECK(prepare(update(pushed, {})).pressedKeys.none());
    }
    auto firing = click(Switch::Reverse);
    firing.heldButton = Switch::Main;
    CHECK(!update(s, firing).reverser.reverseSelected);
    CHECK(update(s, click(Switch::Reverse)) == update(s, {.toggleReverser = true}));
    auto fine = update(s, click(Switch::Fine));
    fine = update(fine, {.heldButton = Switch::Main});
    CHECK(fine.fine && !fine.output.main && near(fine.output.jets.z, -.2));
    CHECK(!update(fine, click(Switch::Fine)).fine);
    auto cold = update(coldStart(), {.wheel = 10, .heldButton = Switch::Lift});
    CHECK(cold.throttle == .5 && !cold.actualThrottle && !cold.ground.serviceBrake);
    CHECK(cold.output == EngineOutput{} && prepare(cold).pressedKeys[2]);
    CHECK(update(cold, {.heldButton = Switch::LeftPedal}).ground.serviceBrake);
    CHECK(!update(cold, {.heldButton = Switch::RightPedal}).ground.serviceBrake);
}

void cockpit() {
    auto s = dispatch();
    auto checkStick = update(s, {.mouseX = 75, .mouseY = -180});
    CHECK(prepare(checkStick).stickX == .5 && prepare(checkStick).stickY == -1);
    CHECK(checkStick.phase == Phase::Parked && checkStick.rate == Vec{} && checkStick.fuelKg == s.fuelKg);
    auto neutral = update(checkStick, {.center = true});
    CHECK(!neutral.stickX && !neutral.stickY);
    // Hit the button as seen after a turn and a shift in the seat.
    s.cabLook.x = .5;
    s.cabLook.y = .18;
    s.rider.lean = {.04, 0, -.02};
    const double focal = focalLength * cockpitScale;
    auto view = prepare(s);
    Vec p = rotate(view.cabinToView, vec_sub(gloveButton, view.cabinEye));
    s = update(s, {.zoomWheel = 12});
    auto zoomed = prepare(s);
    CHECK(zoomed.zoom == 3 && prepare(s, View::Chase).zoom == 1);
    Vec q = rotate(zoomed.cabinToView, vec_sub(gloveButton, zoomed.cabinEye));
    CHECK(cockpitHit(zoomed, -q.x * focal * 3 / q.z, q.y * focal * 3 / q.z) ==
          Switch::Glovebox);
    s.cabLook = {.55, .51, 3};
    // The selector stays clickable as the right armrest swings past the dashboard.
    for (double yaw : {0., emptySeatYaw / 2, emptySeatYaw}) {
        auto armrest = prepare(s);
        armrest.player.seatYaw = yaw;
        if (yaw != 0) armrest.zoom = 1;
        for (int i = 0; i < 3; ++i) {
            Vec key = vec_add(selectorCentre, vec_scale(selectorUp, ((1 - i) * selectorPitch)));
            key = vec_add(seatPivot, rotate(turn(vec_scale(up, yaw)), vec_sub(key, seatPivot)));
            Vec ray = rotate(s.attitude, vec_sub(key, rotate(cockpitRest, armrest.cabinEye)));
            double k = focal * armrest.zoom / dot(ray, armrest.viewForward);
            double x = k * dot(ray, armrest.viewRight), y = -k * dot(ray, armrest.viewUp);
            CHECK(k > 0 && std::abs(x) < 640 && std::abs(y) < 360);
            CHECK(!tabletHit(armrest, x, y));
            CHECK(cockpitHit(armrest, x, y) == Switch(int(Switch::Taxi) + i));
        }
    }
    CHECK(cockpitHit(view, -p.x * focal / p.z, p.y * focal / p.z) == Switch::Glovebox);
    CHECK(cockpitHit(prepare({}), 0, 0) == Switch::None);
    CHECK(cockpitHit(prepare({}), -523 * cockpitScale, 296 * cockpitScale) == Switch::Tint);
    CHECK(cockpitHit(prepare({}), -523 * cockpitScale, 261 * cockpitScale) == Switch::WipeMode);

    s = update({}, click(Switch::Glovebox));
    s = burn(s, {}, coverTravel / 2 - 1);
    CHECK(near(prepare(s).cover, .5));
    s = burn(update(s, click(Switch::Glovebox)), {}, coverTravel);
    CHECK(!s.cockpit.gloveboxOpen && prepare(s).cover == 0);
    s = update(s, {.tintDelta = 1.3});
    CHECK(prepare(s).tint == 1);
    CHECK(near(prepare(update(s, {.tintDelta = -.4})).tint, .6));

    s = burn(update({}, click(Switch::Wipe)), {}, wipeStroke - 1);
    CHECK(prepare(s).blade == 1);
    s = burn(s, {}, wipeStroke);
    CHECK(prepare(s).blade == 0 && prepare(s).swept == 1);
    s = burn(update(s, click(Switch::WipeMode)), {}, 2 * wipeStroke - 1);
    CHECK(s.cockpit.wiper == Wiper::Interval && s.cockpit.intervalTicks == 480);
    CHECK(burn(s, {}, 479).cockpit.wipeTicks == 0);
    CHECK(burn(s, {}, 480).cockpit.wipeTicks > 0);
    s = update(s, {.wiperSteps = 1});
    CHECK(s.cockpit.wiper == Wiper::Medium && s.cockpit.wipeTicks == 2 * wipeStroke - 1);
    s = update(s, {.wiperSteps = 3});
    CHECK(s.cockpit.wiper == Wiper::Fast && s.cockpit.wipeTicks == 2 * wipeStroke - 3);
    s = update(s, click(Switch::WipeMode));
    CHECK(s.cockpit.wiper == Wiper::Off && s.cockpit.wipeTicks > 0);
    CHECK(!burn(s, {}, 2 * wipeStroke).cockpit.wipeTicks);

    auto lit = update(dispatch(), click(Switch::Head));
    CHECK(prepare(lit).busAmps == prepare(dispatch()).busAmps + 30);
    lit = update(lit, click(Switch::Flood));
    CHECK(prepare(lit).busAmps == 62 && !prepare(lit).onBattery);
    lit.fuelKg = 0;
    CHECK(prepare(lit).onBattery && prepare(lit).headlights);
    auto warm = update({}, click(Switch::Warmer));
    CHECK(warm.cockpit.setC == 22 && warm.cockpit.insideC > 21);
    CHECK(prepare(warm).busAmps > prepare({}).busAmps);
    CHECK(burn(warm, {}, 6000).cockpit.insideC > 21.99);
    auto pad = dispatch();
    pad.attitude = {};
    auto lights = prepare(pad);
    CHECK(lights.sunVisible);
    Vec lamp{-beacon.x, beacon.z - .22 - eyeHeight, -beacon.y};
    CHECK(length(vec_sub(lights.padLamps[0], lamp)) < 1e-8);
    pad.cabLook.x = 1.7;
    CHECK(prepare(pad).padLamps[0] == lights.padLamps[0]);
    pad.attitude = turn(vec_scale(up, (90 * rad)));
    CHECK(length(vec_sub(rotate(pad.attitude, prepare(pad).padLamps[0]), lamp)) < 1e-8);
    pad.position = vec_scale(padNormal(Depot::NorthRidge), (moon.radius + eyeHeight));
    pad.attitude = turn(vec_scale(right, (-routeLength / moon.radius)));
    CHECK(length(vec_sub(prepare(pad).padLamps[0], lamp)) < 1e-8);
    auto shaded = airborne(500);
    shaded.position = vec_scale(sunDirection({}), -length(shaded.position));
    CHECK(!prepare(shaded).sunVisible && prepare(shaded).padLamps[0] == Vec{});
    // Clear the planet's limb at altitude even on the far side of the terminator.
    auto high = shaded;
    high.position = vec_sub(vec_scale(unit(cross(up, sunDirection({}))), (radius + 500)), vec_scale(sunDirection({}), 1000));
    CHECK(prepare(high).sunVisible);
    CHECK(update(shaded, {}).cockpit.outsideC < update(airborne(500), {}).cockpit.outsideC);

    auto gear = click(Switch::Gear);
    CHECK(update({}, gear).cockpit.retractionTicks == 0);
    s = update(airborne(500), gear);
    CHECK(prepare(s).gear == Gear::Raising);
    s = burn(s, {}, gearTravel - 1);
    CHECK(prepare(s).gear == Gear::Up && near(prepare(s).gearExtension, 0));
    auto belly = s;
    belly.position.y = radius + eyeHeight - 1.099;
    belly.velocity = vec_scale(up, -1);
    CHECK(update(belly, {}).phase == Phase::Crashed);
    s = update(s, gear);
    CHECK(prepare(s).gear == Gear::Lowering);
    auto partial = s;
    partial.position.y = radius + eyeHeight - gearRetraction(s.cockpit) + .001;
    partial.velocity = {};
    CHECK(update(partial, {}).phase == Phase::Crashed);
    s = burn(s, {}, gearTravel - 1);
    CHECK(prepare(s).gear == Gear::Down && prepare(s).gearExtension == 1);
    s.position.y = radius + eyeHeight + .001;
    s.velocity = vec_scale(up, -1);
    CHECK(update(s, {}).phase == Phase::Parked);
}

void solarTime() {
    const auto start = dispatch();
    auto noon = update(start, {.setSun = SolarClock{12}});
    auto night = update(start, {.setSun = SolarClock{0}});
    CHECK(prepare(noon).sunVisible && !prepare(night, View::Chase).sunVisible);
    CHECK(near(dot(prepare(noon).sunlight, up), 1));
    CHECK(near(dot(prepare(night).sunlight, up), -1));
    CHECK(noon.cockpit.outsideC > night.cockpit.outsideC);
    CHECK(prepare(noon).padLamps[0] == prepare(night).padLamps[0]);
    CHECK(prepare(night).towerFlash && !prepare(burn(night, {}, 60)).towerFlash);
    CHECK(prepare(burn(night, {}, 180)).towerFlash);
    CHECK(solarHit({}, 285, 130, false) == night.solar);
    CHECK(solarHit({}, 178, 91, false) == noon.solar);
    CHECK(solarHit({}, -500, 310, true) == night.solar);
    CHECK(solarHit({}, 700, 310, true)->hour < 24);
    CHECK(!solarHit({}, 1, 1, false));
    auto run = solarHit(noon.solar, 80, 181, false);
    CHECK(run && run->cycling);
    auto cycle = update(start, {.setSun = run});
    auto half = burn(cycle, {}, 3600);
    CHECK(!prepare(half).sunVisible);
    CHECK(near(burn(half, {}, 3600).solar.hour, 12));
    CHECK(update(half, {.setSun = solarHit(half.solar, 80, 181, false)}).solar.cycling == false);
    CHECK(update(night, {.reset = true}).solar == night.solar);
    CHECK(update(night, {.restart = true}).solar == start.solar);
    // Advancing the light must leave the actual flight at the same tick.
    cycle.throttle = noon.throttle = .25;
    auto moving = burn(cycle, up, 480);
    auto fixed = burn(noon, up, 480);
    CHECK(moving.tick == fixed.tick && moving.phase == Phase::Flying);
    CHECK(moving.position == fixed.position && moving.velocity == fixed.velocity);
    CHECK(moving.fuelKg == fixed.fuelKg && moving.solar.hour != fixed.solar.hour);
}

void towerCrew() {
    auto s = dispatch();
    auto initial = prepare(s);
    CHECK(initial.towers[0].contact == Vec{});
    CHECK(initial.towers[0].position != initial.towers[1].position);
    s.tick = 240;
    CHECK(near(prepare(s).towers[0].position, 0));
    CHECK(prepare(s, View::Chase).towers[0] == prepare(s).towers[0]);
    s.tick = 600;
    auto atTerminal = prepare(s).towers[0];
    CHECK(atTerminal.position == 2.5 && atTerminal.reach == 1);
    s.tick = 1200;
    CHECK(prepare(s).towers[0].facing == -1);
    s.tick = 1680;
    CHECK(prepare(s).towers[0] == initial.towers[0]);
    s.position = vec_scale(padNormal(Depot::NorthRidge), (moon.radius + eyeHeight));
    CHECK(length(prepare(s).towers[1].contact) < 1e-6);
    CHECK(prepare(State{}).towers[0] == TowerShift{});
}

// Both worlds use the same ground for the instruments, impact and chase camera.
void terrainContact(State s, Vec normal, double h) {
    s.phase = Phase::Flying;
    s.position = vec_scale(normal, (s.body.radius + h + eyeHeight + .004));
    s.attitude = turn(vec_scale(unit(cross(up, normal)), std::acos(dot(up, normal))));
    s.velocity = vec_scale(normal, -1.);
    CHECK(near(prepare(s).hud.clearance, .004, .001));
    auto parked = update(s, {});
    CHECK(parked.phase == Phase::Parked);
    CHECK(near(altitude(parked.position, s.body), h, .001));
    CHECK(near(prepare(parked).hud.clearance, 0, .001));
    for (int i = 0; i < 8; ++i) {
        parked.orbit = {i * 45. * rad, -75 * rad};
        Vec eye = prepare(parked, View::Chase).eye;
        CHECK(length(eye) >= s.body.radius + groundHeight(eye, s.body) + 1.49);
    }
    s.velocity = vec_scale(normal, -4.);
    CHECK(update(s, {}).phase == Phase::Crashed);
}

void lunarTerrain() {
    // Keep the full taxi and warehouse footprints level in each local frame.
    for (Depot site : {Depot::Central, Depot::NorthRidge}) {
        for (double x : {-16., 0., 16.})
            for (double z = 0; z <= 100; z += 5)
                CHECK(groundHeight(rotate(terminalFrame(site), {x, moon.radius, z}), moon) == 0);
        for (auto building : buildings)
            for (double x : {-1., 1.})
                for (double z : {-1., 1.}) {
                    Vec corner = vec_add(building.centre, Vec{x * building.halfSize.x, moon.radius,
                                                       z * building.halfSize.z});
                    CHECK(groundHeight(rotate(padFrame(site), corner), moon) == 0);
                }
    }
    for (double x = -ridgeWall.halfSize.x; x <= ridgeWall.halfSize.x; x += 10)
        CHECK(groundHeight(rotate(padFrame(Depot::NorthRidge), {x, moon.radius, ridgeWall.centre.z}), moon) == 0);
    CHECK(std::abs(groundHeight(vec_scale(up, -1), moon)) > .1);

    // Sample the whole sphere, including the seams between projections.
    // The height texture starts at -512 m and the ray search starts at 320 m.
    for (int i = 0; i < 2048; ++i) {
        double longitude = i * 137.508 * rad;
        double y = (i + .5) / 1024 - 1;
        double r = std::sqrt(1 - y*y);
        Vec point = vec_scale(Vec{r * std::cos(longitude), y, r * std::sin(longitude)}, moon.radius);
        double h = groundHeight(point, moon);
        CHECK(h > -512 && h < 320);
        CHECK(std::abs(groundHeight(vec_add(point, vec_scale(right, .05)), moon) - h) < .25);
    }

    // The eastern basin drops below the reference sphere. Neither altitude
    // nor the camera's map resolution should change the height at a given fix.
    Vec floor = unit({600, moon.radius, -1000}), rim = unit({200, moon.radius, -1000});
    CHECK(groundHeight(floor, moon) < -100);
    CHECK(groundHeight(rim, moon) > 40);
    for (Vec normal : {floor, rim}) {
        double h = groundHeight(normal, moon);
        CHECK(near(groundHeight(vec_scale(normal, moon.radius), moon), h, .001));
        terrainContact(dispatch(), normal, h);
    }
    Vec bottom = vec_scale(floor, (moon.radius + groundHeight(floor, moon) + eyeHeight));
    CHECK(!seesSun(bottom, moon, sunDirection({})));
    CHECK(seesSun(bottom, moon, floor));
    auto s = dispatch();
    s.cockpit.hudSelected = true;
    auto scene = prepare(s);
    CHECK(scene.corridor.count == 4);
    for (auto gate : scene.corridor.gates)
        CHECK(near(clearance(vec_add(scene.eye, gate), moon), 40, .001));
}

void practiceTerrain() {
    CHECK(groundHeight(up, practice) == 0);
    CHECK(groundHeight({3, 600, 0}, practice) == 0);
    Vec ridge = unit({-11, 600, -12});
    double peak = groundHeight(ridge, practice);
    CHECK(peak > 1800 && peak < 3700);
    CHECK(near(groundHeight(vec_scale(ridge, radius), practice), peak, .001));
    terrainContact(airborne(0), ridge, peak);
}

void practiceWeather() {
    CHECK(weatherHit(73, 247) == Weather::Clear);
    CHECK(weatherHit(140, 247) == Weather::Clouds);
    CHECK(weatherHit(215, 247) == Weather::Rain);
    CHECK(weatherHit(280, 247) == Weather::Fog);
    CHECK(!weatherHit(1, 247));
    for (auto body : {moon,practice}) for (bool compact : {false,true}) {
        auto reset = devReset(body,compact);
        CHECK(contains(devPanel(body,compact), reset.x+reset.w,reset.y+reset.h));
        CHECK(compact || reset.y >= (body == moon ? combinerKey.y+combinerKey.h : windPreset(0).y+windPreset(0).h));
    }
    CHECK(contains(devPanel(practice), 280, 247));
    auto moonFlight = update(dispatch(), {.setWeather = Weather::Rain});
    CHECK(moonFlight == update(dispatch(), {}));
    CHECK(prepare(moonFlight).rain == 0);

    // The initial storm is visible ahead of a dry pad. It moves over
    // the parked ship and clears again without changing presets.
    State local{};
    CHECK(rainfall(local) == 0);
    local.position = vec_scale(unit({5, 600, -14}), (radius + eyeHeight));
    CHECK(rainfall(local) > 0);
    local = State{.tick = 760 * 120};
    double rate = rainfall(local);
    CHECK(rate > .5 && rate < 1);
    CHECK(prepare(local).rain == rate && prepare(local, View::Chase).rain == rate);
    CHECK(prepare(local).weatherSeconds == 760);
    auto under = burn(local, {}, 240);
    CHECK(under.cockpit.glass.wet > .8);
    CHECK(prepare(update(under, {.setWeather = Weather::Fog})).rain == 0);
    under.tick = 1200 * 120;
    CHECK(rainfall(under) == 0 && burn(under, {}, 600).cockpit.glass == Windscreen{});
    local.position.y += cloudBase + 225;
    CHECK(near(rainfall(local), rate * .5));
    local.position.y += 225;
    CHECK(rainfall(local) == 0);

    auto wet = burn(update({}, {.setWeather = Weather::Rain}), {}, 200);
    CHECK(prepare(wet).rain == 1 && prepare(wet, View::Chase).rain == 1);
    CHECK(prepare(wet).glass.wet == 1 && prepare(wet).glass.arc.back() == 1);
    CHECK(update(wet, {.reset = true}).weather == Weather::Rain);
    auto wiping = burn(update(wet, {.wiperSteps = 2}), {}, wipeStroke / 2 - 1);
    auto glass = prepare(wiping).glass;
    CHECK(near(prepare(wiping).blade, .5));
    CHECK(glass.arc[14] < .06 && glass.arc[24] == 1 && glass.wet == 1);
    auto parked = burn(update(wiping, {.wiperSteps = -2}), {}, 2 * wipeStroke - wipeStroke / 2 - 1);
    CHECK(prepare(parked).blade == 0 && prepare(parked).glass.arc.front() < .1);
    CHECK(prepare(burn(parked, {}, 200)).glass.arc.front() == 1);
    auto dry = burn(update(parked, {.setWeather = Weather::Clear}), {}, 600);
    CHECK(prepare(dry).glass == Windscreen{});

    auto climb = airborne(0);
    auto rainy = climb;
    rainy.weather = Weather::Rain;
    CHECK(prepare(climb).weather == Weather::Clouds);
    rainy.position.y += cloudBase + 225;
    CHECK(near(prepare(rainy).rain, .5));
    rainy.position = climb.position;
    climb = burn(climb, up, 7200);
    rainy = burn(rainy, up, 7200);
    CHECK(prepare(rainy).hud.clearance > cloudTop);
    CHECK(prepare(rainy).rain == 0 && prepare(rainy).glass == Windscreen{});
    CHECK(climb.position == rainy.position && climb.velocity == rainy.velocity);
}

void practiceWind() {
    CHECK(windHit(290, 310) == Wind::Gale && !windHit(290, 247));
    CHECK(update(dispatch(), {.setWind = Wind::Gale}) == update(dispatch(), {}));
    State pad = update({}, {.setWind = Wind::Gale});
    CHECK(pad.phase == Phase::Parked && pad.velocity == Vec{});
    CHECK(update(pad, {.reset = true}).wind == Wind::Gale);
    auto s = airborne(500);
    CHECK(localWind(s) == Vec{});
    auto gale = update(s, {.setWind = Wind::Gale});
    auto breeze = update(s, {.setWind = Wind::Breeze});
    CHECK(length(vec_sub(gale.velocity, update(s, {}).velocity)) > length(vec_sub(breeze.velocity, update(s, {}).velocity)));
    CHECK(dot(localWind(gale), gale.velocity) > 0);
    CHECK(prepare(gale).windVelocity == prepare(gale, View::Chase).windVelocity);
    auto wet = gale;
    wet.weather = Weather::Rain;
    CHECK(length(localWind(wet)) > length(localWind(gale)));
    wet.tick += 120;
    CHECK(length(vec_sub(localWind(wet), localWind(gale))) > 1);
    CHECK(length(vec_sub(burn(gale, up, 360).velocity, burn(s, up, 361).velocity)) > 2);
    gale.position = vec_scale(up, (radius + 20000));
    CHECK(localWind(gale) == Vec{});
}

void replay() {
    // Sample the same short flight at three display cadences.
    State result{};
    for (int hz : {30, 60, 144}) {
        State s{.throttle = 1};
        int display = 0;
        for (int i = 0; i < 930; ++i) {
            Controls c{};
            if (i < 495 || (i >= 575 && i < 755)) c.thrustAxes = up;
            s = update(s, c);
            display += hz;
            while (display >= 120) {
                auto hud = prepare(s).hud;
                CHECK(hud.clearance >= 0 && std::isfinite(hud.speed));
                display -= 120;
            }
        }
        CHECK(s.phase == Phase::Parked && s.impactSink > 0);
        if (hz == 30)
            result = s;
        else
            CHECK(result == s);
    }
}

void browserFrames() {
    Exchange e{};
    double remainder = 0;
    Controls input{.thrustAxes = up, .wheel = 19, .toggleReverser = true};
    send(&e, input, true, false);
    simulateFrame(&e, &remainder, .5 * dt);
    CHECK(e.latest->state.tick == 0);
    send(&e, {.thrustAxes = up}, false, false);
    simulateFrame(&e, &remainder, 3 * dt);
    auto expected = burn(update({}, input), up, 2);
    CHECK(e.latest->state == expected);
    simulateFrame(&e, &remainder, 60);
    expected = burn(expected, up, 1);
    CHECK(e.latest->state == expected);
    send(&e, {}, false, true);
    simulateFrame(&e, &remainder, .2);
    CHECK(e.latest->state == expected);
    send(&e, {}, false, false);
    simulateFrame(&e, &remainder, dt);
    CHECK(e.latest->state == update(expected, {}));
}

void stallDisplay() {
    using namespace std::chrono_literals;
    Exchange e{};
    send(&e, {.thrustAxes = up, .wheel = 19, .toggleReverser = true}, true, false);
    auto old = readSnapshot(&e);
    auto scene = prepare(old->state);
    std::jthread worker(simulate, &e);
    std::this_thread::sleep_for(250ms);
    auto latest = readSnapshot(&e);
    CHECK(latest->state.tick >= 15);
    CHECK(prepare(old->state) == scene);
    auto expected = update({}, {.thrustAxes = up, .wheel = 19, .toggleReverser = true});
    expected = burn(expected, up, int(latest->state.tick) - 1);
    CHECK(expected == latest->state);
    std::printf("250 ms display stall: %llu physics ticks, %.2f ms snapshot age\n",
                (unsigned long long)latest->state.tick,
                std::chrono::duration<double, std::milli>(Clock::now() - latest->published).count());
}

static State tap(const State &s, NavKey key, int i = 0) {
    return update(s, {.taps = {{key, i}}});
}

void navigation() {
    auto s = dispatch();
    auto first = prepare(s);
    CHECK(first.hud.director && first.hud.director->fix == Fix::Ridge);
    CHECK(near(first.hud.director->range, routeLength));
    CHECK(near(first.hud.director->bearing, 7.2));
    CHECK(first.hud.director->lateralCue > 0 && first.hud.director->verticalCue > 0);
    CHECK(first.corridor.count == 0 && !first.hudActive);
    CHECK(!prepare({}).hud.director);
    s = tap(s, NavKey::Insert);
    s = tap(s, NavKey::Execute);
    CHECK(s.computer.draft && !connected(*s.computer.draft));
    CHECK(s.computer.active == directRoute(Depot::NorthRidge));
    s = tap(s, NavKey::Choose, int(Fix::Ridge));
    CHECK(!connected(*s.computer.draft));
    s = tap(s, NavKey::Choose, int(Fix::East));
    CHECK(prepare(s).hud.director == first.hud.director);
    s = tap(s, NavKey::Execute);
    CHECK(s.computer.active.count == 2 && !s.computer.draft);
    auto east = prepare(s).hud.director.value();
    CHECK(east.fix == Fix::East && near(east.range, std::hypot(300., 1000.)));
    CHECK(east.fixRight > 400 && east.fixAhead > 900);
    CHECK(s.phone == first.phone);
    CHECK(near(prepare(s).hud.padDistance, routeLength));
    s = tap(s, NavKey::Row, 1);
    s = tap(s, NavKey::Direct);
    CHECK(s.computer.draft->count == 1 && s.computer.draft->legs[0] == Fix::Ridge);
    s = tap(s, NavKey::Cancel);
    CHECK(s.computer.active.count == 2 && !s.computer.draft);
    s.phase = Phase::Flying;
    Vec eastNormal = fixNormal(Fix::East, moon.radius);
    s.position = vec_scale(eastNormal, (moon.radius + groundHeight(eastNormal, moon) + 50));
    s.velocity = vec_scale(forward, 22);
    auto coast = update(s, {});
    s = tap(s, NavKey::Combiner);
    CHECK(s.position == coast.position && s.velocity == coast.velocity && s.attitude == coast.attitude);
    CHECK(s.computer.active.count == 1 && s.computer.active.legs[0] == Fix::Ridge);
    auto ar = prepare(s);
    CHECK(ar.corridor.count == 4 && !ar.corridor.ring);
    CHECK(prepare(s, View::Chase).corridor.count == 0);
    s.cabLook = {.3, .15, 2};
    CHECK(prepare(s).corridor == ar.corridor);
    s.rider.compression = .04;
    auto moved = prepare(s);
    CHECK(length(vec_sub(vec_sub(vec_add(moved.corridor.gates[0], moved.eye), ar.corridor.gates[0]), ar.eye)) < 1e-7);
    s = tap(s, NavKey::Inertial);
    CHECK(prepare(s).hud.referenceVelocity == vec_add(s.velocity, moonAt(s.tick).velocity) && prepare(s).corridor.count == 4);
    s = tap(s, NavKey::Surface);
    CHECK(prepare(s).hud.referenceVelocity != s.velocity);
    s.position = vec_scale(padNormal(Depot::NorthRidge), (moon.radius + 13));
    s.velocity = vec_scale(right, 4);
    s = update(s, {});
    auto final = prepare(s);
    CHECK(final.hud.director->landing && final.hud.director->brake);
    CHECK(final.hud.director->targetSpeed == 0 && final.hud.director->targetHeight == 0);
    CHECK(final.corridor.ring && !final.corridor.count && s.job == Job::Dispatch);
    s.position = vec_scale(padNormal(Depot::NorthRidge), (moon.radius + eyeHeight + .001));
    s.velocity = vec_scale(padNormal(Depot::NorthRidge), -1);
    s = update(s, {});
    CHECK(s.job == Job::Arrived && !prepare(s).hud.director);

    s = dispatch();
    s = tap(s, NavKey::Remove);
    s = tap(s, NavKey::Execute);
    CHECK(!prepare(s).hud.director && s.job == Job::Dispatch);
    s = update(s, {.phone = PhoneAction::Toggle});
    s = tap(s, NavKey::Insert);
    CHECK(!s.computer.draft && s.phone.held);
    s = update(s, {.restart = true});
    CHECK(s.cockpit.hudSelected && s.computer.active == directRoute(Depot::NorthRidge));

    s = dispatch();
    Exchange e{};
    send(&e, {.taps = {{NavKey::Insert}}}, true, false);
    send(&e, {.taps = {{NavKey::Choose, int(Fix::West)}, {NavKey::Execute}}}, true, false);
    CHECK(update(s, e.pending).computer.active.legs[0] == Fix::West);
}

static NavTap tabletTap(Rotation attitude, const Scene &view, TouchArea area) {
    Vec n = unit(vec_scale(tabletCentre, -1)), x = unit(cross(up, n));
    Vec point = vec_sub(vec_add(tabletCentre, vec_scale(x, ((area.x + area.w / 2 - tablet.w / 2) * tabletScale))),
                vec_scale(cross(n, x), ((area.y + area.h / 2 - tablet.h / 2) * tabletScale)));
    Vec p = vec_sub(rotate(attitude, vec_add(point, vec_scale(up, (moon.radius + eyeHeight)))), view.eye);
    double k = focalLength * cockpitScale * view.zoom / dot(view.viewForward, p);
    auto pointer = pointerHit(view, k * dot(p, view.viewRight), -k * dot(p, view.viewUp));
    CHECK(pointer.tablet && interactive(pointer) == (pointer.tablet->key != NavKey::None));
    return *pointer.tablet;
}

void tabletInput() {
    auto s = dispatch();
    s.cabLook = {1.36, .32, 2.5};
    s.rider.lean = {.04, 0, -.02};
    const auto view = prepare(s);
    CHECK(tabletTap(s.attitude, view, navTab(4)) == (NavTap{NavKey::Tab, 4}));
    CHECK(tabletTap(s.attitude, view, editKey(4)).key == NavKey::Execute);
    CHECK(tabletTap(s.attitude, view, routeRow(1)) == (NavTap{NavKey::Row, 1}));
    CHECK(tabletTap(s.attitude, view, {2, 120, 3, 3}).key == NavKey::None);
    CHECK(!tabletHit(prepare(s, View::Chase), 0, 0));
    s.phone.held = true;
    CHECK(!tabletHit(prepare(s), 0, 0));
}

void looseDrinks() {
    auto s = dispatch();
    auto resting = prepare(s).drinks;
    // A parked ship cannot accelerate down through the pad. Neither
    // an ordinary chair swivel nor free fall alone dislodges a drink.
    CHECK(prepare(burn(s,vec_scale(up, -1),120)).drinks == resting);
    auto aisle = burn(update(s,{.seat=true}),{},seatTicks);
    CHECK(!aisle.drinks[0].loose && !aisle.drinks[1].loose);
    auto moved = prepare(aisle);
    for (int i=0; i<2; ++i) {
        auto expected = vec_add(seatPivot, rotate(turn(vec_scale(up, emptySeatYaw)), vec_sub(resting[i].centre, seatPivot)));
        CHECK(length(vec_sub(moved.drinks[i].centre, expected))<1e-8);
    }
    s.phase = Phase::Flying;
    s.position.y += 500;
    s.attitude = turn(vec_scale(forward, (180*rad)));
    CHECK(prepare(burn(s,{},120)).drinks == resting);
    s.attitude = {};
    auto small = burn(s,vec_scale(up, -1),12);
    CHECK(!small.drinks[0].loose && small.drinks[0].rise>0);
    small.throttle = small.actualThrottle = .25;
    small = burn(small,up,60);
    CHECK(prepare(small).drinks == resting);

    auto lift = burn(transferStart(),vec_scale(up, -1),95);
    CHECK(lift.drinks[0].loose && lift.drinks[1].loose);
    auto coast = burn(lift,{},20);
    auto b = *lift.drinks[0].loose;
    CHECK(length(vec_sub(coast.drinks[0].loose->velocity, b.velocity))<1e-8);
    CHECK(length(vec_sub(vec_sub(prepare(coast).drinks[0].centre, b.pose.centre), vec_scale(b.velocity, (dt*20))))<1e-8);
    auto ceiling = burn(burn(lift,right,45),{},145);
    CHECK(ceiling.drinks[0].loose->velocity.y<0 && length(ceiling.drinks[0].loose->spin)>.5);
    CHECK(prepare(ceiling).drinks == prepare(ceiling,View::Chase).drinks);
    CHECK(prepare(update(ceiling,{.reset=true})).drinks == resting);
    // The fingers resist the weaker pull from pitching the ship.
    auto pitch = s;
    for (int i=0; i<95; ++i) pitch = update(pitch,{.rotation=vec_scale(right, -1)});
    CHECK(!pitch.drinks[0].loose && pitch.drinks[0].rise==0);
    CHECK(!pitch.drinks[1].loose && pitch.drinks[1].rise==0);

    // A released bottle keeps moving past the empty chair and through
    // the doorway even when the player gets up.
    s.drinks[0].loose = LooseBody{{{-.94,-.77,0},{}},{0,0,1.3}};
    auto through = burn(update(s,{.seat=true}),{},seatTicks+10);
    CHECK(through.ground.place==Place::Foot);
    CHECK(prepare(through).drinks[0].centre.z > doorwayZ-pilotEye.z);
    auto wall = burn(through,{},160);
    CHECK(wall.drinks[0].loose->velocity.z<0);
    CHECK(wall.drinks[0].loose->pose.centre.z < bulkheadZ-pilotEye.z);

    // Deck friction starts a roll. Resistance eventually brings it to rest.
    auto floor = receiving();
    floor.drinks[0].loose = LooseBody{{{-1.88,-1.44,1.53},turn(vec_scale(vec_scale(right, 90), rad))},{-.6,0,0}};
    auto rolling = burn(floor,{},50);
    CHECK(length(rolling.drinks[0].loose->spin)>1);
    CHECK(rolling.drinks[0].loose->pose.centre.x < -1.95);
    auto stopped = burn(rolling,{},1600);
    CHECK(stopped.drinks[0].loose->velocity==Vec{});
    CHECK(burn(stopped,{},120).drinks==stopped.drinks);
    auto cruise = transferStart();
    cruise.drinks = stopped.drinks;
    CHECK(burn(cruise,vec_scale(right, -1),10).drinks[0].loose->velocity.x>.01);
    CHECK(std::abs(stopped.drinks[0].loose->pose.centre.y+1.446)<.006);

    // A glancing impact transfers momentum to the other drink.
    s.drinks[0].loose = LooseBody{{{-.65,.1,0},{}},{0,0,1}};
    s.drinks[1].loose = LooseBody{{{-.62,.1,.17},{}}};
    auto hit = burn(s,{},16);
    CHECK(hit.drinks[1].loose->velocity.z>.3);
    CHECK(hit.drinks[0].loose->velocity.z<.9);
}

void liquids() {
    auto s = transferStart();
    auto held = drinkPoses(s);
    for (int i=0; i<240; ++i) moveDrinks(&s,vec_scale(up, -.4),{},{});
    CHECK(drinkPoses(s)==held && !s.coffee.lid);

    // Side load tilts water before the lid seal gives way. A short
    // jolt dies away. Vertical lift presses the coffee into the cup.
    s = transferStart();
    for (int i=0; i<12; ++i) moveDrinks(&s,vec_scale(right, 11),{},{});
    CHECK(s.water.normal.x>.3 && s.coffee.surge>0 && !s.coffee.lid);
    for (int i=0; i<600; ++i) moveDrinks(&s,vec_scale(up, 12),{},{});
    CHECK(length(vec_sub(s.water.normal, up))<.001 && length(s.water.spin)<.001);
    CHECK(!s.coffee.lid && s.coffee.surge==0);

    // The loose bottle spins around its contents during a burn. The
    // loose cup feels no load until it strikes the instrument panel.
    s = transferStart();
    s.drinks[0].loose = LooseBody{{{.6,0,0},turn(vec_scale(right, 1.2))}};
    s.drinks[1].loose = LooseBody{{{-.5,-.52,-.4},{}}};
    for (int i=0; i<10; ++i) moveDrinks(&s,vec_scale(forward, -20),{},{});
    CHECK(!s.coffee.lid && length(vec_sub(s.water.normal, up))<1e-6);
    CHECK(length(vec_sub(prepare(s).waterNormal, rotate(turn(vec_scale(right, -1.2)), up)))<1e-6);
    for (int i=0; i<18; ++i) moveDrinks(&s,vec_scale(forward, -20),{},{});
    CHECK(s.coffee.lid && length(s.coffee.lid->spin)>0);

    // Follow the transfer controls. Let the throttle and reversers settle.
    s = burn(update(transferStart(),{.wheel=20,.toggleReverser=true}),{},960);
    auto closed = prepare(s);
    CHECK(!closed.openCup && closed.spill.flying==0);
    auto first = burn(s,forward,85);
    auto spray = prepare(first);
    CHECK(spray.openCup && spray.spill.flying==12);
    CHECK(!first.drinks[1].loose && spray.drinks==held);
    CHECK(length(vec_sub(spray.spill.lid.centre, held[1].centre))>.15);
    auto braking = burn(first,forward,80);
    auto view = prepare(braking);
    CHECK(view.spill.flying==0 && view.spill.count==12);
    bool panel = false, glass = false;
    for (auto &spot : view.spill.spots) {
        panel |= near(spot.centre.z,-.77) && spot.direction.z>.99;
        glass |= near(dot(spot.centre,{0,.46,-1}),1.60);
    }
    CHECK(panel && glass);
    auto walking = burn(update(braking,{.seat=true}),{},seatTicks);
    CHECK(walking.ground.place==Place::Foot);
    CHECK(prepare(walking).spill.spots==view.spill.spots);
    CHECK(walking.coffee.drops==braking.coffee.drops);
    CHECK(!prepare(update(walking,{.reset=true})).openCup);

    // A mark on the armrest travels with the chair.
    auto &spot = braking.coffee.drops[0];
    spot = {.centre=cupTray,.surface=up,.onChair=true};
    walking = burn(update(braking,{.seat=true}),{},seatTicks);
    Vec moved = vec_add(seatPivot, rotate(turn(vec_scale(up, emptySeatYaw)), vec_sub(cupTray, seatPivot)));
    CHECK(length(vec_sub(prepare(walking).spill.spots[0].centre, moved))<1e-8);
}

int main() {
    liquids();
    looseDrinks();
    navigation();
    tabletInput();
    physics();
    seatedPilot();
    engineResponse();
    thrusters();
    exhaust();
    lunarDust();
    reversers();
    approaches();
    instruments();
    electricalPower();
    gimbals();
    powerControls();
    cockpit();
    solarTime();
    towerCrew();
    lunarTerrain();
    practiceTerrain();
    practiceWeather();
    practiceWind();
    replay();
    browserFrames();
    stallDisplay();
    std::puts("Flight checks passed");
}
