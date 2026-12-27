#include "audio.hpp"
#include "freight.hpp"
#include <algorithm>
#include <array>

// The dashboard is tilted with the resting gaze. The overhead and the
// chair are already in ship axes. Keep the source fixed as the head turns.
static Vec switchPosition(Switch sw, const State &s) {
    for (int i=0; i<6; ++i) {
        if (sw == lightKeys[i]) return vec_add(pilotEye, lightKey(i));
        if (sw == powerKeys[i]) return vec_add(pilotEye, powerKey(i));
    }
    if (sw == Switch::Gear) return vec_add(pilotEye, rotate(cockpitRest, gearHandle(s.cockpit.gearUp)));
    if (sw < Switch::Glovebox)
        return vec_add(pilotEye, rotate(cockpitRest, vec_sub(firstButton, vec_scale(up, (int(sw) * buttonStep)))));
    if (sw == Switch::Glovebox) return vec_add(pilotEye, rotate(cockpitRest, gloveButton));
    if (sw <= Switch::Warmer) {
        auto key = sw == Switch::Cooler ? cooler : sw == Switch::Warmer ? warmer :
                   rocker(int(sw) - int(Switch::Cabin));
        Vec point = vec_add(stripCentre, vec_scale(Vec{key.x + key.w*.5 - strip.w*.5,strip.h*.5 - key.y - key.h*.5,0}, stripScale));
        return vec_add(pilotEye, rotate(cockpitRest, point));
    }
    if (sw <= Switch::Gimbal) {
        Vec key = vec_add(selectorCentre, vec_scale(selectorUp, ((int(Switch::Rcs)-int(sw))*selectorPitch)));
        return vec_add(vec_add(pilotEye, seatPivot), rotate(turn(vec_scale(up, chairAngle(s))), vec_sub(key, seatPivot)));
    }
    if (sw <= Switch::Engines) {
        int key = int(sw) - int(Switch::Parking) + 1;
        return vec_add(vec_add(vec_add(pilotEye, overheadCentre), vec_scale(right, ((overheadX(key)-480)*overheadScale))), vec_scale(unit({0,-1,1}), .030));
    }
    int lens = int(sw) - int(Switch::HoldCamera);
    return inBay(s) ? aisleKey(lens) : vec_add(pilotEye, freightKey(lens));
}

constexpr Vec shutterMotor{0,3.54,hatch}, stairMotor{stairX,deck,hatch};

static void cueAt(Cues *cues, Cue cue, Vec source, float strength = 1) {
    cues->flags.set(size_t(cue));
    cues->sources[size_t(cue)] = source;
    cues->strength[size_t(cue)] = strength;
}

static void boltCues(Cues *cues, Actuator old, Actuator now, Vec spindle) {
    if (old.locking != now.locking) cueAt(cues, Cue::Switch, spindle);
    if (old.bolts != now.bolts && (now.bolts == 0 || now.bolts == lockTicks))
        cueAt(cues, Cue::Bolt, spindle);
}

