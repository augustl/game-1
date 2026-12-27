#pragma once
#include "station.hpp"
#include "central.hpp"
#include "training.hpp"
#include <optional>

enum class Warning { None, TooLow, NoBraking };
struct EnginePanel {
    std::string_view mode, jetLabel, parkLock{}, thrustLock{};
    bool caution{}, zeroThrottle{}, parkingWarning{};
    EngineOutput output{};
    double jetLevel{};
    bool operator==(const EnginePanel &) const = default;
};

struct Director {
    Fix fix{};
    double range{}, bearing{}, targetSpeed{}, targetHeight{}, verticalCue{}, lateralCue{};
    double brakeDistance{}, brakeFuel{};
    double fixRight{}, fixAhead{};
    std::optional<double> seconds{};
    bool brake{}, landing{}, reverseAvailable{};
    bool operator==(const Director &) const = default;
};
enum class TaxiGuide { None, ToPad, ToDock };
struct Corridor {
    Vec along{}, vertical{}, pad{}; // Positions relative to the pilot's eye.
    std::array<Vec, 4> gates{};
    int count{};
    bool ring{};
    TaxiGuide taxi{};
    bool operator==(const Corridor &) const = default;
};
enum class SurfacePage { Navigation, Landing, Lane, Coupling };
struct Instruments {
    SurfacePage surface{};
    Vec gearPoint{}; // metres in the local depot frame
    std::optional<Director> director{};
    std::array<double, 4> legDistance{};
    Vec referenceVelocity{};
    double clearance{}, climb{}, speed{}, bankTilt{};
    double padDistance{}, padRight{}, padAhead{};
    Fix targetPad{};
    double driftRight{}, driftAhead{};
    Vec motion{}; // horizontal unit direction in x/z, climb or descent sign in y
    EnginePanel engines{};
    double heading{}, pitch{}, bank{};
    // The placard assumes reference mass. The gauge uses the actual load and local gravity.
    double lunarLift{}, terrestrialLift{}, localLift{};
    std::optional<double> fuelFraction; // Practice has no fuel limit.
    std::optional<double> stop;
    Warning warning{};
    bool onPad{}, atCentral{}, canLift{}, taxiDisplay{};
    bool operator==(const Instruments &) const = default;
};

// Coordinates on the hand-held device, in a 340 by 656 design space.
struct TouchArea {
    double x, y, w, h;
};
inline bool contains(TouchArea area, double u, double v) { return u >= area.x && u < area.x + area.w && v >= area.y && v < area.y + area.h; }
// Anchor the developer panel at the right to leave the tower in view.
constexpr double devLeft(double width) { return width - 356; }
// The flight controls only work from the pilot seat with the phone docked.
// Pick and draw the same panel from either the simulation or its scene.
inline bool compactDevMenu(bool washing, Place place, bool phoneHeld, Phase phase) {
    return washing || place != Place::Pilot || phoneHeld || phase == Phase::Crashed;
}
constexpr TouchArea devReset(Body body, bool compact = false) {
    return {32, compact ? 60. : body == practice ? 342. : 251., 292, 36};
}
constexpr TouchArea devPanel(Body body, bool compact = false) {
    auto reset = devReset(body, compact);
    return {16, 16, 324, reset.y + reset.h};
}
constexpr TouchArea solarTrack{36, 79, 284, 28};
constexpr TouchArea weatherPreset(int i) { return {32. + 74 * i, 229, 70, 33}; }
constexpr TouchArea windPreset(int i) { return {32. + 74 * i, 297, 70, 33}; }
std::optional<Wind> windHit(double x, double y);
std::optional<Weather> weatherHit(double x, double y);
constexpr TouchArea solarPreset(int i) { return {32. + 74 * i, 117, 70, 33}; }
constexpr TouchArea cycleButton{32, 164, 176, 36}, defaultButton{214, 164, 110, 36};
constexpr double presetHours[] = {6.15, 12, 17.85, 0};
std::optional<SolarClock> solarHit(SolarClock clock, double x, double y, bool dragging);

