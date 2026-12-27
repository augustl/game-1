#pragma once
#include "flight.hpp"

constexpr int flatTravel = 120, heatTicks = 240;
constexpr double concourseEnd = 21, walkerRadius = .26;
constexpr Vec homeScreen{-.48,1.245,80.60};
constexpr Vec lunchPosition{.34, -.30, -.695};

// The local shuttle connects the homes and the market.
constexpr int halfTrip = 16 * 120;
struct Tram {
    double z, opening;
    bool operator==(const Tram &) const = default;
};
Tram shuttle(int tick);
bool concourseClear(Vec p, const District &district);
Vec trainingScreen(const District &district);
Switch facilityHit(const District &district, Vec eye, Vec ray);
void useTrainingPC(State *s, const Controls &controls);
void runDistrict(State *s, const Controls &controls);
State quarters();

struct Listing {
    const char *model, *role, *capacity, *price;
};
constexpr std::array showroom{Listing{"MF-10", "DAY CAB", "4 PALLETS", "LEASE  680 CR / WK"},
                              Listing{"PV-4", "PANEL VAN", "2 PALLETS", "USED  18400 CR"},
                              Listing{"MF-16", "SLEEPER", "6 PALLETS", "NEW  52700 CR"}};