Cues soundCues(const State &a, const State &b, const Controls &c) {
    Cues cues{};
    auto &events = cues.flags;
    if (a.training.session != Session::Off || b.training.session != Session::Off) {
        Vec speaker = vec_sub(trainingScreen(b.district), vec_scale(up, .24));
        const auto &x = a.training, &y = b.training;
        if (x.paused != y.paused) cueAt(&cues, Cue::PcKey, speaker);
        else if (x.session != y.session) {
            if (y.session == Session::Failed) cueAt(&cues, Cue::PcCrash, speaker);
            else if (y.session == Session::Passed) cueAt(&cues, Cue::PcPass, speaker);
            else cueAt(&cues, Cue::PcKey, speaker);
        } else if (!y.paused && !x.worlds.empty() && !y.worlds.empty() && y.session == Session::Running) {
            const auto &before = x.worlds.front(), &after = y.worlds.front();
            const auto &old = before.bay.lifts[size_t(Depot::Central)], &now = after.bay.lifts[size_t(Depot::Central)];
            if ((std::abs(old.truck.speed) > .25 && !now.truck.speed) ||
                (std::abs(old.liftSpeed) > .04 && !now.liftSpeed) ||
                before.bay.pallets[0].support != after.bay.pallets[0].support ||
                before.ground.parking != after.ground.parking ||
                before.collar.mode != after.collar.mode ||
                before.reverser.ticksLeft == 1 || before.phase != after.phase)
                cueAt(&cues, Cue::PcClank, speaker);
            else if (c.clicks.any() || !c.taps.empty()) cueAt(&cues, Cue::PcKey, speaker);
        }
        return cues;
    }
    if (c.restart || c.reset || (a.phase == Phase::Crashed && b.phase != Phase::Crashed)) {
        events.set(size_t(Cue::Reset));
        return cues;
    }
    if (a.phase == Phase::Crashed) return cues;
    if (b.phase == Phase::Crashed) {
        events.set(size_t(Cue::Impact));
        return cues;
    }
    if (a.phase == Phase::Flying && b.phase == Phase::Parked) events.set(size_t(Cue::Touchdown));
    for (int i = 0; i <= dockButton; ++i) {
        int left = b.ground.rearButtons[i];
        if (!left) continue;
        Vec key = i == dockButton ? aisleKey(3) : serviceButton(i % 4, i >= 4);
        if (left == buttonCycle) cueAt(&cues, Cue::ButtonDown, key);
        // Leave three ticks for the recording's lead-in before the spring tops out.
        if (left == 3 && a.ground.rearButtons[i] == 4) cueAt(&cues, Cue::ButtonUp, key);
    }
    auto stops = [](Actuator old, Actuator now) {
        return old.travel != now.travel && (now.travel == 0 || now.travel == doorTime);
    };
    if (stops(a.ground.shutter,b.ground.shutter)) cueAt(&cues, Cue::HatchStop, shutterMotor);
    if (stops(a.ground.airstair,b.ground.airstair)) cueAt(&cues, Cue::StairStop, stairMotor);
    boltCues(&cues, a.ground.shutter,b.ground.shutter,hatchSpindle);
    boltCues(&cues, a.ground.airstair,b.ground.airstair,stairSpindle);
    if (a.ground.clamp.down != b.ground.clamp.down)
        cueAt(&cues, Cue::Switch,palletGrip(b.ground.clamp.down));
    if (a.ground.clamp.travel != b.ground.clamp.travel &&
        (!b.ground.clamp.travel || clampedCargo(b.ground)))
        cueAt(&cues, Cue::Bolt, {0,deck+.2,hatch-.9});
    if (!b.phone.held && !a.pilot.unconsciousTicks && !a.wash.active) {
        for (int i = 0; i <= int(Switch::DockCamera); ++i)
            if (c.clicks[i] || (Switch(i) == Switch::WipeMode && c.wiperSteps))
                cueAt(&cues, Cue::Switch, switchPosition(Switch(i),a));
    }
    if (a.ground.place==Place::Pilot && b.ground.place==Place::Pilot) {
        auto was = thrustKeyPositions(a), is = thrustKeyPositions(b);
        if (was != is) {
            auto faces = gripFaces(b,displayedStick(b));
            for (size_t i=0; i<faces.size(); ++i) {
                if (was[i]==is[i]) continue;
                Vec key = vec_add(vec_add(pilotEye, seatPivot), rotate(turn(vec_scale(up, chairAngle(b))), vec_sub(faces[i].centre, seatPivot)));
                cueAt(&cues, is[i] ? Cue::ButtonDown : Cue::ButtonUp, key, .32f);
            }
        }
    }
    for (size_t i=0; i<b.bay.pallets.size(); ++i) {
        const auto &p = b.bay.pallets[i];
        if (p.leaking && !a.bay.pallets[i].leaking) {
            auto pose = p.support == Support::Forks ? liftPose(palletCarrier(b.bay, p)) : LiftPose{};
            cueAt(&cues, Cue::Rupture,transformPoint(pose, vec_add(p.position, vec_scale(up, 1.57))));
        }
    }
    if (inBay(b)) {
        const Depot site = nearestDepot(b.position);
        const auto &old = a.bay.lifts[size_t(site)].tip;
        const auto &lift = b.bay.lifts[size_t(site)];
        if (lift.tip.grounded && !old.grounded && old.rate > .08) {
            Vec contact = old.side ? Vec{old.side * .85,2.6,0} : Vec{0,lift.lift-.08,-forkReach-1};
            Vec point = vec_add(lift.truck.position, rotate(turn(vec_scale(up, -lift.truck.heading)), contact));
            cueAt(&cues, Cue::Bump, transformPoint(liftPose(lift), point), float(std::min(1., old.rate * 1.5)));
        }
    }
    const size_t depot = size_t(nearestDepot(b.position));
    const auto &from = a.bay.pools[depot], &to = b.bay.pools[depot];
    if (a.bay.carriedPack.has_value() != b.bay.carriedPack.has_value()) {
        if (from.benchPack.has_value() != to.benchPack.has_value()) cueAt(&cues, Cue::Cell,boostCradle);
        else if (from.spare && to.spare && from.spare->booster.has_value() != to.spare->booster.has_value())
            cueAt(&cues, Cue::Cell,chargePort(*to.spare));
        else cueAt(&cues, Cue::Cell,chargePort(b.bay.lifts[depot]));
    }
    if (from.spare && to.spare && !driving(a) && !driving(b)) {
        for (int i : {0,1}) {
            const auto &old = from.leads.loose[i], &now = to.leads.loose[i];
            if (old.has_value() != now.has_value()) {
                const auto &bay = now ? a.bay : b.bay;
                const auto &pool = bay.pools[depot];
                cueAt(&cues, Cue::Bolt,plugPosition(i,pool.leads,bay.lifts[depot],*pool.spare));
            } else if (old && now && old->y>plugFloor && now->y==plugFloor)
                cueAt(&cues, Cue::Bump,*now,.32f);
        }
    }
    if (driving(a) && driving(b)) {
        const Depot site = nearestDepot(b.position);
        const auto &old = a.bay.lifts[size_t(site)], &now = b.bay.lifts[size_t(site)];
        const auto &truck = now.truck;
        auto yaw = turn(vec_scale(up, -truck.heading));
        Vec fork = vec_add(vec_add(truck.position, rotate(yaw, vec_scale(forward, forkReach))), vec_scale(up, now.lift));
        float strike = float(std::min(1.,std::abs(old.liftSpeed)/.64));
        // A normal valve closure coasts to rest. Only an abrupt stop hits metal.
        if (!now.liftSpeed && std::abs(old.liftSpeed) > .035)
            cueAt(&cues, Cue::MastStop, vec_sub(fork, rotate(yaw, forward)), .18f+.82f*strike);
        for (size_t i=0; i<b.bay.pallets.size(); ++i) {
            const auto &p = b.bay.pallets[i];
            if (a.bay.pallets[i].support == p.support || !present(p,site)) continue;
            Cue contact = p.support == Support::Forks ? Cue::Pickup :
                          p.support == Support::Ship ? Cue::Deck : Cue::SetDown;
            cueAt(&cues, contact,p.position,.23f+.77f*strike);
        }
        // Ignore the last centimetres of creep against a stop after impact.
        // Service braking never removes this much speed in one tick.
        float speed = float(std::abs(old.truck.speed));
        if (!truck.speed && speed > .25f)
            cueAt(&cues, Cue::Bump, old.truck.speed > 0 ? fork
                                              : vec_add(vec_sub(truck.position, vec_scale(rotate(yaw, forward), 1.32)), vec_scale(up, .45)),
               std::min(1.f,.14f+.38f*speed));
        for (int axle : {0,2}) {
            if (old.truck.wheels[axle].ground < .002 && truck.wheels[axle].ground >= .002 && speed > .15f)
                cueAt(&cues, Cue::Joint,vec_add(truck.position, vec_scale(rotate(yaw, forward), (-wheelCentre(forklift,axle).z))), speed/2.8f);
        }
    }
    if (a.ground.place == Place::Foot && b.ground.place == Place::Foot) {
        // The leading boot lands when its swing reaches the end of the stride.
        if (std::cos(a.player.stride)*std::cos(b.player.stride) < 0) {
            double side = std::sin(b.player.stride) > 0 ? .128 : -.128;
            Vec foot = vec_add(vec_add(b.ground.feet, vec_scale(b.player.step, .275)), vec_scale(rotate(turn(vec_scale(up, -b.cabLook.x)), right), side));
            float force = float(length(b.player.step));
            cueAt(&cues, foot.z < bridgeThreshold ? Cue::MetalStep : Cue::ConcreteStep,foot,force);
        }
        if (a.bay.carried != b.bay.carried || a.bay.carriedCell != b.bay.carriedCell) {
            const auto site = nearestDepot(b.position);
            const auto &old = a.bay.counters[size_t(site)], &now = b.bay.counters[size_t(site)];
            for (int i=0; i<3; ++i)
                if (old.shelf[i] != now.shelf[i]) cueAt(&cues, Cue::Carton,shelf(i),b.bay.carried < 0 ? 1.f : .46f);
            if (old.tray != now.tray) cueAt(&cues, Cue::Carton,tray,b.bay.carried < 0 ? 1.f : .46f);
            for (int i=0; i<2; ++i)
                if (old.rack[i] != now.rack[i]) cueAt(&cues, Cue::Cell,rack(i),b.bay.carriedCell ? .55f : 1.f);
            if (a.bay.socket != b.bay.socket) cueAt(&cues, Cue::Cell,cellSocket,b.bay.socket ? 1.f : .55f);
        }
    }
    if (!a.output.main && b.output.main) events.set(size_t(Cue::Ignite));
    if (!a.output.lift && b.output.lift) events.set(size_t(Cue::Lift));
    if ((a.output.main && !b.output.main) || (a.output.lift && !b.output.lift))
        events.set(size_t(Cue::Release));
    const int gear = b.cockpit.retractionTicks;
    if (a.cockpit.gearUp != b.cockpit.gearUp ||
        (b.reverser.ticksLeft == reverserTravel - 1 && a.reverser.ticksLeft != b.reverser.ticksLeft))
        events.set(size_t(Cue::Hydraulic));
    if ((a.reverser.ticksLeft && !b.reverser.ticksLeft) ||
        (a.cockpit.retractionTicks != gear && (gear == 0 || gear == gearTravel)))
        events.set(size_t(Cue::Lock));
    return cues;
}

