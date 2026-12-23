#include "prepare.hpp"
#include "simulation.hpp"
#include <cstdio>
#include <cstdlib>
#include <functional>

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
    State s;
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
    CHECK(near(length(gravity(up * radius, practice)), g));
    CHECK(near(gravity(right * (2 * radius), practice).x, -g / 4));
    CHECK(near(altitude(right * (radius + eyeHeight + 30), practice), 30));
    State s;
    CHECK(update(s, {}).phase == Phase::Parked);
    auto hop = burn(s, up, 120);
    CHECK(s.tick == 0 && near(altitude(hop.position, practice), 1.22625, .001));
    CHECK(near(hop.velocity.y, 2.4525, .001) && near(hop.load, 1.25));
    auto coast = burn(hop, {}, 30);
    CHECK(near(coast.velocity.y, 0, .002) && coast.load == 0);
    CHECK(burn(coast, {}, 180).phase == Phase::Crashed);
    auto descent = burn(coast, {}, 30);
    auto brake = burn(descent, up, 119);
    CHECK(brake.phase == Phase::Flying);
    CHECK(burn(brake, {}, 30).phase == Phase::Parked);

    auto flying = airborne(500);
    flying.velocity = {23, 0, 0};
    CHECK(near(burn(flying, {}, 12).velocity.x, 23, 1e-5));
    CHECK(near(burn(flying, {}, 12).load, 0));
    auto fast = airborne(500);
    fast.velocity.z = -10000;
    CHECK(burn(fast, forward, 120).velocity.z < -10053);
    auto spin = airborne(500);
    spin.rate.y = 90 * rad;
    spin.velocity.x = 120;
    spin = burn(spin, {}, 120);
    CHECK(near(spin.rate.y, 90 * rad) && near(spin.attitude.apply(forward).x, -1));
    CHECK(near(spin.velocity.x, 120, .002));
    // A circular orbit should return to its starting point after one revolution.
    auto orbit = airborne(70000);
    const double r = orbit.position.y;
    orbit.velocity.x = std::sqrt(g * radius * radius / r);
    int ticks = int(std::round(2 * std::numbers::pi * r / orbit.velocity.x / dt));
    auto end = burn(orbit, {}, ticks);
    CHECK(near(length(end.position), r, .001));
    CHECK(length(end.position - orbit.position) < 10);
}

void thrusters() {
    auto s = airborne(500);
    CHECK(near(update(s, {forward}).load, 5.5));
    // A parked ship held by its gear still puts the main burn through the seat.
    State parked;
    auto held = burn(parked, forward, 120);
    CHECK(held.phase == Phase::Parked && held.load > 5);
    CHECK(held.pilot.strain > .05);
    // Each engine delivers its full rated force during a combined burn.
    auto combined = update(s, {up + forward + right});
    Vec thrustG = (combined.velocity - update(s, {}).velocity) * (1 / (g * dt));
    CHECK(near(thrustG.x, .1) && near(thrustG.y, 1.25) && near(thrustG.z, -5.5));
    CHECK(near(combined.load, std::hypot(5.5, 1.25, .1)));
    for (Vec axis : {right, right * -1, forward * -1, up * -1}) {
        State fired = update(s, {axis});
        CHECK(near(fired.load, .1));
        CHECK(near(dot(fired.velocity - update(s, {}).velocity, axis), .1 * g * dt));
    }
    for (Vec axis : {forward, forward * -1, right, right * -1})
        CHECK(near(update(s, {.thrustAxes = axis, .fine = true}).load, .02));
    auto fineLift = update(s, {.thrustAxes = up, .fine = true});
    CHECK(near(fineLift.load, 1.25) && prepare(fineLift).fine);
    s.throttle = .8;
    CHECK(near(update(s, {up}).load, 1));
    CHECK(near(update(s, {forward}).load, 4.4));
    s.throttle = .75;
    CHECK(!prepare(s).hud.canLift);
    s.throttle = 1;
    s.attitude = turn(up * (90 * rad));
    CHECK(near(update(s, {forward}).velocity.x, -5.5 * g * dt));
    s.velocity.y = -10;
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
            ship = update(ship, {.rotation = axis * -1});
        CHECK(near(length(ship.rate), 0));
    }
}

