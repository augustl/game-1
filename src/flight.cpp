#include "central.hpp"
#include "training.hpp"
#include "flight.hpp"
#include "freight.hpp"
#include "ground.hpp"
#include "station.hpp"
#include "transfer.hpp"
#include <algorithm>

static void lookAround(Look *view, const Controls &c, bool exterior, bool forkliftView, Phase phase, bool walking = false) {
    auto &r = view->returning;
    const bool active = c.orbit == exterior;
    if (c.reset) {
        *view = {};
    } else if (active && (c.look || c.zoomWheel || (!c.recenterView && (c.panX || c.panY)))) {
        r = {};
        view->zoom = std::clamp(view->zoom * std::pow(1.15, c.zoomWheel), 1., 3.);
        double x = view->x + c.panX * .003 / view->zoom;
        double y = view->y + c.panY * .003 / view->zoom;
        if (exterior) {
            // Wrap at the back so a tap always returns along the shorter arc.
            view->x = std::remainder(x, 360 * rad);
            // Stop dragging at ground level so reversing the mouse responds immediately.
            double low = (forkliftView ? -7 : phase == Phase::Parked ? -4 : -85) * rad;
            view->y = std::clamp(y, low - chaseElevation(forkliftView), 85 * rad - chaseElevation(forkliftView));
        } else {
            view->x = walking ? std::remainder(x, 360 * rad) : std::clamp(x, -3.14, 3.14);
            view->y = std::clamp(y, -1.57, 1.57);
        }
    } else if (r.ticks || (active && c.recenterView && (view->x || view->y || view->zoom != 1))) {
        // Ease both axes together. A glance returns faster than a look over the shoulder.
        if (!r.ticks) r = {view->x, view->y, view->zoom};
        double duration = .18 + .08 * std::hypot(r.fromX, r.fromY);
        double t = std::min(1., ++r.ticks * dt / duration);
        double remaining = 1 - t * t * (3 - 2 * t);
        view->x = r.fromX * remaining;
        view->y = r.fromY * remaining;
        view->zoom = 1 + (r.fromZoom - 1) * remaining;
        if (t == 1) r = {};
    }
}

// Ignore drift close to either main axis. Blend back to a full diagonal
// without rounding the pilot's primary input or changing angular momentum.
Stick stickPosition(const State &s) {
    if (s.mode == Mouse::Impulse) return {s.stickX, s.stickY};
    auto axis = [](double value, double other) {
        if (std::abs(value) >= std::abs(other)) return value;
        double ratio = std::abs(value / other);
        // Travel is stored in fractions of 150 pixels. Include roundoff at the boundary.
        if (ratio <= .12 + 1e-12) return 0.;
        double t = std::min(1., (ratio - .12) / (.28 - .12));
        return value * t * t * (3 - 2 * t);
    };
    return {axis(s.stickX, s.stickY), axis(s.stickY, s.stickX)};
}

static Vec aim(State *s, Controls c) {
    if (c.swapMode) s->mode = s->mode == Mouse::Stick ? Mouse::Impulse : Mouse::Stick;
    if (c.center || c.swapMode || c.look) s->stickX = s->stickY = 0;
    Vec command = c.rotation;
    if (!c.look && !c.center) {
        if (s->mode == Mouse::Stick) {
            s->stickX = std::clamp(s->stickX + c.mouseX / 150, -1., 1.);
            s->stickY = std::clamp(s->stickY + c.mouseY / 150, -1., 1.);
            const Stick stick = stickPosition(*s);
            command = vec_add(command, Vec{-stick.y, 0, -stick.x});
        } else {
            // Show the pulse on the grip for one tick. The impulse is independent of grip travel.
            s->stickX = std::clamp(c.mouseX * .003 / dt, -1., 1.);
            s->stickY = std::clamp(c.mouseY * .003 / dt, -1., 1.);
            // Each pixel requests three milliseconds of full input. Gimbals have travel limits.
            command = vec_add(command, vec_scale(Vec{-c.mouseY, 0, -c.mouseX}, (.003 / dt)));
        }
    }
    // The horizontal stick and arrows control yaw in GIMBAL. Q/E take roll.
    if (s->cockpit.steering == Steering::Gimbal) std::swap(command.y, command.z);
    return command;
}

static bool hitsStructure(Vec start, Vec end, Structure building) {
    Vec local = vec_sub(vec_sub(start, vec_scale(up, (moon.radius + eyeHeight))), building.centre);
    Vec delta = vec_sub(end, start);
    double lo = 0, hi = 1;
    Vec h = building.halfSize;
    struct Axis { double x, dx, half; };
    for (auto [x, dx, half] : {Axis{local.x, delta.x, h.x}, Axis{local.y, delta.y, h.y},
                               Axis{local.z, delta.z, h.z}}) {
        half += 1.5;
        if (std::abs(dx) < 1e-10) {
            if (!(std::abs(x) < half)) return false;
            continue;
        }
        double a = (-half - x) / dx, b = (half - x) / dx;
        lo = std::max(lo, std::min(a, b));
        hi = std::min(hi, std::max(a, b));
        if (lo > hi) return false;
    }
    return true;
}

