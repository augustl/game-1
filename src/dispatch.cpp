#include "ground.hpp"

State dispatch(const Shift &content) {
    State s{.job = Job::Dispatch, .body = moon, .content = content, .fuelKg = content.fuelKg,
            .phone = {.assignment = Assignment::Delivery, .order = content.order},
            .computer = {.active = directRoute(content.destination), .page = Page::Route},
            .attitude = terminalFrame(Central)};
    s.ship.massKg = s.ship.type.loadedWithoutFuelKg + s.fuelKg;
    return s;
}

State opening(Job job, const Shift &content) {
    State s = dispatch(content);
    s.job = job;
    if (job == Job::Warehouse) s.phone.assignment = Assignment::Loading;
    s.cockpit.steering = Steering::Taxi;
    const double z = padOffset + berth, radius = moon.radius + eyeHeight;
    s.position = s.attitude.apply({0, std::sqrt(radius * radius - z * z), z});
    s.ship.massKg -= palletKg;
    auto &g = s.ground;
    g.shift = true;
    g.bridges[Central] = {bridgeOpen, true};
    g.place = Place::Forklift;
    g.secured = g.engines = false;
    g.shutter = {true, doorTime};
    g.parking = true;
    return s;
}

void recordLanding(State &s, Vec normal) {
    // The pad shortcut starts loaded. A warehouse departure needs the actual pallet.
    if (s.job != Job::Dispatch || (s.ground.shift && s.bay.support != Support::Ship)) return;
    if (surfaceDistance(s.body, normal, padNormal(s.content.destination)) <= padRadius)
        s.job = Job::Delivered;
}
