#include "render.hpp"
#include "menu.hpp"
#include "transfer.hpp"
#include "station.hpp"
#include "freight.hpp"
#include "playback.hpp"
#include "simulation.hpp"
#include <SDL3/SDL_main.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif
#include <algorithm>
#include <span>
#include <stdexcept>
#include <cstdio>
#include <exception>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

static PointerHit windowHit(const Scene &scene, int w, int h, double x, double y) {
    const double k = panelScale(w,h);
    return pointerHit(scene,(x - w*.5)/k,(y - h*.5)/k);
}

static int windowMenuHit(Screen screen, int w, int h, double x, double y) {
    if (!w || !h) return -1;
    double scale = panelScale(w, h);
    return menuHit(screen, w / scale, h / scale, x / scale, y / scale);
}

static void fullscreen(Display *d) {
    if (!SDL_SetWindowFullscreen(d->window, !(SDL_GetWindowFlags(d->window) & SDL_WINDOW_FULLSCREEN)))
        SDL_Log("Could not switch fullscreen mode: %s", SDL_GetError());
}

// Return a choice only on Enter or on a click released over its original button.
static int menuInput(Display *d, Overlay *ui, const SDL_Event &event) {
    if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
        int count = buttonCount(ui->screen);
        switch (event.key.scancode) {
        case SDL_SCANCODE_UP: ui->selection = (ui->selection + count - 1) % count; break;
        case SDL_SCANCODE_DOWN: ui->selection = (ui->selection + 1) % count; break;
        case SDL_SCANCODE_KP_ENTER:
        case SDL_SCANCODE_RETURN: return ui->selection;
        default: break;
        }
    }
    bool motion = event.type == SDL_EVENT_MOUSE_MOTION;
    if (motion || ((event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP)
                   && event.button.button == SDL_BUTTON_LEFT)) {
        int w{}, h{};
        check(SDL_GetWindowSize(d->window, &w, &h));
        int hit = windowMenuHit(ui->screen, w, h, motion ? event.motion.x : event.button.x,
                                motion ? event.motion.y : event.button.y);
        if (hit >= 0) ui->selection = hit;
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) ui->pressed = hit;
        if (event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
            int pressed = ui->pressed;
            ui->pressed = -1;
            if (hit == pressed) return hit;
        }
    }
    return -1;
}

static bool pointing(const Overlay &ui, const State &s, const Scene &scene,
                     int w, int h, double x, double y) {
    if (ui.screen == Screen::Pause) return windowMenuHit(ui.screen, w, h, x, y) >= 0;
    if (ui.screen == Screen::Help || ui.drag || ui.scrubbing || !w || !h) return false;
    if (ui.dev) {
        const double k = panelScale(w,h);
        double u = x/k-devLeft(w/k), v = y/k;
        const bool compact = compactDevMenu(s.wash.active, s.ground.place, s.phone.held, s.phase);
        if (contains(devPanel(s.body,compact), u,v))
            return contains(devReset(s.body,compact), u,v) || (!compact &&
                   (solarHit(s.solar,u,v,false) || (s.body == moon ? contains(combinerKey, u,v) :
                    weatherHit(u,v) || windHit(u,v))));
    }
    if (s.wash.active)
        return !ui.dev && s.wash.hands && ui.camera == View::Cab && serviceHit(s,(2*x-w)/h,(h-2*y)/h).tool != Tool::None;
    if (!s.phone.held && (driving(s) || s.phase == Phase::Crashed || s.pilot.unconsciousTicks)) return false;
    return interactive(windowHit(scene,w,h,x,y));
}

static void releaseControls(Overlay *ui, Controls *c) {
    ui->drag = 0;
    ui->scrubbing = false;
    ui->knob = Switch::None;
    ui->heldButton = Switch::None;
    ui->detentMotion = 0;
    ui->stepped = false;
    c->center = true;
    c->mouseX = c->mouseY = 0;
}

static void selectPilotView(const State &shown, Overlay *ui, Controls *c, PilotView view) {
    if (shown.ground.place != Place::Pilot || shown.wash.active || shown.phone.held ||
        shown.pilot.unconsciousTicks || shown.phase == Phase::Crashed) return;
    if (momentaryFlightKey(ui->heldButton) || ui->knob == Switch::Throttle || ui->knob == Switch::Reverse)
        releaseControls(ui, c);
    ui->camera = View::Cab;
    c->pilotView = view;
    c->orbit = c->recenterView = false;
    c->panX = c->panY = c->zoomWheel = 0;
    if (ui->drag == SDL_BUTTON_RIGHT) ui->lookMotion = 5; // Releasing this drag is not a tap.
}

static Vec menuPoint(SDL_Window *window, double x, double y) {
    int w{}, h{};
    check(SDL_GetWindowSize(window, &w, &h));
    double scale = panelScale(w, h);
    return Vec{x / scale - devLeft(w / scale), y / scale, 0};
}

static bool poll(Display *d, Exchange *e, Overlay *ui, const State &outer) {
    const State &shown = controlledVehicle(outer);
    const bool school = outer.training.session != Session::Off;
    const bool compact = compactDevMenu(shown.wash.active, shown.ground.place, shown.phone.held, shown.phase);
    const bool desktop = school && &shown == &outer;
    Controls c{};
    c.orbit = ui->camera == View::Chase;
    bool changed = false;
    SDL_Event event{};
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            return false;
        if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
            ui->unfocused = true;
            ui->pressed = -1;
            releaseControls(ui, &c);
        }
        if (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED) ui->unfocused = false;
        if (ui->unfocused || c.clicks[size_t(Switch::SchoolPause)]) continue;
        const auto key = event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat
                             ? event.key.scancode : SDL_SCANCODE_UNKNOWN;
        if (key == SDL_SCANCODE_F11) {
            fullscreen(d);
            continue;
        }
        if (ui->screen == Screen::Help) {
            if (key == SDL_SCANCODE_ESCAPE || key == SDL_SCANCODE_F1) ui->screen = Screen::Play;
            continue;
        }
        if (ui->screen == Screen::Pause) {
            int choice = key == SDL_SCANCODE_ESCAPE ? 0 : menuInput(d, ui, event);
            if (choice == 1) {
                ui->screen = Screen::Title;
                return true;
            }
            if (choice == 0) {
                ui->screen = Screen::Play;
                ui->pressed = -1;
            }
            continue;
        }
        if (school && key == SDL_SCANCODE_ESCAPE) {
            releaseControls(ui, &c);
            c = {.center = true};
            c.clicks.set(size_t(Switch::SchoolPause));
            changed = true;
            continue;
        }
        if (desktop && key != SDL_SCANCODE_F1) {
            releaseControls(ui, &c);
            if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT) {
                int w{}, h{};
                check(SDL_GetWindowSize(d->window,&w,&h));
                auto hit = windowHit(prepare(outer),w,h,event.button.x,event.button.y).control;
                if (hit != Switch::None) {
                    if (hit != Switch::SchoolPause) ui->camera = View::Cab;
                    c.clicks.set(size_t(hit));
                    changed = true;
                }
            }
            continue;
        }
        if (school && (key == SDL_SCANCODE_T || key == SDL_SCANCODE_F || key == SDL_SCANCODE_F3 ||
                       key == SDL_SCANCODE_GRAVE || key == SDL_SCANCODE_F6 || key == SDL_SCANCODE_F5)) continue;
        switch (event.type) {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (shown.wash.active && !ui->dev) {
                if (shown.wash.hands && event.button.button == SDL_BUTTON_LEFT &&
                    ui->camera == View::Cab && !ui->drag) {
                    int w{}, h{};
                    check(SDL_GetWindowSize(d->window, &w, &h));
                    auto hit = serviceHit(shown, (2.*event.button.x-w)/h, (h-2.*event.button.y)/h);
                    if (hit.tool != Tool::None) c.serviceTouches.push_back(hit);
                    changed = true;
                }
                if (shown.wash.hands && event.button.button == SDL_BUTTON_RIGHT) ui->drag = SDL_BUTTON_RIGHT;
                break;
            }
            if (ui->scrubbing) break;
            if (ui->dev && !ui->drag) {
                auto p = menuPoint(d->window, event.button.x, event.button.y);
                if (contains(devPanel(shown.body,compact), p.x, p.y)) {
                    if (event.button.button == SDL_BUTTON_LEFT) {
                        if (contains(devReset(shown.body,compact), p.x,p.y)) {
                            releaseControls(ui, &c);
                            *ui = {};
                            c = {.center = true, .reset = true};
                            changed = true;
                            break;
                        }
                        if (compact) break;
                        ui->scrubbing = contains(solarTrack, p.x, p.y);
                        auto hit = solarHit(c.setSun.value_or(shown.solar), p.x, p.y, false);
                        if (hit) {
                            c.setSun = hit;
                            changed = true;
                        } else if (shown.body == moon && contains(combinerKey, p.x, p.y)) {
                            c.taps.push_back({NavKey::Combiner});
                            changed = true;
                        } else if (shown.body != practice) {
                            break;
                        } else if (auto weather = weatherHit(p.x, p.y)) {
                            c.setWeather = weather;
                            changed = true;
                        } else if (auto wind = windHit(p.x, p.y)) {
                            c.setWind = wind;
                            changed = true;
                        }
                    }
                    break;
                }
            }
            if (shown.wash.active) break;
            if (shown.phone.held && !(shown.ground.place == Place::Foot && event.button.button == SDL_BUTTON_RIGHT)) {
                if (ui->drag || event.button.button != SDL_BUTTON_LEFT) break;
                int w{}, h{};
                check(SDL_GetWindowSize(d->window, &w, &h));
                c.phone = windowHit(prepare(shown),w,h,event.button.x,event.button.y).phone;
                changed = true;
            } else if (!ui->drag && shown.phase != Phase::Crashed && !shown.pilot.unconsciousTicks) {
                if (event.button.button == SDL_BUTTON_LEFT && !driving(shown)) {
                    int w{}, h{};
                    check(SDL_GetWindowSize(d->window, &w, &h));
                    auto target = windowHit(prepare(shown,ui->camera),w,h,event.button.x,event.button.y);
                    if (target.tablet) {
                        c.taps.push_back(*target.tablet);
                        changed = true;
                        break;
                    }
                    auto hit = target.control;
                    if (hit == Switch::None && holdingPlug(shown.bay)) hit = Switch::DropPlug;
                    if (hit == Switch::None && inBay(shown)) break;
                    if (hit == Switch::None || hit == Switch::Throttle || hit == Switch::Tint ||
                        hit == Switch::WipeMode || hit == Switch::Gear || hit == Switch::Reverse) {
                        ui->drag = SDL_BUTTON_LEFT;
                        ui->knob = hit;
                    } else {
                        c.clicks.set(size_t(hit));
                        if (rearButton(hit, true) >= 0 || momentaryFlightKey(hit) || hit == Switch::Start || hit == Switch::Stop)
                            ui->heldButton = hit;
                        changed = true;
                    }
                } else if (event.button.button == SDL_BUTTON_RIGHT) {
                    c.orbit = ui->camera == View::Chase;
                    ui->drag = SDL_BUTTON_RIGHT;
                    ui->lookStart = event.button.timestamp;
                    ui->lookMotion = 0;
                }
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event.button.button == SDL_BUTTON_LEFT) {
                ui->scrubbing = false;
                ui->heldButton = Switch::None;
            }
            if (ui->drag && event.button.button == ui->drag) {
                if (ui->drag == SDL_BUTTON_RIGHT && ui->lookMotion <= 4 &&
                    event.button.timestamp - ui->lookStart <= SDL_MS_TO_NS(240)) {
                    if (shown.ground.place == Place::Pilot) selectPilotView(shown, ui, &c, PilotView::Forward);
                    else c.recenterView = true;
                }
                if (ui->knob == Switch::WipeMode && !ui->stepped) c.clicks.set(size_t(ui->knob));
                releaseControls(ui, &c);
                changed = true;
            }
            break;
        case SDL_EVENT_MOUSE_MOTION:
            if (shown.wash.active && !ui->dev) {
                if (shown.wash.hands && ui->drag != SDL_BUTTON_RIGHT) break;
                c.panX += event.motion.xrel;
                c.panY += event.motion.yrel;
                changed = true;
            } else if (ui->scrubbing) {
                auto p = menuPoint(d->window, event.motion.x, event.motion.y);
                c.setSun = solarHit(shown.solar, p.x, p.y, true);
                changed = true;
            } else if (ui->drag == SDL_BUTTON_RIGHT) {
                ui->lookMotion += std::abs(event.motion.xrel) + std::abs(event.motion.yrel);
                c.panX += event.motion.xrel;
                c.panY += event.motion.yrel;
                changed = true;
            } else if (ui->knob == Switch::WipeMode) {
                ui->detentMotion -= event.motion.yrel;
                int steps = int(ui->detentMotion / 28);
                ui->detentMotion -= steps * 28;
                ui->stepped |= steps != 0;
                c.wiperSteps += steps;
                changed = true;
            } else if (ui->knob == Switch::Gear || ui->knob == Switch::Reverse) {
                ui->detentMotion -= event.motion.yrel;
                bool raised = ui->knob == Switch::Gear ? shown.cockpit.gearUp : shown.reverser.reverseSelected;
                if (!ui->stepped && (raised ? ui->detentMotion < -18 : ui->detentMotion > 18)) {
                    c.clicks.set(size_t(ui->knob));
                    ui->stepped = changed = true;
                }
            } else if (ui->knob == Switch::Throttle) {
                // Two hundred pixels from idle to full. Fine control also scales the drag.
                c.wheel -= event.motion.yrel / 10.;
                changed = true;
            } else if (ui->knob == Switch::Tint) {
                c.tintDelta -= event.motion.yrel / 140.;
                changed = true;
            } else if (ui->drag) {
                c.mouseX += event.motion.xrel;
                c.mouseY += event.motion.yrel;
                changed = true;
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL: {
            if (ui->scrubbing) break;
            if (ui->dev && !ui->drag) {
                auto p = menuPoint(d->window, event.wheel.mouse_x, event.wheel.mouse_y);
                if (contains(devPanel(shown.body,compact), p.x, p.y)) break;
            }
            // One detent can arrive as several lines. Preserve fractional trackpad motion.
            double steps = std::clamp(event.wheel.y, -1.f, 1.f);
            if (ui->drag == SDL_BUTTON_RIGHT && steps) {
                c.zoomWheel += steps;
                ui->lookMotion = 5; // A wheel gesture cannot be a tap.
            } else
                c.wheel += steps;
            changed = true;
            break;
        }
        case SDL_EVENT_KEY_UP:
            changed = true;
            break;
        case SDL_EVENT_KEY_DOWN:
            if (event.key.repeat) break;
            changed = true;
            switch (event.key.scancode) {
            case SDL_SCANCODE_1: selectPilotView(shown, ui, &c, PilotView::Forward); break;
            case SDL_SCANCODE_2: selectPilotView(shown, ui, &c, PilotView::Overhead); break;
            case SDL_SCANCODE_3: selectPilotView(shown, ui, &c, PilotView::Computer); break;
            case SDL_SCANCODE_4: selectPilotView(shown, ui, &c, PilotView::Throttle); break;
            case SDL_SCANCODE_F6:
                if (shown.wash.active || canService(shown)) {
                    c.serviceBay = true;
                    releaseControls(ui, &c);
                    *ui = {};
                }
                break;
            case SDL_SCANCODE_F3:
            case SDL_SCANCODE_GRAVE:
                ui->dev = !ui->dev;
                releaseControls(ui, &c);
                break;
            case SDL_SCANCODE_T:
                ui->dev = false;
                releaseControls(ui, &c);
                c.phone = PhoneAction::Toggle;
                break;
            case SDL_SCANCODE_ESCAPE:
            case SDL_SCANCODE_F1:
                releaseControls(ui, &c);
                ui->dev = false;
                ui->selection = 0;
                ui->pressed = -1;
                ui->screen = key == SDL_SCANCODE_F1 ? Screen::Help : Screen::Pause;
                break;
            case SDL_SCANCODE_F:
                if (!shown.wash.active) ui->camera = View::Cab;
                c.seat = true;
                releaseControls(ui, &c);
                break;
            case SDL_SCANCODE_V:
                if (shown.ground.place == Place::Foot) break;
                if (ui->drag == SDL_BUTTON_RIGHT || ui->knob != Switch::None || momentaryFlightKey(ui->heldButton))
                    releaseControls(ui, &c);
                if (!shown.pilot.unconsciousTicks)
                    ui->camera = ui->camera == View::Cab ? View::Chase : View::Cab;
                break;
            case SDL_SCANCODE_F5:
                c.restart = true;
                releaseControls(ui, &c);
                *ui = {};
                break;
            case SDL_SCANCODE_M:
                c.swapMode = true;
                break;
            case SDL_SCANCODE_X:
                c.toggleReverser = true;
                break;
            case SDL_SCANCODE_C:
                c.clicks.set(size_t(shown.cockpit.steering == Steering::Rcs ? Switch::Gimbal : Switch::Rcs));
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
    if (ui->screen != Screen::Play) {
        send(e, {.center = true}, changed, true);
        return true;
    }
    if (desktop || c.clicks[size_t(Switch::SchoolPause)]) {
        releaseControls(ui, &c);
        send(e, c, changed, false);
        return true;
    }
    if (ui->unfocused) {
        // Keep single presses from before the switch, but release held axes and the wash lance.
        send(e, c, changed, false);
        return true;
    }
    const bool *key = SDL_GetKeyboardState(nullptr);
    c.thrustAxes = {double(key[SDL_SCANCODE_D] - key[SDL_SCANCODE_A]),
                    double(key[SDL_SCANCODE_SPACE] - key[SDL_SCANCODE_LCTRL]),
                    double(key[SDL_SCANCODE_S] - key[SDL_SCANCODE_W])};
    c.rotation = {double(key[SDL_SCANCODE_UP] - key[SDL_SCANCODE_DOWN]),
                  double(key[SDL_SCANCODE_Q] - key[SDL_SCANCODE_E]),
                  double(key[SDL_SCANCODE_LEFT] - key[SDL_SCANCODE_RIGHT])};
    c.fine = key[SDL_SCANCODE_LSHIFT] || key[SDL_SCANCODE_RSHIFT];
    if ((shown.phone.held && shown.ground.place != Place::Foot) || shown.pilot.unconsciousTicks ||
        shown.phase == Phase::Crashed || c.phone == PhoneAction::Toggle)
        releaseControls(ui, &c);
    if (shown.wash.active && !ui->dev && !c.reset) {
        auto buttons = SDL_GetMouseState(nullptr, nullptr);
        c.foam = buttons & SDL_BUTTON_RMASK;
        c.rinse = buttons & SDL_BUTTON_LMASK;
    }
    c.look = ui->drag == SDL_BUTTON_RIGHT;
    if (c.look || (inBay(shown) && c.thrustAxes != Vec{})) ui->heldButton = Switch::None;
    c.heldButton = ui->heldButton;
    send(e, c, changed, false);
    return true;
}

static int scenarioIndex(std::string_view option) {
    for (int i = 0; i < scenarioCount; ++i)
        if (scenarios[i].flag == option) return i;
    return -1;
}

static int pollTitle(Display *d, Overlay *ui) {
    SDL_Event event{};
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            return exitGame;
        if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) ui->pressed = -1;
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.scancode == SDL_SCANCODE_F11)
            fullscreen(d);
        if (ui->screen == Screen::Character) {
            auto &id = ui->character;
            if (event.type == SDL_EVENT_TEXT_INPUT) appendName(&id.name, event.text.text);
            int hit = -1;
            if (event.type == SDL_EVENT_KEY_DOWN) {
                auto key = event.key.scancode;
                if (key == SDL_SCANCODE_BACKSPACE && !id.name.empty()) id.name.pop_back();
                if (key == SDL_SCANCODE_LEFT || key == SDL_SCANCODE_RIGHT) {
                    int step = key == SDL_SCANCODE_LEFT ? -1 : 1;
                    id.look = (id.look + step + startShift) % startShift;
                    ui->selection = startShift;
                }
                if (key == SDL_SCANCODE_ESCAPE) hit = cancelCharacter;
                if (!event.key.repeat && (key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER))
                    hit = startShift;
            } else {
                hit = menuInput(d, ui, event);
            }
            if (hit < 0) continue;
            if (hit < startShift) {
                id.look = hit;
                continue;
            }
            check(SDL_StopTextInput(d->window));
            if (hit == startShift) {
                if (!id.name.empty() && id.name.back() == ' ') id.name.pop_back();
                if (id.name.empty()) id.name = OperatorId{}.name;
                return 0;
            }
            *ui = {.screen=Screen::Title};
            continue;
        }
        bool demos = ui->screen == Screen::Demos;
        bool back = demos && event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
                    event.key.scancode == SDL_SCANCODE_ESCAPE;
        int choice = back ? backButton : menuInput(d, ui, event);
        if (choice < 0) continue;
        if (demos && choice < backButton) return choice + 1;
        if (!demos && choice == exitButton) return exitGame;
        if (!demos && choice == 0) {
            *ui = {.screen=Screen::Character, .selection=startShift};
            check(SDL_StartTextInput(d->window));
            continue;
        }
        ui->screen = demos ? Screen::Title : Screen::Demos;
        ui->selection = demos ? demoButton : 0;
        ui->pressed = -1;
    }
    return -1;
}

