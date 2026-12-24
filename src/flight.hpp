#pragma once
#include "warehouse.hpp"
#include "navigation.hpp"
#include <bitset>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

constexpr double dt = 1.0 / 120, g = 9.81;
constexpr double eyeHeight = 3, padRadius = 24, routeLength = waypoint(Fix::Ridge).north;
struct Body {
    double radius, surfaceG;
    bool operator==(const Body &) const = default;
};
constexpr Body practice{600000, g}, moon{150000, .16 * g};
enum class Job { Practice, Dispatch, Delivered, Warehouse };
inline Vec destination() {
    return turn(right * (-routeLength / moon.radius)).apply(up);
}
inline double surfaceDistance(Body body, Vec normal, Vec target) {
    return body.radius * std::atan2(length(cross(normal, target)), dot(normal, target));
}
// Local coordinates at each pad, shared by collision checks and the planet shader.
struct Structure {
    Vec centre, halfSize;
};
constexpr Structure buildings[] = {
    {{-59, 5, -50}, {19, 5, 15}}, {{67, 5, -50}, {19, 5, 15}}, {{-41, 12, -76}, {4, 12, 4}}};
constexpr Structure ridgeWall{{0, 60, -94}, {300, 60, 4}};
constexpr Vec beacon{13, 22, 4.5}; // x and z offsets, mast height in metres
constexpr double cellCapacityKg = 300, dispatchFuelKg = 54, exhaustSpeed = 100000; // m/s

struct ShipClass {
    std::string_view model;
    double referenceKg;
    double mainN, reverseN, liftN, jetN;
    double angularAccel;
    double gearHalfWidth, gearHalfLength; // metres from the ship centre
    PortSize port{freightPort};
    bool operator==(const ShipClass &) const = default;
};

// The same multi-planet freighter operates on both worlds.
constexpr ShipClass freighter{"MF-10", 10000, 539550, 122625, 122625, 9810, 7.2 * rad, 4.34, 1.7};
struct Ship {
    ShipClass type{freighter};
    std::string_view owner{"CENTRAL FREIGHT"};
    double massKg{type.referenceKg};
    bool operator==(const Ship &) const = default;
};

constexpr double levelLift(double massKg, double gravityMps2, double liftN) {
    return massKg * gravityMps2 / liftN;
}
constexpr double safeSink = 3, safeDrift = 2, safeTilt = 12 * rad;

enum class Phase { Parked, Flying, Crashed };
enum class Mouse { Stick, Impulse };
enum class PhoneAction { None, Toggle, Job, Waybill };
// Dispatch issues a work order at the start of a shift. The handset has no telemetry link.
enum class Assignment { Practice, Delivery, Loading, GroundCrew };
struct Phone {
    Assignment assignment{Assignment::Practice};
    bool held{}, waybill{};
    bool operator==(const Phone &) const = default;
};

// The first six controls form the vertical switch bank on the left.
enum class Switch {
    Head, Flood, Wipe, WipeMode, Tint, Gear, Glovebox,
    Cabin, Hazards, Nav, Beacon, Strobe, Cooler, Warmer,
    Taxi, Rcs, Gimbal,
    Restraints, Shutter, Parking, Dock, Engines,
    Lock, Unlock, OpenHatch, CloseHatch, OpenStair, CloseStair, None
};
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

struct Controls {
    Vec thrustAxes{}; // right, up, aft
    Vec rotation{};   // up arrow, Q, left arrow (positive inputs)
    double mouseX{}, mouseY{}, wheel{};
    bool fine{}, look{}, center{}, swapMode{}, reset{}, restart{}, toggleReverser{};
    PhoneAction phone{};
    Clicks clicks{};
    bool seat{};
    double tintDelta{};
    int wiperSteps{};
    double panX{}, panY{}, zoomWheel{};
    bool recenterView{}, orbit{};
    std::optional<SolarClock> setSun{};
    std::optional<Weather> setWeather{};
    std::optional<Wind> setWind{};
    std::vector<NavTap> taps{};
};

