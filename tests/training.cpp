#include "simulation.hpp"
#include <cstdlib>
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"Training line %d: %s\n",__LINE__,#x); std::exit(1); } } while (false)

static void click(State &s, Switch key) {
    Controls c;
    c.clicks.set(size_t(key));
    s = update(s,c);
}

static void run(State &s, int ticks, Controls c = {}) {
    while (ticks-- > 0) s = update(s,c);
}

static State desk() {
    auto s = quarters();
    s.cabLook = {180*rad,.2};
    s.phone.licence = {FlightRating::None,false};
    CHECK(pointerHit(prepare(s),0,0).control == Switch::HomePC);
    click(s,Switch::HomePC);
    CHECK(s.training.session == Session::Menu);
    return s;
}

static void isolation() {
    auto s = desk();
    auto before = s;
    CHECK(pointerHit(prepare(s),460,260).control == Switch::SchoolExit);
    CHECK(pointerHit(prepare(s),-340,-100).control == Switch::SchoolHover);
    CHECK(pointerHit(prepare(s),-340,62).control == Switch::None);
    click(s,Switch::SchoolDock);
    CHECK(!s.training.machine);
    click(s,Switch::SchoolHover);
    run(s,5,{.reset=true,.restart=true,.serviceBay=true,.phone=PhoneAction::Toggle,.seat=true});
    CHECK(s.training.session == Session::Ready && !s.phone.held);
    run(s,600,{forward});
    CHECK(s.training.session == Session::Failed);
    click(s,Switch::SchoolRetry);
    CHECK(s.training.elapsed == 0 && s.training.session == Session::Ready);
    run(s,1199,{up});
    CHECK(!s.training.passed[1]);
    run(s,1,{up});
    CHECK(s.training.passed[1] && s.phone.licence.flight == FlightRating::None);
    click(s,Switch::SchoolExit);
    CHECK(s.training.session == Session::Off && !s.training.machine);
    CHECK(before.phone == s.phone && before.ground == s.ground && s.bay == before.bay);
    CHECK(s.district.tramTick != before.district.tramTick);
    click(s,Switch::HomePC);
    CHECK(s.training.passed[1]);
}

static void truck() {
    auto s = desk();
    click(s,Switch::SchoolForks);
    run(s,400,{forward});
    run(s,70,{.rotation=up*-1});
    CHECK(s.training.reached && s.training.machine->bay.pallets[0].support == Support::Forks);
    while (trainingView(s.training).gap > 1.05 && s.training.elapsed < 1200) run(s,1,{forward*-1});
    run(s,200,{up});
    run(s,120,{.rotation=up});
    CHECK(s.training.session == Session::Passed && s.phone.licence.forklift);
    CHECK(s.phone.licence.flight == FlightRating::None);
}

static void flights() {
    // Recover from the opening dispatch crash. Take the walk to Flat 3C
    // as given here. The concourse test covers that route separately.
    auto s = dispatch();
    s.phase = Phase::Crashed;
    s.training.passed.set();
    s = update(s,{.reset=true});
    CHECK(s.training.passed.count()==1 && s.phone.licence.flight==FlightRating::None);
    CHECK(liftEnabled(s));
    s.ground.place = Place::Foot;
    s.ground.feet = quarters().ground.feet;
    click(s,Switch::HomePC);
    click(s,Switch::SchoolHover);
    run(s,1200,{up});
    click(s,Switch::SchoolMenu);
    click(s,Switch::SchoolTurn);
    for (int i=0; i<9000 && s.training.session!=Session::Passed; ++i) {
        auto v = trainingView(s.training);
        double goal = s.training.reached ? -1.3 : std::clamp((10-v.height)*.65,-1.3,1.3);
        Controls c{.thrustAxes = v.speed < goal ? up : Vec{}};
        if (v.height<8 && !s.training.reached) c.thrustAxes=up;
        if (v.height>8 && !s.training.reached && v.spin<28) c.rotation=up;
        if (s.training.reached && v.spin>.05) c.rotation=up*-1;
        run(s,1,c);
    }
    CHECK(s.training.session==Session::Passed && s.phone.licence.flight==FlightRating::C);
    click(s,Switch::SchoolExit);
    auto ship = s;
    ship.ground.place = Place::Pilot;
    CHECK(shipEnabled(ship) && prepare(ship).phoneDocked);
    click(s,Switch::HomePC);
    click(s,Switch::SchoolDock);
    click(s,Switch::SchoolArm);
    run(s,70,{forward*-1});
    run(s,4800);
    CHECK(s.training.session==Session::Passed && s.phone.licence.flight==FlightRating::B);
    click(s,Switch::SchoolMenu);
    click(s,Switch::SchoolBurn);
    run(s,1,{.toggleReverser=true});
    run(s,130);
    while (trainingView(s.training).gap < 60 && s.training.elapsed < 2000) run(s,1,{forward});
    run(s,240);
    CHECK(s.training.session==Session::Passed && s.phone.licence.flight==FlightRating::B);
    click(s,Switch::SchoolMenu);
    click(s,Switch::SchoolLand);
    for (int i=0; i<4800 && s.training.session!=Session::Passed; ++i) {
        auto v = trainingView(s.training);
        double setting = v.speed < -1.6 ? .9 : v.speed > -.8 ? .7 : .8;
        run(s,1,{.thrustAxes=up,.wheel=std::round((setting-v.throttle)*20)});
    }
    CHECK(s.training.session==Session::Passed && s.phone.licence.flight==FlightRating::A);
    click(s,Switch::SchoolExit);
    s = update(s,{.reset=true});
    CHECK(s.phone.licence.flight==FlightRating::A && s.training.passed.all());
}

static void speaker() {
    Samples clips;
    warehouseSamples(clips);
    auto s = desk();
    click(s,Switch::SchoolHover);
    auto running = update(s,{up});
    auto audio = prepareAudio(running,prepare(running));
    CHECK(audio.loops[size_t(Sound::PcMotor)].gain>0 && !audio.loops[size_t(Sound::Lift)].gain);
    for (Sound sound : {Sound::PcKey,Sound::PcMotor,Sound::PcPass,Sound::PcClank,Sound::PcCrash}) {
        const auto &clip = clips[size_t(sound)];
        double energy = 0;
        for (auto frame : clip) {
            CHECK(std::isfinite(frame.left) && std::abs(frame.left)<=1 && frame.left==frame.right);
            energy += frame.left*frame.left;
        }
        CHECK(energy>1);
    }
    auto crash = s;
    run(crash,600,{up*-1});
    CHECK(crash.training.session==Session::Failed && crash.training.result=="IMPACT");
    CHECK(prepare(crash).school.speed < -safeSink);
    auto boom = soundCues(running,crash,{});
    CHECK(boom.flags[size_t(Cue::PcCrash)] && !boom.flags[size_t(Cue::Impact)]);
    CHECK(length(boom.sources[size_t(Cue::PcCrash)]-homeScreen)<.3);
    CHECK(soundCues(crash,update(crash,{}),{}).flags.none());
    run(s,1200,{up});
    CHECK(soundCues(running,s,{}).flags[size_t(Cue::PcPass)]);
}

int main() {
    speaker();
    isolation();
    truck();
    flights();
}
