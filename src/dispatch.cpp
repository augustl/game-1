#include "ground.hpp"

State dispatch(const Shift &content) {
    State s{.job = Job::Dispatch, .body = moon, .content = content, .fuelKg = content.fuelKg,
            .phone = {.assignment = Assignment::Delivery, .order = content.order, .offers = content.offers,
                      .dispatch = content.order},
            .computer = {.active = directRoute(content.destination), .page = Page::Route},
            .attitude = terminalFrame(Depot::Central)};
    for (Depot site : {Depot::Central, Depot::NorthRidge}) {
        auto &pool = s.bay.pools[size_t(site)];
        auto &lift = s.bay.lifts[size_t(site)];
        lift.number = site == Depot::Central ? 7 : 12;
        auto &spare = pool.spare.emplace();
        spare.number = lift.number + 1;
        spare.truck.position = {-liftStand.x,0,liftStand.z};
        spare.charger = 1;
        pool.benchPack = 1.;
    }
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
    s.ground.start = DispatchStart::Forklift;
    s.phone.floorPickup = true;
    s.ground.place = Place::Forklift;
    s.ground.clamp = {};
    s.ground.shutter = {true, doorTime};
    s.ground.airstair = {};
    return s;
}

static State centralShift(State s) {
    s.ground.place = Place::Foot;
    s.phone.offers = {}; // North Ridge advertises its loads at the receiving desk.
    // North Ridge keeps its first truck in the unloading lane.
    s.bay.lifts[size_t(Depot::Central)].truck.position = liftStand;
    for (auto &lift : s.bay.lifts) lift.charge = .86;
    for (auto &pool : s.bay.pools) pool.spare->charge = .42;
    s.bay.centralPickup = pumpRack;
    return s;
}

State newGame(const Shift &content) {
    auto s = centralShift(dispatch(content));
    s.ground.start = DispatchStart::FlightDeck;
    s.ground.parking = true;
    s.ground.feet = {-1.05, deck, pilotSeat.z + 1.88};
    s.cabLook = {27 * rad, 17 * rad};
    s.cockpit.hudSelected = true;
    // The outbound crew has already scanned and reported this pickup.
    s.phone.verified = s.phone.pickedUp = true;
    return s;
}

State warehouseStart(const Shift &content) {
    auto s = centralShift(opening(content));
    s.ground.start = DispatchStart::StaffEntrance;
    s.phone.floorPickup = false;
    s.phone.page = PhonePage::Gigs;
    s.ground.feet = staffEntrance;
    s.phone.held = true;
    s.player.phoneLift = phoneTicks;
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
