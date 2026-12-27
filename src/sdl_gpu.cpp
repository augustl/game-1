#include "render.hpp"
#include <array>
#include <memory>

#ifdef __APPLE__
static constexpr auto format = SDL_GPU_SHADERFORMAT_MSL;
static constexpr auto entry = "main0";
#else
static constexpr auto format = SDL_GPU_SHADERFORMAT_SPIRV;
static constexpr auto entry = "main";
#endif

void openDevice(Display *d, WindowMode mode) {
    // Use the desktop resolution and avoid recreating the window during fullscreen entry.
    SDL_WindowFlags flags = mode == WindowMode::Play ? SDL_WINDOW_RESIZABLE | SDL_WINDOW_FULLSCREEN
                                                     : SDL_WINDOW_HIDDEN;
#ifdef __APPLE__
    flags |= SDL_WINDOW_METAL;
#else
    flags |= SDL_WINDOW_VULKAN;
#endif
    if (mode != WindowMode::Capture) flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;
    d->window = SDL_CreateWindow("Dock & Stock", 1280, 720, flags);
    check(d->window);
    SDL_SetWindowMinimumSize(d->window, 960, 540);
    if (mode == WindowMode::Play) {
        SDL_RaiseWindow(d->window);
        SDL_PumpEvents();
    }
    d->gpu = SDL_CreateGPUDevice(format, false, nullptr);
    check(d->gpu);
    d->renderer = SDL_CreateGPURenderer(d->gpu, d->window);
    check(d->renderer);
    if (mode == WindowMode::Benchmark) check(SDL_SetRenderVSync(d->renderer, 0));
    else SDL_SetRenderVSync(d->renderer, 1);
    check(SDL_SetRenderDrawBlendMode(d->renderer, SDL_BLENDMODE_BLEND));
    SDL_GPUSamplerCreateInfo sampler{};
    sampler.min_filter = sampler.mag_filter = SDL_GPU_FILTER_LINEAR;
    sampler.address_mode_u = sampler.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    d->skySampler = SDL_CreateGPUSampler(d->gpu, &sampler);
    check(d->skySampler);
}

void closeDevice(Display *d) {
    if (d->skySampler) SDL_ReleaseGPUSampler(d->gpu, d->skySampler);
    if (d->renderer) SDL_DestroyRenderer(d->renderer);
    if (d->gpu) SDL_DestroyGPUDevice(d->gpu);
    if (d->window) SDL_DestroyWindow(d->window);
}

void outputSize(Display *d, int *w, int *h) {
    check(SDL_GetRenderOutputSize(d->renderer, w, h));
}

Texture *texture(Display *d, int w, int h, SDL_PixelFormat format, SDL_TextureAccess access) {
    auto *t = SDL_CreateTexture(d->renderer, format, access, w, h);
    check(t);
    check(SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR));
    check(SDL_SetTextureBlendMode(t, SDL_BLENDMODE_NONE));
    return t;
}

void destroy(Texture **t) {
    if (*t) SDL_DestroyTexture(*t);
    *t = nullptr;
}

void upload(Texture *t, const SDL_Color *pixels) {
    check(SDL_UpdateTexture(t, nullptr, pixels, t->w * sizeof(SDL_Color)));
}

void release(Display *d, Pass *p) {
    if (p->state) SDL_DestroyGPURenderState(p->state);
    if (p->shader) SDL_ReleaseGPUShader(d->gpu, p->shader);
}

static SDL_GPUTexture *gpuTexture(SDL_Texture *texture) {
    auto props = SDL_GetTextureProperties(texture);
    auto *handle = SDL_GetPointerProperty(props, SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER, nullptr);
    check(handle);
    return static_cast<SDL_GPUTexture *>(handle);
}

void load(Display *d, Pass *p, const char *path, std::initializer_list<TextureBinding> textures) {
    SDL_GPUShaderCreateInfo shader{};
    std::unique_ptr<void, decltype(&SDL_free)> bytes(SDL_LoadFile(path, &shader.code_size),
                                                     SDL_free);
    check(bool(bytes));
    shader.code = static_cast<const Uint8 *>(bytes.get());
    shader.entrypoint = entry;
    shader.format = format;
    shader.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    shader.num_uniform_buffers = 1;
    shader.num_samplers = 1 + textures.size();
    p->shader = SDL_CreateGPUShader(d->gpu, &shader);
    check(p->shader);
    SDL_GPURenderStateCreateInfo info{};
    info.fragment_shader = p->shader;
    std::vector<SDL_GPUTextureSamplerBinding> bindings{};
    for (auto binding : textures) bindings.push_back({gpuTexture(binding.texture), d->skySampler});
    info.num_sampler_bindings = bindings.size();
    info.sampler_bindings = bindings.data();
    p->state = SDL_CreateGPURenderState(d->renderer, &info);
    check(p->state);
}

void drawPass(Display *d, const Pass &p, Texture *source, Texture *target,
              const void *uniforms, unsigned bytes, bool warm) {
    auto *r = d->renderer;
    check(SDL_SetRenderTarget(r, target));
    check(SDL_SetGPURenderStateFragmentUniforms(p.state, 0, uniforms, bytes));
    check(SDL_SetGPURenderState(r, p.state));
    if (warm) {
        std::array<SDL_Vertex, 3> triangle{};
        check(SDL_RenderGeometry(r, source, triangle.data(), int(triangle.size()), nullptr, 0));
    } else check(SDL_RenderTexture(r, source, nullptr, nullptr));
    check(SDL_SetGPURenderState(r, nullptr));
}

void geometry(Display *d, Texture *target, std::span<const SDL_Vertex> vertices) {
    auto *r = d->renderer;
    check(SDL_SetRenderTarget(r, target));
    if (target) {
        check(SDL_SetRenderDrawColor(r, 0, 0, 0, 0));
        check(SDL_RenderClear(r));
    }
    if (!vertices.empty()) check(SDL_RenderGeometry(r, nullptr, vertices.data(), int(vertices.size()), nullptr, 0));
}

void copyScene(Display *d, Texture *scene, const SDL_FRect *source, const SDL_FRect *dest) {
    check(SDL_SetRenderTarget(d->renderer, nullptr));
    check(SDL_RenderTexture(d->renderer, scene, source, dest));
}

void crosshair(Display *d, SDL_FRect dest, float k) {
    auto *r = d->renderer;
    float x = dest.x + dest.w/2, y = dest.y + dest.h/2;
    check(SDL_SetRenderDrawColor(r, 255, 62, 37, 215));
    check(SDL_RenderLine(r, dest.x + 9*k, y, dest.x + dest.w - 9*k, y));
    check(SDL_RenderLine(r, x, y - 6*k, x, y + 6*k));
}

void present(Display *d, const char *capture) {
    auto *r = d->renderer;
    if (capture) {
        auto *pixels = SDL_RenderReadPixels(r, nullptr);
        check(pixels);
        bool ok = SDL_SavePNG(pixels, capture);
        SDL_DestroySurface(pixels);
        check(ok);
    }
    check(SDL_RenderPresent(r));
}