// Sweep the ship past each base in its local frame.
static bool hitsBase(Vec start, Vec end, Body body, bool northRidge = false) {
    const double radius = body.radius;
    if (body == moon && start.y > 0) {
        if (northRidge && hitsStructure(start, end, ridgeWall)) return true;
        // The arms overhang the shoulders of the lane. Leave the centre clear.
        if (std::min(start.y, end.y) < radius + eyeHeight + taxiLamp.y + 2) {
            auto lane = turn(vec_scale(up, -depots[size_t(northRidge ? Depot::NorthRidge : Depot::Central)].terminalHeading));
            Vec a = rotate(lane, start), b = rotate(lane, end);
            for (int side : {-1,1}) for (int row = -1; row <= 1; ++row) {
                double z = lampStation(side, row);
                double arm = (taxiHalfWidth - taxiLamp.x) / 2;
                if (hitsStructure(a, b, {{side*taxiHalfWidth, taxiLamp.y/2, z}, {.23,taxiLamp.y/2,.23}}) ||
                    hitsStructure(a, b, {{side*(taxiLamp.x+arm), taxiLamp.y, z}, {arm+.7,.28,.36}}))
                    return true;
            }
        }
        for (auto building : buildings)
            if (hitsStructure(start, end, building)) return true;
    }
    if (std::min(start.y, end.y) > radius + eyeHeight + beacon.z || start.y < 0) return false;
    Vec delta = vec_sub(end, start);
    double horizontal = delta.x * delta.x + delta.z * delta.z;
    for (double x : {-beacon.x, beacon.x}) {
        for (double z : {-beacon.y, beacon.y}) {
            Vec to{x - start.x, 0, z - start.z};
            double t = horizontal > 0 ? std::clamp(dot(to, delta) / horizontal, 0., 1.) : 0;
            Vec at = vec_add(start, vec_scale(delta, t));
            if (at.y - radius - eyeHeight < beacon.z && std::hypot(x - at.x, z - at.z) < 1.5)
                return true;
        }
    }
    return false;
}

bool hitsDepot(Vec start, Vec end, Body body) {
    if (hitsBase(start, end, body)) return true;
    if (body != moon) return false;
    auto q = padFrame(Depot::NorthRidge);
    Rotation local{q.w, vec_scale(q.v, -1)};
    return hitsBase(rotate(local, start), rotate(local, end), body, true);
}

// Gameplay tuning for a seated pilot. The seat back supports more sustained load
// than the head-to-foot axis. Gravity acts on the pilot and ship together.
static Pilot feelLoad(Pilot pilot, Vec seatG) {
    if (pilot.unconsciousTicks > 0) {
        --pilot.unconsciousTicks;
        if (pilot.unconsciousTicks == 0) pilot.strain = .35;
        return pilot;
    }
    const double effort = std::hypot(seatG.x / 3., seatG.y / 3., seatG.z / 4.);
    // A full main burn at reference mass takes 16 seconds to exhaust a rested pilot.
    const double rate = std::max(-.1, (effort - 1) / 6.);
    pilot.strain = std::clamp(pilot.strain + dt * rate, 0., 1.);
    if (pilot.strain >= 1 - 1e-10) pilot.unconsciousTicks = int(6 / dt);
    return pilot;
}

// First-order response. Settle within 0.1 percentage points so shutdown
// reaches zero and the reverser can move.
static double follow(double value, double target, double seconds) {
    double next = target + (value - target) * std::exp(-dt / seconds);
    return std::abs(next - target) < .001 ? target : next;
}

double nextThrottle(double position, double setting) {
    // The power control takes seconds to catch up, even with both triggers released.
    return follow(position, setting, setting > position ? 1.10 : .90);
}

double nextLift(double output, double throttle, bool firing) {
    return firing ? follow(output, throttle, .10) : follow(output, 0, .035);
}

static double jet(double axis, double duty) {
    return axis == 0 ? 0. : std::copysign(duty, axis);
}

static void fireEngines(State *s, Controls c) {
    const Vec axes = c.thrustAxes;
    const bool main = axes.z < 0 && !c.fine;
    s->primaryThrustRequested = main || axes.y > 0;
    s->actualThrottle = nextThrottle(s->actualThrottle, cellOnline(*s) ? s->throttle : 0);
    auto &out = s->output;
    auto &r = s->reverser;
    if (busLive(*s) && c.toggleReverser && !r.ticksLeft && !(main && s->actualThrottle > 0)) {
        r.reverseSelected = !r.reverseSelected;
        r.ticksLeft = reverserTravel;
    }
    // Accept X on release. Let the old burn die away before moving the vanes.
    if (main && !r.ticksLeft)
        out.main = follow(out.main, (r.reverseSelected ? -1 : 1) *
                          std::min(s->actualThrottle, powerLimit(s->maintenance.loops[0])), .24);
    else
        out.main = follow(out.main, 0, .05);
    if (busLive(*s) && r.ticksLeft && out.main == 0) --r.ticksLeft;
    out.lift = nextLift(out.lift, std::min(s->actualThrottle, powerLimit(s->maintenance.loops[1])), axes.y > 0);

    // Jets are on or off. Integrate each full-power fine pulse within this tick.
    const double duty = c.fine ? .2 : 1.;
    out.jets = {jet(axes.x, duty), axes.y < 0 ? -1. : 0., main ? 0. : jet(axes.z, duty)};
}

// Slew within a five-degree cone. Limit the combined deflection so a
// diagonal command cannot exceed the mechanical stop or add thrust.
static Vec swivel(Vec axis, Vec current, Vec command, double sensitivity) {
    const double limit = std::sin(5 * rad);
    Vec target = vec_scale(command, (limit * sensitivity / std::max(1., length(command))));
    Vec lateral = vec_sub(current, vec_scale(axis, dot(current, axis)));
    Vec change = vec_sub(target, lateral);
    const double step = limit * dt / .125;
    const double distance = length(change);
    lateral = distance <= step ? target : vec_add(lateral, vec_scale(change, (step / distance)));
    return vec_add(lateral, vec_scale(axis, std::sqrt(1 - dot(lateral, lateral))));
}

struct Burn {
    Vec force{}, torque{};
};

