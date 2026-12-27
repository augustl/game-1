#include "prepare.hpp"
#include "player.hpp"
#include "transfer.hpp"
#include "freight.hpp"
#include <algorithm>

std::optional<double> stoppingDistance(double sink, double braking) {
    if (sink <= 0) return 0;
    if (braking <= 0) return std::nullopt;
    return .5 * sink * sink / braking;
}

// Project a lift-only burn at fixed attitude, mass and local gravity. Step
// through the short engine response, then solve the rest at steady thrust.
static std::optional<double> liftStop(const State &s, double sink, double verticalAccel, double gravity) {
    if (sink <= 0) return 0;
    if (!s.ground.engines || !cellOnline(s)) return std::nullopt;
    double throttle = s.actualThrottle, lift = s.output.lift;
    double distance = 0, impulse = 0;
    const double limit = powerLimit(s.maintenance.loops[1]);
    while (throttle != s.throttle || lift != std::min(s.throttle, limit)) {
        throttle = nextThrottle(throttle, s.throttle);
        lift = nextLift(lift, std::min(throttle, limit), true);
        const double braking = verticalAccel * lift - gravity;
        if (braking * dt >= sink) break;
        distance += (sink - .5 * braking * dt) * dt;
        sink -= braking * dt;
        impulse += lift * s.ship.type.liftN * dt;
    }
    const double braking = verticalAccel * lift - gravity;
    auto rest = stoppingDistance(sink, braking);
    if (!rest) return std::nullopt;
    impulse += lift * s.ship.type.liftN * sink / braking;
    if (!unlimited(s.job) && impulse > s.fuelKg * exhaustSpeed) return std::nullopt;
    return distance + *rest;
}

std::optional<SolarClock> solarHit(SolarClock clock, double x, double y, bool dragging) {
    if (dragging || solarTrack.contains(x, y)) {
        double hour = 24 * (x - solarTrack.x) / solarTrack.w;
        return SolarClock{std::clamp(hour, 0., 24 - 1. / 60)};
    }
    for (int i = 0; i < 4; ++i)
        if (solarPreset(i).contains(x, y)) return SolarClock{presetHours[i]};
    if (cycleButton.contains(x, y)) return SolarClock{clock.hour, !clock.cycling};
    if (defaultButton.contains(x, y)) return SolarClock{};
    return std::nullopt;
}

std::optional<Weather> weatherHit(double x, double y) {
    for (int i = 0; i <= int(Weather::Fog); ++i)
        if (weatherPreset(i).contains(x, y)) return Weather(i);
    return std::nullopt;
}

std::optional<Wind> windHit(double x, double y) {
    for (int i = 0; i <= int(Wind::Gale); ++i)
        if (windPreset(i).contains(x, y)) return Wind(i);
    return std::nullopt;
}

PhoneAction phoneHit(double x, double y, const Phone &phone) {
    if (homeKey.contains(x,y)) return PhoneAction::Home;
    if (phone.app == App::Home) {
        for (int i = 0; i < int(launch.size()); ++i)
            if (appTile(i).contains(x,y) && installed(phone,App(i))) return launch[i];
        if (stopwatch.contains(x,y)) return PhoneAction::Stopwatch;
        if (clearTime.contains(x,y)) return PhoneAction::ClearTime;
    }
    if (phone.app == App::Dialler) {
        if (phone.call && hangUp.contains(x,y)) return PhoneAction::HangUp;
        if (!phone.call)
            for (int i = 0; i < int(contacts.size()); ++i)
                if (callButton(i).contains(x,y)) return contacts[i].dial;
    }
    for (int i = 0; i < int(brokers.size()); ++i) {
        const auto &b = brokers[i];
        if (phone.app == b.app && brokerButton.contains(x,y)) return brokerAction(phone,i);
        if (phone.app == App::Store && storeButton(i).contains(x,y)) {
            if (installed(phone,b.app)) return launch[size_t(b.app)];
            return phone.accounts[i].downloaded ? PhoneAction::None : b.download;
        }
    }
    if (phone.app != App::Wms) return PhoneAction::None;
    auto page = phone.page;
    if (page == PhonePage::Gigs || !phone.order) {
        auto list = gigList(phone);
        for (int i=0; i<list.count; ++i)
            if (gigRow(i).contains(x,y)) return list.rows[i].open;
        return PhoneAction::None;
    }
    if (gigsBack.contains(x,y)) return PhoneAction::Gigs;
    if (jobTab.contains(x, y)) return PhoneAction::Job;
    if (billTab.contains(x, y)) return PhoneAction::Waybill;
    if (page == PhonePage::Scanner) {
        if (readButton.contains(x,y) || viewfinder.contains(x,y)) return PhoneAction::Read;
    } else if (scanTab.contains(x,y)) return PhoneAction::Scanner;
    if (page == PhonePage::Job && phone.verified && !paid(phone) && !phone.pickedUp && pickupButton.contains(x,y))
        return PhoneAction::Pickup;
    return PhoneAction::None;
}

static double visionLoss(Pilot pilot) {
    // Sight returns over the final two seconds before control returns.
    if (pilot.unconsciousTicks > 0) return std::min(1., pilot.unconsciousTicks * dt / 2);
    return std::clamp((pilot.strain - .4) / .6, 0., 1.);
}

static EnginePanel enginePanel(const State &s) {
    EnginePanel panel{};
    panel.zeroThrottle = s.primaryThrustRequested && s.throttle == 0;
    const auto &r = s.reverser;
    panel.caution = r.reverseSelected || r.ticksLeft;
    if (r.ticksLeft && s.output.main != 0)
        panel.mode = "SPOOL DOWN";
    else if (r.ticksLeft)
        panel.mode = r.reverseSelected ? "DEPLOYING" : "RETRACTING";
    else
        panel.mode = r.reverseSelected ? "REV DEPLOYED" : "MAIN FWD";
    if (!s.ground.engines) panel.mode = s.cockpit.steering == Steering::Taxi ? "TAXI" : "ISOLATED";
    if (s.ground.place == Place::Pilot) {
        if (s.ground.parking && s.phase == Phase::Parked && !dockHasRating(s, ShipRating::T))
            panel.parkLock = phoneDocked(s) ? "T REQ" : "DOCK PHONE";
        if (!s.ground.engines && !dockHasRating(s, s.ship.required))
            panel.thrustLock = !phoneDocked(s) ? "DOCK PHONE" :
                               s.ship.required == ShipRating::A ? "A REQ" :
                               s.ship.required == ShipRating::B ? "B REQ" : "C REQ";
    }
    panel.output = s.output;
    const Vec jet = s.output.jets;
    panel.jetLevel = std::max({std::abs(jet.x), std::abs(jet.y), std::abs(jet.z)});
    panel.jetLabel = "JETS";
    if ((jet.x != 0) + (jet.y != 0) + (jet.z != 0) == 1) {
        if (jet.x) panel.jetLabel = jet.x > 0 ? "RIGHT" : "LEFT";
        if (jet.y) panel.jetLabel = "DOWN";
        if (jet.z) panel.jetLabel = jet.z > 0 ? "AFT" : "FWD";
    }
    return panel;
}

Stick displayedStick(const State &s) {
    Stick stick = stickPosition(s);
    stick.x = std::clamp(stick.x-s.rotationKeys.z, -1., 1.);
    stick.y = std::clamp(stick.y-s.rotationKeys.x, -1., 1.);
    if (s.cockpit.steering == Steering::Taxi && s.phase == Phase::Parked) stick = s.ground.taxiStick;
    return stick;
}

// Finger paddles wrap over the forward lip, pinky to index.
static GripFace paddle(Vec grip, bool held, double x) {
    Vec normal{0,.96,.28};
    Vec centre = grip + Vec{x,.048,-.066} - normal*(held ? .007 : 0);
    return {centre,right,{0,.28,-.96},.028,.043,.026};
}

static GripFace thumbRocker(Vec grip, Vec axis, Vec top, double side) {
    return {grip+Vec{.093,.019,0}+top*(side*.020),axis,top,.042,.039,.019};
}