static void displayFrame(Display *d, const Overlay &ui, Playback *audio, const State &state, Cues sounds) {
    auto scene = prepare(state, ui.camera);
    // The camera and controls can move under a stationary pointer.
    if (d->arrow && d->glove) {
        int w{}, h{};
        float x{}, y{};
        check(SDL_GetWindowSize(d->window,&w,&h));
        SDL_GetMouseState(&x,&y);
        bool hover = SDL_GetMouseFocus() == d->window && pointing(ui, controlledVehicle(state), scene, w,h,x,y);
        auto cursor = hover ? d->glove : d->arrow;
        if (SDL_GetCursor() != cursor) check(SDL_SetCursor(cursor));
    }
    auto listener = prepareAudio(state, scene);
    if (ui.screen != Screen::Play) listener.volume = 0;
    play(audio, listener, sounds);
    render(d, scene, ui);
}

#ifdef __EMSCRIPTEN__
struct Browser {
    Display display{};
    std::optional<Exchange> exchange{};
    Overlay ui{};
    Playback audio{};
    int choice{-1};
    std::optional<LoadStage> stage{LoadStage::Displays};
    Clock::time_point previous{};
    double remainder{};
};

static void startBrowserSession(Browser *game, int choice) {
    const auto id = game->ui.character;
    game->ui = {};
    game->remainder = 0;
    if (choice < 0) {
        game->exchange.reset();
        game->ui.screen = Screen::Title;
        play(&game->audio, {}, {});
        if (game->display.arrow) check(SDL_SetCursor(game->display.arrow));
        render(&game->display, titleView(0), game->ui);
    } else {
        auto &e = game->exchange.emplace();
        e.latest = std::make_shared<const Snapshot>(Snapshot{menuStart(choice, id.name.empty() ? OperatorId{} : id), Clock::now()});
        render(&game->display, prepare(e.latest->state), game->ui);
        game->ui.unfocused = SDL_GetKeyboardFocus() != game->display.window;
    }
    game->previous = Clock::now();
}

// Each animation frame finishes the batch announced by the previous frame.
// Start the simulation clock only after the driver has drawn the opening view.
static void loadFrame(Browser *game) {
    auto &d = game->display;
    auto stage = *game->stage;
    switch (stage) {
    case LoadStage::World:
        openingShift();
        openCursors(&d);
        break;
    case LoadStage::Audio:
        if (!audioReady()) {
            if (!loading(&d, stage)) emscripten_cancel_main_loop();
            return;
        }
        open(&game->audio);
        break;
    case LoadStage::FirstFrame:
        startBrowserSession(game, game->choice);
        game->stage.reset();
        return;
    default:
        loadGraphics(&d, stage);
    }
    game->stage = LoadStage(int(stage) + 1);
    if (!loading(&d, *game->stage)) emscripten_cancel_main_loop();
}

static void frame(void *data) {
    auto &game = *static_cast<Browser *>(data);
    try {
        if (game.stage) return loadFrame(&game);
        auto &ui = game.ui;
        if (titleScreen(ui.screen)) {
            int choice = pollTitle(&game.display, &ui);
            if (choice == exitGame) {
                emscripten_cancel_main_loop();
                EM_ASM({ location.reload(); });
                return;
            }
            double seconds = std::chrono::duration<double>(Clock::now() - game.previous).count();
            if (choice >= 0) {
                // Let the browser paint the loading message before the first gameplay draw.
                ui.screen = Screen::Starting;
                game.choice = choice;
                game.stage = LoadStage::FirstFrame;
                return render(&game.display, titleView(seconds), {.screen=Screen::Starting, .selection=choice});
            }
            render(&game.display, titleView(seconds), ui);
            return;
        }
        auto &e = *game.exchange;
        if (!poll(&game.display, &e, &ui, e.latest->state)) return emscripten_cancel_main_loop();
        if (ui.screen == Screen::Title) return startBrowserSession(&game, -1);
        auto place = e.latest->state.ground.place;
        auto now = Clock::now();
        simulateFrame(&e, &game.remainder, std::chrono::duration<double>(now - game.previous).count());
        game.previous = now;
        Cues sounds{};
        auto snapshot = readSnapshot(&e, &sounds);
        if (snapshot->state.ground.place != place) {
            ui.camera = View::Cab;
            ui.dev = ui.scrubbing = false;
        }
        displayFrame(&game.display, ui, &game.audio, snapshot->state, sounds);
    } catch (const std::exception &ex) {
        std::fprintf(stderr, "Flight playground: %s\n", ex.what());
        emscripten_cancel_main_loop();
    }
}

static void run(std::string_view option) {
    static Browser game{};
    game.choice = scenarioIndex(option);
    openDevice(&game.display, WindowMode::Play);
    if (!loading(&game.display, *game.stage)) return;
    emscripten_set_main_loop_arg(frame, &game, 0, false);
}
#else
static void capturePointer(Display *d, const Overlay &ui, bool wash = false) {
    bool relative = !ui.unfocused && (ui.drag || (wash && !ui.dev && ui.screen == Screen::Play));
    if (SDL_GetWindowRelativeMouseMode(d->window) != relative)
        check(SDL_SetWindowRelativeMouseMode(d->window, relative));
}

struct InputTest {
    Display *display{};
    State *state{};
    Overlay ui{};
    int w{}, h{};
};

static InputTest windowTest(Display *display, State *state) {
    InputTest test{display, state};
    check(SDL_GetWindowSize(display->window, &test.w, &test.h));
    return test;
}

static void pushKey(SDL_Scancode code) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.scancode = code;
    check(SDL_PushEvent(&event));
}

static void mouseInput(InputTest *test, Uint32 type, Uint8 button = 0) {
    auto &d = *test->display;
    auto &s = *test->state;
    auto &ui = test->ui;
    SDL_Event event{};
    event.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION)
        event.motion.xrel = 45;
    else if (type == SDL_EVENT_MOUSE_WHEEL)
        event.wheel.y = 1;
    else
        event.button.button = button;
    check(SDL_PushEvent(&event));
    Exchange e{};
    if (!poll(&d, &e, &ui, s)) throw std::runtime_error("Mouse check interrupted");
    if (e.paused != (ui.screen != Screen::Play)) throw std::runtime_error("Focus changed the simulation pause");
    capturePointer(&d, ui);
    if (SDL_GetWindowRelativeMouseMode(d.window) != (ui.drag != 0))
        throw std::runtime_error("Mouse capture did not follow the drag");
    s = update(s, e.pending);
}

static void pilotPreset(InputTest *test, SDL_Scancode key) {
    auto &d = *test->display;
    auto &s = *test->state;
    auto &ui = test->ui;
    pushKey(key);
    Exchange e{};
    if (!poll(&d, &e, &ui, s) || ui.camera != View::Cab || !e.pending.pilotView)
        throw std::runtime_error("Pilot view key missed");
    s = update(s, e.pending);
}

// Exercise button routing, capture and release through SDL.
static void checkMouse(Display *d) {
    State s{};
    s.phase = Phase::Flying;
    s.position.y += 500;
    InputTest test{d, &s};
    auto &ui = test.ui;
    mouseInput(&test, SDL_EVENT_MOUSE_MOTION);
    if (s.stickX || s.cabLook.x) throw std::runtime_error("Free pointer moved the ship");
    mouseInput(&test, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT);
    mouseInput(&test, SDL_EVENT_MOUSE_MOTION);
    if (!s.stickX || !s.rate.z) throw std::runtime_error("Left drag missed the stick");
    Vec rate = s.rate;
    mouseInput(&test, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT);
    mouseInput(&test, SDL_EVENT_MOUSE_MOTION);
    if (ui.drag || s.stickX || s.rate != rate) throw std::runtime_error("Left release changed roll");
    mouseInput(&test, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT);
    mouseInput(&test, SDL_EVENT_WINDOW_FOCUS_LOST);
    mouseInput(&test, SDL_EVENT_MOUSE_WHEEL);
    if (ui.screen == Screen::Pause || ui.drag || s.throttle || s.stickX)
        throw std::runtime_error("Focus loss paused play or left controls active");
    mouseInput(&test, SDL_EVENT_WINDOW_FOCUS_GAINED);
    ui.screen = Screen::Pause;
    mouseInput(&test, SDL_EVENT_WINDOW_FOCUS_LOST);
    mouseInput(&test, SDL_EVENT_WINDOW_FOCUS_GAINED);
    if (ui.screen != Screen::Pause) throw std::runtime_error("Switching windows cancelled manual pause");
    ui.screen = Screen::Play;
    ui.camera = View::Chase;
    pilotPreset(&test, SDL_SCANCODE_2);
    if (s.cabLook.y >= -1) throw std::runtime_error("Overhead view missed");
    pilotPreset(&test, SDL_SCANCODE_3);
    if (s.cabLook.x <= 1 || s.cabLook.zoom != 3) throw std::runtime_error("Computer view missed");
    pilotPreset(&test, SDL_SCANCODE_4);
    if (s.cabLook.x >= 0 || s.cabLook.y <= 0) throw std::runtime_error("Throttle view missed");
    pilotPreset(&test, SDL_SCANCODE_1);
    if (s.cabLook != Look{} || s.rate != rate) throw std::runtime_error("Forward view missed");
    for (auto camera : {View::Cab, View::Chase}) {
        ui.camera = camera;
        auto &view = camera == View::Cab ? s.cabLook : s.orbit;
        mouseInput(&test, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_RIGHT);
        mouseInput(&test, SDL_EVENT_MOUSE_MOTION);
        if (!view.x || s.rate != rate) throw std::runtime_error("Right drag failed to look around");
        mouseInput(&test, SDL_EVENT_MOUSE_WHEEL);
        if (view.zoom <= 1 || s.throttle != 0) throw std::runtime_error("Zoom changed throttle");
        double glance = view.x;
        mouseInput(&test, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_RIGHT);
        if (ui.drag || view.zoom <= 1 || view.x != glance || s.rate != rate)
            throw std::runtime_error("Right release failed to hold the view");
        mouseInput(&test, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_RIGHT);
        mouseInput(&test, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_RIGHT);
        if (ui.drag || ui.camera != View::Cab || s.cabLook != Look{} || s.rate != rate)
            throw std::runtime_error("Right tap failed to return to the forward cockpit view");
    }
    s = warehouseStart();
    mouseInput(&test, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_RIGHT);
    mouseInput(&test, SDL_EVENT_MOUSE_MOTION);
    if (!s.cabLook.x || !ui.drag || !s.phone.held)
        throw std::runtime_error("Could not look around with the phone out");
    mouseInput(&test, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_RIGHT);
    if (ui.drag || !s.phone.held) throw std::runtime_error("Phone did not regain the pointer");
}

static void clickSwitch(InputTest *test, int x, int y, Switch expected) {
    auto &d = *test->display;
    auto &s = *test->state;
    auto &ui = test->ui;
    const int w = test->w, h = test->h;
    const float k = panelScale(w, h) * cockpitScale;
    SDL_Event event{};
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = w * .5f + (x - 640) * k;
    event.button.y = h * .5f + (y - 360) * k;
    check(SDL_PushEvent(&event));
    event.type = SDL_EVENT_MOUSE_BUTTON_UP;
    check(SDL_PushEvent(&event));
    Exchange e{};
    if (!poll(&d, &e, &ui, s) || !e.pending.clicks[size_t(expected)] || ui.drag)
        throw std::runtime_error("Cockpit switch missed");
    s = update(s, e.pending);
}

static void checkSwitches(Display *d, State s) {
    auto test = windowTest(d, &s);
    const int w = test.w, h = test.h;
    auto &ui = test.ui;
    const float k = panelScale(w, h) * cockpitScale;
    clickSwitch(&test, 1187, 510, Switch::Glovebox);
    s.cabLook = {.55, .51, 2};
    for (int i = 0; i < 3; ++i) {
        auto scene = prepare(s);
        Vec label = vec_add(vec_add(selectorCentre, vec_scale(selectorUp, ((1-i) * selectorPitch))), vec_scale(right, .02));
        Vec point = rotate(s.attitude, vec_sub(label, rotate(cockpitRest, scene.cabinEye)));
        double scale = focalLength * scene.zoom / dot(point, scene.viewForward);
        clickSwitch(&test, 640 + scale * dot(point, scene.viewRight), 360 - scale * dot(point, scene.viewUp),
                    Switch(int(Switch::Taxi) + i));
    }
    s.cabLook = {};
    if (s.cockpit.steering != Steering::Gimbal) throw std::runtime_error("Gimbal selector missed");
    s = update(s,{.pilotView=PilotView::Overhead});
    for (int i=0; i<6; ++i) {
        auto scene = prepare(s);
        Vec point = rotate(s.attitude, vec_sub(lightKey(i), rotate(cockpitRest, scene.cabinEye)));
        double scale = focalLength / dot(point, scene.viewForward);
        clickSwitch(&test, 640 + scale * dot(point, scene.viewRight), 360 - scale * dot(point, scene.viewUp),
                    lightKeys[i]);
    }
    s = update(s,{.pilotView=PilotView::Forward});
    clickSwitch(&test, 117, 587, Switch::Wipe);
    for (int i = 0; i < 48; ++i) s = update(s, {});
    render(d, prepare(s), {}, "switches.png");
    auto closeup = update(s, {.tintDelta = .37, .panX = -259, .panY = 78});
    render(d, prepare(update(closeup, {.zoomWheel = 10})), {}, "dials.png");
    render(d, prepare(s, View::Chase), {}, "floods.png");
    clickSwitch(&test, 1187, 510, Switch::Glovebox);
    pushKey(SDL_SCANCODE_C);
    Exchange selectorInput{};
    if (!poll(d, &selectorInput, &ui, s)) throw std::runtime_error("Selector check interrupted");
    s = update(s, selectorInput.pending);
    if (s.cockpit.steering != Steering::Rcs) throw std::runtime_error("C did not return the selector to RCS");
    clickSwitch(&test, 117, 621, Switch::WipeMode);
    SDL_Event turn{};
    turn.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    turn.button.button = SDL_BUTTON_LEFT;
    turn.button.x = w * .5f - 523 * k;
    turn.button.y = h * .5f + 296 * k;
    check(SDL_PushEvent(&turn));
    SDL_Event move{};
    move.type = SDL_EVENT_MOUSE_MOTION;
    move.motion.yrel = -140;
    check(SDL_PushEvent(&move));
    turn.type = SDL_EVENT_MOUSE_BUTTON_UP;
    check(SDL_PushEvent(&turn));
    Exchange tint{};
    if (!poll(d, &tint, &ui, s) || tint.pending.tintDelta != 1 || ui.drag)
        throw std::runtime_error("Tint drag missed");
    s = update(s, tint.pending);
    clickSwitch(&test, 406, 448, Switch::Cabin);
    clickSwitch(&test, 612, 448, Switch::Cooler);
    clickSwitch(&test, 750, 448, Switch::Warmer);
    for (int i = 0; i < 120; ++i) s = update(s, {});
    render(d, prepare(s), {}, "tinted.png");
    if (s.cockpit.gloveboxOpen || s.cockpit.tint != 1 || s.cockpit.gearUp || s.stickX || s.stickY)
        throw std::runtime_error("Cockpit switches changed flight controls or failed");
}

