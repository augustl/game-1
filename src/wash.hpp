#pragma once
#include "content.hpp"

struct State;
struct Controls;

struct Wash {
    HullFinish finish{};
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
void service(State *s, const Controls &c);
Lance lance(const Wash &w);