constexpr TouchArea homeKey{111,606,118,36};
constexpr TouchArea appTile(int i) { return {32. + 94*(i%3),242. + 102*(i/3),88,90}; }
constexpr TouchArea stopwatch{137,531,83,47}, clearTime{222,531,78,47};
constexpr TouchArea storeButton(int i) { return {42,293. + 201*i,256,43}; }
constexpr TouchArea brokerButton{42,514,256,53};
constexpr TouchArea callButton(int i) { return {34,174. + 112*i,272,95}; }
constexpr TouchArea hangUp{42,519,256,52};
constexpr TouchArea phoneBack{21, 75, 100, 42};
constexpr TouchArea loadTask{30, 126, 280, 240}, deliverTask{30, 375, 280, 184};
constexpr TouchArea loadScan{40, 314, 260, 42}, deliveryScan{40, 507, 260, 42};
constexpr TouchArea pickupButton{128, 314, 172, 42}, rescanButton{40, 314, 80, 42};
constexpr TouchArea confirmScan{30, 546, 280, 46};
constexpr TouchArea receiptScan{30, 546, 280, 46};
constexpr TouchArea viewfinder{36, 224, 268, 208}, readButton{30, 487, 280, 46};
constexpr TouchArea gigRow(int i) { return {21, 163. + i * 144, 298, 144}; }

// Use the same compact list for touch targets and the handset, including
// shifts with only one exchange route or no outstanding work.
struct GigRow {
    const WorkOrder *order{};
    PhoneAction open{};
};
struct GigList {
    std::array<GigRow,3> rows{};
    int count{};
};
inline GigList gigList(const Phone &phone) {
    GigList list;
    if (phone.dispatch) list.rows[list.count++] = {&*phone.dispatch, PhoneAction::ResumeDispatch};
    if (phone.offers[0]) list.rows[list.count++] = {&*phone.offers[0], PhoneAction::AcceptPallet};
    if (phone.offers[1]) list.rows[list.count++] = {&*phone.offers[1], PhoneAction::AcceptParcel};
    return list;
}
PhoneAction phoneHit(double x, double y, const Phone &phone);

// Front of the dual camera monitor, relative to the sprung chassis.
constexpr Vec monitorFront{-.524, 1.773, -.369}, monitorNormal{.36, .22, 1};
constexpr double monitorWidth = .368, monitorHeight = .481;

struct LiftCameras {
    Vec mast, leftTip;
    bool operator==(const LiftCameras &) const = default;
};

// Orientation of the instrument bank and the resting gaze in the ship.
inline const Rotation cockpitRest = turn(vec_scale(right, (-12 * rad)));

// Leave room for the top of the side stick under the phone.
constexpr double cockpitScale = .90;

// Button centres and dimensions in the same frame as the instrument housings.
constexpr Vec gloveButton{.963, -.264, -.931}, firstButton{-.914, -.277, -.925};
constexpr double buttonWidth = .128, buttonHeight = .052, buttonStep = .060, focalLength = 360. / .68;

// Each design pixel on the dashboard switch strip covers 1.5 mm.
constexpr Vec stripCentre{-.102, -.14, -.845};
constexpr double stripScale = .0015;
// The grip, selector and elbow pads turn together about the pedestal.
constexpr Vec stickPivot{.382, -.572, -.242};
constexpr double armPadTop = -.552;
constexpr Vec selectorCentre{.32, -.54, -.476};
constexpr Vec selectorNormal{0, .8, .6}, selectorUp{0, .6, -.8};
constexpr double selectorPitch = .04, selectorWidth = .15;
// Both grips and their controls use seat coordinates, in metres.
constexpr Vec idleGrip{-.397, -.475, -.157};
constexpr double throttleTravel = .15;
inline Vec throttleGrip(double setting) { return vec_add(idleGrip, vec_scale(forward, (throttleTravel * setting))); }
constexpr Vec throttleDrag{.055,.030,-.035};
struct StickFrame {
    Vec x,y,z;
};
inline Vec stickPoint(const StickFrame &frame, Vec p) { return vec_add(vec_add(vec_add(stickPivot, vec_scale(frame.x, p.x)), vec_scale(frame.y, p.y)), vec_scale(frame.z, p.z)); }
inline StickFrame stickFrame(Stick stick, Steering mode) {
    double fore = mode == Steering::Taxi ? stick.y : -stick.y;
    Vec y = unit({.31*stick.x,1,.27*fore});
    Vec x = unit(cross(y,{-.56,0,.83}));
    return {x,y,cross(x,y)};
}
constexpr std::array thrustKeys{Switch::Reverse, Switch::Main, Switch::Lift, Switch::Fine,
                                Switch::Port, Switch::Aft, Switch::Down, Switch::Starboard};
