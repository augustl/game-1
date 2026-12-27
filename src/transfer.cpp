#include "transfer.hpp"
#include <algorithm>

namespace {
const Vec radial = unit({.315, -.23, 1});
const Vec tangent = unit(vec_sub(up, vec_scale(radial, radial.y)));
const double omega = std::sqrt(practice.surfaceG * practice.radius * practice.radius /
                               (lunarOrbit * lunarOrbit * lunarOrbit));

double blend(double range, double start, double end) {
    double t = std::clamp((range - start) / (end - start), 0., 1.);
    return t*t*(3-2*t);
}
}

Motion moonAt(uint64_t tick) {
    const double angle = tick * dt * omega;
    double c = std::cos(angle), s = std::sin(angle);
    return {vec_scale((vec_add(vec_scale(radial, c), vec_scale(tangent, s))), lunarOrbit),
            vec_scale((vec_sub(vec_scale(tangent, c), vec_scale(radial, s))), (lunarOrbit*omega))};
}

Motion inertialMotion(const State &s) {
    if (s.body != moon) return {s.position, s.velocity};
    auto m = moonAt(s.tick);
    return {vec_add(s.position, m.position), vec_add(s.velocity, m.velocity)};
}

bool directSun(const State &s, Vec direction) {
    if (!seesSun(s.position, s.body, direction)) return false;
    // Test the other sphere too, including during the origin change.
    Vec m = moonAt(s.tick).position;
    Vec p = s.body == moon ? vec_add(s.position, m) : vec_sub(s.position, m);
    double radius = s.body == moon ? practice.radius : moon.radius;
    return dot(p,direction) >= 0 || length(cross(p,direction)) >= radius;
}

Vec flightGravity(Vec p, Body body, uint64_t tick) {
    // Preserve the single-body model near each surface and in low orbit.
    // At the change of origin both sides already use both gravity fields.
    const Vec local = gravity(p, body);
    const double r = length(p);
    if (body == moon) {
        if (r <= 190000) return local;
        auto m = moonAt(tick);
        Vec tide = vec_sub(gravity(vec_add(m.position, p), practice), gravity(m.position, practice));
        return vec_add(local, vec_scale(tide, blend(r, 190000, 380000)));
    }
    if (r <= 800000 || body != practice) return local;
    return vec_add(local, vec_scale(gravity(vec_sub(p, moonAt(tick).position), moon), blend(r, 800000, 1600000)));
}

void updateOrigin(State *s) {
    if (s->body == moon) {
        if (length(s->position) <= lunarFrame) return;
        auto world = inertialMotion(*s);
        s->position = world.position;
        s->velocity = world.velocity;
        s->body = practice;
        s->collar = {};
    } else {
        if (length(s->position) < lunarOrbit - lunarFrame) return;
        auto m = moonAt(s->tick);
        if (length(vec_sub(s->position, m.position)) > lunarFrame) return;
        s->position = vec_sub(s->position, m.position);
        s->velocity = vec_sub(s->velocity, m.velocity);
        s->body = moon;
    }
    // Surface fixes have local coordinates. Keep each body's flight plan.
    std::swap(s->computer, s->otherComputer);
    std::swap(s->computer.inertial, s->otherComputer.inertial);
}

State transferStart(const Shift &content, bool approach) {
    State s{.job = Job::Transfer, .body = moon, .content = content};
    s.phone.assignment = Assignment::Transfer;
    s.ship.required = s.phone.licence.ship = ShipRating::A;
    s.cockpit.gearUp = true;
    s.cockpit.retractionTicks = gearTravel;
    s.phase = Phase::Flying;
    s.load = 0;
    s.solar.hour = 14.5;
    s.position = vec_scale(radial, -185000);
    Vec cruise = vec_sub(vec_scale(tangent, 740), vec_scale(radial, 3400));
    s.velocity = vec_sub(cruise, moonAt(0).velocity);
    // Look slightly below the flight path to keep the limb above the dash.
    s.attitude = compose(turn(vec_scale(up, std::atan2(radial.x, radial.z))), turn(vec_scale(right, (6*rad))));
    // The short start is a replay of the same unpowered flight.
    if (approach) {
        while (s.tick < 1200/dt && (s.body == moon || altitude(s.position, practice) > 180000))
            s = update(s, {});
        s.job = Job::Approach;
    }
    return s;
}