static void sunMenuInput(InputTest *test, Uint32 type, double x = 0, double y = 0,
                         SDL_Scancode key = SDL_SCANCODE_F3) {
    auto &d = *test->display;
    auto &s = *test->state;
    auto &ui = test->ui;
    const int w = test->w, h = test->h;
    SDL_Event event{};
    event.type = type;
    double scale = panelScale(w, h);
    x += devLeft(w / scale);
    if (type == SDL_EVENT_KEY_DOWN)
        event.key.scancode = key;
    else if (type == SDL_EVENT_MOUSE_MOTION) {
        event.motion.x = x * scale;
        event.motion.y = y * scale;
    } else {
        event.button.button = SDL_BUTTON_LEFT;
        event.button.x = x * scale;
        event.button.y = y * scale;
    }
    check(SDL_PushEvent(&event));
    Exchange e{};
    if (!poll(&d, &e, &ui, s) || ui.drag) throw std::runtime_error("Solar control captured the stick");
    s = update(s, e.pending);
}

static void checkSunMenu(Display *d, State s) {
    auto test = windowTest(d, &s);
    auto &ui = test.ui;
    const auto flight = s;
    s = warehouseStart();
    s.ground.feet.z -= 1;
    sunMenuInput(&test, SDL_EVENT_KEY_DOWN,0,0,SDL_SCANCODE_R);
    if (s.ground.feet == staffEntrance) throw std::runtime_error("R reset the warehouse");
    sunMenuInput(&test, SDL_EVENT_KEY_DOWN);
    render(d,prepare(s),ui,"dev-warehouse.png");
    auto reset = devReset(moon,true);
    sunMenuInput(&test, SDL_EVENT_MOUSE_BUTTON_DOWN,reset.x+50,reset.y+12);
    sunMenuInput(&test, SDL_EVENT_MOUSE_BUTTON_UP);
    if (ui.dev || s.ground.feet != staffEntrance || !s.phone.held)
        throw std::runtime_error("Developer reset missed the staff entrance");
    for (Place place : {Place::Forklift, Place::Pilot}) {
        s.ground.place = place;
        s.phone.held = false;
        s.ground.engines = true;
        sunMenuInput(&test, SDL_EVENT_KEY_DOWN);
        reset = devReset(moon,place == Place::Forklift);
        sunMenuInput(&test, SDL_EVENT_MOUSE_BUTTON_DOWN,reset.x+50,reset.y+12);
        sunMenuInput(&test, SDL_EVENT_MOUSE_BUTTON_UP);
        if (ui.dev || s.ground.place != Place::Foot || !s.phone.held)
            throw std::runtime_error("Vehicle reset lost the warehouse start");
    }
    s = flight;
    sunMenuInput(&test, SDL_EVENT_KEY_DOWN);
    sunMenuInput(&test, SDL_EVENT_MOUSE_BUTTON_DOWN, 80, 93);
    sunMenuInput(&test, SDL_EVENT_MOUSE_MOTION, 178, 95);
    sunMenuInput(&test, SDL_EVENT_MOUSE_BUTTON_UP);
    if (ui.scrubbing || std::abs(s.solar.hour - 12) > .01) throw std::runtime_error("Missed solar slider");
    render(d, prepare(s, View::Chase), ui, "noon.png");
    sunMenuInput(&test, SDL_EVENT_MOUSE_BUTTON_DOWN, 288, 130);
    sunMenuInput(&test, SDL_EVENT_MOUSE_BUTTON_UP);
    if (prepare(s).sunVisible || s.throttle || s.stickX || s.stickY)
        throw std::runtime_error("Night preset missed or moved the controls");
    render(d, prepare(s, View::Chase), ui, "dev-night.png");
    sunMenuInput(&test, SDL_EVENT_KEY_DOWN);
    if (ui.dev) throw std::runtime_error("Solar menu did not close");
    render(d, prepare(s), ui, "central-night.png");
    render(d, prepare(s, View::Chase), ui, "central-beacon.png");
    s.tick += 60;
    render(d, prepare(s, View::Chase), ui, "central-dark.png");
    auto tower = s;
    tower.cabLook = {-21.2 * rad, -24 * rad, 3};
    render(d, prepare(tower), {}, "central-tower.png");
    tower.phase = Phase::Flying;
    tower.position = vec_add(vec_add(vec_scale(up, moon.radius), buildings[2].centre), Vec{1, 9.1, 15});
    tower.attitude = {};
    tower.cabLook = {0, -12 * rad, 2.8};
    tower.tick = 330;
    render(d, prepare(tower), {}, "central-crew.png");
    tower.position = vec_add(tower.position, vec_scale(right, 9));
    tower.cabLook.x = -34 * rad;
    tower.tick += 270;
    render(d, prepare(tower), {}, "central-terminal.png");
    s.solar = {17.85};
    render(d, prepare(s, View::Chase), ui, "sunset.png");

    s = State{};
    sunMenuInput(&test, SDL_EVENT_KEY_DOWN);
    sunMenuInput(&test, SDL_EVENT_MOUSE_BUTTON_DOWN, 215, 243);
    sunMenuInput(&test, SDL_EVENT_MOUSE_BUTTON_UP);
    if (s.weather != Weather::Rain || s.stickX || s.stickY)
        throw std::runtime_error("Rain preset missed or moved the stick");
    for (int i = 0; i < 180; ++i) s = update(s, {});
    sunMenuInput(&test, SDL_EVENT_MOUSE_BUTTON_DOWN, 290, 309);
    sunMenuInput(&test, SDL_EVENT_MOUSE_BUTTON_UP);
    if (s.wind != Wind::Gale || s.stickX || s.stickY)
        throw std::runtime_error("Wind preset missed or moved the stick");
    render(d, prepare(s), ui, "practice-rain.png");
    sunMenuInput(&test, SDL_EVENT_KEY_DOWN);
    Controls wipe{};
    wipe.clicks.set(size_t(Switch::Wipe));
    s = update(s, wipe);
    for (int i = 1; i < 54; ++i) s = update(s, {});
    render(d, prepare(s), ui, "practice-wipe.png");
}

static double redChannel(SDL_Surface *image, int x, int y) {
            Uint8 r{};
            check(SDL_ReadSurfacePixel(image, x, y, &r, nullptr, nullptr, nullptr));
            return double(r);
}

static void checkSkyline(Display *d, State s) {
    // Measure a clear snow line over four phases of a single scene pixel.
    // Snow has a much stronger red channel than the sky just above it.
    int w{}, h{};
    check(SDL_GetRenderOutputSize(d->renderer, &w, &h));
    double scale = std::max(1., std::sqrt(double(w) * h / practicePixels));
    double pitch = scale / (focalLength * cockpitScale * panelScale(w, h));
    std::vector<double> previous(w);
    double width = 0, motionError = 0;
    int profiles = 0, pairs = 0;
    for (int i = 0; i < 5; ++i) {
        auto name = i == 0 ? "practice-ridge.png" : "practice-pan-" + std::to_string(i) + ".png";
        render(d, prepare(s, View::Chase), {}, name.c_str());
        s.orbit.y += .25 * pitch;
        std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> image(
            SDL_LoadPNG(name.c_str()), SDL_DestroySurface);
        check(bool(image));
        for (int x = w / 16; x < w * 28 / 100; x += 2) {
            int y = h * 36 / 100;
            while (y < h / 2 && redChannel(image.get(), x, y) < 127) ++y;
            int radius = int(std::round(4 * scale));
            double sky = redChannel(image.get(), x, y - radius), snow = redChannel(image.get(), x, y + radius);
            double last = previous[x];
            previous[x] = 0;
            if (snow - sky < 48) continue;
            // Count partially covered pixels, giving half coverage the
            // most weight. Integrate the sky fraction for subpixel height.
            double edge = y - radius;
            for (int j = y - radius; j <= y + radius; ++j) {
                double a = std::clamp((redChannel(image.get(), x, j) - sky) / (snow - sky), 0., 1.);
                width += 4 * a * (1 - a) / scale;
                edge += 1 - a;
            }
            ++profiles;
            if (last) {
                double delta = (edge - last) / scale;
                motionError += std::abs(delta + .25);
                ++pairs;
            }
            previous[x] = edge;
        }
    }
    if (pairs < w / 4) throw std::runtime_error("Too little visible snow line to test the skyline");
    width /= profiles;
    motionError /= pairs;
    std::printf("Ridge edge width %.2f, quarter-pixel pan error %.2f scene pixels\n", width, motionError);
    if (width > 1.6) throw std::runtime_error("Distant ridge is blurred");
    if (motionError > .22) throw std::runtime_error("Distant ridge steps during a slow pan");
}

static void flyOver(Display *d, State s, Vec axis, double distance, double clearance, const char *name) {
    s.attitude = turn(vec_scale(unit(axis), (distance / practice.radius)));
    Vec vertical = rotate(s.attitude, up);
    s.position = vec_scale(vertical, (practice.radius + groundHeight(vertical, practice) + eyeHeight + clearance));
    render(d, prepare(s, View::Chase), {}, name);
}

static void checkWeatherViews(Display *d) {
    State s{.solar = {10}, .phase = Phase::Flying};
    for (double height : {1500., 4200., 15000., 70000.}) {
        s.position.y = practice.radius + eyeHeight + height;
        s.orbit.y = height > 50000 ? 10 * rad : -8 * rad;
        auto name = "practice-" + std::to_string(int(height)) + ".png";
        render(d, prepare(s, View::Chase), {}, name.c_str());
    }
    s.position.y = practice.radius + 450;
    s.orbit = {0, -26 * rad};
    render(d, prepare(s, View::Chase), {}, "practice-shower.png");
    s.tick = 315 * 120;
    s.orbit = {34.5 * rad, -20 * rad};
    render(d, prepare(s, View::Chase), {}, "practice-curtain.png");
    s.weather = Weather::Fog;
    render(d, prepare(s, View::Chase), {}, "practice-fog-top.png");
    s.position.y = practice.radius + eyeHeight;
    s.orbit = {0, -16 * rad};
    render(d, prepare(s, View::Chase), {}, "practice-fog.png");
    s.weather = Weather::Clouds;
    s.phase = Phase::Parked;
    s.tick = 760 * 120;
    render(d, prepare(s, View::Chase), {}, "practice-storm.png");
    for (int i = 0; i < 180; ++i) s = update(s, {});
    render(d, prepare(s), {}, "practice-wet.png");
    s = State{.solar = {17.85}, .phase = Phase::Flying};
    s.position.y = practice.radius + 3500;
    s.orbit = {-164 * rad, -13 * rad};
    render(d, prepare(s, View::Chase), {}, "practice-dusk.png");
    s.weather = Weather::Clear;
    s.solar = {10};
    s.position.y = practice.radius + 1400;
    s.orbit = {-71 * rad, -17 * rad};
    checkSkyline(d, s);
    s.position.y = practice.radius + 145000;
    s.orbit = {-21.5 * rad, 55 * rad};
    render(d, prepare(s, View::Chase), {}, "practice-coast.png");

    // Fly low along the snow line, then move far enough to replace
    // both terrain maps before approaching the lake.
    s.orbit = {-71.5 * rad, -12 * rad};
    flyOver(d, s, {-.01745, 0, 1}, 13000, 50, "practice-summit.png");
    s.orbit = {-21.5 * rad, -8 * rad};
    flyOver(d, s, right, 34000, 1200, "practice-lake.png");
}

static void timeFrames(Display *d, const char *label, std::span<const Scene> frames) {
    for (int i = 0; i < 6; ++i) render(d, frames[i % frames.size()], {});
    check(SDL_WaitForGPUIdle(d->gpu));
    auto start = Clock::now();
    for (int i = 0; i < 30; ++i) render(d, frames[i % frames.size()], {});
    check(SDL_WaitForGPUIdle(d->gpu));
    std::printf("%s: %.1f ms/frame\n", label,
                std::chrono::duration<double, std::milli>(Clock::now() - start).count() / 30);
}

static void timeView(Display *d, const char *label, const Scene &frame) {
    timeFrames(d, label, {&frame, 1});
}

static void fromWarehouse(Display *d, State observer, const char *file) {
    observer.ground.place = Place::Foot;
    observer.ground.feet = {0,0,bridgeThreshold+1.35};
    observer.cabLook = {};
    render(d, prepare(observer), {}, file);
}

static void departureViews(Display *d) {
    auto s = opening();
    render(d,prepare(s),{},"bay-start.png");
    timeView(d, "Dispatch 17 forklift cab", prepare(s));
    render(d, prepare(s), {.screen = Screen::Help}, "bay-start-help.png");
    s.ground.place = Place::Foot;
    s.ground.feet = {-2.18,0,-4.6};
    s.cabLook.y = .07;
    s.bay.lifts[size_t(Depot::Central)].truck.position.z = 1;
    s.bay.pallets[0].support = Support::Ship;
    s.bay.pallets[0].position = crateSeat;
    s.ground.clamp = closedClamp;
    render(d,prepare(s),{},"bay-controls.png");
    s.ground.feet = {0,0,bridgeThreshold+1.35};
    s.cabLook = {0,.64};
    render(d,prepare(s),{},"bay-threshold.png");
    s.ground.feet = {-1.14,0,hatch+1.10};
    s.cabLook = {-.34,.24};
    render(d,prepare(s),{},"bay-buttons.png");
    render(d, prepare(s), {.screen = Screen::Help}, "bay-buttons-help.png");
    timeView(d, "Exterior buttons", prepare(s));
    s.ground.shutter = {};
    s.ground.feet = {-1.11,0,hatch+1.18};
    s.cabLook = {0,.08};
    render(d,prepare(s),{},"bay-hatch-unlocked.png");
    s.ground.shutter = latchedDoor;
    render(d,prepare(s),{},"bay-hatch-locked.png");
    s.ground.feet = {-2.18,0,-4.6};
    s.cabLook = {0,.17};
    s.ground.airstair = {true,doorTime/2};
    render(d,prepare(s),{},"bay-fold.png");
    s.ground.airstair = {true,doorTime};
    render(d,prepare(s),{},"bay-stairs.png");
    s.ground.feet = {stairX,deck,hatch-.5};
    render(d,prepare(s),{},"bay-aisle.png");
    s.ground.feet = {stairX,deck,hatch-1.32};
    s.cabLook = {-.55,.21,1.45};
    render(d,prepare(s),{},"bay-stair-panel.png");
    s.ground.airstair = {};
    s.ground.feet = {stairX,deck,hatch-1.24};
    s.cabLook = {180*rad,.23};
    render(d,prepare(s),{},"bay-stair-unlocked.png");
    s.ground.airstair = latchedDoor;
    render(d,prepare(s),{},"bay-stair-locked.png");
    s.ground.feet = {-1.85,deck,stairPanel.z};
    s.cabLook = {-90*rad,.16};
    render(d,prepare(s),{},"bay-seal-panel.png");
    auto fault = s;
    fault.ground.shutter.sealFault = true;
    render(d,prepare(fault),{},"bay-seal-fault.png");
    s.cabLook = {0,.17};
    s.ground.feet = {-1.52,deck,hatch-7.15};
    s.cabLook.x = .63;
    render(d,prepare(s),{},"bay-seat.png");
    timeView(d, "From aisle", prepare(s));
    s.ground.feet = {-.45,deck,pilotSeat.z+1.38};
    s.cabLook = {.18,.14};
    render(d,prepare(s),{},"bay-doorway.png");
    s.ground.feet.z = pilotSeat.z + .91;
    s.cabLook = {1.32,.16};
    render(d,prepare(s),{},"bay-cross-aisle.png");
    s.ground.feet.z += .36;
    render(d,prepare(s),{},"bay-sidestep.png");
    s.ground.feet = {-1.,deck,pilotSeat.z+.38};
    s.cabLook = {.61,.42};
    render(d,prepare(s),{},"bay-stand.png");
    timeView(d, "Standing at dash", prepare(s));
    auto dimmed = s;
    dimmed.cockpit.tint = .9;
    dimmed.cockpit.cabinLight = false;
    render(d,prepare(dimmed),{},"bay-stand-dark.png");
    s.ground.feet = {1.,deck,pilotSeat.z+.36};
    s.cabLook = {-.77,.38};
    render(d,prepare(s),{},"bay-starboard.png");
    s.ground.feet = {-2.13,deck,hatch-2.8};
    s.cabLook = {1.37,.18};
    render(d,prepare(s),{},"bay-inspect.png");
    s.ground.place = Place::Pilot;
    s.cabLook = {2.64,.18};
    render(d,prepare(s),{},"bay-aft.png");
    s = update(s, {.pilotView=PilotView::Overhead});
    render(d,prepare(s),{},"bay-overhead.png");
    s.cabLook = {.21,-1.44};
    render(d,prepare(s),{},"bay-roof.png");
    s.cabLook = {};
    render(d,prepare(s),{},"bay-windshield.png");
    render(d, prepare(s), {.screen = Screen::Help}, "bay-windshield-help.png");
    timeView(d, "Seated at berth", prepare(s));
    auto planned = update(s, {.taps = {{NavKey::Insert}, {NavKey::Choose, int(Fix::East)}}});
    planned = update(planned, {.pilotView=PilotView::Computer});
    render(d, prepare(planned), {}, "bay-flight-computer.png");
    s.orbit = {1.07,.12,1.24};
    render(d,prepare(s,View::Chase),{},"bay-connected.png");
    Controls release{};
    release.clicks.set(size_t(Switch::BridgeRequest));
    s.ground.place = Place::Foot;
    s.ground.feet = {stairX,deck,stairPanel.z};
    s = update(s,release);
    s.ground.place = Place::Pilot;
    if (s.ground.bridges[0].connecting) throw std::runtime_error("Bridge failed to release");
    // Inspect the moving shutter from a fixed point on the warehouse floor.
    while (s.ground.bridges[0].stroke > (bridgeOpen+sealEqualized)/2) s = update(s,{});
    fromWarehouse(d, s, "bay-closing.png");
    while (s.ground.bridges[0].stroke > (clamped+sealEqualized)/2) s = update(s,{});
    fromWarehouse(d, s, "bay-sealed.png");
    s.cabLook = {0,-1.03};
    render(d,prepare(s),{},"bay-release.png");
    s.cabLook = {};
    while (s.ground.bridges[0].stroke > extended/2) s = update(s,{});
    fromWarehouse(d, s, "bay-withdraw.png");
    render(d,prepare(s,View::Chase),{},"bay-retract.png");
    while (s.ground.bridges[0].stroke) s = update(s,{});
    s.orbit = {};
    s.position = rotate(terminalFrame(Depot::Central), {0,moon.radius+eyeHeight,45});
    render(d,prepare(s,View::Chase),{},"bay-apron.png");
    s.orbit = {2.77,.03,1.4};
    render(d,prepare(s,View::Chase),{},"bay-dock.png");
    render(d,prepare(s),{},"bay-exit.png");
    s.cabLook = {0,.86};
    render(d,prepare(s),{},"bay-pedals.png");
    s.cabLook = {.55,.51,2};
    render(d,prepare(s),{},"bay-selector.png");
    auto turned = s;
    turned.ground.taxiStick = {-1,-1};
    render(d,prepare(turned),{},"bay-selector-stop.png");
    auto driving = s;
    driving.ground.parking = false;
    render(d,prepare(update(driving,{.mouseY=-150})),{},"bay-drive.png");
    s.cabLook = {-1.37,.55,1.6};
    render(d,prepare(s),{},"bay-coffee.png");
    s.position = vec_scale(up, (moon.radius+eyeHeight));
    s.orbit = {1.03,-.24,1.8};
    render(d,prepare(s,View::Chase),{},"bay-wheel.png");
}