void collect(Cues *pending, Cues incoming) {
    if (incoming.flags[size_t(Cue::Reset)]) *pending = {};
    for (size_t i = 0; i < incoming.sources.size(); ++i)
        if (incoming.flags[i]) {
            pending->sources[i] = incoming.sources[i];
            pending->strength[i] = incoming.strength[i];
        }
    pending->flags |= incoming.flags;
}

// The tines are 8 cm thick. At minimum height they clear the concrete
// by 1 cm, but rest on the ship deck at the bottom of the unloading stroke.
static bool rubbing(const Warehouse &bay, Depot site, Vec fork, Vec ahead) {
    if (fork.z - std::abs(ahead.z) < hatch && fork.y <= deck + .0801) return true;
    for (const auto &p : bay.pallets) {
        if (!present(p,site) || p.support == Support::Forks) continue;
        double height = fork.y - p.position.y;
        if (height < 0 || height > slot) continue;
        // Clip each two-metre tine to the depth of the pallet, then test
        // its width against the three runners or the underside of the skid.
        auto local = turn(vec_scale(up, p.angle));
        Vec axis = rotate(local, ahead);
        for (double side : {-.46,.46}) {
            Vec centre = rotate(local, vec_sub(vec_add(fork, vec_scale(cross(ahead,up), side)), p.position));
            double span = .71 + .091*std::abs(axis.x);
            double lo = -1, hi = 1;
            if (std::abs(axis.z) > 1.e-6) {
                double t = -centre.z/axis.z, r = span/std::abs(axis.z);
                lo = std::max(lo,t-r);
                hi = std::min(hi,t+r);
                if (lo > hi) continue;
            } else if (std::abs(centre.z) > span) continue;
            double x = centre.x + axis.x*(lo+hi)*.5;
            double width = .091*std::abs(axis.z) + std::abs(axis.x)*(hi-lo)*.5;
            if (height >= slot-.001 && std::abs(x) <= 1.02+width) return true;
            for (double runner : {-.9,0.,.9})
                if (std::abs(x-runner) <= .1+width) return true;
        }
    }
    return false;
}