GripFaces gripFaces(const State &s, Stick stick) {
    const auto held = thrustKeyPositions(s);
    Vec grip = throttleGrip(s.throttle);
    auto frame = stickFrame(stick,s.cockpit.steering);
    // Both halves share one pivot. Pressing either end raises the other.
    Vec thumbAxis{.8,-.6,0};
    Vec thumbTop = turn(thumbAxis*((int(held[6])-int(held[2]))*.29)).apply(forward);
    Vec lever = grip + Vec{.060,held[0] ? .066 : .029,held[0] ? .068 : .058};
    // The trigger has an inboard lip visible beside the index finger.
    Vec trigger = frame.point({-.078,.114,held[1] ? .002 : -.016});
    return {{
        {lever,right,{0,.6,-.8},.050,.025,.019},
        {trigger,frame.x,frame.y*.6-frame.z*.8,.043,.032,.020},
        thumbRocker(grip,thumbAxis,thumbTop,1),
        paddle(grip,held[3],-.070), paddle(grip,held[4],-.010), paddle(grip,held[5],-.040),
        thumbRocker(grip,thumbAxis,thumbTop,-1), paddle(grip,held[7],.020)
    }};
}

static bool aimed(Vec eye, Vec ray, Vec pos, double radius) {
    Vec delta = pos - eye;
    double t = dot(delta, ray);
    return t > 0 && length(delta) <= 2.23 && length(delta-ray*t) < radius;
}

static bool portHit(Vec eye, Vec ray, const Lift &lift, bool carriedPack) {
    if (lift.charger >= 0 || lift.tip.angle || (!lift.booster && !carriedPack)) return false;
    Vec port = chargePort(lift);
    return dot(eye-port,rearward(lift)) > 0 && aimed(eye, ray, port,.22);
}

static Switch doorButton(const Scene &s, Vec ray, bool inside) {
    Vec eye = s.berthEye;
    Vec normal = inside ? right : forward * -1;
    for (int i = 0; i < 4; ++i) {
        Vec cap = serviceButton(i, inside) - normal * s.buttonDepth[(inside ? 4 : 0) + i];
        double distance = dot(cap - eye, normal) / dot(ray, normal);
        if (distance <= 2.65 && length(eye + ray * distance - cap) <= capRadius)
            return Switch(int(Switch::OpenHatch) + i);
    }
    return Switch::None;
}

static Vec relativeHit(Vec eye, Vec ray, Vec centre) {
    return eye + ray * ((centre.z - eye.z) / ray.z) - centre;
}

static bool buttonHit(Vec eye, Vec ray, Vec button) {
    Vec p = relativeHit(eye, ray, button);
    return std::abs(p.x) <= buttonWidth / 2 && std::abs(p.y) <= buttonHeight / 2;
}

Switch cockpitHit(const Scene &s, double x, double y) {
    if (s.camera == View::Chase || s.phone.held || s.phase == Phase::Crashed)
        return Switch::None;
    if (s.school.desktop()) {
        x += 560;
        y += 315;
        if (schoolExit.contains(x,y)) return Switch::SchoolExit;
        if (s.school.paused && schoolResume.contains(x,y)) return Switch::SchoolPause;
        if (s.school.session == Session::Menu && !s.school.paused) {
            for (int i=0; i<int(Lesson::Count); ++i)
                if (lessonButton(i).contains(x,y) && unlocked(Lesson(i),s.phone.licence))
                    return Switch(int(Switch::SchoolForks)+i);
        } else if (s.school.session != Session::Menu) {
            if (schoolMenu.contains(x,y)) return Switch::SchoolMenu;
            if (schoolRetry.contains(x,y)) return Switch::SchoolRetry;
        }
        return Switch::None;
    }
    if (s.warehouseView) {
        if (s.ground.place != Place::Foot) return Switch::None;
        Vec ray = unit(s.viewForward + (s.viewRight * x - s.viewUp * y) * (1. / (s.bayFocal * s.zoom)));
        Vec eye = s.berthEye;
        if (s.district.carried!=Lunch::None) {
            Vec p = Vec{x,-y,0} * (-lunchPosition.z / (s.bayFocal*s.zoom)) - lunchPosition;
            if (std::abs(p.x)<.12 && std::abs(p.y)<.065) return Switch::Eat;
        }
        Switch facility = facilityHit(s.district, eye, ray);
        if (s.district.active || facility != Switch::None) return facility;
        if (s.parkedLift) {
            if (aimed(eye, ray, boostCradle,.25)) return Switch::BoostCradle;
            for (int i : {0,1}) {
                Vec plug = plugPosition(i,s.bay,*s.parkedLift);
                auto *lift = connectedTruck(i,s.bay,*s.parkedLift);
                Vec normal = lift ? rearward(*lift) : forward * -1.;
                if (dot(eye-plug,normal) > 0 && aimed(eye, ray, plug + normal*.1,.18))
                    return i ? Switch::ChargeRight : Switch::ChargeLeft;
            }
        }
        if (portHit(eye, ray, s.bay, s.carriedPack.has_value())) return Switch::TruckPort;
        if (s.parkedLift && portHit(eye, ray, *s.parkedLift, s.carriedPack.has_value())) return Switch::SparePort;
        if (auto sw = freightHit(eye, ray); sw != Switch::None) return sw;
        // Only the exposed side of a shut door has a handle. Match the
        // projecting lever, including its hub, in the local face plane.
        const bool inside = s.ground.feet.z <= hatch;
        const auto &door = inside ? s.ground.airstair : s.ground.shutter;
        double side = inside ? -1. : 1.;
        if (!door.travel && ray.z * side < 0) {
            Vec hub = (inside ? stairSpindle : hatchSpindle) - forward * (side * handleDepth(door));
            double t = (hub.z - eye.z) / ray.z;
            Vec delta = eye + ray*t - hub;
            Vec arm{side * std::sin(lockAngle(door)), -std::cos(lockAngle(door)), 0};
            double along = std::clamp(dot(delta, arm), 0., handleLength);
            // The outside button box can hide the handle from the steps.
            double atPanel = eye.x + ray.x * ((servicePanel.z - eye.z) / ray.z);
            bool visible = inside ? eye.x < -1.5 : eye.z <= servicePanel.z || atPanel > servicePanel.x + .17;
            if (visible && t > 0 && t < 2.35 && length(delta - arm*along) < .047)
                return inside ? Switch::StairLock : Switch::HatchLock;
        }
        if (ray.x < 0 && eye.x > stairPanel.x && eye.x < -1.5 && s.ground.feet.y == deck) {
            for (int i = 0; i < int(std::size(aisleKeys)); ++i) {
                Vec key = aisleKey(i);
                if (aisleKeys[i] == Switch::BridgeRequest) key.x -= s.buttonDepth[dockButton];
                double distance = (key.x - eye.x) / ray.x;
                Vec delta = eye + ray * distance - key;
                if (distance > 0 && distance < 1.4 && std::abs(delta.z) < (i < 3 ? .048 : .065) &&
                    std::abs(delta.y) < (i < 3 ? .024 : .04)) return aisleKeys[i];
            }
            return doorButton(s, ray, true);
        }
        if (ray.z >= 0 || eye.z <= hatch) return Switch::None;
        if (s.ground.shutter.travel == doorTime) {
            Vec grip = palletGrip(s.ground.secured);
            double reach = (grip.z - eye.z) / ray.z;
            Vec delta = eye + ray * reach - grip;
            // The outside switch housing can hide the grip from the stair side.
            double atPanel = eye.x + ray.x * ((servicePanel.z - eye.z) / ray.z);
            if (reach <= 1.65 && (eye.z < servicePanel.z || atPanel > servicePanel.x + .17) &&
                std::abs(delta.x) <= .105 && std::abs(delta.y) <= .05)
                return Switch::PalletLever;
        }
        if (eye.z <= servicePanel.z) return Switch::None;
        return doorButton(s, ray, false);
    }
    const auto q = s.cabinToView;
    const Vec ray = Rotation{q.w, q.v * (-1)}.apply({x, -y, -focalLength * cockpitScale * s.zoom});
    Vec origin = cockpitRest.apply(s.cabinEye), direction = cockpitRest.apply(ray);
    Vec face = unit(freightScreen * -1);
    if (dot(direction, face) < 0) {
        Vec xAxis = unit(cross(up, face));
        for (int i = 0; i < 3; ++i) {
            Vec p = origin - freightKey(i);
            p = p - direction * (dot(p, face) / dot(direction, face));
            if (std::abs(dot(p, xAxis)) <= .048 && std::abs(dot(p, cross(face,xAxis))) <= .023)
                return cameraKeys[i];
        }
    }
    const Rotation toSeat = turn(up * -s.player.seatYaw);
    Vec seatRay = toSeat.apply(direction);
    Vec seatedEye = seatPivot + toSeat.apply(origin - seatPivot);
    double closest = 1e6;
    Switch control = Switch::None;
    for (size_t i=0; i<s.grips.size(); ++i) {
        const auto &face = s.grips[i];
        Vec normal = cross(face.across,face.top);
        double slope = dot(seatRay,normal);
        if (slope >= -.001) continue;
        double t = dot(face.centre-seatedEye,normal)/slope;
        if (t<=0 || t>=closest) continue;
        Vec d = seatedEye + seatRay*t - face.centre;
        if (std::abs(dot(d,face.across)) <= face.width*.5 &&
            std::abs(dot(d,face.top)) <= face.height*.5) {
            closest = t;
            control = thrustKeys[i];
        }
    }
    if (control!=Switch::None) return control;
    if (seatRay.y < -.001) {
        Vec grip = throttleGrip(s.throttle) + throttleDrag;
        Vec p = seatedEye + seatRay * ((grip.y-seatedEye.y)/seatRay.y) - grip;
        if (std::abs(p.x+.056) <= .079 && std::abs(p.z-.030) <= .055) return Switch::Throttle;
    }
    if (direction.z < -.001 && direction.y < -.001) {
        for (int side : {-1,1}) {
            double travel = side < 0 ? s.leftPedal : s.rightPedal;
            Vec p = origin - pedalFace(side,travel);
            Vec normal{0,.55-.23*travel,1};
            Vec d = p - direction * (dot(p,normal)/dot(direction,normal));
            if (std::abs(d.x)<.091 && length(Vec{0,d.y,d.z})<.116)
                return side<0 ? Switch::LeftPedal : Switch::RightPedal;
        }
    }
    if (dot(seatRay, selectorNormal) < 0) {
        Vec p = seatedEye - selectorCentre;
        p = p - seatRay * (dot(p, selectorNormal) / dot(seatRay, selectorNormal));
        double row = 1.5 - dot(p, selectorUp) / selectorPitch;
        if (std::abs(p.x) <= selectorWidth / 2 && row >= 0 && row < 3)
            return Switch(int(Switch::Taxi) + int(row));
    }
    if (direction.y > 0) {
        for (int i=0; i<6; ++i) {
            Vec d = powerKey(i) - origin;
            Vec miss = d - direction * (d.y / direction.y);
            if (std::abs(miss.x)<.052 && std::abs(miss.z)<.053) return powerKeys[i];
        }
    }
    Vec n = unit({0,-1,1}), axis = unit({0,1,1});
    if (dot(direction,n) < 0) {
        Vec h = origin - overheadCentre - n * .030;
        Vec point = h - direction * (dot(h,n) / dot(direction,n));
        for (int i=0; i<6; ++i)
            if (std::abs(point.x - lightKey(i).x)<.052 && std::abs(dot(point,axis))<.057)
                return lightKeys[i];
        for (int i : {1, 2, 3})
            if (overheadKey(i).contains(480 + point.x / overheadScale, 105 - dot(point,axis) / overheadScale))
                return Switch(int(Switch::Parking) + i - 1);
    }
    if (ray.z >= 0) return Switch::None;
    if (buttonHit(s.cabinEye, ray, gloveButton)) return Switch::Glovebox;
    Vec lever = relativeHit(s.cabinEye, ray, gearHandle(s.gearLeverUp));
    if (std::abs(lever.x)<.043 && std::abs(lever.y)<.031) return Switch::Gear;
    for (int i = int(Switch::Wipe); i <= int(Switch::Tint); ++i)
        if (buttonHit(s.cabinEye, ray, firstButton - up * (i * buttonStep))) return Switch(i);
    Vec p = relativeHit(s.cabinEye, ray, stripCentre);
    double u = strip.w / 2 + p.x / stripScale, v = strip.h / 2 - p.y / stripScale;
    if (rocker(0).contains(u, v)) return Switch::Cabin;
    if (cooler.contains(u, v)) return Switch::Cooler;
    if (warmer.contains(u, v)) return Switch::Warmer;
    return Switch::None;
}

