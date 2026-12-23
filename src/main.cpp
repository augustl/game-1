#include "render.hpp"
#include "simulation.hpp"
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <stdexcept>
#include <cstdio>
#include <exception>
#include <functional>
#include <string_view>

static void captureMouse(Display &d, Overlay &ui, bool capture) {
    check(SDL_SetWindowRelativeMouseMode(d.window, capture));
    ui.captured = capture;
}

static bool poll(Display &d, Exchange &e, Overlay &ui, const State &shown) {
    Controls c;
    bool changed = false;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_EVENT_QUIT:
            return false;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            ui.paused = true;
            captureMouse(d, ui, false);
            c.center = true;
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (ui.paused || ui.help) break;
            if (shown.phone.held) {
                if (event.button.button != SDL_BUTTON_LEFT) break;
                int w, h;
                check(SDL_GetWindowSize(d.window, &w, &h));
                const double k = panelScale(w, h);
                c.phone =
                    phoneHit((event.button.x - w * .5) / k + 170, (event.button.y - h * .5) / k + 328);
                changed = true;
            } else if (shown.job != Job::Warehouse)
                captureMouse(d, ui, true);
            break;
        case SDL_EVENT_MOUSE_MOTION:
            if (ui.captured) {
                c.mouseX += event.motion.xrel;
                c.mouseY += event.motion.yrel;
                changed = true;
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            // One detent can arrive as several lines. Preserve fractional trackpad motion.
            c.wheel += std::clamp(event.wheel.y, -1.f, 1.f);
            changed = true;
            break;
        case SDL_EVENT_KEY_UP:
            changed = true;
            break;
        case SDL_EVENT_KEY_DOWN:
            if (event.key.repeat) break;
            changed = true;
            switch (event.key.scancode) {
            case SDL_SCANCODE_T:
                c.phone = PhoneAction::Toggle;
                break;
            case SDL_SCANCODE_ESCAPE:
                if (ui.help)
                    ui.help = false;
                else if (ui.captured) {
                    captureMouse(d, ui, false);
                    c.center = true;
                } else
                    ui.paused = !ui.paused;
                break;
            case SDL_SCANCODE_P:
                ui.paused = !ui.paused;
                ui.help = false;
                break;
            case SDL_SCANCODE_H:
                ui.help = !ui.help;
                break;
            case SDL_SCANCODE_V:
                if (!shown.pilot.unconsciousTicks) ui.down = !ui.down;
                break;
            case SDL_SCANCODE_F5:
                c.restart = true;
                ui = {};
                captureMouse(d, ui, false);
                break;
            case SDL_SCANCODE_R:
                c.reset = true;
                ui = {.captured = ui.captured};
                break;
            case SDL_SCANCODE_M:
                c.swapMode = true;
                break;
            case SDL_SCANCODE_X:
                c.toggleReverser = true;
                break;
            case SDL_SCANCODE_C:
                c.center = true;
                break;
            case SDL_SCANCODE_KP_PLUS:
            case SDL_SCANCODE_EQUALS:
                c.wheel += 1;
                break;
            case SDL_SCANCODE_KP_MINUS:
            case SDL_SCANCODE_MINUS:
                c.wheel -= 1;
                break;
            default:
                break;
            }
        }
    }
    const bool *key = SDL_GetKeyboardState(nullptr);
    c.thrustAxes = {double(key[SDL_SCANCODE_D] - key[SDL_SCANCODE_A]),
                    double(key[SDL_SCANCODE_SPACE] - key[SDL_SCANCODE_LCTRL]),
                    double(key[SDL_SCANCODE_S] - key[SDL_SCANCODE_W])};
    c.rotation = {double(key[SDL_SCANCODE_UP] - key[SDL_SCANCODE_DOWN]),
                  double(key[SDL_SCANCODE_Q] - key[SDL_SCANCODE_E]),
                  double(key[SDL_SCANCODE_LEFT] - key[SDL_SCANCODE_RIGHT])};
    c.fine = key[SDL_SCANCODE_LSHIFT] || key[SDL_SCANCODE_RSHIFT];
    c.look = (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_RMASK) != 0;
    if (ui.paused || ui.help) c = {.center = true};
    send(e, c, changed, ui.paused || ui.help);
    return true;
}