static Scene lunarView(double east, double z, double height, double azimuth, double pitch) {
    auto s = dispatch();
    s.phase = Phase::Flying;
    Vec normal = unit({east, moon.radius, z});
    s.position = vec_scale(normal, (moon.radius + groundHeight(normal, moon) + eyeHeight + height));
    s.attitude = turn(vec_scale(up, (-azimuth * rad)));
    s.orbit = {-21.5 * rad, pitch * rad - chaseElevation(false)};
    return prepare(s, View::Chase);
}

static State dustLift(double east = 0, double z = 0, int ticks = 300) {
    auto s = dispatch();
    Vec normal = unit({east, moon.radius, z});
    s.position = vec_scale(normal, (moon.radius + groundHeight(normal, moon) + eyeHeight));
    s.orbit = {10 * rad, -18 * rad};
    s.throttle = .20;
    for (int i = 0; i < ticks; ++i) s = update(s, {up});
    return s;
}

static State dustApproach(int ticks = 300) {
    auto s = dustLift(69, 0, ticks);
    s.solar.hour = 1;
    s.cockpit.nav = s.cockpit.headlights = true;
    s.orbit = {158.5 * rad, -21 * rad, 1.65};
    return s;
}

static void landscape(Display *d, State s, double yaw, double pitch, double roll,
                      double zoom, const char *path) {
    // Put the camera ahead of the nose and look away from the ship.
    s.attitude = compose(compose(turn(vec_scale(up, (yaw * rad))), turn(vec_scale(right, (pitch * rad)))), turn(vec_scale(forward, (-roll * rad))));
    s.orbit = {158.5 * rad, -chaseElevation(false), zoom};
    auto view = prepare(s, View::Chase);
    view.viewRight = rotate(s.attitude, right);
    view.viewForward = rotate(s.attitude, forward);
    render(d, view, {.hideHud = true}, path);
}

// Stage the stills for the browser title page with the normal flight shaders.
static void titleShots(Display *d) {
    check(SDL_SetWindowSize(d->window, 1600, 1000));
    check(SDL_SyncWindow(d->window));
    SDL_PumpEvents();
    // Metal adopts the new drawable size after the first present.
    check(SDL_RenderClear(d->renderer));
    present(d, nullptr);
    auto arrival = transferStart(openingShift(), true);
    arrival.solar.hour = 5.024;
    landscape(d, arrival, -54.05, -20.72, -53.86, 1.68, "orbit.png");

    State dusk{.solar = {18.09}, .phase = Phase::Flying};
    dusk.position.y = practice.radius + 5300;
    landscape(d, dusk, 162, 8, 0, 1.8, "sunset.png");
}

static void timePan(Display *d, const char *label, State s) {
    std::vector<Scene> frames{};
    for (int i = 0; i < 30; ++i) {
        s.cabLook.x = (i - 15) * .008;
        frames.push_back(prepare(s));
    }
    timeFrames(d, label, frames);
}

// Use the normal drawable size and scene budget without waiting for refresh.
static void lunarBenchmark(Display *d) {
    int w{}, h{};
    check(SDL_GetRenderOutputSize(d->renderer, &w, &h));
    std::printf("Output %d x %d, 30 frames per view after warmup\n", w, h);
    timeView(d, "Dispatch 17 forklift cab", prepare(opening()));
    auto walk = opening();
    walk.ground.place = Place::Foot;
    walk.ground.airstair = {true, doorTime};
    walk.ground.feet = {stairX, deck, hatch - .7};
    timeView(d, "Aisle at the stairs", prepare(walk));
    walk.ground.feet = {-1.52, deck, hatch - 7.15};
    walk.cabLook = {.63, .17};
    timeView(d, "Aisle facing the pilot seat", prepare(walk));
    timeView(d, "Pad 01 cockpit", prepare(dispatch()));
    timeView(d, "Liftoff in dust", prepare(dustLift(69), View::Chase));
    auto approach = dustApproach();
    timeView(d, "Headlights through dust", prepare(approach, View::Chase));
    timeView(d, "Dust from the pilot seat", prepare(approach));
    timeView(d, "Crater", lunarView(195, -490, 255, 37, 38));
    timeView(d, "North Ridge cockpit", prepare(receiving()));
    // Exercise a full cabin redraw on every frame as well as the parked case.
    timePan(d, "Pad 01 pan", dispatch());
    timePan(d, "North Ridge pan", receiving());
    auto braking = transferStart();
    braking.throttle = braking.actualThrottle = 1;
    braking.reverser.reverseSelected = true;
    braking.cabLook = {-1.07,.35,1.65};
    std::vector<Scene> spray{};
    for (int i=0; i<150; ++i) {
        braking = update(braking,{.thrustAxes=forward});
        if (i>=77 && i<107) spray.push_back(prepare(braking));
    }
    timeFrames(d,"Coffee in flight",spray);
    timePan(d, "Cockpit after spill",braking);
}

static void dustViews(Display *d) {
    auto s = dustLift();
    render(d, prepare(s, View::Chase), {}, "dust-pad.png");
    render(d, prepare(s), {}, "dust-cab.png");
    s.orbit = {1.2, .35};
    render(d, prepare(s, View::Chase), {}, "dust-above.png");
    s = dustLift(69);
    auto wild = dustLift(200, -1000);
    wild.orbit = {-.68, -.24};
    render(d, prepare(wild, View::Chase), {}, "dust-rim.png");
    auto side = prepare(s, View::Chase);
    render(d, side, {}, "dust-loose.png");
    timeView(d, "Dust in chase view", side);
    s.cabLook.y = .33;
    render(d, prepare(s), {}, "dust-chin.png");
    s.solar.hour = 1;
    s.cockpit.floods = s.cockpit.headlights = true;
    render(d, prepare(s, View::Chase), {}, "dust-night.png");
    s.orbit = {2.5, -.23};
    render(d, prepare(s, View::Chase), {}, "dust-beam.png");
    auto approach = dustApproach();
    render(d, prepare(approach, View::Chase), {.hideHud=true}, "dust-inbound.png");
    render(d, prepare(approach), {}, "dust-headlights.png");
    approach.cabLook.y = .33;
    render(d, prepare(approach), {}, "dust-headlights-down.png");
    auto low = dustApproach(228);
    low.orbit = {159 * rad, -20 * rad, 2.15};
    render(d, prepare(low, View::Chase), {.hideHud=true}, "dust-low.png");
    low.orbit = {132 * rad, -10 * rad, 1.71};
    render(d, prepare(low, View::Chase), {.hideHud=true}, "dust-quarter.png");
    low.cockpit.headlights = false;
    render(d, prepare(low, View::Chase), {.hideHud=true}, "dust-lights-off.png");
    s.solar.hour = 7.5;
    s.cockpit.floods = s.cockpit.headlights = false;
    s.orbit = {1.1, .25};
    for (int i = 0; i < 120; ++i) s = update(s, {});
    render(d, prepare(s, View::Chase), {}, "dust-coast.png");
    // Descend at North Ridge with a nearly level lift setting, then cut
    // the engines. Keep the same camera while the last grains settle.
    auto landing = dispatch();
    landing.attitude = padFrame(Depot::NorthRidge);
    landing.position = vec_scale(padNormal(Depot::NorthRidge), (moon.radius + eyeHeight + 3));
    landing.velocity = vec_scale(padNormal(Depot::NorthRidge), -1.25);
    landing.phase = Phase::Flying;
    landing.throttle = landing.actualThrottle = landing.output.lift = .13;
    landing.orbit = {1.7, -.22};
    landing.cockpit.floods = true;
    for (int i = 0; i < 480 && landing.phase == Phase::Flying; ++i)
        landing = update(landing, {up});
    if (landing.phase != Phase::Parked) throw std::runtime_error("Dust check missed touchdown");
    render(d, prepare(landing, View::Chase), {}, "dust-touchdown.png");
    for (int i = 0; i < 495; ++i) {
        landing = update(landing, {});
        if (i == 90) render(d, prepare(landing, View::Chase), {}, "dust-settling.png");
    }
    render(d, prepare(landing, View::Chase), {}, "dust-settled.png");
}

static State settle(State s, int ticks, const Controls &input = {}) {
    for (int i=0; i<ticks; ++i) s = update(s, input);
    return s;
}

static void districtShot(Display *d, State *s, const char *name, double x, double z,
                         double angle, double tilt = .10) {
    s->ground.feet = {x,0,z};
    s->cabLook = {angle*rad,tilt};
    auto file = std::string("central-")+name+".png";
    render(d, prepare(*s), {.hideHud=true}, file.c_str());
}

static void pressSchoolControl(InputTest *test, double x, double y, Switch key) {
    auto &d = *test->display;
    auto &s = *test->state;
    auto &ui = test->ui;
    const int w = test->w, h = test->h;
    SDL_Event e{};
    e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    e.button.button = SDL_BUTTON_LEFT;
    e.button.x = w*.5+x*panelScale(w,h);
    e.button.y = h*.5+y*panelScale(w,h);
    check(SDL_PushEvent(&e));
    e.type = SDL_EVENT_MOUSE_BUTTON_UP;
    check(SDL_PushEvent(&e));
    Exchange input{};
    if (!poll(&d, &input, &ui, s) || !input.pending.clicks[size_t(key)])
        throw std::runtime_error("Missed PC control " + std::to_string(int(key)) +
                                 " in " + std::to_string(int(s.training.session)));
    s = update(s, input.pending);
}

static void schoolKey(InputTest *test, SDL_Scancode code) {
    auto &d = *test->display;
    auto &s = *test->state;
    auto &ui = test->ui;
    pushKey(code);
    Exchange input{};
    if (!poll(&d, &input, &ui, s)) throw std::runtime_error("PC key ended session");
    s = update(s, input.pending);
}

static void districtViews(Display *d) {
    auto s = quarters();
    districtShot(d, &s, "home",-.55,78.8,5);
    districtShot(d, &s, "bunk",1.6,74.5,-142);
    s.district.open = true;
    s.district.door = flatTravel;
    s.district.tramTick = 300;
    s.tick = 300;
    districtShot(d, &s, "hall",.04,72.,0);
    timeView(d,"Central concourse",prepare(s));
    s.district.carried = Lunch::Soup;
    districtShot(d, &s, "lunch",.15,79.25,180,.46);
    s.district.carried = Lunch::None;
    s.district.desk = Lunch::Soup;
    districtShot(d, &s, "desk",.15,79.25,180,.46);
    auto flat = s;
    auto test = windowTest(d, &s);
    auto &desktop = test.ui;
    auto deskView = prepare(s);
    auto delta = vec_sub(homeScreen, deskView.berthEye);
    double k = deskView.bayFocal/dot(delta,deskView.viewForward);
    pressSchoolControl(&test, k*dot(delta,deskView.viewRight),-k*dot(delta,deskView.viewUp),Switch::TrainingPC);
    render(d,prepare(s),{},"school-menu.png");
    for (int i=0; i<int(courses.size()); ++i) {
        s.phone.licence.ship = ShipRating::A;
        auto b = lessonButton(i);
        pressSchoolControl(&test, b.x+10-560,b.y+20-315,Switch(int(Switch::SchoolForks)+i));
        if (s.training.session!=Session::Ready) throw std::runtime_error("Missed lesson");
        auto file = std::string("school-")+courses[i].code+".png";
        render(d,prepare(s),{},file.c_str());
        if (i==int(Lesson::Taxi) || i==int(Lesson::Dock)) {
            schoolKey(&test, SDL_SCANCODE_2);
            auto scene = prepare(s);
            if (s.training.elapsed) throw std::runtime_error("Looking around started exercise");
            auto sw = i==int(Lesson::Taxi) ? Switch::Parking : Switch::Dock;
            Vec local = vec_add(vec_add(overheadCentre, vec_scale(right, ((overheadX(sw==Switch::Parking?1:2)-480)*overheadScale))), vec_scale(unit({0,-1,1}), .030));
            Vec point = rotate(s.training.worlds.front().attitude, local);
            double k = focalLength*cockpitScale*scene.zoom/dot(point,scene.viewForward);
            render(d,scene,{},"school-overhead.png");
            pressSchoolControl(&test, k*dot(point,scene.viewRight),-k*dot(point,scene.viewUp),sw);
            schoolKey(&test, SDL_SCANCODE_1);
        }
        if (i==int(Lesson::Taxi)) {
            if (s.training.worlds.front().ground.parking) throw std::runtime_error("Taxi brake stayed set");
            for(int j=0; j<390; ++j) s=update(s,{forward});
            render(d,prepare(s),{},"school-taxi.png");
        }
        if (i==int(Lesson::Hover)) {
            schoolKey(&test, SDL_SCANCODE_V);
            render(d,prepare(s,desktop.camera),{},"school-chase.png");
            schoolKey(&test, SDL_SCANCODE_V);
            s = update(s,{.panX=1047});
            render(d,prepare(s),{},"school-aft.png");
            schoolKey(&test, SDL_SCANCODE_1);
            for(int j=0; j<600; ++j) s=update(s,{up});
            schoolKey(&test, SDL_SCANCODE_ESCAPE);
            if (!s.training.paused || desktop.screen!=Screen::Play) throw std::runtime_error("Outer pause in school");
            render(d,prepare(s),{},"school-pause.png");
            pressSchoolControl(&test, 0,-32,Switch::SchoolPause);
            for(int j=0; j<600; ++j) s=update(s,{up});
            if (s.training.session!=Session::Passed) throw std::runtime_error("Lost hover on resume");
            render(d,prepare(s),{},"school-pass.png");
        }
        if (i==int(Lesson::Land)) {
            for (int j=0;j<550 && s.training.session!=Session::Failed;++j) s=update(s,{vec_scale(up, -1)});
            s=settle(s,25);
            render(d,prepare(s),{},"school-impact.png");
            pressSchoolControl(&test, -450,260,Switch::SchoolRetry);
        }
        if (inExercise(s.training.session)) schoolKey(&test, SDL_SCANCODE_ESCAPE);
        pressSchoolControl(&test, -252,260,Switch::SchoolMenu);
    }
    pressSchoolControl(&test, 450,260,Switch::SchoolExit);
    if (s.training.session!=Session::Off || s.ground.feet!=flat.ground.feet)
        throw std::runtime_error("PC failed to release the desk");
    schoolKey(&test, SDL_SCANCODE_ESCAPE);
    if (desktop.screen!=Screen::Pause) throw std::runtime_error("No outer pause after leaving school");
    schoolKey(&test, SDL_SCANCODE_ESCAPE);
    s = flat;
    s.district.meal = Lunch::Stew;
    districtShot(d, &s, "cafe",1.2,63.,90);
    districtShot(d, &s, "stop",.1,66.,-90);
    districtShot(d, &s, "rail",-5.45,67.2,32);
    districtShot(d, &s, "shop",1.12,48.,90);
    s.district.model = 2;
    districtShot(d, &s, "sleeper",2.24,48.,90,-.06);
    districtShot(d, &s, "switches",.88,75.1,10);
    districtShot(d, &s, "board",1.34,31.,90);
    districtShot(d, &s, "market",0,25.,0);
    districtShot(d, &s, "return",.12,68.,180);
    timeView(d,"Central residences",prepare(s));
    s = opening();
    s.ground.place = Place::Foot;
    districtShot(d, &s, "warehouse",1.97,13.,-166);
    districtShot(d, &s, "terminal",0,19.4,180);
    pressSchoolControl(&test, 0,0,Switch::TrainingPC);
    render(d,prepare(s),{},"central-school.png");
    pressSchoolControl(&test, 450,260,Switch::SchoolExit);
    render(d,lunarView(-49,142,35,13,22),{.hideHud=true},"central-exterior.png");
    render(d,titleView(0),{.screen=Screen::Demos,.selection=backButton-1},"central-menu.png");
}

static void drinkViews(Display *d) {
    auto s = transferStart();
    s.cabLook = {-1.39,.56,2.45};
    s.reverser.reverseSelected = true;
    s.throttle = s.actualThrottle = 1;
    render(d,prepare(s),{},"drinks-rest.png");
    for (int i=0; i<165; ++i) {
        s = update(s,{.thrustAxes=forward});
        if (i==19) render(d,prepare(s),{},"drinks-slosh.png");
        if (i==84) render(d,prepare(s),{},"drinks-spill.png");
        if (i==95) {
            s.cabLook = {-1.07,.35,1.65};
            render(d,prepare(s),{},"drinks-spray.png");
        }
    }
    s.cabLook = {-.61,.23,1.8};
    render(d,prepare(s),{},"drinks-panel.png");
    s.cabLook = {-.32,-.19,2};
    render(d,prepare(s),{},"drinks-glass.png");
    s = settle(update(s,{.seat=true}),seatTicks);
    s.ground.feet = {-1.,deck,pilotSeat.z+.38};
    s.cabLook = {.43,.42,1.5};
    render(d,prepare(s),{},"drinks-standing.png");
}

