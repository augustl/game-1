#include "menu.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

#define CHECK(test) do { if (!(test)) { std::fprintf(stderr,"Departure line %d: %s\n",__LINE__,#test); std::exit(1); } } while (false)

static void run(State *s, int ticks, Vec motion = {}, double lever = 0) {
    for (int i = 0; i < ticks; ++i)
        *s = update(*s, {.thrustAxes = motion, .rotation = vec_scale(up, lever)});
}

static void press(State *s, Switch sw) {
    Controls c{};
    c.clicks.set(size_t(sw));
    *s = update(*s,c);
}

// Project the real switches into the cab or the walking view, then click.
static void click(State *s, Switch sw) {
    State view = *s;
    bool monitor = false;
    for (auto key : cameraKeys) if (sw == key) monitor = true;
    if (monitor && s->ground.place == Place::Pilot) view.cabLook = {-1.32, .11, 2.6};
    auto scene = prepare(view);
    int i = int(sw) - int(Switch::Parking) + 1;
    Vec point{};
    double focal = scene.warehouseView ? 360 / .62 : focalLength * cockpitScale;
    if (scene.warehouseView) {
        Vec cap = sw == Switch::PalletLever ? palletGrip(s->ground.clamp.down)
                : serviceButton(int(sw) - int(Switch::OpenHatch), scene.berthEye.z < hatch);
        if (sw == Switch::HatchLock || sw == Switch::StairLock) {
            bool stair = sw == Switch::StairLock;
            auto door = stair ? s->ground.airstair : s->ground.shutter;
            double sign = stair ? -1 : 1;
            Vec spindle = stair ? stairSpindle : hatchSpindle;
            Vec grip = isLocked(door) ? vec_scale(right, sign) : vec_scale(up, -1.);
            cap = vec_add(vec_sub(spindle, vec_scale(forward, sign * handleDepth(door))), vec_scale(grip, .16));
        }
        for (int k = 0; k < int(std::size(aisleKeys)); ++k)
            if (sw == aisleKeys[k]) cap = aisleKey(k);
        point = vec_sub(cap, scene.berthEye);
    } else {
        Vec local = vec_add(vec_add(overheadCentre, vec_scale(right, ((overheadX(i)-480)*overheadScale))), vec_scale(unit({0,-1,1}), .030));
        for (int k = 0; k < 3; ++k)
            if (sw == cameraKeys[k]) local = freightKey(k);
        point = rotate(s->attitude, local);
    }
    double k = focal * scene.zoom / dot(point,scene.viewForward);
    double x = dot(point,scene.viewRight)*k, y = -dot(point,scene.viewUp)*k;
    CHECK(k>0 && std::abs(x)<640 && std::abs(y)<360);
    CHECK(cockpitHit(scene,x,y)==sw);
    CHECK(pointerHit(scene,x,y).control==sw);
    press(s,sw);
}

static void atPanel(State *s) {
    s->ground.place = Place::Foot;
    s->ground.feet = {-1.88,deck,stairPanel.z-.15};
    s->cabLook = {-90*rad,.02};
}
static void atSeat(State *s) {
    s->ground.place = Place::Pilot;
    s->cabLook = {0,-1.03};
}

static void bridgeWalls() {
    auto s = opening();
    s.bay.lifts[size_t(Depot::Central)].truck.position = {5,0,0};
    run(&s, 450, forward);
    CHECK(s.bay.lifts[size_t(Depot::Central)].truck.position.z - forkReach - 1 > bridgeThreshold);
    s.ground.place = Place::Foot;
    s.ground.feet = {-4,0,0};
    run(&s, 400, forward);
    CHECK(s.ground.feet.z > bridgeThreshold);
    s.ground.feet = {0,0,hatch+2};
    run(&s, 400, right);
    CHECK(s.ground.feet.x < freightPort.width/2);
    s = opening();
    s.bay.lifts[size_t(Depot::Central)].truck.position.z = hatch + 1.2;
    s.orbit.x = 47*rad;
    Vec eye = prepare(s, View::Chase).eye;
    CHECK(std::abs(eye.x) < freightPort.width/2 && eye.y < freightPort.height);
}

static void bridgeCycle() {
    auto s = opening();
    atPanel(&s);
    s.ground.shutter = s.ground.airstair = latchedDoor;
    // Check both directions, including the ticks either side of each handoff.
    constexpr int cycleTicks = int(6 / dt);
    for (bool connecting : {false, true}) {
        for (int tick = 1; tick <= cycleTicks; ++tick) {
            if (tick == 1) press(&s, Switch::BridgeRequest);
            else s = update(s, {});
            auto dock = prepare(s).dock;
            CHECK(dock.bridgeKPa == 101);
            CHECK(dock.gapKPa >= 0 && dock.gapKPa <= dock.bridgeKPa);
            if (dock.door > 0) CHECK(dock.gapKPa == dock.bridgeKPa);
            if (dock.gapKPa > 0) CHECK(dock.clamps == 1);
            if (dock.clamps > 0) CHECK(dock.extension == 1);
            CHECK(dock.status != "VENT" && dock.status != "FILL");
            bool open = connecting && tick == cycleTicks;
            CHECK(atBerth(s) == open);
            CHECK((dock.status == "STOWED") == (!connecting && tick == cycleTicks));
        }
    }
}

static void turnLock(State *s, Switch sw) {
    auto look = s->cabLook;
    s->cabLook = sw == Switch::StairLock ? Look{180*rad,.2} : Look{};
    click(s,sw);
    run(s,lockTicks-1);
    s->cabLook = look;
}

static void pressureDoors() {
    auto s = opening();
    s.ground.place = Place::Foot;
    s.ground.feet = {-.98,0,hatch+1.2};
    press(&s,Switch::HatchLock);
    CHECK(!s.ground.shutter.locking);
    press(&s,Switch::CloseHatch);
    run(&s,doorTime/2);
    press(&s,Switch::HatchLock);
    CHECK(!s.ground.shutter.locking);
    run(&s,doorTime);
    press(&s,Switch::StairLock);
    CHECK(!s.ground.airstair.locking);
    atPanel(&s);
    press(&s,Switch::HatchLock);
    CHECK(!s.ground.shutter.locking && prepare(s).dock.monitor == "HATCH UNLOCKED");
    click(&s,Switch::BridgeRequest);
    CHECK(atBerth(s));
    // Walk back out to recover a missed hatch lock without resetting.
    click(&s,Switch::OpenStair);
    run(&s,doorTime);
    s.cabLook = {};
    run(&s,248,vec_scale(forward, -1));
    CHECK(s.ground.feet.y == 0);
    run(&s,48,right);
    run(&s,56,forward);
    turnLock(&s,Switch::HatchLock);
    CHECK(isLocked(s.ground.shutter));
    press(&s,Switch::OpenHatch);
    CHECK(!s.ground.shutter.open);
    turnLock(&s,Switch::HatchLock);
    CHECK(!s.ground.shutter.bolts);
    turnLock(&s,Switch::HatchLock);
    run(&s,56,vec_scale(forward, -1));
    run(&s,48,vec_scale(right, -1));
    run(&s,248,forward);
    CHECK(s.ground.feet.y == deck);
    s.cabLook = {-90*rad,.02};
    click(&s,Switch::CloseStair);
    run(&s,doorTime);
    CHECK(prepare(s).dock.monitor == "STAIR UNLOCKED");
    click(&s,Switch::BridgeRequest);
    CHECK(atBerth(s));
    press(&s,Switch::StairLock);
    run(&s,lockTicks/2);
    click(&s,Switch::OpenStair);
    click(&s,Switch::BridgeRequest);
    CHECK(!s.ground.airstair.open && !isLocked(s.ground.airstair) && atBerth(s));
    run(&s,lockTicks);
    CHECK(isLocked(s.ground.airstair));
    for (bool stair : {true,false}) {
        auto leak = s;
        auto &door = stair ? leak.ground.airstair : leak.ground.shutter;
        door.leaking = true;
        CHECK(!door.sealFault);
        click(&leak,Switch::BridgeRequest);
        run(&leak,bridgeOpen-clamped-1);
        auto test = prepare(leak).dock;
        CHECK(test.gapKPa > 0 && test.clamps == 1 && test.door == 0);
        CHECK(leak.ground.airstair.sealFault == stair && leak.ground.shutter.sealFault != stair);
        run(&leak,bridgeOpen-clamped);
        CHECK(atBerth(leak) && prepare(leak).dock.monitor == "SEAL FAULT");
        door.leaking = false;
        click(&leak,Switch::BridgeRequest);
        press(&leak,Switch::StairLock);
        CHECK(isLocked(leak.ground.airstair));
        run(&leak,bridgeOpen);
        CHECK(!door.sealFault && !leak.ground.bridges[0].stroke);
    }
}

