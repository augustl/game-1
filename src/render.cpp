#include "render.hpp"
#include "hud.hpp"
#include <memory>
#include <stdexcept>

void check(bool ok) {
    if (!ok) throw std::runtime_error(SDL_GetError());
}

Display::~Display() {
    if (world) SDL_DestroyGPURenderState(world);
    if (shader) SDL_ReleaseGPUShader(gpu, shader);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (gpu) SDL_DestroyGPUDevice(gpu);
    if (window) SDL_DestroyWindow(window);
}

void open(Display &d) {
    d.window = SDL_CreateWindow("Flight playground", 1280, 720,
                                SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    check(d.window);
    SDL_SetWindowMinimumSize(d.window, 960, 540);
#ifdef __APPLE__
    constexpr auto format = SDL_GPU_SHADERFORMAT_MSL;
    constexpr auto entry = "main0";
#else
    constexpr auto format = SDL_GPU_SHADERFORMAT_SPIRV;
    constexpr auto entry = "main";
#endif
    d.gpu = SDL_CreateGPUDevice(format, false, nullptr);
    check(d.gpu);
    d.renderer = SDL_CreateGPURenderer(d.gpu, d.window);
    check(d.renderer);
    SDL_SetRenderVSync(d.renderer, 1);
    check(SDL_SetRenderDrawBlendMode(d.renderer, SDL_BLENDMODE_BLEND));
    SDL_GPUShaderCreateInfo shader{};
    std::unique_ptr<void, decltype(&SDL_free)> bytes(SDL_LoadFile(PLANET_SHADER, &shader.code_size),
                                                     SDL_free);
    check(bool(bytes));
    shader.code = static_cast<const Uint8 *>(bytes.get());
    shader.entrypoint = entry;
    shader.format = format;
    shader.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    shader.num_uniform_buffers = 1;
    d.shader = SDL_CreateGPUShader(d.gpu, &shader);
    check(d.shader);
    SDL_GPURenderStateCreateInfo info{};
    info.fragment_shader = d.shader;
    d.world = SDL_CreateGPURenderState(d.renderer, &info);
    check(d.world);
}

struct Float4 {
    float x, y, z, w;
    Float4(Vec v, double a) : x(float(v.x)), y(float(v.y)), z(float(v.z)), w(float(a)) {}
};

void render(Display &d, const Scene &s, Overlay ui, const char *capture) {
    auto *r = d.renderer;
    int w, h;
    check(SDL_GetRenderOutputSize(r, &w, &h));
    if (!w || !h) return;
    const Float4 camera[] = {{s.eye, length(s.eye) - radius},
                             {s.viewRight, double(w)},
                             {s.viewUp, double(h)},
                             {s.viewForward, radius},
                             {beacon, padRadius}};
    check(SDL_SetGPURenderStateFragmentUniforms(d.world, 0, camera, sizeof camera));
    check(SDL_SetGPURenderState(r, d.world));
    check(SDL_SetRenderDrawColor(r, 255, 255, 255, 255));
    check(SDL_RenderFillRect(r, nullptr));
    check(SDL_SetGPURenderState(r, nullptr));
    auto vertices = prepareHud(s, ui, w, h);
    check(SDL_RenderGeometry(r, nullptr, vertices.data(), int(vertices.size()), nullptr, 0));
    if (capture) {
        auto *pixels = SDL_RenderReadPixels(r, nullptr);
        check(pixels);
        bool ok = SDL_SavePNG(pixels, capture);
        SDL_DestroySurface(pixels);
        check(ok);
    }
    check(SDL_RenderPresent(r));
}
