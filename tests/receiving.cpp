#include "prepare.hpp"
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "Receiving line %d failed: %s\n", __LINE__, #x); std::exit(1); } } while (false)

static void run(State &s, int ticks, Vec motion = {}, double lever = 0) {
    for (int i = 0; i < ticks; ++i) s = update(s, {.thrustAxes = motion, .rotation = up * lever});
}
static void press(State &s, Switch sw) {
    Controls c;
    c.clicks.set(size_t(sw));
    s = update(s, c);
}

static State unload() {
    State s = receiving();
    CHECK(atBerth(s) && s.ground.secured && !prepare(s).orderClosed);
    const auto mass = s.ship.massKg;
    const auto central = s.bay.lifts[Central];
    press(s, Switch::Shutter);
    s = update(s, {.seat = true});
    CHECK(s.ground.place == Place::Foot && prepare(s).depot == NorthRidge);
    s.cabLook = {};
    run(s, 60, forward * -1);
    run(s, 61, right * -1);
    run(s, 388, forward * -1);
    CHECK(s.ground.feet.z < hatch && s.ground.feet.z > hatch - 1.3);
    press(s, Switch::OpenStair);
    run(s, doorTime);
    run(s, 165, forward * -1);
    CHECK(s.ground.feet.y == 0 && length(s.ground.feet + up * 1.65 - serviceButton(1)) < 2.65);
    run(s, 41, right);

    auto locked = s;
    press(s, Switch::Unlock);
    CHECK(!s.ground.secured);
    for (State *test : {&locked, &s}) {
        auto &r = *test;
        run(r, 789, forward * -1);
        const auto &lift = r.bay.lifts[NorthRidge];
        r = update(r, {.seat = true});
        CHECK(driving(r) && prepare(r).depot == NorthRidge);
        run(r, 186, {}, -1);
        run(r, 80);
        CHECK(lift.lift > deck + .08 && lift.lift < deck + slot);
        run(r, 1100, forward);
        CHECK(lift.truck.position.z < hatch + 1.3);
        run(r, 90, {}, -1);
    }
    CHECK(onDeck(locked.bay) && locked.ship.massKg == mass);
    CHECK(!onDeck(s.bay) && carrying(s.bay, NorthRidge) && s.ship.massKg == mass - palletKg);
    const auto &p = s.bay.pallets[0];
    for (int i = 0; i < 1500 && p.position.z < inbound.z - 1.1; ++i) run(s, 1, forward * -1);
    run(s, 360, up);
    run(s, 430, {}, 1);
    CHECK(p.support == Support::Floor && p.site == NorthRidge);
    CHECK(std::abs(p.position.z - inbound.z) < .85);
    run(s, 240, forward * -1);
    run(s, 360, up);
    s = update(s, {.seat = true});
    CHECK(s.ground.place == Place::Foot && s.bay.lifts[Central] == central);
    CHECK(!prepare(s).orderClosed);
    return s;
}

int main() {
    unload();
}
