#include "simulation.hpp"
#include <cstdlib>
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"Training line %d: %s\n",__LINE__,#x); std::exit(1); } } while (false)

static void click(State *s, Switch key) {
    Controls c{};
    c.clicks.set(size_t(key));
    *s = update(*s,c);
}

static void run(State *s, int ticks, Controls c = {}) {
    while (ticks-- > 0) *s = update(*s,c);
}

static State desk() {
    auto s = quarters();
    s.cabLook = {180*rad,.2};
    s.phone.licence = {ShipRating::None,false};
    CHECK(pointerHit(prepare(s),0,0).control == Switch::TrainingPC);
    click(&s,Switch::TrainingPC);
    CHECK(s.training.session == Session::Menu);
    return s;
}

static void isolation() {
    auto s = desk();
    auto before = s;
    CHECK(pointerHit(prepare(s),460,260).control == Switch::SchoolExit);
    CHECK(pointerHit(prepare(s),-340,-100).control == Switch::SchoolTaxi);
    CHECK(pointerHit(prepare(s),-340,-32).control == Switch::SchoolHover);
    CHECK(pointerHit(prepare(s),-340,95).control == Switch::None); // B1 needs C
    click(&s,Switch::SchoolDock);
    CHECK(s.training.worlds.empty());
    click(&s,Switch::SchoolHover);
    run(&s,5,{.reset=true,.restart=true,.serviceBay=true,.phone=PhoneAction::Toggle,.seat=true});
    CHECK(s.training.session == Session::Ready && !s.phone.held);
    run(&s,600,{forward});
    CHECK(s.training.session == Session::Failed);
    click(&s,Switch::SchoolRetry);
    CHECK(s.training.elapsed == 0 && s.training.session == Session::Ready);
    run(&s,1199,{up});
    CHECK(!s.training.passed[size_t(Lesson::Hover)]);
    run(&s,1,{up});
    CHECK(s.training.passed[size_t(Lesson::Hover)] && s.phone.licence.ship == ShipRating::None);
    click(&s,Switch::SchoolExit);
    CHECK(s.training.session == Session::Off && s.training.worlds.empty());
    CHECK(before.phone == s.phone && before.ground == s.ground && s.bay == before.bay);
    CHECK(s.district.tramTick != before.district.tramTick);
    click(&s,Switch::TrainingPC);
    CHECK(s.training.passed[size_t(Lesson::Hover)]);
}

static void cabControls() {
    auto s = desk();
    auto outside = s;
    click(&s,Switch::SchoolTaxi);
    auto car = s.training.worlds.front();
    s = update(s,{.pilotView=PilotView::Overhead});
    CHECK(!s.training.elapsed && s.training.worlds.front().tick==car.tick);
    auto view = prepare(s);
    Vec point = vec_add(vec_add(overheadCentre, vec_scale(right, ((overheadX(1)-480)*overheadScale))), vec_scale(unit({0,-1,1}), .030));
    double k = focalLength*cockpitScale*view.zoom/dot(point,view.viewForward);
    CHECK(pointerHit(view,k*dot(point,view.viewRight),-k*dot(point,view.viewUp)).control == Switch::Parking);
    click(&s,Switch::Parking);
    CHECK(!s.training.worlds.front().ground.parking);
    CHECK(s.ground==outside.ground && s.phone==outside.phone);
    auto saved = s.training.worlds.front();
    click(&s,Switch::SchoolPause);
    CHECK(schoolDesktop(prepare(s).school));
    run(&s,300,{forward});
    CHECK(s.training.worlds.front()==saved && s.training.elapsed==1);
    CHECK(s.district.tramTick!=outside.district.tramTick);
    CHECK(pointerHit(prepare(s),0,-32).control==Switch::SchoolPause);
    click(&s,Switch::SchoolPause);
    CHECK(s.training.worlds.front()==saved && liveExercise(prepare(s).school));
    for (Controls input : {Controls{.mouseX=37,.mouseY=55,.wheel=1},
                           Controls{.look=true,.panX=71,.panY=35,.zoomWheel=2},
                           Controls{.heldButton=Switch::LeftPedal,.tintDelta=.2},
                           Controls{.pilotView=PilotView::Computer}}) {
        auto reference = update(s.training.worlds.front(),input);
        s = update(s,input);
        CHECK(s.training.worlds.front()==reference);
        CHECK(prepare(s).viewForward==prepare(reference).viewForward);
    }
    CHECK(prepare(s,View::Chase).camera==View::Chase);
    s = update(s,{.mouseX=35});
    CHECK(s.training.worlds.front().stickX);
    const auto running = s;
    CHECK(running == s);
    click(&s,Switch::SchoolPause);
    CHECK(!s.training.worlds.front().stickX);
    CHECK(running.training.worlds.front().stickX);
    CHECK(running.training.worlds.front().training.worlds.empty());
    click(&s,Switch::SchoolExit);
    CHECK(s.training.worlds.empty() && s.training.session==Session::Off);
    CHECK(s.cabLook==outside.cabLook && s.ground==outside.ground && s.phone==outside.phone);
}