static double travel(int ticks, int total) {
    double t = double(ticks) / total;
    return t * t * (3 - 2 * t);
}

// Approximate accessory demand on a regulated 28 V bus. The drive draws
// directly from the cell and does not pass through this meter.
static double busAmps(const State &s, Gear gear, bool amber, bool red, bool white) {
    if (!busLive(s)) return 0;
    const auto &c = s.cockpit;
    const auto &p = s.power;
    double watts = 28 + 112*p.avionics + 56*p.feed + 84*p.coolant;
    if (p.starting && !cellOnline(s)) watts += 980;
    watts += 56 * c.cabinLight + 840 * c.headlights + 560 * c.floods;
    watts += 28 * c.nav + 84 * amber + 56 * red + 140 * white;
    watts += 420 * std::min(1., std::abs(c.setC - c.insideC));
    if (c.wipeTicks) watts += c.wiper == Wiper::Fast ? 140 : 84;
    if (gear == Gear::Lowering || gear == Gear::Raising) watts += 1120;
    if (c.coverTicks > 0 && c.coverTicks < coverTravel) watts += 28;
    return watts / 28;
}

static double cameraBound(double coordinate, double delta, double extent, double end) {
    if (delta > 0 && coordinate + delta * end > extent) return (extent - coordinate) / delta;
    return 1;
}

static bool aboveGround(Vec eye, Body body) {
    return length(eye) >= body.radius + groundHeight(eye, body) + 1.5;
}

// Orbit in vehicle coordinates. Keep the vehicle centred even when
// a wall or the ground forces the camera to move.
static void chaseView(Scene &scene, const State &s, Rotation vehicle) {
    const bool bay = driving(s);
    const double distance = bay ? 7.8 : 21.;
    const Vec pivot = bay ? liftPose(scene.bay).apply(scene.bay.truck.position + up * 1.45) : s.position;
    const double azimuth = (bay ? 43 : s.job == Job::Orbit ? 138 : 21.5) * rad + s.orbit.x;
    const double elevation = chaseElevation(bay) + s.orbit.y;
    const Rotation heading = vehicle * turn(up * -azimuth);
    Vec arm = heading.apply({0, distance * std::sin(elevation), distance * std::cos(elevation)});
    if (bay) {
        // Swing up over the truck before crossing the racks, hatch or back wall.
        double reach = 1;
        if (arm.x != 0)
            reach = std::min(reach, (std::copysign(9., arm.x) - pivot.x) / arm.x);
        if (arm.z < 0) reach = std::min(reach, (hatch + .4 - pivot.z) / arm.z);
        if (arm.z > 0) reach = std::min(reach, (20.5 - pivot.z) / arm.z);
        if (reach < 1) {
            arm.x *= reach;
            arm.z *= reach;
            arm.y = std::sqrt(distance * distance - arm.x * arm.x - arm.z * arm.z);
        }
        // The chase camera can pass through the bridge mouth, but not the
        // lintel or the side walls. Keep it on the truck's side of each face.
        double limit = 1;
        const double mouth = bridgeThreshold + .4;
        if (std::min(pivot.z, pivot.z + arm.z) < mouth) {
            double end = arm.z > 0 ? std::clamp((mouth - pivot.z) / arm.z, 0., 1.) : 1.;
            double width = freightPort.width / 2 - .25;
            limit = std::min({limit, cameraBound(pivot.x, arm.x, width, end),
                              cameraBound(-pivot.x, -arm.x, width, end),
                              cameraBound(pivot.y, arm.y, freightPort.height - .25, end)});
            if (pivot.z >= mouth && arm.z < 0 && limit < 1)
                limit = std::max(limit, (mouth - pivot.z) / arm.z);
        }
        arm = arm * std::clamp(limit, .01, 1.);
    } else {
        const Vec vertical = unit(pivot);
        // Raising the arm moves its tip sideways too. Recheck clearance
        // along that arc when the camera would be inside a hillside.
        if (!aboveGround(pivot + arm, s.body)) {
            double low = dot(arm, vertical), high = distance;
            Vec tangent = arm - vertical * low;
            if (length(tangent) < 1e-7) tangent = heading.apply(up);
            tangent = unit(tangent);
            arm = vertical * distance;
            for (int i = 0; i < 15; ++i) {
                double h = (low + high) / 2;
                Vec trial = vertical * h + tangent * std::sqrt(distance * distance - h * h);
                if (aboveGround(pivot + trial, s.body)) {
                    arm = trial;
                    high = h;
                } else low = h;
            }
        }
        // Swing above the apron as the tail approaches the warehouse.
        if (s.body == moon) {
            Vec local = terminalPoint(pivot, scene.depot);
            double aft = dot(arm, scene.terminalZ);
            double room = depotFace - .8 - local.z;
            if (room > 0 && aft > room && std::abs(local.x) < 16 && local.y < 13) {
                Vec horizontal = (arm - vertical * dot(arm, vertical)) * (room / aft);
                arm = horizontal + vertical * std::sqrt(std::max(0., distance*distance - dot(horizontal,horizontal)));
            }
        }
        // Sweep over the ship when an aft view would enter the docking sleeve.
        const auto &port = scene.station;
        if (port.display && std::abs(port.eye.x)<11 && port.eye.z < -slide) {
            Vec offset = port.local.apply(arm);
            double room = -slide - port.eye.z - .6;
            if (room > 0 && offset.z > room && std::abs(port.eye.y)<10) {
                double flatten = room / offset.z;
                offset.x *= flatten;
                offset.z = room;
                offset.y = std::copysign(std::sqrt(std::max(0., distance*distance -
                                                room*room - offset.x*offset.x)), offset.y);
                arm = Rotation{port.local.w,port.local.v * -1}.apply(offset);
            }
        }
        scene.chaseOffset = scene.worldToShip.apply(arm);
    }
    scene.eye = pivot + arm;
    scene.viewForward = unit(arm) * -1;
    Vec across = cross(scene.viewForward, vehicle.apply(up));
    scene.viewRight = length(across) < 1e-7 ? heading.apply(right) : unit(across);
    scene.viewUp = cross(scene.viewRight, scene.viewForward);
    scene.zoom = s.orbit.zoom;
}

