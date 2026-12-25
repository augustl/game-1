#pragma once
#include "math.hpp"
#include <array>
#include <memory>

struct State;
struct Controls;

// Ten centimetre cells. Each longitudinal strip runs from the crown
// down to the sill. The two end faces have their own vertical strips.
struct Film {
    float soil{}, water{}, foam{}, mud{}, softened{};
};
struct Coating {
    static constexpr int width = 144, rows = 88, panels = 6;
    std::array<Film, width * rows * panels> cells{};
    double drainedMud{}, drainedWater{};
};

struct Wash {
    std::shared_ptr<const Coating> film{};
    double dust{}; // Additional dry fallout since the last visit.
    bool active{}, rinse{}, spraying{};
    bool flowing{}, hands{};
    int ticks{};
    Vec platform{.45,.69,5.4}, velocity{};
    double yaw{}, pitch{.12};
    bool operator==(const Wash &) const = default;
};
struct Lance {
    Vec eye, aim, lateral, tip;
    double reach;
    bool operator==(const Lance &) const = default;
};

State washStart();
bool canService(const State &s);
void service(State &s, const Controls &c);
Lance lance(const Wash &w);
