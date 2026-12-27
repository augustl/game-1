#include "menu.hpp"

void appendName(std::string *name, std::string_view input) {
    for (char ch : input) {
        if (name->size() == nameLength) break;
        if (ch >= 'a' && ch <= 'z') ch = char(ch - 'a' + 'A');
        if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '.' || ch == '-' ||
            (ch == ' ' && !name->empty() && name->back() != ' '))
            name->push_back(ch);
    }
}

Scene titleView(double seconds) {
    // Animate a parked display ship independently of any playable shift.
    State s = dispatch();
    s.tick = uint64_t(seconds / dt);
    s.solar.hour = 17.25;
    s.cockpit.nav = s.cockpit.beacon = s.cockpit.floods = true;
    const double heading = -116 * rad;
    s.attitude = turn(vec_scale(up, heading));
    s.orbit.x = heading - (21.5 + 25 + 4 * std::sin(seconds * .065)) * rad;
    s.orbit.y = 9 * rad - chaseElevation(false);
    s.orbit.zoom = 1.38;
    auto scene = prepare(s, View::Chase);
    // Leave the left side of the frame clear for the scenario list.
    scene.viewForward = unit(vec_add(vec_sub(scene.viewForward, vec_scale(scene.viewRight, .34)), vec_scale(scene.viewUp, .17)));
    scene.viewRight = unit(cross(scene.viewForward, up));
    scene.viewUp = cross(scene.viewRight, scene.viewForward);
    return scene;
}