using KeyPositions = std::bitset<thrustKeys.size()>;
inline KeyPositions thrustKeyPositions(const State &s) {
    Vec v = s.thrustKeys;
    KeyPositions keys;
    keys[0] = s.reverser.reverseSelected;
    keys[1] = v.z < 0;
    keys[2] = v.y > 0;
    keys[3] = s.fine;
    keys[4] = v.x < 0;
    keys[5] = v.z > 0;
    keys[6] = v.y < 0;
    keys[7] = v.x > 0;
    return keys;
}
// The shader, pointer and sound source share the same moving face.
struct GripFace {
    Vec centre, across, top;
    double width, height, depth;
    bool operator==(const GripFace &) const = default;
};
using GripFaces = std::array<GripFace,thrustKeys.size()>;
Stick displayedStick(const State &s);
GripFaces gripFaces(const State &s, Stick stick);
inline double pedalTravel(const State &s, int side) {
    if (!s.ground.engines) return side < 0 && s.ground.serviceBrake;
    return std::max(0., -side * s.rotationKeys.y);
}
inline Vec pedalFace(int side, double push) { return {.125*side, -1.012, -.674-.047*push}; }
constexpr TouchArea selector{780, 935, 174, 138};
constexpr TouchArea strip{354, 421, 412, 66};
constexpr TouchArea rocker(int i) { return {5. + i * 44, 6, 40, 54}; }
constexpr TouchArea cooler{228, 11, 32, 44}, warmer{375, 11, 32, 44};

// Sloped overhead fascia in ship coordinates. Texture coordinates are
// relative to the 960 x 210 face below the main instrument sheet.
constexpr Vec overheadCentre{0,.48,-.45};
constexpr double overheadScale = .00114;
constexpr double overheadX(int i) { return 540. + i * 120; }
constexpr std::array lightKeys{Switch::Head, Switch::Flood, Switch::Hazards,
                               Switch::Nav, Switch::Beacon, Switch::Strobe};
constexpr std::array powerKeys{Switch::Battery, Switch::Feed, Switch::Coolant,
                               Switch::Start, Switch::Stop, Switch::Avionics};
constexpr Vec roofCentre{0,.563,-.169};
constexpr Vec powerKey(int i) { return {(i-2.5)*.116, roofCentre.y-.038, roofCentre.z+.014}; }
inline Vec lightKey(int i) {
    return vec_add(vec_add(overheadCentre, vec_scale(right, ((50.+100*i-480)*overheadScale))), Vec{0,-.019,.027});
}
constexpr Vec gearPivot{firstButton.x,firstButton.y - buttonStep*.5,firstButton.z};
inline Vec gearHandle(bool raised) {
    return vec_add(gearPivot, Vec{.015,raised ? .043 : -.013,.048});
}
constexpr TouchArea overheadKey(int i) { return {overheadX(i) - 46, 51, 92, 92}; }

enum class Gear { Down, Raising, Up, Lowering };

enum class View { Cab, Chase };

struct TowerShift {
    double position{}, facing{}, stride{}, reach{};
    bool staffed{};
    Vec contact{}; // Ship relative to this pad, in metres.
    bool operator==(const TowerShift &) const = default;
};

struct DockView {
    Approach approach{};
    static constexpr double bridgeKPa = 101; // Open to the warehouse even when stowed.
    double extension{}, clamps{}, gapKPa{}, door{};
    std::string_view status{}, banner{}, monitor{};
    bool operator==(const DockView &) const = default;
};

struct DustWave {
    Vec centre{}; // metres from the eye in local surface axes
    double radius{}, width{}, thickness{}, density{};
    bool operator==(const DustWave &) const = default;
};
struct DustVolume {
    std::array<DustWave, dustSources * dustIntervals> waves{};
    int count{};
    Vec east{}, vertical{};
    double ground{}; // local height of the first strike
    Vec low{}, high{}; // bounds in local surface axes
    bool operator==(const DustVolume &) const = default;
};

