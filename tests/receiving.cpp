#include "freight.hpp"
#include "prepare.hpp"
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "Receiving line %d failed: %s\n", __LINE__, #x); std::exit(1); } } while (false)

static void run(State *s, int ticks, Vec motion = {}, double lever = 0) {
    for (int i = 0; i < ticks; ++i) *s = update(*s, {.thrustAxes = motion, .rotation = vec_scale(up, lever)});
}
static void press(State *s, Switch sw) {
    Controls c{};
    c.clicks.set(size_t(sw));
    *s = update(*s, c);
}

static State unload(State s, Depot site, int index) {
    CHECK(atBerth(s) && clampedCargo(s.ground) && !prepare(s).orderClosed);
    const auto mass = s.ship.massKg - (s.bay.carried >= 0 ? 2 : 0);
    const Depot other = site == Depot::Central ? Depot::NorthRidge : Depot::Central;
    const auto parked = s.bay.lifts[size_t(other)];
    s = update(s, {.seat = true});
    CHECK(s.ground.place == Place::Foot && prepare(s).depot == site);
    s.cabLook = {};
    run(&s, 60, vec_scale(forward, -1));
    run(&s, 61, vec_scale(right, -1));
    run(&s, 388, vec_scale(forward, -1));
    CHECK(s.ground.feet.z < hatch && s.ground.feet.z > hatch - 1.3);
    press(&s, Switch::StairLock);
    run(&s,lockTicks);
    press(&s, Switch::OpenStair);
    run(&s, doorTime);
    run(&s, 165, vec_scale(forward, -1));
    CHECK(s.ground.feet.y == 0 && length(vec_sub(vec_add(s.ground.feet, vec_scale(up, 1.65)), serviceButton(1))) < 2.65);
    run(&s, 41, right);

    // Walk up to the outside lock, open the hatch and reach the pallet grip.
    run(&s, 23, right);
    run(&s, 86, forward);
    press(&s, Switch::HatchLock);
    run(&s,lockTicks);
    press(&s, Switch::OpenHatch);
    run(&s,doorTime);
    Vec toGrip = vec_sub(palletGrip(true), prepare(s).berthEye);
    s.cabLook = {std::atan2(toGrip.x,-toGrip.z), -std::atan2(toGrip.y,std::hypot(toGrip.x,toGrip.z))};
    auto hit = cockpitHit(prepare(s),0,0);
    CHECK(hit == Switch::PalletLever);
    press(&s, hit);
    CHECK(!clampedCargo(s.ground));
    s.cabLook = {};
    run(&s, 86, vec_scale(forward, -1));
    run(&s, 23, vec_scale(right, -1));
    run(&s,clampTicks);
    auto locked = s;
    locked.ground.clamp = closedClamp;
    for (State *test : {&locked, &s}) {
        auto &r = *test;
        run(&r, 789, vec_scale(forward, -1));
        const auto &lift = r.bay.lifts[size_t(site)];
        r = update(r, {.seat = true});
        CHECK(driving(r) && prepare(r).depot == site);
        run(&r, 186, {}, -1);
        run(&r, 80);
        CHECK(lift.lift > deck + .08 && lift.lift < deck + slot);
        run(&r, 1100, forward);
        CHECK(lift.truck.position.z < hatch + 1.3);
        run(&r, 90, {}, -1);
    }
    CHECK(onDeck(locked.bay) && locked.ship.massKg == mass);
    CHECK(!onDeck(s.bay) && carrying(s.bay, site) && s.ship.massKg == mass - palletKg);
    const auto &p = s.bay.pallets[index];
    for (int i = 0; i < 1500 && p.position.z < inbound.z - 1.1; ++i) run(&s, 1, vec_scale(forward, -1));
    run(&s, 360, up);
    run(&s, 430, {}, 1);
    CHECK(p.support == Support::Floor && p.site == site);
    CHECK(std::abs(p.position.z - inbound.z) < .85);
    // Brake before the charging stalls, leaving room to swing around IN-01.
    run(&s, 228, vec_scale(forward, -1));
    run(&s, 360, up);
    s = update(s, {.seat = true});
    CHECK(s.ground.place == Place::Foot && s.bay.lifts[size_t(other)] == parked);
    CHECK(!prepare(s).orderClosed);
    return s;
}

static void face(State *s, Vec feet, Vec point) {
    CHECK(s->ground.place == Place::Foot);
    run(s, s->player.move.remaining);
    s->ground.feet = feet;
    Vec v = vec_sub(vec_sub(point, feet), vec_scale(up, 1.65));
    s->cabLook = {std::atan2(v.x,-v.z), -std::atan2(v.y,std::hypot(v.x,v.z))};
}

static void click(State *s, Vec feet, Vec point, Switch expected) {
    face(s, feet, point);
    auto hit = cockpitHit(prepare(*s), 0, 0);
    CHECK(hit == expected);
    CHECK(pointerHit(prepare(*s), 0, 0).control == expected);
    press(s, hit);
}

static void tap(State *s, TouchArea area) {
    auto action = phoneHit(area.x + area.w/2, area.y + area.h/2, s->phone);
    CHECK(action != PhoneAction::None);
    const auto scene = prepare(*s);
    const auto centre = handsetOffset(scene.player.phoneRaise, scene.player.phoneAside);
    auto hit = pointerHit(scene, centre.x + area.x + area.w/2 - 170, centre.y + area.y + area.h/2 - 328);
    CHECK(hit.phone == action && interactive(hit));
    *s = update(*s, {.phone = action});
}

