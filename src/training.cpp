#include "training.hpp"
#include "station.hpp"
#include "transfer.hpp"
#include <algorithm>

bool Training::operator==(const Training &b) const {
    return session == b.session && paused == b.paused && lesson == b.lesson && passed == b.passed &&
           elapsed == b.elapsed && held == b.held && resultTicks == b.resultTicks &&
           yaw == b.yaw && initialSpeed == b.initialSpeed &&
           reached == b.reached && backedIn == b.backedIn && result == b.result &&
           (machine == b.machine || (machine && b.machine && *machine == *b.machine));
}

static State exercise(Lesson lesson) {
    if (lesson == Lesson::Forks) return opening();
    if (lesson == Lesson::Dock) return orbitalStart();
    if (lesson == Lesson::Burn) {
        auto s = transferStart();
        s.throttle = s.actualThrottle = .5;
        return s;
    }
    bool home = lesson == Lesson::Land;
    auto s = home ? State{} : dispatch();
    s.computer = {};
    s.attitude = {};
    if (lesson == Lesson::Taxi) {
        s.position = vec_scale(unit(vec_add(s.position, taxiStart)), (moon.radius + eyeHeight));
        s.cockpit.steering = Steering::Taxi;
        s.ground.parking = true;
        s.ground.engines = false;
        s.phone.licence.ship = ShipRating::T;
    } else if (lesson == Lesson::Turn) {
        s.throttle = s.actualThrottle = .15;
    } else {
        s.phase = Phase::Flying;
        s.position = vec_add(s.position, vec_scale(up, (home ? 40 : 10)));
        s.velocity = vec_scale(up, (home ? -5 : 0));
        s.throttle = s.actualThrottle = s.output.lift =
            levelLift(s.ship.massKg, s.body.surfaceG, s.ship.type.liftN);
    }
    return s;
}

static void start(Training *t, Lesson lesson) {
    *t = {.session = Session::Ready, .lesson = lesson, .passed = t->passed,
         .machine = std::make_shared<const State>(exercise(lesson))};
    if (lesson == Lesson::Burn) t->initialSpeed = length(inertialMotion(*t->machine).velocity);
}

static void pass(Training *t, Licence *card) {
    t->session = Session::Passed;
    t->passed.set(size_t(t->lesson));
    const auto &course = courses[size_t(t->lesson)];
    for (size_t i=0; i<courses.size(); ++i)
        if (courses[i].awards == course.awards && !t->passed[i]) {
            t->result = "MODULE CLEAR";
            return;
        }
    if (t->lesson == Lesson::Forks) card->forklift = true;
    else card->ship = std::max(card->ship, course.awards);
    if (course.awards >= ShipRating::C) card->flightRevoked = false;
    t->result = t->lesson == Lesson::Forks ? "CLASS F VALID" :
               course.awards == ShipRating::T ? "CLASS T VALID" :
               course.awards == ShipRating::C ? "CLASS C VALID" :
               course.awards == ShipRating::B ? "CLASS B VALID" : "CLASS A VALID";
}

static double distanceFromPad(const State &s) { return std::hypot(s.position.x,s.position.z); }
static double burn(const Training &t) { return t.initialSpeed - length(inertialMotion(*t.machine).velocity); }

static double taxiHeading(const State &m) {
    auto nose = rotate(m.attitude, forward);
    return std::atan2(nose.x,-nose.z)/rad;
}

static bool inBayBox(const State &m) {
    return std::abs(m.position.x-taxiBay.x) <= 1 && std::abs(m.position.z-taxiBay.z) <= 1 &&
           std::abs(taxiHeading(m)) <= 6;
}

static void fail(Training *t, std::string_view why) {
    t->session = Session::Failed;
    t->result = why;
}

static bool hit(const Controls &c, Switch key) { return c.clicks[size_t(key)]; }

