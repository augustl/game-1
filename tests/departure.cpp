#include "prepare.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

#define CHECK(test) do { if (!(test)) { std::fprintf(stderr,"Departure line %d: %s\n",__LINE__,#test); std::exit(1); } } while (false)

static void run(State &s, int ticks, Vec motion = {}, double lever = 0) {
    for (int i = 0; i < ticks; ++i)
        s = update(s, {.thrustAxes = motion, .rotation = up * lever});
}

static void press(State &s, Switch sw) {
    Controls c;
    c.clicks.set(size_t(sw));
    s = update(s,c);
}

// Project the real switches into the cab or the walking view, then click.
static void click(State &s, Switch sw) {
    auto scene = prepare(s);
    int i = int(sw) - int(Switch::Shutter);
    Vec point;
    double focal;
    if (scene.warehouseView) {
        Vec cap = sw == Switch::PalletLever ? palletGrip(s.ground.secured)
                : scene.berthEye.z < hatch ? stairButton(sw == Switch::CloseStair)
                : serviceButton(int(sw) - int(Switch::OpenHatch));
        point = cap - scene.berthEye;
        focal = 360 / .62;
    } else {
        Vec local = overheadCentre + right * ((overheadX(i)-480)*overheadScale) + unit({0,-1,1})*.030;
        point = s.attitude.apply(local);
        focal = focalLength * cockpitScale;
    }
    double k = focal * scene.zoom / dot(point,scene.viewForward);
    double x = dot(point,scene.viewRight)*k, y = -dot(point,scene.viewUp)*k;
    CHECK(k>0 && std::abs(x)<640 && std::abs(y)<360);
    CHECK(cockpitHit(scene,x,y)==sw);
    press(s,sw);
}

static void bridgeWalls() {
    auto s = opening();
    s.bay.lifts[Central].truck.position = {5,0,0};
    run(s, 450, forward);
    CHECK(s.bay.lifts[Central].truck.position.z - forkReach - 1 > bridgeThreshold);
    s.ground.place = Place::Foot;
    s.ground.feet = {-4,0,0};
    run(s, 400, forward);
    CHECK(s.ground.feet.z > bridgeThreshold);
    s.ground.feet = {0,0,hatch+2};
    run(s, 400, right);
    CHECK(s.ground.feet.x < freightPort.width/2);
    s = opening();
    s.bay.lifts[Central].truck.position.z = hatch + 1.2;
    s.orbit.x = 47*rad;
    Vec eye = prepare(s, View::Chase).eye;
    CHECK(std::abs(eye.x) < freightPort.width/2 && eye.y < freightPort.height);
}

