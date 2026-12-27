#include "ground.hpp"

State dispatch(const Shift &content) {
    State s{.job = Job::Dispatch, .body = moon, .content = content, .fuelKg = content.fuelKg,
            .phone = {.assignment = Assignment::Delivery, .order = content.order, .offers = content.offers,
                      .dispatch = content.order},
            .computer = {.active = directRoute(content.destination), .page = Page::Route},
            .attitude = terminalFrame(Depot::Central)};
    s.bay.pallets[0] = {crateSeat, 0, Support::Ship};
    s.ship.massKg = s.ship.type.loadedWithoutFuelKg + s.fuelKg;
    return s;
}

State coldStart() {
    State s = dispatch();
    s.power = {false,false,false,false,0,0,0};
    s.ground.engines = false;
    s.ground.parking = true;
    s.cockpit.cabinLight = false;
    return s;
}

static void atDock(State *s, Depot site) {
    s->cockpit.steering = Steering::Taxi;
    s->ground.parking = true;
    s->ground.engines = false;
    s->ground.bridges[size_t(site)] = {bridgeOpen, true};
    s->attitude = terminalFrame(site);
    const double z = padOffset + berth, radius = moon.radius + eyeHeight;
    s->position = rotate(s->attitude, {0, std::sqrt(radius * radius - z * z), z});
}

State opening(const Shift &content) {
    State s = dispatch(content);
    atDock(&s, Depot::Central);
    s.bay.pallets[0] = {palletStand};
    s.ship.massKg -= palletKg;
    s.ground.start = BerthStart::Forklift;
    s.phone.floorPickup = true;
    s.ground.place = Place::Forklift;
    s.ground.clamp = {};
    s.ground.shutter = {true, doorTime};
    s.ground.airstair = {};
    return s;
}

State newGame(const Shift &content) {
    State s = opening(content);
    s.ground.place = Place::Foot;
    s.ground.start = BerthStart::StaffEntrance;
    s.phone.floorPickup = false;
    s.phone.page = PhonePage::Gigs;
    s.phone.offers = {}; // North Ridge advertises its loads at the receiving desk.
    s.ground.feet = staffEntrance;
    s.phone.held = true;
    s.player.phoneLift = phoneTicks;
    s.bay.lifts[size_t(Depot::Central)].truck.position = liftStand;
    s.bay.lifts[size_t(Depot::Central)].charge = .86;
    auto &spare = s.bay.spare.emplace();
    spare.number = 8;
    spare.truck.position = {-liftStand.x,0,liftStand.z};
    spare.charge = .42;
    spare.charger = 1;
    s.bay.benchPack = 1.;
    s.bay.centralPickup = pumpRack;
    s.bay.pallets[0] = {pumpRack, 90 * rad, Support::Rack};
    return s;
}

// Playtest shortcut. Park a loaded ship at the receiving end of the route.
State receiving(const Shift &content) {
    State s = dispatch(content);
    atDock(&s, content.destination);
    s.job = Job::Arrived;
    s.computer = {};
    s.fuelKg *= .5;
    s.ship.massKg = s.ship.type.loadedWithoutFuelKg + s.fuelKg;
    return s;
}

void recordLanding(State *s, Vec normal) {
    // Landing ends the opening challenge. The receiver still needs the goods.
    if (s->body != moon || s->job != Job::Dispatch || s->bay.pallets[0].support != Support::Ship) return;
    if (surfaceDistance(s->body, normal, padNormal(s->content.destination)) <= padRadius)
        s->job = Job::Arrived;
}
