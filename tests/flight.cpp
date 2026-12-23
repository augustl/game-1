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
    CHECK(near(length(gravity(up * radius)), g));
    CHECK(near(gravity(right * (2 * radius)).x, -g / 4));
    CHECK(near(altitude(right * (radius + eyeHeight + 30)), 30));
    State s;
    CHECK(update(s, {}).phase == Phase::Parked);
    auto hop = burn(s, up, 120);
    CHECK(s.tick == 0 && near(altitude(hop.position), 4.905, .001));
    CHECK(near(hop.velocity.y, 9.81, .001) && near(hop.load, 2));
    auto coast = burn(hop, {}, 120);
    CHECK(near(coast.velocity.y, 0, .002) && coast.load == 0);
    CHECK(burn(coast, {}, 180).phase == Phase::Crashed);
    auto descent = burn(coast, {}, 120);
    auto brake = burn(descent, up, 119);
    CHECK(brake.phase == Phase::Flying);
    CHECK(burn(brake, {}, 30).phase == Phase::Parked);

    // The drive has a finite thrust output: combining axes must not exceed
    // the 2 g load of a single axis.
    CHECK(burn(airborne(500), up + forward + right, 1).load <= 2.001);
    auto flying = airborne(500);
    flying.velocity = {23, 0, 0};
    CHECK(near(burn(flying, {}, 12).velocity.x, 23, 1e-5));
    CHECK(near(burn(flying, {}, 12).load, 0));
    auto fast = airborne(500);
    fast.velocity.x = 10000;
    CHECK(burn(fast, right, 120).velocity.x > 10019);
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
    // Touchdown limits should include rotation: a ship spinning at 360 deg/s
    // is not parked, even with gentle sink, no drift and no tilt.
    s = airborne(.005);
    s.velocity = {0, -1, 0};
    s.rate.y = 360 * rad;
    CHECK(update(s, {}).phase == Phase::Crashed);
    auto mast = airborne(4);
    mast.position.x = beacon.x;
    mast.position.z = beacon.y;
    CHECK(update(mast, {}).phase == Phase::Crashed);
    mast.position.y += 1;
    CHECK(update(mast, {}).phase == Phase::Flying);

    // Fly over 2 km, cancel drift, return and touch down. Only pilot axes drive this replay.
    s = burn({}, up, 240);
    s = burn(s, {}, 240);
    s = update(s, {.thrustAxes = up, .wheel = -10});
    // Gravity points back toward the launch site on the outbound leg.
    // Extend both forward burns by 25 ms to compensate for the 28 m overshoot.
    s = burn(s, up + forward, 1743);
    s = burn(s, up - forward, 1737);
    CHECK(prepare(s).hud.padDistance > 2000);
    s = burn(s, up - forward, 1737);
    s = burn(s, up + forward, 1743);
    std::printf("final z %.3f speed %.3f alt %.3f\n", s.position.z, s.velocity.z, altitude(s.position));
    CHECK(prepare(s).hud.onPad);
    CHECK(prepare(s).hud.speed < 2);
    s = update(s, {.wheel = 10});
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
        for (int i = 0; i < 600; ++i) {
            Controls c;
            if (i < 120 || (i >= 360 && i < 479)) c.thrustAxes = up;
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
    approaches();
    instruments();
    replay();
    stallDisplay();
    std::puts("Flight checks passed");
}
