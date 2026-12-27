#include "prepare.hpp"
#include "transfer.hpp"
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "Transfer line %d: %s\n", __LINE__, #x); std::exit(1); } } while (false)

static void checkCrossing(const State &a, const State &b) {
    auto before = inertialMotion(a), after = inertialMotion(b);
    Vec delta = vec_sub(after.position, before.position);
    CHECK(length(vec_sub(delta, vec_scale(vec_add(before.velocity, after.velocity), (.5*dt)))) < 1e-6);
    CHECK(length(vec_sub(before.velocity, after.velocity)) < .01);
    auto first = prepare(a), last = prepare(b);
    CHECK(first.system.detail == 0 && last.system.detail == 0);
    CHECK(first.weather == last.weather && first.weatherSeconds == a.tick*dt);
    CHECK(std::abs(last.weatherSeconds - first.weatherSeconds - dt) < 1e-9);
    CHECK(length(vec_sub(vec_sub(first.system.home, last.system.home), delta)) < 1e-6);
    CHECK(length(vec_sub(first.system.satellite, last.system.satellite)) < 50);
    CHECK(length(vec_sub(first.viewForward, last.viewForward)) < 1e-8);
    CHECK(std::abs(first.system.planet.closing - last.system.planet.closing) < .1);
    CHECK(std::abs(first.system.lunar.closing - last.system.lunar.closing) < .1);
    CHECK(a.phone == b.phone && a.bay == b.bay && a.ship == b.ship);
    CHECK(a.rate == b.rate && b.load == 0);
}

static void crossingWithCargo() {
    auto s = dispatch();
    s.phase = Phase::Flying;
    s.tick = 87382;
    s.computer.inertial = true;
    s.position = vec_scale(up, (lunarFrame - 3));
    s.velocity = vec_scale(up, 1000);
    auto crossed = update(s, {});
    CHECK(crossed.body == practice && crossed.job == Job::Dispatch);
    CHECK(crossed.computer.inertial && !crossed.computer.active.count);
    CHECK(crossed.otherComputer.active == s.computer.active);
    CHECK(prepare(crossed).hud.fuelFraction == s.fuelKg / cellCapacityKg);
    checkCrossing(s,crossed);
    auto spent = update(crossed, {.thrustAxes = right});
    CHECK(spent.fuelKg < s.fuelKg && spent.ship.massKg < s.ship.massKg);
    crossed.velocity = vec_sub(moonAt(crossed.tick).velocity, vec_scale(up, 1000));
    auto back = update(crossed, {});
    CHECK(back.body == moon && back.computer == s.computer);
    checkCrossing(crossed,back);
    // Crossing the surface fix coordinates on Home cannot deliver a lunar order.
    recordLanding(&crossed, padNormal(Depot::NorthRidge));
    CHECK(crossed.job == Job::Dispatch);
}

static void flyby() {
    auto start = transferStart();
    State s = start;
    const auto shortcut = transferStart(s.content,true);
    CHECK(shortcut.body == practice && shortcut.phase == Phase::Flying);
    for (uint64_t i=0; i<shortcut.tick; ++i) {
        auto next = update(s,{});
        if (s.body != next.body) checkCrossing(s,next);
        s = next;
    }
    CHECK(s.tick > 900/dt && s.tick < 940/dt);
    s.job = Job::Approach;
    CHECK(s == shortcut);
    CHECK(prepare(s).system.detail == 0);
    CHECK(update(start,{.reset=true}) == start);
    double predicted = prepare(s).system.planet.periapsis;
    double low = 1e9;
    while (s.tick < 1060/dt) {
        s = update(s,{});
        CHECK(s.phase == Phase::Flying && s.body == practice);
        low = std::min(low, length(s.position)-practice.radius);
    }
    CHECK(low>9000 && low<9300 && std::abs(predicted-low)<.01);
    CHECK(prepare(s).system.detail == 1);
    CHECK(update(s,{.reset=true}) == shortcut);

    // Mirror and reverse this trajectory about the current lunar radius.
    // The Moon still moves forward. A return coast should now meet it.
    auto axis = unit(moonAt(s.tick).position);
    Rotation flip = turn(vec_scale(axis, (180*rad)));
    s.position = rotate(flip, s.position);
    s.velocity = vec_scale(rotate(flip, s.velocity), -1);
    auto duration = s.tick;
    for (uint64_t i=0;i<duration;++i) {
        auto next = update(s,{});
        if (s.body != next.body) checkCrossing(s,next);
        s = next;
    }
    CHECK(s.phase == Phase::Flying && s.body == moon);
    CHECK(length(vec_sub(s.position, rotate(flip, start.position))) < .1);
    CHECK(length(vec_add(s.velocity, rotate(flip, start.velocity))) < .001);
    std::printf("Home pass %.1f m, return error %.6f m\n", low, length(vec_sub(s.position, rotate(flip, start.position))));
}

// A short downward burn changes the low pass. Terrain can still intercept
// a path whose periapsis is above the reference sphere.
static void correction(int seconds) {
    auto s = transferStart();
    double low = 1e9;
    for (int i=0; i<1100/dt && s.phase==Phase::Flying; ++i) {
        s = update(s,{.thrustAxes = i < seconds/dt ? vec_scale(up, -1) : Vec{}});
        if (s.body == practice) low = std::min(low, altitude(s.position,s.body));
    }
    if (seconds == 6) CHECK(s.phase == Phase::Flying && low>2800 && low<3000);
    else CHECK(s.phase == Phase::Crashed && low>500 && low<1000);
}

static void localEnvironment() {
    auto s = transferStart();
    s.position = vec_scale(up, (moon.radius+90000));
    CHECK(prepare(s).system.detail == 0);
    s.position = vec_scale(up, (moon.radius+55000));
    CHECK(std::abs(prepare(s).system.detail-.5)<.001);
    s.body = practice;
    s.position = vec_scale(up, (practice.radius+112500));
    CHECK(std::abs(prepare(s).system.detail-.5)<.001);
    s.position = vec_scale(up, (practice.radius+100));
    s = update(s, {.setWeather=Weather::Rain, .setWind=Wind::Gale});
    CHECK(prepare(s).rain == 1 && length(localWind(s))>0 && s.cockpit.glass.wet>0);
    s.body = moon;
    s.position = vec_scale(up, (moon.radius+100));
    auto lunar = prepare(s);
    CHECK(lunar.weather == Weather::Rain && lunar.weatherSeconds == s.tick*dt);
    CHECK(lunar.rain == 0 && localWind(s) == Vec{});
    CHECK(!directSun(s,unit(vec_scale((vec_add(moonAt(s.tick).position, s.position)), -1))));
}

int main() {
    crossingWithCargo();
    localEnvironment();
    flyby();
    correction(6);
    correction(8);
}
