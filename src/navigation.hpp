#pragma once
#include "world.hpp"
#include <array>
#include <optional>
#include <string_view>

struct Route {
    std::array<Fix, 4> legs{};
    int count{};
    bool operator==(const Route &) const = default;
};
constexpr Route directRoute(Depot site) { return {{depots[size_t(site)].fix}, 1}; }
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
    Surface, Inertial, Combiner
};
struct NavTap {
    NavKey key{};
    int index{};
    bool operator==(const NavTap &) const = default;
};
struct State;
Vec fixNormal(Fix id, double radius);
bool connected(const Route &route);
void operateComputer(State *s, NavTap tap);
void sequenceRoute(State *s);