// Walk between the two terminals, stop to use one and turn back. A
// skipped frame should give exactly the same pose as a continuous view.
static TowerShift towerShift(uint64_t tick, std::optional<int> offset, Vec contact) {
    if (!offset) return {.contact = contact};
    double time = ((tick + *offset) % dispatcherCycle) * dt;
    double direction = time < 7 ? 1 : -1;
    double t = std::fmod(time, 7.);
    double walk = std::min(t, 4.);
    double turn = std::clamp((t - 6.25) / .75, 0., 1.);
    return {direction * (walk * 1.25 - 2.5), direction * std::cos(std::numbers::pi * turn),
            direction * std::sin(2 * std::numbers::pi * walk),
            std::clamp(std::min(t - 4, 6 - t) * 3, 0., 1.), true, contact};
}

static double pathHeight(double range, bool pad) {
    return pad ? std::clamp(.10 * range, 8., 40.) : 40.;
}

static Vec routePoint(Vec target, Vec axis, double radius, double distance) {
    return turn(axis * (-distance / radius)).apply(target);
}

static void guidance(Scene &scene, const State &s, Vec across, Vec ahead) {
    const auto &c = s.computer;
    auto &h = scene.hud;
    const double radius = s.body.radius;
    Vec here = unit(s.position);
    const auto route = c.draft.value_or(c.active);
    Vec from = here;
    for (int i = 0; i < route.count; ++i) {
        Vec to = fixNormal(route.legs[i], radius);
        h.legDistance[i] = surfaceDistance(s.body, from, to);
        from = to;
    }
    if (!c.active.count || s.phase == Phase::Crashed) return;
    Director d{};
    d.fix = c.active.legs[0];
    const bool pad = waypoint(d.fix).pad;
    Vec target = fixNormal(d.fix, radius);
    d.range = surfaceDistance(s.body, here, target);
    Vec offset = target * (radius + eyeHeight) - s.position;
    d.fixRight = dot(offset, across);
    d.fixAhead = dot(offset, ahead);
    d.landing = pad && d.range <= padRadius;
    d.targetHeight = d.landing ? 0 : pathHeight(d.range, pad);
    // A conservative surface speed schedule. Slow for turns and stop inside the pad.
    double remaining = std::max(0., d.range - padRadius * .5);
    d.targetSpeed = d.landing ? 0 : std::min(60., std::sqrt(3 * remaining + (pad ? 0 : 100)));
    const double decel = s.ship.type.reverseN * powerLimit(s.maintenance.loops[0]) / s.ship.massKg;
    double deploy = (s.reverser.reverseSelected ? s.reverser.ticksLeft : reverserTravel) * dt;
    d.reverseAvailable = s.ground.engines && cellOnline(s) && decel > 0;
    if (d.reverseAvailable) d.brakeDistance = h.speed * deploy + .5 * h.speed * h.speed / decel;
    d.brakeFuel = h.speed * s.ship.massKg / exhaustSpeed;
    d.brake = h.speed > d.targetSpeed + .5;
    double closing = d.range < .1 ? 0 : dot(s.velocity, unit(target - here * dot(here, target)));
    if (closing > .1) d.seconds = d.range / closing;
    // Intercept the active great circle a few seconds ahead. Keep a fixed
    // approach corridor even when the ship drifts sideways off the leg.
    Vec axis = cross(c.origin, target);
    if (length(axis) < 1e-9) axis = cross(here, target);
    axis = length(axis) > 1e-9 ? unit(axis) : unit(cross(ahead, target));
    Vec along = cross(axis, target);
    double before = radius * std::atan2(-dot(here, along), dot(here, target));
    double lookAhead = std::clamp(4 * h.speed, 60., 240.);
    Vec intercept = routePoint(target, axis, radius, std::max(0., before - lookAhead));
    d.bearing = d.range < .1 ? 0 : std::atan2(dot(intercept, across), dot(intercept, ahead)) / rad;
    // Compare requested and actual flight paths, independent of ship attitude.
    const double track = h.speed < .1 ? 0 : std::atan2(h.driftRight, h.driftAhead) / rad;
    d.lateralCue = d.landing ? -h.driftRight / 2 : std::remainder(d.bearing - track, 360.) / 20;
    double climb = d.landing ? -std::min(1.5, h.clearance * .5) :
                   std::clamp((d.targetHeight - h.clearance) * .35, -4., 6.);
    d.verticalCue = (climb - h.climb) / 4;
    h.director = d;
    if (!scene.glasses || h.taxiDisplay || scene.camera != View::Cab || inBay(s)) return;
    auto &ar = scene.corridor;
    ar.along = along;
    ar.vertical = target;
    ar.pad = target * (radius + .2) - scene.eye;
    ar.ring = pad && d.range < 800;
    if (d.landing) return;
    // Quantize along the route, never relative to the camera.
    for (double m = 100 * std::floor((before - 35) / 100); m >= 100 && ar.count < 4; m -= 100) {
        Vec normal = routePoint(target, axis, radius, m);
        double height = groundHeight(normal, s.body) + eyeHeight + pathHeight(m, pad);
        ar.gates[ar.count++] = normal * (radius + height) - scene.eye;
    }
}

static double strokeFraction(int stroke, int a, int b) {
    return std::clamp(double(stroke - a) / (b - a), 0., 1.);
}

