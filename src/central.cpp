#include "central.hpp"
#include "ground.hpp"
#include <algorithm>

State quarters() {
    State s{.body = moon};
    s.district.active = true;
    s.ground.place = Place::Foot;
    s.ground.feet = {-.55, 0, 78.8};
    s.cabLook = {.09, .10};
    return s;
}

// Eight seconds at each station, eight seconds in transit. The car
// departs only after the sliding glass doors close.
Tram shuttle(int tick) {
    double t = double(tick % halfTrip) * dt;
    double u = std::clamp((t - 8.) / 8., 0., 1.);
    if (tick >= halfTrip) u = 1 - u;
    return {66 - 38 * u * u * (3 - 2 * u), std::clamp(std::min(t, 8 - t), 0., 1.)};
}

bool concourseClear(Vec p, const District &district) {
    constexpr double r = walkerRadius;
    double x = p.x, z = p.z;
    if (z < concourseEnd + r) return false;
    if (std::abs(x) > 8 - r || z > 81 - r) return false;
    if (std::abs(z - 73) < .39) return x < 1.1 - r && x > 1.1 + r - 2.2 * district.door / flatTravel;
    if (z > 73) {
        if (std::abs(x) > 3.8 - r) return false;
        if (x < -2.5 + r && z < 74.85 + r) return false; // locker
        if (x < -2.15 + r && z > 74.84 - r && z < 77.76 + r) return false;
        if (std::hypot(x + 2.92, z - 79.47) < .39 + r) return false;
        if (x > 2.65 - r && z > 74.25 - r && z < 79.55 + r) return false;
        return !(z > 80.28 - r && x > -.95 - r && x < 1.35 + r);
    }
    if (x < -4.2 + r) {
        auto car = shuttle(district.tramTick);
        double along = std::abs(z - car.z);
        if (x > -4.48 - r) return along < 1.14 * car.opening - r;
        return x > -6.65 + r && along < 2.62 - r;
    }
    if (x > 4.52 - r && std::abs(z - 63) < .64 + r) return false; // dispenser shelf
    if (x > 4.8 - r && (std::abs(z - 63) < 2.8 + r || std::abs(z - 48) < 3.2 + r || std::abs(z - 31) < 2.6 + r))
        return false;
    for (double row : {38., 55.})
        if (std::abs(x - 4.55) < 1.6 + r && std::abs(z - row) < 1.35 + r) return false;
    return true;
}

// Flat key caps on the two door jambs and the three shop fronts.
// The normal also keeps the buttons out of reach through the wall.
struct Key {
    Switch key;
    Vec centre;
    Vec normal;
    double halfWidth, halfHeight;
};
static constexpr Key keys[] = {{Switch::FlatDoor, {1.54, 1.32, 73.19}, {0, 0, 1}, .29, .15},
                               {Switch::FlatDoor, {1.54, 1.32, 72.81}, forward, .29, .15},
                               {Switch::FlatLight, {1.54, 1.71, 73.19}, {0, 0, 1}, .29, .14},
                               {Switch::Placemat, {.24, .86, 80.63}, up, .32, .19},
                               {Switch::Soup, {4.72, 1.34, 62.56}, {-1, 0, 0}, .37, .16},
                               {Switch::Stew, {4.72, 1.34, 63.44}, {-1, 0, 0}, .37, .16},
                               {Switch::Meal, {4.53, .82, 63}, {-1, 0, 0}, .30, .17},
                               {Switch::NextShip, {4.72, 1.16, 48}, {-1, 0, 0}, .55, .14},
                               {Switch::NextPosting, {4.72, 1.12, 31}, {-1, 0, 0}, .55, .14}};

static bool reachable(Vec eye, const Key &key) {
    Vec delta = vec_sub(eye, key.centre);
    return dot(delta, key.normal) > 0 && length(delta) < 2.65;
}

Vec trainingScreen(const District &district) {
    return district.active ? homeScreen : warehouseScreen;
}