static Burn vectorThrust(State *s, Vec command, double sensitivity, double mainN, double liftN) {
    Burn burn{};
    // Keep steering sense when the exhaust is redirected forward. During
    // spool-down the outgoing thrust still has its original sign.
    const bool reverse = mainN < 0 || (mainN == 0 && s->reverser.reverseSelected);
    for (int i = 0; i < 2; ++i) {
        const double side = i ? 1 : -1;
        auto &pod = s->nozzles[i];
        // Common deflection pitches both pairs. Opposite deflections roll
        // the mains or yaw the lift bells without translating the ship.
        Vec main{command.y, -command.x + side * command.z, 0};
        Vec lift{command.z, 0, -command.x - side * command.y};
        pod.main = swivel(forward, pod.main, reverse ? vec_scale(main, -1) : main, sensitivity);
        pod.lift = swivel(up, pod.lift, lift, sensitivity);
        Vec drive = vec_scale(pod.main, (.5 * mainN)), raise = vec_scale(pod.lift, (.5 * liftN));
        burn.force = vec_add(vec_add(burn.force, drive), raise);
        // MF-10 gimbal pivot offsets in metres from the centre of mass. The
        // straight main thrust lines are trimmed to pass at centre height.
        burn.torque = vec_add(vec_add(burn.torque, cross({side * 4.46, 0, 2.71}, drive)), cross({side * 3.12, -1.13, 0}, raise));
    }
    return burn;
}

// Count the main and lift engines separately from any jets opposing them.
// One full steering axis costs as much as one manoeuvring jet.
static double burnFuel(State *s, double mainN, double liftN, Vec deltaRate) {
    if (unlimited(s->job)) return 1;
    const auto &type = s->ship.type;
    auto total = [](Vec v) { return std::abs(v.x) + std::abs(v.y) + std::abs(v.z); };
    const double force = std::abs(mainN) + liftN + type.jetN * total(s->output.jets);
    const double impulse = force * dt + total(deltaRate) * type.jetN / type.angularAccel;
    if (impulse == 0) return 1;
    const double requested = impulse / exhaustSpeed;
    const double used = std::min(s->fuelKg, requested);
    s->fuelKg -= used;
    if (s->fuelKg == 0) {
        s->power.starter = 0;
        s->ground.engines = false;
    }
    s->ship.massKg -= used;
    return used / requested;
}

// A restrained torso pivots about the hips. The seat cushions vertical impulses.
// Use the change in velocity felt over this tick so even a one-tick stop has weight.
static SeatedBody sway(SeatedBody body, uint64_t tick, Vec deltaV = {}, bool harness = false) {
    // Small differences in bracing on each bump, repeatable on replay. No idle shake.
    if (length(deltaV) > .06) {
        uint32_t seed = uint32_t(tick) * 2654435761u;
        double brace = double(seed >> 16) / 65535. - .5;
        deltaV = vec_scale(rotate(turn(vec_scale(up, (.08 * brace))), deltaV), (1 + .1 * brace));
    }
    double impulse = length(deltaV);
    if (impulse > 3) deltaV = vec_scale(deltaV, (3 / impulse));
    // A spring and damper return the torso to the seat back. The harness limits lean.
    body.rate = vec_add(vec_sub(body.rate, vec_scale((vec_add(vec_scale(body.lean, 225), vec_scale(body.rate, 24))), dt)), vec_scale(cross(deltaV, up), .52));
    body.lean = vec_add(body.lean, vec_scale(body.rate, dt));
    constexpr double limit = 2.5 * rad;
    double angle = length(body.lean);
    if (angle > limit) {
        Vec axis = vec_scale(body.lean, (1 / angle));
        body.lean = vec_scale(axis, limit);
        body.rate = vec_sub(body.rate, vec_scale(axis, dot(body.rate, axis)));
    }
    // A cushion resists positive loads. Under negative load the straps
    // take up slack first, then pull tight. Gravity is common to both bodies.
    bool lifting = harness && (body.compression < 0 || (body.compression == 0 && deltaV.y < 0));
    double tension = lifting ? 34 * body.compression + 650 * std::min(0.,body.compression+.019)
                             : 400 * body.compression;
    body.compressionRate += (lifting ? 1. : .3) * deltaV.y -
                            (tension + (lifting ? 16 : 30) * body.compressionRate) * dt;
    body.compression += body.compressionRate * dt;
    double limitDown = harness ? -.038 : -.016;
    if (body.compression < limitDown || body.compression > .016) {
        body.compression = std::clamp(body.compression, limitDown, .016);
        body.compressionRate = 0;
    }
    return body;
}

double bladeTravel(int ticks) {
    double t = double(std::min(ticks, 2 * wipeStroke - ticks)) / wipeStroke;
    return t * t * (3 - 2 * t);
}

static void wetGlass(Windscreen *glass, double rain, int before, int after) {
    // Store film on the glass so a skipped frame cannot miss a blade pass.
    double change = dt * (rain * .72 - (1 - rain) * .21);
    glass->wet = std::clamp(glass->wet + change, 0., 1.);
    double a = bladeTravel(before), b = bladeTravel(after);
    for (size_t i = 0; i < glass->arc.size(); ++i) {
        double angle = (i + .5) / glass->arc.size();
        bool wiped = angle >= std::min(a, b) && angle <= std::max(a, b);
        glass->arc[i] = wiped ? 0 : std::clamp(glass->arc[i] + change, 0., 1.);
    }
}