static DockView dockView(const State &s, Depot site) {
    const auto &b = s.ground.bridges[site];
    const int stroke = b.stroke;
    const auto a = approach(s);
    std::string_view status = a.contact ? "STOWED" : "NO LINK";
    if (stroke == bridgeOpen) status = !bridgeClear(s.bay, site) ? "BLOCKED" : "OPEN";
    else if (stroke > sealEqualized) status = b.connecting ? "OPENING" : "CLOSING";
    else if (stroke > extended) status = b.connecting ? "CLAMP" : "RELEASE";
    else if (stroke) status = b.connecting ? "EXTEND" : "RETRACT";
    // Contact powers the BAY feed and the DOCK RDY annunciator together.
    // The interlocks govern the button, independently of connector reach.
    const auto &g = s.ground;
    std::string_view banner = a.contact && !stroke ? "DOCK RDY" :
                              stroke == bridgeOpen ? "DOCKED" : status;
    auto monitor = banner;
    if (a.contact && (stroke == 0 || stroke == bridgeOpen)) {
        if (g.gear.speed) monitor = "ROLLING";
        else if (!g.parking) monitor = "PARK OFF";
        else if (g.engines) monitor = "THRUST ARMED";
        else if (g.airstair.travel) monitor = "STAIR OUT";
        else if (g.shutter.travel) monitor = "HATCH OPEN";
        else if (stroke == bridgeOpen && !g.shutter.locked()) monitor = "HATCH UNLOCKED";
        else if (stroke == bridgeOpen && !g.airstair.locked()) monitor = "STAIR UNLOCKED";
        else if (stroke == bridgeOpen && (g.shutter.sealFault || g.airstair.sealFault)) monitor = "SEAL FAULT";
        else if (stroke == bridgeOpen) monitor = status == "BLOCKED" ? "BLOCKED" : "DOCKED / 101 KPA";
    }
    return {a, strokeFraction(stroke, 0, extended), strokeFraction(stroke, extended, clamped),
            DockView::bridgeKPa * gapPressureFraction(g,b), strokeFraction(stroke, sealEqualized, bridgeOpen),
            status, banner, monitor};
}

static StationView stationView(const State &s) {
    const auto mode = s.collar.mode;
    StationView remote{.mode = mode, .status = mode == Capture::Armed ? "ARMED" : "FREE"};
    if (s.body != moon || std::abs(length(s.position) - trackRadius) > 8000) return remote;
    auto port = nearestStation(s.tick, s.position);
    if (length(s.position - port.position) > 8000) return remote;
    const auto r = relativeMotion(s, port);
    double closing = std::max(0.,r.velocity.z);
    Rotation local{port.frame.w, port.frame.v * -1};
    bool linked = attached(mode);
    // The floating shoe seats laterally during the first part of the stroke.
    // Keep its jaws closed until the ship reaches the end of the release rail.
    int ticks = mode == Capture::Releasing ? strokeTicks - s.collar.elapsed : s.collar.elapsed;
    double clamp = mode == Capture::Locked ? 1. : std::min(1., ticks * dt / .45);
    Vec carriage = linked ? r.point : Vec{0,0,-slide};
    if (mode == Capture::Drawing) {
        carriage.x *= clamp;
        carriage.y *= clamp;
    }
    std::string_view status = remote.status;
    if (mode == Capture::Drawing) status = "DRAW";
    if (mode == Capture::Locked) status = "LOCKED";
    if (mode == Capture::Releasing) status = "RELEASE";
    return {port.number, local.apply(s.position - port.position), local, local * s.attitude, r, mode,
            -slide - r.point.z, closing * closing * s.ship.massKg / (.4 * s.ship.type.jetN),
            clamp, carriage, length(r.point) < 500 && s.phase != Phase::Crashed, status};
}

static PlayerPose relativeTo(PlayerPose pose, Vec shift) {
    pose.hips = pose.hips + shift;
    pose.chest = pose.chest + shift;
    pose.head = pose.head + shift;
    for (auto *a : {&pose.left,&pose.right}) {
        a->shoulder = a->shoulder + shift;
        a->elbow = a->elbow + shift;
        a->hand = a->hand + shift;
        a->knee = a->knee + shift;
        a->ankle = a->ankle + shift;
        a->toe = a->toe + shift;
    }
    return pose;
}

static BodyReading reading(Motion motion, Body body) {
    const auto [p,v] = motion;
    double r = length(p);
    // Osculating two-body periapsis. Ignore subsequent burns and the other
    // body's gravity in this estimate, even for a hyperbolic approach.
    double mu = body.surfaceG * body.radius * body.radius;
    Vec h = cross(p,v);
    double eccentricity = length(cross(v,h) * (1/mu) - unit(p));
    return {r - body.radius, -dot(p,v)/r, dot(h,h)/(mu*(1+eccentricity)) - body.radius};
}

static SystemView systemView(const State &s, Vec eye) {
    auto satellite = moonAt(s.tick);
    auto ship = inertialMotion(s);
    Vec home = s.body == moon ? (eye + satellite.position)*-1 : eye*-1;
    double height = length(eye) - s.body.radius;
    // Never sample the weather buffer outside the local scene. Both sides
    // of the origin change use exactly the same two distant spheres.
    double start = s.body == moon ? 30000. : 65000.;
    double end = s.body == moon ? 80000. : 160000.;
    double t = std::clamp((end-height)/(end-start),0.,1.);
    return {home, home + satellite.position, t*t*(3-2*t),
            reading(ship, practice),
            reading({ship.position-satellite.position,ship.velocity-satellite.velocity}, moon),
            height > 24000 && s.phase == Phase::Flying};
}

static bool overlapsView(double coord, int size, double focal, double depth, double radius) {
    double slope = .5 * size / focal;
    return std::abs(coord) <= depth * slope + radius * std::hypot(1., slope);
}

// Test a sphere around the glass against all four view planes. Coordinates
// here are relative to the eye, with positive depth in front of the lens.
static bool visibleGlass(const Scene &s, int width, int height, double radius,
                         double x, double y, double depth) {
    double focal = s.bayFocal * s.zoom * std::min(width / 1180., height / 720.);
    return depth >= -radius && overlapsView(x, width, focal, depth, radius) &&
           overlapsView(y, height, focal, depth, radius);
}

bool aisleMonitorVisible(const Scene &s, int width, int height) {
    if (!s.bus || !s.warehouseView || s.ground.place != Place::Foot) return false;
    Vec delta = aisleScreen - s.berthEye;
    return delta.x < 0 && visibleGlass(s,width,height,.19,dot(delta,s.viewRight),
                                       dot(delta,s.viewUp),dot(delta,s.viewForward));
}

bool freightMonitorVisible(const Scene &s, int width, int height) {
    if (!s.bus) return false;
    if (s.camera != View::Cab || ((s.warehouseView || s.lookingIntoBay) && !s.bayWithCockpit)) return false;
    Vec delta = freightScreen - cockpitRest.apply(s.cabinEye);
    if (dot(delta, freightScreen) <= 0) return false;
    Vec centre = s.cabinToView.apply(Rotation{cockpitRest.w, cockpitRest.v * -1}.apply(delta));
    return visibleGlass(s,width,height,.19,centre.x,centre.y,-centre.z);
}

bool liftMonitorVisible(const Scene &s, int width, int height) {
    if (!s.liftCameras) return false;
    const auto &truck = s.bay.truck;
    auto pose = liftPose(s.bay);
    Rotation chassis = pose.turn * turn(up * -truck.heading) * s.chassis.tilt;
    Vec centre = pose.apply(truck.position + up * s.chassis.heave) + chassis.apply(monitorFront);
    Vec delta = centre - s.berthEye;
    if (dot(delta, chassis.apply(monitorNormal)) > .001) return false;
    Rotation local = s.lookingIntoBay ? s.worldToShip : Rotation{};
    return visibleGlass(s,width,height,.5 * std::hypot(monitorWidth, monitorHeight),
                        dot(delta,local.apply(s.viewRight)), dot(delta,local.apply(s.viewUp)),
                        dot(delta,local.apply(s.viewForward)));
}

// The pilot seat and windows are only visible through the doorway.
// Test the full opening, even at the widest aspect ratio or during a turn.
static bool flightDeckVisible(Vec eye, Vec gaze) {
    if (eye.z >= hatch || std::abs(eye.x) >= 2.7) return false;
    if (eye.z <= doorwayZ) return true;

    // If the entire opening is behind the eye, no forward ray can enter.
    Vec centre{0, deck + 1.05, doorwayZ};
    double reach = std::abs(gaze.x) * doorwayHalfWidth + std::abs(gaze.y) * 1.05;
    if (dot(centre - eye, gaze) + reach < -.005) return false;

    // Project the wider edge of the sight line onto the cargo bulkhead.
    // It spans the height of both the eye and the opening.
    if (eye.z <= bulkheadZ || eye.y < deck || eye.y > 3.65) return true;
    double fraction = (eye.z - bulkheadZ) / (eye.z - doorwayZ);
    double edge = std::lerp(std::abs(eye.x), doorwayHalfWidth, fraction);
    return edge >= bulkheadHalfWidth - .005;
}