static void playerViews(Display *d) {
    auto lift = opening();
    lift.cabLook.y = .88;
    render(d,prepare(lift),{},"driver.png");
    lift.cabLook = {};
    lift.orbit = {-135*rad,-29*rad,2.8};
    render(d,prepare(lift, View::Chase),{},"driver-side.png");
    lift.orbit = {-165*rad,-24*rad,4.25};
    render(d,prepare(lift,View::Chase),{},"driver-front.png");
    lift.cabLook.y = .88;
    auto step = update(lift,{.seat=true});
    render(d,prepare(settle(step,seatTicks/2)),{},"step-down.png");
    auto foot = settle(step,seatTicks);
    foot.cabLook = {1.25,.1};
    render(d,prepare(foot),{},"empty-lift.png");
    foot.cabLook = {0,1.43};
    render(d,prepare(foot),{},"boots.png");
    auto pilot = receiving();
    pilot.orbit = {151*rad,-13*rad,4.5};
    render(d,prepare(pilot,View::Chase),{},"pilot-glass.png");
    pilot.cabLook = {.26,.93};
    render(d,prepare(pilot),{},"pilot.png");
    auto steering = settle(update(pilot,{.mouseY=-150}),18);
    render(d,prepare(steering),{},"pilot-grip.png");
    // A down jet unseats the drinks. The next lateral correction leaves
    // them drifting past the monitor while the empty wells stay on the arm.
    auto coast = transferStart();
    coast.cabLook = {-1.45,.38,1.55};
    for (int i=0; i<95; ++i) coast = update(coast,{.thrustAxes=vec_scale(up, -1)});
    render(d,prepare(coast),{},"drinks-rise.png");
    for (int i=0; i<45; ++i) coast = update(coast,{.thrustAxes=right});
    for (int i=0; i<60; ++i) coast = update(coast,{.thrustAxes=forward});
    coast.cabLook = {-1.77,-.38,1.65};
    render(d,prepare(settle(coast,145)),{},"drinks-tumble.png");
    auto floor = receiving();
    floor.ground.place = Place::Foot;
    floor.ground.feet = vec_add(pilotSeat, Vec{-.97,0,1.43});
    floor.cabLook = {-1.12,.99,2.45};
    floor.drinks[0].loose = LooseBody{{{-1.85,-1.22,.99},turn(vec_scale(right, 1.5))},{-.36,0,.13}};
    render(d,prepare(settle(floor,93)),{},"bottle-deck.png");
    auto aisle = update(pilot,{.seat=true});
    render(d,prepare(settle(aisle,seatTicks/2)),{},"stand-up.png");
    auto start = update(dispatch(),{.phone=PhoneAction::Toggle});
    render(d,prepare(settle(start,phoneTicks/2)),{},"reach.png");
}

static void captureTransfer(Display *d, const State &s, const char *name) {
    auto scene = prepare(s);
    std::printf("%s at %.1f s, home %.1f km, moon %.1f km, local %.2f\n",name,
                s.tick*dt,scene.system.planet.altitude*.001,scene.system.lunar.altitude*.001,
                scene.system.detail);
    std::string stem = std::string("transfer-") + name;
    render(d, scene, {}, (stem + ".png").c_str());
    render(d, prepare(s, View::Chase), {}, (stem + "-ship.png").c_str());
}

static Scene lookAtHome(State shot) {
    shot.orbit = {158.5 * rad, -chaseElevation(false)};
    auto view = prepare(shot, View::Chase);
    view.viewForward = unit(view.system.home);
    view.viewRight = unit(cross(view.viewForward, up));
    view.viewUp = cross(view.viewRight, view.viewForward);
    return view;
}

static void transferViews(Display *d) {
    auto s = transferStart();
    // Hold the camera and light fixed so only Home's weather changes.
    captureTransfer(d, s, "outbound");
    auto disc = lookAtHome(s);
    disc.zoom = 3;
    render(d, disc, {.hideHud=true}, "transfer-clouds.png");
    disc.weatherSeconds += 600;
    render(d, disc, {.hideHud=true}, "transfer-clouds-later.png");
    s.orbit = {132*rad,-14*rad};
    render(d,prepare(s,View::Chase),{},"transfer-lunar.png");
    s.orbit = {};
    for (int i=0;i<20000 && s.body==moon;++i) {
        auto next = update(s,{});
        if (next.body != s.body) captureTransfer(d, s, "before");
        s = next;
    }
    if (s.body!=practice) throw std::runtime_error("No lunar departure");
    captureTransfer(d, s, "after");
    s.orbit = {132*rad,-14*rad};
    render(d,prepare(s,View::Chase),{},"transfer-moon.png");
    s.orbit = {};
    for (auto [height,name] : std::array<std::pair<double,const char *>,5>{
            {{1000000,"cruise"},{180000,"arrival"},{110000,"blend"},{65000,"air"},{9300,"pass"}}}) {
        while (s.tick<1100/dt && altitude(s.position,s.body)>height) s = update(s,{});
        if (s.tick>=1100/dt || s.phase!=Phase::Flying) throw std::runtime_error("Missed flyby");
        captureTransfer(d, s, name);
        if (height == 110000) {
            // Compare both sides of the blend at the same position and instant.
            auto view = lookAtHome(s);
            view.system.detail = 0;
            render(d, view, {.hideHud=true}, "transfer-clouds-globe.png");
            view.system.detail = 1;
            render(d, view, {.hideHud=true}, "transfer-clouds-local.png");
        }
    }
}

static void stationViews(Display *d) {
    auto s = orbitalStart();
    render(d, prepare(s), {}, "orbit-cab.png");
    render(d, prepare(s, View::Chase), {}, "orbit-chase.png");
    s.cabLook = {0,-1.03};
    render(d, prepare(s), {}, "orbit-switch.png");
    s.cabLook = {.0,.31,1.85};
    Controls arm{};
    arm.clicks.set(size_t(Switch::Dock));
    s = update(s,arm);
    for (int i=0;i<70;++i) s = update(s,{.thrustAxes={0,0,1}});
    render(d, prepare(s), {}, "orbit-panel.png");
    for (int i=0;i<4800 && s.collar.mode == Capture::Armed;++i) s = update(s,{});
    check(s.collar.mode == Capture::Drawing);
    s.orbit = {-48*rad,-12*rad,1.65};
    render(d, prepare(s, View::Chase), {}, "orbit-catch.png");
    s = settle(s,strokeTicks/2);
    render(d, prepare(s, View::Chase), {}, "orbit-slide.png");
    s = settle(s,strokeTicks/2);
    check(s.collar.mode == Capture::Locked);
    render(d, prepare(s), {}, "orbit-seal.png");
    render(d, prepare(s, View::Chase), {}, "orbit-locked.png");
    s = settle(update(s,arm),strokeTicks);
    check(s.collar.mode == Capture::Free);
    render(d, prepare(s, View::Chase), {}, "orbit-release.png");
}

static void captureScene(Display *d, const std::string &dir, const Scene &scene, const char *name) {
    render(d, scene, {}, (dir + name).c_str());
}

static void captureService(Display *d, const std::string &dir, const State &s, const char *name,
                           View view = View::Cab) {
    captureScene(d, dir, prepare(s, view), name);
}

static void maintenanceViews(Display *d, const std::string &dir) {
    auto s = maintenanceStart();
    captureService(d, dir, s, "oil.png");
    s = update(s, {.serviceBay = true});
    captureService(d, dir, s, "covers.png");
    s = update(s, {.serviceTouches = {{Tool::Cover, 0}}});
    for(int i=0; i<coverTicks; ++i) s = update(s,{});
    s = update(s, {.serviceTouches = {{Tool::Test, 0}}});
    captureService(d, dir, s, "open.png");
    s = update(s, {.serviceTouches = {{Tool::Filter, 0}}});
    s = update(s, {.panY = 282});
    captureService(d, dir, s, "rack.png");
    s = update(s, {.serviceTouches = {{Tool::RackFilter, 0}}});
    s = update(s, {.panY = -282});
    s = update(s, {.serviceTouches = {{Tool::Filter, 0}}});
    for (int j=0; j<6; ++j) {
        s = update(s, {.serviceTouches = {{Tool::Fill, 0}}});
        for (int i=0; i<24; ++i) s = update(s,{});
    }
    s = update(s, {.serviceTouches = {{Tool::Test, 0}}});
    captureService(d, dir, s, "refill.png");
    s = update(s, {.serviceTouches = {{Tool::Cover, 0}}});
    for (int i=0; i<coverTicks; ++i) s = update(s,{});
    s = update(s, {.serviceBay = true});
    captureService(d, dir, s, "oil-ok.png");
}

static void washViews(Display *d, const std::string &dir) {
    auto s = washStart();
    captureService(d, dir, s, "wash.png");
    auto aisle = s;
    aisle.wash.pitch = -.5;
    aisle.wash.platform.x = 8.85;
    render(d, prepare(aisle), {}, (dir+"deck-left.png").c_str());
    aisle.wash.platform.x += 1.5;
    render(d, prepare(aisle), {}, (dir+"deck-right.png").c_str());
    for (int i=0; i<180; ++i)
        s = update(s, {.foam=true, .panX=1.65*std::cos(i*.04)});
    captureService(d, dir, s, "foam.png");
    for (int i=0; i<200; ++i) s = update(s, {});
    for (int i=0; i<55; ++i) s = update(s, {.rinse=true});
    captureService(d, dir, s, "rinse.png");
    for (int i=0; i<160; ++i) s = update(s, {});
    captureService(d, dir, s, "drain.png");
    for (int i=0; i<520; ++i) s = update(s, {.thrustAxes={0,0,-1}, .rotation={0,-1,0}});
    s=update(s,{.panY=240});
    captureService(d, dir, s, "lift.png",View::Chase);
    captureService(d, dir, s, "roof.png");
    s = update(s, {.serviceBay = true});
    captureService(d, dir, s, "serviced.png", View::Chase);
}

static void renderSmoke(Display *d) {
    auto properties = SDL_GetGPUDeviceProperties(d->gpu);
    std::printf("Device: %s\n", SDL_GetStringProperty(properties, SDL_PROP_GPU_DEVICE_NAME_STRING, "unknown"));
    const std::string dir = std::string("visual/") + SDL_GetGPUDeviceDriver(d->gpu) + "/";
    check(SDL_CreateDirectory(dir.c_str()));
    if (!loading(d, LoadStage::Depot, (dir + "loading.png").c_str())) return;
    auto s = dispatch();
    maintenanceViews(d,dir);
    washViews(d,dir);
    captureScene(d, dir, prepare(transferStart()), "transfer.png");
    captureScene(d, dir, prepare(transferStart(openingShift(),true), View::Chase), "arrival.png");
    captureScene(d, dir, prepare(orbitalStart()), "station-cab.png");
    captureScene(d, dir, prepare(orbitalStart(), View::Chase), "station.png");
    captureScene(d, dir, prepare(s), "cockpit.png");
    captureScene(d, dir, prepare(s, View::Chase), "chase.png");
    captureScene(d, dir, lunarView(195, -490, 255, 37, 38), "crater.png");
    captureScene(d, dir, lunarView(630, -980, 6, 0, 3), "floor.png");
    auto lift = dustLift(69);
    captureScene(d, dir, prepare(lift, View::Chase), "dust.png");
    lift.cabLook.y = .33;
    captureScene(d, dir, prepare(lift), "dust-cab.png");
    captureScene(d, dir, prepare(State{}), "weather.png");
    auto taxi = opening();
    taxi.ground.place = Place::Pilot;
    taxi.ground.bridges[size_t(Depot::Central)] = {};
    taxi.ground.shutter = {};
    taxi.solar.hour = 0;
    taxi.position = rotate(terminalFrame(Depot::Central), {0,moon.radius+eyeHeight,lampStation(1,1)});
    captureScene(d, dir, prepare(taxi), "taxi-cab.png");
    auto lane = taxi;
    lane.position = rotate(lane.attitude, {-1,moon.radius+eyeHeight,24});
    lane.cabLook = {0,.27,2};
    captureScene(d, dir, prepare(lane), "lane.png");
    auto monitor = receiving();
    monitor.cabLook = {-1.32, .11, 2.6};
    captureScene(d, dir, prepare(monitor), "rear.png");
    auto stowed = monitor;
    stowed.ground.bridges[size_t(Depot::NorthRidge)] = {};
    stowed.solar.hour = 0;
    captureScene(d, dir, prepare(stowed), "contact.png");
    stowed.position = rotate(stowed.attitude, {.82,moon.radius+eyeHeight,54});
    captureScene(d, dir, prepare(stowed), "reverse.png");
    auto swivel = settle(update(receiving(),{.seat=true}),seatTicks/2);
    captureScene(d, dir, prepare(swivel), "swivel.png");
    auto emptySeat = settle(swivel,seatTicks);
    emptySeat.cabLook = {1.63,.67};
    captureScene(d, dir, prepare(emptySeat),"chair.png");
    auto freeCab = dispatch();
    freeCab.phase = Phase::Flying;
    freeCab.position.y += 500;
    freeCab = settle(update(freeCab,{.seat=true}),seatTicks);
    freeCab.cabLook = {.7,.27};
    captureScene(d, dir, prepare(freeCab),"walking-flight.png");
    auto harness = receiving();
    harness.cabLook = {0,1.25};
    captureScene(d, dir, prepare(harness), "harness.png");
    auto aft = monitor;
    aft.ground.place = Place::Foot;
    aft.ground.feet = {-1.88,deck,stairPanel.z-.15};
    aft.cabLook = {-90*rad,.02};
    captureScene(d, dir, prepare(aft), "aft-console.png");
    aft.ground.bridges[size_t(Depot::NorthRidge)] = {};
    captureScene(d, dir, prepare(aft), "aft-release.png");
    auto miss = aft;
    miss.position = vec_add(miss.position, rotate(miss.attitude, {.84,0,-.5}));
    captureScene(d, dir, prepare(miss), "aft-miss.png");
    auto approach = aft;
    approach.position = vec_add(approach.position, rotate(approach.attitude, {.86,0,-.60}));
    approach.attitude = compose(approach.attitude, turn(vec_scale(up, (-5*rad))));
    const auto wall = prepare(approach);
    captureScene(d, dir, wall, "aft-link.png");
    // The cursor changes at the real button, even with the pressure lock on.
    if (!pointing({},approach,wall,1280,720,880,550) ||
        pointing({},approach,wall,1280,720,950,300) ||
        pointing({.screen = Screen::Pause},approach,wall,1280,720,880,550))
        throw std::runtime_error("Incorrect pointer at the rear console");
    auto brakeOff = approach;
    brakeOff.ground.parking = false;
    captureScene(d, dir, prepare(brakeOff), "aft-brake.png");
    auto scope = approach;
    scope.ground.place = Place::Pilot;
    scope.cabLook = {0,.27,2};
    captureScene(d, dir, prepare(scope), "coupling-offset.png");
    Controls stairs, request;
    stairs.clicks.set(size_t(Switch::OpenStair));
    request.clicks.set(size_t(Switch::BridgeRequest));
    auto pressed = settle(update(approach,stairs),buttonStroke);
    captureScene(d, dir, prepare(pressed), "aft-press.png");
    approach = settle(pressed,doorTime-buttonStroke);
    if (approach.ground.airstair.travel) throw std::runtime_error("Stairs opened into vacuum");
    approach = settle(update(approach,request),bridgeOpen-1);
    if (!atBerth(approach)) throw std::runtime_error("Offset bridge did not open");
    captureScene(d, dir, prepare(approach), "aft-connected.png");
    Controls unlock{};
    unlock.clicks.set(size_t(Switch::StairLock));
    approach = settle(update(approach,unlock),lockTicks);
    approach = settle(update(approach,stairs),doorTime);
    approach.ground.feet = {stairX,deck,hatch-.65};
    approach.cabLook = {180*rad,.54};
    captureScene(d, dir, prepare(approach), "stair-connected.png");

    aft.ground.aisleCamera = FreightCamera::Hold;
    captureScene(d, dir, prepare(aft), "aft-hold.png");
    monitor.cockpit.freightCamera = FreightCamera::Dock;
    captureScene(d, dir, prepare(monitor), "dock-cam.png");
    stowed.cockpit.freightCamera = FreightCamera::Dock;
    captureScene(d, dir, prepare(stowed), "no-signal.png");
    monitor.cockpit.freightCamera = FreightCamera::Hold;
    captureScene(d, dir, prepare(monitor), "hold.png");
    monitor.ground.shutter = {true,doorTime};
    captureScene(d, dir, prepare(monitor), "hold-open.png");
    monitor.cabLook = {0, .27, 2};
    captureScene(d, dir, prepare(monitor), "coupling.png");
    auto final = dispatch();
    final.phase = Phase::Flying;
    final.attitude = terminalFrame(Depot::NorthRidge);
    final.position = rotate(final.attitude, {-12,moon.radius+eyeHeight+24,35});
    final.velocity = rotate(final.attitude, {1,-2,-4});
    final.cabLook = {0, .27, 2};
    captureScene(d, dir, prepare(final), "landing.png");
    taxi.position = rotate(terminalFrame(Depot::Central), {0,moon.radius+eyeHeight,52});
    captureScene(d, dir, prepare(taxi, View::Chase), "taxi-lane.png");
    captureScene(d, dir, prepare(opening()), "warehouse.png");
    auto ramp = receiving();
    ramp.ground.place = Place::Foot;
    ramp.ground.shutter = {true,doorTime};
    ramp.ground.feet = {-1.06,0,hatch+.96};
    ramp.cabLook = {-.16,.13};
    captureScene(d, dir, prepare(ramp), "pallet-locked.png");
    Controls shut{};
    shut.clicks.set(size_t(Switch::CloseHatch));
    captureScene(d, dir, prepare(settle(update(ramp,shut),buttonStroke)), "hatch-press.png");
    ramp.ground.clamp = {};
    captureScene(d, dir, prepare(ramp), "pallet-free.png");
    ramp.ground.airstair = {true,doorTime};
    ramp.ground.feet = {stairX,deck,hatch-1.32};
    ramp.cabLook = {};
    captureScene(d, dir, prepare(ramp), "stair-entry.png");
    ramp.cabLook = {-.99,.4};
    captureScene(d, dir, prepare(ramp), "stair-panel.png");
    s.cabLook = {.26,.93};
    captureScene(d, dir, prepare(s), "pilot.png");
    auto foot = settle(update(opening(),{.seat=true}),seatTicks);
    foot.cabLook = {1.25,.1};
    captureScene(d, dir, prepare(foot), "empty-lift.png");
    foot.ground.feet = {-1.52, deck, hatch-7.15};
    foot.cabLook = {.63,.17};
    captureScene(d, dir, prepare(foot), "aisle.png");
    auto scan = receiving();
    scan.ground.place = Place::Foot;
    scan.ground.feet = {5.28, 0, -1.2};
    scan.cabLook.y = .155;
    scan = update(scan, {.phone = PhoneAction::Toggle});
    scan = update(scan, {.phone = PhoneAction::Scanner});
    captureScene(d, dir, prepare(settle(scan, phoneTicks)), "scanner.png");
}

