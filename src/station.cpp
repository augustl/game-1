#include "station.hpp"
#include <algorithm>

static Rotation inverse(Rotation r) { return {r.w, vec_scale(r.v, -1)}; }

Station stationAt(uint64_t tick, int number) {
    const double omega = std::sqrt(moon.surfaceG * moon.radius * moon.radius /
                                   (trackRadius * trackRadius * trackRadius));
    Rotation frame = turn(vec_scale(right, (-(number - 1) * 180 * rad - omega * (tick * dt))));
    Vec position = rotate(frame, vec_scale(up, trackRadius));
    Vec spin = vec_scale(right, -omega);
    return {number, frame, position, cross(spin, position), spin};
}

Station nearestStation(uint64_t tick, Vec position) {
    auto a = stationAt(tick, 1);
    return dot(a.position, position) >= 0 ? a : stationAt(tick, 2);
}

Relative relativeMotion(const State &s, const Station &station) {
    Rotation local = inverse(station.frame);
    Rotation q = compose(local, s.attitude);
    // Use the short rotation even as the quaternion changes sign.
    Vec v = q.w < 0 ? vec_scale(q.v, -1) : q.v;
    double sine = length(v);
    Vec angle = sine < 1e-10 ? vec_scale(v, 2) : vec_scale(v, (2 * std::atan2(sine, std::abs(q.w)) / sine));
    Vec offset = vec_add(vec_sub(s.position, station.position), rotate(s.attitude, stern));
    Vec velocity = vec_add(vec_sub(s.velocity, station.velocity), rotate(s.attitude, cross(s.rate, stern)));
    return {rotate(local, offset), rotate(local, vec_sub(velocity, cross(station.spin, offset))),
            angle, rotate(local, vec_sub(rotate(s.attitude, s.rate), station.spin))};
}

// Invert the same transform for the training start and the moving clamp.
// Releasing the ship retains both the orbital and the tangential velocity.
static void atPort(State *s, const Station &station, Relative r) {
    s->attitude = compose(station.frame, turn(r.angle));
    Vec spin = vec_add(station.spin, rotate(station.frame, r.spin));
    s->rate = rotate(inverse(s->attitude), spin);
    Vec arm = rotate(s->attitude, stern);
    Vec offset = rotate(station.frame, r.point);
    s->position = vec_sub(vec_add(station.position, offset), arm);
    s->velocity = vec_sub(vec_add(vec_add(station.velocity, cross(station.spin, offset)), rotate(station.frame, r.velocity)), cross(spin, arm));
}

State orbitalStart(uint64_t tick, const Shift &content) {
    State s = dispatch(content);
    s.job = Job::Orbit;
    s.phase = Phase::Flying;
    s.tick = tick;
    s.computer = {};
    s.phone = {.assignment = Assignment::DockTrial};
    s.ship.required = s.phone.licence.ship = ShipRating::B;
    s.fuelKg = cellCapacityKg;
    s.ship.massKg = s.ship.type.loadedWithoutFuelKg + s.fuelKg;
    s.load = 0;
    s.cockpit.gearUp = true;
    s.cockpit.retractionTicks = gearTravel;
    s.cockpit.nav = true;
    atPort(&s, stationAt(tick, 1), {{.72, .63, -slide - 16}, {}, {}, {}});
    return s;
}

static void stroke(State *s, Capture mode, Relative r) {
    s->collar = {mode, 0, r.point, r.velocity, r.angle, r.spin};
}

bool followCollar(State *s, bool press) {
    auto &c = s->collar;
    if (!attached(c.mode)) {
        if (press) c.mode = c.mode == Capture::Armed ? Capture::Free : Capture::Armed;
        return false;
    }
    if (press && c.mode != Capture::Releasing)
        stroke(s, Capture::Releasing, relativeMotion(*s, nearestStation(s->tick - 1, s->position)));
    const auto port = nearestStation(s->tick, s->position);
    if (c.mode == Capture::Locked) {
        atPort(s, port, {});
        return true;
    }
    const bool release = c.mode == Capture::Releasing;
    const double seconds = strokeTicks * dt;
    const double t = double(std::min(++c.elapsed, strokeTicks)) / strokeTicks;
    // Cubic Hermite motion preserves the measured approach speed at first contact.
    const double h = t*t*(3-2*t), dh = 6*t*(1-t)/seconds;
    const double u = t*(1-t)*(1-t)*seconds, du = (1-t)*(1-3*t);
    const double v = t*t*(t-1)*seconds, dv = t*(3*t-2);
    Vec end = release ? Vec{0,0,-slide} : Vec{};
    Vec kick = release ? vec_scale(forward, .32) : Vec{};
    Vec point = vec_add(vec_add(vec_add(c.point, vec_scale(vec_sub(end, c.point), h)), vec_scale(c.velocity, u)), vec_scale(kick, v));
    Vec velocity = vec_add(vec_add(vec_scale(vec_sub(end, c.point), dh), vec_scale(c.velocity, du)), vec_scale(kick, dv));
    atPort(s, port, {point, velocity, vec_add(vec_scale(c.angle, (1-h)), vec_scale(c.spin, u)), vec_sub(vec_scale(c.spin, du), vec_scale(c.angle, dh))});
    if (c.elapsed >= strokeTicks) c = {release ? Capture::Free : Capture::Locked};
    return true;
}

