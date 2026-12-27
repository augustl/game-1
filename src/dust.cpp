#include "prepare.hpp"
#include <algorithm>

namespace {
// Even a sealed pad carries a film of fines from tyres and earlier landings.
double looseMaterial(Vec point) {
    Vec p = terminalPoint(point, nearestDepot(point));
    if (p.y > -1 && (std::hypot(p.x, p.z) <= apronRadius ||
                     (std::abs(p.x) <= taxiHalfWidth && p.z > 0 && p.z < 73)))
        return .30;
    return 1;
}

void strike(Ejecta *jet, State *s, Vec exit, Vec direction, double power, double time) {
    Vec origin = vec_add(s->position, rotate(s->attitude, exit));
    Vec axis = rotate(s->attitude, direction);
    Vec vertical = unit(origin);
    double incidence = -dot(axis, vertical);
    if (incidence < .08) return;

    // Project onto the local slope. Correct the range for the elevation
    // under the projected strike, including when descending into a crater.
    double distance = 0;
    Vec p = origin;
    for (int i = 0; i < 3; ++i) {
        double gap = length(p) - moon.radius - groundHeight(p, moon);
        if (std::abs(gap) < .02) break;
        distance = std::max(0., distance + gap / incidence);
        if (distance >= 22) return;
        p = vec_add(origin, vec_scale(axis, distance));
    }
    if (std::abs(length(p) - moon.radius - groundHeight(p, moon)) > .25) return;
    // The jet spreads as it travels. Below a pressure threshold no new
    // grains break loose. Keep short burns and partial final fuel ticks.
    double pressure = power * incidence / (1 + .075 * distance * distance);
    double amount = looseMaterial(p) * std::max(0., std::sqrt(pressure) - .05) / dustTicks;
    if (amount <= 0) return;
    s->wash.finish.dust = std::min(1., s->wash.finish.dust + .18 * amount);
    jet->amount += amount;
    double weight = amount / jet->amount;
    jet->origin = vec_add(jet->origin, vec_scale(vec_sub(p, jet->origin), weight));
    jet->time += (time - jet->time) * weight;
}
} // namespace

void scatterDust(State *s) {
    if (clearance(s->position, moon) > 30) return;
    uint64_t start = s->tick - s->tick % dustTicks;
    auto &interval = s->dust[(start / dustTicks) % dustIntervals];
    if (interval.start != start) interval = {.start = start};
    double time = (s->tick - start) * dt;
    for (int i = 0; i < 2; ++i) {
        double side = i ? 1 : -1;
        const auto &pod = s->nozzles[i];
        if (s->output.lift > 0) {
            Vec pivot{side * 3.12, -1.13, 0};
            strike(&interval.jets[i], s, vec_sub(pivot, pod.lift), vec_scale(pod.lift, -1.), s->output.lift, time);
        }
        // Only the downward bucket directs reverse exhaust at the ground
        // during level flight. Its partner vents above the ship.
        Vec pivot{side * 4.46, .18, 2.71};
        if (s->output.main < 0) {
            Vec lateral = unit(cross(pod.main, up));
            Vec down = cross(pod.main, lateral);
            strike(&interval.jets[i + 2], s, vec_sub(vec_add(pivot, vec_scale(down, 1.51)), vec_scale(pod.main, 1.73)),
                   vec_add(vec_scale(down, .8), vec_scale(pod.main, .6)), -s->output.main * .5, time);
        } else if (s->output.main > 0) {
            strike(&interval.jets[i + 2], s, pivot, vec_scale(pod.main, -1.),
                   s->output.main * s->ship.type.mainN / s->ship.type.liftN, time);
        }
    }
}

DustVolume dustVolume(const State &s, Vec eye) {
    DustVolume dust;
    dust.vertical = unit(s.position);
    dust.east = unit(cross(std::abs(dust.vertical.z) < .9 ? forward : right, dust.vertical));
    Vec south = cross(dust.east, dust.vertical);
    // Each pulse expands into a low annulus. In vacuum grains retain
    // their horizontal speed and fall back under the moon's gravity.
    for (int i = 0; i < dustIntervals; ++i) {
        auto index = (s.tick / dustTicks + dustIntervals - i) % dustIntervals;
        const auto &interval = s.dust[index];
        if (s.tick - interval.start >= dustTicks * dustIntervals) continue;
        for (const auto &jet : interval.jets) {
            if (!jet.amount) continue;
            double age = (s.tick - interval.start) * dt - jet.time;
            double height = age * (2.65 - .5 * moon.surfaceG * age);
            double thickness = .46 + 1.47 * age;
            double radius = 10 * age;
            double width = 1.75 + .45 * radius;
            double fade = std::clamp((3.65 - age) / .85, 0., 1.);
            if (!fade) continue;
            Vec p = vec_sub(jet.origin, eye);
            Vec centre{dot(p, dust.east), dot(p, dust.vertical) + height, dot(p, south)};
            double density = jet.amount * fade * 2.5 / (1. + .16 * radius * radius);
            dust.waves[dust.count++] = {centre, radius, width, thickness, density};
            Vec extent{radius + width, thickness, radius + width};
            Vec low = vec_sub(centre, extent), high = vec_add(centre, extent);
            if (dust.count == 1) {
                dust.ground = dot(p, dust.vertical);
                dust.low = low;
                dust.high = high;
            } else {
                dust.low = {std::min(dust.low.x, low.x), std::min(dust.low.y, low.y), std::min(dust.low.z, low.z)};
                dust.high = {std::max(dust.high.x, high.x), std::max(dust.high.y, high.y), std::max(dust.high.z, high.z)};
            }
        }
    }
    return dust;
}
