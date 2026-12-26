#pragma once
#include "prepare.hpp"
#include "transfer.hpp"
#include <algorithm>
#include <iterator>

// A button and its command-line shortcut create exactly the same starting state.
struct Scenario {
    std::string_view flag, name, location;
    State (*start)();
};
inline constexpr Scenario scenarios[] = {
    {"--forklift", "DISPATCH 17", "CENTRAL / BAY 04", [] { return opening(); }},
    {"--quarters", "OFF DUTY", "CENTRAL / FLAT 3C", quarters},
    {"--pad", "LUNAR DEPARTURE", "PAD 01", [] { return dispatch(); }},
    {"--cold", "COLD AND DARK", "PAD 01", coldStart},
    {"--receiving", "RECEIVING DOCK", "NORTH RIDGE", [] { return receiving(); }},
    {"--orbit", "ORBITAL DOCKING", "LUNAR ORBIT", [] { return orbitalStart(); }},
    {"--transfer", "INTERPLANETARY TRANSFER", "TO HOME", [] { return transferStart(); }},
    {"--approach", "ATMOSPHERIC APPROACH", "HOME", [] { return transferStart(openingShift(), true); }},
    {"--practice", "FREE FLIGHT", "HOME", [] { return State{}; }},
    {"--wash", "WASH BAY", "SERVICE LOCK", washStart},
    {"--maintenance", "MAINTENANCE", "PAD 01", maintenanceStart},
};
constexpr int quitButton = int(std::size(scenarios));
constexpr int buttonCount(bool title) { return title ? quitButton + 1 : 2; }

// Coordinates in the same scaled viewport used for drawing and picking.
constexpr TouchArea menuButton(bool title, int i, double width, double height) {
    double top = height / 2 - 360;
    if (!title) return {width / 2 - 165, top + 314 + 58 * i, 330, 50};
    double x = std::max(48., (width - 1480) / 2);
    if (i == 0) return {x, top + 148, 434, 58};
    if (i == quitButton) return {x, top + 627, 115, 43};
    return {x, top + 220 + (i - 1) * 40, 434, 40};
}

inline int menuHit(bool title, double width, double height, double x, double y) {
    for (int i = 0; i < buttonCount(title); ++i)
        if (menuButton(title, i, width, height).contains(x, y)) return i;
    return -1;
}

Scene titleView(double seconds);

struct Binding {
    std::string_view control, action;
};
struct HelpColumn {
    std::string_view heading;
    Binding rows[7];
};
struct HelpPage {
    std::string_view title;
    HelpColumn left, right;
    Binding utility{"T", "PHONE"};
    std::string_view note{}, detail{};
};
HelpPage helpPage(const Scene &scene);