struct Pilot {
    bool glasses{};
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

constexpr double chaseElevation(Job job) {
    return (job == Job::Warehouse ? 30 : 17) * rad;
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
    return east * std::cos(angle) + up * std::sin(angle);
}

inline bool seesSun(Vec position, Body body, Vec direction) {
    const double along = dot(position, direction);
    return along >= 0 || length(position - direction * along) >= body.radius;
}

enum class Steering { Taxi, Rcs, Gimbal };
enum class Wiper { Off, Interval, Medium, Fast };
struct Cockpit {
    bool headlights{}, floods{}, gloveboxOpen{};
    double tint{};
    Wiper wiper{};
    int intervalTicks{};
    bool cabinLight{true}, hazards{}, nav{}, beacon{}, strobe{};
    int setC{21};
    double insideC{21}, outsideC{12};
    Steering steering{Steering::Rcs};
    bool gearUp{};
    int retractionTicks{}; // Zero when down and locked.
    int coverTicks{}, wipeTicks{}, sweptTicks{};
    Windscreen glass{};
    bool operator==(const Cockpit &) const = default;
};
constexpr int coverTravel = 48, wipeStroke = 90, gearTravel = 240;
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
struct Actuator {
    bool open{};
    int travel{};
    bool operator==(const Actuator &) const = default;
};
struct Bridge {
    int stroke{}; // Timed depot sequence, from stowed to fully open.
    bool connecting{};
    bool operator==(const Bridge &) const = default;
};
struct Stick {
    double x{}, y{};
    bool operator==(const Stick &) const = default;
};
struct Ground {
    Place place{Place::Pilot};
    bool shift{}; // The current job started at the loading berth.
    Vec feet{};
    bool secured{true};
    Actuator shutter{}, airstair{};
    double stairDragMetres{};
    bool parking{}, engines{true}, serviceBrake{};
    Stick taxiStick{};
    Vehicle gear{};
    Bridge bridges[2]{};
    bool operator==(const Ground &) const = default;
};

struct State {
    uint64_t tick{};
    Job job{Job::Practice};
    Body body{practice};
    Ship ship{};
    double fuelKg{}; // Included in ship.massKg. Practice has an unlimited supply.
    Pilot pilot{};
    SeatedBody rider{};
    uint64_t impactTick{};
    Warehouse bay{};
    Ground ground{};
    Phone phone{};
    Cockpit cockpit{};
    Computer computer{};
    SolarClock solar{};
    Weather weather{Weather::Clouds};
    Wind wind{Wind::Calm};
    Vec position{0, body.radius + eyeHeight, 0}, velocity{};
    Rotation attitude{};
    Vec rate{}; // radians per second about body axes, equal principal moments
    Phase phase{Phase::Parked};
    bool fine{};
    double throttle{}, actualThrottle{}; // Wheel setting and actuator position.
    double load{body.surfaceG / g};
    Reverser reverser{};
    EngineOutput output{};
    std::array<Nozzles, 2> nozzles{}; // Port, starboard
    bool primaryThrustRequested{};
    Mouse mode{Mouse::Stick};
    double stickX{}, stickY{}; // Raw travel. Keep small motions until the pilot crosses the axis filter.
    Look cabLook{}, orbit{};
    double impactSink{}, impactDrift{}, impactTilt{};
    bool operator==(const State &) const = default;
};

inline bool driving(const State &s) {
    return s.ground.place == Place::Forklift || (s.job == Job::Warehouse && s.ground.place != Place::Foot);
}
inline bool inBay(const State &s) { return driving(s) || s.ground.place == Place::Foot; }
inline State dispatch() {
    return {.job = Job::Dispatch, .body = moon, .fuelKg = dispatchFuelKg,
            .phone = {Assignment::Delivery},
            .computer = {.active = dispatchRoute, .page = Page::Route},
            .attitude = turn(up * (7.2 * rad))};
}
double groundHeight(Vec position, Body body);
inline double altitude(Vec p, Body body) {
    return length(p) - body.radius - eyeHeight;
}
inline double clearance(Vec p, Body body) {
    return altitude(p, body) - groundHeight(p, body);
}
inline Vec gravity(Vec p, Body body) {
    return unit(p) * (-body.surfaceG * body.radius * body.radius / dot(p, p));
}
inline double tilt(const State &s) {
    return std::acos(std::fmin(1., std::fmax(-1., dot(s.attitude.apply(up), unit(s.position)))));
}

Stick stickPosition(const State &s);
double rainfall(const State &s);
Vec localWind(const State &s);
double bladeTravel(int ticks);
double nextThrottle(double position, double setting);
double nextLift(double output, double throttle, bool firing);
State update(State s, Controls c);