static void truck() {
    auto s = desk();
    click(&s,Switch::SchoolForks);
    auto view = prepare(s);
    CHECK(liveExercise(view.school) && view.liftCameras && view.ground.place==Place::Forklift);
    run(&s,400,{forward});
    run(&s,70,{.rotation=vec_scale(up, -1)});
    CHECK(s.training.reached && s.training.worlds.front().bay.pallets[0].support == Support::Forks);
    while (trainingView(s.training).gap > 1.05 && s.training.elapsed < 1200) run(&s,1,{vec_scale(forward, -1)});
    run(&s,200,{up});
    run(&s,120,{.rotation=up});
    CHECK(s.training.session == Session::Passed && s.phone.licence.forklift);
    CHECK(s.phone.licence.ship == ShipRating::None);
}

static void groundHandling() {
    auto s = desk();
    click(&s,Switch::SchoolTaxi);
    CHECK(liveExercise(prepare(s).school) && prepare(s).ground.place == Place::Pilot);
    CHECK(s.training.worlds.front().ground.parking);
    run(&s,120,{forward});
    CHECK(!s.training.worlds.front().ground.gear.speed);
    click(&s,Switch::Parking);
    run(&s,1600,{forward}); // Straight ahead misses the gate.
    CHECK(s.training.session==Session::Failed && !s.training.reached);
    CHECK(s.phone.licence.ship==ShipRating::None);
    click(&s,Switch::SchoolRetry);
    click(&s,Switch::Parking);

    // Steer towards the gate, then reverse down the centre of the bay.
    // Drive the virtual stick and brakes through the same inputs as a player.
    for (int i=0; i<4500; ++i) {
        auto v = trainingView(s.training);
        if (v.reached && v.gap<.5) break;
        double heading = v.reached ? std::clamp((v.position.x-taxiBay.x)*7.,-24.,24.) :
            std::atan2(taxiGate.x-v.position.x,std::max(4.,v.position.z-taxiGate.z))/rad;
        double steer = std::clamp((heading-v.degrees)*.05,-1.,1.)*(v.reached?-1:1);
        double speed = v.reached ? -std::clamp(v.gap*.65,0.,2.4) : 2.4;
        run(&s,1,{vec_add(vec_scale(forward, std::clamp((speed-v.speed)*2.,-1.,1.)), vec_scale(right, steer))});
    }
    run(&s,180,{up});
    CHECK(s.training.backedIn && !s.training.worlds.front().ground.gear.speed);
    CHECK(s.training.session==Session::Running && s.phone.licence.ship==ShipRating::None);
    click(&s,Switch::Parking);
    CHECK(s.training.session==Session::Passed && s.phone.licence.ship==ShipRating::T);
    CHECK(!s.phone.licence.forklift && !s.phone.licence.flightRevoked);
    CHECK(!unlocked(Lesson::Dock,s.phone.licence));
    click(&s,Switch::SchoolExit);
    CHECK(s.phone.licence.ship==ShipRating::T && s.training.passed[size_t(Lesson::Taxi)]);
}

