#pragma once
#include "world.hpp"
#include <memory>
#include <optional>
#include <string>

// Dispatch issues this record to the handset. It contains no live equipment data.
struct WorkOrder {
    std::string owner, cargo, waybill, flightOrder, loadingOrder;
    std::string_view origin, destination, pad;
};
struct Shift {
    std::shared_ptr<const WorkOrder> order;
    Depot destination;
    double fuelKg;
    std::array<std::optional<int>, depots.size()> dispatcherOffsets;
    bool operator==(const Shift &) const = default;
};

constexpr int dispatcherCycle = 1680;
Shift parseShift(std::string text);
const Shift &openingShift();