static void electrical(State *s, const Controls &c) {
    auto &p = s->power;
    const bool seated = !inBay(*s) && !s->phone.held;
    const Clicks clicks = seated ? c.clicks : Clicks{};
    if (clicks[size_t(Switch::Battery)]) p.battery = !p.battery;
    if (clicks[size_t(Switch::Feed)]) p.feed = !p.feed;
    if (clicks[size_t(Switch::Coolant)]) p.coolant = !p.coolant;
    if (clicks[size_t(Switch::Avionics)]) p.avionics = !p.avionics;
    p.starting = seated && (c.heldButton == Switch::Start || clicks[size_t(Switch::Start)]);
    p.stopping = seated && (c.heldButton == Switch::Stop || clicks[size_t(Switch::Stop)]);

    const bool live = busLive(*s);
    p.pressure = std::clamp(p.pressure + (live && p.feed && hasFuel(*s) ? 1 : -2), 0, primeTicks);
    p.flow = std::clamp(p.flow + (live && p.coolant ? 1 : -2), 0, flowTicks);
    // The contactor holds itself closed once the starter reaches full speed.
    // Releasing early lets it wind down. Low flow trips a running cell.
    if (p.stopping || !live || !hasFuel(*s) || p.pressure < primeTicks*3/4 || p.flow < flowTicks*3/4)
        p.starter = 0;
    else if (!cellOnline(*s))
        p.starter = std::clamp(p.starter + (p.starting ? 1 : -2), 0, startTicks);
    if (!cellOnline(*s)) s->ground.engines = false;
}

static Cockpit operate(const State &s, const Controls &input) {
    auto clicks = input.clicks;
    auto cab = s.cockpit;
    if (clicks[size_t(Switch::HoldCamera)]) cab.freightCamera = FreightCamera::Hold;
    if (clicks[size_t(Switch::RearCamera)]) cab.freightCamera = FreightCamera::Rear;
    if (clicks[size_t(Switch::DockCamera)]) cab.freightCamera = FreightCamera::Dock;
    if (clicks[size_t(Switch::Taxi)]) cab.steering = Steering::Taxi;
    if (clicks[size_t(Switch::Rcs)]) cab.steering = Steering::Rcs;
    if (clicks[size_t(Switch::Gimbal)]) cab.steering = Steering::Gimbal;
    if (clicks[size_t(Switch::Cabin)]) cab.cabinLight = !cab.cabinLight;
    if (clicks[size_t(Switch::Hazards)]) cab.hazards = !cab.hazards;
    if (clicks[size_t(Switch::Nav)]) cab.nav = !cab.nav;
    if (clicks[size_t(Switch::Beacon)]) cab.beacon = !cab.beacon;
    if (clicks[size_t(Switch::Strobe)]) cab.strobe = !cab.strobe;
    int adjust = int(clicks[size_t(Switch::Warmer)]) - int(clicks[size_t(Switch::Cooler)]);
    cab.setC = std::clamp(cab.setC + adjust, 16, 28);
    if (busLive(s)) cab.insideC += (cab.setC - cab.insideC) * dt / 8;
    // Outside is the roof skin in vacuum. Approximate radiative equilibrium
    // with a 200 K shaded floor and a 390 K sun-facing surface.
    const Vec sun = sunDirection(s.solar);
    double exposure = directSun(s, sun) ? std::max(0., dot(rotate(s.attitude, up), sun)) : 0;
    constexpr double shaded = 200., sunlit = 390.;
    double radiation = std::lerp(std::pow(shaded, 4), std::pow(sunlit, 4), exposure);
    double skin = std::sqrt(std::sqrt(radiation)) - 273.15;
    cab.outsideC += (skin - cab.outsideC) * dt / 45;

    if (clicks[size_t(Switch::Head)]) cab.headlights = !cab.headlights;
    if (clicks[size_t(Switch::Flood)]) cab.floods = !cab.floods;
    if (clicks[size_t(Switch::Glovebox)]) cab.gloveboxOpen = !cab.gloveboxOpen;
    if (s.phase == Phase::Flying && clicks[size_t(Switch::Gear)]) cab.gearUp = !cab.gearUp;
    if (!busLive(s)) {
        if (double rain = rainfall(s); rain > 0 || cab.glass.wet > 0)
            wetGlass(&cab.glass, rain, cab.wipeTicks, cab.wipeTicks);
        return cab;
    }
    cab.coverTicks = std::clamp(cab.coverTicks + (cab.gloveboxOpen ? 1 : -1), 0, coverTravel);
    cab.tint = std::clamp(cab.tint + input.tintDelta, 0., 1.);
    if (input.wiperSteps || clicks[size_t(Switch::WipeMode)]) {
        int mode = int(cab.wiper);
        if (clicks[size_t(Switch::WipeMode)]) mode = (mode + 1) % 4;
        cab.wiper = Wiper(std::clamp(mode + input.wiperSteps, 0, 3));
        cab.intervalTicks = 0;
    }
    if (cab.intervalTicks > 0) --cab.intervalTicks;
    bool repeat = cab.wiper != Wiper::Off && !cab.intervalTicks;
    if (!cab.wipeTicks && (repeat || clicks[size_t(Switch::Wipe)])) cab.wipeTicks = 2 * wipeStroke;
    if (cab.wipeTicks) {
        cab.wipeTicks = std::max(0, cab.wipeTicks - (cab.wiper == Wiper::Fast ? 2 : 1));
        cab.sweptTicks = std::min(wipeStroke, std::max(cab.sweptTicks, 2 * wipeStroke - cab.wipeTicks));
        if (!cab.wipeTicks && cab.wiper == Wiper::Interval) cab.intervalTicks = int(4 / dt);
    }
    if (double rain = rainfall(s); rain > 0 || cab.glass.wet > 0)
        wetGlass(&cab.glass, rain, s.cockpit.wipeTicks, cab.wipeTicks);
    cab.retractionTicks = std::clamp(cab.retractionTicks + (cab.gearUp ? 1 : -1), 0, gearTravel);
    return cab;
}