static void toggle(State *s) {
    *s = update(*s, {.phone = PhoneAction::Toggle});
}

static void read(State *s, Vec feet, Vec point) {
    face(s, feet, point);
    if (!s->phone.held) toggle(s);
    if (!scanning(s->phone)) tap(s, paid(s->phone) ? receiptScan : s->phone.pickedUp ? deliverTask : loadTask);
    tap(s, readButton);
}

static void sign(State *s) {
    read(s, {5.28,0,-1.1}, badge);
}

static void handset() {
    auto s = coldStart();
    const auto route = s.computer;
    const auto job = s.phone.order;
    toggle(&s);
    tap(&s,homeKey);
    CHECK(s.phone.app == App::Home && phoneHit(200,130,s.phone) == PhoneAction::None);
    CHECK(phoneHit(175,370,s.phone) == PhoneAction::None);
    tap(&s,stopwatch);
    tap(&s,appTile(int(App::Store)));
    tap(&s,storeButton(0));
    CHECK(phoneHit(150,310,s.phone) == PhoneAction::None);
    tap(&s,storeButton(1));
    tap(&s,homeKey);
    s = update(s,{.phone=PhoneAction::Rush});
    CHECK(s.phone.app == App::Home);
    toggle(&s);
    run(&s,installTicks);
    CHECK(prepare(s).phoneDocked && s.phone.elapsed >= installTicks);
    toggle(&s);
    tap(&s,stopwatch);
    int stopped = s.phone.elapsed;
    run(&s,8);
    CHECK(!s.phone.timing && s.phone.elapsed == stopped);
    tap(&s,clearTime);
    CHECK(s.phone.elapsed == 0);
    for (App app : {App::Rush,App::Axle}) {
        tap(&s,appTile(int(app)));
        CHECK(s.phone.app == app && phoneHit(170,540,s.phone) == PhoneAction::None);
        s = update(s,{.phone=PhoneAction::Register});
        s = update(s,{.phone=PhoneAction::Book});
        CHECK(!s.phone.accounts[0].member && !s.phone.accounts[1].member);
        tap(&s,homeKey);
    }
    tap(&s,appTile(int(App::Dialler)));
    tap(&s,callButton(2));
    CHECK(s.phone.call && ringing(*s.phone.call));
    tap(&s,homeKey);
    tap(&s,appTile(int(App::Wms)));
    CHECK(s.phone.page == PhonePage::Gigs && s.phone.app == App::Wms);
    tap(&s,gigRow(0));
    CHECK(s.phone.page == PhonePage::Job && s.phone.order == job);
    run(&s,contacts[2].connectTicks);
    CHECK(s.phone.call && !ringing(*s.phone.call));
    tap(&s,loadScan);
    CHECK(scanning(s.phone));
    tap(&s,homeKey);
    CHECK(!scanning(s.phone) && s.phone.page == PhonePage::Job);
    tap(&s,appTile(int(App::Dialler)));
    tap(&s,hangUp);
    CHECK(!s.phone.call);
    CHECK(s.computer == route && s.phone.order == job && !busLive(s));
    auto test = State{};
    toggle(&test);
    CHECK(test.phone.app == App::Home);
    tap(&test,appTile(int(App::Wms)));
    CHECK(test.phone.page == PhonePage::Gigs && gigList(test.phone).count == 0);
    CHECK(phoneHit(120,556,test.phone) == PhoneAction::None);
    tap(&test,homeKey);
    tap(&test,appTile(int(App::Dialler)));
    tap(&test,callButton(0));
    CHECK(test.phone.call && test.phone.call->contact == 0);
    run(&test,4000);
    CHECK(!test.phone.call);
}

