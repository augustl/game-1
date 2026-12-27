#pragma once
#include "phone.hpp"
#include "loose.hpp"
#include "wash.hpp"
#include "maintenance.hpp"
#include "freighter.hpp"
#include "warehouse.hpp"
#include "navigation.hpp"
#include <bitset>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

constexpr double dt = 1.0 / 120, eyeHeight = 3;
enum class Job { Practice, Dispatch, Arrived, Orbit, Transfer, Approach };
inline bool unlimited(Job job) {
    return job == Job::Practice || job == Job::Transfer || job == Job::Approach;
}

struct Ship {
    ShipClass type{freighter};
    std::string owner;
    double massKg{type.referenceKg};
    ShipRating required{ShipRating::C}; // Equipment rating, independent of the flight plan.
    bool operator==(const Ship &) const = default;
};

constexpr double levelLift(double massKg, double gravityMps2, double liftN) {
    return massKg * gravityMps2 / liftN;
}
constexpr double safeSink = 3, safeDrift = 2, safeTilt = 12 * rad;

enum class Phase { Parked, Flying, Crashed };
enum class Mouse { Stick, Impulse };
// Keep each group in panel order. The grip controls use the layout in prepare.hpp.
enum class Switch {
    Head, Flood, Wipe, WipeMode, Tint, Gear, Glovebox,
    Cabin, Hazards, Nav, Beacon, Strobe, Cooler, Warmer,
    Taxi, Rcs, Gimbal,
    Parking, Dock, Engines,
    Battery, Feed, Coolant, Start, Stop, Avionics,
    HoldCamera, RearCamera, DockCamera, BridgeRequest,
    PalletLever, OpenHatch, CloseHatch, OpenStair, CloseStair,
    HatchLock, StairLock, ShelfLeft, ShelfMiddle, ShelfRight, Tray, Socket, RackLeft, RackRight,
    ChargeLeft, ChargeRight, DropPlug, BoostCradle, TruckPort, SparePort,
    TrainingPC, SchoolForks, SchoolTaxi, SchoolHover, SchoolTurn, SchoolDock, SchoolBurn, SchoolLand,
    SchoolRetry, SchoolMenu, SchoolExit, SchoolPause,
    FlatDoor, FlatLight, NextShip, NextPosting, Soup, Stew, Meal, Placemat, Eat,
    Throttle, Reverse, Fine, Main, Lift, Port, Aft, Down, Starboard, LeftPedal, RightPedal, None
};
constexpr bool momentaryFlightKey(Switch sw) {
    return sw >= Switch::Main && sw <= Switch::RightPedal;
}
using Clicks = std::bitset<size_t(Switch::None)>;

// The developer clock changes the angle of sunlight at Central.
// Only the light completes a day in 60 seconds. Flight still runs at 1x.
struct SolarClock {
    double hour{6 + 40. / 60};
    bool cycling{};
    bool operator==(const SolarClock &) const = default;
};

enum class Wind { Calm, Breeze, Windy, Gale };
enum class Weather { Clear, Clouds, Rain, Fog };
constexpr double cloudBase = 1050, cloudTop = 3450; // metres above the practice sphere
struct Windscreen {
    double wet{};
    std::array<double, 32> arc{}; // Water in each angular strip swept by both blades.
    bool operator==(const Windscreen &) const = default;
};

enum class PilotView { Forward, Overhead, Computer, Throttle };

struct Controls {
    Vec thrustAxes{}; // right, up, aft
    Vec rotation{};   // up arrow, Q, left arrow (positive inputs)
    double mouseX{}, mouseY{}, wheel{};
    bool fine{}, look{}, center{}, swapMode{}, reset{}, restart{}, toggleReverser{};
    bool serviceBay{}, foam{}, rinse{};
    PhoneAction phone{};
    Clicks clicks{};
    Switch heldButton{Switch::None};
    bool seat{};
    double tintDelta{};
    int wiperSteps{};
    double panX{}, panY{}, zoomWheel{};
    bool recenterView{}, orbit{};
    std::optional<PilotView> pilotView{};
    std::optional<SolarClock> setSun{};
    std::optional<Weather> setWeather{};
    std::optional<Wind> setWind{};
    std::vector<NavTap> taps{};
    std::vector<Touch> serviceTouches{};
};

