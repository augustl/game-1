#include "prepare.hpp"
#include <cstdio>
#include <cstdlib>

#define CHECK(x)                                                                                       \
    do {                                                                                               \
        if (!(x)) {                                                                                    \
            std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #x);                                \
            std::exit(1);                                                                              \
        }                                                                                              \
    } while (false)

// A local job, with the two dispatchers listed in reverse geographical order.
constexpr auto localJob = R"(
[delivery]
origin = "central.bay04"
destination = "central.pad01"
owner = "RIDGE HAULAGE"
cargo = "SPARE PARTS"
waybill = "RIDGE-000017"
flight_order = "FL-0100"
fuel_kg = 80
credits = 230

[[dispatchers]]
workplace = "north-ridge.tower"
offset_ticks = 0

[[dispatchers]]
workplace = "central.tower"
offset_ticks = 600
)";

static State land(State s, Depot site) {
    Vec normal = padNormal(site);
    s.position = vec_scale(normal, (moon.radius + eyeHeight + .001));
    s.attitude = padFrame(site);
    s.velocity = vec_scale(normal, -1);
    s.phase = Phase::Flying;
    return update(s, {});
}

static void alternateShift() {
    auto s = dispatch(parseShift(localJob));
    auto scene = prepare(s);
    CHECK(scene.phone.order->origin == "CENTRAL / BAY 04");
    CHECK(scene.phone.order->destination == "CENTRAL 01");
    CHECK(scene.phone.order->cargo == "SPARE PARTS");
    CHECK(scene.phone.order->flightOrder == "FL-0100");
    CHECK(scene.phone.order->waybill == "RIDGE-000017");
    CHECK(scene.phone.order->customer == "RIDGE HAULAGE");
    CHECK(scene.ship.owner == "RIDGE HAULAGE");
    CHECK(s.fuelKg == 80 && s.ship.massKg == 10026);
    CHECK(scene.hud.onPad && scene.hud.targetPad == Fix::Central);
    CHECK(scene.towers[size_t(Depot::Central)].reach == 1 && scene.towers[size_t(Depot::NorthRidge)].reach == 0);

    CHECK(s.computer.active == directRoute(Depot::Central));
    operateComputer(&s, {NavKey::Choose, int(Fix::Ridge)});
    operateComputer(&s, {NavKey::Execute});
    CHECK(s.computer.active == directRoute(Depot::NorthRidge));
    CHECK(prepare(s).phone.order->destination == "CENTRAL 01");
    CHECK(prepare(s).hud.targetPad == Fix::Ridge);
    auto wrong = land(s, Depot::NorthRidge);
    CHECK(!wrong.computer.active.count && prepare(wrong).hud.targetPad == Fix::Ridge);
    CHECK(wrong.phase == Phase::Parked && wrong.job == Job::Dispatch);
    CHECK(prepare(wrong).depot == Depot::NorthRidge && prepare(wrong).hud.onPad);
    CHECK(onFlightPad(wrong));
    CHECK(land(s, Depot::Central).job == Job::Arrived);
    auto empty = opening(s.content);
    CHECK(atBerth(empty) && empty.ground.bridges[size_t(Depot::Central)].connecting);
    empty.ground.place = Place::Pilot;
    empty.ground.engines = true;
    auto arrived = land(empty, Depot::Central);
    CHECK(arrived.phase == Phase::Parked && arrived.job == Job::Dispatch);
    empty.bay.pallets[0].support = Support::Ship;
    CHECK(land(empty, Depot::Central).job == Job::Arrived);

    s.ship.owner = "ANOTHER OWNER";
    s.fuelKg = 0;
    CHECK(prepare(s).phone.order->owner == "RIDGE HAULAGE");
    CHECK(update(s, {.reset = true}).fuelKg == 80);
    s.phase = Phase::Crashed;
    auto rescue = update(s, {.reset = true});
    CHECK(driving(rescue) && rescue.phone.assignment == Assignment::Delivery);
    CHECK(rescue.phone.order == scene.phone.order);
    auto restart = update(rescue, {.restart = true});
    CHECK(restart.content == s.content && restart.fuelKg == 80);
    CHECK(restart.phone.assignment == Assignment::Delivery && restart.phone.order == scene.phone.order);
}