void train(State *s, const Controls &c) {
    auto &t = s->training;
    if (hit(c, Switch::SchoolExit) || hit(c, Switch::SchoolMenu)) {
        t = {.session = hit(c, Switch::SchoolExit) ? Session::Off : Session::Menu, .passed = t.passed};
        return;
    }
    if (hit(c, Switch::SchoolPause)) {
        // Escape releases the mouse. Return the spring-loaded stick without
        // advancing the vehicle or cancelling its angular velocity.
        if (!t.paused && inExercise(t.session) && (t.machine->stickX || t.machine->stickY)) {
            auto m = std::make_shared<State>(*t.machine);
            m->stickX = m->stickY = 0;
            t.machine = m;
        }
        t.paused = !t.paused;
        return;
    }
    if (hit(c, Switch::SchoolRetry) && t.machine) return start(&t,t.lesson);
    if (t.paused) return;
    auto &card = s->phone.licence;
    if (t.session == Session::Menu) {
        for (int i=0; i<int(courses.size()); ++i)
            if (hit(c, Switch(int(Switch::SchoolForks)+i)) && unlocked(Lesson(i),card)) {
                start(&t,Lesson(i));
                return;
            }
        return;
    }
    if (!t.machine) return;
    if (!inExercise(t.session)) {
        t.resultTicks = std::min(120,t.resultTicks+1);
        return;
    }

    // The virtual operator stays seated with a training licence in the dock.
    // The desktop owns restarts. All vehicle controls use the normal update.
    Controls input = c;
    input.seat = input.reset = input.restart = input.serviceBay = false;
    input.phone = PhoneAction::None;
    if (t.session == Session::Ready && c.thrustAxes == Vec{} && c.rotation == Vec{} &&
        !c.mouseX && !c.mouseY && !c.wheel && !c.toggleReverser && !c.clicks.any() &&
        c.heldButton == Switch::None && !c.tintDelta && !c.wiperSteps && c.taps.empty() && !c.swapMode) {
        // Let the student find the overhead panel before starting the clock.
        if (c.pilotView || c.panX || c.panY || c.zoomWheel || c.recenterView ||
            t.machine->cabLook.returning.ticks || t.machine->orbit.returning.ticks) {
            auto m = std::make_shared<State>(*t.machine);
            updateLook(&*m, input);
            t.machine = m;
        }
        return;
    }
    t.session = Session::Running;
    ++t.elapsed;
    double previousZ = t.machine->position.z;
    Vec nose = rotate(t.machine->attitude, forward);
    t.machine = std::make_shared<const State>(update(*t.machine,input));
    auto &m = *t.machine;

    if (m.phase == Phase::Crashed) return fail(&t, "IMPACT");
    if (m.pilot.unconsciousTicks) return fail(&t, "BLACKOUT");
    if (t.lesson == Lesson::Forks) {
        const auto &lift = m.bay.lifts[size_t(Depot::Central)];
        const auto &p = m.bay.pallets[0];
        if (lift.tip.angle > 8*rad) return fail(&t, "TRUCK TIPPED");
        if (std::abs(lift.truck.position.x)>3 || std::abs(lift.truck.position.z-7)>6)
            return fail(&t, "LEFT THE AISLE");
        if (p.support == Support::Forks && p.position.y >= .12) t.reached = true;
        if (t.reached && p.support == Support::Floor && length(vec_sub(p.position, inbound))<.65 &&
            std::abs(lift.truck.speed)<.05) pass(&t,&card);
    } else if (t.lesson == Lesson::Taxi) {
        const auto p = m.position;
        const double speed = m.ground.gear.speed;
        if (std::abs(p.x)>23 || std::abs(p.z)>20) return fail(&t, "LEFT THE YARD");
        if (previousZ > taxiGate.z && p.z <= taxiGate.z && speed > 0 &&
            std::abs(p.x-taxiGate.x) <= taxiGateHalfWidth) t.reached = true;
        // The vehicle centre must cross the open end of the second bay in reverse.
        if (p.z < taxiBay.z-7 || std::abs(p.x-taxiBay.x)>7) t.backedIn = false;
        else if (t.reached && previousZ < taxiBay.z-7 && speed < 0) t.backedIn = true;
        if (t.backedIn && inBayBox(m) && !speed && m.ground.parking) pass(&t,&card);
    } else if (t.lesson == Lesson::Dock) {
        if (m.collar.mode == Capture::Locked) pass(&t,&card);
        else if (length(relativeMotion(m,stationAt(m.tick,1)).point)>48) fail(&t, "LOST CONTACT");
    } else if (t.lesson == Lesson::Burn) {
        if (m.output.main < -.01) t.reached = true;
        if (t.reached && std::abs(burn(t)-60) <= 3 && std::abs(m.output.main)<.01) ++t.held;
        else t.held = 0;
        if (t.held >= 120) pass(&t,&card);
        else if (std::abs(burn(t)) > 200) fail(&t, "MISSED WINDOW");
    } else {
        const double height = clearance(m.position,m.body);
        if (height>55 || distanceFromPad(m)>12) return fail(&t, "OUT OF RANGE");
        const bool centred = distanceFromPad(m)<3 && dot(rotate(m.attitude, up),up)>.98;
        if (t.lesson == Lesson::Hover) {
            if (centred && std::abs(height-10)<1 && length(m.velocity)<.5) ++t.held;
            else t.held = 0;
            if (t.held >= 1200) pass(&t,&card);
            else if (m.phase == Phase::Parked) fail(&t, "TOUCHED DOWN");
        } else if (t.lesson == Lesson::Turn) {
            if (!t.reached) {
                if (centred && std::abs(height-10)<2) {
                    Vec next = rotate(m.attitude, forward);
                    t.yaw += std::atan2(cross(nose,next).y,nose.x*next.x+nose.z*next.z);
                } else t.yaw = 0;
                t.reached = std::abs(t.yaw) >= 360*rad;
            }
            if (m.phase == Phase::Parked && t.reached && centred) pass(&t,&card);
        } else if (m.phase == Phase::Parked) {
            if (centred && m.impactSink <= 2) pass(&t,&card);
            else fail(&t, "HARD LANDING");
        }
    }
}