struct Pilot {
    double strain{}; // 0 rested, 1 loss of consciousness
    int unconsciousTicks{};
    bool operator==(const Pilot &) const = default;
};

struct SeatedBody {
    Vec lean{}, rate{}; // Pitch and roll about the hips, in radians and radians/s.
    double compression{}, compressionRate{}; // Vertical give in the seat, in metres.
    bool operator==(const SeatedBody &) const = default;
};

struct LookReturn {
    double fromX{}, fromY{}, fromZoom{1};
    int ticks{};
    bool operator==(const LookReturn &) const = default;
};

struct Look {
    double x{}, y{}, zoom{1}; // Angles from the default view, in radians.
    LookReturn returning{};
    bool operator==(const Look &) const = default;
};

constexpr double chaseElevation(bool forkliftView) {
    return (forkliftView ? 30 : 17) * rad;
}

constexpr int reverserTravel = int(1 / dt);
struct Reverser {
    bool reverseSelected{};
    int ticksLeft{};
    bool operator==(const Reverser &) const = default;
};

// Mean fractions of rated output over one tick. Positive main thrust is forward.
struct EngineOutput {
    double main{}, lift{};
    Vec jets{}; // right, up, aft
    Vec steering{}; // RCS angular impulse in units of a full tick of pitch, yaw and roll
    bool operator==(const EngineOutput &) const = default;
};

inline Vec sunDirection(SolarClock clock) {
    const Vec east = unit(Vec{.531, 0, -.829});
    double angle = (clock.hour - 6) * 15 * rad;
    return vec_add(vec_scale(east, std::cos(angle)), vec_scale(up, std::sin(angle)));
}

enum class FreightCamera { Hold, Rear, Dock };
enum class Steering { Taxi, Rcs, Gimbal };
enum class Wiper { Off, Interval, Medium, Fast };
// The 28 V bus can run from the battery or a self-sustaining cell.
constexpr int primeTicks = 120, flowTicks = 240, startTicks = 180;
struct Power {
    bool battery{true}, feed{true}, coolant{true}, avionics{true};
    int pressure{primeTicks}, flow{flowTicks}, starter{startTicks};
    bool starting{}, stopping{};
    bool operator==(const Power &) const = default;
};

struct Cockpit {
    bool headlights{}, floods{}, gloveboxOpen{};
    double tint{};
    Wiper wiper{};
    int intervalTicks{};
    bool cabinLight{true}, hazards{}, nav{}, beacon{}, strobe{};
    int setC{21};
    double insideC{21}, outsideC{12};
    FreightCamera freightCamera{FreightCamera::Rear};
    Steering steering{Steering::Rcs};
    bool fineLatched{};
    bool hudSelected{};
    int hudTravel{}; // Swing the combiner out from the right side of the chair.
    bool gearUp{};
    int retractionTicks{}; // Zero when down and locked.
    int coverTicks{}, wipeTicks{}, sweptTicks{};
    Windscreen glass{};
    bool operator==(const Cockpit &) const = default;
};
constexpr int combinerTicks = 60, coverTravel = 48, wipeStroke = 90, gearTravel = 240;
constexpr double gearStroke = 1.1; // metres from full extension to the belly
inline double gearRetraction(const Cockpit &cab) {
    return gearStroke * cab.retractionTicks / gearTravel;
}

// Unit thrust directions in ship coordinates. Reversers negate the main direction.
struct Nozzles {
    Vec main{forward}, lift{up};
    bool operator==(const Nozzles &) const = default;
};