static void rearButtons() {
    for (bool inside : {false,true}) {
        auto s = opening();
        atPanel(&s);
        if (!inside) {
            s.ground.feet = {-1.45,0,hatch+1.4};
            s.cabLook = {};
        }
        // The parking interlock blocks the actuator, never the cap.
        s.ground.parking = false;
        click(&s, Switch::CloseHatch);
        int key = rearButton(Switch::CloseHatch, inside);
        auto first = prepare(s).buttonDepth[key];
        CHECK(first > 0 && s.ground.shutter.open);
        s.ground.parking = true;
        for (int i = 0; i < 60; ++i)
            s = update(s,{.heldButton = Switch::CloseHatch});
        auto pressed = prepare(s).buttonDepth;
        CHECK(s.ground.shutter.open && pressed[key] > first);
        CHECK(std::count(pressed.begin(), pressed.end(), 0.) == 8);
        run(&s,buttonReturn / 2);
        CHECK(prepare(s).buttonDepth[key] > 0 && prepare(s).buttonDepth[key] < pressed[key]);
        run(&s,buttonReturn);
        CHECK(prepare(s).buttonDepth[key] == 0);
        click(&s, Switch::CloseHatch);
        CHECK(!s.ground.shutter.open);
        if (inside) {
            click(&s,Switch::BridgeRequest);
            run(&s,buttonStroke);
            CHECK(prepare(s).buttonDepth[dockButton] > 0 && atBerth(s));
        }
    }
}

static void emptyHatch() {
    {
        auto s = opening();
        s.ground.place = Place::Foot;
        s.ground.feet = {-1.45, 0, hatch + 1.4};
        click(&s, Switch::CloseHatch);
        run(&s, doorTime);
        CHECK(!s.ground.shutter.travel && !clampedCargo(s.ground));
        CHECK(!prepare(s).orderClosed);
        click(&s, Switch::OpenHatch);
        run(&s, doorTime);
        CHECK(s.ground.shutter.travel == doorTime);
        auto obstructed = s;
        obstructed.bay.lifts[size_t(Depot::Central)].truck.position.z = hatch + forkReach + 1;
        click(&obstructed, Switch::CloseHatch);
        CHECK(obstructed.ground.shutter.open);
        obstructed = s;
        obstructed.bay.pallets[0].position.z = hatch + .5;
        click(&obstructed, Switch::CloseHatch);
        CHECK(obstructed.ground.shutter.open);
    }
    auto s = opening();
    atPanel(&s);
    click(&s, Switch::CloseHatch);
    run(&s, doorTime);
    CHECK(!s.ground.shutter.travel);
    CHECK(s.ground.parking);
    click(&s, Switch::OpenHatch);
    run(&s, doorTime);
    CHECK(s.ground.shutter.travel == doorTime);
    click(&s, Switch::BridgeRequest);
    CHECK(atBerth(s)); // An open hatch would vent the ship.
    click(&s, Switch::CloseHatch);
    run(&s, doorTime);
    s.ground.feet = {-.98,0,hatch+1.2};
    turnLock(&s,Switch::HatchLock);
    atPanel(&s);
    turnLock(&s,Switch::StairLock);
    auto blocked = s;
    blocked.bay.lifts[size_t(Depot::Central)].truck.position.z = bridgeThreshold + forkReach;
    CHECK(hatchClear(blocked.bay, Depot::Central) && prepare(blocked).dock.status == "BLOCKED");
    click(&blocked, Switch::BridgeRequest);
    CHECK(atBerth(blocked));
    blocked = s;
    blocked.bay.pallets[0].position.z = bridgeThreshold - 1;
    click(&blocked, Switch::BridgeRequest);
    CHECK(atBerth(blocked));
    click(&s, Switch::BridgeRequest);
    run(&s, bridgeOpen);
    CHECK(!atBerth(s) && !s.ground.bridges[0].stroke);
    click(&s, Switch::OpenHatch);
    CHECK(!s.ground.shutter.open);
    atSeat(&s);
    click(&s, Switch::Parking);
    run(&s, 60, vec_scale(forward, -1));
    CHECK(!s.ground.gear.speed); // On the buffers.
    run(&s, 160, forward);
    run(&s, 320, up);
    auto before = s.position;
    run(&s, 600);
    CHECK(!s.ground.parking && !s.ground.gear.speed && length(vec_sub(s.position, before)) < 1e-6);
    CHECK(s.cockpit.steering == Steering::Taxi);
    auto steer = update(s, {.mouseX = 150});
    CHECK(steer.ground.gear.steering > 0 && prepare(steer).stickX == 1);
    CHECK(update(steer, {.center = true}).ground.gear.steering == 0);
    CHECK(update(s, {.rotation = forward}).ground.gear.steering > 0);
    auto ahead = update(s, {.mouseY = -150});
    CHECK(ahead.ground.gear.speed > 0 && prepare(ahead).stickY == -1);
    CHECK(update(s, {.rotation = right}).ground.gear == ahead.ground.gear);
    CHECK(update(s, {.thrustAxes = forward}).ground.gear == ahead.ground.gear);
    CHECK(update(s, {.mouseY = 150}).ground.gear.speed < 0);
    CHECK(update(s, {.mouseY = -75}).ground.gear.speed < ahead.ground.gear.speed);
    run(&ahead, 150);
    ahead = update(ahead, {.center = true});
    CHECK(prepare(ahead).stickY == 0 && ahead.ground.gear.speed > 0);
    run(&ahead, 650);
    CHECK(!ahead.ground.gear.speed && ahead.fuelKg == s.fuelKg);
    for (auto mode : {Switch::Rcs, Switch::Gimbal}) {
        auto taxi = s;
        press(&taxi, mode);
        CHECK(!taxi.ground.engines && !taxi.ground.parking);
        taxi = update(taxi, {.mouseX = 150, .mouseY = -150});
        CHECK(!taxi.ground.gear.steering && taxi.nozzles == s.nozzles);
        taxi = update(taxi, {.thrustAxes = vec_add(forward, right)});
        CHECK(!taxi.ground.gear.steering && !taxi.ground.gear.speed);
    }
    run(&s, 300, forward);
    CHECK(!atBerth(s) && s.ground.gear.speed > 0 && s.fuelKg == openingShift().fuelKg);
    CHECK(!s.ground.shutter.open && !clampedCargo(s.ground) && !s.ground.stairDragMetres);
    click(&s, Switch::Parking);
    run(&s, 400, forward);
    CHECK(s.ground.parking && !s.ground.gear.speed);
}

