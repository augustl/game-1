#pragma once
#include "vehicle.hpp"
#include "world.hpp"
#include <optional>
#include <string_view>

constexpr double forkReach = 2.1, slot = .18, deck = 1.05, hatch = -8;
constexpr double bridgeLength = 3.6, bridgeThreshold = hatch + bridgeLength;
enum class Support { Floor, Rack, Forks, Ship };

constexpr VehicleSpec forklift{
    .massKg = 3200, .centreHeight = .73,
    .wheelbase = 1.42, .track = 1.64, .radius = .38,
    .steeringLock = 35 * rad, .steeringRate = 96 * rad, .rearSteer = true,
    .motorTorque = 1570, .regenTorque = 1040, .brakeTorque = 2400,
    .motorResponse = .105, .grip = .93,
    // The solid tyres provide most of the give on a rigid warehouse truck.
    .spring = 360000, .damping = 28500, .travel = .018};
constexpr double palletKg = 720, cartonKg = 2;

// Once a pair of wheels unloads, the whole truck pivots about the
// remaining contact edge. Side is -1 for left, +1 for right, 0 for front.
struct Tip {
    int side{};
    double angle{}, rate{};
    bool grounded{};
    bool operator==(const Tip &) const = default;
};
struct Lift {
    Vehicle truck{.position = forkliftParking};
    double lift{.09}, liftSpeed{}; // metres and metres per second
    Tip tip{};
    int number{7};
    double charge{1};
    double travelSetting{5}; // Five marks on the speed dial. Trackpads can stop between marks.
    bool creep{};
    double driveSetting() const { return creep ? 1 : travelSetting; }
    double speedLimit(bool loaded) const {
        return (loaded ? 1.8 : 2.8) * driveSetting() / 5;
    }
    int charger{-1};
    std::optional<double> booster{}; // Fraction of the portable pack still available.
    bool connected() const { return charger >= 0 || booster.has_value(); }
    bool onSide() const { return tip.side && tip.grounded; }
    bool operator==(const Lift &) const = default;
};

// Map warehouse points on the upright truck to the tipped frame.
struct LiftPose {
    Vec pivot;
    Rotation turn;
    Vec apply(Vec p) const { return pivot + turn.apply(p - pivot); }
    Vec undo(Vec p) const { return pivot + Rotation{turn.w, turn.v * -1}.apply(p - pivot); }
};
LiftPose liftPose(const Lift &lift);

// The side lanes hold stock for other drivers. Its inventory tag stays
// with the skid, even if it crosses the moon on the wrong truck.
enum class Freight { General, Gas, Ballast, Filters, Cable };
struct Stock {
    Freight kind;
    std::string_view code, description;
    double kg;
    Bin bin;
    Depot depot;
};
inline constexpr std::array stock{
    Stock{Freight::Gas, "CT-441", "GAS / 960 KG", 960, {'B',1,3}, Central},
    Stock{Freight::Ballast, "CT-442", "IRON / 1680 KG", 1680, {'A',1,1}, Central},
    Stock{Freight::Filters, "CT-443", "FILTERS / 180 KG", 180, {'B',2,1}, Central},
    Stock{Freight::Cable, "CT-444", "CABLE / 580 KG", 580, {'A',1,4}, Central},
    Stock{Freight::Cable, "NR-381", "CABLE / 580 KG", 580, {'B',1,3}, NorthRidge},
    Stock{Freight::Filters, "NR-382", "FILTERS / 180 KG", 180, {'B',2,1}, NorthRidge},
    Stock{Freight::Ballast, "NR-383", "IRON / 1680 KG", 1680, {'B',1,1}, NorthRidge},
    Stock{Freight::Gas, "NR-384", "GAS / 960 KG", 960, {'A',1,4}, NorthRidge}
};
constexpr double blowdownSeconds = 5, gasKg = 100;