static void faceTarget(State *s, Vec feet, Vec target) {
    s->ground.feet = feet;
    Vec v = vec_sub(vec_sub(target, feet), vec_scale(up, 1.65));
    s->cabLook = {std::atan2(v.x,-v.z), -std::atan2(v.y,std::hypot(v.x,v.z))};
}

static State tapPhone(const State &s, PhoneAction a) {
    auto next = update(s, {.phone = a});
    if (a == PhoneAction::Toggle) next = settle(next, phoneTicks);
    return next;
}

static void loadingViews(Display *d) {
    auto stall = tapPhone(warehouseStart(),PhoneAction::Toggle);
    const auto &pool = stall.bay.pools[size_t(Depot::Central)];
    faceTarget(&stall,{3.45,0,18.8},chargePort(*pool.spare));
    Controls take{};
    take.clicks.set(size_t(Switch::ChargeRight));
    stall = update(stall,take);
    if (pool.leads.hand != 1) throw std::runtime_error("Failed to take charge lead");
    render(d,prepare(stall),{},"lead-held.png");
    Controls drop{};
    drop.clicks.set(size_t(Switch::DropPlug));
    stall = settle(update(stall,drop),210);
    faceTarget(&stall,{3.42,0,19.32},*pool.leads.loose[1]);
    render(d,prepare(stall),{},"lead-floor.png");

    auto hold = opening();
    hold.ground.place = Place::Foot;
    faceTarget(&hold,{-.54,0,hatch+1.42},crateSeat);
    render(d,prepare(hold),{},"ball-mat.png");
    hold.bay.pallets[0] = {{.18,deck,hatch-.99},-.06,Support::Ship};
    render(d,prepare(hold),{},"crate-offset.png");
    Controls clamp{};
    clamp.clicks.set(size_t(Switch::PalletLever));
    hold = settle(update(hold,clamp),clampTicks/2);
    render(d,prepare(hold),{},"crate-centering.png");
    hold = settle(hold,clampTicks);
    render(d,prepare(hold),{},"crate-seated.png");
    render(d,prepare(update(receiving(),{.thrustAxes=forward})),{},"park-set.png");
}

static void freightViews(Display *d) {
    loadingViews(d);
    State s = receiving();
    s.ground.place = Place::Foot;
    s.ground.shutter = {true, doorTime};
    auto start = warehouseStart();
    render(d,prepare(start),{},"phone-gigs.png");
    start = tapPhone(start,PhoneAction::ResumeDispatch);
    render(d,prepare(start),{},"phone-tasks.png");
    auto rows = settle(update(start,{.phone=PhoneAction::Toggle}),phoneTicks);
    render(d,prepare(rows),{},"storage-rows.png");
    rows.ground.feet = {1.6,0,7};
    rows.cabLook = {90*rad,-.1};
    render(d,prepare(rows),{},"pump-shelf.png");
    rows.ground.feet = {5.7,0,7};
    rows.cabLook = {90*rad,-.87};
    render(d,prepare(rows),{},"shipment-slip.png");
    auto pump = start;
    pump.ground.feet = {5.6,0,pumpRack.z};
    pump.cabLook = {90*rad,-.83};
    pump = tapPhone(pump,PhoneAction::Scanner);
    pump = tapPhone(pump,PhoneAction::Read);
    if (!pump.phone.verified) throw std::runtime_error("Missed the pump label");
    render(d,prepare(pump),{},"phone-match.png");
    pump = tapPhone(pump,PhoneAction::Job);
    render(d,prepare(pump),{},"phone-confirm.png");
    render(d,prepare(tapPhone(pump,PhoneAction::Pickup)),{},"phone-completed.png");
    for (int i=0; i<glanceTicks; ++i)
        start = update(start,{.thrustAxes=forward,.look=true,.panX=3});
    render(d,prepare(start),{},"phone-look.png");
    auto empty = update(State{},{.phone=PhoneAction::Toggle});
    empty = settle(update(empty,{.phone=PhoneAction::Wms}),phoneTicks);
    render(d,prepare(empty),{},"phone-empty.png");
    faceTarget(&s, {0,0,-4.5},cellSocket);
    render(d, prepare(s), {}, "cell.png");
    faceTarget(&s, {-2.5,0,12.5},{.8,2.5,1});
    render(d, prepare(s), {}, "ridge-bay.png");
    faceTarget(&s, {5,0,-.4},badge);
    render(d, prepare(s), {}, "desk.png");
    faceTarget(&s, {-5.85,0,-1.2},shelf(1));
    render(d, prepare(s), {}, "parcels.png");
    faceTarget(&s, {0,0,-6.3},{0,deck+1.02,hatch-.16});
    s = tapPhone(s, PhoneAction::Toggle);
    s = tapPhone(s, PhoneAction::Scanner);
    s = tapPhone(s, PhoneAction::Read);
    if (!s.phone.verified) throw std::runtime_error("Could not scan the load");
    render(d, prepare(s), {}, "scan.png");
    s.bay.pallets[0] = {inbound, 0, Support::Floor, s.content.destination};
    faceTarget(&s, {5,0,-1.15}, badge);
    s = tapPhone(s, PhoneAction::Read);
    if (!paid(s.phone)) throw std::runtime_error("Missing signed receipt");
    render(d, prepare(s), {}, "signed.png");
    s = tapPhone(s, PhoneAction::Home);
    render(d, prepare(s), {}, "phone-home.png");
    s = tapPhone(s, PhoneAction::Licence);
    render(d, prepare(s), {}, "phone-licence.png");
    s = tapPhone(s, PhoneAction::Home);
    render(d, prepare(s), {.screen=Screen::Help}, "phone-help.png");
    s = tapPhone(s, PhoneAction::Wallet);
    render(d, prepare(s), {}, "phone-wallet.png");
    s = tapPhone(s, PhoneAction::Home);
    s = tapPhone(s, PhoneAction::Dialler);
    render(d, prepare(s), {}, "phone-numbers.png");
    s = tapPhone(s, PhoneAction::HomeLine);
    render(d, prepare(s), {}, "phone-dial.png");
    s = settle(s, 500);
    render(d, prepare(s), {}, "phone-call.png");
    s = tapPhone(s, PhoneAction::HangUp);
    s = tapPhone(s, PhoneAction::Home);
    s = tapPhone(s, PhoneAction::Store);
    render(d, prepare(s), {}, "phone-store.png");
    s = tapPhone(s, PhoneAction::DownloadAxle);
    s = settle(s, 140);
    s = tapPhone(s, PhoneAction::DownloadRush);
    render(d, prepare(s), {}, "phone-download.png");
    s = settle(s, installTicks);
    s = tapPhone(s, PhoneAction::Axle);
    render(d, prepare(s), {}, "phone-locked.png");
    s = tapPhone(s, PhoneAction::Home);
    render(d, prepare(s), {}, "phone-installed.png");
    s = tapPhone(s, PhoneAction::Rush);
    render(d, prepare(s), {}, "phone-register.png");
    s = tapPhone(s, PhoneAction::Register);
    render(d, prepare(s), {}, "phone-rush.png");
    s = tapPhone(s, PhoneAction::Book);
    render(d, prepare(s), {}, "phone-booked.png");
    s = tapPhone(s, PhoneAction::Gigs);
    render(d, prepare(s), {}, "gigs.png");
    s = tapPhone(s, PhoneAction::AcceptParcel);
    s = tapPhone(s, PhoneAction::Toggle);
    faceTarget(&s, {-5.85,0,-1.2},shelf(1));
    Controls take{};
    auto hit = cockpitHit(prepare(s),0,0);
    if (hit != Switch::ShelfMiddle) throw std::runtime_error("Missed parcel slot");
    take.clicks.set(size_t(hit));
    s = update(s,take);
    render(d, prepare(s), {}, "in-hand.png");

    s = opening();
    s.ground.place = Place::Foot;
    faceTarget(&s, {-4.98,0,3.5}, {-7.55,1.02,3.5});
    render(d, prepare(s), {}, "stock-gas.png");
    s = tapPhone(s, PhoneAction::Toggle);
    s = tapPhone(s, PhoneAction::Scanner);
    s = tapPhone(s, PhoneAction::Read);
    if (s.phone.scanCode != "CT-441" || s.phone.verified) throw std::runtime_error("Stock tag mismatch");
    render(d, prepare(s), {}, "stock-scan.png");
    s = tapPhone(s, PhoneAction::Gigs);
    render(d, prepare(s), {}, "gigs-dispatch.png");
    s = opening();
    auto &lift = s.bay.lifts[size_t(Depot::Central)];
    lift.truck.position = {-2.5,0,3.5};
    lift.truck.heading = -90 * rad;
    lift.lift = .85;
    for (int i=0; i<330 && !s.bay.pallets[2].leaking; ++i) s = update(s, {.thrustAxes=forward});
    if (!s.bay.pallets[2].leaking) throw std::runtime_error("Expected a broken valve");
    s = settle(s, 83);
    render(d, prepare(s), {}, "stock-strike.png");
    s.ground.place = Place::Foot;
    faceTarget(&s, {-4.6,0,5.67}, {-7.55,1.42,3.5});
    render(d, prepare(s), {}, "stock-vent.png");
    s = settle(s, 610);
    render(d, prepare(s), {}, "stock-empty.png");
    s = opening();
    render(d, prepare(s), {}, "licence-dock.png");
    s = dispatch();
    s.phase = Phase::Crashed;
    s = update(s, {.reset = true});
    render(d, prepare(s), {}, "licence-rescue.png");
    s = tapPhone(s, PhoneAction::Toggle);
    render(d, prepare(s), {}, "licence-revoked.png");
    s = tapPhone(s, PhoneAction::Toggle);
    s.ground.place = Place::Pilot;
    render(d, prepare(s), {}, "licence-reader.png");
    s = update(s,{.pilotView=PilotView::Overhead});
    render(d, prepare(s), {}, "licence-overhead.png");

    s = opening();
    lift.truck.position = {-2,0,8};
    s.bay.pallets[3].position = vec_add(lift.truck.position, vec_scale(forward, 2.42));
    s.bay.pallets[3].angle = 0;
    for (int i=0; i<720; ++i) s = update(s, {.rotation = vec_scale(up, -1)});
    if (!lift.tip.grounded) throw std::runtime_error("Expected the iron skid to catch the floor");
    s.orbit = {-118 * rad, -16 * rad};
    render(d, prepare(s, View::Chase), {}, "lift-overload.png");
    render(d, prepare(s), {}, "lift-nose.png");

    s = opening();
    lift.truck.position = {-2,0,8};
    lift.truck.speed = 1.8;
    lift.lift = 2.25;
    s.bay.pallets[0] = {vec_add(vec_add(lift.truck.position, vec_scale(forward, forkReach)), vec_scale(up, (lift.lift-slot))), 0, Support::Forks};
    for (int i=0; i<660; ++i) s = update(s, {.thrustAxes = vec_add(forward, right)});
    if (!onSide(lift)) throw std::runtime_error("Expected a rollover");
    s.orbit = {-22 * rad, -4 * rad};
    render(d, prepare(s, View::Chase), {}, "lift-roll.png");
    render(d, prepare(s), {}, "lift-side.png");
}

static void operatePanel(InputTest *test, Vec at, Switch expected, int hold = 0, int drag = 0) {
    auto &d = *test->display;
    auto &s = *test->state;
    auto &ui = test->ui;
    const int w = test->w, h = test->h;
    auto scene = prepare(s);
    Vec v = rotate(s.attitude, vec_sub(at, rotate(cockpitRest, scene.cabinEye)));
    double f = focalLength*cockpitScale*scene.zoom*panelScale(w,h)/dot(v,scene.viewForward);
    SDL_Event e{};
    e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    e.button.button = SDL_BUTTON_LEFT;
    e.button.x = w*.5+f*dot(v,scene.viewRight);
    e.button.y = h*.5-f*dot(v,scene.viewUp);
    if (windowHit(scene,w,h,e.button.x,e.button.y).control != expected)
        throw std::runtime_error("Missed cockpit control " + std::to_string(int(expected)));
    check(SDL_PushEvent(&e));
    if (drag) {
        SDL_Event motion{};
        motion.type = SDL_EVENT_MOUSE_MOTION;
        motion.motion.yrel = float(drag);
        check(SDL_PushEvent(&motion));
    }
    Exchange input{};
    if (!poll(&d,&input,&ui,s)) throw std::runtime_error("Interrupted panel test");
    s = update(s,input.pending);
    for (int i=1; i<hold; ++i) {
        s = update(s,{.heldButton=input.pending.heldButton});
        if (i==90) render(&d, prepare(s), ui, expected==Switch::Start ? "cold-cranking.png" : "cold-lifting.png");
        if (i==60 && expected==Switch::Lift)
            render(&d, prepare(update(s, {.pilotView=PilotView::Forward})), ui, "cold-hover.png");
    }
    e.type = SDL_EVENT_MOUSE_BUTTON_UP;
    check(SDL_PushEvent(&e));
    Exchange release{};
    if (!poll(&d,&release,&ui,s) || ui.drag || ui.heldButton!=Switch::None)
        throw std::runtime_error("Control failed to release");
    s = update(s,release.pending);
}

// Exercise the same hold, release and drag events as the pilot.
static void coldViews(Display *d) {
    State s = coldStart();
    auto test = windowTest(d, &s);
    auto &ui = test.ui;
    render(d, prepare(s), ui, "cold-cabin.png");
    render(d, prepare(update(s,{.pilotView=PilotView::Throttle})),ui,"cold-rail.png");
    s = update(s,{.pilotView=PilotView::Overhead});
    render(d, prepare(s), ui, "cold-roof.png");
    render(d, prepare(s), {.screen = Screen::Help}, "cold-help.png");
    for (int i : {0,1,2}) operatePanel(&test, powerKey(i),powerKeys[i]);
    s = settle(s,flowTicks);
    render(d, prepare(s), ui, "cold-primed.png");
    operatePanel(&test, powerKey(3),Switch::Start,startTicks);
    operatePanel(&test, powerKey(5),Switch::Avionics);
    for (int i : {0,1,3,4}) operatePanel(&test, lightKey(i),lightKeys[i]);
    operatePanel(&test, vec_add(overheadCentre, vec_scale(right, (420*overheadScale))),Switch::Engines);
    if (!s.ground.engines || !prepare(s).displays) throw std::runtime_error("Cold start failed");
    render(d, prepare(s), ui, "cold-running.png");
    s = update(s,{.pilotView=PilotView::Forward});
    render(d, prepare(s), ui, "cold-panel.png");
    s = update(s,{.pilotView=PilotView::Throttle});
    render(d, prepare(s), ui, "cold-throttle.png");
    operatePanel(&test, vec_add(throttleGrip(0), throttleDrag),Switch::Throttle,0,-50);
    if (s.throttle!=.25 || s.stickX || s.stickY) throw std::runtime_error("Throttle drag missed");
    render(d, prepare(s), ui, "cold-quarter.png");
    operatePanel(&test, prepare(s).grips[0].centre,Switch::Reverse);
    if (s.reverser.reverseSelected) throw std::runtime_error("Reverse latch moved without a pull");
    operatePanel(&test, prepare(s).grips[0].centre,Switch::Reverse,0,-32);
    operatePanel(&test, prepare(s).grips[3].centre,Switch::Fine);
    if (!s.fine || !s.reverser.reverseSelected) throw std::runtime_error("Missed thrust switches");
    render(d, prepare(s), ui, "cold-fine.png");
    operatePanel(&test, prepare(s).grips[3].centre,Switch::Fine);
    operatePanel(&test, prepare(s).grips[2].centre,Switch::Lift,370);
    if (s.primaryThrustRequested || s.fine) throw std::runtime_error("Thrust key failed to release");
    operatePanel(&test, prepare(s).grips[0].centre,Switch::Reverse,0,32);
    if (s.reverser.reverseSelected) throw std::runtime_error("Reverse latch failed to stow");
    operatePanel(&test, vec_add(throttleGrip(.25), throttleDrag),Switch::Throttle,0,-150);
    if (s.throttle != 1 || s.stickX || s.stickY) throw std::runtime_error("Full travel missed");
    render(d, prepare(s), ui, "cold-full.png");
    auto strafe = update(s,{.thrustAxes=vec_sub(right, up)});
    render(d,prepare(strafe),ui,"cold-rocker.png");
    s.cabLook = {.86,.58,2.4};
    render(d, prepare(s), ui, "cold-trigger.png");
    operatePanel(&test, prepare(s).grips[1].centre,Switch::Main,2);
    if (s.primaryThrustRequested) throw std::runtime_error("Trigger failed to release");
    auto pulled = update(s,{forward});
    render(d,prepare(pulled),ui,"cold-pulled.png");
    s.cabLook = {0,.84,1.4};
    render(d, prepare(s), ui, "cold-pedals.png");
    operatePanel(&test, pedalFace(-1,0),Switch::LeftPedal,2);
    if (s.rate.y<=0 || prepare(s).leftPedal) throw std::runtime_error("Left pedal missed");
    s = update(s,{.pilotView=PilotView::Forward});
    if (s.phase!=Phase::Flying) throw std::runtime_error("No lift after start");
    operatePanel(&test, rotate(cockpitRest, gearHandle(false)),Switch::Gear,0,-35);
    if (!s.cockpit.gearUp || s.stickX || s.stickY) throw std::runtime_error("Gear lever missed");
    s.cabLook = {-.81,.22,2.5};
    render(d, prepare(s), ui, "cold-gear.png");
    operatePanel(&test, rotate(cockpitRest, gearHandle(true)),Switch::Gear,0,35);
    if (s.cockpit.gearUp) throw std::runtime_error("Gear lever failed to lower");
    render(d, prepare(s), ui, "cold-down.png");
}

static void phoneInput(Display *d, State *s, SDL_Event event, PhoneAction expected) {
    Exchange input{};
    Overlay ui{};
    check(SDL_PushEvent(&event));
    if (!poll(d, &input, &ui, *s) || input.pending.phone != expected)
        throw std::runtime_error("Phone input missed its control, expected " +
            std::to_string(int(expected)) + ", got " + std::to_string(int(input.pending.phone)) +
            (ui.screen == Screen::Pause ? " while paused" : ""));
    *s = update(*s, input.pending);
    if (expected == PhoneAction::Toggle) *s = settle(*s, phoneTicks);
}