static constexpr Key keyboard{Switch::TrainingPC, {-.48,.88,80.45}, up, .30, .10};

static Key monitor(const District &district) {
    return {Switch::TrainingPC, trainingScreen(district), forward, .4, .225};
}

static bool hit(const Key &key, Vec eye, Vec ray) {
    double slope = dot(ray, key.normal);
    if (slope >= -.001 || !reachable(eye, key)) return false;
    Vec q = vec_sub(eye, key.centre);
    Vec p = vec_sub(q, vec_scale(ray, (dot(q, key.normal) / slope)));
    double across = key.normal.x ? p.z : p.x;
    double vertical = key.normal.y ? p.z : p.y;
    return std::abs(vertical) < key.halfHeight && std::abs(across) < key.halfWidth;
}

Switch facilityHit(const District &district, Vec eye, Vec ray) {
    if (hit(monitor(district), eye, ray)) return Switch::TrainingPC;
    if (!district.active) return Switch::None;
    if (hit(keyboard, eye, ray)) return Switch::TrainingPC;
    for (auto &key : keys)
        if (hit(key, eye, ray)) return key.key;
    return Switch::None;
}

void useTrainingPC(State *s, const Controls &c) {
    if (s->ground.place != Place::Foot || s->phone.held || !c.clicks[size_t(Switch::TrainingPC)]) return;
    Vec eye = vec_add(s->ground.feet, vec_scale(up, 1.65));
    if (reachable(eye, monitor(s->district)) || (s->district.active && reachable(eye, keyboard)))
        s->training.session = Session::Menu;
}

void runDistrict(State *s, const Controls &c) {
    auto &district = s->district;
    auto &feet = s->ground.feet;
    if (!s->phone.held && c.clicks[size_t(Switch::Eat)])
        district.carried = Lunch::None;
    if (!s->phone.held && c.clicks.any()) {
        bool freeHand = district.carried == Lunch::None;
        for (auto &key : keys) {
            if (!c.clicks[size_t(key.key)] || !reachable(vec_add(feet, vec_scale(up, 1.65)), key)) continue;
            switch (key.key) {
            case Switch::FlatDoor:
                district.open = !district.open;
                break;
            case Switch::FlatLight:
                district.light = !district.light;
                break;
            case Switch::NextShip:
                district.model = (district.model + 1) % showroom.size();
                break;
            case Switch::NextPosting:
                district.posting = (district.posting + 1) % (1 + s->content.offers.size());
                break;
            case Switch::Soup:
            case Switch::Stew:
                if (district.meal == Lunch::None && district.mealsLeft) {
                    --district.mealsLeft;
                    district.meal = key.key == Switch::Soup ? Lunch::Soup : Lunch::Stew;
                    district.heating = heatTicks;
                }
                break;
            case Switch::Meal:
                if (!district.heating && freeHand) std::swap(district.meal, district.carried);
                break;
            case Switch::Placemat:
                if (freeHand || (district.desk == Lunch::None && district.carried != Lunch::None))
                    std::swap(district.desk, district.carried);
                break;
            default:
                break;
            }
        }
    }
    if (district.heating) --district.heating;
    if (district.open && district.door < flatTravel)
        ++district.door;
    else if (!district.open && district.door > 0) {
        --district.door;
        if (std::abs(feet.z - 73) < .39 && !concourseClear(feet, district)) {
            ++district.door;
            district.open = true;
        }
    }

    auto car = shuttle(district.tramTick);
    int next = (district.tramTick + 1) % (2 * halfTrip);
    auto arrival = shuttle(next);
    // The two sets of doors share a light curtain across the threshold.
    if (feet.x >= -4.48 - walkerRadius && feet.x < -4.2 + walkerRadius && arrival.opening < car.opening)
        return;
    // Transport the floor before measuring the player's own stride.
    if (feet.x < -4.2) feet.z += arrival.z - car.z;
    district.tramTick = next;
}