struct Pallet {
    Vec position;
    double angle{};
    Support support{Support::Floor};
    Depot site{Central}; // Only meaningful off the ship.
    const Stock *tag{};
    double lostGasKg{};
    bool leaking{}; // The burst disc stays broken after the gas runs out.
    int truckNumber{7}; // Only meaningful on the forks.
    bool onForks(const Lift &lift) const {
        return support == Support::Forks && truckNumber == lift.number;
    }
    bool operator==(const Pallet &) const = default;
};
inline double grossKg(const Pallet &p) {
    return (p.tag ? p.tag->kg : palletKg) - p.lostGasKg;
}
using Pallets = std::array<Pallet, 2 + stock.size()>;
constexpr Vec inbound{0, 0, 7.6}, outbound{5.4, 0, 3.5};
// Front edges and widths of the two fixed counters, including the cell rack.
inline bool hitsCounter(Vec p, double margin) {
    if (p.z - margin >= -2.48) return false;
    return (p.x + margin > 3.6 && p.x - margin < 7.2) ||
           (p.x + margin > -7.2 && p.x - margin < -4.5);
}
// Slot 1 holds the samples. The other cartons belong to other consignments.
constexpr double spareFuelKg = 54;
struct Counter {
    std::array<int, 3> shelf{-1, -1, -1};
    int tray{-1};
    std::array<std::optional<double>, 2> rack{std::nullopt, spareFuelKg};
    bool operator==(const Counter &) const = default;
};
inline Pallets initialPallets() {
    Pallets pallets{{{palletStand}, {.position = outbound, .site = NorthRidge}}};
    for (size_t i = 0; i < stock.size(); ++i) {
        const auto &item = stock[i];
        const auto point = item.bin.centre();
        pallets[2+i] = {point, std::copysign(90 * rad,point.x),
                        point.y ? Support::Rack : Support::Floor, item.depot, &item};
    }
    return pallets;
}
struct Warehouse {
    std::array<Counter, depots.size()> counters{{{}, {.shelf = {0, 1, 2}}}};
    int carried{-1};
    bool socket{true};
    std::optional<double> carriedCell{};
    std::array<Lift, depots.size()> lifts{};
    Pallets pallets{initialPallets()};
    // The quick forklift start stages the shipment on the floor.
    Vec centralPickup{palletStand};
    // The most recently occupied truck stays in lifts[Central].
    std::optional<Lift> spare{};
    std::optional<double> benchPack{}, carriedPack{};
    bool fullHands() const { return carried >= 0 || carriedCell || carriedPack; }
    const Lift *parked(Depot site) const {
        return site == Central && spare ? &*spare : nullptr;
    }
    const Lift &carrier(const Pallet &p) const {
        const Lift *other = parked(p.site);
        return other && p.onForks(*other) ? *other : lifts[p.site];
    }
    Vec pickup(Depot site) const { return site == Central ? centralPickup : outbound; }
    bool operator==(const Warehouse &) const = default;
};

constexpr Vec boostCradle{6.95,1.22,19.92};
constexpr double boostCapacity = .03; // Fraction of a truck battery.
void chargeTrucks(Warehouse &w, double seconds);
constexpr Vec chargingPost(int i) { return {i ? 4.55 : -4.55, 1.08, 18.25}; }
inline Vec chargePort(const Lift &lift) {
    return lift.truck.position + turn(up * -lift.truck.heading).apply({0,.87,1.54});
}
inline const Lift *connectedTruck(int i, const Lift &a, const Lift &b) {
    return a.charger == i ? &a : b.charger == i ? &b : nullptr;
}
inline Vec plugPosition(int i, const Lift &a, const Lift &b) {
    auto *lift = connectedTruck(i,a,b);
    return lift ? chargePort(*lift) : chargingPost(i) - forward*.33;
}
inline Vec rearward(const Lift &lift) {
    return turn(up * -lift.truck.heading).apply(forward * -1.);
}
// Two continuous decks. The steel posts stand between adjacent floor bins.
constexpr double shelfBottom = shelfHeight - .14;
constexpr double palletHeight = 1.66;
inline bool underShelf(Vec p, double x, double z) {
    return std::abs(std::abs(p.x)-rowX) < .85+x &&
           p.z > uprightZ(0)-z && p.z < uprightZ(binsPerRow)+z;
}
inline bool present(const Pallet &p, Depot site) {
    return p.support == Support::Ship || p.site == site;
}
bool onDeck(const Warehouse &w);
double deckKg(const Warehouse &w);
void shock(Pallet &p, double speed);
bool carrying(const Warehouse &w, Depot site);
enum class LoadStatus { Waiting, Aligned, Carrying, AtHatch, OnDeck, Secured };
LoadStatus loadStatus(const Warehouse &w, Depot site);
bool bridgeClear(const Warehouse &w, Depot site);
bool palletOutside(const Pallet &p);
Warehouse drive(Warehouse w, Depot site, bool secured, double pedal, double steer, double lever,
                bool brake, double gravity, double seconds);