static void walkingPhone() {
    auto s = warehouseStart();
    auto job = s.phone.order;
    const auto route = s.computer;
    for (int i=0; i<glanceTicks; ++i)
        s = update(s,{.thrustAxes=forward, .look=true, .panX=3, .panY=2});
    CHECK(s.ground.feet.z < staffEntrance.z && s.cabLook.x > 0 && s.cabLook.y > 0);
    CHECK(prepare(s).player.phoneAside == 1 && s.phone.order == job);
    CHECK(s.phone.page == PhonePage::Gigs && gigList(s.phone).count == 1);
    CHECK(s.consignments == s.content.offers);
    tap(&s,gigRow(0));
    tap(&s,deliverTask);
    CHECK(scanning(s.phone));
    tap(&s,phoneBack);
    CHECK(s.phone.page == PhonePage::Job);
    tap(&s,deliveryScan);
    CHECK(scanning(s.phone));
    tap(&s,phoneBack);
    tap(&s,phoneBack);
    // Visit North Ridge without completing the pump delivery.
    auto visit = receiving();
    visit.phone = s.phone;
    visit.ground.place = Place::Foot;
    tap(&visit,gigRow(0));
    sign(&visit);
    CHECK(!paid(visit.phone) && visit.phone.notice == "SCAN FREIGHT FIRST");
    tap(&visit,phoneBack);
    tap(&visit,phoneBack);
    CHECK(gigList(visit.phone).count == 3);
    s.phone = visit.phone;
    CHECK(phoneHit(170,135,s.phone) == PhoneAction::None);
    run(&s,glanceTicks);
    CHECK(!prepare(s).player.phoneAside);
    tap(&s,gigRow(2));
    CHECK(s.phone.order->item == Item::Samples && s.phone.page == PhonePage::Job);
    toggle(&s);
    toggle(&s);
    CHECK(s.phone.page == PhonePage::Job);
    tap(&s,phoneBack);
    tap(&s,gigRow(0));
    CHECK(s.phone.order == job && s.computer == route);
    tap(&s,loadScan);
    auto before = s.cabLook;
    s = update(s,{.look=true,.panX=20});
    CHECK(s.cabLook.x != before.x && !prepare(s).player.phoneAside);
    tap(&s,homeKey);
    auto feet = s.ground.feet;
    run(&s,20,right);
    CHECK(s.ground.feet != feet && s.phone.app == App::Home);
    tap(&s,appTile(int(App::Wms)));
    // Missing rows leave no invisible targets, and the first available
    // job keeps its identity even if the pallet listing is absent.
    s.phone.dispatch.reset();
    s.phone.offers[0].reset();
    CHECK(gigList(s.phone).count == 1);
    CHECK(phoneHit(170,gigRow(1).y+4,s.phone) == PhoneAction::None);
    tap(&s,gigRow(0));
    CHECK(s.phone.order->item == Item::Samples);
}

static void checkScanner() {
    State s = opening();
    toggle(&s);
    tap(&s, loadScan);
    tap(&s, viewfinder);
    CHECK(!s.phone.verified && s.phone.notice == "SCAN ON FOOT");
    CHECK(phoneHit(150,560,s.phone) == PhoneAction::None);
    toggle(&s);
    s = update(s, {.seat = true});
    Vec note = vec_add(palletStand, Vec{0,1.02,.725});
    read(&s, {0,0,11}, note);
    CHECK(s.phone.scanCode.empty());
    auto blocked = s;
    blocked.bay.lifts[size_t(Depot::Central)].truck.position = {0,0,5.2};
    read(&blocked, {0,0,7.0}, note);
    CHECK(!blocked.phone.verified);
    read(&s, {0,0,5.4}, note);
    CHECK(s.phone.verified && s.phone.scanCode == s.content.order->waybill && !s.phone.pickedUp);
    tap(&s, confirmScan);
    CHECK(s.phone.page == PhonePage::Job && s.phone.pickedUp && !paid(s.phone));
    CHECK(phoneHit(100,150,s.phone)==PhoneAction::None);
    CHECK(phoneHit(180,330,s.phone)==PhoneAction::None);
    CHECK(phoneHit(100,420,s.phone)==PhoneAction::Scanner);
    CHECK(s.bay.pallets[0].support == Support::Floor);
    sign(&s);
    CHECK(!paid(s.phone) && s.phone.notice == "WRONG DEPOT");
    tap(&s, phoneBack);
    tap(&s, phoneBack);
    tap(&s, gigRow(2));
    CHECK(s.phone.order == s.content.offers[1] && !s.phone.verified && !s.phone.pickedUp);
    CHECK(s.bay.pallets[0].position == palletStand && s.computer.active == directRoute(Depot::NorthRidge));
    tap(&s, phoneBack);
    tap(&s, gigRow(0));
    CHECK(s.phone.order == s.content.order && s.phone.verified && s.phone.pickedUp);
    s = receiving();
    s = update(s, {.seat = true});
    read(&s, {0,0,-6.3}, {0,deck+1.02,hatch-.16});
    CHECK(!s.phone.verified);
    toggle(&s);
    press(&s, Switch::HatchLock);
    run(&s,lockTicks);
    press(&s, Switch::OpenHatch);
    run(&s, doorTime);
    read(&s, {0,0,-6.3}, {0,deck+1.02,hatch-.16});
    CHECK(s.phone.verified);
    // A verified slip and a different load in the right bin do not pay.
    s.bay.pallets[6].position = inbound;
    sign(&s);
    CHECK(!paid(s.phone) && s.phone.notice == "CHECK BIN IN-01");
}

static void binAddresses() {
    auto s = warehouseStart();
    tap(&s,gigRow(0));
    const auto &job = *s.phone.order;
    CHECK(pickBin(job) == "A-2-03" && dropBin(job) == "IN-01");
    CHECK(job.shipment != job.waybill && job.shipment != job.flightOrder);
    for (char row : {'A','B'}) {
        const Vec across = row == 'A' ? vec_scale(forward, -1.) : forward;
        for (int i=1; i<4; ++i) {
            Bin a{row,1,i}, b{row,1,i+1};
            CHECK(dot(vec_sub(binCentre(b), binCentre(a)),across) > 0);
        }
    }

    // A driver puts the shipment in a different, empty pocket. Its sleeve
    // remains scannable and the issued pickup address stays on the order.
    const Bin other{'A',2,2};
    auto &load = s.bay.pallets[0];
    auto &lift = s.bay.lifts[size_t(Depot::Central)];
    lift.truck.heading = load.angle;
    lift.truck.position = vec_sub(vec_sub(binCentre(other), vec_scale(right, forkReach)), vec_scale(up, shelfHeight));
    lift.lift = 2.23;
    load.position = vec_add(binCentre(other), vec_scale(up, (lift.lift-slot-shelfHeight)));
    load.support = Support::Forks;
    s.phone.held = false;
    s.ground.place = Place::Forklift;
    run(&s,80,{},1);
    CHECK(load.support == Support::Rack && load.position == binCentre(other));
    run(&s,220,vec_scale(forward, -1));
    run(&s,300,up);
    s.ground.place = Place::Foot;
    read(&s,{5.6,0,binCentre(other).z},vec_sub(vec_add(load.position, vec_scale(up, 1.02)), vec_scale(right, .725)));
    CHECK(s.phone.verified && s.phone.scanCode == job.waybill && s.phone.order->shipment == job.shipment);
    CHECK(pickBin(job) == binAddress(pumpBin) && pickBin(job) != binAddress(other));
}