// Reproducible GPU checks without taking control of the mouse.
static void smoke(Display &d) {
    State s = dispatch();
    render(d, prepare(s), {}, "pad.png");
    render(d, prepare(State{}), {}, "practice.png");
    // Exercise the same SDL key, pointer and window-to-device conversion as a player.
    auto phoneInput = [&](SDL_Event event, PhoneAction expected) {
        Exchange input;
        Overlay ui;
        check(SDL_PushEvent(&event));
        if (!poll(d, input, ui, s) || input.pending.phone != expected)
            throw std::runtime_error("Phone input missed its control");
        s = update(s, input.pending);
    };
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.scancode = SDL_SCANCODE_T;
    const SDL_Event toggle = event;
    phoneInput(toggle, PhoneAction::Toggle);
    render(d, prepare(s), {}, "phone.png");
    int w, h;
    check(SDL_GetWindowSize(d.window, &w, &h));
    event = {};
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = w * .5f + 75 * panelScale(w, h);
    event.button.y = h * .5f - 190 * panelScale(w, h);
    phoneInput(event, PhoneAction::Waybill);
    render(d, prepare(s), {}, "bill.png");
    event.button.y = h * .5f + 185 * panelScale(w, h);
    phoneInput(event, PhoneAction::None);
    phoneInput(toggle, PhoneAction::Toggle);
    if (!prepare(s).showNavigation) throw std::runtime_error("Phone did not return to the dock");
    render(d, prepare(s), {}, "cockpit.png");
    constexpr float scrollSteps[][2] = {{3, 1}, {-3, -1}, {.25f, .25f}};
    for (auto [amount, expected] : scrollSteps) {
        Exchange wheel;
        Overlay controls;
        SDL_Event scroll{};
        scroll.type = SDL_EVENT_MOUSE_WHEEL;
        scroll.wheel.y = amount;
        check(SDL_PushEvent(&scroll));
        if (!poll(d, wheel, controls, s) || wheel.pending.wheel != expected)
            throw std::runtime_error("Unexpected throttle wheel step");
    }
    render(d, prepare(update(s, {.thrustAxes = up})), {}, "throttle.png");
    render(d, prepare(update(s, {.mouseX = 180, .mouseY = 45, .look = true})), {}, "side.png");
    s = update(s, {.wheel = 20});
    for (int i = 0; i < 400; i++)
        s = update(s, {.thrustAxes = up});
    render(d, prepare(s, true), {.down = true}, "gear.png");

    Exchange input;
    Overlay ui;
    event = toggle;
    event.key.scancode = SDL_SCANCODE_X;
    check(SDL_PushEvent(&event));
    if (!poll(d, input, ui, s) || !input.pending.toggleReverser)
        throw std::runtime_error("Reverser input missed");
    auto approach = s;
    approach.velocity = {3, -1, -42};
    approach = update(approach, input.pending);
    render(d, prepare(approach), {}, "deploy.png");
    for (int i = 0; i < 119; ++i)
        approach = update(approach, {});
    approach = update(approach, {.thrustAxes = forward});
    render(d, prepare(approach), {}, "reverse.png");
    render(d, prepare(update(approach, {.thrustAxes = up - right, .wheel = -87, .fine = true})),
           {}, "jets.png");
    while (s.phase == Phase::Flying)
        s = update(s, {});
    render(d, prepare(s), {}, "impact.png");
    s = update(s, {.reset = true});
    render(d, prepare(s), {}, "cab.png");
    render(d, prepare(s, true), {.down = true}, "bay.png");
    render(d, prepare(update(s, {.phone = PhoneAction::Toggle})), {}, "shift.png");
    auto driveFor = [&](int ticks, Controls input) {
        for (int i = 0; i < ticks; ++i)
            s = update(s, input);
    };
    driveFor(180, {.thrustAxes = forward});
    render(d, prepare(s), {}, "forks.png");
    driveFor(220, {.thrustAxes = forward});
    render(d, prepare(s), {}, "mast.png");
    driveFor(230, {.rotation = up * (-1)});
    render(d, prepare(s), {}, "carrying.png");
    driveFor(690, {.thrustAxes = forward});
    render(d, prepare(s), {}, "sill.png");
    driveFor(510, {.thrustAxes = forward});
    render(d, prepare(s), {}, "hatch.png");
    render(d, prepare(s, true), {.down = true}, "hold.png");
    driveFor(250, {.rotation = up});
    render(d, prepare(s), {}, "secured.png");
    driveFor(220, {.thrustAxes = forward * (-1)});
    render(d, prepare(s), {}, "unloaded.png");
    render(d, prepare(s, true), {.down = true}, "loaded.png");
    s = dispatch();
    s.phone.seen = true;
    const auto ridge = turn(right * (-routeLength / moon.radius));
    s.attitude = ridge;
    s.position = ridge.apply({0, moon.radius + eyeHeight + 53, 175});
    s.phase = Phase::Flying;
    s.velocity = ridge.apply({0, -2, -53});
    s.fuelKg = dispatchFuelKg * .55;
    s.ship.massKg -= dispatchFuelKg - s.fuelKg;
    render(d, prepare(update(s, {})), {}, "approach.png");
    auto dry = s;
    dry.ship.massKg -= dry.fuelKg;
    dry.fuelKg = 0;
    render(d, prepare(update(dry, {.thrustAxes = up, .wheel = 20})), {}, "empty.png");
    s.position = destination() * (moon.radius + eyeHeight + 60);
    s.velocity = {};
    render(d, prepare(s, true), {.down = true}, "ridge.png");
    s.position = destination() * (moon.radius + eyeHeight + .001);
    s.velocity = destination() * -1;
    s = update(s, {});
    render(d, prepare(s), {}, "receipt.png");
    s = State{};
    s.throttle = 1;
    s.position.y += 70000;
    s.phase = Phase::Flying;
    s.load = 0;
    s.velocity.x = std::sqrt(g * practice.radius * practice.radius / s.position.y);
    s.attitude = turn(right * (-20 * rad));
    render(d, prepare(s), {}, "orbit.png");
    for (int i = 0; i < 16 * 120; ++i) {
        s = update(s, {.thrustAxes = forward});
        if (i == 13 * 120 - 1) render(d, prepare(s), {}, "tunnel.png");
    }
    render(d, prepare(s), {}, "blackout.png");
    if (!s.pilot.unconsciousTicks) throw std::runtime_error("Sustained burn did not cause blackout");
    render(d, prepare({}), {.help = true}, "help.png");

    // Warm up after the synchronous screenshot readbacks.
    for (int i = 0; i < 12; ++i)
        render(d, prepare({}), {});

    // Go through the same input exchange, worker, preparation and present as live play.
    Exchange e;
    std::jthread physics(simulate, std::ref(e));
    auto begin = Clock::now();
    send(e, {.thrustAxes = up, .wheel = 20}, true, false);
    bool presented = false;
    int samples = 0;
    double totalMs = 0;
    auto observed = Clock::time_point{};
    auto change = begin + std::chrono::milliseconds(50);
    int count = 0;
    while (Clock::now() - begin < std::chrono::seconds(1)) {
        SDL_PumpEvents();
        if (Clock::now() >= change) {
            // Alternate left and right thrust at 20 Hz while continuing to lift.
            send(e, {.thrustAxes = up + right * ((samples % 2 == 0) ? .2 : -.2)}, true, false);
            change = Clock::now() + std::chrono::milliseconds(50);
        }
        auto snap = readSnapshot(e);
        render(d, prepare(snap->state), {});
        ++count;
        if (snap->lastInput > observed) {
            observed = snap->lastInput;
            totalMs += std::chrono::duration<double, std::milli>(Clock::now() - observed).count();
            ++samples;
        }
        if (!presented && snap->state.phase == Phase::Flying) {
            std::printf(
                "Lift input to first present call completed: %.1f ms\n",
                std::chrono::duration<double, std::milli>(Clock::now() - snap->lastInput).count());
            presented = true;
        }
    }
    auto latest = readSnapshot(e);
    std::printf("One second: %d frames, %llu ticks, %llu late ticks\n", count,
                (unsigned long long)latest->state.tick, (unsigned long long)latest->lateTicks);
    if (samples > 0)
        std::printf("Mean input to present: %.1f ms over %d changes\n", totalMs / samples, samples);
    const auto &ship = latest->state.ship;
    const double expectedRise =
        .5 * (ship.type.liftN / ship.massKg - g) * std::pow(latest->state.tick * dt, 2);
    if (!presented || std::abs(altitude(latest->state.position, practice) - expectedRise) > .01)
        throw std::runtime_error("No liftoff during GPU check");
}

