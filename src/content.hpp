#pragma once
#include "world.hpp"
#include <memory>
#include <optional>
#include <string>
#include <vector>

// Dispatch issues this record to the handset. It contains no live equipment data.
enum class Item { Pump, Valve, Samples };
constexpr std::string_view otherCartons[] = {"NR-120659", "NR-120658"};
struct WorkOrder {
    std::string owner, cargo, waybill, flightOrder;
    std::string_view origin, destination, pad;
    Depot target;
    Item item;
    int credits;
    std::string returnCargo{};
    // One packed shipment per gig. A repacked return receives a fresh identity.
    std::string shipment, customer;
    bool operator==(const WorkOrder &) const = default;
};
using Offers = std::array<std::optional<WorkOrder>, 2>;
struct Shift {
    std::optional<WorkOrder> order;
    Offers offers{};
    Depot destination;
    double fuelKg;
    std::array<std::optional<int>, depots.size()> dispatcherOffsets;
    bool operator==(const Shift &) const = default;
};

constexpr int dispatcherCycle = 1680;
Shift parseShift(std::string text);
std::optional<std::string> shiftValidationError(const std::string &text);
const Shift &openingShift();

// Generated hull textures live as long as the snapshots and GPU upload
// cache that refer to them. Publish a new image only when the film changes.
// Ten centimetre cells. Each longitudinal strip runs from the crown
// down to the sill. The two end faces have their own vertical strips.
struct Film {
    float soil{}, water{}, foam{}, mud{}, softened{};
};
struct Coating {
    static constexpr int width = 144, rows = 88, panels = 6;
    std::vector<Film> cells = std::vector<Film>(width * rows * panels);
    double drainedMud{}, drainedWater{};
};

struct HullFinish {
    std::shared_ptr<const Coating> film{};
    double dust{}; // Dry fallout since the last visit to the wash bay.
    bool operator==(const HullFinish &) const = default;
};
HullFinish hullFinish(Coating film, double dust = 0);
