#include "simulation.hpp"
#include <utility>

void send(Exchange *e, Controls c, bool changed, bool paused) {
    std::lock_guard guard(e->mutex);
    e->paused = paused;
    if (changed) e->lastInput = Clock::now();
    auto &p = e->pending;
    p.serviceBay |= c.serviceBay;
    p.foam = c.foam;
    p.rinse = c.rinse;
    p.thrustAxes = c.thrustAxes;
    p.rotation = c.rotation;
    // A look delta must never become a steering command on button release.
    if (p.look != c.look || c.center) p.mouseX = p.mouseY = 0;
    p.look = c.look;
    if (c.pilotView) {
        p.pilotView = c.pilotView;
        p.panX = p.panY = p.zoomWheel = 0;
        p.recenterView = p.orbit = false;
    }
    if (c.look || c.panX || c.panY || c.zoomWheel || c.recenterView) p.orbit = c.orbit;
    p.panX += c.panX;
    p.panY += c.panY;
    p.zoomWheel += c.zoomWheel;
    p.recenterView |= c.recenterView;
    if (c.setSun) p.setSun = c.setSun;
    if (c.setWeather) p.setWeather = c.setWeather;
    if (c.setWind) p.setWind = c.setWind;
    p.fine = c.fine;
    p.mouseX += c.mouseX;
    p.mouseY += c.mouseY;
    p.wheel += c.wheel;
    p.reset |= c.reset;
    p.restart |= c.restart;
    p.toggleReverser |= c.toggleReverser;
    p.serviceTouches.insert(p.serviceTouches.end(), c.serviceTouches.begin(), c.serviceTouches.end());
    p.taps.insert(p.taps.end(), c.taps.begin(), c.taps.end());
    p.clicks |= c.clicks;
    p.heldButton = c.heldButton;
    p.seat |= c.seat;
    p.tintDelta += c.tintDelta;
    p.wiperSteps += c.wiperSteps;
    if (c.phone != PhoneAction::None) p.phone = c.phone;
    p.swapMode ^= c.swapMode;
    p.center |= c.center;
}

std::shared_ptr<const Snapshot> readSnapshot(Exchange *e, Cues *sounds) {
    std::lock_guard guard(e->mutex);
    if (sounds) *sounds = std::exchange(e->sounds, Cues{});
    return e->latest;
}

static void step(Exchange *e, State *state, uint64_t late) {
    Controls c;
    Clock::time_point stamp;
    {
        std::lock_guard guard(e->mutex);
        if (e->paused) return;
        stamp = e->lastInput;
        c = e->pending;
        e->pending.serviceBay = false;
        e->pending.phone = PhoneAction::None;
        e->pending.toggleReverser = false;
        e->pending.clicks.reset();
        e->pending.seat = false;
        e->pending.taps.clear();
        e->pending.serviceTouches.clear();
        e->pending.tintDelta = 0;
        e->pending.wiperSteps = 0;
        e->pending.panX = e->pending.panY = e->pending.zoomWheel = 0;
        e->pending.recenterView = false;
        e->pending.pilotView.reset();
        e->pending.setSun.reset();
        e->pending.setWeather.reset();
        e->pending.setWind.reset();
        e->pending.mouseX = e->pending.mouseY = e->pending.wheel = 0;
        e->pending.swapMode = e->pending.center = e->pending.reset = e->pending.restart = false;
    }
    auto next = update(*state, c);
    auto sounds = soundCues(*state, next, c);
    *state = next;
    auto frame = std::make_shared<const Snapshot>(Snapshot{*state, Clock::now(), stamp, late});
    {
        std::lock_guard guard(e->mutex);
        collect(&e->sounds, sounds);
        frame.swap(e->latest);
    }
}

// Single-threaded hosts call this once per animation frame. Treat long gaps
// like system sleep in the worker so a suspended tab never replays minutes of input.
void simulateFrame(Exchange *e, double *remainder, double seconds) {
    if (e->paused) {
        *remainder = 0;
        return;
    }
    *remainder += seconds > .25 ? dt : seconds;
    if (*remainder < dt) return;
    auto state = e->latest->state;
    while (*remainder >= dt) {
        step(e, &state, 0);
        *remainder -= dt;
    }
}

void simulate(std::stop_token stop, Exchange *e) {
    constexpr auto period = std::chrono::round<Clock::duration>(std::chrono::duration<double>(dt));
    auto deadline = Clock::now();
    auto state = readSnapshot(e)->state;
    uint64_t late = 0;
    while (!stop.stop_requested()) {
        deadline += period;
        std::this_thread::sleep_until(deadline);
        auto now = Clock::now();
        if (now - deadline > period) ++late;
        if (now - deadline > std::chrono::milliseconds(250)) deadline = now; // System sleep
        step(e, &state, late);
    }
}
