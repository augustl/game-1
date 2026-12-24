#include "render.hpp"
#include "hud.hpp"
#include <memory>
#include <stdexcept>

void check(bool ok) {
    if (!ok) throw std::runtime_error(SDL_GetError());
}

Display::~Display() {
    if (warehouse) SDL_DestroyGPURenderState(warehouse);
    if (bayShader) SDL_ReleaseGPUShader(gpu, bayShader);
    if (chase) SDL_DestroyGPURenderState(chase);
    if (chaseShader) SDL_ReleaseGPUShader(gpu, chaseShader);
    if (world) SDL_DestroyGPURenderState(world);
    if (shader) SDL_ReleaseGPUShader(gpu, shader);
    if (faces) SDL_DestroyTexture(faces);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (gpu) SDL_DestroyGPUDevice(gpu);
    if (window) SDL_DestroyWindow(window);
}

void open(Display &d) {
    d.window = SDL_CreateWindow("Lunar Freight", 1280, 720,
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
    d.faces = SDL_CreateTexture(d.renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET,
                                1280 * faceScale, 720 * faceScale);
    check(d.faces);
    check(SDL_SetTextureScaleMode(d.faces, SDL_SCALEMODE_LINEAR));
    check(SDL_SetTextureBlendMode(d.faces, SDL_BLENDMODE_NONE));
    auto load = [&](const char *path, SDL_GPUShader *&handle, SDL_GPURenderState *&state) {
        SDL_GPUShaderCreateInfo shader{};
        std::unique_ptr<void, decltype(&SDL_free)> bytes(SDL_LoadFile(path, &shader.code_size),
                                                         SDL_free);
        check(bool(bytes));
        shader.code = static_cast<const Uint8 *>(bytes.get());
        shader.entrypoint = entry;
        shader.format = format;
        shader.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
        shader.num_uniform_buffers = 1;
        shader.num_samplers = 1;
        handle = SDL_CreateGPUShader(d.gpu, &shader);
        check(handle);
        SDL_GPURenderStateCreateInfo info{};
        info.fragment_shader = handle;
        state = SDL_CreateGPURenderState(d.renderer, &info);
        check(state);
    };
    load(PLANET_SHADER, d.shader, d.world);
    load(CHASE_SHADER, d.chaseShader, d.chase);
    load(WAREHOUSE_SHADER, d.bayShader, d.warehouse);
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
    const bool bay = s.job == Job::Warehouse;
    auto *pass = bay ? d.warehouse : s.camera == View::Chase ? d.chase : d.world;
    const float scale = panelScale(w, h);
    auto lift = s.liftCameras.value_or(LiftCameras{});
    Float4 camera[] = {
        {s.eye, bay ? s.baySeconds : length(s.eye) - s.body.radius},
        {s.viewRight, double(w)},
        {s.viewUp, double(h)},
        {s.viewForward, bay ? s.zoom : s.body.radius},
        {beacon, padRadius},
        {destination(), s.job == Job::Practice ? 0. : routeLength},
        {s.bay.truck.position, s.bay.truck.heading},
        {s.bay.pallet, s.bay.palletAngle},
        {{s.bay.lift, deck, hatch}, forkReach},
        {lift.mast, double(s.liftCameras.has_value())},
        {lift.leftTip, double(s.loadStatus == LoadStatus::Secured)},
        {{forkScreen.x, forkScreen.y, forkScreen.w}, forkScreen.h},
        {s.driverLean.v, s.driverLean.w},
        {buildings[0].centre, 0},
        {buildings[0].halfSize, 0},
        {buildings[1].centre, 0},
        {buildings[1].halfSize, 0},
        {buildings[2].centre, 0},
        {buildings[2].halfSize, 0},
        {ridgeWall.centre, 0},
        {ridgeWall.halfSize, 0},
        {{scale * cockpitScale * s.zoom, double(s.camera == View::Chase), double(s.phase == Phase::Crashed)}, double(s.showNavigation)},
        {s.cabinToView.v, s.cabinToView.w},
        {s.cabinEye, double(s.hud.fuelFraction.has_value())},
        {cockpitRest.apply(up), buttonStep},
        {gloveButton, buttonWidth},
        {firstButton, buttonHeight},
        {stripCentre, stripScale},
        {{strip.x, strip.y, strip.w}, strip.h},
        {{s.cover, s.blade, s.swept}, focalLength},
        {{double(s.headlights), double(s.floods), s.tint}, s.gearExtension},
        {s.worldToShip.v, s.worldToShip.w},
        {s.sunlight, double(s.cabinLight)},
        {{s.stickX, s.stickY, 0}, 0},
        {{double(s.nav), double(s.amberFlash), double(s.redFlash)}, double(s.whiteFlash)},
        {{s.ship.type.gearHalfWidth, s.ship.type.gearHalfLength, eyeHeight}, gearStroke},
        {s.worldToShip.apply(unit(s.eye)), double(s.sunVisible)},
        {s.padLamps[0], 0}, {s.padLamps[1], 0}, {s.padLamps[2], 0}, {s.padLamps[3], 0},
        {s.chaseOffset, double(s.cabinLight)},
        {{s.hud.engines.output.main, s.hud.engines.output.lift, deck}, double(s.towerFlash)},
        {s.vents[0], s.reverserExtension}, {s.vents[1], s.exhaustSeconds},
        {s.vents[2], 0}, {s.vents[3], 0}};
    if (bay) {
        // The warehouse uses the slots after driverLean for running gear.
        const auto &truck = s.bay.truck;
        camera[4].w = float(truck.braking);
        camera[13] = {s.chassis.tilt.v, s.chassis.tilt.w};
        camera[14] = {{s.chassis.heave, forklift.radius, truck.steering}, truck.speed};
        for (int i = 0; i < 4; ++i) {
            const auto &wheel = truck.wheels[i];
            camera[15 + i] = {wheelCentre(forklift, i) + up * wheel.ground, wheel.angle};
        }
        const auto &[fl, fr, rl, rr] = truck.wheels;
        camera[19] = {{fl.spin, fr.spin, rl.spin}, rr.spin};
    }
    // The freighter exterior never samples the instrument sheet. The
    // forklift still shows its gauges through the open sides of the cab.
    if (bay || s.camera == View::Cab) {
        auto faces = instrumentFaces(s);
        check(SDL_SetRenderTarget(r, d.faces));
        check(SDL_SetRenderDrawColor(r, 0, 0, 0, 0));
        check(SDL_RenderClear(r));
        if (!faces.empty()) check(SDL_RenderGeometry(r, nullptr, faces.data(), int(faces.size()), nullptr, 0));
        check(SDL_SetRenderTarget(r, nullptr));
    }

    check(SDL_SetGPURenderStateFragmentUniforms(pass, 0, camera, sizeof camera));
    check(SDL_SetGPURenderState(r, pass));
    check(SDL_RenderTexture(r, d.faces, nullptr, nullptr));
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