void updateLook(State *s, const Controls &c) {
    // Presets move the same head as free look. The next drag starts here.
    if (c.pilotView && s->ground.place == Place::Pilot && !s->phone.held) {
        switch (*c.pilotView) {
        case PilotView::Forward: s->cabLook = {}; break;
        case PilotView::Overhead: s->cabLook = {0, -1.23}; break;
        case PilotView::Throttle: s->cabLook = {-1.01, .586, 2.4}; break;
        case PilotView::Computer: s->cabLook = {1.375, .202, 3}; break;
        }
    }
    lookAround(&s->cabLook, c, false, driving(*s), s->phase, s->ground.place == Place::Foot);
    lookAround(&s->orbit, c, true, driving(*s), s->phase);
}

static void ventCargo(State *s) {
    for (auto &p : s->bay.pallets) {
        if (!p.leaking || p.lostGasKg >= gasKg) continue;
        double loss = std::min(gasKg - p.lostGasKg, gasKg * dt / blowdownSeconds);
        p.lostGasKg += loss;
        if (p.support == Support::Ship) s->ship.massKg -= loss;
    }
}

static double gripAxis(double keyboard, const Clicks &pressed, Switch positive, Switch negative) {
    return std::clamp(keyboard + pressed[size_t(positive)] - pressed[size_t(negative)], -1., 1.);
}

static void moveLooseLoads(State *s, Vec acceleration, Vec previousRate, double previousChair) {
    if (!clampedCargo(s->ground))
        rollCargo(&s->bay, double(s->ground.clamp.travel)/clampTicks, acceleration, dt);
    moveDrinks(s,acceleration,previousRate,previousChair);
}