static bool sweep(Vec a, Vec b, Vec centre, Vec half) {
    double enter = 0, exit = 1;
    Vec d = vec_sub(b, a), p = vec_sub(a, centre);
    struct Axis { double x, dx, extent; };
    for (auto [x, dx, extent] : {Axis{p.x,d.x,half.x}, Axis{p.y,d.y,half.y}, Axis{p.z,d.z,half.z}}) {
        if (std::abs(dx) < 1e-10) {
            if (!(std::abs(x) <= extent)) return false;
            continue;
        }
        double lo = (-extent - x) / dx, hi = (extent - x) / dx;
        enter = std::max(enter, std::min(lo, hi));
        exit = std::min(exit, std::max(lo, hi));
        if (enter > exit) return false;
    }
    return true;
}

void stationContact(State *s, Vec previous, Rotation attitude) {
    double reach = 60 + length(vec_sub(s->position, previous));
    if (std::abs(length(s->position) - trackRadius) > reach) return;
    auto port = nearestStation(s->tick, s->position);
    if (length(vec_sub(s->position, port.position)) > reach) return;
    auto old = stationAt(s->tick - 1, port.number);
    auto local = inverse(port.frame), before = inverse(old.frame);
    Vec a = rotate(before, vec_sub(previous, old.position)), b = rotate(local, vec_sub(s->position, port.position));
    Relative r = relativeMotion(*s, port);
    Vec start = vec_add(a, rotate(before, rotate(attitude, stern)));
    bool hit = false;
    // The spring shoes take a gentle unlatched bump. No force acts across a gap.
    if (start.z <= -slide && r.point.z >= -slide && r.velocity.z > 0 &&
        std::abs(r.point.x) < 3.6 && std::abs(r.point.y) < 3.) {
        bool gentle = r.velocity.z <= captureSpeed &&
                      std::hypot(r.velocity.x, r.velocity.y) <= crossSpeed && length(r.spin) <= captureSpin;
        if (gentle && s->collar.mode == Capture::Armed && s->ship.type.port == freightPort &&
            std::hypot(r.point.x,r.point.y) <= captureRadius && length(r.angle) <= captureAngle) {
            stroke(s, Capture::Drawing, r);
            return;
        }
        if (gentle) {
            r.point.z = -slide;
            r.velocity.z *= -.35;
            atPort(s, port, r);
            return;
        }
        hit = true;
    }
    // Sweep overlapping hull volumes and both outboard nacelles through the
    // port frame. The retracting collar is clear of the fixed modules.
    for (Vec probe : {Vec{}, vec_scale(forward, 3), vec_scale(stern, .56), vec_scale(right, 4.45), vec_scale(right, -4.45)}) {
        Vec from = vec_add(a, rotate(before, rotate(attitude, probe)));
        Vec to = vec_add(b, rotate(local, rotate(s->attitude, probe)));
        constexpr Vec radius{1.65,1.65,1.65};
        for (auto section : yard)
            hit |= sweep(from, to, section.centre, vec_add(section.half, radius));
        hit |= sweep(from, to, {0,0,2.5}, vec_add(Vec{3.5,2.8,2.5}, radius));
    }
    if (!hit) return;
    s->impactSink = r.velocity.z;
    s->primaryThrustRequested = false;
    s->impactDrift = std::hypot(r.velocity.x, r.velocity.y);
    s->impactTilt = length(r.angle);
    s->impactTick = s->tick;
    s->phase = Phase::Crashed;
    s->output = {};
    s->collar = {};
    s->phone.held = false;
    s->pilot = {};
    s->cabLook = s->orbit = {};
    s->rate = s->velocity = {};
}
