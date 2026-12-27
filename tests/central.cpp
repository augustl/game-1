#include "menu.hpp"
#include <cstdio>
#include <cstdlib>

#define CHECK(test)                                                                                                \
    do {                                                                                                           \
        if (!(test)) {                                                                                             \
            std::fprintf(stderr, "Central line %d: %s\n", __LINE__, #test);                                        \
            std::exit(1);                                                                                          \
        }                                                                                                          \
    } while (false)

static void run(State *s, int ticks, Vec motion = {}) {
    for (int i = 0; i < ticks; ++i)
        *s = update(*s, {.thrustAxes = motion});
}

static void click(State *s, Switch key, Vec point) {
    auto scene = prepare(*s);
    Vec delta = vec_sub(point, scene.berthEye);
    double k = scene.bayFocal * scene.zoom / dot(delta, scene.viewForward);
    double x = k * dot(delta, scene.viewRight), y = -k * dot(delta, scene.viewUp);
    CHECK(k > 0 && std::abs(x) < 640 && std::abs(y) < 360);
    CHECK(pointerHit(scene, x, y).control == key);
    Controls c{};
    c.clicks.set(size_t(key));
    *s = update(*s, c);
}

static Vec terminalPosition(Rotation frame, double x, double y, double z) {
    return rotate(frame, {x, moon.radius + y, z});
}

static void freightFootprint() {
    auto s = dispatch();
    for (auto site : {Depot::Central, Depot::NorthRidge}) {
        s.attitude = terminalFrame(site);
        s.position = terminalPosition(s.attitude, 0, 3, 84);
        CHECK(blockedByTerminal(s, s.position));
        CHECK(!blockedByTerminal(s, terminalPosition(s.attitude, 0, 5, 135)));
        CHECK(!blockedByTerminal(s, terminalPosition(s.attitude, 0, 24, 135)));
        CHECK(!blockedByTerminal(s, terminalPosition(s.attitude, 0, 3, terminalEnd + 12)));
        for (double x : {-16., 16.})
            CHECK(groundHeight(terminalPosition(s.attitude, x, 0, terminalEnd), moon) == 0);
    }
}

static void separateWorlds() {
    auto s = quarters();
    auto home = prepare(s);
    CHECK(home.district.active && !home.showWarehouse && !home.liftCameras);
    CHECK(!s.phone.order && !s.phone.dispatch && !atBerth(s));
    CHECK(helpPage(home).title == "OFF DUTY / HAB 03");
    CHECK(cockpitHit(prepare(s), 0, 0) == Switch::None);
    run(&s, 330, forward);
    CHECK(s.ground.feet.z > 73 && s.ground.feet.z < 73.5);
    run(&s, 78, vec_scale(forward, -1));
    click(&s, Switch::FlatLight, {1.54, 1.71, 73.19});
    CHECK(!prepare(s).district.light);
    click(&s, Switch::FlatDoor, {1.54, 1.32, 73.19});
    run(&s, flatTravel);
    CHECK(s.district.door == flatTravel);
    auto threshold = s;
    threshold.ground.feet = {0, 0, 73};
    threshold.district.open = false;
    run(&threshold, flatTravel);
    CHECK(threshold.district.open && concourseClear(threshold.ground.feet, threshold.district));
    s.cabLook = {};
    run(&s, 3100, forward);
    CHECK(std::abs(s.ground.feet.z - (concourseEnd + walkerRadius)) < .02);
    s = update(s, {.serviceBay = true, .seat = true});
    CHECK(s.ground.place == Place::Foot && !s.wash.active);
    CHECK(update(s, {.reset = true}).district.active);
    auto fresh = update(s, {.restart = true});
    CHECK(fresh.district.active && fresh.ground.feet == quarters().ground.feet);

    for (auto bay : {opening(), receiving()}) {
        bay.ground.place = Place::Foot;
        bay.ground.feet = {0, 0, 17};
        run(&bay, 300, vec_scale(forward, -1));
        CHECK(std::abs(bay.ground.feet.z - (warehouseEnd - walkerRadius)) < .02);
        auto view = prepare(bay);
        CHECK(view.showWarehouse && !view.district.active && !view.posting && !view.tram.z);
        CHECK(helpPage(view).title == "ON FOOT");
        CHECK(!bay.district.tramTick);
        CHECK(facilityHit(bay.district, vec_add(homeScreen, forward), vec_scale(forward, -1)) == Switch::None);
        CHECK(facilityHit(home.district, vec_add(warehouseScreen, forward), vec_scale(forward, -1)) == Switch::None);
    }
}

static void transit() {
    auto s = quarters();
    s.cabLook = {};
    s.ground.feet = {-3.8, 0, 66};
    run(&s, 120);
    run(&s, 30, vec_scale(right, -1));
    CHECK(s.ground.feet.x < -4.2);
    run(&s, 1200);
    CHECK(prepare(s).tram.z == 66 && prepare(s).tram.opening == 1);
    run(&s, 60, vec_scale(right, -1));
    CHECK(s.ground.feet.x < -5);
    s = update(s, {.phone = PhoneAction::Toggle});
    double stride = s.player.stride;
    run(&s, 16 * 120);
    CHECK(s.phone.held && s.player.stride == stride);
    CHECK(std::abs(s.ground.feet.z - 28) < 1e-6);
    s = update(s, {.phone = PhoneAction::Toggle});
    auto returning = s;
    run(&returning, 16 * 120);
    CHECK(std::abs(returning.ground.feet.z - 66) < 1e-6);
    run(&s, 120, right);
    CHECK(s.ground.feet.x > -4);
    run(&s, 15 * 120);
    run(&s, 120, vec_scale(right, -1));
    CHECK(s.ground.feet.x > -4 && std::abs(s.ground.feet.z - 28) < 1e-6);
}

static void shops() {
    auto s = quarters();
    auto before = s;
    s.ground.feet = {3, 0, 48};
    s.cabLook = {90 * rad, .19};
    for (int i : {1, 2, 0}) {
        click(&s, Switch::NextShip, {4.72, 1.16, 48});
        CHECK(prepare(s).district.model == i && s.ship == before.ship);
    }
    s.ground.feet.z = 31;
    CHECK(prepare(s).posting == s.content.order);
    for (auto job : s.content.offers) {
        click(&s, Switch::NextPosting, {4.72, 1.12, 31});
        CHECK(prepare(s).posting == job);
    }
    CHECK(s.phone == before.phone && s.computer == before.computer);
    click(&s, Switch::NextPosting, {4.72, 1.12, 31});
    CHECK(prepare(s).posting == s.content.order);
    s.ground.feet.z = 63;
    click(&s, Switch::Soup, {4.72, 1.34, 62.56});
    click(&s, Switch::Stew, {4.72, 1.34, 63.44});
    click(&s, Switch::Meal, {4.53, .82, 63});
    CHECK(s.district.mealsLeft == 5 && s.district.meal == Lunch::Soup);
    CHECK(s.district.carried == Lunch::None);
    run(&s, heatTicks);
    click(&s, Switch::Meal, {4.53, .82, 63});
    CHECK(s.district.carried == Lunch::Soup && s.district.meal == Lunch::None);
    s.ground.feet = {.15, 0, 79.25};
    s.cabLook = {180 * rad, .46};
    click(&s, Switch::Placemat, {.24, .86, 80.63});
    CHECK(s.district.desk == Lunch::Soup && s.district.carried == Lunch::None);
    click(&s, Switch::Placemat, {.24, .86, 80.63});
    auto v = prepare(s);
    click(&s, Switch::Eat,
          vec_sub(vec_add(vec_add(v.berthEye, vec_scale(v.viewRight, lunchPosition.x)), vec_scale(v.viewUp, lunchPosition.y)),
              vec_scale(v.viewForward, lunchPosition.z)));
    CHECK(s.district.desk == Lunch::None && s.district.carried == Lunch::None);
}

int main() {
    freightFootprint();
    separateWorlds();
    transit();
    shops();
}