static void addSource(AudioScene *out, Sound sound, Vec point, float gain, float rate,
                      float cutoff, float path = 1) {
    Vec delta = vec_sub(point, out->ear);
    float range = float(std::max(.3,length(delta)));
    float side = float(dot(delta,out->earRight))/range;
    float behind = std::max(0.f,-float(dot(delta,out->gaze))/range);
    auto &layer = out->loops[size_t(sound)];
    float volume = path*gain/(1+.32f*range);
    if (volume > layer.gain)
        layer = {volume,rate,cutoff/(1+.09f*range+1.3f*behind),.68f*side};
}

static void warehouseLoops(AudioScene *out, const State &s, const Scene &scene, float aperture) {
    const bool hall = out->room == Room::Warehouse;
    // The depot's extraction fans carry into the hold through the open doors.
    float through = hall ? 1.f : float(scene.dock.door)*aperture;
    if (out->room == Room::Outside) return;
    for (const auto &p : s.bay.pallets) {
        if (!p.leaking || p.lostGasKg >= gasKg || !present(p,scene.depot)) continue;
        bool crossesDoor = hall == (p.support == Support::Ship);
        float path = crossesDoor ? float(scene.dock.door)*aperture : 1.f;
        float pressure = float(1 - p.lostGasKg/gasKg);
        auto pose = p.support == Support::Forks ? liftPose(palletCarrier(s.bay, p)) : LiftPose{};
        addSource(out, Sound::Leak,transformPoint(pose, vec_add(p.position, vec_scale(up, 1.57))),1.2f*std::sqrt(pressure),.7f+.45f*pressure,12000,path);
    }
    if (!through) return;
    addSource(out, Sound::Fans,{0,6,4},.127f,1,3200,through);
    if (!driving(s)) return;

    const auto &lift = s.bay.lifts[size_t(scene.depot)];
    const auto &v = lift.truck;
    Vec ahead = rotate(turn(vec_scale(up, -v.heading)), forward);
    Vec drive = vec_add(vec_add(v.position, vec_scale(ahead, (forklift.wheelbase*.5))), vec_scale(up, forklift.radius));
    Vec fork = vec_add(vec_add(v.position, vec_scale(ahead, forkReach)), vec_scale(up, lift.lift));
    float speed = float(std::abs(v.speed)/2.8);
    float torque = float(std::abs(v.torque)/forklift.motorTorque);
    float load = carrying(s.bay,scene.depot) ? 1.f : 0.f;
    float rise = float(std::max(0.,lift.liftSpeed)/.70);
    float fall = float(std::max(0.,-lift.liftSpeed)/.64);
    addSource(out, Sound::Motor,drive,.25f*speed + .29f*torque,.26f+1.38f*speed,v.braking ? 1400 : 4600);
    addSource(out, Sound::Tyres,v.position,.23f*speed,.55f+.76f*speed,1100);
    addSource(out, Sound::Hoist,vec_add(vec_sub(v.position, vec_scale(ahead, .53)), vec_scale(up, .63)),(.42f+.28f*load)*rise,.66f+.46f*rise,4200);
    addSource(out, Sound::Valve,transformPoint(liftPose(lift), vec_sub(fork, ahead)),.34f*fall,.74f+.36f*fall,5800);
    if (speed && rubbing(s.bay,scene.depot,fork,ahead))
        addSource(out, Sound::Scrape,fork,.55f*std::sqrt(speed),.53f+.66f*speed,6200);
}