static void sideLanes() {
    for (size_t i=0; i<stock.size(); ++i) {
        const auto &tag = stock[i];
        State s = tag.depot == Depot::Central ? opening() : receiving();
        auto &p = s.bay.pallets[2+i];
        const auto original = p.position;
        const auto mass = s.ship.massKg;
        auto &lift = s.bay.lifts[size_t(tag.depot)];
        Vec intoLane = vec_scale(right, std::copysign(1.,p.position.x));
        s.ground.place = Place::Foot;
        read(&s, vec_sub(vec_sub(original, vec_scale(up, original.y)), vec_scale(intoLane, 2.5)), vec_sub(vec_add(original, vec_scale(up, 1.02)), vec_scale(intoLane, .725)));
        CHECK(!s.phone.verified && s.phone.scanCode == tag.code && s.phone.notice == tag.description);
        toggle(&s);
        s.ground.place = Place::Forklift;
        lift.truck.position = vec_sub(vec_sub(original, vec_scale(up, original.y)), vec_scale(intoLane, forkReach));
        lift.lift = original.y+.12;
        lift.truck.heading = p.angle;
        run(&s, 140, {}, -1);
        CHECK(p.support == Support::Forks && grossKg(p) == tag.kg);
        CHECK(tag.kind != Freight::Ballast || lift.lift < original.y+.65);
        CHECK(tag.kind != Freight::Filters || lift.lift > original.y+.26);
        run(&s, original.y ? 260 : 225, vec_scale(forward, -1));
        run(&s, 220, up);
        run(&s, 530, {}, 1);
        CHECK(p.support == Support::Floor && length(vec_sub(p.position, original)) > .4 && !p.leaking);
        CHECK(s.ship.massKg == mass && s.phone.order == s.content.order);
    }
}

static void cylinders() {
    auto s = opening();
    auto &lift = s.bay.lifts[size_t(Depot::Central)];
    auto &gas = s.bay.pallets[2];
    lift.truck.position = {-3.75,0,3.5};
    lift.truck.heading = -90*rad;
    lift.lift = .85;
    for (double speed : {1., 1.8}) {
        lift.truck.speed = speed;
        run(&s,1,forward);
        CHECK(!lift.truck.speed && gas.leaking == (speed > 1.25));
    }
    const double empty = s.ship.massKg;
    run(&s,610);
    CHECK(grossKg(gas) == 860 && s.ship.massKg == empty);

    // Put an unlisted load through the hatch with Dispatch still open.
    s = opening();
    lift.truck.position = {0,0,hatch+3.9};
    lift.lift = deck+slot+.18;
    gas.support = Support::Forks;
    gas.position = vec_add(vec_add(lift.truck.position, vec_scale(forward, forkReach)), vec_scale(up, (lift.lift-slot)));
    gas.angle = 0;
    auto rushed = s;
    run(&rushed,490,forward);
    CHECK(rushed.bay.pallets[2].leaking);
    run(&s,170,forward);
    run(&s,400,up);
    run(&s,180,{},1);
    CHECK(gas.support == Support::Ship && !gas.leaking && s.ship.massKg == empty+960);
    CHECK(s.bay.pallets[0].position == palletStand && !s.phone.verified);

    for (bool secured : {true,false}) {
        auto r = dispatch();
        r.bay = s.bay;
        r.ship.massKg = s.ship.massKg;
        r.ground.clamp = secured ? closedClamp : CargoClamp{};
        Vec normal = padNormal(Depot::NorthRidge);
        r.position = vec_scale(normal, (moon.radius + eyeHeight + .001));
        r.attitude = padFrame(Depot::NorthRidge);
        r.velocity = vec_scale(normal, -2.);
        r.phase = Phase::Flying;
        run(&r,1);
        CHECK(r.phase == Phase::Parked && r.bay.pallets[2].leaking == !secured);
        run(&r,610);
        CHECK(std::abs(r.ship.massKg - empty - (secured ? 960 : 860)) < .001);
        CHECK(r.phone.order == r.content.order && !paid(r.phone));
    }
}

