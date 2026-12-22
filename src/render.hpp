#pragma once
#include "prepare.hpp"
#include <SDL3/SDL.h>

struct Display {
    SDL_Window *window{};
    SDL_GPUDevice *gpu{};
    SDL_Renderer *renderer{};
    SDL_GPUShader *shader{};
    SDL_GPURenderState *world{};
    ~Display();
    Display() = default;
    Display(const Display &) = delete;
    Display &operator=(const Display &) = delete;
};
struct Overlay {
    bool paused{}, help{}, captured{}, down{};
};

void open(Display &d);
void render(Display &d, const Scene &frame, Overlay ui, const char *capture = nullptr);
void check(bool ok);
