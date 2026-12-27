#pragma once
#include "prepare.hpp"
#include "transfer.hpp"
#include <algorithm>
#include <iterator>

// The forklift shortcut skips the walk from the staff door.
struct Scenario {
    std::string_view flag, name, location;
    State (*start)();
};
inline constexpr Scenario scenarios[] = {
    {"--forklift", "DISPATCH 17", "CENTRAL / BAY 04", [] { return opening(); }},
    {"--pad", "LUNAR DEPARTURE", "PAD 01", [] { return dispatch(); }},
    {"--cold", "COLD AND DARK", "PAD 01", coldStart},
    {"--receiving", "RECEIVING DOCK", "NORTH RIDGE", [] { return receiving(); }},
    {"--orbit", "ORBITAL DOCKING", "LUNAR ORBIT", [] { return orbitalStart(); }},
    {"--transfer", "INTERPLANETARY TRANSFER", "TO HOME", [] { return transferStart(); }},
    {"--approach", "ATMOSPHERIC APPROACH", "HOME", [] { return transferStart(openingShift(), true); }},
    {"--practice", "FREE FLIGHT", "HOME", [] { return State{}; }},
    {"--wash", "WASH BAY", "SERVICE LOCK", washStart},
    {"--maintenance", "MAINTENANCE", "PAD 01", maintenanceStart},
    {"--quarters", "OFF DUTY", "HAB 03 / FLAT 3C", quarters},
};
inline State menuStart(int choice) {
    if (choice != 0) return scenarios[choice].start();
    auto s = newGame();
    s.phone.app = App::Home;
    s.phone.startup = 0;
    return s;
}
// Demo / Test lists the remaining starts in order.
constexpr int scenarioCount = int(std::size(scenarios));
constexpr int exitGame = scenarioCount;
enum class Screen { Play, Title, Demos, Starting, Pause, Help };
constexpr bool titleScreen(Screen screen) {
    return screen == Screen::Title || screen == Screen::Demos || screen == Screen::Starting;
}
constexpr int exitButton = 1, demoButton = 2, backButton = scenarioCount - 1;
constexpr int buttonCount(Screen screen) {
    if (screen == Screen::Title) return 3;
    if (screen == Screen::Demos) return backButton + 1;
    return screen == Screen::Pause ? 2 : 0;
}

// Coordinates in the same scaled viewport used for drawing and picking.
constexpr TouchArea menuButton(Screen screen, int i, double width, double height) {
    double top = height / 2 - 360;
    if (screen == Screen::Pause) return {width / 2 - 165, top + 314 + 58 * i, 330, 50};
    double x = std::max(48., (width - 1480) / 2);
    if (screen == Screen::Title || screen == Screen::Starting) {
        if (i == demoButton) return {x - 10, height - 74, 162, 40};
        return {x, top + 350 + 66 * i, 374, 56};
    }
    if (i == backButton) return {x, top + 618, 150, 44};
    return {x, top + 178 + i * 42, 434, 42};
}

inline int menuHit(Screen screen, double width, double height, double x, double y) {
    for (int i = 0; i < buttonCount(screen); ++i)
        if (contains(menuButton(screen, i, width, height), x, y)) return i;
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