static State receipt(State s) {
    sign(&s);
    CHECK(s.phone.notice == "SCAN FREIGHT FIRST");
    read(&s, vec_add(outbound, Vec{0,0,2}), vec_add(outbound, Vec{0,1.02,.725}));
    CHECK(s.phone.notice == "WRONG CONSIGNMENT" && !s.phone.verified);
    const auto pos = s.bay.pallets[0].position;
    read(&s, vec_add(pos, vec_scale(forward, 2)), vec_add(pos, Vec{0,1.02,-.725}));
    CHECK(s.phone.verified);
    tap(&s, phoneBack);
    tap(&s, pickupButton);
    CHECK(s.phone.pickedUp);
    auto forks = s;
    forks.bay.pallets[0].support = Support::Forks;
    sign(&forks);
    CHECK(!paid(forks.phone));
    auto outside = s;
    outside.bay.pallets[0].position.x += 1.1;
    sign(&outside);
    CHECK(!paid(outside.phone));
    sign(&s);
    CHECK(paid(s.phone) && s.phone.balance == 360 && prepare(s).orderClosed);
    CHECK(s.phone.page == PhonePage::Job);
    sign(&s);
    CHECK(s.phone.notice == "ALREADY PAID" && s.phone.balance == 360);
    toggle(&s);
    return s;
}

static void swapCell(State *s) {
    double mass = s->ship.massKg, fuel = s->fuelKg;
    auto &rackCells = s->bay.counters[size_t(nearestDepot(s->position))].rack;
    click(s, {2.12,0,-6.45}, cellSocket, Switch::Socket);
    CHECK(!s->bay.socket && !s->fuelKg && s->bay.carriedCell == fuel && s->ship.massKg == mass - fuel);
    click(s, {4.48,0,-1.85}, rack(1), Switch::RackRight);
    CHECK(s->bay.carriedCell == fuel && rackCells[1] == 54.);
    click(s, {3.93,0,-1.85}, rack(0), Switch::RackLeft);
    CHECK(!s->bay.carriedCell && rackCells[0] == fuel);
    click(s, {4.48,0,-1.85}, rack(1), Switch::RackRight);
    CHECK(!rackCells[1] && s->bay.carriedCell == 54.);
    click(s, {2.12,0,-6.45}, cellSocket, Switch::Socket);
    CHECK(s->bay.socket && s->fuelKg == 54 && !s->bay.carriedCell && s->ship.massKg == mass - fuel + 54);
}

static void accept(State *s, int i) {
    const auto computer = s->computer;
    const auto offer = s->phone.offers[i];
    if (!s->phone.held) toggle(s);
    if (scanning(s->phone)) tap(s,phoneBack);
    tap(s, phoneBack);
    tap(s, gigRow(i));
    CHECK(s->phone.order == offer && !paid(s->phone) && !s->phone.verified);
    CHECK(!prepare(*s).orderClosed && !s->phone.pickedUp && s->computer == computer);
    toggle(s);
}

static void depart(State *s) {
    const auto site = nearestDepot(s->position);
    const auto dest = site == Depot::Central ? Depot::NorthRidge : Depot::Central;
    press(s, Switch::CloseHatch);
    run(s, doorTime);
    if (!isLocked(s->ground.shutter)) {
        click(s, {-.98,0,hatch+1.2}, vec_sub(hatchSpindle, vec_scale(up, .16)), Switch::HatchLock);
        run(s,lockTicks);
    }
    face(s, {stairX,0,hatch + 2.6}, {stairX,1.65,hatch});
    run(s, 200, forward);
    CHECK(s->ground.feet.y == deck && s->ground.feet.z < hatch - .45);
    press(s, Switch::CloseStair);
    run(s,doorTime);
    press(s,Switch::StairLock);
    run(s,lockTicks);
    press(s,Switch::BridgeRequest);
    run(s, 368, forward);
    run(s, 64, right);
    run(s, 64, forward);
    *s = update(*s, {.seat = true});
    CHECK(s->ground.place == Place::Pilot);
    CHECK(!cellOnline(*s) && prepare(*s).onBattery);
    for (int i=0; i<startTicks; ++i) *s = update(*s,{.heldButton=Switch::Start});
    CHECK(cellOnline(*s));
    run(s, bridgeOpen);
    CHECK(!atBerth(*s) && s->ground.bridges[size_t(site)].stroke == 0);
    CHECK(s->bay.counters[size_t(site)].rack[0] == spareFuelKg && !s->bay.counters[size_t(site)].rack[1]);
    operateComputer(s, {NavKey::Choose, int(depots[size_t(dest)].fix)});
    operateComputer(s, {NavKey::Execute});
    CHECK(prepare(*s).hud.targetPad == depots[size_t(dest)].fix && s->computer.active == directRoute(dest));
    press(s, Switch::Parking);
    run(s, 1450, forward);
    run(s, 750, up);
    CHECK(onFlightPad(*s) && !s->ground.gear.speed);
    press(s, Switch::Parking);
    press(s, Switch::Engines);
    press(s, Switch::Rcs);
    CHECK(s->ground.engines);
}

