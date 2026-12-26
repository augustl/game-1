#pragma once
#include "vehicle.hpp"
#include "world.hpp"
#include <optional>
#include <string_view>

constexpr double forkReach = 2.1, slot = .18, deck = 1.05, hatch = -8;
constexpr double bridgeLength = 3.6, bridgeThreshold = hatch + bridgeLength;
enum class Support { Floor, Forks, Ship };

constexpr VehicleSpec forklift{
    .massKg = 3200, .centreHeight = .73,
    .wheelbase = 1.42, .track = 1.64, .radius = .38,
    .steeringLock = 35 * rad, .steeringRate = 96 * rad, .rearSteer = true,
    .motorTorque = 1570, .regenTorque = 1040, .brakeTorque = 2400,
    .motorResponse = .105, .grip = .93,
    // The solid tyres provide most of the give on a rigid warehouse truck.
    .spring = 360000, .damping = 28500, .travel = .018};
constexpr double palletKg = 720;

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
    Vec stand;
    Depot depot;
};
inline constexpr std::array stock{
    Stock{Freight::Gas, "CT-441", "GAS / 960 KG", 960, {-7.55,0,3.5}, Central},
    Stock{Freight::Ballast, "CT-442", "IRON / 1680 KG", 1680, {7.55,0,.1}, Central},
    Stock{Freight::Filters, "CT-443", "FILTERS / 180 KG", 180, {-7.55,0,10.5}, Central},
    Stock{Freight::Cable, "CT-444", "CABLE / 580 KG", 580, {7.55,0,10.5}, Central},
    Stock{Freight::Cable, "NR-381", "CABLE / 580 KG", 580, {-7.55,0,3.5}, NorthRidge},
    Stock{Freight::Filters, "NR-382", "FILTERS / 180 KG", 180, {7.55,0,.1}, NorthRidge},
    Stock{Freight::Ballast, "NR-383", "IRON / 1680 KG", 1680, {-7.55,0,10.5}, NorthRidge},
    Stock{Freight::Gas, "NR-384", "GAS / 960 KG", 960, {7.55,0,10.5}, NorthRidge}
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
        pallets[2+i] = {item.stand, std::copysign(90 * rad,item.stand.x), Support::Floor, item.depot, &item};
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
    bool operator==(const Warehouse &) const = default;
};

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