static State board() {
    auto s = opening();
    CHECK(driving(s) && prepare(s).warehouseView && s.job == Job::Dispatch);
    CHECK(helpPage(prepare(s, View::Chase)).title == "WAREHOUSE / FORKLIFT");
    CHECK(helpPage(prepare(update(s,{.phone = PhoneAction::Toggle}))).title == "CT-4 / WORK PHONE");
    CHECK(!prepare(s).orderClosed && s.ship.massKg == freighter.referenceKg - palletKg);
    s = update(s,{.phone=PhoneAction::Toggle});
    s = update(s,{.phone=PhoneAction::Gigs});
    s = update(s,{.phone=PhoneAction::Toggle});
    run(&s,400,forward);
    CHECK(prepare(s).loadStatus == LoadStatus::Aligned);
    run(&s,70,{},-1);
    run(&s,1400,forward);
    run(&s,200,{},-1);
    run(&s,350,forward);
    run(&s,300,{},1);
    CHECK(s.bay.pallets[0].support == Support::Ship && s.ship.massKg == freighter.referenceKg);
    CHECK(!clampedCargo(s.ground) && !prepare(s).orderClosed);
    press(&s,Switch::PalletLever);
    CHECK(!clampedCargo(s.ground));
    run(&s,300,vec_scale(forward, -1));
    CHECK(driving(update(s,{.seat=true})));
    run(&s,360,up);
    run(&s,300,{},1);
    run(&s,130);
    CHECK(forksClear(s.bay.lifts[size_t(Depot::Central)]));
    auto truck = s.bay.lifts[size_t(Depot::Central)].truck;
    s = update(s,{.seat=true});
    CHECK(s.ground.place == Place::Foot && s.phone.page == PhonePage::Gigs);
    CHECK(helpPage(prepare(s)).title == "ON FOOT");
    CHECK(driving(update(s,{.seat=true})));
    for(int i=0;i<1000 && s.ground.feet.z > -5.64;++i) run(&s,1,forward);
    click(&s,Switch::CloseHatch);
    run(&s,doorTime);
    CHECK(!s.ground.shutter.travel && !clampedCargo(s.ground));
    press(&s,Switch::PalletLever);
    CHECK(!clampedCargo(s.ground));
    click(&s,Switch::OpenHatch);
    run(&s,doorTime);
    // Approach from the bridge. The lever is beyond reach at the outside controls.
    Vec aim = vec_sub(palletGrip(false), prepare(s).berthEye);
    CHECK(cockpitHit(prepare(s), aim.x * (360/.62) / -aim.z, 0) == Switch::None);
    run(&s, 18, right);
    run(&s, 67, forward);
    click(&s,Switch::PalletLever);
    run(&s,clampTicks);
    CHECK(clampedCargo(s.ground));
    click(&s,Switch::PalletLever);
    CHECK(!clampedCargo(s.ground));
    click(&s,Switch::PalletLever);
    click(&s,Switch::CloseHatch);
    run(&s,doorTime);
    turnLock(&s,Switch::HatchLock);
    CHECK(isLocked(s.ground.shutter));
    run(&s, 67, vec_scale(forward, -1));
    run(&s, 18, vec_scale(right, -1));
    CHECK(isLocked(s.ground.shutter) && clampedCargo(s.ground));
    click(&s,Switch::OpenStair);
    run(&s,doorTime/2);
    click(&s,Switch::CloseStair);
    run(&s,doorTime);
    CHECK(!s.ground.airstair.travel && isLocked(s.ground.shutter));
    click(&s,Switch::OpenStair);
    click(&s,Switch::OpenStair);
    run(&s,doorTime);
    CHECK(s.ground.airstair.travel == doorTime);
    auto blocked = s;
    blocked.ground.feet = {stairX,0,hatch+2};
    press(&blocked, Switch::CloseStair);
    CHECK(blocked.ground.airstair.open);
    auto spot = vec_sub(servicePanel, prepare(s).berthEye);
    CHECK(cockpitHit(prepare(s), spot.x * (360/.62) / -spot.z, 0) == Switch::None);
    run(&s,41,vec_scale(right, -1));
    run(&s,100,forward);
    CHECK(s.ground.feet.y > 0 && s.ground.feet.y < deck);
    run(&s,95,forward);
    // Both SHUT buttons remain within reach on entry.
    CHECK(s.cabLook == Look{});
    click(&s, Switch::CloseHatch);
    click(&s, Switch::CloseHatch);
    CHECK(!s.ground.shutter.open && s.ground.airstair.open);
    click(&s, Switch::CloseStair);
    run(&s, doorTime);
    CHECK(!s.ground.airstair.travel && !s.ground.shutter.travel);
    // A crew member approaching from the cockpit can use the same panel.
    auto leaving = s;
    leaving.ground.feet = {stairX,deck,hatch-2.9};
    leaving.cabLook.x = 180 * rad;
    click(&leaving, Switch::OpenStair);
    CHECK(leaving.ground.airstair.open);
    click(&s, Switch::OpenStair);
    run(&s, doorTime);
    CHECK(s.ground.airstair.travel == doorTime);
    click(&s, Switch::CloseStair);
    run(&s,doorTime);
    turnLock(&s,Switch::StairLock);
    s.cabLook = {};
    run(&s,300,forward);
    CHECK(!s.ground.airstair.travel);
    CHECK(s.ground.feet.y == deck);
    // Walk around the front of the load to the other aisle and back.
    auto inspection = s;
    run(&inspection,230,right);
    run(&inspection,355,vec_scale(forward, -1));
    CHECK(inspection.ground.feet.x > 2 && inspection.ground.feet.z > -9.2);
    CHECK(inspection.ground.feet.y == deck);
    run(&s,29,forward);
    run(&s,62,right);
    run(&s,43,forward);
    s = update(s,{.seat=true});
    CHECK(!inBay(s) && s.job == Job::Dispatch && s.phone.page == PhonePage::Gigs && s.bay.lifts[size_t(Depot::Central)].truck == truck);
    CHECK(s.fuelKg == openingShift().fuelKg && s.ground.parking);
    CHECK(s.computer.active == directRoute(Depot::NorthRidge) && prepare(s).hud.taxiDisplay);
    run(&s,seatTicks);
    auto visit = s;
    press(&visit,Switch::Cabin);
    press(&visit,Switch::Wipe);
    press(&visit,Switch::Glovebox);
    visit = update(visit,{.tintDelta=.74});
    visit = update(visit, {.taps = {{NavKey::Insert}, {NavKey::Choose, int(Fix::West)}, {NavKey::Execute}}});
    auto seated = prepare(visit);
    CHECK(helpPage(seated).title == "MF-10 / GROUND OPERATIONS");
    CHECK(helpPage(prepare(coldStart())).title == "MF-10 / ELECTRICAL POWER");
    auto stopped = dispatch();
    press(&stopped, Switch::Stop);
    CHECK(helpPage(prepare(stopped)).title == "MF-10 / ELECTRICAL POWER");
    CHECK(seated.computer.active.legs[0] == Fix::West && seated.hud.taxiDisplay);
    visit = update(visit,{.seat=true});
    CHECK(visit.ground.place == Place::Foot);
    run(&visit,seatTicks);
    auto standing = prepare(visit);
    CHECK(helpPage(standing).title == "ON FOOT");
    CHECK(standing.tint == .74 && standing.cabinLight == seated.cabinLight);
    CHECK(standing.cover > seated.cover && standing.blade != seated.blade);
    CHECK(standing.hud.fuelFraction == seated.hud.fuelFraction && !standing.phoneDocked);
    Vec offset = vec_sub(vec_add(visit.ground.feet, vec_scale(up, 1.65)), pilotEye);
    CHECK(length(vec_sub(vec_sub(standing.berthEye, pilotEye), offset)) < 1e-8);
    CHECK(length(vec_sub(rotate(cockpitRest, standing.cabinEye), offset)) < 1e-8);
    CHECK(length(vec_sub(vec_sub(standing.eye, seated.eye), rotate(visit.attitude, offset))) < 1e-8);
    CHECK(standing.terminal == terminalPoint(standing.eye, Depot::Central));
    CHECK(!tabletHit(standing, 0, 0));
    auto back = update(visit,{.seat=true});
    CHECK(back.ground.place == Place::Pilot && back.computer == seated.computer);
    return s;
}

static void checkOverheadKey(Rotation attitude, const Scene &cab, Vec local, Switch key) {
    Vec point = rotate(attitude, vec_sub(local, rotate(cockpitRest, cab.cabinEye)));
    double scale = focalLength * cockpitScale / dot(point, cab.viewForward);
    double x = scale * dot(point, cab.viewRight), y = -scale * dot(point, cab.viewUp);
    CHECK(std::abs(x) < 640 && std::abs(y) < 360);
    CHECK(pointerHit(cab, x, y).control == key);
}

static void depart() {
    auto s=board();
    // Plan the departure pad as the first stop while still in the berth.
    s = update(s, {.taps = {{NavKey::Insert}, {NavKey::Choose, int(Fix::Central)}, {NavKey::Execute}}});
    CHECK(s.computer.active.count == 2 && s.computer.active.legs[0] == Fix::Central);
    s=update(s,{.panY=-345});
    // Check both rows from the overhead preset using their actual control centres.
    auto cab = prepare(update(s,{.pilotView=PilotView::Overhead}));
    for (int i=0; i<6; ++i) {
        checkOverheadKey(s.attitude, cab, lightKey(i), lightKeys[i]);
        checkOverheadKey(s.attitude, cab, powerKey(i), powerKeys[i]);
    }
    auto loose = s;
    loose.ground.airstair = {true, doorTime};
    loose.ground.clamp = {};
    atPanel(&loose);
    click(&loose, Switch::BridgeRequest);
    atSeat(&loose);
    CHECK(atBerth(loose) && !clampedCargo(loose.ground));
    click(&loose, Switch::Parking);
    auto start = loose.position;
    run(&loose, 300, forward);
    CHECK(atBerth(loose) && loose.position == start && !loose.ground.gear.speed);
    press(&s,Switch::OpenStair);
    CHECK(!s.ground.airstair.open);
    click(&s,Switch::Engines);
    CHECK(!s.ground.engines);
    CHECK(prepare(s).dock == prepare(s, View::Chase).dock);
    CHECK(prepare(s).dock.gapKPa == 101 && prepare(s).dock.door == 1);
    CHECK(prepare(s).dock.status == "OPEN" && !prepare(s).lookingIntoBay);
    auto aft = s;
    aft.cabLook = {2.8, .1};
    CHECK(prepare(aft).lookingIntoBay);
    CHECK(helpPage(prepare(aft)).title == "MF-10 / GROUND OPERATIONS");
    auto unsecured = s;
    unsecured.ground.clamp = {};
    atPanel(&unsecured);
    click(&unsecured, Switch::BridgeRequest);
    CHECK(!clampedCargo(unsecured.ground) && prepare(unsecured).dock.status == "CLOSING");
    CHECK(bridgeClear(s.bay, Depot::Central));
    atPanel(&s);
    click(&s,Switch::BridgeRequest);
    CHECK(!s.ground.bridges[0].connecting);
    run(&s,bridgeOpen-sealEqualized-1);
    CHECK(!prepare(s).dock.door && prepare(s).dock.gapKPa == 101);
    click(&s,Switch::OpenHatch);
    CHECK(!s.ground.shutter.open);
    run(&s,(sealEqualized-clamped)/2-1);
    CHECK(prepare(s).dock.status == "RELEASE" && !prepare(s).dock.door);
    CHECK(prepare(s).dock.gapKPa == 50.5 && prepare(s).dock.clamps == 1);
    run(&s,(sealEqualized-clamped)/2);
    CHECK(!prepare(s).dock.gapKPa && prepare(s).dock.clamps == 1);
    run(&s,clamped-extended);
    CHECK(!prepare(s).dock.clamps && prepare(s).dock.extension == 1);
    run(&s,extended);
    CHECK(!prepare(s).dock.extension && prepare(s).dock.approach.contact);
    CHECK(prepare(s).dock.status == "STOWED");
    atSeat(&s);
    click(&s,Switch::Parking);
    run(&s,1400,forward);
    CHECK(s.computer.active.count == 2);
    run(&s,720,up);
    CHECK(onFlightPad(s) && s.fuelKg==openingShift().fuelKg && !s.ground.gear.speed);
    CHECK(s.computer.active.count == 1 && s.computer.active.legs[0] == Fix::Ridge);
    click(&s,Switch::Parking);
    click(&s,Switch::Engines);
    CHECK(s.ground.engines && s.cockpit.steering == Steering::Taxi);
    CHECK(!prepare(s).hud.taxiDisplay && prepare(s).hud.director->fix == Fix::Ridge);
    CHECK(!s.ground.stairDragMetres);
    // Visit the lift and change tools without changing the job or restarting.
    auto lift = update(s, {.serviceBay=true});
    CHECK(helpPage(prepare(lift)).right.heading == "WASH LANCE");
    lift = update(lift, {.seat=true});
    CHECK(helpPage(prepare(lift, View::Chase)).right.heading == "PARTS AND TOOLS");
    s = update(lift, {.serviceBay=true});
    CHECK(helpPage(prepare(s)).title == "MF-10 / TAXI");
    press(&s, Switch::Rcs);
    CHECK(helpPage(prepare(s)).title == "MF-10 / RCS");
    s=update(s,{.wheel=3});
    run(&s,480,up);
    CHECK(s.phase==Phase::Flying && s.fuelKg<openingShift().fuelKg);
    CHECK(s.cockpit.steering == Steering::Rcs);
    CHECK(update(s, {.mouseX = 150}).rate.z < 0);
    CHECK(update(s,{.restart=true}).ground==newGame().ground);
}