static void bridgeCycle() {
    auto s = opening();
    s.ground.place = Place::Pilot;
    s.ground.shutter = {};
    // Check both directions, including the ticks either side of each handoff.
    constexpr int cycleTicks = int(6 / dt);
    for (bool connecting : {false, true}) {
        for (int tick = 1; tick <= cycleTicks; ++tick) {
            if (tick == 1) press(s, Switch::Dock);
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

static void emptyHatch() {
    {
        auto s = opening();
        s.ground.place = Place::Foot;
        s.ground.feet = {-1.45, 0, hatch + 1.4};
        click(s, Switch::CloseHatch);
        run(s, doorTime);
        CHECK(!s.ground.shutter.travel && !s.ground.secured);
        CHECK(!prepare(s).orderClosed);
        click(s, Switch::OpenHatch);
        run(s, doorTime);
        CHECK(s.ground.shutter.travel == doorTime);
        auto obstructed = s;
        obstructed.bay.lifts[Central].truck.position.z = hatch + forkReach + 1;
        click(obstructed, Switch::CloseHatch);
        CHECK(obstructed.ground.shutter.open);
        obstructed = s;
        obstructed.bay.pallets[0].position.z = hatch + .5;
        click(obstructed, Switch::CloseHatch);
        CHECK(obstructed.ground.shutter.open);
    }
    auto s = opening();
    s.ground.place = Place::Pilot;
    s.cabLook.y = -1.03;
    click(s, Switch::Shutter);
    run(s, doorTime);
    CHECK(!s.ground.shutter.travel);
    CHECK(s.ground.parking);
    click(s, Switch::Shutter);
    run(s, doorTime);
    CHECK(s.ground.shutter.travel == doorTime);
    click(s, Switch::Dock);
    CHECK(atBerth(s)); // An open hatch would vent the ship.
    click(s, Switch::Shutter);
    run(s, doorTime);
    auto blocked = s;
    blocked.bay.lifts[Central].truck.position.z = bridgeThreshold + forkReach;
    CHECK(hatchClear(blocked.bay, Central) && prepare(blocked).dock.status == "BLOCKED");
    click(blocked, Switch::Dock);
    CHECK(atBerth(blocked));
    blocked = s;
    blocked.bay.pallets[0].position.z = bridgeThreshold - 1;
    click(blocked, Switch::Dock);
    CHECK(atBerth(blocked));
    click(s, Switch::Dock);
    run(s, bridgeOpen);
    CHECK(!atBerth(s) && !s.ground.bridges[0].stroke);
    click(s, Switch::Shutter);
    CHECK(!s.ground.shutter.open);
    click(s, Switch::Parking);
    run(s, 60, forward * -1);
    CHECK(!s.ground.gear.speed); // On the buffers.
    run(s, 160, forward);
    run(s, 320, up);
    auto before = s.position;
    run(s, 600);
    CHECK(!s.ground.parking && !s.ground.gear.speed && length(s.position - before) < 1e-6);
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
    run(ahead, 150);
    ahead = update(ahead, {.center = true});
    CHECK(prepare(ahead).stickY == 0 && ahead.ground.gear.speed > 0);
    run(ahead, 650);
    CHECK(!ahead.ground.gear.speed && ahead.fuelKg == s.fuelKg);
    for (auto mode : {Switch::Rcs, Switch::Gimbal}) {
        auto taxi = s;
        press(taxi, mode);
        CHECK(!taxi.ground.engines && !taxi.ground.parking);
        taxi = update(taxi, {.mouseX = 150, .mouseY = -150});
        CHECK(!taxi.ground.gear.steering && taxi.nozzles == s.nozzles);
        taxi = update(taxi, {.thrustAxes = forward + right});
        CHECK(!taxi.ground.gear.steering && !taxi.ground.gear.speed);
    }
    run(s, 300, forward);
    CHECK(!atBerth(s) && s.ground.gear.speed > 0 && s.fuelKg == openingShift().fuelKg);
    CHECK(!s.ground.shutter.open && !s.ground.secured && !s.ground.stairDragMetres);
    click(s, Switch::Parking);
    run(s, 400, forward);
    CHECK(s.ground.parking && !s.ground.gear.speed);
}

static State board() {
    auto s = opening();
    CHECK(driving(s) && prepare(s).warehouseView && s.job == Job::Dispatch);
    CHECK(!prepare(s).orderClosed && s.ship.massKg == freighter.referenceKg - palletKg);
    s = update(s,{.phone=PhoneAction::Toggle});
    s = update(s,{.phone=PhoneAction::Waybill});
    s = update(s,{.phone=PhoneAction::Toggle});
    run(s,400,forward);
    CHECK(prepare(s).loadStatus == LoadStatus::Aligned);
    run(s,70,{},-1);
    run(s,1400,forward);
    run(s,200,{},-1);
    run(s,350,forward);
    run(s,300,{},1);
    CHECK(s.bay.pallets[0].support == Support::Ship && s.ship.massKg == freighter.referenceKg);
    CHECK(!s.ground.secured && !prepare(s).orderClosed);
    press(s,Switch::PalletLever);
    CHECK(!s.ground.secured);
    run(s,300,forward*-1);
    CHECK(driving(update(s,{.seat=true})));
    run(s,360,up);
    run(s,300,{},1);
    run(s,130);
    CHECK(forksClear(s.bay.lifts[Central]));
    auto truck = s.bay.lifts[Central].truck;
    s = update(s,{.seat=true});
    CHECK(s.ground.place == Place::Foot && s.phone.page == PhonePage::Waybill);
    CHECK(driving(update(s,{.seat=true})));
    for(int i=0;i<1000 && s.ground.feet.z > -5.64;++i) run(s,1,forward);
    click(s,Switch::CloseHatch);
    run(s,doorTime);
    CHECK(!s.ground.shutter.travel && !s.ground.secured);
    press(s,Switch::PalletLever);
    CHECK(!s.ground.secured);
    click(s,Switch::OpenHatch);
    run(s,doorTime);
    // Approach from the bridge. The lever is beyond reach at the outside controls.
    Vec aim = palletGrip(false) - prepare(s).berthEye;
    CHECK(cockpitHit(prepare(s), aim.x * (360/.62) / -aim.z, 0) == Switch::None);
    run(s, 18, right);
    run(s, 67, forward);
    click(s,Switch::PalletLever);
    CHECK(s.ground.secured);
    click(s,Switch::PalletLever);
    CHECK(!s.ground.secured);
    click(s,Switch::PalletLever);
    run(s, 67, forward * -1);
    run(s, 18, right * -1);
    CHECK(s.ground.shutter.open && s.ground.secured);
    click(s,Switch::CloseHatch);
    click(s,Switch::OpenStair);
    run(s,doorTime/2);
    click(s,Switch::CloseStair);
    run(s,doorTime);
    CHECK(!s.ground.airstair.travel && !s.ground.shutter.travel);
    click(s,Switch::OpenStair);
    click(s,Switch::OpenStair);
    run(s,doorTime);
    CHECK(s.ground.airstair.travel == doorTime);
    auto blocked = s;
    blocked.ground.feet = {stairX,0,hatch+2};
    press(blocked, Switch::CloseStair);
    CHECK(blocked.ground.airstair.open);
    auto spot = servicePanel - prepare(s).berthEye;
    CHECK(cockpitHit(prepare(s), spot.x * (360/.62) / -spot.z, 0) == Switch::None);
    run(s,41,right*-1);
    run(s,100,forward);
    CHECK(s.ground.feet.y > 0 && s.ground.feet.y < deck);
    run(s,95,forward);
    // Both buttons are visible on entry without turning around.
    CHECK(s.cabLook == Look{});
    click(s, Switch::CloseStair);
    run(s, doorTime);
    CHECK(!s.ground.airstair.travel);
    // A crew member approaching from the cockpit can use the same panel.
    auto leaving = s;
    leaving.ground.feet = {stairX,deck,hatch-2.9};
    leaving.cabLook.x = 180 * rad;
    click(leaving, Switch::OpenStair);
    CHECK(leaving.ground.airstair.open);
    click(s, Switch::OpenStair);
    run(s, doorTime);
    CHECK(s.ground.airstair.travel == doorTime);
    click(s, Switch::CloseStair);
    s.cabLook = {};
    run(s,300,forward);
    CHECK(!s.ground.airstair.travel);
    CHECK(s.ground.feet.y == deck);
    // Walk around the front of the load to the other aisle and back.
    auto inspection = s;
    run(inspection,230,right);
    run(inspection,355,forward*-1);
    CHECK(inspection.ground.feet.x > 2 && inspection.ground.feet.z > -9.2);
    CHECK(inspection.ground.feet.y == deck);
    run(s,29,forward);
    run(s,62,right);
    run(s,43,forward);
    s = update(s,{.seat=true});
    CHECK(!inBay(s) && s.job == Job::Dispatch && s.phone.page == PhonePage::Waybill && s.bay.lifts[Central].truck == truck);
    CHECK(s.fuelKg == openingShift().fuelKg && s.ground.parking);
    CHECK(s.computer.active == directRoute(NorthRidge) && prepare(s).hud.taxiDisplay);
    run(s,seatTicks);
    auto visit = s;
    press(visit,Switch::Cabin);
    press(visit,Switch::Wipe);
    press(visit,Switch::Glovebox);
    visit = update(visit,{.tintDelta=.74});
    visit = update(visit, {.taps = {{NavKey::Insert}, {NavKey::Choose, int(Fix::West)}, {NavKey::Execute}}});
    auto seated = prepare(visit);
    CHECK(seated.computer.active.legs[0] == Fix::West && seated.hud.taxiDisplay);
    visit = update(visit,{.seat=true});
    CHECK(visit.ground.place == Place::Foot);
    run(visit,seatTicks);
    auto standing = prepare(visit);
    CHECK(standing.tint == .74 && standing.cabinLight == seated.cabinLight);
    CHECK(standing.cover > seated.cover && standing.blade != seated.blade);
    CHECK(standing.hud.fuelFraction == seated.hud.fuelFraction && !standing.phoneDocked);
    Vec offset = visit.ground.feet + up * 1.65 - pilotEye;
    CHECK(length(standing.berthEye - pilotEye - offset) < 1e-8);
    CHECK(length(cockpitRest.apply(standing.cabinEye) - offset) < 1e-8);
    CHECK(length(standing.eye - seated.eye - visit.attitude.apply(offset)) < 1e-8);
    CHECK(standing.terminal == terminalPoint(standing.eye, Central));
    CHECK(!tabletHit(standing, 0, 0));
    auto back = update(visit,{.seat=true});
    CHECK(back.ground.place == Place::Pilot && back.computer == seated.computer);
    return s;
}

static void depart() {
    auto s=board();
    // Plan the departure pad as the first stop while still in the berth.
    s = update(s, {.taps = {{NavKey::Insert}, {NavKey::Choose, int(Fix::Central)}, {NavKey::Execute}}});
    CHECK(s.computer.active.count == 2 && s.computer.active.legs[0] == Fix::Central);
    s=update(s,{.panY=-345});
    // The overhead window shows the door position and has no switch behind it.
    auto cab = prepare(s);
    for (int column : {120,420}) {
        Vec indicator = s.attitude.apply(overheadCentre - right * (column * overheadScale));
        double scale = focalLength * cockpitScale / dot(indicator, cab.viewForward);
        CHECK(cockpitHit(cab, scale * dot(indicator, cab.viewRight),
                         -scale * dot(indicator, cab.viewUp)) == Switch::None);
    }
    auto loose = s;
    loose.ground.airstair = {true, doorTime};
    loose.ground.secured = false;
    click(loose, Switch::Dock);
    CHECK(atBerth(loose) && !loose.ground.secured);
    click(loose, Switch::Parking);
    auto start = loose.position;
    run(loose, 300, forward);
    CHECK(atBerth(loose) && loose.position == start && !loose.ground.gear.speed);
    press(s,Switch::OpenStair);
    CHECK(!s.ground.airstair.open);
    click(s,Switch::Engines);
    CHECK(!s.ground.engines);
    CHECK(prepare(s).dock == prepare(s, View::Chase).dock);
    CHECK(prepare(s).dock.gapKPa == 101 && prepare(s).dock.door == 1);
    CHECK(prepare(s).dock.status == "OPEN" && !prepare(s).lookingIntoBay);
    auto aft = s;
    aft.cabLook = {2.8, .1};
    CHECK(prepare(aft).lookingIntoBay);
    auto unsecured = s;
    unsecured.ground.secured = false;
    click(unsecured, Switch::Dock);
    CHECK(!unsecured.ground.secured && prepare(unsecured).dock.status == "CLOSING");
    CHECK(bridgeClear(s.bay, Central));
    click(s,Switch::Dock);
    CHECK(!s.ground.bridges[0].connecting);
    run(s,bridgeOpen-sealEqualized-1);
    CHECK(!prepare(s).dock.door && prepare(s).dock.gapKPa == 101);
    click(s,Switch::Shutter);
    CHECK(!s.ground.shutter.open);
    run(s,(sealEqualized-clamped)/2-1);
    CHECK(prepare(s).dock.status == "RELEASE" && !prepare(s).dock.door);
    CHECK(prepare(s).dock.gapKPa == 50.5 && prepare(s).dock.clamps == 1);
    run(s,(sealEqualized-clamped)/2);
    CHECK(!prepare(s).dock.gapKPa && prepare(s).dock.clamps == 1);
    run(s,clamped-extended);
    CHECK(!prepare(s).dock.clamps && prepare(s).dock.extension == 1);
    run(s,extended);
    CHECK(!prepare(s).dock.extension && prepare(s).dock.approach.contact);
    CHECK(prepare(s).dock.status == "STOWED");
    click(s,Switch::Parking);
    run(s,1400,forward);
    CHECK(s.computer.active.count == 2);
    run(s,720,up);
    CHECK(onFlightPad(s) && s.fuelKg==openingShift().fuelKg && !s.ground.gear.speed);
    CHECK(s.computer.active.count == 1 && s.computer.active.legs[0] == Fix::Ridge);
    click(s,Switch::Parking);
    click(s,Switch::Engines);
    CHECK(s.ground.engines && s.cockpit.steering == Steering::Taxi);
    CHECK(!prepare(s).hud.taxiDisplay && prepare(s).hud.director->fix == Fix::Ridge);
    CHECK(!s.ground.stairDragMetres);
    press(s, Switch::Rcs);
    s=update(s,{.wheel=3});
    run(s,480,up);
    CHECK(s.phase==Phase::Flying && s.fuelKg<openingShift().fuelKg);
    CHECK(s.cockpit.steering == Steering::Rcs);
    CHECK(update(s, {.mouseX = 150}).rate.z < 0);
    CHECK(update(s,{.restart=true}).ground==opening().ground);
}

static void taxiLighting() {
    for (auto site : {Central,NorthRidge}) {
        auto frame = terminalFrame(site);
        auto point = [&](double x, double z, double y = 0) {
            return frame.apply({x,moon.radius+eyeHeight+y,z});
        };
        CHECK(!hitsDepot(point(0,65), point(0,25), moon));
        for (int side : {-1,1}) for (int row = -1; row <= 1; ++row) {
            double z = lampStation(side,row);
            CHECK(hitsDepot(point(side*taxiHalfWidth,z-4),point(side*taxiHalfWidth,z+4),moon));
            CHECK(hitsDepot(point(side*taxiLamp.x,z,12),point(side*taxiLamp.x,z,6),moon));
        }
    }
}

static void receivingBay() {
    State s = dispatch();
    s.position = padNormal(NorthRidge) * (moon.radius + eyeHeight);
    s.attitude = terminalFrame(NorthRidge);
    s.job = Job::Arrived;
    press(s, Switch::Engines);
    press(s, Switch::Parking);
    press(s, Switch::Taxi);
    press(s, Switch::Dock);
    CHECK(!s.ground.bridges[1].stroke);
    press(s,Switch::Parking);
    run(s,2000,forward*-1);
    CHECK(!s.ground.gear.speed && prepare(s).depot == NorthRidge && approach(s).contact);
    CHECK(prepare(s).dock.showAlignment);
    press(s,Switch::Dock);
    CHECK(!s.ground.bridges[1].stroke); // PARK off.
    press(s,Switch::Parking);
    for (int i=0; i<4; ++i) {
        auto miss = s;
        if (i==0) miss.position = miss.position + terminalFrame(NorthRidge).apply(right);
        if (i==1) miss.position = miss.position + terminalFrame(NorthRidge).apply(forward);
        if (i==2) miss.attitude = miss.attitude * turn(up * (.05));
        if (i==3) miss.ship.type.port.width += .2;
        press(miss, Switch::Dock);
        CHECK(!approach(miss).contact && !miss.ground.bridges[1].stroke);
    }
    auto position = s.position;
    press(s,Switch::Dock);
    run(s,extended/2-1);
    CHECK(prepare(s).dock.extension == .5 && !prepare(s).dock.clamps);
    auto abort = s;
    press(abort,Switch::Parking);
    run(abort,extended,forward);
    CHECK(!abort.ground.bridges[1].stroke && !atBerth(abort));
    run(s,clamped-extended/2);
    CHECK(prepare(s).dock.clamps == 1 && !prepare(s).dock.gapKPa);
    run(s,(sealEqualized-clamped)/2);
    auto seal = prepare(s).dock;
    CHECK(seal.status == "CLAMP" && seal.clamps == 1 && seal.gapKPa == 50.5 && !seal.door);
    run(s,(sealEqualized-clamped)/2);
    CHECK(prepare(s).dock.gapKPa == 101 && !prepare(s).dock.door);
    run(s,bridgeOpen-sealEqualized);
    CHECK(atBerth(s) && !s.ground.bridges[0].stroke && s.job == Job::Arrived);
    CHECK(length(s.position-position)<1.e-6);
    press(s,Switch::Shutter);
    CHECK(s.ground.shutter.open);
    press(s,Switch::Shutter);
    CHECK(!s.ground.shutter.travel);
    press(s,Switch::Dock);
    run(s,bridgeOpen);
    CHECK(!s.ground.bridges[1].stroke);
}

static void touchdown() {
    auto s = dispatch();
    s.phase=Phase::Flying;
    s.position.y+=.003;
    s.velocity=s.attitude.apply(forward*5)-up;
    auto landed=update(s,{});
    CHECK(landed.phase==Phase::Parked && landed.ground.gear.speed>4.9);
    run(landed,60);
    CHECK(length(landed.position-s.position)>2);
    s.velocity=s.attitude.apply(right*5)-up;
    CHECK(update(s,{}).phase==Phase::Crashed);

    auto empty = opening();
    empty.ground.place = Place::Pilot;
    empty.position = up * (moon.radius + eyeHeight);
    press(empty, Switch::Engines);
    CHECK(empty.ground.engines && empty.ground.shutter.open);
    empty.position = padNormal(NorthRidge) * (moon.radius + eyeHeight + .003);
    empty.attitude = terminalFrame(NorthRidge);
    empty.phase = Phase::Flying;
    empty.velocity = padNormal(NorthRidge) * -1;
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
        CHECK(length(eye(prepare(walk)) - seated) < .001);
        run(walk,seatTicks / 2);
        auto middle = prepare(walk);
        CHECK(middle.bayWithCockpit == !lift);
        CHECK(middle == prepare(walk));
        CHECK(length(middle.berthEye - seated) > .15);
        CHECK(length(middle.berthEye - walk.ground.feet - up * 1.65) > .15);
        auto reverse = update(walk,{.seat=true});
        CHECK(length(prepare(reverse).berthEye - middle.berthEye) < .06);
        run(reverse,seatTicks);
        CHECK(!reverse.player.move.remaining);
        CHECK(length(prepare(reverse).player.hips - before.player.hips) < .001);
        run(walk,seatTicks);
        auto onFoot = prepare(walk);
        CHECK(onFoot.liftCameras && !onFoot.phoneDocked);
        CHECK(onFoot.bayWithCockpit == !lift);
        CHECK(length(onFoot.berthEye - walk.ground.feet - up * 1.65) < .001);
        CHECK(onFoot.player.left.ankle.y < -1.55 && before.player.left.ankle.y > -1.2);
        auto back = update(walk,{.seat=true});
        run(back,seatTicks);
        CHECK(back.ground.place == start.ground.place);
        CHECK(length(prepare(back).eye - before.eye) < .001);
        if (lift) {
            auto chase = prepare(start, View::Chase);
            CHECK(length(chase.eye + chase.player.hips - before.eye - before.player.hips) < .001);
            run(walk,18,forward);
            auto step = prepare(walk).player;
            CHECK(std::abs(step.left.ankle.z - step.right.ankle.z) > .25);
            run(walk,80);
            CHECK(length(prepare(walk).player.left.ankle - onFoot.player.left.ankle) < .001);
        }
    }
    auto s = dispatch();
    auto rest = prepare(s).player;
    s = update(s,{.phone=PhoneAction::Toggle});
    run(s,phoneTicks / 2);
    auto mid = prepare(s).player;
    CHECK(mid.phoneRaise > .4 && mid.phoneRaise < .6);
    run(s,phoneTicks);
    auto held = prepare(s).player;
    CHECK(held.phoneRaise == 1 && held.left.hand.y > mid.left.hand.y);
    CHECK(held.right.hand == rest.right.hand);
    s = update(s,{.phone=PhoneAction::Toggle});
    run(s,phoneTicks);
    CHECK(prepare(s).phoneDocked && prepare(s).player == rest);
    CHECK(std::abs(rest.right.elbow.y - .077 - armPadTop) < .001);
    CHECK(length(rest.right.hand - stickPivot) < .11);
    CHECK(length(rest.right.elbow - rest.right.shoulder) < .33);
    CHECK(length(rest.right.hand - rest.right.elbow) < .33);
    for (double x : {-1., 0., 1.}) {
        for (double y : {-1., 0., 1.}) {
            auto moving = s;
            moving.stickX = x;
            moving.stickY = y;
            auto arm = prepare(moving).player.right;
            CHECK(std::abs(arm.elbow.y - .077 - armPadTop) < .001);
            CHECK(std::abs(arm.elbow.z - rest.right.elbow.z) < .04);
            CHECK(length(arm.hand - arm.elbow) < .33);
            // The sleeve and glove must clear the sightline to every label.
            for (int row : {-1, 0, 1}) {
                Vec ray = unit(selectorCentre + selectorUp * (row * selectorPitch) + right * .02);
                // Find the closest point on the finite sleeve in the plane normal to the ray.
                Vec elbow = cross(ray, arm.elbow);
                Vec sleeve = cross(ray, arm.hand) - elbow;
                double t = std::clamp(-dot(elbow, sleeve) / dot(sleeve, sleeve), 0., 1.);
                CHECK(length(elbow + sleeve * t) > .066);
            }
        }
    }
    s = update(s,{.mouseX=90});
    CHECK(prepare(s).player.right.hand.x > rest.right.hand.x + .01);
    s = update(s,{.center=true});
    run(s,60);
    CHECK(prepare(s).player.right.hand == rest.right.hand);
}

int main() {
    auto trial = orbitalStart();
    trial.cabLook.y = -1.03;
    click(trial, Switch::Dock);
    CHECK(trial.collar.mode == Capture::Armed);
    click(trial, Switch::Dock);
    CHECK(trial.collar.mode == Capture::Free);
    aisleSightlines();
    playerMotion();
    bridgeWalls();
    bridgeCycle();
    emptyHatch();
    depart();
    touchdown();
    taxiLighting();
    receivingBay();
    std::puts("Bay 04 departure checks passed");
}
