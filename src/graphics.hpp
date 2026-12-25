#pragma once
#include <SDL3/SDL.h>
#include <initializer_list>
#include <span>
#include <vector>

#ifdef __EMSCRIPTEN__
struct Texture {
    int w, h;
    SDL_PixelFormat format;
    unsigned texture{}, framebuffer{};
};
struct Pass {
    unsigned program{};
    std::vector<Texture *> samplers;
};
#else
using Texture = SDL_Texture;
struct Pass {
    SDL_GPUShader *shader{};
    SDL_GPURenderState *state{};
};
#endif

struct Display;
enum class WindowMode { Play, Capture, Benchmark };
struct TextureBinding {
    const char *name;
    Texture *texture;
};

void openDevice(Display &, WindowMode);
void closeDevice(Display &);
void outputSize(Display &, int &w, int &h);
Texture *texture(Display &, int w, int h, SDL_PixelFormat = SDL_PIXELFORMAT_RGBA32,
                 SDL_TextureAccess = SDL_TEXTUREACCESS_TARGET);
void destroy(Texture *&);
void upload(Texture *, const SDL_Color *);
void load(Display &, Pass &, const char *path, std::initializer_list<TextureBinding> = {});
void release(Display &, Pass &);
void drawPass(Display &, const Pass &, Texture *source, Texture *target,
              const void *uniforms, unsigned bytes, bool warm = false);
void geometry(Display &, Texture *target, std::span<const SDL_Vertex>);
void copyScene(Display &, Texture *, const SDL_FRect *source = nullptr, const SDL_FRect *dest = nullptr);
void crosshair(Display &, SDL_FRect dest, float scale);
void present(Display &, const char *capture);