static void flights() {
    // Recover at the depot terminal without leaving the freight world.
    auto s = dispatch();
    s.phase = Phase::Crashed;
    s.training.passed.set();
    s = update(s,{.reset=true});
    CHECK(s.training.passed.count()==2 && s.phone.licence.ship==ShipRating::T);
    CHECK(liftEnabled(s));
    s = update(s,{.seat=true});
    run(&s,seatTicks);
    run(&s,535,{vec_scale(forward, -1)});
    run(&s,74,{right});
    s.cabLook = {180*rad,.09};
    CHECK(pointerHit(prepare(s),0,0).control == Switch::TrainingPC);
    auto before = s;
    click(&s,Switch::TrainingPC);
    CHECK(s.training.session == Session::Menu && !s.district.active);
    CHECK(prepare(s).showWarehouse && prepare(s).berthEye == vec_add(warehouseScreen, vec_scale(forward, .5)));
    CHECK(length(vec_sub(soundCues(before,s,{}).sources[size_t(Cue::PcKey)], warehouseScreen)) < .3);
    click(&s,Switch::SchoolHover);
    run(&s,1200,{up});
    click(&s,Switch::SchoolMenu);
    click(&s,Switch::SchoolTurn);
    for (int i=0; i<9000 && s.training.session!=Session::Passed; ++i) {
        auto v = trainingView(s.training);
        double goal = s.training.reached ? -1.3 : std::clamp((10-v.height)*.65,-1.3,1.3);
        Controls c{.thrustAxes = v.speed < goal ? up : Vec{}};
        if (v.height<8 && !s.training.reached) c.thrustAxes=up;
        if (v.height>8 && !s.training.reached && v.spin<28) c.rotation=up;
        if (s.training.reached && v.spin>.05) c.rotation=vec_scale(up, -1);
        run(&s,1,c);
    }
    CHECK(s.training.session==Session::Passed && s.phone.licence.ship==ShipRating::C);
    click(&s,Switch::SchoolExit);
    CHECK(s.ground == before.ground && s.bay == before.bay && !s.district.tramTick);
    CHECK(s.phone.order == before.phone.order);
    auto ship = s;
    ship.ground.place = Place::Pilot;
    CHECK(dockHasRating(ship,ship.ship.required) && prepare(ship).phoneDocked);
    CHECK(!ship.phone.licence.flightRevoked);
    click(&s,Switch::TrainingPC);
    click(&s,Switch::SchoolDock);
    click(&s,Switch::Dock);
    run(&s,70,{vec_scale(forward, -1)});
    run(&s,4800);
    CHECK(s.training.session==Session::Passed && s.phone.licence.ship==ShipRating::B);
    click(&s,Switch::SchoolMenu);
    click(&s,Switch::SchoolBurn);
    run(&s,1,{.toggleReverser=true});
    run(&s,130);
    while (trainingView(s.training).gap < 60 && s.training.elapsed < 2000) run(&s,1,{forward});
    run(&s,240);
    CHECK(s.training.session==Session::Passed && s.phone.licence.ship==ShipRating::B);
    click(&s,Switch::SchoolMenu);
    click(&s,Switch::SchoolLand);
    for (int i=0; i<4800 && s.training.session!=Session::Passed; ++i) {
        auto v = trainingView(s.training);
        double setting = v.speed < -1.6 ? .9 : v.speed > -.8 ? .7 : .8;
        run(&s,1,{.thrustAxes=up,.wheel=std::round((setting-v.throttle)*20)});
    }
    CHECK(s.training.session==Session::Passed && s.phone.licence.ship==ShipRating::A);
    click(&s,Switch::SchoolExit);
    s = update(s,{.reset=true});
    CHECK(s.phone.licence.ship==ShipRating::A && s.training.passed.all());
}

static void speaker() {
    Samples clips{};
    warehouseSamples(&clips);
    auto s = desk();
    click(&s,Switch::SchoolHover);
    auto running = update(s,{up});
    auto audio = prepareAudio(running,prepare(running));
    CHECK(audio.loops[size_t(Sound::PcJet)].gain>0 && !audio.loops[size_t(Sound::Lift)].gain);
    click(&running,Switch::SchoolPause);
    CHECK(!prepareAudio(running,prepare(running)).loops[size_t(Sound::PcJet)].gain);
    Controls tap{};
    tap.clicks.set(size_t(Switch::Head));
    CHECK(soundCues(running,update(running,tap),tap).flags.none());
    click(&running,Switch::SchoolPause);
    auto truck = desk();
    click(&truck,Switch::SchoolForks);
    run(&truck,120,{forward});
    auto electric = prepareAudio(truck,prepare(truck));
    CHECK(electric.loops[size_t(Sound::PcMotor)].gain>0 && !electric.loops[size_t(Sound::PcJet)].gain);
    for (Sound sound : {Sound::PcKey,Sound::PcMotor,Sound::PcJet,Sound::PcPass,Sound::PcClank,Sound::PcCrash}) {
        const auto &clip = clips[size_t(sound)];
        double energy = 0;
        for (auto frame : clip) {
            CHECK(std::isfinite(frame.left) && std::abs(frame.left)<=1 && frame.left==frame.right);
            energy += frame.left*frame.left;
        }
        CHECK(energy>1);
    }
    auto crash = s;
    run(&crash,600,{vec_scale(up, -1)});
    CHECK(crash.training.session==Session::Failed && crash.training.result=="IMPACT");
    CHECK(prepare(crash).school.speed < -safeSink);
    auto boom = soundCues(running,crash,{});
    CHECK(boom.flags[size_t(Cue::PcCrash)] && !boom.flags[size_t(Cue::Impact)]);
    CHECK(length(vec_sub(boom.sources[size_t(Cue::PcCrash)], homeScreen))<.3);
    CHECK(soundCues(crash,update(crash,{}),{}).flags.none());
    run(&s,1200,{up});
    CHECK(soundCues(running,s,{}).flags[size_t(Cue::PcPass)]);
}

int main() {
    cabControls();
    speaker();
    isolation();
    truck();
    groundHandling();
    flights();
}