enum class Place { Pilot, Forklift, Foot };
constexpr int seatTicks = 102, phoneTicks = 45;
struct SeatMove {
    Place seat{};
    Vec feet{};
    Look standing{}, seated{};
    int remaining{};
    bool operator==(const SeatMove &) const = default;
};
constexpr int glanceTicks = 20;
struct Player {
    SeatMove move{};
    double stride{};
    Vec step{}; // Smoothed direction in the warehouse, zero at rest.
    int phoneLift{}, phoneAside{};
    bool operator==(const Player &) const = default;
};
constexpr int lockTicks = 72;
struct Actuator {
    bool open{};
    int travel{};
    bool locking{};
    int bolts{};
    bool leaking{}, sealFault{}; // Physical defect and result of the last pressure test.
    bool operator==(const Actuator &) const = default;
};
inline bool isLocked(const Actuator &door) { return !door.travel && door.bolts == lockTicks; }
constexpr Actuator latchedDoor{.locking=true, .bolts=lockTicks};
struct Bridge {
    int stroke{}; // Timed depot sequence, from stowed to fully open.
    bool connecting{};
    // Keep the collar on its original path if the driver pulls away.
    double gap{}, offset{}, yaw{};
    bool operator==(const Bridge &) const = default;
};
struct Stick {
    double x{}, y{};
    bool operator==(const Stick &) const = default;
};
enum class DispatchStart { None, Forklift, StaffEntrance, FlightDeck };
struct CargoClamp {
    bool down{};
    int travel{};
    bool operator==(const CargoClamp &) const = default;
};
constexpr int clampTicks = 180;
constexpr CargoClamp closedClamp{true,clampTicks};
struct Ground {
    Place place{Place::Pilot};
    DispatchStart start{}; // Retain the launch point across boarding, flight and delivery.
    Vec feet{};
    FreightCamera aisleCamera{FreightCamera::Dock};
    CargoClamp clamp{closedClamp};
    Actuator shutter{latchedDoor}, airstair{latchedDoor};
    std::array<int,9> rearButtons{}; // Travel ticks left on four outside caps, four inside and DOCK.
    double stairDragMetres{};
    bool parking{}, engines{true}, serviceBrake{};
    Stick taxiStick{};
    Vehicle gear{};
    Bridge bridges[depots.size()]{};
    bool operator==(const Ground &) const = default;
};
inline bool clampedCargo(const Ground &g) { return g.clamp.travel == clampTicks; }

// Pool the grains ejected by each bell over a quarter second. Keep the
// impact positions fixed on the moon while the vehicle moves away.
constexpr int dustTicks = 30, dustIntervals = 16, dustSources = 4;
struct Ejecta {
    Vec origin{};
    double amount{}, time{};
    bool operator==(const Ejecta &) const = default;
};
struct DustInterval {
    uint64_t start{};
    Ejecta jets[dustSources]{};
    bool operator==(const DustInterval &) const = default;
};

enum class Capture { Free, Armed, Drawing, Locked, Releasing };
struct OrbitalDock {
    Capture mode{};
    int elapsed{};
    // Initial motion of the stern in the rotating port frame for each stroke.
    Vec point{}, velocity{}, angle{}, spin{};
    bool operator==(const OrbitalDock &) const = default;
};

enum class Lunch { None, Soup, Stew };
struct District {
    bool active{}; // Off Duty runs in its own residential demo world.
    int tramTick{}, door{}, model{}, posting{};
    bool open{}, light{true};
    Lunch meal{}, carried{}, desk{};
    int heating{}, mealsLeft{6};
    bool operator==(const District &) const = default;
};

enum class Lesson { Forks, Taxi, Hover, Turn, Dock, Burn, Land, Count };
enum class Session { Off, Menu, Ready, Running, Passed, Failed };
struct State;
struct Training {
    Session session{};
    bool paused{};
    Lesson lesson{};
    std::bitset<size_t(Lesson::Count)> passed{};
    // Only an active lesson owns a world. A vector permits the recursive
    // State element type and keeps copies independent. The inner PC stays off.
    std::vector<State> worlds{};
    int elapsed{}, held{}, resultTicks{};
    double yaw{}, initialSpeed{};
    bool reached{}, backedIn{};
    std::string_view result{};
    bool operator==(const Training &) const = default;
};