DustVolume dustVolume(const State &s, Vec eye);

// Joints relative to the camera, in warehouse or ship axes.
struct Limb {
    Vec shoulder, elbow, hand, knee, ankle, toe;
    bool operator==(const Limb &) const = default;
};
// Handset centre in design pixels, relative to the centre of the view.
inline Vec handsetOffset(double raised, double aside) {
    double down = 1 - raised;
    return {-156 * down - 300 * aside, 742 * down * down - 24 * aside, 0};
}
struct PlayerPose {
    Vec hips, chest, head, facing;
    Limb left, right;
    double phoneRaise{}, phoneAside{}, seatYaw{}, harness{};
    bool operator==(const PlayerPose &) const = default;
};
struct StationView {
    int number{};
    Vec eye{}; // Camera relative to the hard seal, in rotating station axes
    Rotation local{}, ship{};
    Relative relative{};
    Capture mode{};
    double gap{}, brake{}, clamp{};
    Vec carriage{};
    bool display{};
    std::string_view status{};
    bool operator==(const StationView &) const = default;
};

struct BodyReading {
    double altitude{}, closing{}, periapsis{};
    bool operator==(const BodyReading &) const = default;
};

struct SystemView {
    Vec home, satellite; // Centres in metres relative to the camera
    double detail{}; // Weight of the local terrain and atmosphere pass
    BodyReading planet, lunar;
    bool showRanges{};
    bool operator==(const SystemView &) const = default;
};

struct SpillView {
    struct Spot {
        Vec centre;
        Vec direction; // Flight direction or surface normal
        double stretch{};
        int index{}; // Stable size and pattern as other drops land
        bool operator==(const Spot &) const = default;
    };
    ItemPose lid{};
    std::array<Spot,std::tuple_size_v<decltype(Coffee::drops)>> spots{};
    int flying{}, count{};
    Vec low{}, high{};
    bool operator==(const SpillView &) const = default;
};

constexpr TouchArea lessonButton(int i) { return {30., 124. + i*65, 665., 57.}; }
constexpr TouchArea schoolExit{936, 553, 154, 51}, schoolRetry{30,553,165,51},
                    schoolMenu{211,553,182,51}, schoolResume{378,255,364,56};