static void staffOneTower() {
    std::string text = localJob;
    text.resize(text.rfind("[[dispatchers]]"));
    auto s = dispatch(parseShift(text));
    auto scene = prepare(s);
    CHECK(scene.towers[size_t(Depot::NorthRidge)].staffed && !scene.towers[size_t(Depot::Central)].staffed);
    text.replace(text.find("north-ridge.tower"), std::string_view("north-ridge.tower").size(), "central.tower");
    s = dispatch(parseShift(text));
    auto moved = prepare(s);
    CHECK(moved.towers[size_t(Depot::Central)].staffed && !moved.towers[size_t(Depot::NorthRidge)].staffed);
    CHECK(moved.towers[size_t(Depot::NorthRidge)].contact == scene.towers[size_t(Depot::NorthRidge)].contact);
    CHECK(length(moved.towers[size_t(Depot::NorthRidge)].contact) > 1900);
    text.resize(text.find("[[dispatchers]]"));
    auto vacant = prepare(dispatch(parseShift(text)));
    CHECK(!vacant.towers[size_t(Depot::Central)].staffed && !vacant.towers[size_t(Depot::NorthRidge)].staffed);
}

static void invalid(std::string_view before, std::string_view after, std::string_view message,
                    std::string text = localJob) {
    text.replace(text.find(before), before.size(), after);
    auto error = shiftValidationError(text);
    CHECK(error && error->find(message) != std::string::npos);
}

int main() {
    const auto &shift = openingShift();
    CHECK(shift.destination == Depot::NorthRidge && shift.fuelKg == 54);
    CHECK(shift.order->cargo == "PUMP ASSEMBLY" && shift.order->owner == "CENTRAL FREIGHT");
    CHECK(shift.order->customer == "RIDGE WATER" && shift.offers[0]->customer == "LUNA HYDRAULICS");
    CHECK(shift.offers[1]->customer == "GEO SURVEY");
    invalid("credits = 230", "credits = 230\ncustomer = \"INVALID!\"", "customer");
    CHECK(shift.order->destination == "NORTH RIDGE 02" && shift.order->pad == "PAD 02");
    CHECK(shift.dispatcherOffsets[size_t(Depot::Central)] == 0 && shift.dispatcherOffsets[size_t(Depot::NorthRidge)] == 635);
    CHECK(shift.order->credits == 360 && shift.offers[0]->item == Item::Valve);
    CHECK(shift.offers[1]->item == Item::Samples && shift.offers[1]->target == Depot::Central);
    invalid("credits = 230", "credits = -1", "credits");
    constexpr auto gig = R"(
[[gigs]]
item = "ridge.parcel"
flight_order = "EX-340"
cargo = "BORON"
waybill = "NR-3154"
credits = 40
)";
    auto custom = std::string(localJob) + gig;
    CHECK(!shiftValidationError(custom));
    auto offers = parseShift(custom).offers;
    CHECK(!offers[0] && offers[1]->credits == 40 && offers[1]->cargo == "BORON");
    CHECK(offers[1]->returnCargo.empty());
    invalid("credits = 40", "credits = 40\nreturn_cargo = \"TOO LONG FOR THE PHONE\"", "return_cargo", custom);
    invalid("NR-3154", "RIDGE-000017", "Duplicate waybill", custom);
    invalid("NR-3154", "NR-120658", "Reserved waybill", custom);
    invalid("NR-3154", "CT-441", "Reserved waybill", custom);
    invalid("NR-3154", "STOCK", "Reserved waybill", custom);
    invalid("ridge.parcel", "ridge.unknown", "Unknown item", custom);
    invalid("credits = 40", "credits = 10000", "credits", custom);
    invalid("credits = 40", "", "credits", custom);
    invalid("ridge.parcel", "ridge.pallet", "Duplicate waybill", custom + gig);
    invalid("NR-3154", "NR-3179", "Duplicate item", custom + gig);
    alternateShift();
    staffOneTower();
    invalid("central.bay04", "central.pad01", "Unknown loading bay");
    invalid("central.pad01", "central.tower", "Unknown location");
    invalid("north-ridge.tower", "central.tower", "Duplicate dispatcher");
    invalid("600", "1680", "offset_ticks");
    invalid("fuel_kg = 80", "fuel_kg = 301", "fuel_kg");
    invalid("fuel_kg = 80", "", "fuel_kg");
    invalid("cargo", "cargoo", "cargoo");
    invalid("SPARE PARTS", "TOO LONG FOR THE PHONE", "cargo");
    invalid("[delivery]", "[delivery", "line");
}