// Ringback comes from the handset, even with the ship powered down.
static void ringback(AudioScene *out, const Phone &phone, bool cab) {
    const auto &call = phone.call;
    if (cab && call && ringing(*call) && call->ticks % 180 < 94)
        out->loops[size_t(Sound::Ringback)] = {phone.held ? .32f : .11f, 1, 2600, phone.held ? -.15f : .32f};
}

static float panAt(const AudioScene &scene, Vec delta) {
    return .74f * float(dot(delta,scene.earRight) / std::max(.3,length(delta)));
}

static void doorMotor(AudioScene *out, size_t channel, Actuator door, Vec source, float speed) {
    if (door.travel == 0 || door.travel == doorTime) return;
    Vec delta = vec_sub(source, out->ear);
    float level = .31f / (1 + .36f*float(length(delta)));
    out->loops[channel] = {level, speed, 4900, panAt(*out,delta)};
}

static void panelSounds(AudioScene *out, const State &s, const Scene &scene) {
    const auto &h = scene.hud;
    if (scene.bus) {
        for (size_t i=0; i<scene.oil.size(); ++i) {
            const auto &v = scene.oil[i];
            out->cautions[2*i] = v.open;
            out->cautions[2*i+1] = v.restriction && !v.hot;
        }
    }
    if (!scene.displays) return;
    out->cautions[4] = h.engines.parkingWarning;
    out->cautions[5] = h.engines.zeroThrottle && h.fuelFraction != 0;
    out->cautions[6] = scene.phase == Phase::Flying && scene.gear == Gear::Down && h.warning != Warning::None;

    // The sensors see the local pad and the rear buffers even with no route set.
    double fraction = 1;
    if (scene.phase == Phase::Flying && h.climb < -.03 && h.clearance < 20 &&
        (s.body == moon ? onFlightPad(s) : h.onPad))
        fraction = h.clearance / 20.;
    if (scene.phase == Phase::Parked && scene.body == moon && scene.ground.gear.speed < -.01) {
        const auto &a = scene.dock.approach;
        if (a.gap >= 0 && std::abs(a.offset) < 5 && std::abs(a.yaw) < 45*rad)
            fraction = a.gap / 12.;
    }
    if (fraction < 1) out->proximityPeriod = int(sampleRate * (.12 + .70*fraction));
}