static void run(std::string_view option) {
    Display d;
    open(d);
    std::printf("GPU: %s\n", SDL_GetGPUDeviceDriver(d.gpu));
    if (option == "--smoke") return smoke(d);
    Exchange e;
    State start = option == "--practice" ? State{} : dispatch();
    if (option == "--forklift") start.job = Job::Warehouse;
    e.latest = std::make_shared<const Snapshot>(Snapshot{start, Clock::now()});
    Overlay ui;
    std::jthread physics(simulate, std::ref(e));
    auto lastInput = Clock::time_point{};
    auto shown = readSnapshot(e);
    bool restoreCapture = false;
    while (poll(d, e, ui, shown->state)) {
        auto snapshot = readSnapshot(e);
        if (!shown->state.phone.held && snapshot->state.phone.held) {
            restoreCapture = ui.captured;
            captureMouse(d, ui, false);
        }
        if (shown->state.phone.held && !snapshot->state.phone.held && restoreCapture && !ui.paused &&
            snapshot->state.phase != Phase::Crashed && snapshot->state.job == shown->state.job)
            captureMouse(d, ui, true);
        if (shown->state.job != Job::Warehouse && snapshot->state.job == Job::Warehouse) {
            ui.down = false;
            captureMouse(d, ui, false);
        }
        shown = snapshot;
        render(d, prepare(snapshot->state, ui.down), ui);
        if (snapshot->lastInput > lastInput) {
            lastInput = snapshot->lastInput;
            double ms = std::chrono::duration<double, std::milli>(Clock::now() - lastInput).count();
            SDL_LogDebug(SDL_LOG_CATEGORY_APPLICATION, "input to present %.2f ms", ms);
        }
    }
}

int main(int argc, char **argv) {
    try {
        check(SDL_Init(SDL_INIT_VIDEO));
        run(argc > 1 ? argv[1] : "");
        SDL_Quit();
        return 0;
    } catch (const std::exception &ex) {
        std::fprintf(stderr, "Flight playground: %s\n", ex.what());
        SDL_Quit();
        return 1;
    }
}