static void touchPhone(InputTest *test, TouchArea area, PhoneAction expected) {
    const int w = test->w, h = test->h;
    SDL_Event event{};
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = w*.5f + (area.x + area.w*.5 - 170)*panelScale(w,h);
    event.button.y = h*.5f + (area.y + area.h*.5 - 328)*panelScale(w,h);
    phoneInput(test->display, test->state, event, expected);
}

static void smoke(Display *d) {
    openCursors(d);
#ifdef __APPLE__
    check(d->arrow && d->glove);
#endif
    if (d->arrow && d->glove) {
        check(SDL_SetCursor(d->glove));
        check(SDL_SetCursor(d->arrow));
    }
    playerViews(d);
    dustViews(d);
    freightViews(d);
    departureViews(d);
    State s = dispatch();
    render(d, prepare(s), {}, "pad.png");
    render(d, prepare(State{}), {}, "practice.png");
    // Exercise the same SDL key, pointer and window-to-device conversion as a player.
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.scancode = SDL_SCANCODE_T;
    const SDL_Event toggle = event;
    phoneInput(d, &s, toggle, PhoneAction::Toggle);
    render(d, prepare(s), {}, "phone.png");
    auto phoneTest = windowTest(d, &s);
    const int w = phoneTest.w, h = phoneTest.h;
    event = {};
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = w * .5f + 75 * panelScale(w, h);
    event.button.y = h * .5f - 190 * panelScale(w, h);
    phoneInput(d, &s, event, PhoneAction::Scanner);
    touchPhone(&phoneTest, phoneBack,PhoneAction::Job);
    touchPhone(&phoneTest, deliveryScan,PhoneAction::Scanner);
    touchPhone(&phoneTest, homeKey,PhoneAction::Home);
    touchPhone(&phoneTest, appTile(int(App::Store)),PhoneAction::Store);
    touchPhone(&phoneTest, storeButton(0),PhoneAction::DownloadRush);
    touchPhone(&phoneTest, homeKey,PhoneAction::Home);
    touchPhone(&phoneTest, appTile(int(App::Wms)),PhoneAction::Wms);
    if (s.phone.page != PhonePage::Gigs) throw std::runtime_error("WMS missed the gig list");
    touchPhone(&phoneTest, gigRow(0),PhoneAction::ResumeDispatch);
    touchPhone(&phoneTest, loadScan,PhoneAction::Scanner);
    phoneInput(d, &s, toggle, PhoneAction::Toggle);
    if (!prepare(s).phoneDocked) throw std::runtime_error("Phone did not return to the dock");
    render(d, prepare(s), {}, "cockpit.png");
    // Look down at the right console. A touch must never grab the stick.
    auto nav = update(s, {.pilotView=PilotView::Computer});
    render(d, prepare(nav), {}, "flight-computer.png");
    event.button.x = w * .5f;
    event.button.y = h * .5f - 115 * panelScale(w, h);
    Exchange touch{};
    Overlay tabletView{};
    check(SDL_PushEvent(&event));
    if (!poll(d, &touch, &tabletView, nav) || tabletView.drag ||
        update(nav, touch.pending).computer.page != Page::Legs)
        throw std::runtime_error("Flight computer missed LEGS");
    auto via = update(s, {.taps = {{NavKey::Insert}, {NavKey::Choose, int(Fix::East)}, {NavKey::Execute}}});
    render(d, prepare(via), {}, "via-east.png");
    auto guided = s;
    guided.phase = Phase::Flying;
    guided.cockpit.hudSelected = true;
    guided.cockpit.hudTravel = combinerTicks;
    guided.attitude = turn(vec_scale(right, (-1550 / moon.radius)));
    guided.position = rotate(guided.attitude, {15, moon.radius + eyeHeight + 45, 0});
    guided.velocity = rotate(guided.attitude, {3, -1, -49});
    render(d, prepare(guided), {}, "guided-ar.png");
    guided.cabLook.x = -.38;
    render(d, prepare(guided), {}, "guided-look.png");
    render(d, lunarView(0, -650, 74, 8, 14), {}, "valley.png");
    render(d, lunarView(370, -780, 6, 55, 10), {}, "rim.png");
    render(d, lunarView(-240, -380, 1, 92, 11), {}, "rocks.png");
    render(d, lunarView(630, -980, 6, 0, 3), {}, "floor.png");
    render(d, lunarView(-165, 170, 215, 14, 41), {}, "central.png");
    render(d, lunarView(140, -1800, 220, -65, 46), {}, "north.png");
    render(d, lunarView(0, 0, 8000, 0, 52), {}, "high.png");
    // Keep the camera fixed as the ship turns and the sun crosses the side glass.
    auto light = s;
    light.cockpit.cabinLight = false;
    light.cabLook.x = 2.96;
    render(d, prepare(light), {}, "sun-door.png");
    light.cockpit.tint = 1;
    render(d, prepare(light), {}, "tint-door.png");
    light.cockpit.tint = 0;
    light.attitude = turn(vec_scale(up, (-105 * rad)));
    render(d, prepare(light), {}, "shade-door.png");
    light.cabLook.x = 0;
    light.attitude = turn(vec_scale(up, (-154 * rad)));
    render(d, prepare(light), {}, "side-sun.png");
    Vec dark = vec_scale(sunDirection(light.solar), -1);
    light.position = vec_scale(dark, (moon.radius + groundHeight(dark, moon) + eyeHeight));
    light.attitude = turn(vec_scale(unit(cross(up, light.position)), std::acos(dot(up, unit(light.position)))));
    render(d, prepare(light), {}, "night.png");
    light.cockpit.floods = light.cockpit.headlights = true;
    render(d, prepare(light), {}, "night-lights.png");
    Overlay camera{};
    Exchange views{};
    SDL_Event cycle = toggle;
    cycle.key.scancode = SDL_SCANCODE_V;
    for (auto expected : {View::Chase, View::Cab}) {
        check(SDL_PushEvent(&cycle));
        if (!poll(d, &views, &camera, s) || camera.camera != expected)
            throw std::runtime_error("Flight camera cycle failed");
    }
    render(d, prepare(s, View::Chase), {}, "chase.png");
    render(d, prepare(update(s, {.panX = -630, .panY = -55, .orbit = true}), View::Chase),
           {}, "chase-orbit.png");
    // Check the moving hardware without plume glare, with the engines idle.
    auto bells = s;
    bells.orbit = {-21.5 * rad, -17 * rad, 2.1};
    bells.cockpit.steering = Steering::Gimbal;
    render(d, prepare(bells, View::Chase), {}, "nozzles.png");
    for (int i = 0; i < 16; ++i) bells = update(bells, {.rotation = up});
    render(d, prepare(bells, View::Chase), {}, "nozzles-roll.png");
    // Inspect the roof and engine caps from the opposite side of the loading door.
    auto exterior = s;
    exterior.orbit = {128.5 * rad, -12 * rad, 2.05};
    render(d, prepare(exterior, View::Chase), {}, "chase-nose.png");
    exterior.orbit = {158.5 * rad, 65 * rad, 2.05};
    render(d, prepare(exterior, View::Chase), {}, "chase-roof.png");
    exterior.orbit = {158.5 * rad, -17 * rad, 2.5};
    exterior.cockpit.tint = 1;
    render(d, prepare(exterior, View::Chase), {}, "chase-tint.png");
    checkSunMenu(d, s);
    checkWeatherViews(d);
    checkMouse(d);
    checkSwitches(d, s);
    auto bank = update(s, {.mouseX = -150, .mouseY = 150});
    render(d, prepare(bank), {}, "stick.png");
    render(d, prepare(update(s, {.mouseX = 150, .mouseY = -150})), {}, "pull.png");
    render(d, prepare(update(s, {.panX = 245, .panY = 188})), {}, "armrest.png");
    constexpr float scrollSteps[][2] = {{3, 1}, {-3, -1}, {.25f, .25f}};
    for (const auto &[amount, expected] : scrollSteps) {
        Exchange wheel{};
        Overlay controls{};
        SDL_Event scroll{};
        scroll.type = SDL_EVENT_MOUSE_WHEEL;
        scroll.wheel.y = amount;
        check(SDL_PushEvent(&scroll));
        if (!poll(d, &wheel, &controls, s) || wheel.pending.wheel != expected)
            throw std::runtime_error("Throttle wheel expected " + std::to_string(expected) +
                                     ", got " + std::to_string(wheel.pending.wheel) +
                                     (controls.screen == Screen::Pause ? " while paused" : ""));
    }
    render(d, prepare(update(s, {.thrustAxes = up})), {}, "throttle.png");
    render(d, prepare(update(s, {.panX = 180, .panY = 45})), {}, "side.png");
    s = update(s, {.wheel = 20});
    for (int i = 0; i < 400; i++) {
        s = update(s, {.thrustAxes = up});
        if (i == 14) {
            auto glance = update(s, {.thrustAxes = up, .pilotView = PilotView::Throttle});
            render(d, prepare(glance), {}, "spool.png");
        }
    }
    auto flyby = s;
    for (int i = 0; i < 100; ++i) flyby = update(flyby, {forward});
    render(d, prepare(flyby, View::Chase), {}, "flyby.png");
    Controls steer{.thrustAxes = vec_add(forward, up), .mouseX = 150};
    steer.clicks.set(size_t(Switch::Gimbal));
    auto vectored = update(flyby, steer);
    for (int i = 0; i < 24; ++i) vectored = update(vectored, {vec_add(forward, up)});
    render(d, prepare(vectored, View::Chase), {}, "gimbal.png");
    vectored.orbit = {-21.5 * rad, -72 * rad, 1.65};
    render(d, prepare(vectored, View::Chase), {}, "gimbal-lift.png");
    render(d, prepare(update(s, {vec_add(up, right)}), View::Chase), {}, "lift-jets.png");
    render(d, prepare(update(s, {.panY = 345})), {}, "footwell.png");
    render(d, prepare(update(s, {.panX = 1046})), {}, "bulkhead.png");
    render(d, prepare(update(s, {.panX = 520})), {}, "starboard.png");
    render(d, prepare(update(s, {.panY = -470})), {}, "roof.png");
    render(d, prepare(update(s, {.panY = 498})), {}, "seat.png");

    Exchange input{};
    Overlay ui{};
    event = toggle;
    event.key.scancode = SDL_SCANCODE_X;
    check(SDL_PushEvent(&event));
    if (!poll(d, &input, &ui, s) || !input.pending.toggleReverser)
        throw std::runtime_error("Reverser input missed");
    auto approach = s;
    approach.velocity = {3, -1, -42};
    approach = update(approach, input.pending);
    render(d, prepare(approach), {}, "deploy.png");
    for (int i = 0; i < 119; ++i) {
        approach = update(approach, {});
        if (i == 58) render(d, prepare(approach, View::Chase), {}, "buckets.png");
    }
    for (int i = 0; i < 90; ++i)
        approach = update(approach, {.thrustAxes = forward});
    render(d, prepare(approach), {}, "reverse.png");
    render(d, prepare(approach, View::Chase), {}, "reverse-burn.png");
    render(d, prepare(update(approach, {.thrustAxes = vec_sub(up, right), .wheel = -87, .fine = true})),
           {}, "jets.png");
    while (s.phase == Phase::Flying)
        s = update(s, {});
    render(d, prepare(s), {}, "impact.png");
    s = update(s, {.reset = true});
    render(d, prepare(s), {}, "cab.png");
    render(d, prepare(update(s, {.panX = -180, .panY = -270})), {}, "fixtures.png");
    render(d, prepare(update(s, {.panX = -210, .panY = 85})), {}, "monitor.png");
    render(d, prepare(update(s, {.panX = 180, .panY = 115})), {}, "speedometer.png");
    auto slow = update(s,{.wheel = -3, .panX = 180, .panY = 115});
    render(d, prepare(slow), {}, "fork-limit.png");
    render(d, prepare(update(slow,{.fine=true})), {}, "fork-creep.png");
    render(d, prepare(s), {.screen=Screen::Help}, "fork-controls.png");
    render(d, prepare(s, View::Chase), {}, "bay.png");
    render(d, prepare(update(s, {.panX = -850, .panY = -60, .orbit = true}), View::Chase),
           {}, "bay-orbit.png");
    render(d, prepare(settle(update(s, {.phone = PhoneAction::Toggle}),phoneTicks)), {}, "shift.png");
    auto corner = s;
    for (int i = 0; i < 160; ++i)
        corner = update(corner, {.thrustAxes = vec_add(forward, (i > 105 ? right : Vec{}))});
    corner.orbit = {-112 * rad, -22 * rad, 1.85};
    render(d, prepare(corner, View::Chase), {}, "rear-steer.png");
    render(d, prepare(corner), {}, "turning.png");
    s = settle(s, 180, {.thrustAxes = forward});
    render(d, prepare(s), {}, "forks.png");
    s = settle(s, 220, {.thrustAxes = forward});
    render(d, prepare(s), {}, "mast.png");
    s = settle(s, 300, {.rotation = vec_scale(up, (-1))});
    render(d, prepare(s), {}, "carrying.png");
    s = settle(s, 690, {.thrustAxes = forward});
    render(d, prepare(s), {}, "sill.png");
    s = settle(s, 510, {.thrustAxes = forward});
    render(d, prepare(s), {}, "hatch.png");
    render(d, prepare(s, View::Chase), {}, "hold.png");
    s = settle(s, 250, {.rotation = up});
    if (s.bay.pallets[0].support != Support::Ship) throw std::runtime_error("Pallet missed the cargo deck");
    render(d, prepare(s), {}, "secured.png");
    s = settle(s, 220, {.thrustAxes = vec_scale(forward, (-1))});
    render(d, prepare(s), {}, "unloaded.png");
    render(d, prepare(s, View::Chase), {}, "loaded.png");
    s = dispatch();
    const auto ridge = padFrame(Depot::NorthRidge);
    s.attitude = ridge;
    s.position = rotate(ridge, {0, moon.radius + eyeHeight + 53, 175});
    s.phase = Phase::Flying;
    s.velocity = rotate(ridge, {0, -2, -53});
    s.fuelKg = s.content.fuelKg * .55;
    s.ship.massKg -= s.content.fuelKg - s.fuelKg;
    render(d, prepare(update(s, {})), {}, "approach.png");
    render(d, prepare(update(s, {.setSun = SolarClock{0}})), {}, "approach-night.png");
    auto dry = s;
    dry.ship.massKg -= dry.fuelKg;
    dry.fuelKg = 0;
    render(d, prepare(update(dry, {.thrustAxes = up, .wheel = 20})), {}, "empty.png");
    s.position = vec_scale(padNormal(Depot::NorthRidge), (moon.radius + eyeHeight + 60));
    s.velocity = {};
    render(d, prepare(s, View::Chase), {}, "ridge.png");
    s.position = vec_scale(padNormal(Depot::NorthRidge), (moon.radius + eyeHeight + .001));
    s.velocity = vec_scale(padNormal(Depot::NorthRidge), -1);
    s = update(s, {});
    render(d, prepare(s), {}, "receipt.png");
    s = State{};
    s.throttle = 1;
    s.position.y += 70000;
    s.phase = Phase::Flying;
    s.load = 0;
    s.velocity.x = std::sqrt(g * practice.radius * practice.radius / s.position.y);
    s.attitude = turn(vec_scale(right, (-20 * rad)));
    render(d, prepare(s), {}, "orbit.png");
    // Allow for the throttle and main engine to spool up before the 16 s at full load.
    for (int i = 0; i < 20 * 120 && !s.pilot.unconsciousTicks; ++i) {
        s = update(s, {.thrustAxes = forward});
        if (i == 13 * 120 - 1) render(d, prepare(s), {}, "tunnel.png");
    }
    render(d, prepare(s), {}, "blackout.png");
    if (!s.pilot.unconsciousTicks) throw std::runtime_error("Sustained burn did not cause blackout");
    render(d, prepare({}), {.screen = Screen::Help}, "help.png");

    timeView(d, "Ship chase", prepare(dispatch(), View::Chase));
    timeView(d, "Forklift chase", prepare(opening(), View::Chase));

    // Warm up after the synchronous screenshot readbacks.
    for (int i = 0; i < 12; ++i)
        render(d, prepare({}), {});

    // Go through the same input exchange, worker, preparation and present as live play.
    Exchange e{};
    std::jthread physics(simulate, &e);
    auto begin = Clock::now();
    send(&e, {.thrustAxes = up, .wheel = 20}, true, false);
    bool presented = false;
    int samples = 0;
    double totalMs = 0;
    auto observed = Clock::time_point{};
    auto change = begin + std::chrono::milliseconds(50);
    int count = 0;
    // From idle, full lift takes about two seconds to overcome Earth gravity.
    while (Clock::now() - begin < std::chrono::seconds(3)) {
        SDL_PumpEvents();
        if (Clock::now() >= change) {
            // Alternate left and right thrust at 20 Hz while continuing to lift.
            send(&e, {.thrustAxes = vec_add(up, vec_scale(right, ((samples % 2 == 0) ? 1 : -1)))}, true, false);
            change = Clock::now() + std::chrono::milliseconds(50);
        }
        auto snap = readSnapshot(&e);
        render(d, prepare(snap->state), {});
        ++count;
        if (snap->lastInput > observed) {
            observed = snap->lastInput;
            totalMs += std::chrono::duration<double, std::milli>(Clock::now() - observed).count();
            ++samples;
        }
        if (!presented && snap->state.output.lift > 0) {
            std::printf(
                "Lift input to first present call completed: %.1f ms\n",
                std::chrono::duration<double, std::milli>(Clock::now() - snap->lastInput).count());
            presented = true;
        }
    }
    auto latest = readSnapshot(&e);
    std::printf("Three seconds: %d frames, %llu ticks, %llu late ticks\n", count,
                (unsigned long long)latest->state.tick, (unsigned long long)latest->lateTicks);
    if (samples > 0)
        std::printf("Mean input to present: %.1f ms over %d changes\n", totalMs / samples, samples);
    // Replay the lift input for the same number of ticks, including engine startup.
    State expected{};
    for (uint64_t i = 0; i < latest->state.tick; ++i)
        expected = update(expected, {.thrustAxes = up, .wheel = i == 0 ? 20. : 0.});
    if (!presented || latest->state.phase != Phase::Flying ||
        std::abs(latest->state.position.y - expected.position.y) > .01)
        throw std::runtime_error("No liftoff during GPU check");
}