State turnAround(State s) {
    // Five seconds of yaw, five seconds of counter-yaw. Maintain lift.
    for (int i = 0; i < 1200; i++)
        s = update(s, {.thrustAxes = up, .rotation = up * (i < 600 ? 1 : -1)});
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
    s.attitude = turn(forward * (13 * rad));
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
    CHECK(near(gentle.attitude.apply(forward).x, -.3 * .00488, .00001));
    s.velocity.z = -.85;
    auto skid = update(s, {});
    CHECK(skid.phase == Phase::Crashed && prepare(skid).drift > safeDrift);
    // Turn the wider gear axis into the drift and the same approach is safe.
    s.attitude = turn(up * (90 * rad));
    CHECK(update(s, {}).phase == Phase::Parked);

    // Rolling drives one side down too fast even with little sideways motion.
    s.attitude = {};
    s.velocity = {0, -2, 0};
    s.rate = forward * .3;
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
    s = burn({}, up, 480);
    s = burn(s, {}, 120);
    s = update(s, {.thrustAxes = up, .wheel = -4});
    s = burn(s, up + forward, 420);
    s = turnAround(s);
    s = burn(s, up + forward, 420);
    CHECK(prepare(s).hud.padDistance > 2000);
    CHECK(prepare(s).hud.speed < 2);
    s = burn(s, up + forward, 420);
    s = turnAround(s);
    s = burn(s, up + forward, 420);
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
    CHECK(stoppingDistance(10, 2) == 25);
    CHECK(!stoppingDistance(10, 0));
    State s = airborne(4);
    s.velocity = {0, -10, 0};
    CHECK(prepare(s).hud.warning == Warning::TooLow);
    s.throttle = .4;
    CHECK(prepare(s).hud.warning == Warning::NoBraking);
    s.attitude = turn(forward * (90 * rad));
    CHECK(near(prepare(s).hud.bank, -90 * rad));
    CHECK(near(prepare(s).hud.clearance, 4));
    s.position = right * (radius + eyeHeight + 50);
    s.attitude = turn(forward * (90 * rad));
    CHECK(near(prepare(s).hud.bank, 0));
    CHECK(near(prepare(s).hud.clearance, 50));
    CHECK(near(prepare(s, true).viewForward.x, -1));
    auto stick = update(airborne(100), {.mouseX = 50});
    auto held = update(stick, {});
    CHECK(near(held.rate.z, 2 * stick.rate.z));
    auto neutral = update(held, {.center = true});
    CHECK(near(held.rate.z, neutral.rate.z));
    auto impulse = update(airborne(100), {.mouseX = 50, .swapMode = true});
    CHECK(near(impulse.rate.z, update(impulse, {}).rate.z));
    CHECK(near(update(impulse, {.mouseY = 100, .look = true}).rate.x, 0));
}

void replay() {
    // Sample the same short flight at three display cadences.
    State result{};
    for (int hz : {30, 60, 144}) {
        State s;
        int display = 0;
        for (int i = 0; i < 720; ++i) {
            Controls c;
            if (i < 240 || (i >= 360 && i < 599)) c.thrustAxes = up;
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

void stallDisplay() {
    using namespace std::chrono_literals;
    Exchange e;
    send(e, {.thrustAxes = up, .wheel = -1}, true, false);
    auto old = readSnapshot(e);
    auto scene = prepare(old->state);
    std::jthread worker(simulate, std::ref(e));
    std::this_thread::sleep_for(250ms);
    auto latest = readSnapshot(e);
    CHECK(latest->state.tick >= 15);
    CHECK(prepare(old->state) == scene);
    auto expected = update({}, {.thrustAxes = up, .wheel = -1});
    expected = burn(expected, up, int(latest->state.tick) - 1);
    CHECK(expected == latest->state);
    std::printf("250 ms display stall: %llu physics ticks, %.2f ms snapshot age\n",
                (unsigned long long)latest->state.tick,
                std::chrono::duration<double, std::milli>(Clock::now() - latest->published).count());
}

int main() {
    physics();
    thrusters();
    approaches();
    instruments();
    replay();
    stallDisplay();
    std::puts("Flight checks passed");
}