static Vec approachPosition(Rotation frame, double x, double z, double height = 0) {
    return rotate(frame, {x, moon.radius + eyeHeight + height, z});
}

static void surfaceInstruments() {
    auto s = receiving();
    CHECK(prepare(s).freightCamera == FreightCamera::Rear);
    CHECK(!freightMonitorVisible(prepare(s),1280,720));
    s.cabLook = {-1.32,.11,2.6};
    CHECK(freightMonitorVisible(prepare(s),1280,720));
    CHECK(!freightMonitorVisible(prepare(s,View::Chase),1280,720));
    CHECK(!freightMonitorVisible(prepare(opening()),1280,720));
    auto phone = s.phone;
    click(&s,Switch::HoldCamera);
    CHECK(prepare(s).freightCamera == FreightCamera::Hold);
    click(&s,Switch::DockCamera);
    CHECK(prepare(s).freightCamera == FreightCamera::Dock);
    click(&s,Switch::RearCamera);
    press(&s,Switch::BridgeRequest);
    CHECK(atBerth(s)); // The flight deck has no ground release.
    atPanel(&s);
    CHECK(aisleMonitorVisible(prepare(s),1280,720));
    click(&s,Switch::RearCamera);
    CHECK(s.ground.aisleCamera == FreightCamera::Rear);
    click(&s,Switch::DockCamera);
    CHECK(s.ground.aisleCamera == FreightCamera::Dock);
    click(&s,Switch::HoldCamera);
    CHECK(s.ground.aisleCamera == FreightCamera::Hold);
    click(&s,Switch::OpenHatch);
    CHECK(!s.ground.shutter.open && isLocked(s.ground.shutter));
    CHECK(prepare(s).freightCamera == FreightCamera::Rear && s.phone == phone);
    CHECK(prepare(orbitalStart()).hud.surface == SurfacePage::Navigation);
    CHECK(prepare(State{}).hud.surface == SurfacePage::Navigation);

    for (Depot site : {Depot::Central,Depot::NorthRidge}) {
        State flight = dispatch();
        flight.phase = Phase::Flying;
        auto frame = terminalFrame(site);
        flight.attitude = frame;
        flight.computer.active = directRoute(site);
        flight.computer.draft = directRoute(site == Depot::Central ? Depot::NorthRidge : Depot::Central);
        flight.position = approachPosition(frame, -10,100,50);
        flight.velocity = rotate(frame, {2,-1,-3});
        auto panel = prepare(flight).hud;
        CHECK(panel.surface == SurfacePage::Landing && panel.padRight > 9 && panel.padAhead > 99);
        CHECK(panel.driftRight > 1.9 && panel.driftAhead > 2.9 && panel.climb < -.9);
        flight.position = approachPosition(frame, 0,162,20);
        CHECK(prepare(flight).hud.surface == SurfacePage::Navigation);
        flight.position = approachPosition(frame, 0,0,91);
        CHECK(prepare(flight).hud.surface == SurfacePage::Navigation);
        flight.position = approachPosition(frame, 0,0,.001);
        flight.computer.active.legs[0] = Fix::East;
        CHECK(prepare(flight).hud.surface == SurfacePage::Navigation);
        flight.computer.active = directRoute(site);
        flight.velocity = rotate(frame, vec_scale(up, -1));
        flight = update(flight,{});
        CHECK(!flight.computer.active.count && prepare(flight).hud.surface == SurfacePage::Lane);

        flight.computer.active = *flight.computer.draft;
        flight.ground.engines = false;
        flight.position = approachPosition(frame, -1,30,0);
        auto lane = prepare(flight);
        CHECK(lane.depot == site && lane.hud.surface == SurfacePage::Lane);
        CHECK(lane.hud.gearPoint.x < -.99 && lane.dock.approach.offset < -.99);
        flight.position = approachPosition(frame, .22,dockStop-tailArm-2,0);
        flight.ground.gear.speed = .7; // Pulling forward to correct alignment.
        auto close = prepare(flight);
        CHECK(close.hud.surface == SurfacePage::Coupling && !close.dock.approach.contact);
        CHECK(std::abs(close.dock.approach.gap-2)<.001 && close.dock.approach.offset>.21);
        flight.attitude = compose(frame, turn(vec_scale(up, (-7*rad))));
        auto turned = prepare(flight).dock.approach;
        CHECK(turned.yaw > angleTolerance && turned.offset < 0);
    }
}

static void taxiLighting() {
    auto parked = receiving();
    CHECK(!prepare(parked).hud.engines.parkingWarning);
    for (auto direction : {forward,vec_scale(forward,-1.)}) {
        auto trying = update(parked,{.thrustAxes=direction});
        CHECK(prepare(trying).hud.engines.parkingWarning && !trying.ground.gear.speed);
        CHECK(!prepare(update(trying,{})).hud.engines.parkingWarning);
    }
    CHECK(!prepare(update(parked,{.thrustAxes=right})).hud.engines.parkingWarning);
    CHECK(prepare(update(parked,{.mouseY=-80})).hud.engines.parkingWarning);
    parked.ground.parking = false;
    CHECK(!prepare(update(parked,{.thrustAxes=forward})).hud.engines.parkingWarning);
    for (auto site : {Depot::Central,Depot::NorthRidge}) {
        auto frame = terminalFrame(site);
        CHECK(!hitsDepot(approachPosition(frame, 0, 65), approachPosition(frame, 0, 25), moon));
        for (int side : {-1,1}) for (int row = -1; row <= 1; ++row) {
            double z = lampStation(side,row);
            CHECK(hitsDepot(approachPosition(frame, side * taxiHalfWidth, z - 4),
                            approachPosition(frame, side * taxiHalfWidth, z + 4), moon));
            CHECK(hitsDepot(approachPosition(frame, side * taxiLamp.x, z, 12),
                            approachPosition(frame, side * taxiLamp.x, z, 6), moon));
        }
    }
}

static Vec dockingPosition(Rotation frame, Rotation attitude, double x, double gap) {
    return vec_add(approachPosition(frame, x, dockStop - gap), vec_scale(rotate(attitude, forward), tailArm));
}

