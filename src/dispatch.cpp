#include "ground.hpp"

State dispatch(const Shift &content) {
    State s{.job = Job::Dispatch, .body = moon, .content = content, .fuelKg = content.fuelKg,
            .phone = {.assignment = Assignment::Delivery, .order = content.order, .offers = content.offers},
            .computer = {.active = directRoute(content.destination), .page = Page::Route},
            .attitude = terminalFrame(Central)};
    s.bay.pallets[0] = {{0, deck, hatch - .88}, 0, Support::Ship};
    s.ship.massKg = s.ship.type.loadedWithoutFuelKg + s.fuelKg;
    return s;
}

static void atDock(State &s, Depot site) {
    s.cockpit.steering = Steering::Taxi;
    s.ground.parking = true;
    s.ground.engines = false;
    s.ground.bridges[site] = {bridgeOpen, true};
    s.attitude = terminalFrame(site);
    const double z = padOffset + berth, radius = moon.radius + eyeHeight;
    s.position = s.attitude.apply({0, std::sqrt(radius * radius - z * z), z});
}

State opening(Job job, const Shift &content) {
    State s = dispatch(content);
    atDock(s, Central);
    s.job = job;
    if (job == Job::Warehouse) s.phone.assignment = Assignment::Loading;
    s.bay.pallets[0] = {palletStand};
    s.ship.massKg -= palletKg;
    s.ground.shift = true;
    s.ground.place = Place::Forklift;
    s.ground.secured = false;
    s.ground.shutter = {true, doorTime};
    return s;
}

// Playtest shortcut. Park a loaded ship at the receiving end of the route.
State receiving(const Shift &content) {
    State s = dispatch(content);
    atDock(s, content.destination);
    s.job = Job::Arrived;
    s.computer = {};
    s.fuelKg *= .5;
    s.ship.massKg = s.ship.type.loadedWithoutFuelKg + s.fuelKg;
    return s;
}

void recordLanding(State &s, Vec normal) {
    // Landing ends the opening challenge. The receiver still needs the goods.
    if (s.body != moon || s.job != Job::Dispatch || s.bay.pallets[0].support != Support::Ship) return;
    if (surfaceDistance(s.body, normal, padNormal(s.content.destination)) <= padRadius)
        s.job = Job::Arrived;
}
