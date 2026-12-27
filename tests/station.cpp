#include "prepare.hpp"
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"Station line %d: %s\n",__LINE__,#x); std::exit(1); } } while (false)

static State press(State s) {
    Controls c{};
    c.clicks.set(size_t(Switch::Dock));
    return update(s, c);
}
static void fly(State *s, int ticks, Controls c = {}) {
    while (ticks--) *s = update(*s,c);
}

static void oppositeBerth() {
    // Rotate a free approach half a turn about the orbit normal. This also
    // exercises the short rotation across a quaternion sign change.
    auto s = orbitalStart(180000);
    auto half = turn(vec_scale(right, (180*rad)));
    s.position = rotate(half, s.position);
    s.velocity = rotate(half, s.velocity);
    s.attitude = compose(half, s.attitude);
    CHECK(prepare(s).station.number == 2);
    s = press(s);
    fly(&s, 70, {.thrustAxes={0,0,1}});
    fly(&s, 4800);
    CHECK(s.collar.mode == Capture::Locked);
    const double period = 360*rad/length(stationAt(s.tick, 2).spin);
    auto start = s.position;
    // A full revolution at the real simulation step, including the far side.
    fly(&s, int(std::round(period/dt)));
    CHECK(length(vec_sub(s.position, start)) < length(s.velocity)*dt);
    auto v = prepare(s).station;
    CHECK(v.number == 2 && v.clamp == 1 && length(v.relative.point)<1e-7);
    CHECK(length(v.relative.velocity) < 1e-7 && length(v.relative.spin) < 1e-7);
    s = press(s);
    fly(&s, strokeTicks+120);
    v = prepare(s).station;
    CHECK(v.number == 2 && v.mode == Capture::Free && v.gap > .3 && v.clamp == 0);
}

int main() {
    oppositeBerth();
    auto a = stationAt(0,1), b = stationAt(0,2);
    CHECK(length(vec_add(a.position, b.position)) < 1e-7);
    CHECK(std::abs(dot(a.position,a.velocity)) < 1e-6);
    CHECK(length(vec_sub(gravity(a.position,moon), cross(a.spin,a.velocity))) < 1e-9);
    CHECK(nearestStation(0,b.position).number == 2);
    auto s = orbitalStart();
    auto display = prepare(s).station;
    CHECK(display.display && display.number == 1 && std::abs(display.gap-16)<1e-7);
    CHECK(length(display.relative.velocity)<1e-8 && length(display.relative.spin)<1e-8);
    CHECK(!prepare(dispatch()).station.number && !prepare(State{}).station.number);
    auto pivot = s;
    pivot.rate = vec_add(pivot.rate, vec_scale(up, .1));
    auto turning = prepare(pivot).station.relative;
    CHECK(std::abs(turning.velocity.x - .1*tailArm) < 1e-8);
    CHECK(length(turning.spin) > captureSpin);
    auto coast = s;
    fly(&coast,120);
    s = press(s);
    fly(&s,119);
    CHECK(s.position == coast.position && s.velocity == coast.velocity);
    CHECK(s.collar.mode == Capture::Armed);
    CHECK(press(s).collar.mode == Capture::Free);
    fly(&s,70,{.thrustAxes={0,0,1}});
    auto closing = prepare(s).station;
    CHECK(closing.relative.velocity.z > .54 && closing.brake > .7 && closing.brake < 1.);
    for (int i=0;i<4800 && s.collar.mode == Capture::Armed;++i) s = update(s,{});
    auto caught = prepare(s).station;
    std::printf("Station %d: gap %.3f, offset %.3f %.3f, speed %.3f\n", caught.number,caught.gap,
        caught.relative.point.x,caught.relative.point.y,caught.relative.velocity.z);
    CHECK(s.collar.mode == Capture::Drawing && std::abs(caught.gap)<.01);
    CHECK(caught.clamp==0 && caught.carriage.x==0);
    const auto fuel = s.fuelKg;
    fly(&s,strokeTicks/2,{.thrustAxes=forward,.wheel=1});
    CHECK(s.fuelKg == fuel && !s.output.main && s.throttle == 1);
    CHECK(prepare(s).hud.engines.mode == "INHIBIT");
    CHECK(prepare(s).station.relative.point.z > -slide);
    auto abort = press(s);
    fly(&abort,strokeTicks);
    CHECK(abort.collar.mode == Capture::Free && prepare(abort).station.relative.velocity.z < -.3);
    fly(&s,strokeTicks/2);
    CHECK(s.collar.mode == Capture::Locked);
    fly(&s,1200);
    auto locked = prepare(s).station;
    CHECK(length(locked.relative.point)<1e-7 && length(locked.relative.velocity)<1e-7);
    CHECK(length(locked.relative.angle)<1e-7 && length(locked.relative.spin)<1e-7);
    CHECK(length(s.velocity)>450 && length(s.velocity)<480);
    auto aft = s;
    aft.orbit = {-138*rad, 0};
    CHECK(prepare(aft, View::Chase).station.eye.z < -slide);
    s = press(s);
    CHECK(s.collar.mode == Capture::Releasing);
    fly(&s,strokeTicks);
    CHECK(s.collar.mode == Capture::Free);
    CHECK(prepare(s).station.relative.velocity.z < -.31);
    CHECK(length(s.velocity)>450 && s.fuelKg==fuel);

    for (int miss=0;miss<7;++miss) {
        auto m = orbitalStart();
        m.position.z += 15.96;
        m.velocity.z += .55;
        if (miss != 0) m = press(m);
        if (miss == 1) m.ship.type.port.width += 1;
        if (miss == 2) m.position.x += 1;
        if (miss == 3) m.attitude = turn(vec_scale(forward, (9*rad)));
        if (miss == 4) m.velocity.z += 1;
        if (miss == 5) m.velocity.x += .5;
        if (miss == 6) m.rate.z += 3*rad;
        fly(&m,40);
        if (miss < 4) CHECK(!attached(m.collar.mode) && prepare(m).station.relative.velocity.z < 0);
        else CHECK(m.phase == Phase::Crashed);
        auto reset = update(m,{.reset=true});
        CHECK(reset.job == Job::Orbit && prepare(reset).station.display && reset.phase == Phase::Flying);
    }
    auto hit = orbitalStart();
    hit.position = vec_add(a.position, Vec{23,0,7});
    hit.velocity = vec_add(a.velocity, Vec{0,0,1600});
    CHECK(update(hit,{}).phase == Phase::Crashed);
}