State update(State s, Controls c) {
    if (s.training.session != Session::Off) {
        train(&s, c);
        c = {};
    }
    if (!s.district.active) ventCargo(&s);
    if ((s.wash.active || (c.serviceBay && canService(s))) && !c.restart) {
        service(&s, c);
        return s;
    }
    s.thrustKeys = s.rotationKeys = {};
    const double previousChair = chairAngle(s);
    if (!s.district.active) actuateCovers(&s.maintenance);
    ++s.tick;
    if (c.restart || (c.reset && s.district.active)) {
        auto fresh = s.district.active ? quarters() : newGame(s.content);
        fresh.phone.licence.holder = s.phone.licence.holder;
        fresh.tick = s.tick;
        return fresh;
    }
    if (c.reset && s.ground.start != DispatchStart::None) {
        auto fresh = s.ground.start == DispatchStart::FlightDeck ? newGame(s.content) :
                     s.ground.start == DispatchStart::StaffEntrance ? warehouseStart(s.content) : opening(s.content);
        fresh.tick = s.tick;
        fresh.solar = s.solar;
        fresh.phone.licence = s.phone.licence;
        fresh.training.passed = s.training.passed;
        return fresh;
    }
    if (c.setWeather && s.body == practice) s.weather = *c.setWeather;
    if (c.setWind && s.body == practice) s.wind = *c.setWind;
    if (c.setSun)
        s.solar = *c.setSun;
    else if (s.solar.cycling)
        s.solar.hour = std::fmod(s.solar.hour + dt * 24 / 60, 24.);
    // Momentary controls spring back to neutral. Never cancel momentum or rotation.
    if (s.pilot.unconsciousTicks > 0) c = {.center = true, .reset = c.reset};
    usePhone(&s, c.phone);
    auto &player = s.player;
    player.phoneLift = std::clamp(player.phoneLift + (s.phone.held ? 1 : -1), 0, phoneTicks);
    // Keep the scanner aligned with the eye. Otherwise move the handset
    // out of the sight line while the player looks around on foot.
    bool aside = s.phone.held && s.ground.place == Place::Foot && c.look;
    player.phoneAside = scanning(s.phone) ? 0 : std::clamp(player.phoneAside + (aside ? 1 : -1), 0, glanceTicks);
    if (player.move.remaining) {
        --player.move.remaining;
        if (!player.move.remaining) player.move = {};
    }
    // Reading a job frees the pointer. Engines and inertia still work.
    if (s.phone.held) {
        c.center = true;
        c.mouseX = c.mouseY = c.wheel = 0;
        c.swapMode = false;
        if (s.ground.place != Place::Foot) {
            c.panX = c.panY = c.zoomWheel = 0;
            c.recenterView = c.look = false;
        }
    }
    if (s.phase != Phase::Crashed) {
        updateLook(&s, c);
        useTrainingPC(&s, c);
        if (s.district.active) {
            runDistrict(&s, c);
        } else {
            electrical(&s, c);
            groundControls(&s, c);
            handleFreight(&s, c);
        }
        Place before = s.ground.place;
        Vec feet = s.ground.feet;
        walk(&s, c);
        bool deploy = s.cockpit.hudSelected && s.ground.place == Place::Pilot && !player.move.remaining;
        s.cockpit.hudTravel = std::clamp(s.cockpit.hudTravel + (deploy ? 1 : -1), 0, combinerTicks);
        moveLeads(&s);
        if (before != s.ground.place) {
            player.step = {};
            if (before == Place::Forklift || s.ground.place == Place::Forklift) return s;
            c = {.center = true};
        }
        if (before == Place::Foot && s.ground.place == Place::Foot) {
            Vec delta = vec_sub(s.ground.feet, feet);
            delta.y = 0;
            double distance = length(delta);
            player.stride = std::fmod(player.stride + distance * (360 * rad / 1.42), 360 * rad);
            Vec direction = distance > 0 ? unit(delta) : Vec{};
            player.step = vec_add(vec_scale(player.step, .88), vec_scale(direction, .12));
        }
    }
    if (s.district.active) return s;
    chargeTrucks(&s.bay, dt);
    // An empty seat cannot stop a truck halfway through a fall.
    for (Depot site : {Depot::Central, Depot::NorthRidge}) {
        auto &other = s.bay.pools[size_t(site)].spare;
        auto &lift = s.bay.lifts[size_t(site)];
        if (other && other->tip.angle && !onSide(*other)) {
            std::swap(lift,*other);
            s.bay = drive(s.bay, site, s.ground.clamp.travel > 0, 0, 0, 0, true, moon.surfaceG, dt);
            std::swap(lift,*other);
        }
        if (!lift.tip.angle || onSide(lift) || (driving(s) && site == nearestDepot(s.position))) continue;
        s.bay = drive(s.bay, site, s.ground.clamp.travel > 0, 0, 0, 0, true, moon.surfaceG, dt);
    }
    // Walking consumes the player's input, never the ship's simulation tick.
    if (s.ground.place == Place::Foot && s.ground.feet.z <= hatch) {
        c = {.center = true, .reset = c.reset};
    } else if (inBay(s) && s.phase != Phase::Crashed) {
        for (auto &o : s.maintenance.loops) circulate(&o, 0, false, dt);
        // The parked ship keeps accessory power when the pilot stands up.
        s.cockpit = operate(s, {});
        if (driving(s)) {
            const Depot site = nearestDepot(s.position);
            auto &lift = s.bay.lifts[size_t(site)];
            lift.travelSetting = std::clamp(lift.travelSetting + c.wheel, 1., 5.);
            lift.creep = c.fine;
            double speed = lift.truck.speed, heading = lift.truck.heading;
            const double liftSpeed = lift.liftSpeed;
            const double movingMass = carrying(s.bay, site) ? .25 : .08;
            const bool enabled = liftEnabled(s);
            auto moved = drive(s.bay, site, s.ground.clamp.travel > 0, enabled ? -c.thrustAxes.z : 0,
                               c.thrustAxes.x, enabled ? -c.rotation.y : 0,
                               c.thrustAxes.y > 0, moon.surfaceG, dt);
            auto &truck = moved.lifts[size_t(site)].truck;
            bool blockedHatch = s.ground.shutter.travel < doorTime && !hatchClear(moved, site);
            if (blockedHatch || (s.ground.airstair.travel && truck.position.z < hatch + swingReach + 3.2 &&
                                 std::abs(truck.position.x - stairX) < 1.8)) {
                moved = s.bay;
                for (auto &p : moved.pallets)
                    if (p.site == site && onForks(p, lift)) shock(&p, std::abs(speed));
                truck.speed = truck.torque = 0;
            }
            s.ship.massKg += deckKg(moved) - deckKg(s.bay);
            s.bay = moved;
            double angle = lift.truck.heading - heading;
            Vec deltaV = vec_sub(vec_add(vec_scale(right, (speed * std::sin(angle))),
                         vec_scale(forward, (lift.truck.speed - speed * std::cos(angle)))),
                         vec_scale(up, (movingMass * (lift.liftSpeed - liftSpeed))));
            s.rider = sway(s.rider, s.tick, deltaV);
        }
        moveLooseLoads(&s,vec_scale(up, s.body.surfaceG),{},previousChair);
        return s;
    }
    if (s.phase == Phase::Crashed) s.rider = sway(s.rider, s.tick);
    if (s.job == Job::Dispatch && s.phase == Phase::Crashed) {
        if (c.reset || s.tick - s.impactTick >= 360) {
            // The rescued pilot needs access to the training terminal at Central.
            auto retry = s.ground.start == DispatchStart::StaffEntrance || s.ground.start == DispatchStart::FlightDeck
                         ? warehouseStart(s.content) : opening(s.content);
            retry.phone.licence = s.phone.licence;
            if (retry.phone.licence.ship >= ShipRating::C) {
                retry.phone.licence.ship = ShipRating::T;
                retry.phone.licence.flightRevoked = true;
            }
            retry.phone.app = App::Licence;
            for (Lesson lesson : {Lesson::Forks, Lesson::Taxi})
                retry.training.passed[size_t(lesson)] = s.training.passed[size_t(lesson)];
            retry.tick = s.tick;
            retry.solar = s.solar;
            return retry;
        }
        return s;
    }
    if (c.reset) {
        if (s.job == Job::Transfer || s.job == Job::Approach)
            return transferStart(s.content, s.job == Job::Approach);
        State initial = s.job == Job::Orbit ? orbitalStart(s.tick, s.content) :
                        s.job == Job::Practice ? State{.content = s.content} : dispatch(s.content);
        initial.tick = s.tick;
        initial.phone.licence = s.phone.licence;
        initial.training.passed = s.training.passed;
        initial.mode = s.mode;
        initial.solar = s.solar;
        initial.weather = s.weather;
        initial.wind = s.wind;
        return initial;
    }
    if (s.phase == Phase::Crashed) return s;
    if (!s.phone.held && avionicsLive(s))
        for (auto tap : c.taps) operateComputer(&s, tap);
    const double startRetraction = gearRetraction(s.cockpit);
    s.cockpit = operate(s, s.phone.held ? Controls{} : c);
    const double retraction = gearRetraction(s.cockpit);
    const Steering steering = s.cockpit.steering;
    const bool taxiMode = steering == Steering::Taxi && s.phase == Phase::Parked;
    // Physical keys share the same inputs as the keyboard. Apply the
    // grip controls after the taxi mapping so LIFT never operates a brake.
    Clicks pressed = s.phone.held ? Clicks{} : c.clicks;
    if (pressed[size_t(Switch::Fine)]) s.cockpit.fineLatched = !s.cockpit.fineLatched;
    c.fine |= s.cockpit.fineLatched;
    c.toggleReverser |= pressed[size_t(Switch::Reverse)];
    if (!s.phone.held && momentaryFlightKey(c.heldButton)) pressed[size_t(c.heldButton)] = true;
    const bool pedalBrake = !s.ground.engines && pressed[size_t(Switch::LeftPedal)];
    s.ground.serviceBrake = !s.ground.engines && (c.thrustAxes.y > 0 || pedalBrake);
    if (s.ground.engines)
        c.rotation.y = gripAxis(c.rotation.y, pressed, Switch::LeftPedal, Switch::RightPedal);
    s.rotationKeys = c.rotation;
    if (!s.ground.engines) {
        // WASD and the arrows move the same two-axis stick during taxi.
        if (taxiMode) {
            c.rotation.x -= c.thrustAxes.z;
            c.rotation.z -= c.thrustAxes.x;
        }
        c.thrustAxes = {};
        c.toggleReverser = false;
        s.output = {};
    }
    s.thrustKeys = {gripAxis(c.thrustAxes.x, pressed, Switch::Starboard, Switch::Port),
                    gripAxis(c.thrustAxes.y, pressed, Switch::Lift, Switch::Down),
                    gripAxis(c.thrustAxes.z, pressed, Switch::Aft, Switch::Main)};
    if (s.ground.engines) c.thrustAxes = s.thrustKeys;
    s.fine = c.fine;
    s.throttle = std::clamp(s.throttle + c.wheel * (c.fine ? .01 : .05), 0., 1.);
    // A return to zero via different wheel steps can leave a rounding residue.
    if (s.throttle < 1e-10) s.throttle = 0;
    const Rotation startAttitude = s.attitude;
    const Vec startRate = s.rate;
    const Vec startVelocity = s.velocity;
    const Vec command = aim(&s, c);
    s.ground.taxiStick = taxiMode && busLive(s) ? Stick{std::clamp(-command.z, -1., 1.),
                                         std::clamp(-command.x, -1., 1.)} : Stick{};
    const auto &type = s.ship.type;
    if (s.body == moon && s.phase == Phase::Flying &&
        followCollar(&s, busLive(s) && !s.phone.held && c.clicks[size_t(Switch::Dock)])) {
        // The contact interlock cuts thrust. The levers and reverser still move.
        c.thrustAxes = {};
        s.output = {};
        fireEngines(&s, c);
        for (auto &o : s.maintenance.loops) circulate(&o, 0, false, dt);
        s.load = 0;
        s.rider = sway(s.rider, s.tick);
        s.pilot = feelLoad(s.pilot, {});
        Vec forceAccel = vec_sub(vec_scale(vec_sub(s.velocity, startVelocity), (1/dt)), flightGravity(s.position,s.body,s.tick));
        moveLooseLoads(&s,rotate(Rotation{s.attitude.w,vec_scale(s.attitude.v, -1)}, forceAccel),startRate,previousChair);
        return s;
    }
    fireEngines(&s, c);
    auto &out = s.output;
    const double mainN = out.main * (out.main < 0 ? type.reverseN : type.mainN);
    const double liftN = out.lift * type.liftN;
    const double sensitivity = c.fine ? .2 : 1;
    const bool vectoring = steering == Steering::Gimbal && s.ground.engines;
    const Burn burn = vectorThrust(&s, vectoring ? command : Vec{}, sensitivity, mainN, liftN);
    const Vec force = vec_add(vec_scale(out.jets, type.jetN), burn.force);
    Vec rcsDelta{};
    if (steering == Steering::Rcs && s.ground.engines && s.phase == Phase::Flying)
        rcsDelta = vec_scale(command, (type.angularAccel * dt * sensitivity));
    // Share a partial last burn across translation and steering.
    const double mass = s.ship.massKg;
    const double fraction = burnFuel(&s, mainN, liftN, rcsDelta);
    out.main *= fraction;
    out.lift *= fraction;
    out.jets = vec_scale(out.jets, fraction);
    out.steering = vec_scale(rcsDelta, (fraction / (type.angularAccel * dt)));
    circulate(&s.maintenance.loops[0], std::abs(out.main), s.ground.engines, dt);
    circulate(&s.maintenance.loops[1], out.lift, s.ground.engines, dt);
    if (s.body == moon && (out.lift > 0 || out.main != 0)) scatterDust(&s);
    // Equal principal moments with a squared radius of gyration of 12 m².
    // The landing gear resists torque while parked.
    Vec delta{};
    if (s.phase == Phase::Flying)
        delta = vec_scale((vec_add(rcsDelta, vec_scale(burn.torque, (dt / (mass * 12))))), fraction);
    s.attitude = compose(s.attitude, turn(vec_scale((vec_add(s.rate, vec_scale(delta, .5))), dt)));
    s.rate = vec_add(s.rate, delta);
    Vec seatAccel = vec_scale(force, (fraction / mass));
    Vec applied = rotate(s.attitude, seatAccel);
    const Vec down = flightGravity(s.position, s.body, s.tick - 1);
    if (s.phase == Phase::Parked && dot(vec_add(applied, down), s.position) <= 0) {
        const bool rolling = s.ground.gear.speed != 0;
        if (taxiMode || rolling || s.ground.gear.steering ||
            std::abs(s.ground.gear.wheels[0].rate) > .0001)
            taxi(&s, applied);
        if (rolling && !s.ground.gear.speed) sequenceRoute(&s);
        Vec deltaV = rotate(Rotation{s.attitude.w,vec_scale(s.attitude.v, -1)}, vec_sub(s.velocity, startVelocity));
        s.rider = sway(s.rider, s.tick, deltaV);
        moveLooseLoads(&s,vec_add(vec_scale(up, s.body.surfaceG), vec_scale(deltaV, (1/dt))),startRate,previousChair);
        s.pilot = feelLoad(s.pilot, vec_scale(up, s.load));
        return s;
    }
    s.phase = Phase::Flying;
    s.ground.taxiStick = {};
    s.ground.gear = {};
    // Push towards the wind speed along the gust. Bound the response so
    // even a fast pass through the atmosphere leaves steering authority.
    Vec wind = localWind(s);
    double speed = length(wind);
    if (speed > .001) {
        Vec along = vec_scale(wind, (1 / speed));
        double slip = std::clamp(speed - dot(s.velocity, along), -speed, speed);
        Vec push = vec_scale(along, (slip * .055));
        applied = vec_add(applied, push);
        seatAccel = vec_add(seatAccel, rotate(Rotation{s.attitude.w, vec_scale(s.attitude.v, -1)}, push));
    }
    const Vec a = vec_add(applied, down);
    s.load = length(seatAccel) / g;
    s.pilot = feelLoad(s.pilot, vec_scale(seatAccel, (1 / g)));

    // Velocity Verlet for inverse-square gravity, constant applied force over one tick.
    const Vec next = vec_add(vec_add(s.position, vec_scale(s.velocity, dt)), vec_scale(a, (.5 * dt * dt)));
    const double radius = s.body.radius;
    bool obstacle = hitsDepot(s.position, next, s.body) || blockedByTerminal(s, next);
    // All terrain lies within 5 km of the reference sphere.
    if (!obstacle && (altitude(next, s.body)>5000 || clearance(next, s.body) + retraction > 0)) {
        // Gravity accelerates the ship and pilot together.
        s.rider = sway(s.rider, s.tick, vec_scale(seatAccel, dt), true);
        moveLooseLoads(&s,seatAccel,startRate,previousChair);
        s.velocity = vec_add(s.velocity, vec_scale((vec_add(vec_add(a, applied), flightGravity(next, s.body, s.tick))), (.5 * dt)));
        Vec previous = s.position;
        s.position = next;
        if (s.body == moon) stationContact(&s, previous, startAttitude);
        if (s.phase == Phase::Crashed) return s;
        updateOrigin(&s);
        sequenceRoute(&s);
        return s;
    }

    // Locate first gear contact within the tick so a late burn cannot hide a crash.
    double lo = 0, hi = dt;
    for (int i = 0; !obstacle && i < 18; ++i) {
        double t = (lo + hi) * .5;
        double gap = clearance(vec_add(vec_add(s.position, vec_scale(s.velocity, t)), vec_scale(a, (.5 * t * t))), s.body);
        if (gap + std::lerp(startRetraction, retraction, t / dt) > 0)
            lo = t;
        else
            hi = t;
    }
    Vec normal = unit(vec_add(vec_add(s.position, vec_scale(s.velocity, hi)), vec_scale(a, (.5 * hi * hi))));
    Vec impact = vec_add(s.velocity, vec_scale(a, hi));
    s.impactSink = -dot(impact, normal);
    // A straight rolling touchdown spins up the wheels. Side slip and
    // rotation still load the legs, including the outboard wheel pairs.
    Vec rolling{};
    Vec tangent = cross(normal, cross(rotate(s.attitude, forward), normal));
    if (length(tangent) > .99 && length(s.rate) < .08) {
        Vec along = unit(tangent);
        double speed = dot(impact, along);
        if (speed > 0 && speed <= 12) rolling = vec_scale(along, speed);
    }
    s.impactDrift = length(vec_sub(vec_add(impact, vec_scale(normal, s.impactSink)), rolling));
    if (!obstacle) {
        double contactHeight = eyeHeight - std::lerp(startRetraction, retraction, hi / dt);
        s.position = vec_scale(normal, (radius + groundHeight(normal, s.body) + contactHeight));
        // Stop the turn at contact, which can occur partway through the tick.
        const Vec rate = vec_add(startRate, vec_scale(vec_sub(s.rate, startRate), (hi / dt)));
        s.attitude = compose(startAttitude, turn(vec_scale(vec_add(startRate, rate), (.5 * hi))));

        // Check the centre and all four feet against the same local surface.
        for (double x : {-type.gearHalfWidth, type.gearHalfWidth}) {
            for (double z : {-type.gearHalfLength, type.gearHalfLength}) {
                const Vec foot = vec_add(impact, rotate(s.attitude, cross(rate, {x, -contactHeight, z})));
                const double sink = -dot(foot, normal);
                s.impactSink = std::max(s.impactSink, sink);
                s.impactDrift = std::max(s.impactDrift, length(vec_sub(vec_add(foot, vec_scale(normal, sink)), rolling)));
            }
        }
    }
    s.impactTilt = tilt(s);
    Rotation toSeat{s.attitude.w, vec_scale(s.attitude.v, (-1))};
    Vec impactDelta = vec_sub(vec_scale(seatAccel, hi), rotate(toSeat, vec_sub(impact, rolling)));
    s.rider = sway(s.rider, s.tick, impactDelta);
    // A free rack slams into its stops. Tied down, it rides the oleos.
    for (auto &p : s.bay.pallets)
        if (p.support == Support::Ship) shock(&p, length(impactDelta) * (clampedCargo(s.ground) ? .32 : 1.));
    const bool locked = startRetraction == 0 && retraction == 0;
    bool safe = !obstacle && locked && s.impactSink <= safeSink && s.impactDrift <= safeDrift &&
                s.impactTilt <= safeTilt;
    s.collar = {};
    s.phase = safe ? Phase::Parked : Phase::Crashed;
    if (!safe) {
        s.output = {};
        s.primaryThrustRequested = false;
        s.pilot = {};
        s.phone.held = false;
        s.cabLook = s.orbit = {};
    }
    s.rate = {};
    s.velocity = safe ? rolling : Vec{};
    if (safe) moveLooseLoads(&s,vec_scale(impactDelta, (1/dt)),startRate,previousChair);
    s.ground.gear.speed = length(s.velocity);
    if (safe)
        for (auto &wheel : s.ground.gear.wheels) wheel.rate = -s.impactSink;
    s.stickX = s.stickY = 0;
    s.load = s.body.surfaceG / g;
    s.impactTick = s.tick;
    if (safe) {
        sequenceRoute(&s);
        recordLanding(&s, normal);
    }
    return s;
}