AudioScene prepareAudio(const State &s, const Scene &scene) {
    if (s.wash.active) return {};
    const bool warehouse = driving(s) || (inBay(s) && s.ground.feet.z > hatch);
    if (warehouse && s.body != moon) return {};
    const bool cab = scene.camera == View::Cab || warehouse;
    const float height = float(std::max(0., altitude(s.position, s.body)));
    // Use the sky's 5.3 km scale height. Let the low end carry further than the hiss.
    const float air = s.body == practice ? std::exp(-height / 5300.f) : 0;
    const float outside = air < .001f ? 0 : std::sqrt(air);
    AudioScene result{};
    result.volume = cab ? 1 : outside;
    result.room = warehouse ? Room::Warehouse : cab ? Room::Cabin : Room::Outside;
    if (inBay(s)) {
        result.ear = scene.berthEye;
        result.earRight = scene.viewRight;
        result.gaze = scene.viewForward;
    } else {
        auto q = scene.cabinToView;
        Rotation gaze = compose(cockpitRest, Rotation{q.w,vec_scale(q.v, -1)});
        result.ear = vec_add(pilotEye, rotate(cockpitRest, scene.cabinEye));
        result.earRight = rotate(gaze, right);
        result.gaze = rotate(gaze, forward);
    }
    auto &layer = result.loops;
    if (s.phase == Phase::Crashed) return result;
    if (scene.school.session != Session::Off) {
        // The virtual camera can be kilometres away. Sound stays at the PC.
        result.ear = vec_add(trainingScreen(s.district), vec_scale(forward, .5));
        result.earRight = vec_scale(right, -1);
        result.gaze = vec_scale(forward, -1);
        if (!scene.school.paused && scene.school.session == Session::Running) {
            const auto &m = s.training.worlds.front();
            const auto &l = m.bay.lifts[size_t(Depot::Central)];
            float motor = float(std::min(1., std::abs(l.truck.speed)/2.8 + std::abs(l.liftSpeed) +
                                         std::abs(m.ground.gear.speed)/5.6));
            float jet = float(std::min(1., m.output.lift + std::abs(m.output.main) +
                                       .32*length(m.output.jets) + .25*length(m.output.steering)));
            layer[size_t(Sound::PcMotor)] = {.38f*motor,.72f+motor*1.8f,3700};
            layer[size_t(Sound::PcJet)] = {.45f*std::sqrt(jet),.75f+jet,1700+2000*jet};
        }
        return result;
    }

    if (s.district.active) {
        ringback(&result, s.phone, cab);
        return result;
    }
    if (warehouse && (!scene.dock.approach.contact || !scene.dock.door)) {
        warehouseLoops(&result,s,scene,0);
        ringback(&result, s.phone, cab);
        return result;
    }

    if (!warehouse) panelSounds(&result,s,scene);
    const float drive = std::sqrt(std::abs(float(s.output.main)));
    const float lift = std::sqrt(float(s.output.lift));
    const float jet = float(std::min(1., scene.hud.engines.jetLevel + length(s.output.steering)));
    const float power = std::max(drive, lift * .8f);
    const float load = std::min(1.f, float(scene.busAmps) / 100);
    const float wind = std::min(1.f, float(length(s.velocity)) / 180);
    const bool reverse = s.output.main < 0;
    if (cab && scene.bus) {
        layer[size_t(Sound::Cabin)] = {.125f, .94f};
        float flow = float(s.power.flow)/flowTicks;
        float pressure = float(s.power.pressure)/primeTicks;
        layer[size_t(Sound::Pump)] = {(.068f + .07f * load + .04f * power)*(.65f*flow+.35f*pressure),
                                     .48f + .31f*flow + .15f * load + .11f * power};
        if (s.power.starter && !cellOnline(s)) {
            float rpm = float(s.power.starter)/startTicks;
            layer[size_t(Sound::Motor)] = {.24f*rpm,.34f+1.45f*rpm,4300};
        }
    }
    // The feed compressor spins up with ACT before ignition. Loading either
    // engine raises its pitch again. Only the cabin carries the unloaded whirr.
    const float throttle = cellOnline(s) ? float(s.actualThrottle) : 0;
    const float thrust = std::max(drive, lift);
    layer[size_t(Sound::Compressor)] = {cab ? .067f * std::sqrt(throttle) + .105f * thrust : .15f * thrust,
                                        .49f + .51f * throttle + .37f * thrust, cab ? 1800.f : 3700.f};
    layer[size_t(Sound::Drive)] = {(cab ? .56f : .42f) * drive,
                                   (reverse ? .69f : .83f) + .32f * drive, cab ? 840.f : 3600.f};
    layer[size_t(Sound::Lift)] = {(cab ? .39f : .36f) * lift, .78f + .64f * lift};
    layer[size_t(Sound::Turbine)] = {(cab ? .115f : .19f) * power,
                                     .46f + .72f * drive + .28f * lift, cab ? 950.f : 4300.f};
    const float roar = drive + .72f * lift + .25f * jet;
    layer[size_t(Sound::Exhaust)] = {cab ? .12f * outside * roar : .68f * roar,
                                     .72f + .36f * power, cab ? 540.f : 420.f + 14500 * outside};
    layer[size_t(Sound::Wind)] = {cab ? .16f * outside * wind + .13f * jet : .48f * wind,
                                  .85f + .48f * wind, cab ? 850.f : 6400.f};
    layer[size_t(Sound::Rain)] = {float(scene.rain) * (cab ? .15f : .09f)};
    const bool reversing = s.reverser.ticksLeft && !s.output.main;
    const bool gear = scene.gear == Gear::Raising || scene.gear == Gear::Lowering;
    if (scene.bus && (reversing || gear))
        layer[size_t(Sound::Servo)] = {.21f, reversing ? .93f : .62f, cab ? 1600.f : 8200.f};
    else if (cab && scene.bus && s.cockpit.wipeTicks)
        layer[size_t(Sound::Servo)] = {.052f, .48f + .18f * float(scene.blade), 730};
    // Sound reaches the loading lane through both openings. A closed
    // door still conducts a muffled hum through the connected structure.
    const auto &g = s.ground;
    float cargo = float(g.shutter.travel)/doorTime;
    float stair = float(g.airstair.travel)/doorTime;
    float aperture = std::min(1.f,cargo + .55f*stair);
    if (warehouse) {
        Vec delta = vec_sub(Vec{stairX * stair / (1 + cargo*2),deck+1.,hatch}, result.ear);
        float range = float(length(delta));
        float gain = float(scene.dock.door) * (.16f + .84f*aperture) / (1 + .24f*range);
        for (auto &loop : layer) {
            loop.gain *= gain;
            loop.cutoff = std::min(loop.cutoff,(480.f + 8700*aperture)/(1 + .09f*range));
            loop.pan = panAt(result,delta);
        }
    }
    warehouseLoops(&result,s,scene,aperture);
    ringback(&result, s.phone, cab);
    if (cab) {
        doorMotor(&result,hatchLoop,g.shutter,shutterMotor,1.12f);
        doorMotor(&result,stairLoop,g.airstair,stairMotor,.69f);
    }
    return result;
}

