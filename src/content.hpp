#pragma once
#include "world.hpp"
#include <memory>
#include <optional>
#include <string>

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
    std::string shipment;
};
using Offers = std::array<std::shared_ptr<const WorkOrder>, 2>;
struct Shift {
    std::shared_ptr<const WorkOrder> order;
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
