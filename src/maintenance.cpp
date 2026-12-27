#include "flight.hpp"
#include <algorithm>

namespace {
double pumpPressure(const OilLoop &o) {
    if (!o.pump) return 0;
    double pickup = std::clamp(o.litres / .85, 0., 1.);
    double viscosity = std::clamp(1. - .005 * (o.temperature - 85), .48, 1.);
    return 4.8 * pickup * viscosity * (1. - o.pump->wear);
}

double pressure(const OilLoop &o) {
    if (!o.filter) return 0;
    double restriction = .70 * o.filter->wear * o.filter->wear;
    return pumpPressure(o) * (1. - restriction);
}

void exchange(Maintenance *m, Tool type, std::optional<Part> *socket) {
    if (m->hand && m->carrying != type) return;
    std::swap(m->hand, *socket);
    m->carrying = m->hand ? type : Tool::None;
}

void operate(Maintenance *m, Touch hit) {
    int i = hit.index;
    if (i < 0 || i >= int(m->loops.size())) return;
    if (hit.tool == Tool::RackFilter || hit.tool == Tool::RackPump) {
        bool filter = hit.tool == Tool::RackFilter;
        exchange(m, filter ? Tool::Filter : Tool::Pump, &m->rack[2*i + (filter ? 0 : 1)]);
        return;
    }
    auto &o = m->loops[i];
    if (hit.tool == Tool::Cover) o.open = !o.open;
    if (!o.open || o.cover != coverTicks) return;
    if (hit.tool == Tool::Test) o.testTicks = 600;
    if (hit.tool == Tool::Filter) exchange(m, Tool::Filter, &o.filter);
    if (hit.tool == Tool::Pump) exchange(m, Tool::Pump, &o.pump);
    if (hit.tool == Tool::Fill && !o.stroke) {
        o.litres = std::min(sumpLitres, o.litres + .25);
        o.stroke = 24;
    }
}
} // namespace

OilReading readOil(const OilLoop &o, bool powered) {
    double bar = powered ? pressure(o) : 0;
    return {bar, powered && bar < 1.6, o.temperature > 120,
            powered && o.filter && pumpPressure(o) - bar > 1.2,
            o.cover > 0, o.pump && o.pump->wear >= 1};
}

// Limit the throttle target upstream of spool, gimbal and fuel calculations.
// Low pressure limits the drive to emergency power until the pump seizes.
double powerLimit(const OilLoop &o) {
    if (!o.pump || o.pump->wear >= 1) return 0;
    double thermal = std::clamp((165. - o.temperature) / 45., .18, 1.);
    return std::min(thermal, std::min(1., .20 + pressure(o) * .5));
}

void circulate(OilLoop *o, double load, bool powered, double seconds) {
    double bar = powered ? pressure(*o) : 0;
    double starvation = std::max(0., 1. - bar / 2.4);
    // The pump loses its oil film under load. Scoring increases the
    // internal leakage on later burns, even after the circuit cools.
    double target = 24 + load * (76 + 330 * starvation);
    o->temperature = std::lerp(o->temperature, target, 1. - std::exp(-seconds / (load ? 25. : 75.)));
    if (powered && !o->filter && o->pump && o->pump->wear < 1)
        o->litres = std::max(0., o->litres - seconds * .11);
    if (load == 0) return;
    double hours = seconds / 3600.;
    o->hours += hours;
    o->litres = std::max(0., o->litres - hours * (.04 + .10 * load));
    if (o->filter) {
        o->filter->hours += hours;
        o->filter->wear = std::min(1., o->filter->wear + hours * (.025 + .072 * load));
    }
    if (o->pump) {
        o->pump->hours += hours;
        double heat = std::max(0., (o->temperature - 110) / 50.);
        double damage = load * (starvation * starvation + heat * heat) * seconds / 32.;
        o->pump->wear = std::min(1., o->pump->wear + hours * (.006 + .016 * load) + damage);
    }
}

State maintenanceStart() {
    auto s = dispatch();
    auto &o = s.maintenance.loops[0];
    o.hours = 38.6;
    o.filter = Part{.91, 11.4};
    o.pump = Part{.17, 18.9};
    o.litres = .5;
    o.temperature = 83;
    s.maintenance.loops[1].hours = 4.2;
    s.maintenance.loops[1].filter = Part{.21, 4.2};
    s.maintenance.loops[1].pump = Part{.05, 4.2};
    s.wash.hands = true;
    s.wash.platform = {-1.04, 3.80, 1.24};
    s.wash.pitch = 0;
    return s;
}

static Vec servicePoint(Vec eye, Vec direction, double z) {
    return vec_add(eye, vec_scale(direction, ((z-eye.z)/direction.z)));
}

// Match the service camera's vertical field of view. A click uses the
// displayed snapshot, then the simulation checks the current mechanism.
Touch serviceHit(const State &s, double x, double y) {
    if (!s.wash.active || !s.wash.hands) return {};
    Lance v = lance(s.wash);
    Vec d = unit(vec_add(v.aim, vec_scale((vec_add(vec_scale(v.lateral, x), vec_scale(cross(v.lateral,v.aim), y))), .64)));
    if (d.z >= 0) return {};
    Vec tray = vec_sub(servicePoint(v.eye, d, s.wash.platform.z + trayZ), s.wash.platform);
    if (std::abs(tray.x) < .51 && std::abs(tray.y-1.036) < .095) {
        for (int j=0; j<4; ++j)
            if (std::abs(tray.x-(j-1.5)*.24) < .101)
                return {j%2 ? Tool::RackPump : Tool::RackFilter, j/2};
        return {};
    }
    for (int i=0; i<2; ++i) {
        Vec centre = cabinet(i);
        if (length(vec_sub(centre, v.eye)) > 1.62) continue;
        auto &o = s.maintenance.loops[i];
        // Fixed latch on the lower sill stays accessible with the lid up.
        Vec latch = vec_sub(servicePoint(v.eye, d, centre.z+.13), centre);
        if (std::abs(latch.x)<.16 && std::abs(latch.y+.278)<.049) return {Tool::Cover,i};
        if (o.cover != coverTicks) continue;
        Vec p = vec_sub(servicePoint(v.eye, d, centre.z+.093), centre);
        if (std::abs(p.y+.015) > .116) continue;
        if (std::abs(p.x+.313)<.086) return {Tool::Fill,i};
        if (std::abs(p.x+.045)<.095) return {Tool::Filter,i};
        if (std::abs(p.x-.208)<.099) return {Tool::Pump,i};
        if (std::abs(p.x-.373)<.058 && std::abs(p.y+.015)<.065) return {Tool::Test,i};
    }
    return {};
}

void actuateCovers(Maintenance *m) {
    for (auto &o : m->loops) {
        o.cover = std::clamp(o.cover + (o.open ? 1 : -1), 0, coverTicks);
        if (o.stroke) --o.stroke;
    }
}

void maintain(State *s, const Controls &c) {
    auto &m = s->maintenance;
    if (s->wash.hands)
        for (Touch hit : c.serviceTouches) operate(&m, hit);
    actuateCovers(&m);
    for (auto &o : m.loops) {
        // The test button runs the electric pre-oiler on shop power.
        circulate(&o, 0, o.testTicks > 0, dt);
        if (o.testTicks) --o.testTicks;
    }
}
