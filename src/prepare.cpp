#include "prepare.hpp"
#include <algorithm>

std::optional<double> stoppingDistance(double sink, double braking) {
    if (sink <= 0) return 0;
    if (braking <= 0) return std::nullopt;
    return .5 * sink * sink / braking;
}

Scene prepare(const State &s, bool downView) {
    const Vec vertical = unit(s.position);
    const Vec nose = s.attitude.apply(forward);
    Vec across = cross(nose, vertical);
    if (length(across) < 1e-7) across = s.attitude.apply(right);
    across = unit(across);
    const Vec ahead = cross(vertical, across);
    const Vec home = up * (radius + eyeHeight) - s.position;

    Instruments h;
    h.clearance = std::max(0., altitude(s.position));
    h.climb = dot(vertical, s.velocity);
    h.speed = length(s.velocity - vertical * h.climb);
    h.bankTilt = tilt(s) / rad;
    h.padDistance = radius * std::atan2(length(cross(vertical, up)), dot(vertical, up));
    h.padRight = dot(across, home);
    h.padAhead = dot(ahead, home);
    h.driftRight = dot(across, s.velocity);
    h.driftAhead = dot(ahead, s.velocity);
    h.onPad = h.padDistance <= padRadius;
    h.heading = std::atan2(ahead.x, -ahead.z) / rad;
    h.pitch = std::asin(std::clamp(dot(nose, vertical), -1., 1.)) / rad;
    h.bank = std::atan2(dot(s.attitude.apply(right), vertical), dot(s.attitude.apply(up), vertical));
    const double braking = (liftThrust / mass) * s.throttle * dot(s.attitude.apply(up), vertical) -
                           length(gravity(s.position));
    h.canLift = braking > 0;
    h.stop = stoppingDistance(-h.climb, braking);
    if (!h.stop)
        h.warning = Warning::NoBraking;
    else if (*h.stop > h.clearance)
        h.warning = Warning::TooLow;

    // Look down slightly through the windscreen. Aim straight down for the gear camera.
    const Rotation view =
        s.attitude * turn(up * (-s.lookX)) * turn(right * (downView ? -90 * rad : -12 * rad - s.lookY));
    Vec x = view.apply(right), y = view.apply(up), z = view.apply(forward);
    Vec v = length(s.velocity) > .05 ? unit(s.velocity) : Vec{};
    return {h,
            s.position,
            x,
            y,
            z,
            s.rate * (1 / rad),
            {dot(v, x), dot(v, y), dot(v, z)},
            s.phase,
            s.mode,
            s.throttle,
            s.load,
            s.stickX,
            s.stickY,
            s.impactSink,
            s.impactDrift,
            s.impactTilt / rad,
            downView || s.lookX != 0 || s.lookY != 0,
            s.fine};
}