static void playEffect(Mixer *m, Sound sound, float gain, float rate, double delay = 0) {
    m->effects[m->next++ % m->effects.size()] = {sound, -delay * sampleRate, gain, rate};
}

static void playLocalEffects(Mixer *m, const Cues &events) {
    struct Recording { Cue cue; Sound sound; float gain, rate; };
    constexpr auto recordings = std::to_array<Recording>({
        {Cue::PcKey, Sound::PcKey, .48f, 1},
        {Cue::PcPass, Sound::PcPass, .50f, 1},
        {Cue::PcClank, Sound::PcClank, .60f, 1},
        {Cue::PcCrash, Sound::PcCrash, .82f, 1},
        {Cue::Switch, Sound::Switch, .41f, .87f},
        {Cue::ButtonDown, Sound::Switch, .55f, .76f},
        {Cue::ButtonUp, Sound::Switch, .26f, 1.24f},
        {Cue::Bolt, Sound::Lock, .52f, .77f},
        {Cue::HatchStop, Sound::Lock, .36f, 1.17f},
        {Cue::StairStop, Sound::Lock, .31f, .89f},
        {Cue::Pickup, Sound::Clank, .57f, 1.19f},
        {Cue::Pickup, Sound::Rattle, .34f, .96f},
        {Cue::SetDown, Sound::Thump, .91f, .93f},
        {Cue::SetDown, Sound::Rattle, .32f, .83f},
        {Cue::Deck, Sound::Thump, .78f, .86f},
        {Cue::Deck, Sound::Clank, .58f, .73f},
        {Cue::MastStop, Sound::Rattle, .46f, .83f},
        {Cue::Rupture, Sound::Clank, .91f, 1.42f},
        {Cue::Rupture, Sound::Thump, 1.f, 1.21f},
        {Cue::Bump, Sound::Thump, 1.f, .72f},
        {Cue::Bump, Sound::Clank, .62f, .88f},
        {Cue::Joint, Sound::Thump, .19f, 1.24f},
        {Cue::Carton, Sound::Thump, .27f, 1.48f},
        {Cue::Cell, Sound::Clank, .28f, 1.42f},
        {Cue::ConcreteStep, Sound::Thump, .17f, 1.36f},
        {Cue::MetalStep, Sound::Thump, .16f, 1.14f},
        {Cue::MetalStep, Sound::Rattle, .09f, .68f},
    });
    for (auto [cue, sound, gain, rate] : recordings) {
        const auto i = size_t(cue);
        if (events.flags[i])
            m->effects[m->next++ % m->effects.size()] = {
                sound, 0, gain * events.strength[i], rate, events.sources[i]};
    }
}

static void trigger(Mixer *m, const Cues &events, bool local) {
    const auto &cues = events.flags;
    if (local) playLocalEffects(m, events);
    if (cues[size_t(Cue::Ignite)]) playEffect(m, Sound::Ignition, .32f, .91f);
    if (cues[size_t(Cue::Lift)]) playEffect(m, Sound::Ignition, .19f, 1.33f);
    if (cues[size_t(Cue::Release)]) playEffect(m, Sound::Vent, .105f, .58f);
    if (cues[size_t(Cue::Hydraulic)]) playEffect(m, Sound::Vent, .16f, .84f);
    if (cues[size_t(Cue::Lock)]) {
        playEffect(m, Sound::Lock, .44f, .95f);
        playEffect(m, Sound::Vent, .12f, .72f, .37);
    }
    if (cues[size_t(Cue::Touchdown)]) playEffect(m, Sound::Lock, .48f, .66f);
    if (cues[size_t(Cue::Impact)]) {
        playEffect(m, Sound::Lock, .89f, .53f);
        playEffect(m, Sound::Ignition, .65f, .61f, .09);
    }
}

static void panelSpeaker(Mixer *m, const AudioScene &scene, int frames) {
    const Vec speaker = vec_add(pilotEye,{0,-.26,-.72});
    bool rising = (scene.cautions & ~m->cautions).any();
    m->cautions = scene.cautions;
    if (scene.room != Room::Cabin || !scene.volume) {
        m->sincePing = 0;
        return;
    }
    // A caution owns the speaker for the whole four-tone sequence.
    for (const auto &effect : m->effects)
        if (effect.sound == Sound::Caution && effect.gain) return;
    if (rising) {
        m->effects[m->next++ % m->effects.size()] = {Sound::Caution,0,.36f,1,speaker};
        m->sincePing = 0;
        return;
    }
    const int period = scene.proximityPeriod;
    if (!period) {
        m->sincePing = 0;
        return;
    }
    // Schedule against the sample clock so a changing frame rate cannot
    // speed up the pings. Shorten the current gap as the ship closes in.
    int delay = m->sincePing ? std::max(0,period-m->sincePing) : 0;
    m->sincePing += frames;
    for (; delay < frames; delay += period) {
        m->effects[m->next++ % m->effects.size()] = {Sound::Proximity,-double(delay),.26f,1,speaker};
        m->sincePing = frames-delay;
    }
}

