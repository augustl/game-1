#pragma once
#include "math.hpp"
#include <array>
#include <optional>

struct State;
struct Controls;

constexpr int coverTicks = 90;
constexpr double inspectionHours = 10, sumpLitres = 2;
struct Part {
    double wear{}, hours{};
    bool operator==(const Part &) const = default;
};
struct OilLoop {
    double hours{}, litres{sumpLitres}, temperature{24};
    std::optional<Part> filter{Part{}}, pump{Part{}};
    bool open{};
    int cover{}, stroke{}, testTicks{};
    bool operator==(const OilLoop &) const = default;
};
enum class Tool { None, Cover, Fill, Test, Filter, Pump, RackFilter, RackPump };
struct Touch {
    Tool tool{};
    int index{};
    bool operator==(const Touch &) const = default;
};
struct Maintenance {
    std::array<OilLoop,2> loops{}; // Main, lift
    std::array<std::optional<Part>,4> rack{Part{},Part{},Part{},Part{}};
    Tool carrying{};
    std::optional<Part> hand{};
    bool operator==(const Maintenance &) const = default;
};
struct OilReading {
    double bar{};
    bool lowPressure{}, hot{}, restriction{}, open{}, seized{};
    bool operator==(const OilReading &) const = default;
};

OilReading readOil(const OilLoop &oil, bool powered);
double powerLimit(const OilLoop &oil);
void circulate(OilLoop &oil, double load, bool powered, double seconds);
void actuateCovers(Maintenance &m);
void maintain(State &s, const Controls &c);
State maintenanceStart();
Touch serviceHit(const State &s, double x, double y);
constexpr Vec cabinet(int i) { return {i ? 1.04 : -1.04, 5.41, .095}; }
constexpr double trayZ = -.65;
