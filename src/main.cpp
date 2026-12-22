#include "render.hpp"
#include "simulation.hpp"
#include <SDL3/SDL_main.h>
#include <stdexcept>
#include <cstdio>
#include <exception>
#include <functional>
#include <string_view>

static void captureMouse(Display &d, Overlay &ui, bool capture) {
    check(SDL_SetWindowRelativeMouseMode(d.window, capture));
    ui.captured = capture;
}

static bool poll(Display &d, Exchange &e, Overlay &ui) {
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
            if (!ui.paused && !ui.help) captureMouse(d, ui, true);
            break;
        case SDL_EVENT_MOUSE_MOTION:
            if (ui.captured) {
                c.mouseX += event.motion.xrel;
                c.mouseY += event.motion.yrel;
                changed = true;
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            c.wheel += event.wheel.y;
            changed = true;
            break;
        case SDL_EVENT_KEY_UP:
            changed = true;
            break;
        case SDL_EVENT_KEY_DOWN:
            if (event.key.repeat) break;
            changed = true;
            switch (event.key.scancode) {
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
                ui.down = !ui.down;
                break;
            case SDL_SCANCODE_R:
                c.reset = true;
                ui = {.captured = ui.captured};
                break;
            case SDL_SCANCODE_M:
                c.swapMode = true;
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
    State s;
    render(d, prepare(s), {}, "pad.png");
    for (int i = 0; i < 400; i++)
        s = update(s, {.thrustAxes = up});
    render(d, prepare(s, true), {.down = true}, "gear.png");
    while (s.phase == Phase::Flying)
        s = update(s, {});
    render(d, prepare(s), {}, "impact.png");
    s = State{};
    s.position.y += 70000;
    s.phase = Phase::Flying;
    s.load = 0;
    s.velocity.x = std::sqrt(g * radius * radius / s.position.y);
    s.attitude = turn(right * (-20 * rad));
    render(d, prepare(s), {}, "orbit.png");
    render(d, prepare({}), {.help = true}, "help.png");

    // Warm up after the synchronous screenshot readbacks.
    for (int i = 0; i < 12; ++i)
        render(d, prepare({}), {});

    // Go through the same input exchange, worker, preparation and present as live play.
    Exchange e;
    std::jthread physics(simulate, std::ref(e));
    auto begin = Clock::now();
    send(e, {.thrustAxes = up}, true, false);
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
    const double expectedRise = .5 * (liftThrust / mass - g) * std::pow(latest->state.tick * dt, 2);
    if (!presented || std::abs(altitude(latest->state.position) - expectedRise) > .01)
        throw std::runtime_error("No liftoff during GPU check");
}

static void run(bool verify) {
    Display d;
    open(d);
    std::printf("GPU: %s\n", SDL_GetGPUDeviceDriver(d.gpu));
    if (verify) return smoke(d);
    Exchange e;
    Overlay ui;
    std::jthread physics(simulate, std::ref(e));
    auto lastInput = Clock::time_point{};
    while (poll(d, e, ui)) {
        auto snapshot = readSnapshot(e);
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
        run(argc > 1 && std::string_view(argv[1]) == "--smoke");
        SDL_Quit();
        return 0;
    } catch (const std::exception &ex) {
        std::fprintf(stderr, "Flight playground: %s\n", ex.what());
        SDL_Quit();
        return 1;
    }
}