static void firstFrame(Display *d) {
    SDL_PumpEvents();
    int x{}, y{}, width{}, height{};
    SDL_GetWindowPosition(d->window, &x, &y);
    SDL_GetWindowSize(d->window, &width, &height);
    std::printf("First frame ready (%.0f ms, %dx%d at %d,%d, %s, %s).\n", double(SDL_GetTicks()),
                width, height, x, y,
                SDL_GetWindowFlags(d->window) & SDL_WINDOW_FULLSCREEN ? "fullscreen" : "windowed",
                SDL_GetKeyboardFocus() == d->window ? "focused" : "background");
}

static int mainMenu(Display *d, bool startup, const char *loadingCapture = nullptr, OperatorId *id = nullptr) {
    Overlay ui{.screen = Screen::Title};
    capturePointer(d, ui);
    if (d->arrow) check(SDL_SetCursor(d->arrow));
    auto began = Clock::now();
    for (;;) {
        auto frame = Clock::now();
        auto scene = titleView(std::chrono::duration<double>(frame - began).count());
        render(d, scene, ui);
        if (startup) {
            firstFrame(d);
            startup = false;
        }
        int choice = pollTitle(d, &ui);
        if (choice == exitGame) return exitGame;
        if (choice >= 0) {
            if (choice == 0 && id) *id = ui.character;
            render(d, scene, {.screen=Screen::Starting, .selection=choice}, loadingCapture);
            return choice;
        }
        // The slow pan needs only 30 frames per second.
        std::this_thread::sleep_until(frame + std::chrono::milliseconds(33));
    }
}

// A session owns its simulation thread. Returning joins it before the next
// scenario starts, while the display and decoded sounds stay loaded.
static bool playScenario(Display *d, Playback *audio, State start, bool startup) {
    Exchange e{};
    e.latest = std::make_shared<const Snapshot>(Snapshot{start, Clock::now()});
    Overlay ui{};
    // Let the driver build the first frame before starting the simulation clock.
    render(d, prepare(start), ui);
    if (startup) firstFrame(d);
    ui.unfocused = SDL_GetKeyboardFocus() != d->window;
    std::jthread physics(simulate, &e);
    auto lastInput = Clock::time_point{};
    auto shown = readSnapshot(&e);
    while (poll(d, &e, &ui, shown->state)) {
        if (ui.screen == Screen::Title) {
            play(audio, {}, {});
            return true;
        }
        capturePointer(d, ui, shown->state.wash.active && !shown->state.wash.hands);
        Cues sounds{};
        auto snapshot = readSnapshot(&e, &sounds);
        if (shown->state.ground.place != snapshot->state.ground.place) {
            ui.camera = View::Cab;
            ui.dev = ui.scrubbing = false;
        }
        shown = snapshot;
        displayFrame(d, ui, audio, snapshot->state, sounds);
        if (snapshot->lastInput > lastInput) {
            lastInput = snapshot->lastInput;
            double ms = std::chrono::duration<double, std::milli>(Clock::now() - lastInput).count();
            SDL_LogDebug(SDL_LOG_CATEGORY_APPLICATION, "input to present %.2f ms", ms);
        }
    }
    return false;
}

static void clickMenu(int w, int h, Screen screen, int i) {
    double k = panelScale(w,h);
    auto area = menuButton(screen, i, w/k, h/k);
    for (auto type : {SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
        SDL_Event event{};
        event.type = type;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.x = float((area.x + area.w/2)*k);
        event.button.y = float((area.y + area.h/2)*k);
        check(SDL_PushEvent(&event));
    }
}

static void pumpMenu(Display *d, Exchange *e, Overlay *ui, const State &s) {
    if (!poll(d, e, ui, s)) throw std::runtime_error("Menu check interrupted");
}

static void menuSmoke(Display *d) {
    render(d, titleView(0), {.screen = Screen::Title}, "menu.png");
    render(d, titleView(24), {.screen = Screen::Title, .selection=demoButton}, "menu-pan.png");
    render(d, titleView(72), {.screen = Screen::Title, .selection=exitButton}, "menu-quit.png");
    render(d, titleView(24), {.screen = Screen::Demos}, "menu-demos.png");
    int w{}, h{};
    check(SDL_GetWindowSize(d->window, &w, &h));
    for (int i = 0; i < scenarioCount; ++i) {
        if (i == 0) {
            clickMenu(w, h, Screen::Title, 0);
            clickMenu(w, h, Screen::Character, 2);
            SDL_Event typed{};
            typed.type = SDL_EVENT_TEXT_INPUT;
            typed.text.text = "ada luu";
            check(SDL_PushEvent(&typed));
            pushKey(SDL_SCANCODE_BACKSPACE);
            clickMenu(w, h, Screen::Character, startShift);
        } else {
            clickMenu(w, h, Screen::Title, demoButton);
            clickMenu(w, h, Screen::Demos, i - 1);
        }
        const char *capture = i == 0 ? "menu-loading.png" :
                              scenarios[i].flag == "--transfer" ? "menu-loading-demo.png" : nullptr;
        OperatorId id{};
        if (mainMenu(d, false, capture, &id) != i || scenarioIndex(scenarios[i].flag) != i)
            throw std::runtime_error("Wrong scenario");
        if (i == 0 && (id.name != "ADA LU" || id.look != 2)) throw std::runtime_error("Character setup failed");
        if (i == 0) render(d,titleView(0),{.screen=Screen::Character,.selection=startShift,.character=id},"menu-character.png");
        auto start = menuStart(i, id);
        render(d, prepare(start), {}, i == 0 ? "menu-chair.png" : nullptr);
        if (i == 0) {
            start = settle(start, 57, {.thrustAxes=forward});
            render(d,prepare(start),{},"menu-sit.png");
            start = settle(update(start, {.seat=true}),seatTicks);
            if (start.ground.place != Place::Pilot) throw std::runtime_error("Missed pilot seat");
            render(d,prepare(settle(start,combinerTicks/2)),{},"menu-hud.png");
            auto seated = settle(start,combinerTicks);
            render(d,prepare(seated),{},"menu-departure.png");
            auto lean = seated;
            lean.rider.lean.z = -2.4 * rad;
            lean.rider.compression = -.032;
            render(d,prepare(lean),{},"menu-hud-lean.png");
            auto look = seated;
            look.cabLook = {48 * rad,-10 * rad};
            render(d,prepare(look),{},"menu-hud-right.png");
            look.cabLook = {-65 * rad,0};
            render(d,prepare(look),{},"menu-hud-left.png");
            render(d,prepare(settle(update(seated,{.seat=true}),seatTicks)),{},"menu-hud-stowed.png");
            auto taxi = receiving();
            taxi.cockpit.hudSelected = true;
            taxi.cockpit.hudTravel = combinerTicks;
            taxi.ground.bridges[size_t(Depot::NorthRidge)] = {};
            taxi.position = rotate(taxi.attitude, {.45,moon.radius+eyeHeight,40});
            render(d,prepare(taxi),{},"menu-inbound.png");
            auto sideways = taxi;
            sideways.position = vec_scale(padNormal(Depot::NorthRidge),moon.radius+eyeHeight);
            sideways.attitude = padFrame(Depot::NorthRidge);
            render(d,prepare(sideways),{},"menu-align.png");
            taxi.computer.active = directRoute(Depot::Central);
            render(d,prepare(taxi),{},"menu-outbound.png");
            auto card = tapPhone(start,PhoneAction::Toggle);
            card = tapPhone(card,PhoneAction::Home);
            render(d,prepare(tapPhone(card,PhoneAction::Licence)),{},"menu-licence.png");
        }
    }
    clickMenu(w, h, Screen::Title, demoButton);
    clickMenu(w, h, Screen::Demos, backButton);
    clickMenu(w, h, Screen::Title, exitButton);
    if (mainMenu(d, false) != exitGame) throw std::runtime_error("Back or exit failed");
    pushKey(SDL_SCANCODE_UP);
    pushKey(SDL_SCANCODE_RETURN);
    pushKey(SDL_SCANCODE_ESCAPE);
    pushKey(SDL_SCANCODE_DOWN);
    pushKey(SDL_SCANCODE_RETURN);
    pushKey(SDL_SCANCODE_ESCAPE);
    pushKey(SDL_SCANCODE_RETURN);
    pushKey(SDL_SCANCODE_RIGHT);
    pushKey(SDL_SCANCODE_RETURN);
    OperatorId keyboardId{};
    if (mainMenu(d, false, nullptr, &keyboardId) != 0 || keyboardId.look != 1 || keyboardId.name != OperatorId{}.name)
        throw std::runtime_error("Keyboard character setup failed");
    pushKey(SDL_SCANCODE_DOWN);
    pushKey(SDL_SCANCODE_DOWN);
    pushKey(SDL_SCANCODE_RETURN);
    pushKey(SDL_SCANCODE_RETURN);
    if (mainMenu(d, false) != scenarioIndex("--warehouse")) throw std::runtime_error("Demo selection failed");

    auto arrival = menuStart(scenarioIndex("--warehouse"));
    render(d,prepare(settle(arrival,bootTicks/2)),{},"menu-boot-progress.png");
    render(d,prepare(settle(arrival,bootTicks+revealTicks/2)),{},"menu-reveal.png");
    render(d,prepare(settle(arrival,wmsTapTick-5)),{},"menu-tap.png");
    arrival = settle(arrival,startupTicks);
    render(d,prepare(arrival),{},"menu-gigs.png");
    Exchange pending{};
    Overlay active{};
    pumpMenu(d,&pending,&active,arrival);
    auto phoneTest = windowTest(d,&arrival);
    touchPhone(&phoneTest,gigRow(0),PhoneAction::ResumeDispatch);
    render(d,prepare(arrival),{},"menu-work-order.png");
    touchPhone(&phoneTest,loadTask,PhoneAction::Scanner);
    touchPhone(&phoneTest,phoneBack,PhoneAction::Job);
    arrival = settle(update(arrival,{.phone=PhoneAction::Toggle}),phoneTicks);
    render(d,prepare(arrival),{},"menu-entrance.png");
    arrival.ground.feet = {0.,0.,8.};
    arrival.cabLook = {180*rad,-.15};
    render(d,prepare(arrival),{},"menu-pool.png");
    arrival.ground.feet = {4.,0.,18.9};
    arrival.cabLook = {-.16,.35};
    render(d,prepare(arrival),{},"menu-charge.png");
    arrival.ground.feet = {2.6,0.,9.1};
    arrival.cabLook = {1.21,.08};
    render(d,prepare(arrival),{},"menu-rack.png");
    arrival.ground.feet = {6.8,0.,16.45};
    arrival.cabLook = {180*rad,.02};
    render(d,prepare(arrival),{},"menu-workshop.png");
    auto ridge = receiving();
    ridge.ground.place = Place::Foot;
    faceTarget(&ridge,{0.,0.,11.},{0.,2.3,19.});
    render(d,prepare(ridge),{},"menu-ridge-pool.png");
    faceTarget(&ridge,{6.8,0.,16.45},boostCradle);
    render(d,prepare(ridge),{},"menu-ridge-service.png");
    faceTarget(&ridge,{5.28,0,-1.1},badge);
    ridge.phone = newGame().phone;
    ridge = tapPhone(ridge,PhoneAction::Toggle);
    render(d,prepare(ridge),{},"menu-receiving.png");
    render(d,prepare(tapPhone(ridge,PhoneAction::Scanner)),{},"menu-badge.png");
    State s = opening();
    Exchange e{};
    Overlay ui{};
    pumpMenu(d, &e, &ui, s);
    render(d, prepare(s), ui, "menu-playing.png");
    render(d, prepare(dispatch()), {.screen = Screen::Help}, "menu-flight.png");
    render(d, prepare(receiving()), {.screen = Screen::Help}, "menu-taxi.png");
    render(d, prepare(update(s, {.seat=true})), {.screen = Screen::Help}, "menu-walking.png");
    auto wash = washStart();
    render(d, prepare(wash), {.screen = Screen::Help}, "menu-wash.png");
    Exchange washInput{};
    Overlay washUI{};
    pushKey(SDL_SCANCODE_F);
    pumpMenu(d,&washInput,&washUI,wash);
    if (!update(wash,washInput.pending).wash.hands) throw std::runtime_error("F failed to stow lance");
    auto service = update(maintenanceStart(), {.serviceBay=true});
    render(d, prepare(service), {.screen = Screen::Help}, "menu-maintenance.png");
    pushKey(SDL_SCANCODE_H);
    pushKey(SDL_SCANCODE_P);
    pumpMenu(d, &e, &ui, s);
    if (ui.screen == Screen::Help || e.paused) throw std::runtime_error("Old shortcut still active");
    pushKey(SDL_SCANCODE_F1);
    pumpMenu(d, &e, &ui, s);
    if (ui.screen != Screen::Help || !e.paused) throw std::runtime_error("F1 failed to pause");
    render(d, prepare(s), ui, "menu-help.png");
    pushKey(SDL_SCANCODE_ESCAPE);
    pumpMenu(d, &e, &ui, s);
    if (ui.screen == Screen::Help || e.paused) throw std::runtime_error("Escape failed to close help");
    pushKey(SDL_SCANCODE_F1);
    pumpMenu(d, &e, &ui, s);
    pushKey(SDL_SCANCODE_F1);
    pumpMenu(d, &e, &ui, s);
    if (ui.screen != Screen::Play || e.paused) throw std::runtime_error("F1 failed to close help");
    ui.drag = SDL_BUTTON_RIGHT;
    capturePointer(d, ui);
    pushKey(SDL_SCANCODE_ESCAPE);
    pushKey(SDL_SCANCODE_T);
    pushKey(SDL_SCANCODE_R);
    pumpMenu(d, &e, &ui, s);
    if (ui.drag || ui.screen != Screen::Pause || !e.paused || e.pending.reset || e.pending.phone != PhoneAction::None)
        throw std::runtime_error("Pause leaked input");
    capturePointer(d, ui);
    if (SDL_GetWindowRelativeMouseMode(d->window)) throw std::runtime_error("Pause kept the pointer");
    render(d, prepare(s), ui, "menu-pause.png");
    clickMenu(w, h, Screen::Pause, 0);
    pumpMenu(d, &e, &ui, s);
    if (ui.screen != Screen::Play || e.paused) throw std::runtime_error("Resume failed");
    pushKey(SDL_SCANCODE_ESCAPE);
    pumpMenu(d, &e, &ui, s);
    pushKey(SDL_SCANCODE_ESCAPE);
    pumpMenu(d, &e, &ui, s);
    if (ui.screen != Screen::Play || e.paused) throw std::runtime_error("Escape failed to resume");
    pushKey(SDL_SCANCODE_ESCAPE);
    clickMenu(w, h, Screen::Pause, 1);
    pumpMenu(d, &e, &ui, s);
    if (ui.screen != Screen::Title) throw std::runtime_error("Exit to menu failed");
}

static void run(std::string_view option) {
    Display d{};
    // Keep keyboard and mouse input from other apps out of scripted checks.
    const bool capture = option == "--central-smoke" || option == "--player-smoke" || option == "--drinks-smoke" || option == "--cold-smoke" ||
                         option == "--menu-smoke" || option == "--freight-smoke" ||
                         option == "--departure-smoke" || option == "--weather-smoke" ||
                         option == "--maintenance-smoke" || option == "--wash-smoke" ||
                         option == "--transfer-smoke" || option == "--orbit-smoke" ||
                         option == "--render-smoke" || option == "--dust-smoke" ||
                         option == "--title-shots" || option == "--smoke";
    auto mode = option == "--lunar-bench" ? WindowMode::Benchmark : capture ? WindowMode::Capture : WindowMode::Play;
    if (!open(&d, mode)) return;
    std::printf("GPU: %s\n", SDL_GetGPUDeviceDriver(d.gpu));
    if (option == "--central-smoke") return districtViews(&d);
    if (option == "--player-smoke") return playerViews(&d);
    if (option == "--drinks-smoke") return drinkViews(&d);
    if (option == "--menu-smoke") return menuSmoke(&d);
    if (option == "--cold-smoke") { coldViews(&d); return checkSwitches(&d,dispatch()); }
    if (option == "--freight-smoke") return freightViews(&d);
    if (option == "--title-shots") return titleShots(&d);
    if (option == "--lunar-bench") return lunarBenchmark(&d);
    if (option == "--maintenance-smoke") return maintenanceViews(&d,"");
    if (option == "--wash-smoke") return washViews(&d,"");
    if (option == "--transfer-smoke") return transferViews(&d);
    if (option == "--orbit-smoke") return stationViews(&d);
    if (option == "--render-smoke") return renderSmoke(&d);
    if (option == "--dust-smoke") return dustViews(&d);
    if (option == "--departure-smoke") {
        int w{}, h{};
        check(SDL_GetRenderOutputSize(d.renderer, &w, &h));
        std::printf("Output %d x %d\n", w, h);
        return departureViews(&d);
    }
    if (option == "--weather-smoke") return checkWeatherViews(&d);
    if (option == "--smoke") return smoke(&d);
    if (!loading(&d, LoadStage::World)) return;
    openingShift();
    openCursors(&d);
    Playback audio{};
    if (!loading(&d, LoadStage::Audio)) return;
    open(&audio);
    if (!loading(&d, LoadStage::FirstFrame)) return;
#ifdef __APPLE__
    // Cocoa resizes the window again when it finishes entering its fullscreen Space.
    SDL_SyncWindow(d.window);
#endif
    int choice = scenarioIndex(option);
    bool startup = true;
    for (;;) {
        OperatorId id{};
        if (choice < 0) {
            choice = mainMenu(&d, startup, nullptr, &id);
            if (choice == exitGame) return;
            startup = false;
        }
        if (!playScenario(&d, &audio, menuStart(choice, id), startup)) return;
        startup = false;
        choice = -1;
    }
}

#endif

int main(int argc, char **argv) {
    try {
        SDL_SetHint(SDL_HINT_VIDEO_MAC_FULLSCREEN_MENU_VISIBILITY, "0");
        check(SDL_Init(SDL_INIT_VIDEO));
        run(argc > 1 ? argv[1] : "");
#ifndef __EMSCRIPTEN__
        SDL_Quit();
#endif
        return 0;
    } catch (const std::exception &ex) {
        std::fprintf(stderr, "Flight playground: %s\n", ex.what());
        SDL_Quit();
        return 1;
    }
}
