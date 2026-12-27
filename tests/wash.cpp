#include "prepare.hpp"
#include <cstdio>
#include <cstdlib>
#include <utility>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "Wash line %d: %s\n", __LINE__, #x); std::exit(1); } } while (false)

namespace {
State run(State s, int ticks, Controls c = {}) {
    for (int i = 0; i < ticks; ++i) s = update(s, c);
    return s;
}

struct Amount {
    double soil{}, suspended{}, foam{}, water{};
};

Amount amount(const State &s, int from = 0, int to = Coating::rows * Coating::panels) {
    Amount a{};
    for (int i = from * Coating::width; i < to * Coating::width; ++i) {
        const Film &t = s.wash.finish.film->cells[i];
        CHECK(t.soil >= 0 && t.mud >= 0 && t.foam >= 0 && t.water >= 0);
        a.soil += t.soil;
        a.suspended += t.mud;
        a.foam += t.foam;
        a.water += t.water;
    }
    return a;
}

void checkFlow() {
    State start = washStart();
    CHECK(start.wash.active);
    auto dirty = amount(start);
    auto old = prepare(start);
    auto foam = run(start, 60, {.foam = true});
    CHECK(amount(foam).foam > 10);
    CHECK(amount(foam).soil == dirty.soil);
    CHECK(amount(foam, Coating::rows).foam == 0); // No spray through the cargo door.
    auto soaked = run(foam, 240);
    auto rinse = run(soaked, 48, {.rinse = true});
    auto bare = run(start, 48, {.rinse = true});
    double cleaned = dirty.soil - amount(rinse).soil;
    double unassisted = dirty.soil - amount(bare).soil;
    CHECK(unassisted > 0 && cleaned > 3 * unassisted);
    CHECK(amount(rinse).suspended > 0);
    CHECK(amount(rinse, 0, 10).suspended == 0);
    auto trail = run(rinse, 160);
    CHECK(amount(trail, 0, 10).suspended > 0);
    auto dry = run(trail, 600);
    auto end = amount(dry);
    CHECK(dry.wash.finish.film->drainedMud > 0);
    CHECK(std::abs(dirty.soil - end.soil - end.suspended - dry.wash.finish.film->drainedMud) < .005);
    CHECK(prepare(start) == old && amount(start).foam == 0);
    auto wall = update(start, {.panX = 180*rad/.0026});
    CHECK(prepare(wall).gun.reach == 10);
    CHECK(amount(run(wall, 48, {.foam = true})).foam == 0);
    std::printf("Dirt lifted by a 0.4 s rinse, dry %.2f, pre-soaked %.2f\n", unassisted, cleaned);
}

void checkRedeposition() {
    // Start with the bottom two metres spotless. The lance points above them.
    auto start = washStart();
    auto film = *start.wash.finish.film;
    for (int i = 0; i < 20 * Coating::width; ++i) film.cells[i] = {};
    start.wash.finish = hullFinish(std::move(film));
    auto soaked = run(run(start, 60, {.foam = true}), 240);
    auto rinse = run(soaked, 48, {.rinse = true});
    CHECK(amount(rinse, 0, 10).soil == 0);
    auto trail = run(rinse, 160);
    auto bottom = amount(trail, 10, 18);
    CHECK(bottom.suspended > 0 && bottom.soil > 1);
    auto dry = run(trail, 1200);
    CHECK(amount(dry, 10, 18).suspended == 0);
    CHECK(amount(dry, 10, 18).soil >= bottom.soil);
    CHECK(dry.wash.finish.film->cells[14 * Coating::width + 40].soil == 0);
    auto out = update(dry, {.serviceBay = true});
    CHECK(amount(out, 10, 18).soil == amount(dry, 10, 18).soil);
    CHECK(std::abs(amount(start).soil - amount(dry).soil - amount(dry).suspended -
                   dry.wash.finish.film->drainedMud) < .005);

    // Point the jet at the streak. It should lift the deposited grit again.
    auto lower = update(dry, {.panY = 100});
    auto cleaned = run(run(lower, 240, {.rinse = true}), 600);
    CHECK(amount(cleaned, 10, 18).soil < .5 * amount(dry, 10, 18).soil);
}

void checkRig() {
    auto s = washStart();
    auto cab = prepare(s);
    auto raised = run(s, 720, {.thrustAxes = {0,0,-1}, .rotation = {0,-1,0}});
    CHECK(raised.wash.platform.y == 7.65 && raised.wash.platform.z == 1.24);
    CHECK(prepare(raised).eye.y > 9);
    CHECK(prepare(raised, View::Chase).eye != prepare(raised).eye);
    CHECK(cab.eye.y < 2.4);
    raised = update(raised, {.panY = 235});
    CHECK(prepare(raised).gun.reach < 10);
    auto roof = run(raised, 36, {.foam = true});
    CHECK(amount(roof, 3*Coating::rows+60, 4*Coating::rows).foam > 0);
    auto side = run(s, 540, {.thrustAxes = {1,0,0}});
    side = run(side, 510, {.thrustAxes = {0,0,-1}});
    side = run(side, 420, {.thrustAxes = {-1,0,0}});
    CHECK(side.wash.platform.x == 8.15 && side.wash.platform.z < 0);
    auto lowered = run(raised, 720, {.rotation = {0,1,0}});
    CHECK(lowered.wash.platform.y == .69);
}

void checkService() {
    auto s = dispatch();
    s.throttle = .1;
    s = run(s, 180, {.thrustAxes = {0,1,0}});
    CHECK(s.phase == Phase::Parked && s.wash.finish.dust > 0 && !s.wash.finish.film);
    s = run(s, 240);
    auto bay = update(s, {.serviceBay = true});
    CHECK(bay.wash.active && amount(bay).soil > 0);
    CHECK(prepare(s, View::Chase).wash.finish.dust == s.wash.finish.dust);
    auto washed = run(bay, 120, {.rinse = true});
    auto out = update(run(washed, 540), {.serviceBay = true});
    CHECK(!out.wash.active && out.wash.finish.dust == 0 && amount(out).soil < amount(bay).soil);
    CHECK(out.phone == s.phone && out.bay == s.bay && out.ship == s.ship);
    CHECK(out.tick == s.tick && out.ground == s.ground);
    CHECK(prepare(out, View::Chase).wash.finish.film == out.wash.finish.film);
    CHECK(amount(update(out, {.serviceBay = true})).soil == amount(out).soil);
    s.phase = Phase::Flying;
    CHECK(!update(s, {.serviceBay = true}).wash.active);
    CHECK(!update(receiving(), {.serviceBay = true}).wash.active);
    CHECK(!update(opening(), {.serviceBay = true}).wash.active);
}
} // namespace

int main() {
    checkFlow();
    checkRedeposition();
    checkRig();
    checkService();
}