HelpPage helpPage(const Scene &s) {
    // Follow the operator, even when looking into another vehicle or using a chase camera.
    if (s.wash.active) {
        const HelpColumn lift{"MOBILE LIFT", {
            {"W / S", "FORWARD / REVERSE"}, {"A / D", "MOVE LEFT / RIGHT"},
            {"SHIFT", "CREEP"}, {"E", "RAISE PLATFORM"}, {"Q", "LOWER PLATFORM"},
            {"V", "BASKET / OUTSIDE"}, {"F", s.wash.hands ? "TAKE LANCE" : "STOW LANCE"}}};
        if (s.wash.hands)
            return {"SERVICE LOCK / MAINTENANCE", lift,
                    {"PARTS AND TOOLS", {
                        {"RIGHT DRAG", "LOOK AROUND"}, {"LEFT CLICK", "USE / PICK / FIT"},
                        {"LATCH", "OPEN / SHUT COVER"}, {"TEST", "RUN PUMP FOR 5 S"},
                        {"+", "ADD 250 ML OF OIL"}, {"FRONT RAIL", "SPARE PARTS RACK"},
                        {"SOCKET", "FIT / REMOVE PART"}}},
                    {"F6", "BACK TO SHIP"}};
        return {"SERVICE LOCK / WASH BAY", lift,
                {"WASH LANCE", {
                    {"MOUSE", "AIM LANCE"}, {"HOLD RIGHT", "SPRAY FOAM"},
                    {"HOLD LEFT", "RINSE WITH WATER"}, {"RELEASE", "STOP SPRAY"},
                    {"RANGE", "10 METRES"}, {"SOAK", "ABOUT 2 SECONDS"},
                    {"RUNOFF", "CARRIES DIRT DOWN"}}},
                {"F6", "BACK TO SHIP"}};
    }
    if (liveExercise(s.school))
        return {"VECTOR SCHOOL / SIMULATOR",
                {"EXERCISE", {
                    {"ESC", "SCHOOL MENU / RESUME"}, {"RETRY", "RESET EXERCISE"},
                    {"MODULES", "CHOOSE EXERCISE"}, {"EXIT PC", "LEAVE TERMINAL"},
                    {"RIGHT DRAG", "LOOK OR ORBIT"}, {"DRAG + WHEEL", "ZOOM"},
                    {"V", "CAB / OUTSIDE"}}},
                {"VEHICLE", {
                    {"W A S D", "DRIVE / THRUST"}, {"SPACE", "BRAKE / LIFT"},
                    {"Q / E", "FORKS / YAW"}, {"ARROWS / DRAG", "PITCH AND ROLL"},
                    {"WHEEL + / -", "THROTTLE"}, {"SHIFT", "FINE CONTROL"},
                    {"X", "THRUST REVERSER"}}},
                {"ESC", "MENU"}, s.school.hint,
                s.school.lesson == Lesson::Forks ? "WHEEL   SPEED LIMIT     SHIFT   CRAWL     THE TRAINING PHONE IS DOCKED" :
                "1 FORWARD   2 OVERHEAD   3 COMPUTER   4 THROTTLE   RIGHT TAP FORWARD"};
    if (schoolDesktop(s.school))
        return {s.district.active ? "FLAT 3C / TRAINING PC" : "WAREHOUSE / TRAINING PC",
                {"VECTOR SCHOOL", {
                    {"LEFT CLICK", "SELECT MODULE OR KEY"}, {"RETRY", "RESET THIS EXERCISE"},
                    {"MODULES", "RETURN TO COURSE LIST"}, {"EXIT PC", "LEAVE TERMINAL"},
                    {"PASS", "CREDIT ON YOUR LICENCE"}}},
                {"SIMULATOR", {
                    {"W A S D", "DRIVE / THRUST"}, {"SPACE", "BRAKE / LIFT"},
                    {"Q / E", "FORKS / YAW"}, {"ARROWS / DRAG", "PITCH AND ROLL"},
                    {"WHEEL + / -", "THROTTLE"}, {"SHIFT", "FINE CONTROL"},
                    {"X", "THRUST REVERSER"}}},
                {"ESC", "SCHOOL MENU"}, "RETRY RESTARTS ONLY THE CURRENT EXERCISE"};
    if (s.phone.held)
        return {"CT-4 / WORK PHONE",
                {"HANDSET", {
                    {"LEFT CLICK", "TAP SCREEN OR KEY"}, {"HOME", "SHOW ALL APPS"},
                    {"PHONE", "CALL A DESK"}, {"WALLET", "VIEW PAYMENTS"},
                    {"STORE", "INSTALL GIG APPS"}, {"START / STOP", "TIME A RUN"},
                    {"LICENCE", "CHECK RATINGS"}}},
                {"WMS MOBILE", {
                    {"GIGS", "OPEN CUSTOMER JOB"}, {"TAP TASK", "OPEN SCANNER"},
                    {"SCAN", "CAMERA ON FOOT"}, {"< GIG", "BACK TO JOB"},
                    {"RIGHT DRAG", "LOOK / AIM ON FOOT"}, {"READ CODE", "LABEL OR DESK BADGE"},
                    {"PICKUP", "REPORT COLLECTION"}}},
                {"T", s.ground.place == Place::Foot ? "PUT AWAY" : "DOCK PHONE"}, s.ground.place == Place::Foot ?
                    "WASD   WALK WITH PHONE    RIGHT DRAG   LOOK AROUND    LEFT CLICK   TAP" :
                    "DOWNLOADS AND CALLS CONTINUE WHEN YOU SWITCH APPS OR LOWER THE PHONE"};
    if (s.district.active)
        return {"OFF DUTY / HAB 03",
                {"ON FOOT", {
                    {"W A S D", "WALK"}, {"SHIFT", "WALK SLOWLY"}, {"RIGHT DRAG", "LOOK AROUND"},
                    {"DRAG + WHEEL", "ZOOM"}, {"LEFT CLICK", "USE SWITCH OR TRAY"},
                    {"GREEN LIGHT", "WALK INTO SHUTTLE"}}},
                {"CONCOURSE", {
                    {"3C / PC", "LICENCE TRAINING"}, {"HOT SHIFT", "SELECT A MEAL"},
                    {"TRAY", "TAKE WHEN HOT"}, {"IN HAND", "CLICK TO EAT"},
                    {"DESK MAT", "SET DOWN OR TAKE"}, {"NEXT MODEL", "BROWSE SHIPS"},
                    {"NEXT LOAD", "BROWSE WAYBILLS"}}},
                {"T", "PHONE"}, "LOOP 01 RUNS BETWEEN HOMES AND MARKET"};
    if (s.ground.place == Place::Foot)
        return {"ON FOOT",
                {"MOVEMENT", {
                    {"W A S D", "WALK"}, {"SHIFT", "WALK SLOWLY"}, {"RIGHT DRAG", "LOOK AROUND"},
                    {"DRAG + WHEEL", "ZOOM"}, {"RIGHT TAP", "FACE FORWARD"},
                    {"LEFT CLICK", "USE / PICK / PLACE"}, {"F", "SIT IN NEARBY SEAT"}}},
                {"CARGO AND ACCESS", {
                    {"LEVER DOWN", "CENTRE AND LOCK"}, {"LEVER UP", "RELEASE CRATE"},
                    {"HATCH LOCK", "OUTSIDE HANDLE"}, {"STAIR LOCK", "INSIDE HANDLE"},
                    {"AIRSTAIR", "OPEN / SHUT STEPS"}, {"DOCK", "CONNECT / RELEASE"}, {"BAY", "DEPOT CAMERA"}}},
                {"T", "PHONE"}, s.parkedLift ? "CLICK PLUG TO TAKE    CLICK TRUCK SOCKET OR POST TO CONNECT    CLICK AWAY TO DROP" : ""};
    if (s.ground.place == Place::Forklift)
        return {"WAREHOUSE / FORKLIFT",
                {"DRIVING", {
                    {"W / S", "FORWARD / REVERSE"}, {"A / D", "STEER REAR WHEELS"},
                    {"WHEEL + / -", "SPEED LIMIT"}, {"SHIFT", "HOLD TO CRAWL"},
                    {"SPACE", "BRAKE"}, {"E / Q", "RAISE / LOWER FORKS"},
                    {"F", "GET OUT WHEN STOPPED"}}},
                {"VIEW", {
                    {"RIGHT DRAG", "LOOK OR ORBIT"}, {"DRAG + WHEEL", "ZOOM"}, {"RIGHT TAP", "RESET VIEW"},
                    {"V", "CAB / CHASE VIEW"}, {"MAST / L TIP", "FORK CAMERAS"},
                    {"HEIGHT", "FORK HEIGHT IN CM"}, {"DECK", "LOADING SILL IN CM"}}},
                {"T", "PHONE"}, "CLASS F   DOCK PHONE TO DRIVE OR LIFT    GREEN MARK   SPEED LIMIT    AMBER   CRAWL"};
    constexpr auto views = "1 FORWARD   2 OVERHEAD   3 COMPUTER   4 THROTTLE   RIGHT TAP FORWARD";
    if (!s.displays || s.onBattery || (s.phase == Phase::Flying && !s.ground.engines))
        return {"MF-10 / ELECTRICAL POWER",
                {"START FROM COLD", {
                    {"2", "OVERHEAD PANEL"}, {"BATT", "CHECK 28 V"},
                    {"FEED", "WAIT FOR 3 BAR"}, {"COOL", "WAIT FOR 30 L/M"},
                    {"HOLD START", "HOLD LEFT UNTIL RUN"}, {"AVION", "FLIGHT DISPLAYS"},
                    {"THRUST", s.phase == Phase::Flying ? "REARM IN FLIGHT" : "ARM ON PAD"}}},
                {"POWER AND SHUTDOWN", {
                    {"CELL 28V", "CELL SUPPLIES BUS"}, {"BATT 28V", "BATTERY SUPPLIES BUS"},
                    {"NO FUEL", "CHECK CELL AT REAR"}, {"THRUST", "ISOLATE ENGINES"},
                    {"STOP", "STOP CELL"}, {"FEED / COOL", "PUMPS OFF"},
                    {"AVION / BATT", "SWITCH OFF LAST"}}},
                {"T", "PHONE"}, views, "AFTER A CELL CHANGE    CHECK FEED AND COOL    HOLD START AGAIN"};
    if (!s.ground.engines)
        return {"MF-10 / GROUND OPERATIONS",
                {"DRIVING", {
                    {"STICK", "SELECT TAXI BY SEAT"}, {"LEFT DRAG", "DRIVE AND STEER"},
                    {"WASD / ARROWS", "MOVE STICK"}, {"SPACE", "BRAKE / LEFT PEDAL"},
                    {"RIGHT DRAG", "LOOK UP AT SWITCHES"}, {"F", "LEAVE SEAT"}, {"V", "CAB / CHASE VIEW"}}},
                {"LEFT MONITOR / OVERHEAD", {
                    {"HOLD REAR BAY", "CAMERAS"}, {"HATCH", "BESIDE AIRSTAIR"},
                    {"LIGHTS", "OVERHEAD TOGGLES"}, {"ORBIT", "STATION LATCH"},
                    {"PARK", "CLASS T TO RELEASE"}, {"DOCK", "BESIDE AIRSTAIR"}, {"THRUST", "FLIGHT LICENCE TO ARM"}}},
                {"T", "PHONE"}, views};
    const bool gimbal = s.steering == Steering::Gimbal, taxi = s.steering == Steering::Taxi;
    return {taxi ? "MF-10 / TAXI" : gimbal ? "MF-10 / GIMBAL" : "MF-10 / RCS",
            {"THRUST", {
                {"W / S", "MAIN TRIGGER / AFT JET"}, {"A / D", "STRAFE LEFT / RIGHT"},
                {"SPACE / CTRL", "THUMB ROCKER UP / DN"}, {"X", "REV AT IDLE / DRAG UP"},
                {"WHEEL / - +", "THROTTLE OR DRAG LEVER"}, {"SHIFT", "FINE JETS AND TURNS"},
                {"C", "RCS / GIMBAL ON BURN"}}},
            {"STICK AND VIEW", {
                {"DRAG / ARROWS", taxi ? "DRIVE AND STEER" : gimbal ? "PITCH AND YAW" : "PITCH AND ROLL"},
                {"Q / E", taxi ? "DISCONNECTED" : gimbal ? "ROLL PEDALS" : "YAW PEDALS"},
                {"M", "STICK / IMPULSE"}, {"RIGHT DRAG", "LOOK OR ORBIT"},
                {"DRAG + WHEEL", "ZOOM"}, {"GEAR WHEEL", "DRAG UP / DOWN"}, {"V", "CAB / CHASE VIEW"}}},
            {"T", "PHONE"}, views, s.phase == Phase::Parked
            ? "F6   SERVICE LIFT WHEN UNDOCKED    F3   DEVELOPER MENU"
            : "LAND UNDER 3 M/S DOWN   2 M/S DRIFT   12 DEG TILT      F3   DEVELOPER MENU"};
}
