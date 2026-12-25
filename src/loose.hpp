#pragma once
#include "math.hpp"
#include <array>
#include <optional>

// Metres from the pilot's resting eye, in ship axes.
struct ItemPose {
    Vec centre;
    Rotation attitude;
    bool operator==(const ItemPose &) const = default;
};
struct LooseBody {
    ItemPose pose;
    Vec velocity{}, spin{};
    bool operator==(const LooseBody &) const = default;
};

// Until the base clears the rim the sides guide the drink vertically.
struct Drink {
    double rise{}, speed{};
    std::optional<LooseBody> loose;
    bool operator==(const Drink &) const = default;
};
constexpr Vec seatPivot{0, 0, .07}, cupTray{-.555,-.62,-.065};
constexpr double emptySeatYaw = 58 * rad;
struct State;
double chairAngle(const State &s);
std::array<ItemPose,2> drinkPoses(const State &s);
void moveDrinks(State &s, Vec properAcceleration, Vec previousRate, double previousChair);