static void automaticLink() {
    for (Depot site : {Depot::Central, Depot::NorthRidge}) {
        auto s = receiving();
        auto frame = terminalFrame(site);
        s.ground.bridges[size_t(Depot::NorthRidge)] = {};
        const double yaw = (site == Depot::Central ? 1 : -1) * 5.9 * rad;
        s.attitude = compose(frame, turn(vec_scale(up, -yaw)));
        atPanel(&s);
        s.position = dockingPosition(frame, s.attitude, .61,.72);
        CHECK(!prepare(s).dock.approach.contact && prepare(s).dock.banner == "NO LINK");
        click(&s,Switch::BridgeRequest);
        click(&s,Switch::OpenStair);
        CHECK(!s.ground.airstair.open && !s.ground.bridges[size_t(site)].stroke);
        s.position = dockingPosition(frame, s.attitude, .59,.76);
        CHECK(!approach(s).contact);
        s.position = dockingPosition(frame, s.attitude, .59,.72);
        run(&s,2);
        const auto a = approach(s);
        CHECK(a.contact && prepare(s).dock.status == "STOWED");
        CHECK(prepare(s).dock.banner == "DOCK RDY" && prepare(s).dock.monitor == "DOCK RDY");
        auto armed = s;
        armed.ground.engines = true;
        armed.cockpit.steering = Steering::Rcs;
        armed.computer.active = directRoute(site == Depot::Central ? Depot::NorthRidge : Depot::Central);
        CHECK(prepare(armed).hud.surface == SurfacePage::Coupling);
        CHECK(prepare(armed).dock.monitor == "THRUST ARMED");
        click(&armed,Switch::BridgeRequest);
        CHECK(!armed.ground.bridges[size_t(site)].stroke);
        auto brakeOff = s;
        brakeOff.ground.parking = false;
        CHECK(prepare(brakeOff).dock.banner == "DOCK RDY" && prepare(brakeOff).dock.monitor == "PARK OFF");
        click(&brakeOff,Switch::BridgeRequest);
        CHECK(!brakeOff.ground.bridges[size_t(site)].stroke);
        brakeOff.ground.gear.speed = -.1;
        CHECK(prepare(brakeOff).dock.monitor == "ROLLING" && prepare(brakeOff).dock.banner == "DOCK RDY");
        CHECK(!atBerth(s) && !prepare(s).showWarehouse);
        click(&s,Switch::OpenStair);
        click(&s,Switch::OpenHatch);
        CHECK(!s.ground.airstair.open && !s.ground.shutter.open);
        CHECK(!s.ground.bridges[size_t(site)].stroke);

        const auto parked = s.position;
        click(&s,Switch::BridgeRequest);
        auto &bridge = s.ground.bridges[size_t(site)];
        CHECK(bridge.connecting && std::abs(bridge.offset-a.offset) < 1e-6 &&
              std::abs(bridge.yaw-a.yaw) < 1e-12 && std::abs(bridge.gap-a.gap) < 1e-6);
        run(&s,sealEqualized-1);
        CHECK(prepare(s).dock.gapKPa == 101 && !atBerth(s));
        click(&s,Switch::OpenStair);
        run(&s,bridgeOpen-sealEqualized-1);
        CHECK(!s.ground.airstair.open && atBerth(s) && prepare(s).showWarehouse);
        CHECK(prepare(s).dock.banner == "DOCKED");
        CHECK(length(vec_sub(s.position, parked)) < 1e-6 && std::abs(approach(s).yaw-yaw) < 1e-12);
        auto release = s;
        Controls both{};
        both.clicks.set(size_t(Switch::BridgeRequest));
        both.clicks.set(size_t(Switch::OpenStair));
        release = update(release,both);
        CHECK(!release.ground.airstair.open && !release.ground.bridges[size_t(site)].connecting);
        turnLock(&s,Switch::StairLock);
        click(&s,Switch::OpenStair);
        run(&s,doorTime);
        CHECK(s.ground.airstair.travel == doorTime);
        click(&s,Switch::BridgeRequest);
        CHECK(atBerth(s));
        click(&s,Switch::CloseStair);
        run(&s,doorTime);
        turnLock(&s,Switch::StairLock);
        click(&s,Switch::BridgeRequest);
        run(&s,bridgeOpen);
        CHECK(!atBerth(s) && approach(s).contact);
        s.position = dockingPosition(frame, s.attitude, .59,.78);
        CHECK(!approach(s).contact);
    }
}

static void receivingBay() {
    State s = dispatch();
    s.position = vec_scale(padNormal(Depot::NorthRidge), (moon.radius + eyeHeight));
    // A safe, nose-high touchdown must not leave the sill permanently
    // below the connector once all four wheels carry the ship.
    s.attitude = compose(terminalFrame(Depot::NorthRidge), turn(vec_scale(right, (4*rad))));
    s.job = Job::Arrived;
    press(&s, Switch::Engines);
    press(&s, Switch::Parking);
    press(&s, Switch::Taxi);
    press(&s, Switch::BridgeRequest);
    CHECK(!s.ground.bridges[1].stroke);
    press(&s,Switch::Parking);
    run(&s,2000,vec_scale(forward, -1));
    CHECK(tilt(s) < .05*rad);
    CHECK(!s.ground.gear.speed && prepare(s).depot == Depot::NorthRidge && approach(s).contact);
    CHECK(prepare(s).hud.surface == SurfacePage::Coupling);
    press(&s,Switch::BridgeRequest);
    CHECK(!s.ground.bridges[1].stroke); // PARK off.
    press(&s,Switch::Parking);
    for (int i=0; i<5; ++i) {
        auto miss = s;
        if (i==0) miss.position = vec_add(miss.position, rotate(terminalFrame(Depot::NorthRidge), right));
        if (i==1) miss.position = vec_add(miss.position, rotate(terminalFrame(Depot::NorthRidge), forward));
        if (i==2) miss.attitude = compose(miss.attitude, turn(vec_scale(up, (angleTolerance+.01))));
        if (i==3) miss.ship.type.port.width += .2;
        if (i==4) miss.position = vec_add(miss.position, vec_scale(padNormal(Depot::NorthRidge), .20));
        atPanel(&miss);
        CHECK(!approach(miss).contact);
        press(&miss, Switch::BridgeRequest);
        CHECK(!miss.ground.bridges[1].stroke);
    }
    auto position = s.position;
    s = update(s,{.seat=true});
    CHECK(s.ground.place == Place::Foot);
    run(&s,seatTicks);
    atPanel(&s);
    click(&s,Switch::BridgeRequest);
    run(&s,extended/2-1);
    CHECK(prepare(s).dock.extension == .5 && !prepare(s).dock.clamps);
    auto abort = s;
    atSeat(&abort);
    press(&abort,Switch::Parking);
    run(&abort,extended,forward);
    CHECK(!abort.ground.bridges[1].stroke && !atBerth(abort));
    run(&s,clamped-extended/2);
    CHECK(prepare(s).dock.clamps == 1 && !prepare(s).dock.gapKPa);
    run(&s,(sealEqualized-clamped)/2);
    auto seal = prepare(s).dock;
    CHECK(seal.status == "CLAMP" && seal.clamps == 1 && seal.gapKPa == 50.5 && !seal.door);
    run(&s,(sealEqualized-clamped)/2);
    CHECK(prepare(s).dock.gapKPa == 101 && !prepare(s).dock.door);
    run(&s,bridgeOpen-sealEqualized);
    CHECK(atBerth(s) && !s.ground.bridges[0].stroke && s.job == Job::Arrived);
    CHECK(length(vec_sub(s.position, position))<1.e-6);
    press(&s,Switch::OpenHatch);
    CHECK(!s.ground.shutter.open && isLocked(s.ground.shutter));
    press(&s,Switch::CloseHatch);
    CHECK(!s.ground.shutter.travel);
    press(&s,Switch::BridgeRequest);
    run(&s,bridgeOpen);
    CHECK(!s.ground.bridges[1].stroke);
}

static void touchdown() {
    auto s = dispatch();
    s.phase=Phase::Flying;
    s.position.y+=.003;
    s.velocity=vec_sub(rotate(s.attitude, vec_scale(forward, 5)), up);
    auto landed=update(s,{});
    CHECK(landed.phase==Phase::Parked && landed.ground.gear.speed>4.9);
    auto rolling = update(landed,{.seat=true});
    CHECK(rolling.ground.place == Place::Foot && !rolling.ground.parking);
    run(&rolling,59,right);
    run(&landed,60);
    CHECK(rolling.position == landed.position && rolling.velocity == landed.velocity);
    CHECK(rolling.ground.gear == landed.ground.gear);
    CHECK(length(vec_sub(landed.position, s.position))>2);
    s.velocity=vec_sub(rotate(s.attitude, vec_scale(right, 5)), up);
    CHECK(update(s,{}).phase==Phase::Crashed);

    auto empty = opening();
    empty.ground.place = Place::Pilot;
    empty.position = vec_scale(up, (moon.radius + eyeHeight));
    press(&empty, Switch::Engines);
    CHECK(empty.ground.engines && empty.ground.shutter.open);
    empty.position = vec_scale(padNormal(Depot::NorthRidge), (moon.radius + eyeHeight + .003));
    empty.attitude = terminalFrame(Depot::NorthRidge);
    empty.phase = Phase::Flying;
    empty.velocity = vec_scale(padNormal(Depot::NorthRidge), -1);
    auto arrived = update(empty, {});
    CHECK(arrived.phase == Phase::Parked && arrived.job == Job::Dispatch);
    CHECK(!prepare(arrived).orderClosed);
    empty.bay.pallets[0].support = Support::Ship;
    CHECK(update(empty, {}).job == Job::Arrived);
}