struct State {
    uint64_t tick{};
    Job job{Job::Practice};
    Body body{practice};
    Shift content{openingShift()};
    Ship ship{.owner = content.order->owner};
    double fuelKg{}; // Included in ship.massKg. Practice has an unlimited supply.
    Wash wash{};
    Maintenance maintenance{};
    Pilot pilot{};
    SeatedBody rider{};
    std::array<Drink, 2> drinks{}; // Water bottle, takeaway coffee
    Water water{};
    Coffee coffee{};
    uint64_t impactTick{};
    Warehouse bay{};
    Offers consignments{content.offers}; // Documents on the two exchange cases.
    unsigned nextWaybill{1};
    Ground ground{};
    District district{};
    Training training{};
    Player player{};
    OrbitalDock collar{};
    Phone phone{};
    Cockpit cockpit{};
    Power power{};
    Computer computer{}, otherComputer{};
    SolarClock solar{};
    Weather weather{Weather::Clouds};
    Wind wind{Wind::Calm};
    Vec position{0, body.radius + eyeHeight, 0}, velocity{};
    Rotation attitude{};
    Vec rate{}; // radians per second about body axes, equal principal moments
    Phase phase{Phase::Parked};
    bool fine{};
    double throttle{}, actualThrottle{}; // Lever setting and actuator position.
    Vec thrustKeys{}, rotationKeys{}; // Physical controls before engine interlocks and axis remapping.
    double load{body.surfaceG / g};
    Reverser reverser{};
    EngineOutput output{};
    std::array<Nozzles, 2> nozzles{}; // Port, starboard
    std::array<DustInterval, dustIntervals> dust{};
    bool primaryThrustRequested{};
    Mouse mode{Mouse::Stick};
    double stickX{}, stickY{}; // Raw travel. Keep small motions until the pilot crosses the axis filter.
    Look cabLook{}, orbit{};
    double impactSink{}, impactDrift{}, impactTilt{};
    bool operator==(const State &) const = default;
};

inline bool driving(const State &s) {
    return s.ground.place == Place::Forklift;
}
inline bool inBay(const State &s) { return driving(s) || s.ground.place == Place::Foot; }
inline bool phoneDocked(const State &s) {
    return !s.phone.held && !s.player.phoneLift && !s.wash.active && s.ground.place != Place::Foot;
}
inline bool liftEnabled(const State &s) {
    const auto &lift = s.bay.lifts[size_t(nearestDepot(s.position))];
    return driving(s) && phoneDocked(s) && s.phone.licence.forklift &&
           !connected(lift) && lift.charge > 0;
}
inline bool dockHasRating(const State &s, ShipRating required) {
    return s.ground.place == Place::Pilot && phoneDocked(s) && s.phone.licence.ship >= required;
}
inline bool hasFuel(const State &s) { return s.bay.socket && (unlimited(s.job) || s.fuelKg > 0); }
inline bool cellOnline(const State &s) { return s.power.starter == startTicks && hasFuel(s); }
inline bool busLive(const State &s) { return s.power.battery || cellOnline(s); }
inline bool avionicsLive(const State &s) { return busLive(s) && s.power.avionics; }
State dispatch(const Shift &content = openingShift());
State coldStart();
inline double altitude(Vec p, Body body) {
    return length(p) - body.radius - eyeHeight;
}
inline double clearance(Vec p, Body body) {
    return altitude(p, body) - groundHeight(p, body);
}
inline double tilt(const State &s) {
    return std::acos(std::fmin(1., std::fmax(-1., dot(rotate(s.attitude, up), unit(s.position)))));
}

Stick stickPosition(const State &s);
double rainfall(const State &s);
Vec localWind(const State &s);
double bladeTravel(int ticks);
double nextThrottle(double position, double setting);
double nextLift(double output, double throttle, bool firing);
void scatterDust(State *s);
void updateLook(State *s, const Controls &c);
State update(State s, Controls c);