static void flyLeg(State *s, bool loaded) {
    const auto site = nearestDepot(s->position);
    const auto dest = site == Depot::Central ? Depot::NorthRidge : Depot::Central;
    if (s->reverser.reverseSelected) {
        *s = update(*s,{.toggleReverser=true});
        run(s,s->reverser.ticksLeft);
    }
    // Start on the pad heading 7.2 degrees off the reciprocal course.
    s->position = vec_scale(padNormal(site), (moon.radius + eyeHeight));
    s->attitude = compose(padFrame(site), turn(vec_scale(up, ((site == Depot::Central ? 7.2 : 187.2) * rad))));
    *s = update(*s, {.wheel = 20});
    // A return leg can start with the throttle already at full travel.
    for (int i = 0; i < 300 && prepare(*s).hud.climb < 10.5; ++i) run(s, 1, up);
    *s = update(*s, {.wheel = -17});
    *s = update(*s, {.wheel = loaded ? -2. : -3., .fine = true});
    run(s, 120, {}, -1);
    run(s, 120, {}, 1);
    run(s, 580);
    CHECK(s->phase == Phase::Flying && std::abs(prepare(*s).hud.padRight) < .01);
    run(s, 1229, vec_add(up, forward));
    *s = update(*s, {.thrustAxes = up, .toggleReverser = true});
    run(s, s->reverser.ticksLeft, up);
    run(s, 5265, vec_add(up, forward));
    run(s, 36, up);
    *s = update(*s, {.wheel = 18});
    for (int i = 0; i < 3000 && s->phase == Phase::Flying; ++i) {
        auto h = prepare(*s).hud;
        run(s, 1, h.climb < -1 && h.stop && *h.stop + .5 > h.clearance ? up : Vec{});
    }
    std::printf("Flight with %s landed %.2f m from target with %.2f kg left\n",
                loaded ? "pallet" : "carton", prepare(*s).hud.padDistance, s->fuelKg);
    CHECK(s->phase == Phase::Parked && prepare(*s).hud.onPad && prepare(*s).depot == dest);
    CHECK(!s->computer.active.count && s->fuelKg > 0 && s->fuelKg < 32);
}

// Isolate the approach by starting on the centre line with the existing cargo and phone.
static void dock(State *s) {
    const auto site = nearestDepot(s->position);
    run(s, 240);
    CHECK(!s->ground.gear.speed);
    s->position = vec_scale(padNormal(site), (moon.radius + eyeHeight));
    s->attitude = terminalFrame(site);
    press(s, Switch::Engines);
    press(s, Switch::Taxi);
    press(s, Switch::Parking);
    run(s, 2000, vec_scale(forward, -1));
    CHECK(approach(*s).contact && !s->ground.gear.speed);
    press(s, Switch::Parking);
    *s = update(*s,{.seat=true});
    CHECK(s->ground.place == Place::Foot);
    s->cabLook = {};
    run(s,60,vec_scale(forward, -1));
    run(s,61,vec_scale(right, -1));
    run(s,310,vec_scale(forward, -1));
    CHECK(length(vec_sub(vec_add(s->ground.feet, vec_scale(up, 1.65)), aisleKey(3))) < 1.4);
    press(s,Switch::BridgeRequest);
    run(s,bridgeOpen);
    run(s,310,forward);
    run(s,61,right);
    run(s,60,forward);
    *s = update(*s,{.seat=true});
    CHECK(s->ground.place == Place::Pilot);
    CHECK(atBerth(*s) && prepare(*s).depot == site);
}

static void premium(State s) {
    CHECK(s.phone.deliveries == 1 && s.phone.recent[0].order == s.content.order);
    toggle(&s);
    tap(&s,homeKey);
    tap(&s,appTile(int(App::Store)));
    tap(&s,storeButton(0));
    tap(&s,storeButton(1));
    run(&s,installTicks);
    tap(&s,storeButton(0));
    CHECK(s.phone.app == App::Rush);
    tap(&s,brokerButton);
    CHECK(s.phone.accounts[0].member && brokerAction(s.phone,1) == PhoneAction::None);
    tap(&s,brokerButton);
    CHECK(s.phone.app == App::Wms && s.phone.order == s.content.offers[1]);
    CHECK(s.phone.bonus == 60 && !s.phone.verified);
    read(&s,{-5.85,0,-1.25},shelf(1));
    CHECK(s.phone.verified);
    tap(&s,phoneBack);
    auto missingReport = s;
    tap(&s,pickupButton);
    // Park the booking and reopen it through WMS. The supplement follows the waybill.
    tap(&s,phoneBack);
    tap(&s,gigRow(0));
    CHECK(!s.phone.bonus);
    tap(&s,phoneBack);
    tap(&s,gigRow(1));
    CHECK(s.phone.bonus == 60 && s.phone.pickedUp);
    for (auto *test : {&s,&missingReport}) {
        auto &r = *test;
        r.position = dispatch().position;
        r.attitude = terminalFrame(Depot::Central);
        r.bay.counters[size_t(Depot::NorthRidge)].shelf[1] = -1;
        r.bay.counters[size_t(Depot::Central)].tray = 1;
        sign(&r);
        sign(&r);
        CHECK(paid(r.phone) && r.phone.deliveries == 2);
        CHECK(r.phone.recent[0].order == r.content.offers[1]);
        CHECK(r.phone.recent[1].order == r.content.order);
        CHECK(r.phone.recent[0].bonus == (r.phone.pickedUp ? 60 : 0));
        CHECK(r.phone.balance == (r.phone.pickedUp ? 605 : 545));
        CHECK(scanning(r.phone));
        tap(&r,phoneBack);
        tap(&r,phoneBack);
        tap(&r,gigRow(1));
        CHECK(!r.phone.bonus && !r.phone.verified && !r.phone.pickedUp);
    }
}

