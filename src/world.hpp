#pragma once
#include "physics.hpp"
#include <array>
#include <string>
#include <string_view>

constexpr Body practice{600000, g}, moon{150000, .16 * g};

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

// The order matches the bridges and control rooms in the lunar scene.
enum class Depot { Central, NorthRidge };
struct DepotSite {
    std::string_view pad, tower;
    std::string_view waybillName, padLabel;
    Fix fix;
    double terminalHeading;
};
constexpr std::array depots{
    DepotSite{"central.pad01", "central.tower", "CENTRAL 01", "PAD 01", Fix::Central, 7.2 * rad},
    DepotSite{"north-ridge.pad02", "north-ridge.tower", "NORTH RIDGE 02", "PAD 02", Fix::Ridge, 90 * rad}
};
constexpr double routeLength = waypoint(depots[size_t(Depot::NorthRidge)].fix).north, padRadius = 24;
// The paved apron extends beyond the marked landing area.
constexpr double apronRadius = 44, taxiHalfWidth = 9.44;
// Three staggered pairs of downlights in the local frame of each loading lane.
constexpr Vec taxiLamp{7.15, 8.1, 45};
constexpr double lampPitch = 14;
constexpr double lampStation(int side, int row) {
    return taxiLamp.z + (row + .15 * side) * lampPitch;
}
inline Rotation padFrame(Depot site) {
    return turn(vec_scale(right, (-waypoint(depots[size_t(site)].fix).north / moon.radius)));
}
inline Vec padNormal(Depot site) { return rotate(padFrame(site), up); }
inline Depot nearestDepot(Vec position) {
    return position.z < -.5 * routeLength ? Depot::NorthRidge : Depot::Central;
}
inline Rotation terminalFrame(Depot site) {
    return compose(padFrame(site), turn(vec_scale(up, depots[size_t(site)].terminalHeading)));
}
inline Vec terminalPoint(Vec p, Depot site) {
    Rotation q = terminalFrame(site);
    Vec local = rotate(Rotation{q.w, vec_scale(q.v, -1)}, p);
    local.y -= moon.radius;
    return local;
}

// Bay coordinates have their origin on the loading lane, 78 m aft of the pad.
constexpr std::string_view loadingBay = "central.bay04", loadingBayLabel = "CENTRAL / BAY 04";
constexpr Vec forkliftParking{0, 0, 9}, palletStand{0, 0, 3.5};
constexpr Vec staffEntrance{-2.1, 0, 19.6}, liftStand{-3.5, 0, 15.7};
// Positions count left to right while facing each row. Level 1 is the floor.
constexpr int binsPerRow = 4;
constexpr double rowX = 7.55, binSpacing = 3.5, shelfHeight = 1.97;
constexpr double uprightZ(int index) { return binSpacing * (index - .5); }
struct Bin {
    char row;
    int level, position;
};
constexpr Vec binCentre(Bin bin) {
    return {bin.row == 'A' ? rowX : -rowX, bin.level == 1 ? 0. : shelfHeight,
            (bin.row == 'A' ? bin.position-1 : binsPerRow-bin.position)*binSpacing};
}
inline std::string binAddress(Bin bin) {
    return std::string(1,bin.row)+"-"+std::to_string(bin.level)+"-0"+std::to_string(bin.position);
}
constexpr Bin pumpBin{'A',2,3};
constexpr Vec pumpRack = binCentre(pumpBin);
constexpr double padOffset = 78;

// Clear opening shared by the crew steps and pallet lane. Distances in metres.
struct PortSize {
    double width, height;
    bool operator==(const PortSize &) const = default;
};
constexpr PortSize freightPort{5.9, 4.35};

// Local coordinates at each pad, shared by collision checks and the planet shader.
struct Structure {
    Vec centre, halfSize;
};
constexpr Structure buildings[] = {
    {{-59, 5, -50}, {19, 5, 15}}, {{67, 5, -50}, {19, 5, 15}}, {{-41, 12, -76}, {4, 12, 4}}};
constexpr Structure ridgeWall{{0, 60, -94}, {300, 60, 4}};
constexpr Vec beacon{13, 22, 4.5}; // x and z offsets, mast height in metres

double groundHeight(Vec position, Body body);
bool seesSun(Vec position, Body body, Vec direction);