static Stereo sample(const std::vector<Stereo> &clip, double position) {
    const size_t i = size_t(position);
    const float t = float(position - i);
    const auto a = clip[i], b = clip[i + 1 == clip.size() ? 0 : i + 1];
    return {a.left + t * (b.left - a.left), a.right + t * (b.right - a.right)};
}

static float tap(const Mixer &m, size_t delay) {
    return m.reflections[(m.write + m.reflections.size() - delay) % m.reflections.size()];
}

void mix(Mixer *m, const Samples &samples, const AudioScene &scene, Cues cues, std::span<Stereo> output) {
    if (cues.flags[size_t(Cue::Reset)]) *m = {};
    const bool local = scene.room != Room::Outside;
    if (scene.volume > 0) trigger(m, cues, local);
    panelSpeaker(m,scene,int(output.size()));
    std::fill(output.begin(), output.end(), Stereo{});
    for (size_t i = 0; i < loopCount; ++i) {
        const auto &clip = samples[i >= hatchLoop ? size_t(Sound::Servo) : i];
        auto &v = m->loops[i];
        auto target = scene.loops[i];
        if (clip.empty()) continue;
        if (!target.gain && v.gain < .000001f) {
            v.gain = 0;
            v.rate = target.rate;
            continue;
        }
        // Fractional playback keeps the rotor in phase as its speed changes.
        // Let its bearings coast long after combustion stops.
        const bool compressor = i == size_t(Sound::Compressor);
        const bool rotor = compressor || i == size_t(Sound::Turbine);
        float glide = 1.f / (sampleRate * (rotor ? .22f : .04f));
        if (compressor) glide = 1.f / (sampleRate * (target.rate > v.rate ? .12f : .36f));
        float fade = rotor && target.gain < v.gain ? 1.f / (sampleRate * .42f) : .0018f;
        float filter = 1 - std::exp(-2 * float(std::numbers::pi) * target.cutoff / sampleRate);
        for (auto &frame : output) {
            v.rate += glide * (target.rate - v.rate);
            v.gain += fade * (target.gain - v.gain);
            v.filter += .002f * (filter - v.filter);
            auto x = sample(clip, v.position);
            v.position += v.rate;
            if (v.position >= clip.size()) v.position -= clip.size();
            v.low.left += v.filter * (x.left - v.low.left);
            v.low.right += v.filter * (x.right - v.low.right);
            v.pan += .002f * (target.pan - v.pan);
            frame.left += v.gain * (1 - v.pan) * v.low.left;
            frame.right += v.gain * (1 + v.pan) * v.low.right;
        }
    }
    for (auto &e : m->effects) {
        if (!e.gain) continue;
        const auto &clip = samples[size_t(e.sound)];
        float gain = e.gain, pan = 0, filter = 1;
        if (e.source) {
            Vec delta = vec_sub(*e.source, scene.ear);
            float range = float(std::max(.1,length(delta)));
            pan = .78f * float(dot(delta,scene.earRight)) / range;
            float behind = std::max(0.f, -float(dot(delta,scene.gaze)) / range);
            gain *= local ? 1.42f / (1 + .62f*range) : 0;
            filter = .92f / (1 + .11f*range + 2.3f*behind);
        }
        for (auto &frame : output) {
            if (e.position < 0) {
                ++e.position;
                continue;
            }
            if (e.position >= clip.size()) {
                e = {};
                break;
            }
            auto x = sample(clip, e.position);
            e.position += e.rate;
            if (e.source) {
                e.low += filter * (.5f * (x.left + x.right) - e.low);
                x = {e.low * (1-pan), e.low * (1+pan)};
            }
            frame.left += gain * x.left;
            frame.right += gain * x.right;
        }
    }
    // Approximate the different paths to the walls and ceiling. Reflections
    // arrive after 5–14 ms inside the ship and 32–84 ms in the warehouse.
    const bool hall = scene.room == Room::Warehouse;
    const float wet = hall ? .23f : local ? .10f : 0;
    for (auto &frame : output) {
        float left = tap(*m, hall ? 1559 : 239) + .66f*tap(*m, hall ? 3581 : 563);
        float right = tap(*m, hall ? 2047 : 313) + .66f*tap(*m, hall ? 4021 : 661);
        float reflected = (hall ? .18f : .09f) * (left + right);
        m->damped += .32f * (.5f*(frame.left+frame.right) + reflected - m->damped);
        if (!local || std::abs(m->damped) < 1e-12f) m->damped = 0;
        m->reflections[m->write] = m->damped;
        m->write = (m->write+1) % m->reflections.size();
        frame.left += wet * left;
        frame.right += wet * right;
        // Short, bounded fade to digital silence for pause and vacuum.
        m->volume += std::clamp(scene.volume - m->volume, -.001f, .001f);
        frame.left = std::tanh(frame.left * m->volume);
        frame.right = std::tanh(frame.right * m->volume);
    }
}