static void parcel(State s) {
    accept(&s, 1);
    Vec feet{-5.85,0,-1.25};
    read(&s, feet, shelf(0));
    CHECK(s.phone.notice == "WRONG CONSIGNMENT" && !s.phone.verified);
    read(&s, feet, shelf(1));
    CHECK(s.phone.verified && s.phone.scanCode == s.phone.order->waybill);
    tap(&s, phoneBack);
    tap(&s, pickupButton);
    CHECK(s.phone.pickedUp);
    toggle(&s);
    click(&s, feet, shelf(0), Switch::ShelfLeft);
    click(&s, feet, shelf(1), Switch::ShelfMiddle);
    CHECK(s.bay.carried == 0 && s.bay.counters[size_t(Depot::NorthRidge)].shelf[1] == 1);
    auto wrong = s;
    click(&s, feet, shelf(0), Switch::ShelfLeft);
    click(&s, feet, shelf(1), Switch::ShelfMiddle);
    CHECK(s.bay.carried == 1 && s.bay.counters[size_t(Depot::NorthRidge)].shelf[1] < 0);
    for (State *test : {&wrong, &s}) {
        auto &r = *test;
        const auto mass = r.ship.massKg;
        depart(&r);
        CHECK(r.ship.massKg == mass + 2);
        flyLeg(&r, false);
        dock(&r);
        r = update(r, {.seat = true});
        CHECK(std::abs(r.ship.massKg - mass - 2 + 54 - r.fuelKg) < .001);
        sign(&r);
        CHECK(!paid(r.phone) && r.phone.notice == "CHECK DESK TRAY");
        toggle(&r);
        click(&r, {6.49,0,-1.35}, vec_sub(tray, vec_scale(up, cartonHalf.y)), Switch::Tray);
        CHECK(r.bay.carried < 0);
        sign(&r);
    }
    CHECK(!paid(wrong.phone) && wrong.phone.balance == 360);
    CHECK(paid(s.phone) && s.phone.balance == 545);
    auto other = s;
    accept(&other, 0);
    CHECK(other.phone.order == s.content.offers[0]);
    const auto first = s.phone.order;
    const auto kits = s.phone.offers[1];
    CHECK(kits->shipment != first->shipment);
    CHECK(kits->waybill != first->waybill && kits->target == Depot::NorthRidge);
    CHECK(kits->cargo == "SAMPLE KITS");
    CHECK(pickBin(*kits) == "DESK TRAY" && dropBin(*kits) == "C-1-02");
    sign(&s);
    CHECK(s.phone.order == first && s.phone.offers[1] == kits);
    CHECK(s.phone.notice == "ALREADY PAID" && s.phone.balance == 545);
    accept(&s,1);
    CHECK(s.phone.balance == 545);
    auto fresh = update(s, {.restart = true});
    CHECK(fresh.phone.balance == 0 && fresh.phone.order == s.content.order);

    // Fly the same case back with a fresh label and the original world.
    swapCell(&s);
    const Vec desk{6.49,0,-1.35};
    read(&s,desk,tray);
    CHECK(s.phone.verified && s.phone.scanCode == kits->waybill);
    sign(&s);
    CHECK(s.phone.notice == "WRONG DEPOT" && s.phone.balance == 545);
    toggle(&s);
    click(&s,desk,tray,Switch::Tray);
    CHECK(s.bay.carried == 1 && s.bay.counters[size_t(Depot::Central)].tray == -1);
    s.ground.feet = {stairX,deck,hatch-1.5};
    press(&s,Switch::StairLock);
    run(&s,lockTicks);
    press(&s,Switch::OpenStair);
    run(&s,doorTime);
    depart(&s);
    flyLeg(&s,false);
    dock(&s);
    s = update(s,{.seat=true});
    sign(&s);
    CHECK(!paid(s.phone) && s.phone.notice == "CHECK C-1-02");
    toggle(&s);
    click(&s,feet,shelf(1),Switch::ShelfMiddle);
    sign(&s);
    CHECK(paid(s.phone) && s.phone.balance == 730);
    accept(&s,1);
    CHECK(s.phone.order->target == Depot::Central && s.phone.order->cargo == first->cargo);
    CHECK(s.phone.order->waybill != first->waybill && s.phone.order->waybill != kits->waybill);
    read(&s,feet,shelf(1));
    CHECK(s.phone.verified && s.phone.scanCode == s.phone.order->waybill);
}

