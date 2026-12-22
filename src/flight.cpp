#include "flight.hpp"
#include <algorithm>

static void aim(State &s, Controls c) {
    if (c.swapMode) s.mode = s.mode == Mouse::Stick ? Mouse::Impulse : Mouse::Stick;
    if (c.center || c.swapMode || c.look) s.stickX = s.stickY = 0;
    if (c.look) {
        s.lookX = std::clamp(s.lookX + c.mouseX * .003, -3.14, 3.14);
        s.lookY = std::clamp(s.lookY + c.mouseY * .003, -1.57, 1.57);
    } else {
        s.lookX = s.lookY = 0;
    }
    if (s.phase != Phase::Flying) return;

    // The mouse and keys change angular velocity. Neutral input keeps it.
    const double sensitivity = c.fine ? .2 : 1;
    Vec delta = c.rotation * (angularAccel * dt * sensitivity);
    if (!c.look && !c.center) {
        if (s.mode == Mouse::Stick) {
            s.stickX = std::clamp(s.stickX + c.mouseX / 150, -1., 1.);
            s.stickY = std::clamp(s.stickY + c.mouseY / 150, -1., 1.);
            delta = delta + Vec{-s.stickY, 0, -s.stickX} * (angularAccel * dt * sensitivity);
        } else {
            // Each pixel commands the impulse of three milliseconds of full torque.
            delta = delta + Vec{-c.mouseY, 0, -c.mouseX} * (.003 * angularAccel * sensitivity);
        }
    }
    s.attitude = s.attitude * turn((s.rate + delta * .5) * dt);
    s.rate = s.rate + delta;
}

// Sweep a small cylindrical landing envelope past the four perimeter masts.
static bool hitsBeacon(Vec start, Vec end) {
    if (std::min(start.y, end.y) > radius + eyeHeight + beacon.z || start.y < 0) return false;
    Vec delta = end - start;
    double horizontal = delta.x * delta.x + delta.z * delta.z;
    for (double x : {-beacon.x, beacon.x}) {
        for (double z : {-beacon.y, beacon.y}) {
            Vec to{x - start.x, 0, z - start.z};
            double t = horizontal > 0 ? std::clamp(dot(to, delta) / horizontal, 0., 1.) : 0;
            Vec at = start + delta * t;
            if (at.y - radius - eyeHeight < beacon.z && std::hypot(x - at.x, z - at.z) < 1.5)
                return true;
        }
    }
    return false;
}

State update(State s, Controls c) {
    ++s.tick;
    if (c.reset) {
        State initial;
        initial.tick = s.tick;
        initial.mode = s.mode;
        return initial;
    }
    if (s.phase == Phase::Crashed) return s;
    s.fine = c.fine;
    s.throttle = std::clamp(s.throttle + c.wheel * (c.fine ? .01 : .05), 0., 1.);
    aim(s, c);
    // Fine control uses matched horizontal jets so the pilot can undo a small tap.
    const Vec axes = c.thrustAxes;
    const double horizontal = c.fine ? .2 * trimThrust : trimThrust;
    const Vec force{axes.x * horizontal, axes.y * (axes.y > 0 ? liftThrust : trimThrust),
                    axes.z * (axes.z < 0 && !c.fine ? mainThrust : horizontal)};
    const Vec engine = s.attitude.apply(force) * (s.throttle / mass);
    const Vec a = engine + gravity(s.position);
    if (s.phase == Phase::Parked && dot(a, s.position) <= 0) return s;
    s.phase = Phase::Flying;
    s.load = length(engine) / g;

    // Velocity Verlet for inverse-square gravity, constant thrust over one tick.
    const Vec next = s.position + s.velocity * dt + a * (.5 * dt * dt);
    const bool mast = hitsBeacon(s.position, next);
    if (!mast && altitude(next) > 0) {
        s.velocity = s.velocity + (a + engine + gravity(next)) * (.5 * dt);
        s.position = next;
        return s;
    }

    // Locate first gear contact within the tick so a late burn cannot hide a crash.
    double lo = 0, hi = dt;
    for (int i = 0; !mast && i < 18; ++i) {
        double t = (lo + hi) * .5;
        if (altitude(s.position + s.velocity * t + a * (.5 * t * t)) > 0)
            lo = t;
        else
            hi = t;
    }
    Vec normal = unit(s.position + s.velocity * hi + a * (.5 * hi * hi));
    Vec impact = s.velocity + a * hi;
    if (!mast) s.position = normal * (radius + eyeHeight);
    s.impactSink = -dot(impact, normal);
    s.impactDrift = length(impact + normal * s.impactSink);
    s.impactTilt = tilt(s);
    bool safe =
        !mast && s.impactSink <= safeSink && s.impactDrift <= safeDrift && s.impactTilt <= safeTilt;
    s.phase = safe ? Phase::Parked : Phase::Crashed;
    s.velocity = s.rate = {};
    s.stickX = s.stickY = 0;
    s.load = 1;
    return s;
}