static SpillView prepareSpill(const Coffee &coffee, Rotation chair) {
    SpillView view{};
    view.lid = coffee.lid->pose;
    for (int i=0; i<int(coffee.drops.size()); ++i) {
        const auto &drop = coffee.drops[i];
        if (drop.surface!=Vec{}) continue;
        double speed = length(drop.velocity);
        Vec along = speed>.001 ? drop.velocity*(1/speed) : up;
        view.spots[view.flying++] = {drop.centre,along,std::min(2.8,1.+speed*.75),i};
    }
    view.count = view.flying;
    for (int i=0; i<int(coffee.drops.size()); ++i) {
        const auto &drop = coffee.drops[i];
        if (drop.surface==Vec{}) continue;
        Vec n = drop.surface, p = drop.centre;
        if (drop.onChair) {
            p = seatPivot + chair.apply(p-seatPivot);
            n = chair.apply(n);
        }
        if (view.count==view.flying) view.low = view.high = p;
        view.low = {std::min(view.low.x,p.x),std::min(view.low.y,p.y),std::min(view.low.z,p.z)};
        view.high = {std::max(view.high.x,p.x),std::max(view.high.y,p.y),std::max(view.high.z,p.z)};
        view.spots[view.count++] = {p,n,0,i};
    }
    return view;
}

static void prepareBay(Scene *scene, const State &s, Depot site, const PlayerView &player,
                       const Ride &chassis, double amps) {
    const auto &lift = s.bay.lifts[site];
    const auto &cab = s.cockpit;
    const bool live = busLive(s);
    scene->power = s.power;
    scene->bus = live;
    scene->onBattery = live && !cellOnline(s);
    scene->displays = avionicsLive(s);
    scene->fuelAvailable = hasFuel(s);
    scene->gearLeverUp = cab.gearUp;
    scene->lightSwitches = {cab.headlights,cab.floods,cab.hazards,cab.nav,cab.beacon,cab.strobe};
    scene->busAmps = amps;
    for (size_t i = 0; i < scene->buttonDepth.size(); ++i) {
        int left = s.ground.rearButtons[i];
        double t = std::min({1., double(buttonCycle + 1 - left) / buttonStroke,
                             double(left) / buttonReturn});
        scene->buttonDepth[i] = (i == dockButton ? .018 : .012) * t * t * (3 - 2*t);
    }
    scene->player = player.pose;
    scene->drinks = drinkPoses(s);
    auto q = scene->drinks[0].attitude;
    scene->waterNormal = Rotation{q.w,q.v*-1}.apply(s.water.normal);
    scene->ripple = std::min(1.,length(s.water.spin)/9.);
    scene->openCup = s.coffee.lid.has_value();
    if (scene->openCup) scene->spill = prepareSpill(s.coffee,turn(up*player.pose.seatYaw));
    scene->chassis = chassis;
    scene->bayFocal = std::lerp(360. / .62, focalLength * cockpitScale, player.pilotWeight);
    scene->showWarehouse = scene->atDock || driving(s) ||
                          (s.ground.place == Place::Foot && s.ground.feet.z > hatch);
    if (scene->showWarehouse && (scene->warehouseView || scene->lookingIntoBay)) {
        Vec carriage = lift.truck.position + up * lift.lift;
        Rotation yaw = turn(up * -lift.truck.heading);
        auto pose = liftPose(lift);
        scene->liftCameras = LiftCameras{pose.apply(carriage + yaw.apply({0, 2.85, -1.05})),
                                       pose.apply(carriage + yaw.apply({-.46, -.04, -forkReach - 1.02}))};
    }
    scene->depot = site;
    scene->bay = lift;
    scene->truckLimitKmh = lift.speedLimit(carrying(s.bay,site)) * 3.6;
    if (scene->showWarehouse && s.bay.parked(site)) scene->parkedLift = s.bay.spare;
    scene->pallets = s.bay.pallets;
    scene->pickupBin = s.bay.pickup(site);
    scene->benchPack = s.bay.benchPack;
    scene->carriedPack = s.bay.carriedPack;
    for (auto &p : scene->pallets)
        if (p.site == site && p.support == Support::Forks)
            p.position = liftPose(s.bay.carrier(p)).apply(p.position);
    scene->counter = s.bay.counters[site];
    scene->socket = s.bay.socket;
    scene->shipFuel = s.fuelKg;
    scene->carried = s.bay.carried;
    scene->carriedCell = s.bay.carriedCell;
    scene->dispatchOrder = s.content.order;
    scene->consignments = s.consignments;
    scene->orderClosed = paid(s.phone);
}

