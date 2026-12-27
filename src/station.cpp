#include "station.hpp"
#include <algorithm>

static Rotation inverse(Rotation r) { return {r.w, r.v * -1}; }

Station stationAt(uint64_t tick, int number) {
    const double omega = std::sqrt(moon.surfaceG * moon.radius * moon.radius /
                                   (trackRadius * trackRadius * trackRadius));
    Rotation frame = turn(right * (-(number - 1) * 180 * rad - omega * (tick * dt)));
    Vec position = frame.apply(up * trackRadius);
    Vec spin = right * -omega;
    return {number, frame, position, cross(spin, position), spin};
}

Station nearestStation(uint64_t tick, Vec position) {
    auto a = stationAt(tick, 1);
    return dot(a.position, position) >= 0 ? a : stationAt(tick, 2);
}

Relative relativeMotion(const State &s, const Station &station) {
    Rotation local = inverse(station.frame);
    Rotation q = local * s.attitude;
    // Use the short rotation even as the quaternion changes sign.
    Vec v = q.w < 0 ? q.v * -1 : q.v;
    double sine = length(v);
    Vec angle = sine < 1e-10 ? v * 2 : v * (2 * std::atan2(sine, std::abs(q.w)) / sine);
    Vec offset = s.position - station.position + s.attitude.apply(stern);
    Vec velocity = s.velocity - station.velocity + s.attitude.apply(cross(s.rate, stern));
    return {local.apply(offset), local.apply(velocity - cross(station.spin, offset)),
            angle, local.apply(s.attitude.apply(s.rate) - station.spin)};
}

// Invert the same transform for the training start and the moving clamp.
// Releasing the ship retains both the orbital and the tangential velocity.
static void atPort(State &s, const Station &station, Relative r) {
    s.attitude = station.frame * turn(r.angle);
    Vec spin = station.spin + station.frame.apply(r.spin);
    s.rate = inverse(s.attitude).apply(spin);
    Vec arm = s.attitude.apply(stern);
    Vec offset = station.frame.apply(r.point);
    s.position = station.position + offset - arm;
    s.velocity = station.velocity + cross(station.spin, offset) + station.frame.apply(r.velocity) - cross(spin, arm);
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
    atPort(s, stationAt(tick, 1), {{.72, .63, -slide - 16}, {}, {}, {}});
    return s;
}

static void stroke(State &s, Capture mode, Relative r) {
    s.collar = {mode, 0, r.point, r.velocity, r.angle, r.spin};
}

bool followCollar(State &s, bool press) {
    auto &c = s.collar;
    if (!attached(c.mode)) {
        if (press) c.mode = c.mode == Capture::Armed ? Capture::Free : Capture::Armed;
        return false;
    }
    if (press && c.mode != Capture::Releasing)
        stroke(s, Capture::Releasing, relativeMotion(s, nearestStation(s.tick - 1, s.position)));
    const auto port = nearestStation(s.tick, s.position);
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
    Vec kick = release ? forward * .32 : Vec{};
    Vec point = c.point + (end - c.point)*h + c.velocity*u + kick*v;
    Vec velocity = (end - c.point)*dh + c.velocity*du + kick*dv;
    atPort(s, port, {point, velocity, c.angle*(1-h) + c.spin*u, c.spin*du - c.angle*dh});
    if (c.elapsed >= strokeTicks) c = {release ? Capture::Free : Capture::Locked};
    return true;
}

static bool sweep(Vec a, Vec b, Vec centre, Vec half) {
    double enter = 0, exit = 1;
    Vec d = b-a, p = a-centre;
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

void stationContact(State &s, Vec previous, Rotation attitude) {
    double reach = 60 + length(s.position - previous);
    if (std::abs(length(s.position) - trackRadius) > reach) return;
    auto port = nearestStation(s.tick, s.position);
    if (length(s.position - port.position) > reach) return;
    auto old = stationAt(s.tick - 1, port.number);
    auto local = inverse(port.frame), before = inverse(old.frame);
    Vec a = before.apply(previous - old.position), b = local.apply(s.position - port.position);
    Relative r = relativeMotion(s, port);
    Vec start = a + before.apply(attitude.apply(stern));
    bool hit = false;
    // The spring shoes take a gentle unlatched bump. No force acts across a gap.
    if (start.z <= -slide && r.point.z >= -slide && r.velocity.z > 0 &&
        std::abs(r.point.x) < 3.6 && std::abs(r.point.y) < 3.) {
        bool gentle = r.velocity.z <= captureSpeed &&
                      std::hypot(r.velocity.x, r.velocity.y) <= crossSpeed && length(r.spin) <= captureSpin;
        if (gentle && s.collar.mode == Capture::Armed && s.ship.type.port == freightPort &&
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
    for (Vec probe : {Vec{}, forward*3, stern*.56, right*4.45, right*-4.45}) {
        Vec from = a + before.apply(attitude.apply(probe));
        Vec to = b + local.apply(s.attitude.apply(probe));
        constexpr Vec radius{1.65,1.65,1.65};
        for (auto section : yard)
            hit |= sweep(from, to, section.centre, section.half + radius);
        hit |= sweep(from, to, {0,0,2.5}, Vec{3.5,2.8,2.5} + radius);
    }
    if (!hit) return;
    s.impactSink = r.velocity.z;
    s.primaryThrustRequested = false;
    s.impactDrift = std::hypot(r.velocity.x, r.velocity.y);
    s.impactTilt = length(r.angle);
    s.impactTick = s.tick;
    s.phase = Phase::Crashed;
    s.output = {};
    s.collar = {};
    s.phone.held = false;
    s.pilot = {};
    s.cabLook = s.orbit = {};
    s.rate = s.velocity = {};
}
