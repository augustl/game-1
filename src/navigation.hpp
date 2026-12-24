#pragma once
#include "math.hpp"
#include <array>
#include <optional>
#include <string_view>

// Surface fixes on the current world. East and north are metres from Central.
enum class Fix { Central, East, West, Ridge, Gap };
struct Waypoint {
    std::string_view name, code;
    double east, north;
    bool pad;
};
constexpr Waypoint fixes[] = {
    {"CENTRAL", "01", 0, 0, true}, {"EAST", "03", 300, 1000, false},
    {"WEST", "04", -300, 1000, false}, {"N RIDGE", "02", 0, 2000, true},
    {"GAP", "--", 0, 0, false}};
constexpr Waypoint waypoint(Fix id) { return fixes[int(id)]; }

struct Route {
    std::array<Fix, 4> legs{};
    int count{};
    bool operator==(const Route &) const = default;
};
constexpr Route dispatchRoute{{Fix::Ridge}, 1};
enum class Page { Nav, Route, Legs, Perf, Data };
struct Computer {
    Route active{};
    Vec origin{up}; // Surface normal at the start of the active leg.
    std::optional<Route> draft{};
    Page page{Page::Nav};
    int row{};
    bool inertial{};
    bool operator==(const Computer &) const = default;
};
enum class NavKey {
    None, Tab, Row, Choose, Insert, Remove, Direct, Execute, Cancel,
    Surface, Inertial, Glasses
};
struct NavTap {
    NavKey key{};
    int index{};
    bool operator==(const NavTap &) const = default;
};
struct State;
Vec fixNormal(Fix id, double radius);
bool connected(const Route &route);
void operateComputer(State &s, NavTap tap);
void sequenceRoute(State &s);