static Scene prepareVehicle(const State &s, View camera) {
    if (s.district.active || s.training.session != Session::Off) {
        Scene view{};
        view.warehouseView = true;
        view.showWarehouse = !s.district.active;
        view.body = moon;
        view.ground = s.ground;
        view.phone = s.phone;
        view.district = s.district;
        view.baySeconds = s.tick * dt;
        if (s.training.session != Session::Off) {
            view.school = trainingView(s.training);
            view.eye = view.berthEye = trainingScreen(s.district) + forward * .5;
            view.viewForward = forward * -1;
            view.viewRight = right * -1;
            view.viewUp = up;
            view.bayFocal = 700; // 80 cm wide monitor at 50 cm, 1120 design pixels
            return view;
        }
        auto player = playerView(s, {}, {}, {});
        view.tram = shuttle(s.district.tramTick);
        int posting = s.district.posting;
        view.posting = posting ? s.content.offers[posting-1] : s.content.order;
        view.bayFocal = 360. / .62;
        view.zoom = player.zoom;
        view.player = player.pose;
        view.eye = view.berthEye = player.eye;
        view.viewRight = player.gaze.apply(right);
        view.viewUp = player.gaze.apply(up);
        view.viewForward = player.gaze.apply(forward);
        return view;
    }
    if (s.wash.active) {
        Scene view{};
        view.maintenance = s.maintenance;
        for (int i=0; i<2; ++i) {
            const auto &loop = s.maintenance.loops[i];
            view.oil[i] = readOil(loop, loop.testTicks > 0);
        }
        view.wash = s.wash;
        view.drinks = drinkPoses(s);
        view.camera = camera;
        view.gun = lance(s.wash);
        view.eye = view.gun.eye;
        view.viewForward = view.gun.aim;
        if (camera == View::Chase) {
            Vec centre{0,3,-5};
            Vec delta = s.wash.platform-centre;
            Vec away = unit(Vec{delta.x,0,delta.z});
            Vec side = cross(up,away);
            view.eye = s.wash.platform + away*5.8 + side*6.5 + up*3.6;
            view.eye.x = std::clamp(view.eye.x,-14.6,14.6);
            view.eye.z = std::clamp(view.eye.z,-18.6,8.6);
            view.viewForward = unit(s.wash.platform*.72 + centre*.28 - view.eye);
        }
        view.viewRight = unit(cross(view.viewForward,up));
        view.viewUp = cross(view.viewRight,view.viewForward);
        return view;
    }
    const Depot site = nearestDepot(s.position);
    const auto &lift = s.bay.lifts[site];
    Stick stick = displayedStick(s);
    const Ride chassis = ride(lift.truck, forklift);
    const auto player = playerView(s, lift, chassis, stick);
    if (s.player.move.remaining || s.player.phoneLift) camera = View::Cab;
    const auto &cab = s.cockpit;
    Gear gear = cab.retractionTicks == 0            ? Gear::Down
                : cab.retractionTicks == gearTravel ? Gear::Up
                : cab.gearUp                        ? Gear::Raising
                                                    : Gear::Lowering;
    const bool live = busLive(s);
    bool amber = live && cab.hazards && s.tick % 90 < 45;
    bool red = live && cab.beacon && s.tick % 144 < 24;
    bool white = live && cab.strobe && s.tick % 120 < 10;
    const double amps = busAmps(s, gear, amber, red, white);
    if (driving(s)) {
        Scene bay{};
        bay.warehouseView = true;
        prepareBay(&bay, s, site, player, chassis, amps);
        bay.ground = s.ground;
        bay.dock = dockView(s, site);
        bay.camera = camera;
        bay.job = s.job;
        bay.body = s.body;
        bay.phone = s.phone;
        bay.phoneDocked = phoneDocked(s);
        bay.zoom = player.zoom;
        bay.baySeconds = s.tick * dt;
        bay.loadStatus = loadStatus(s.bay, site);
        if (bay.loadStatus == LoadStatus::OnDeck && s.ground.secured)
            bay.loadStatus = LoadStatus::Secured;
        Rotation yaw = turn(up * (-lift.truck.heading));
        if (camera == View::Chase) {
            chaseView(bay, s, yaw);
            bay.berthEye = bay.eye;
            bay.player = relativeTo(player.pose, player.eye - bay.eye);
            return bay;
        }
        bay.eye = bay.berthEye = player.eye;
        auto view = player.gaze;
        bay.viewRight = view.apply(right);
        bay.viewUp = view.apply(up);
        bay.viewForward = view.apply(forward);
        return bay;
    }
    const bool walking = s.ground.place == Place::Foot;
    if (walking) camera = View::Cab;
    Vec offset = player.eye - pilotEye;
    const double radius = s.body.radius;
    const Vec vertical = unit(s.position);
    const Vec nose = s.attitude.apply(forward);
    Vec across = cross(nose, vertical);
    if (length(across) < 1e-7) across = s.attitude.apply(right);
    across = unit(across);
    const Vec ahead = cross(vertical, across);
    // Only the active route selects a pad. With no pad programmed, use the local field.
    Depot reference = site;
    const auto &route = s.computer.active;
    for (int i = 0; i < route.count; ++i) {
        if (!waypoint(route.legs[i]).pad) continue;
        reference = route.legs[i] == Fix::Central ? Central : NorthRidge;
        break;
    }
    const Vec target = s.body == practice ? up : padNormal(reference);
    const Vec home = target * (radius + eyeHeight) - s.position;

    Instruments h{};
    h.taxiDisplay = s.phase == Phase::Parked && !s.ground.engines && s.body == moon;
    h.clearance = std::max(0., clearance(s.position, s.body) + gearRetraction(s.cockpit));
    h.climb = dot(vertical, s.velocity);
    h.speed = length(s.velocity - vertical * h.climb);
    h.bankTilt = tilt(s) / rad;
    h.targetPad = s.body == practice ? Fix::Central : depots[reference].fix;
    h.padDistance = surfaceDistance(s.body, vertical, target);
    h.atCentral = s.body == moon && surfaceDistance(s.body, vertical, up) <= padRadius;
    h.padRight = dot(across, home);
    h.padAhead = dot(ahead, home);
    h.driftRight = dot(across, s.velocity);
    h.driftAhead = dot(ahead, s.velocity);
    h.referenceVelocity = s.computer.inertial ? inertialMotion(s).velocity : Vec{h.driftRight, h.climb, h.driftAhead};
    // Suppress direction flicker below the display's 0.1 m/s precision.
    if (h.speed >= .05) {
        h.motion.x = h.driftRight / h.speed;
        h.motion.z = -h.driftAhead / h.speed;
    }
    if (std::abs(h.climb) >= .05) h.motion.y = std::copysign(1., h.climb);
    h.engines = enginePanel(s);
    h.onPad = h.padDistance <= padRadius;
    h.heading = std::atan2(ahead.x, -ahead.z) / rad;
    h.pitch = std::asin(std::clamp(dot(nose, vertical), -1., 1.)) / rad;
    h.bank = std::atan2(dot(s.attitude.apply(right), vertical), dot(s.attitude.apply(up), vertical));
    const auto &type = s.ship.type;
    const double localGravity = length(gravity(s.position, s.body));
    h.lunarLift = levelLift(type.referenceKg, moon.surfaceG, type.liftN);
    h.terrestrialLift = levelLift(type.referenceKg, practice.surfaceG, type.liftN);
    h.localLift = levelLift(s.ship.massKg, localGravity, type.liftN);
    if (!unlimited(s.job)) h.fuelFraction = s.fuelKg / cellCapacityKg;
    const Vec liftAxis = (s.nozzles[0].lift + s.nozzles[1].lift) * .5;
    const double verticalAccel = type.liftN * dot(s.attitude.apply(liftAxis), vertical) / s.ship.massKg;
    h.canLift = s.ground.engines && h.fuelFraction != 0 && verticalAccel * std::min(s.throttle, powerLimit(s.maintenance.loops[1])) > localGravity;
    h.stop = liftStop(s, -h.climb, verticalAccel, localGravity);
    if (!h.stop)
        h.warning = Warning::NoBraking;
    else if (*h.stop > h.clearance)
        h.warning = Warning::TooLow;

    // Look down slightly through the windscreen.
    const Rotation rest = cockpitRest;
    const Rotation gaze = player.gaze;
    Ride gearRide = ride(s.ground.gear, undercarriage);
    const Rotation view = s.attitude * gearRide.tilt * gaze;
    // The panel bank stays in the resting cockpit frame as the pilot looks around.
    const Rotation toView = Rotation{gaze.w, gaze.v * (-1)} * rest;
    const bool lost = s.phase == Phase::Crashed && s.job == Job::Dispatch;
    const Vec sunlight = sunDirection(s.solar);
    Scene scene{.maintenance = s.maintenance,
            .oil = {readOil(s.maintenance.loops[0], s.ground.engines),
                    readOil(s.maintenance.loops[1], s.ground.engines)},
            .wash = s.wash,
            .camera = camera,
            .hud = h,
            .eye = s.position + s.attitude.apply(offset + up * gearRide.heave),
            .viewRight = view.apply(right),
            .viewUp = view.apply(up),
            .viewForward = view.apply(forward),
            .rates = s.rate * (1 / rad),
            .phase = s.phase,
            .mode = s.mode,
            .throttle = s.throttle,
            .actualThrottle = s.actualThrottle,
            .load = s.load,
            .stickX = stick.x,
            .stickY = stick.y,
            .pressedKeys = thrustKeyPositions(s),
            .grips = gripFaces(s,stick),
            .leftPedal = pedalTravel(s, -1),
            .rightPedal = pedalTravel(s, 1),
            .sink = s.impactSink,
            .drift = s.impactDrift,
            .tiltAtImpact = s.impactTilt / rad,
            .fine = s.fine,
            .steering = cab.steering,
            .freightCamera = cab.freightCamera,
            .nozzles = s.nozzles,
            .job = s.job,
            .body = s.body,
            .ship = s.ship,
            .phone = s.phone,
            .computer = s.computer,
            .glasses = avionicsLive(s) && s.pilot.glasses,
            .phoneDocked = phoneDocked(s),
            .orderClosed = false,
            .zoom = player.zoom,
            .cabinToView = toView,
            .cabinEye = Rotation{rest.w, rest.v * (-1)}.apply(offset),
            .cover = travel(cab.coverTicks, coverTravel),
            .blade = bladeTravel(cab.wipeTicks),
            .swept = travel(cab.sweptTicks, wipeStroke),
            .gloveboxOpen = cab.gloveboxOpen,
            .headlights = live && cab.headlights,
            .floods = live && cab.floods,
            .cabinLight = live && cab.cabinLight,
            .nav = live && cab.nav,
            .wiper = cab.wiper,
            .tint = cab.tint,
            .hazards = cab.hazards,
            .beacon = cab.beacon,
            .strobe = cab.strobe,
            .amberFlash = amber,
            .redFlash = red,
            .whiteFlash = white,
            .setC = cab.setC,
            .insideC = cab.insideC,
            .outsideC = cab.outsideC,
            .gear = gear,
            .gearExtension = 1 - double(cab.retractionTicks) / gearTravel,
            .worldToShip = {s.attitude.w, s.attitude.v * (-1)},
            .solar = s.solar,
            .weather = s.weather,
            .wind = s.wind,
            .windVelocity = localWind(s),
            .weatherSeconds = s.tick * dt,
            .rain = rainfall(s),
            .glass = cab.glass,
            .sunlight = sunlight,
            .sunVisible = directSun(s, sunlight),
            .towerFlash = s.tick % 180 < 34,
            .visionLoss = visionLoss(s.pilot),
            .crashFade = lost ? std::clamp((double(s.tick - s.impactTick) - 200) / 130., 0., 1.) : 0};
    scene.ground = s.ground;
    scene.depot = site;
    scene.atPad = s.phase == Phase::Parked && onFlightPad(s);
    scene.atDock = atBerth(s);
    auto frame = terminalFrame(scene.depot);
    scene.terminalX = frame.apply(right);
    scene.terminalZ = frame.apply(forward * -1);
    scene.dock = dockView(s, scene.depot);
    scene.hud.gearPoint = terminalPoint(s.position, scene.depot);
    scene.station = stationView(s);
    if (!scene.station.display) {
        guidance(scene, s, across, ahead);
        // The computer sequences the pad out of the route on touchdown.
        // Use the local survey on wheels, even with another leg queued.
        auto &panel = scene.hud;
        if (s.body == moon && s.phase == Phase::Parked && length(panel.gearPoint) < 100 &&
            (scene.dock.approach.contact || panel.taxiDisplay || cab.steering == Steering::Taxi || !panel.director)) {
            const auto &a = scene.dock.approach;
            panel.surface = std::abs(a.gap) < 12 && std::abs(a.offset) < 5
                            ? SurfacePage::Coupling : SurfacePage::Lane;
        } else if (s.body == moon && s.phase == Phase::Flying && panel.director &&
                   waypoint(panel.director->fix).pad && panel.director->range <= 160 && panel.clearance <= 90) {
            panel.surface = SurfacePage::Landing;
        }
    } else {
        scene.hud.warning = Warning::None;
        if (attached(s.collar.mode)) scene.hud.engines.mode = "INHIBIT";
    }
    if (camera == View::Chase) {
        chaseView(scene, s, s.attitude);
        const auto &r = s.reverser;
        double remaining = travel(r.ticksLeft, reverserTravel);
        scene.reverserExtension = r.reverseSelected ? 1 - remaining : remaining;
        scene.exhaustSeconds = (s.tick % 7200) * dt;
        // Gas leaves opposite the force. Turn with a couple at opposite ends
        // of the ship. Use the impulse delivered after the fuel check.
        const Vec jets = s.output.jets, spin = s.output.steering;
        for (int i = 0; i < 4; ++i) {
            double side = i < 2 ? -1 : 1, end = i % 2 ? 1 : -1;
            scene.vents[i] = {std::clamp(-side * (jets.x + end * spin.y), 0., 1.),
                              std::clamp(-jets.y + end * spin.x - side * spin.z, -1., 1.),
                              std::max(0., -end * jets.z)};
        }
        scene.phoneDocked = false;
    }
    if (s.body == moon) {
        Vec origin = up * (radius + eyeHeight);
        for (Depot site : {Central, NorthRidge}) {
            auto q = padFrame(site);
            Vec contact = Rotation{q.w, q.v * -1}.apply(s.position) - origin;
            scene.towers[site] = towerShift(s.tick, s.content.dispatcherOffsets[site], contact);
        }
    }
    const Rotation pad = s.body == practice ? Rotation{} : padFrame(scene.depot);
    const Vec centre = pad.apply(up) * radius;
    if (length(s.position - centre) < 100) {
        int i = 0;
        for (double x : {-beacon.x, beacon.x}) {
            for (double z : {-beacon.y, beacon.y}) {
                const Vec lamp = centre + pad.apply({x, beacon.z - .22, z});
                scene.padLamps[i++] = scene.worldToShip.apply(lamp - s.position);
            }
        }
    }
    scene.system = systemView(s, scene.eye);
    if (scene.system.showRanges) {
        scene.hud.warning = Warning::None;
        scene.hud.stop.reset(); // The local vertical lift estimate is for landing.
    }
    if (scene.station.number)
        scene.station.eye = scene.station.eye + scene.station.local.apply(scene.eye - s.position);
    scene.terminal = terminalPoint(scene.eye, scene.depot);
    if (s.body == moon) scene.dust = dustVolume(s, scene.eye);
    if (walking) {
        scene.warehouseView = true;
        scene.viewRight = gaze.apply(right);
        scene.viewUp = gaze.apply(up);
        scene.viewForward = gaze.apply(forward);
        scene.loadStatus = s.ground.secured ? LoadStatus::Secured : loadStatus(s.bay, site);
    }
    // Keep the aisle in view while crossing the backrest.
    scene.lookingIntoBay = !walking && camera == View::Cab &&
                           (s.player.move.remaining || scene.worldToShip.apply(scene.viewForward).z > .25);
    prepareBay(&scene, s, site, player, chassis, amps);
    if (camera == View::Chase) {
        // The exterior model places the headrest 2.29 m behind the nose.
        Vec exteriorSeat{0, 3.46, -9.15};
        Vec cameraOrigin = scene.chaseOffset + Vec{0,eyeHeight,-tailArm};
        scene.player = relativeTo(player.pose, exteriorSeat + offset - cameraOrigin);
    }
    if (walking || scene.lookingIntoBay) {
        scene.berthEye = pilotEye + offset;
        scene.bayWithCockpit = flightDeckVisible(scene.berthEye, gaze.apply(forward));
        scene.baySeconds = s.tick * dt;
    }
    return scene;
}