static void aisleSightlines() {
    auto s = opening();
    s.ground.place = Place::Foot;
    for (double side : {-1., 1.}) {
        s.cabLook = {};
        s.ground.feet = {side * 2.15, deck, hatch - 2.8};
        CHECK(!prepare(s).bayWithCockpit);
        // A step toward the outer wall reveals the edge of the doorway.
        s.ground.feet.x = side * 2.45;
        CHECK(prepare(s).bayWithCockpit);
        s.ground.feet.z = hatch - 5.8;
        CHECK(prepare(s).bayWithCockpit);
        s.cabLook.x = 180 * rad;
        CHECK(!prepare(s).bayWithCockpit);
        // In the doorway itself an aft glance can still see the seat.
        s.ground.feet = {side, deck, doorwayZ - .1};
        CHECK(prepare(s).bayWithCockpit);
    }
}

static void playerMotion() {
    for (State start : {opening(), receiving()}) {
        bool lift = driving(start);
        const auto before = prepare(start);
        auto walk = update(start,{.seat=true});
        auto eye = [](const Scene &v) { return v.warehouseView ? v.berthEye : v.eye; };
        const Vec seated = lift ? before.berthEye : pilotEye;
        CHECK(length(vec_sub(eye(prepare(walk)), seated)) < .001);
        run(&walk,seatTicks / 2);
        auto middle = prepare(walk);
        if (!lift) CHECK(middle.player.seatYaw > .8 && middle.player.harness == 0);
        CHECK(middle.bayWithCockpit == !lift);
        CHECK(middle == prepare(walk));
        CHECK(length(vec_sub(middle.berthEye, seated)) > .15);
        CHECK(length(vec_sub(vec_sub(middle.berthEye, walk.ground.feet), vec_scale(up, 1.65))) > .15);
        auto reverse = update(walk,{.seat=true});
        CHECK(length(vec_sub(prepare(reverse).berthEye, middle.berthEye)) < .06);
        CHECK(prepare(reverse).player.seatYaw == middle.player.seatYaw);
        run(&reverse,seatTicks);
        CHECK(!reverse.player.move.remaining);
        CHECK(prepare(reverse).player.seatYaw == before.player.seatYaw);
        CHECK(length(vec_sub(prepare(reverse).player.hips, before.player.hips)) < .001);
        run(&walk,seatTicks);
        auto onFoot = prepare(walk);
        CHECK(onFoot.player.seatYaw == middle.player.seatYaw);
        CHECK(onFoot.liftCameras && !onFoot.phoneDocked);
        CHECK(onFoot.bayWithCockpit == !lift);
        CHECK(length(vec_sub(vec_sub(onFoot.berthEye, walk.ground.feet), vec_scale(up, 1.65))) < .001);
        CHECK(onFoot.player.left.ankle.y < -1.55 && before.player.left.ankle.y > -1.2);
        auto back = update(walk,{.seat=true});
        CHECK(prepare(back).player.seatYaw == onFoot.player.seatYaw);
        for (int i = 0; i < seatTicks; ++i) {
            double yaw = prepare(back).player.seatYaw;
            back = update(back,{});
            double next = prepare(back).player.seatYaw;
            CHECK(next <= yaw && yaw - next < .05);
        }
        CHECK(prepare(back).player.seatYaw == before.player.seatYaw);
        if (!lift) CHECK(prepare(back).player.seatYaw == 0);
        CHECK(back.ground.place == start.ground.place);
        CHECK(length(vec_sub(prepare(back).eye, before.eye)) < .001);
        if (lift) {
            auto chase = prepare(start, View::Chase);
            CHECK(length(vec_sub(vec_sub(vec_add(chase.eye, chase.player.hips), before.eye), before.player.hips)) < .001);
            run(&walk,18,forward);
            auto step = prepare(walk).player;
            CHECK(std::abs(step.left.ankle.z - step.right.ankle.z) > .25);
            run(&walk,80);
            CHECK(length(vec_sub(prepare(walk).player.left.ankle, onFoot.player.left.ankle)) < .001);
        }
    }
    auto s = dispatch();
    auto rest = prepare(s).player;
    s = update(s,{.phone=PhoneAction::Toggle});
    run(&s,phoneTicks / 2);
    auto mid = prepare(s).player;
    CHECK(mid.phoneRaise > .4 && mid.phoneRaise < .6);
    run(&s,phoneTicks);
    auto held = prepare(s).player;
    CHECK(held.phoneRaise == 1 && held.left.hand.y > mid.left.hand.y);
    CHECK(held.right.hand == rest.right.hand);
    s = update(s,{.phone=PhoneAction::Toggle});
    run(&s,phoneTicks);
    CHECK(prepare(s).phoneDocked && prepare(s).player == rest);
    CHECK(std::abs(rest.right.elbow.y - .077 - armPadTop) < .001);
    CHECK(length(vec_sub(rest.right.hand, stickPivot)) < .11);
    CHECK(length(vec_sub(rest.right.elbow, rest.right.shoulder)) < .33);
    CHECK(length(vec_sub(rest.right.hand, rest.right.elbow)) < .33);
    for (double x : {-1., 0., 1.}) {
        for (double y : {-1., 0., 1.}) {
            auto moving = s;
            moving.stickX = x;
            moving.stickY = y;
            auto arm = prepare(moving).player.right;
            CHECK(std::abs(arm.elbow.y - .077 - armPadTop) < .001);
            CHECK(std::abs(arm.elbow.z - rest.right.elbow.z) < .04);
            CHECK(length(vec_sub(arm.hand, arm.elbow)) < .33);
            // The sleeve and glove must clear the sightline to every label.
            for (int row : {-1, 0, 1}) {
                Vec ray = unit(vec_add(vec_add(selectorCentre, vec_scale(selectorUp, (row * selectorPitch))), vec_scale(right, .02)));
                // Find the closest point on the finite sleeve in the plane normal to the ray.
                Vec elbow = cross(ray, arm.elbow);
                Vec sleeve = vec_sub(cross(ray, arm.hand), elbow);
                double t = std::clamp(-dot(elbow, sleeve) / dot(sleeve, sleeve), 0., 1.);
                CHECK(length(vec_add(elbow, vec_scale(sleeve, t))) > .066);
            }
        }
    }
    s = update(s,{.mouseX=90});
    CHECK(prepare(s).player.right.hand.x > rest.right.hand.x + .01);
    s = update(s,{.center=true});
    run(&s,60);
    CHECK(prepare(s).player.right.hand == rest.right.hand);
}