// The receiving bin must leave room for a loaded truck to turn into the bridge.
static void valve(State s) {
    accept(&s, 0);
    read(&s, vec_add(outbound, Vec{0,0,2}), vec_add(outbound, Vec{0,1.02,.725}));
    CHECK(s.phone.verified);
    toggle(&s);
    auto &lift = s.bay.lifts[size_t(Depot::NorthRidge)];
    face(&s, vec_add(lift.truck.position, Vec{-1.38,0,.34}), outbound);
    s = update(s, {.seat = true});
    CHECK(driving(s));
    // Swing right around the pump, straighten up and lift the valve block.
    const Vec left = vec_scale(right, -1), back = vec_scale(forward, -1);
    run(&s, 50, right);
    run(&s, 304, vec_add(forward, right));
    run(&s, 57, forward);
    run(&s, 186, left);
    run(&s, 35, vec_add(forward, left));
    run(&s, 300, up);
    CHECK(prepare(s).loadStatus == LoadStatus::Aligned);
    run(&s, 320, {}, -1);
    CHECK(s.bay.pallets[1].support == Support::Forks);
    run(&s, 264, back);
    run(&s, 300, up);
    run(&s, 50, left);
    run(&s, 290, vec_add(forward, left));
    run(&s, 127, forward);
    run(&s, 204, vec_add(forward, right));
    run(&s, 820, forward);
    CHECK(prepare(s).loadStatus == LoadStatus::AtHatch);
    run(&s, 200, {}, 1);
    CHECK(s.bay.pallets[1].support == Support::Ship && s.ship.massKg == 10000);
    run(&s, 445, back);
    run(&s, 360, up);
    CHECK(bridgeClear(s.bay, Depot::NorthRidge));
    s = update(s, {.seat = true});
    CHECK(s.ground.place == Place::Foot);
    click(&s, {-1.11,0,hatch+1.05}, palletGrip(false), Switch::PalletLever);
    run(&s,clampTicks);
    CHECK(clampedCargo(s.ground));
    // Carry a second order across the same sill and collect both payments.
    accept(&s,1);
    Vec feet{-5.85,0,-1.25};
    read(&s,feet,shelf(1));
    CHECK(s.phone.verified);
    toggle(&s);
    click(&s,feet,shelf(1),Switch::ShelfMiddle);
    CHECK(s.bay.carried == 1);
    depart(&s);
    const auto leftBehind = s.bay.lifts[size_t(Depot::NorthRidge)];
    flyLeg(&s, true);
    dock(&s);
    CHECK(leftBehind == s.bay.lifts[size_t(Depot::NorthRidge)] && onDeck(s.bay));
    s = unload(s, Depot::Central, 1);
    sign(&s);
    CHECK(!paid(s.phone) && s.phone.notice == "CHECK DESK TRAY");
    toggle(&s);
    click(&s, {6.49,0,-1.35}, vec_sub(tray, vec_scale(up, cartonHalf.y)), Switch::Tray);
    sign(&s);
    CHECK(paid(s.phone) && s.phone.balance == 545);
    tap(&s,phoneBack);
    tap(&s,gigRow(0));
    CHECK(s.phone.order->item == Item::Valve && s.phone.verified && !paid(s.phone));
    sign(&s);
    CHECK(paid(s.phone) && s.phone.balance == 965);
    auto axle = s;
    tap(&axle,homeKey);
    tap(&axle,appTile(int(App::Store)));
    tap(&axle,storeButton(1));
    run(&axle,installTicks);
    tap(&axle,storeButton(1));
    tap(&axle,brokerButton);
    tap(&axle,brokerButton);
    CHECK(axle.phone.accounts[1].member && axle.phone.bonus == 120);
    CHECK(axle.phone.order == s.phone.offers[0] && axle.phone.deliveries == 3);
    const auto old = s.phone.order;
    const auto stock = s.bay.pallets;
    accept(&s,0);
    CHECK(s.phone.order->shipment != old->shipment);
    CHECK(s.phone.order->target == Depot::NorthRidge && s.phone.order->waybill != old->waybill);
    CHECK(pickBin(*s.phone.order) == "IN-01" && dropBin(*s.phone.order) == "OUT-01");
    CHECK(s.bay.pallets == stock);
    auto pos = stock[1].position;
    read(&s,vec_add(pos, vec_scale(forward, 2)),vec_add(pos, Vec{0,1.02,-.725}));
    CHECK(s.phone.verified && s.phone.scanCode == s.phone.order->waybill);
    // Isolate the receiving check. The original pump still occupies IN-01.
    s.position = receiving().position;
    s.attitude = terminalFrame(Depot::NorthRidge);
    s.ground.bridges[size_t(Depot::Central)] = {};
    s.ground.bridges[size_t(Depot::NorthRidge)] = {bridgeOpen,true};
    sign(&s);
    CHECK(!paid(s.phone) && s.phone.notice == "CHECK BIN OUT-01");
    s.bay.pallets[1] = {outbound,0,Support::Floor,Depot::NorthRidge};
    sign(&s);
    CHECK(paid(s.phone) && s.phone.balance == 1385 && s.phone.offers[0]->target == Depot::Central);
}

static void firstDelivery() {
    auto s = newGame();
    run(&s,57,forward);
    s = update(s,{.seat=true});
    run(&s,seatTicks+combinerTicks);
    CHECK(s.ground.place == Place::Pilot && prepare(s).phoneDocked);
    flyLeg(&s,true);
    CHECK(prepare(s).corridor.taxi == TaxiGuide::ToDock);
    dock(&s);
    CHECK(prepare(s).corridor.taxi == TaxiGuide::None);
    s = unload(s,Depot::NorthRidge,0);
    sign(&s);
    CHECK(paid(s.phone) && s.phone.balance == 360);
}

int main() {
    firstDelivery();
    walkingPhone();
    handset();
    checkScanner();
    binAddresses();
    sideLanes();
    cylinders();
    auto s = receipt(unload(receiving(), Depot::NorthRidge, 0));
    CHECK(!s.phone.dispatch);
    premium(s);
    swapCell(&s);
    parcel(s);
    valve(s);
}
