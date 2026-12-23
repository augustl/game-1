#pragma once
#include "prepare.hpp"
#include <SDL3/SDL.h>
#include <algorithm>

inline float panelScale(int w, int h) {
    return std::min(w / 1180.f, h / 720.f);
}

struct Display {
    SDL_Window *window{};
    SDL_GPUDevice *gpu{};
    SDL_Renderer *renderer{};
    SDL_Texture *faces{};
    SDL_GPUShader *shader{}, *bayShader{};
    SDL_GPURenderState *world{}, *warehouse{};
    ~Display();
    Display() = default;
    Display(const Display &) = delete;
    Display &operator=(const Display &) = delete;
};
struct Overlay {
    bool paused{}, help{}, down{};
    Switch knob{Switch::None};
    float detentMotion{};
    bool stepped{};
    Uint64 lookStart{};
    float lookMotion{};
    Uint8 drag{}; // The mouse button that owns the current drag, or zero.
};

void open(Display &d);
void render(Display &d, const Scene &frame, Overlay ui, const char *capture = nullptr);
void check(bool ok);