struct Scene {
    std::string_view actionHint{};
    TrainingView school{};
    District district{};
    Tram tram{};
    Maintenance maintenance{};
    std::array<OilReading,2> oil{};
    Wash wash{};
    Lance gun{};
    View camera{};
    Vec chaseOffset{}; // From the resting eye to the camera, in ship coordinates.
    double reverserExtension{}, exhaustSeconds{};
    DustVolume dust{};
    Vec vents[4]{}; // Port fore/aft, then starboard fore/aft. Outboard, signed vertical, end.
    Instruments hud;
    Vec eye, viewRight, viewUp, viewForward;
    Vec rates; // degrees/s
    Phase phase;
    Mouse mode;
    double throttle, actualThrottle, load, stickX, stickY;
    KeyPositions pressedKeys{};
    GripFaces grips{};
    double leftPedal{}, rightPedal{};
    double sink, drift, tiltAtImpact;
    bool fine;
    Steering steering;
    FreightCamera freightCamera{};
    std::array<Nozzles, 2> nozzles{};
    Job job{};
    Body body{};
    Ship ship{};
    Phone phone{};
    Computer computer{};
    bool hudActive{};
    double lensTravel{};
    Vec hudHinge{}, hudRight{}; // Ship axes relative to the resting eye.
    Corridor corridor{};
    bool phoneDocked{}, orderClosed{};
    double zoom{1};
    Rotation cabinToView{};
    Vec cabinEye{}; // Displacement from the resting cockpit view.
    double cover{}, blade{}, swept{}; // Normalised travel of the cover, wipers and cleaned area.
    bool gloveboxOpen{}, headlights{}, floods{}, cabinLight{}, nav{};
    Wiper wiper{};
    double tint{}, busAmps{};
    Power power{};
    bool bus{}, onBattery{}, displays{}, fuelAvailable{}, gearLeverUp{};
    std::array<bool,6> lightSwitches{};
    bool hazards{}, beacon{}, strobe{}, amberFlash{}, redFlash{}, whiteFlash{};
    int setC{};
    double insideC{}, outsideC{};
    Gear gear{};
    double gearExtension{};
    Rotation worldToShip{};
    SolarClock solar{};
    Weather weather{};
    Wind wind{};
    Vec windVelocity{};
    double weatherSeconds{}, rain{};
    Windscreen glass{};
    Vec sunlight{};
    bool sunVisible{}, towerFlash{};
    TowerShift towers[depots.size()]{};
    Vec padLamps[4]{}; // Ship-relative positions of nearby perimeter lights, in metres.
    double visionLoss{}, crashFade{};
    bool warehouseView{}, lookingIntoBay{}, bayWithCockpit{}, showWarehouse{};
    Ground ground{};
    std::array<double,9> buttonDepth{}; // Metres below the resting face.
    bool atPad{}, atDock{};
    Depot depot{};
    Vec berthEye{}; // Same viewpoint in the loading lane for controls and indoor geometry.
    Vec terminal{};
    Vec terminalX{}, terminalZ{};
    DockView dock{};
    StationView station{};
    SystemView system{};
    Lift bay{};
    double truckLimitKmh{};
    std::optional<Lift> parkedLift{};
    Pallets pallets{};
    Vec pickupBin{};
    std::optional<double> benchPack{}, carriedPack{};
    ChargingLeads leads{};
    Counter counter{};
    int carried{-1};
    bool socket{true};
    double shipFuel{};
    std::optional<double> carriedCell{};
    std::optional<WorkOrder> dispatchOrder{};
    Offers consignments{};
    std::optional<WorkOrder> posting{};
    double baySeconds{}, bayFocal{360. / .62};
    std::optional<LiftCameras> liftCameras{};
    PlayerPose player{};
    std::array<ItemPose, 2> drinks{};
    Vec waterNormal{up};
    double ripple{};
    bool openCup{};
    SpillView spill{};
    Ride chassis{};
    LoadStatus loadStatus{};
    bool operator==(const Scene &) const = default;
};

std::optional<double> stoppingDistance(double sink, double braking);
// Pointer offset from the centre in design pixels.
Switch cockpitHit(const Scene &scene, double x, double y);
struct PointerHit {
    PhoneAction phone{};
    std::optional<NavTap> tablet{};
    Switch control{Switch::None};
};
inline bool interactive(const PointerHit &hit) {
    return hit.phone != PhoneAction::None || (hit.tablet && hit.tablet->key != NavKey::None) || hit.control != Switch::None;
}
PointerHit pointerHit(const Scene &scene, double x, double y);
Scene prepare(const State &s, View camera = View::Cab);
constexpr Vec freightScreen{-.82, -.272, -.21};
constexpr Switch cameraKeys[]{Switch::HoldCamera, Switch::RearCamera, Switch::DockCamera};
constexpr Switch aisleKeys[]{Switch::HoldCamera, Switch::RearCamera, Switch::DockCamera,
                             Switch::BridgeRequest};
inline Vec freightKey(int i) {
    Vec n = unit(vec_scale(freightScreen, -1)), x = unit(cross(up, n));
    return vec_add(vec_sub(vec_add(freightScreen, vec_scale(x, ((i - 1.) * .111))), vec_scale(cross(n, x), .126)), vec_scale(n, .016));
}
bool aisleMonitorVisible(const Scene &s, int width, int height);
bool freightMonitorVisible(const Scene &s, int width, int height);
bool liftMonitorVisible(const Scene &s, int width, int height);

// The tablet is mounted outboard of the right armrest, facing the resting eye.
constexpr Vec tabletCentre{.81, -.36, -.16};
constexpr double tabletScale = .001;
constexpr TouchArea tablet{1280, 360, 360, 248};
constexpr TouchArea navTab(int i) { return {17. + 66 * i, 38, 62, 29}; }
constexpr TouchArea routeRow(int i) { return {17, 73. + 30 * i, 326, 27}; }
constexpr TouchArea editKey(int i) { return {17. + 66 * i, 197, 62, 34}; }
constexpr TouchArea combinerKey{32, 208, 290, 31};
std::optional<NavTap> tabletHit(const Scene &s, double x, double y);
