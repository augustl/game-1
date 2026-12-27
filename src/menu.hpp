#pragma once
#include "prepare.hpp"
#include "transfer.hpp"
#include <algorithm>
#include <iterator>

// Slot zero is the main menu start. The remaining entries are demos.
struct Scenario {
    std::string_view flag, name, location;
    State (*start)();
};
inline constexpr Scenario scenarios[] = {
    {"--new-game", "DISPATCH 17", "CENTRAL / PAD 01", [] { return newGame(); }},
    {"--warehouse", "WAREHOUSE", "CENTRAL / BAY 04", [] {
        auto s = warehouseStart();
        s.phone.app = App::Home;
        s.phone.startup = 0;
        return s;
    }},
    {"--forklift", "FORKLIFT", "CENTRAL / BAY 04", [] { return opening(); }},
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
inline State menuStart(int choice, const OperatorId &id = {}) {
    auto s = scenarios[choice].start();
    if (choice == 0) s.phone.licence.holder = id;
    return s;
}
// Demo / Test lists the remaining starts in order.
constexpr int scenarioCount = int(std::size(scenarios));
constexpr int exitGame = scenarioCount;
enum class Screen { Play, Title, Character, Demos, Starting, Pause, Help };
constexpr bool titleScreen(Screen screen) {
    return screen == Screen::Character || screen == Screen::Title || screen == Screen::Demos || screen == Screen::Starting;
}
constexpr int exitButton = 1, demoButton = 2, backButton = scenarioCount - 1;
// The ID portraits and the driver's model share the same materials.
struct Workwear {
    Vec skin, hair, shirt, vest;
};
constexpr std::array operatorLooks{
    Workwear{{.74,.405,.246},{.111,.065,.043},{.095,.154,.202},{.94,.295,.065}},
    Workwear{{.42,.205,.125},{.052,.037,.034},{.09,.235,.223},{.89,.76,.095}},
    Workwear{{.88,.59,.43},{.75,.45,.18},{.27,.12,.15},{.94,.32,.09}},
    Workwear{{.61,.34,.21},{.43,.45,.46},{.112,.155,.26},{.74,.84,.14}}
};
constexpr int startShift = int(operatorLooks.size()), cancelCharacter = startShift + 1;
constexpr int nameLength = 16;
void appendName(std::string *name, std::string_view input);
constexpr int buttonCount(Screen screen) {
    if (screen == Screen::Title) return 3;
    if (screen == Screen::Character) return cancelCharacter + 1;
    if (screen == Screen::Demos) return backButton + 1;
    return screen == Screen::Pause ? 2 : 0;
}

// Coordinates in the same scaled viewport used for drawing and picking.
constexpr TouchArea menuButton(Screen screen, int i, double width, double height) {
    double top = height / 2 - 360;
    if (screen == Screen::Pause) return {width / 2 - 165, top + 314 + 58 * i, 330, 50};
    double x = std::max(48., (width - 1480) / 2);
    if (screen == Screen::Character) {
        if (i == startShift) return {x+151, top+539, 339, 53};
        if (i == cancelCharacter) return {x, top+539, 137, 53};
        return {x+i*126, top+237, 112, 152};
    }
    if (screen == Screen::Title || screen == Screen::Starting) {
        if (i == demoButton) return {x - 10, height - 74, 162, 40};
        return {x, top + 350 + 66 * i, 374, 56};
    }
    if (i == backButton) return {x, top + 618, 150, 44};
    return {x, top + 178 + i * 35, 434, 35};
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