static void flightDeckRun() {
    std::string name{};
    appendName(&name,"  rae   chen-9!?");
    CHECK(name=="RAE CHEN-9");
    appendName(&name," 123456789");
    CHECK(name.size()==nameLength);
    OperatorId id{name,3};
    auto s = menuStart(0,id);
    auto view = prepare(s);
    CHECK(s.phone.licence.holder == id && !s.phone.held && !view.phoneDocked);
    CHECK(s.phone.verified && s.phone.pickedUp && !view.orderClosed);
    CHECK(s.phone.page == PhonePage::Job && gigList(s.phone).count == 1);
    CHECK(s.ground.place == Place::Foot && view.player.seatYaw == emptySeatYaw);
    CHECK(view.actionHint.empty() && update(s,{.seat=true}).ground.place == Place::Foot);
    CHECK(!view.hudActive && !view.showWarehouse && view.bayWithCockpit);
    CHECK(onFlightPad(s) && !atBerth(s) && !s.ground.bridges[0].stroke);
    CHECK(s.ground.parking && s.ground.engines && !s.throttle && !s.actualThrottle);
    CHECK(isLocked(s.ground.airstair) && isLocked(s.ground.shutter));
    CHECK(s.bay.pools[size_t(Depot::Central)].spare && onDeck(s.bay) && clampedCargo(s.ground));
    CHECK(s.computer.active == directRoute(Depot::NorthRidge));
    run(&s,57,forward);
    CHECK(prepare(s).actionHint=="SIT IN PILOT SEAT");
    s = update(s,{.seat=true});
    run(&s,seatTicks+combinerTicks/2);
    view = prepare(s);
    CHECK(view.phoneDocked && view.hudActive && view.lensTravel>0 && view.lensTravel<1);
    CHECK(view.actionHint=="LEAVE PILOT SEAT" && view.player.seatYaw == 0);
    run(&s,combinerTicks);
    view = prepare(s);
    CHECK(view.lensTravel == 1 && view.corridor.count == 4);
    CHECK(length(vec_sub(view.hudRight,right)) < 1e-9);
    // The hinge stays on the chair. A shift in eye position moves the
    // projected image on the glass but leaves each gate over the same ground.
    auto leaning = s;
    leaning.rider.lean.z = -2.4 * rad;
    leaning.rider.compression = -.032;
    auto shifted = prepare(leaning);
    CHECK(shifted.hudHinge == view.hudHinge && shifted.hudRight == view.hudRight);
    CHECK(length(vec_sub(shifted.cabinEye,view.cabinEye)) > .03);
    CHECK(length(vec_sub(vec_add(shifted.eye,shifted.corridor.gates[0]),
                         vec_add(view.eye,view.corridor.gates[0]))) < 1e-7);
    auto leaving = update(s,{.seat=true});
    run(&leaving,combinerTicks/2);
    CHECK(prepare(leaving).lensTravel > 0 && prepare(leaving).lensTravel < 1);
    run(&leaving,seatTicks);
    auto empty = prepare(leaving);
    CHECK(!empty.hudActive && !empty.lensTravel && empty.player.seatYaw == emptySeatYaw);
    CHECK(length(vec_sub(empty.hudHinge,view.hudHinge)) > .3);
    CHECK(length(vec_sub(empty.hudRight,rotate(turn(vec_scale(up,emptySeatYaw)),Vec{0,0,1}))) < 1e-9);
    CHECK(!prepare(s,View::Chase).hudActive && !prepare(s,View::Chase).corridor.count);
    auto off = update(s,{.taps={{NavKey::Combiner}}});
    CHECK(!prepare(off).hudActive && !prepare(off).corridor.count);
    auto reset = update(off,{.reset=true});
    CHECK(reset.ground == newGame().ground && reset.cabLook == newGame().cabLook);
    CHECK(reset.phone.licence.holder == id && reset.cockpit.hudSelected && !reset.phone.held);
    CHECK(update(off,{.restart=true}).phone.licence.holder == id);
    auto taxi = s;
    press(&taxi,Switch::Engines);
    press(&taxi,Switch::Taxi);
    CHECK(prepare(taxi).corridor.taxi == TaxiGuide::ToPad && !prepare(taxi).corridor.count);
    CHECK(prepare(taxi,View::Chase).corridor.taxi == TaxiGuide::None);
    s.phase = Phase::Crashed;
    CHECK(prepare(s).actionHint.empty());
    run(&s,360);
    CHECK(s.ground.feet == staffEntrance && s.phone.licence.flightRevoked);
    CHECK(s.phone.licence.holder == id && !s.phone.verified && !s.ground.engines);

    auto lift = opening();
    CHECK(prepare(lift).actionHint == "EXIT FORKLIFT");
    auto foot = update(lift,{.seat=true});
    CHECK(prepare(foot).actionHint == "ENTER FORKLIFT");
    CHECK(prepare(update(foot,{.phone=PhoneAction::Toggle})).actionHint.empty());
    lift.bay.lifts[0].truck.speed = .3;
    CHECK(prepare(lift).actionHint.empty() && driving(update(lift,{.seat=true})));
    auto wash = washStart();
    CHECK(prepare(wash).actionHint == "STOW LANCE");
    CHECK(prepare(update(wash,{.seat=true})).actionHint == "TAKE LANCE");
}

static void staffEntranceRun() {
    State s = menuStart(1);
    auto view = prepare(s);
    CHECK(s.ground.place == Place::Foot && s.ground.feet == staffEntrance);
    CHECK(s.phone.held && view.player.phoneRaise == 1 && !view.phoneDocked);
    CHECK(s.phone.app == App::Home && s.phone.startup == 0);
    CHECK(phoneHit(75,272,s.phone)==PhoneAction::None);
    auto skip = update(s,{.phone=PhoneAction::Toggle});
    run(&skip,startupTicks);
    CHECK(!skip.phone.held && skip.phone.app == App::Home);
    run(&s,bootTicks);
    CHECK(phoneHit(75,272,s.phone)==PhoneAction::Wms);
    auto manual = update(s,{.phone=PhoneAction::Wallet});
    run(&manual,startupTicks);
    CHECK(manual.phone.app == App::Wallet);
    run(&s,wmsTapTick-bootTicks-1);
    CHECK(s.phone.app == App::Home);
    run(&s,1);
    CHECK(s.phone.app == App::Wms && s.phone.page == PhonePage::Gigs);
    CHECK(gigList(s.phone).count == 1 && phoneHit(100,310,s.phone) == PhoneAction::None);
    run(&s,startupTicks-wmsTapTick);
    CHECK(s.phone==warehouseStart().phone && opening().phone.startup==startupTicks);
    s = warehouseStart();
    CHECK(s.phone.order == s.content.order && view.pickupBin == pumpRack);
    CHECK(view.parkedLift && s.bay.pallets[0].support == Support::Rack);
    CHECK(driving(scenarios[2].start()) && liftEnabled(scenarios[2].start()));
    for (auto phase : {Phase::Parked, Phase::Flying, Phase::Crashed}) {
        auto later = s;
        later.ground.place = Place::Pilot;
        later.ground.engines = true;
        later.phone.held = false;
        later.phase = phase;
        later.job = phase == Phase::Parked ? Job::Arrived : Job::Dispatch;
        later.phone.balance = 123;
        later.bay.pools[size_t(Depot::Central)].spare.reset();
        auto reset = update(later,{.reset=true});
        CHECK(reset.ground == s.ground && reset.bay == s.bay && reset.phone == s.phone);
        if (phase == Phase::Crashed) {
            later.tick = later.impactTick + 360;
            auto rescue = update(later,{});
            CHECK(rescue.ground == s.ground && rescue.phone.licence.flightRevoked);
            CHECK(update(rescue,{.reset=true}).phone.licence.flightRevoked);
        }
    }
    auto order = s.phone.order;
    auto scan = update(s,{.phone=PhoneAction::ResumeDispatch});
    scan.ground.feet = {5.6,0,pumpRack.z};
    scan.cabLook = {90*rad,-.83};
    scan = update(scan,{.phone=PhoneAction::Scanner});
    scan = update(scan,{.phone=PhoneAction::Read});
    CHECK(scan.phone.verified && scan.phone.scanCode==order->waybill);

    s = update(s,{.phone=PhoneAction::Toggle});
    run(&s,190,forward);
    s = update(s,{.seat=true});
    run(&s,seatTicks);
    CHECK(driving(s) && liftEnabled(s) && s.bay.lifts[size_t(Depot::Central)].number==7);
    // Turn across the aisle in three slow pulls. Coasting gives the tyres
    // enough lateral grip to steer under lunar gravity.
    run(&s,285,forward);
    run(&s,320,up);
    run(&s,60,right);
    for (int ticks : {97,97,98}) {
        run(&s,ticks,vec_add(forward, right));
        run(&s,240,right);
    }
    auto tooLow = s;
    run(&tooLow,354,forward);
    run(&tooLow,500,{},-1);
    CHECK(tooLow.bay.lifts[size_t(Depot::Central)].lift == shelfBottom && !carrying(tooLow.bay,Depot::Central));
    run(&s,348,{},-1);
    run(&s,80);
    run(&s,354,forward);
    run(&s,350,up);
    CHECK(loadStatus(s.bay,Depot::Central)==LoadStatus::Aligned);
    run(&s,45,{},-1);
    run(&s,120);
    CHECK(carrying(s.bay,Depot::Central));
    auto replace = s;
    run(&replace,120,{},1);
    CHECK(replace.bay.pallets[0].support==Support::Rack);
    CHECK(replace.bay.pallets[0].position.y==pumpRack.y);

    // Back clear of the upper beam and lower the load before the tight turn.
    run(&s,478,vec_scale(forward, -1));
    run(&s,180,up);
    run(&s,272,right,1);
    for (int i=0; i<5; ++i) {
        run(&s,115,vec_sub(right, forward));
        run(&s,310,right);
    }
    run(&s,60);
    run(&s,1600,forward);
    run(&s,145,{},-1);
    run(&s,100);
    run(&s,400,forward);
    run(&s,220,{},1);
    CHECK(s.bay.pallets[0].support==Support::Ship && s.ship.massKg==freighter.referenceKg);
    CHECK(s.phone.order==order && !s.phone.verified && !clampedCargo(s.ground));
    CHECK(s.bay.pools[size_t(Depot::Central)].spare->charge>.42 && s.bay.lifts[size_t(Depot::Central)].charge<.86);
}

static void useCharger(State *s, Switch control, Vec point, double offset) {
    s->ground.feet = {point.x, 0, point.z + offset};
    s->cabLook = {offset > 0 ? 0. : 180 * rad, std::atan((1.65 - point.y) / std::abs(offset))};
    CHECK(pointerHit(prepare(*s), 0, 0).control == control);
    press(s, control);
}