TrainingView trainingView(const Training &t) {
    TrainingView v{t.session, t.lesson, t.passed};
    v.paused = t.paused;
    if (!t.machine) return v;
    const auto &m = *t.machine;
    v.time = t.elapsed*dt;
    v.resultTime = t.resultTicks*dt;
    v.result = t.result;
    v.attitude = m.attitude;
    v.height = clearance(m.position,m.body);
    v.position = {m.position.x,v.height,m.position.z};
    // Contact stops the simulated ship. Freeze the final descent reading
    // so a pilot can compare the landing with the limit before retrying.
    bool contact = m.impactTick && m.tick == m.impactTick;
    v.speed = contact ? -m.impactSink : m.velocity.y;
    v.throttle = m.throttle;
    v.power = m.output.lift;
    v.spin = m.rate.y/rad;
    v.degrees = std::abs(t.yaw)/rad;
    switch (t.lesson) {
    case Lesson::Forks: {
        const auto &l = m.bay.lifts[size_t(Depot::Central)];
        auto &p = m.bay.pallets[0];
        v.position = l.truck.position;
        v.attitude = turn(vec_scale(up, -l.truck.heading));
        v.pallet = p.position;
        v.palletYaw = turn(vec_scale(up, -p.angle));
        v.carried = p.support == Support::Forks;
        v.height = l.lift;
        v.speed = l.truck.speed;
        v.gap = inbound.z - p.position.z;
        v.progress = t.reached ? .5 + .5 * std::clamp(1-std::abs(v.gap)/4.1,0.,1.) : v.carried ? .33 : 0;
        v.objective = !v.carried ? (loadStatus(m.bay,Depot::Central)==LoadStatus::Aligned ?
                      "E / LIFT THE CRATE" : "DRIVE INTO THE POCKETS") :
                      !t.reached ? "RAISE FORKS TO 30 CM" :
                      std::abs(v.gap)>.64 ? (v.gap>0?"REVERSE TO THE AMBER BAY":"PULL FORWARD TO THE BAY") :
                      std::abs(p.position.x)>.5 ? "CENTRE ON THE BAY" : "STOP AND LOWER TO FLOOR";
        v.hint = "W / S DRIVE   A / D STEER   SPACE BRAKE   E / Q RAISE / LOWER";
        break;
    }
    case Lesson::Taxi:
        v.parking = m.ground.parking;
        v.reached = t.reached;
        v.speed = m.ground.gear.speed;
        v.degrees = taxiHeading(m);
        v.gap = (t.reached ? taxiBay.z : taxiGate.z) - m.position.z;
        v.progress = t.backedIn ? .8 : t.reached ? .5 : 0;
        v.objective = t.session == Session::Passed ? "BAY 2 / PARK SET" :
                      t.session == Session::Failed ? "SELECT RETRY" :
                      t.backedIn && inBayBox(m) ? (v.speed ? "STOP WITH SPACE" : "SET PARK") :
                      v.parking ? "CLICK PARK TO RELEASE" :
                      !t.reached ? "CROSS THE AMBER LINE FORWARD" :
                      !t.backedIn ? "REVERSE INTO BAY 2" : "CENTRE IN BAY 2 AND STRAIGHTEN";
        v.hint = "2 OVERHEAD / PARK   1 FORWARD   WASD DRIVE   SPACE BRAKE   PARK WITHIN 1 M AND 6 DEG";
        break;
    case Lesson::Hover:
        v.objective = "HOLD 10 M FOR 10 SECONDS";
        v.hint = "HOLD SPACE AT TRIM   STAY WITHIN 1 M   CLIMB BELOW 0.5 M/S";
        v.progress = double(t.held)/1200;
        break;
    case Lesson::Turn:
        v.objective = t.reached ? "STOP SPIN AND LAND" : std::abs(v.height-10)<2 ? "TURN 360 DEG AT 8 TO 12 M" :
                      v.height>10 ? "DESCEND TO 10 M" : "CLIMB TO 10 M";
        v.hint = t.reached ? "COUNTER WITH Q / E   PULSE SPACE   TOUCH DOWN BELOW 3 M/S" :
                 v.height < 8 ? "HOLD SPACE TO CLIMB   RELEASE EARLY   PULSE TO LEVEL AT 10 M" :
                 "SPACE LIFT   TRIM 13%   Q / E YAW AND COUNTER   STAY AT 8 TO 12 M";
        v.progress = std::min(1.,v.degrees/360);
        break;
    case Lesson::Dock: {
        auto r = relativeMotion(m,stationAt(m.tick,1));
        v.position = r.point;
        v.attitude = turn(r.angle);
        v.gap = -r.point.z-slide;
        v.speed = contact ? m.impactSink : r.velocity.z;
        v.armed = m.collar.mode != Capture::Free;
        v.objective = !v.armed ? "ARM THE CAPTURE COLLAR" : attached(m.collar.mode) ? "CARRIAGE DRAWING IN" : "BACK IN BELOW 0.8 M/S";
        v.hint = "2 OVERHEAD / ORBIT   1 FORWARD   TAP S FOR 0.55 M/S   SHIFT + W TO BRAKE";
        v.progress = std::clamp(1-v.gap/16.,0.,1.);
        break;
    }
    case Lesson::Burn:
        v.position = {};
        v.speed = length(inertialMotion(m).velocity);
        v.gap = burn(t);
        v.reversing = m.reverser.reverseSelected;
        v.moving = m.reverser.ticksLeft;
        v.power = std::abs(m.output.main);
        v.objective = "SHED 60 M/S THEN COAST";
        v.hint = "X DEPLOY REVERSE   HOLD W TO BRAKE   RELEASE AT 60 +/- 3 M/S";
        v.progress = std::clamp(v.gap/60.,0.,1.);
        break;
    case Lesson::Land:
        v.objective = "LAND BELOW 2 M/S";
        v.hint = "HOLD SPACE   WHEEL ABOVE 80% TO BRAKE   TRIM BACK FOR TOUCHDOWN";
        v.progress = std::clamp(1-v.height/40.,0.,1.);
        break;
    case Lesson::Count: break;
    }
    return v;
}