Scene prepare(const State &s, View camera) {
    const auto &vehicle = controlledVehicle(s);
    auto scene = prepareVehicle(vehicle, camera);
    if (&vehicle != &s) {
        scene.school = trainingView(s.training);
        scene.dust = {};
        scene.rain = 0;
    }
    return scene;
}

std::optional<NavTap> tabletHit(const Scene &s, double x, double y) {
    if (s.camera != View::Cab || s.warehouseView || s.phone.held ||
        s.phase == Phase::Crashed || s.visionLoss >= 1) return {};
    const auto q = s.cabinToView;
    const Vec ray = cockpitRest.apply(Rotation{q.w, q.v * (-1)}.apply(
        {x, -y, -focalLength * cockpitScale * s.zoom}));
    // Match the tilted housing's local axes in instruments.glsl.
    const Vec normal = unit(tabletCentre * -1);
    const Vec horizontal = unit(cross(up, normal));
    if (dot(normal, ray) >= 0) return {};
    const Vec eye = cockpitRest.apply(s.cabinEye) - tabletCentre;
    const Vec p = eye - ray * (dot(eye, normal) / dot(ray, normal));
    double u = tablet.w / 2 + dot(p, horizontal) / tabletScale;
    double v = tablet.h / 2 - dot(p, cross(normal, horizontal)) / tabletScale;
    if (u < 0 || v < 0 || u >= tablet.w || v >= tablet.h) return {};
    if (!s.displays) return NavTap{};
    const Page page = s.computer.page;
    for (int i = 0; i < 5; ++i) {
        if (navTab(i).contains(u, v)) return NavTap{NavKey::Tab, i};
        if (page == Page::Route && editKey(i).contains(u, v)) {
            constexpr NavKey keys[]{NavKey::Insert, NavKey::Remove, NavKey::Direct,
                                    NavKey::Cancel, NavKey::Execute};
            return NavTap{keys[i]};
        }
    }
    for (int i = 0; i < 4; ++i) {
        if (!routeRow(i).contains(u, v)) continue;
        if (page == Page::Route) return NavTap{NavKey::Row, i};
        if (page == Page::Data) return NavTap{NavKey::Choose, i};
        if (page == Page::Nav && i < 2) return NavTap{i ? NavKey::Inertial : NavKey::Surface};
    }
    return NavTap{}; // The bezel and empty space also consume the click.
}

// Hover and click use the same projection. A blank part of the tablet
// absorbs the click without advertising a button or grabbing the stick.
PointerHit pointerHit(const Scene &s, double x, double y) {
    if (s.phone.held) {
        const auto centre = handsetOffset(s.player.phoneRaise, s.player.phoneAside);
        return {.phone = phoneHit(x + 170 - centre.x, y + 328 - centre.y, s.phone)};
    }
    if (auto tap = tabletHit(s,x,y)) return {.tablet = tap};
    return {.control = cockpitHit(s,x,y)};
}
