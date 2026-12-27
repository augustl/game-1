#include "flight.hpp"
#include <algorithm>

Vec fixNormal(Fix id, double radius) {
    const auto fix = waypoint(id);
    return rotate(turn({-fix.north / radius, 0, -fix.east / radius}), up);
}

bool connected(const Route &route) {
    for (int i = 0; i < route.count; ++i)
        if (route.legs[i] == Fix::Gap || (i && route.legs[i] == route.legs[i - 1])) return false;
    return true;
}

static void drop(Route *route, int row) {
    for (int i = row; i + 1 < route->count; ++i) route->legs[i] = route->legs[i + 1];
    --route->count;
}

void operateComputer(State *s, NavTap tap) {
    auto &c = s->computer;
    Route r = c.draft.value_or(c.active);
    int i = c.row;
    switch (tap.key) {
    case NavKey::None: return;
    case NavKey::Combiner: s->cockpit.hudSelected = !s->cockpit.hudSelected; return;
    case NavKey::Surface: c.inertial = false; return;
    case NavKey::Inertial: c.inertial = true; return;
    case NavKey::Tab: c.page = Page(tap.index); return;
    case NavKey::Row:
        if (tap.index >= 0 && tap.index < int(r.legs.size()) && tap.index <= r.count) {
            c.row = tap.index;
            if (tap.index == r.count) c.page = Page::Data;
        }
        return;
    case NavKey::Choose:
        if (tap.index < 0 || tap.index >= int(Fix::Gap)) return;
        if (s->body == practice && Fix(tap.index) == Fix::Ridge) return;
        r.legs[i] = Fix(tap.index);
        if (i == r.count) ++r.count;
        c.page = Page::Route;
        break;
    case NavKey::Insert:
        if (r.count == int(r.legs.size())) return;
        for (int j = r.count; j > i; --j) r.legs[j] = r.legs[j - 1];
        ++r.count;
        r.legs[i] = Fix::Gap;
        c.page = Page::Data;
        break;
    case NavKey::Remove:
        if (i >= r.count) return;
        drop(&r, i);
        c.row = std::max(0, i - 1);
        break;
    case NavKey::Direct:
        if (i >= r.count) return;
        while (i-- > 0) drop(&r, 0);
        c.row = 0;
        break;
    case NavKey::Execute:
        if (!c.draft || !connected(r)) return;
        c.active = r;
        c.origin = unit(s->position);
        if (s->phase == Phase::Parked && !s->ground.gear.speed) sequenceRoute(s);
        c.draft.reset();
        c.row = 0;
        return;
    case NavKey::Cancel:
        c.draft.reset();
        c.row = 0;
        return;
    }
    c.draft = r;
}

void sequenceRoute(State *s) {
    if (!avionicsLive(*s)) return;
    auto &c = s->computer;
    if (!c.active.count) return;
    const Fix id = c.active.legs[0];
    const Vec target = fixNormal(id, s->body.radius);
    // A pad is a stop. Flying through its airspace does not count as landing.
    if (waypoint(id).pad && s->phase != Phase::Parked) return;
    if (surfaceDistance(s->body, unit(s->position), target) > padRadius) return;
    c.origin = target;
    drop(&c.active, 0);
    if (!c.draft) c.row = std::max(0, c.row - 1);
}