static void crateLock() {
    // The 59 cm miss in the old entrance drive would cut through a jamb.
    auto miss = opening();
    auto &truck = miss.bay.lifts[size_t(Depot::Central)];
    truck.truck.position = {.59,0,hatch+3.9};
    truck.lift = deck+slot+.15;
    miss.bay.pallets[0] = {{.59,deck+.15,hatch+1.8},0,Support::Forks};
    run(&miss,440,forward);
    CHECK(miss.bay.pallets[0].position.z >= hatch+.73 && !onDeck(miss.bay));
    CHECK(!truck.truck.speed);
    State s = opening();
    s.ground.place = Place::Foot;
    s.ground.feet = {-.96,0,hatch+1.05};
    auto &load = s.bay.pallets[0];
    load = {{-.19,deck,hatch-.815},.06,Support::Ship};
    auto start = load;
    press(&s,Switch::PalletLever);
    CHECK(s.ground.clamp.down && !clampedCargo(s.ground) && load == start);
    run(&s,clampTicks/2);
    CHECK(load.position.x > start.position.x && load.position.x < 0);
    press(&s,Switch::PalletLever);
    auto midway = load;
    run(&s,clampTicks);
    CHECK(!s.ground.clamp.travel && load == midway);
    press(&s,Switch::PalletLever);
    run(&s,clampTicks);
    CHECK(clampedCargo(s.ground) && load.position == crateSeat && !load.angle);
    CHECK(prepare(s).loadStatus == LoadStatus::Secured);
    press(&s,Switch::PalletLever);
    run(&s,clampTicks);
    rollCargo(&s.bay,0,{3,0,-3},dt);
    CHECK(load.position.x < 0 && load.position.z > crateSeat.z);
    for (int i=0; i<240; ++i) rollCargo(&s.bay,0,{3,0,-3},dt);
    CHECK(load.position.x >= -.271 && load.position.z <= hatch-.73);
}

static void poolTrucks() {
    State s = warehouseStart();
    s = update(s,{.phone=PhoneAction::Toggle});
    run(&s,phoneTicks);
    auto &other = *s.bay.pools[size_t(Depot::Central)].spare;
    s.ground.feet = {2.1,0,16.};
    auto plugged = update(s,{.seat=true});
    CHECK(driving(plugged) && !liftEnabled(plugged));
    run(&plugged,180,forward,-1);
    CHECK(plugged.bay.lifts[size_t(Depot::Central)].truck.position==other.truck.position);
    CHECK(plugged.bay.lifts[size_t(Depot::Central)].lift==.09);

    auto &leads = s.bay.pools[size_t(Depot::Central)].leads;
    useCharger(&s,Switch::ChargeRight,chargePort(other),1.);
    CHECK(other.charger<0 && leads.hand==1 && fullHands(s.bay));
    useCharger(&s,Switch::SparePort,chargePort(other),1.);
    CHECK(other.charger==1 && !leads.loose[1] && leads.hand<0);
    useCharger(&s,Switch::ChargeRight,chargePort(other),1.);
    useCharger(&s,Switch::ChargeRight,holster(1),1.);
    CHECK(!leads.loose[1] && leads.hand<0 && !connected(other));
    useCharger(&s,Switch::ChargeRight,holster(1),1.);
    press(&s,Switch::DropPlug);
    CHECK(leads.hand<0 && leads.loose[1]->y>plugFloor);
    run(&s,210);
    CHECK(leads.loose[1]->y==plugFloor);
    useCharger(&s,Switch::ChargeRight,*leads.loose[1],.8);
    CHECK(leads.hand==1);
    run(&s,250,vec_scale(right,-1));
    CHECK(leads.hand<0 && length(vec_sub(*leads.loose[1],chargingPost(1)))<=cableReach+.001);

    // The aisle between two trucks can be within reach of both seats.
    auto close = s;
    close.bay.lifts[size_t(Depot::Central)].truck.position.x = -1.8;
    close.bay.pools[size_t(Depot::Central)].spare->truck.position.x = 1.8;
    close.ground.feet = {.42,0,16.};
    close = update(close,{.seat=true});
    CHECK(driving(close) && close.bay.lifts[size_t(Depot::Central)].number==8);
    run(&close,seatTicks);
    close.bay.lifts[size_t(Depot::Central)].truck.speed = .01;
    close = update(close,{.seat=true});
    CHECK(!driving(close) && !close.bay.lifts[size_t(Depot::Central)].truck.speed);

    // A driver can leave one load on the first truck and move the other.
    auto &first = s.bay.lifts[size_t(Depot::Central)];
    first.lift = .5;
    s.bay.pallets[0] = {vec_add(vec_add(first.truck.position, vec_scale(forward, forkReach)), vec_scale(up, (first.lift-slot))),0,Support::Forks};
    auto load = s.bay.pallets[0];
    s.ground.feet = {2.1,0,16.};
    s = update(s,{.seat=true});
    CHECK(driving(s) && liftEnabled(s) && s.bay.lifts[size_t(Depot::Central)].number==8);
    run(&s,200,forward,-1);
    CHECK(s.bay.lifts[size_t(Depot::Central)].truck.position.z < 15 && s.bay.pallets[0]==load);
    CHECK(!carrying(s.bay,Depot::Central) && palletCarrier(s.bay, load).number==7);
}

static void ridgeService() {
    auto s = receiving();
    s.ground.place = Place::Foot;
    auto &north = s.bay.pools[size_t(Depot::NorthRidge)];
    const auto central = s.bay.pools[size_t(Depot::Central)];
    auto &lift = s.bay.lifts[size_t(Depot::NorthRidge)];
    CHECK(lift.number==12 && north.spare && north.spare->number==13);
    north.spare->charge = .42;
    useCharger(&s,Switch::BoostCradle,boostCradle,-1.45);
    CHECK(s.bay.carriedPack && !north.benchPack);
    useCharger(&s,Switch::BoostCradle,boostCradle,-1.45);
    CHECK(!s.bay.carriedPack && north.benchPack && north.spare->charge>.42);
    useCharger(&s,Switch::ChargeRight,chargePort(*north.spare),1.);
    CHECK(north.leads.hand==1 && !connected(*north.spare));
    press(&s,Switch::DropPlug);
    run(&s,210);
    CHECK(north.leads.loose[1]->y==plugFloor && !fullHands(s.bay));
    s.ground.feet = {2.1,0,16.};
    s = update(s,{.seat=true});
    CHECK(driving(s) && liftEnabled(s) && lift.number==13 && prepare(s).parkedLift->number==12);
    CHECK(s.bay.pools[size_t(Depot::Central)]==central);
}

static void boostTruck() {
    auto s = update(warehouseStart(), {.phone=PhoneAction::Toggle});
    run(&s,phoneTicks);
    auto &lift = s.bay.lifts[size_t(Depot::Central)];
    lift.charge = 0;
    lift.truck.position = {0,0,10};
    useCharger(&s, Switch::BoostCradle, boostCradle, -1.45);
    CHECK(s.bay.carriedPack == 1. && !s.bay.pools[size_t(Depot::Central)].benchPack);
    useCharger(&s, Switch::TruckPort, chargePort(lift), 1.45);
    CHECK(!s.bay.carriedPack && lift.booster);
    run(&s,1200);
    CHECK(lift.charge > .009 && lift.charge < .011);
    CHECK(std::abs(*lift.booster * boostCapacity + lift.charge - boostCapacity) < 1e-9);
    s.ground.feet = vec_add(lift.truck.position, vec_scale(right, 1.38));
    auto plugged = update(s,{.seat=true});
    CHECK(driving(plugged) && !liftEnabled(plugged));
    useCharger(&s, Switch::TruckPort, chargePort(lift), 1.45);
    CHECK(!connected(lift) && s.bay.carriedPack);
    double remaining = *s.bay.carriedPack;
    useCharger(&s, Switch::BoostCradle, boostCradle, -1.45);
    CHECK(!s.bay.carriedPack && *s.bay.pools[size_t(Depot::Central)].benchPack > remaining);
    s.ground.feet = vec_add(lift.truck.position, vec_scale(right, 1.38));
    s = update(s,{.seat=true});
    CHECK(liftEnabled(s));
    run(&s,220,forward);
    CHECK(lift.truck.position.z < 9);
}

int main() {
    crateLock();
    boostTruck();
    flightDeckRun();
    staffEntranceRun();
    poolTrucks();
    ridgeService();
    auto trial = orbitalStart();
    trial.cabLook.y = -1.03;
    click(&trial, Switch::Dock);
    CHECK(trial.collar.mode == Capture::Armed);
    click(&trial, Switch::Dock);
    CHECK(trial.collar.mode == Capture::Free);
    aisleSightlines();
    playerMotion();
    bridgeWalls();
    bridgeCycle();
    pressureDoors();
    rearButtons();
    emptyHatch();
    depart();
    touchdown();
    surfaceInstruments();
    taxiLighting();
    automaticLink();
    receivingBay();
    std::puts("Bay 04 departure checks passed");
}
