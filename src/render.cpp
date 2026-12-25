#include "render.hpp"
#include "freight.hpp"
#include "hud.hpp"
#include "weather.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <span>
#include <stdexcept>

void check(bool ok) {
    if (!ok) throw std::runtime_error(SDL_GetError());
}

Display::~Display() {
    if (wash) SDL_DestroyGPURenderState(wash);
    if (washShader) SDL_ReleaseGPUShader(gpu, washShader);
    if (cameras) SDL_DestroyGPURenderState(cameras);
    if (feedShader) SDL_ReleaseGPUShader(gpu, feedShader);
    if (warehouse) SDL_DestroyGPURenderState(warehouse);
    if (bayShader) SDL_ReleaseGPUShader(gpu, bayShader);
    if (cabin) SDL_DestroyGPURenderState(cabin);
    if (cabinShader) SDL_ReleaseGPUShader(gpu, cabinShader);
    if (terrain) SDL_DestroyGPURenderState(terrain);
    if (terrainShader) SDL_ReleaseGPUShader(gpu, terrainShader);
    if (deckView) SDL_DestroyGPURenderState(deckView);
    if (deckShader) SDL_ReleaseGPUShader(gpu, deckShader);
    if (interior) SDL_DestroyGPURenderState(interior);
    if (interiorShader) SDL_ReleaseGPUShader(gpu, interiorShader);
    if (chase) SDL_DestroyGPURenderState(chase);
    if (chaseShader) SDL_ReleaseGPUShader(gpu, chaseShader);
    if (world) SDL_DestroyGPURenderState(world);
    if (shader) SDL_ReleaseGPUShader(gpu, shader);
    if (dust) SDL_DestroyGPURenderState(dust);
    if (dustShader) SDL_ReleaseGPUShader(gpu, dustShader);
    if (weather) SDL_DestroyGPURenderState(weather);
    if (weatherShader) SDL_ReleaseGPUShader(gpu, weatherShader);
    if (bake) SDL_DestroyGPURenderState(bake);
    if (heightShader) SDL_ReleaseGPUShader(gpu, heightShader);
    if (layer) SDL_DestroyTexture(layer);
    if (scene) SDL_DestroyTexture(scene);
    if (detail) SDL_DestroyTexture(detail);
    if (heights) SDL_DestroyTexture(heights);
    if (skySampler) SDL_ReleaseGPUSampler(gpu, skySampler);
    if (atmosphere) SDL_DestroyTexture(atmosphere);
    if (noise) SDL_DestroyTexture(noise);
    if (film) SDL_DestroyTexture(film);
    if (aisleCam) SDL_DestroyTexture(aisleCam);
    if (freightCam) SDL_DestroyTexture(freightCam);
    if (feeds) SDL_DestroyTexture(feeds);
    if (faces) SDL_DestroyTexture(faces);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (gpu) SDL_DestroyGPUDevice(gpu);
    if (arrow) SDL_DestroyCursor(arrow);
    if (glove) SDL_DestroyCursor(glove);
    if (window) SDL_DestroyWindow(window);
}

constexpr int skyWidth = 576, skyHeight = 324;

// Adjacent slices of a repeating 3D noise field share the red and green
// channels. A one-pixel border lets the linear filter cross a tile edge.
static SDL_Texture *cloudNoise(SDL_Renderer *renderer) {
    constexpr int size = 256;
    std::vector<SDL_Color> pairs;
    for (int y = -1; y <= size; ++y)
        for (int x = -1; x <= size; ++x) {
            auto pair = weatherNoise(x, y);
            pairs.push_back({pair.lower, pair.upper, 0, 255});
        }
    auto *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                                      size + 2, size + 2);
    check(texture);
    check(SDL_UpdateTexture(texture, nullptr, pairs.data(), (size + 2) * sizeof(SDL_Color)));
    check(SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE));
    check(SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR));
    return texture;
}

bool open(Display &d, WindowMode mode) {
    // Without an exclusive display mode SDL uses the current desktop resolution.
    SDL_WindowFlags flags = mode == WindowMode::Play ? SDL_WINDOW_RESIZABLE | SDL_WINDOW_FULLSCREEN
                                                     : SDL_WINDOW_HIDDEN;
    // Avoid recreating the native window during the fullscreen transition.
#ifdef __APPLE__
    flags |= SDL_WINDOW_METAL;
    constexpr auto format = SDL_GPU_SHADERFORMAT_MSL;
    constexpr auto entry = "main0";
#else
    flags |= SDL_WINDOW_VULKAN;
    constexpr auto format = SDL_GPU_SHADERFORMAT_SPIRV;
    constexpr auto entry = "main";
#endif
    if (mode != WindowMode::Capture) flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;
    d.window = SDL_CreateWindow("Dock & Stock", 1280, 720, flags);
    check(d.window);
    SDL_SetWindowMinimumSize(d.window, 960, 540);
    if (mode == WindowMode::Play) {
        // Request activation once. The window manager can decline it.
        SDL_RaiseWindow(d.window);
        SDL_PumpEvents();
    }
    d.gpu = SDL_CreateGPUDevice(format, false, nullptr);
    check(d.gpu);
    d.renderer = SDL_CreateGPURenderer(d.gpu, d.window);
    check(d.renderer);
    auto progress = [&](LoadStage stage) {
        return mode != WindowMode::Play || loading(d, stage);
    };
    check(SDL_SetRenderDrawBlendMode(d.renderer, SDL_BLENDMODE_BLEND));
    if (!progress(LoadStage::Displays)) return false;
    if (mode == WindowMode::Benchmark) check(SDL_SetRenderVSync(d.renderer, 0));
    else SDL_SetRenderVSync(d.renderer, 1);
    d.faces = SDL_CreateTexture(d.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET,
                                1980 * faceScale, 1080 * faceScale);
    check(d.faces);
    check(SDL_SetTextureScaleMode(d.faces, SDL_SCALEMODE_LINEAR));
    check(SDL_SetTextureBlendMode(d.faces, SDL_BLENDMODE_NONE));
    d.feeds = SDL_CreateTexture(d.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 192, 216);
    d.freightCam = SDL_CreateTexture(d.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 192, 108);
    d.aisleCam = SDL_CreateTexture(d.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 192, 108);
    check(d.aisleCam);
    check(SDL_SetTextureBlendMode(d.aisleCam, SDL_BLENDMODE_NONE));
    check(d.freightCam);
    check(SDL_SetTextureBlendMode(d.freightCam, SDL_BLENDMODE_NONE));
    check(d.feeds);
    check(SDL_SetTextureBlendMode(d.feeds, SDL_BLENDMODE_NONE));
    d.film = SDL_CreateTexture(d.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                               Coating::width, Coating::rows * Coating::panels);
    check(d.film);
    check(SDL_SetTextureScaleMode(d.film, SDL_SCALEMODE_LINEAR));
    check(SDL_SetTextureBlendMode(d.film, SDL_BLENDMODE_NONE));
    d.noise = cloudNoise(d.renderer);
    // Reserve a row below the sky for ship and pad lighting.
    d.atmosphere = SDL_CreateTexture(d.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET,
                                     skyWidth, skyHeight + 1);
    check(d.atmosphere);
    check(SDL_SetTextureBlendMode(d.atmosphere, SDL_BLENDMODE_NONE));
    check(SDL_SetTextureScaleMode(d.atmosphere, SDL_SCALEMODE_LINEAR));
    d.heights = SDL_CreateTexture(d.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 2048, 2048);
    check(d.heights);
    check(SDL_SetTextureBlendMode(d.heights, SDL_BLENDMODE_NONE));
    d.detail = SDL_CreateTexture(d.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 512, 512);
    check(d.detail);
    check(SDL_SetTextureBlendMode(d.detail, SDL_BLENDMODE_NONE));
    auto gpuTexture = [](SDL_Texture *texture) {
        auto props = SDL_GetTextureProperties(texture);
        auto *handle = SDL_GetPointerProperty(props, SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER, nullptr);
        check(handle);
        return static_cast<SDL_GPUTexture *>(handle);
    };
    SDL_GPUSamplerCreateInfo sampler{};
    sampler.min_filter = sampler.mag_filter = SDL_GPU_FILTER_LINEAR;
    sampler.address_mode_u = sampler.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    d.skySampler = SDL_CreateGPUSampler(d.gpu, &sampler);
    check(d.skySampler);
    // SDL binds the source first, followed by the textures in shader order.
    auto load = [&](const char *path, SDL_GPUShader *&handle, SDL_GPURenderState *&state,
                    std::initializer_list<SDL_Texture *> textures = {}) {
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
        handle = SDL_CreateGPUShader(d.gpu, &shader);
        check(handle);
        SDL_GPURenderStateCreateInfo info{};
        info.fragment_shader = handle;
        std::vector<SDL_GPUTextureSamplerBinding> bindings;
        for (auto *texture : textures) bindings.push_back({gpuTexture(texture), d.skySampler});
        info.num_sampler_bindings = bindings.size();
        info.sampler_bindings = bindings.data();
        state = SDL_CreateGPURenderState(d.renderer, &info);
        check(state);
    };
    if (!progress(LoadStage::Landscape)) return false;
    load(HEIGHT_SHADER, d.heightShader, d.bake);
    load(DUST_SHADER, d.dustShader, d.dust);
    load(WEATHER_SHADER, d.weatherShader, d.weather, {d.heights, d.detail});
    load(PLANET_SHADER, d.shader, d.world, {d.atmosphere, d.heights, d.detail, d.faces});
    load(TERRAIN_SHADER, d.terrainShader, d.terrain, {d.atmosphere, d.heights, d.detail});
    if (!progress(LoadStage::Vehicles)) return false;
    load(CABIN_SHADER, d.cabinShader, d.cabin, {d.atmosphere, d.freightCam});
    load(CHASE_SHADER, d.chaseShader, d.chase, {d.atmosphere, d.film});
    load(WASH_SHADER, d.washShader, d.wash, {d.film});
    if (!progress(LoadStage::Depot)) return false;
    load(FEEDS_SHADER, d.feedShader, d.cameras);
    load(WAREHOUSE_SHADER, d.bayShader, d.warehouse, {d.feeds, d.aisleCam});
    load(DECK_SHADER, d.deckShader, d.deckView, {d.heights, d.detail, d.freightCam});
    load(INTERIOR_SHADER, d.interiorShader, d.interior, {d.feeds, d.aisleCam, d.faces});
    return true;
}

struct Float4 {
    float x, y, z, w;
    Float4() = default;
    Float4(Vec v, double a) : x(float(v.x)), y(float(v.y)), z(float(v.z)), w(float(a)) {}
};

static Float4 orientation(const ItemPose &p) {
    return {p.attitude.v,p.attitude.w};
}

// Limit the number of rays on high-density displays. The HUD and input
// still use the window dimensions. Smaller windows render directly.
static SDL_Texture *sceneTarget(Display &d, int w, int h, int pixels, bool copy = false) {
    if (!copy && double(w) * h <= pixels) return nullptr;
    double scale = std::min(1., std::sqrt(pixels / (double(w) * h)));
    int width = std::max(1, int(std::lround(w * scale)));
    int height = std::max(1, int(std::lround(h * scale)));
    if (!d.scene || d.scene->w != width || d.scene->h != height) {
        if (d.scene) SDL_DestroyTexture(d.scene);
        d.scene = SDL_CreateTexture(d.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, width, height);
        check(d.scene);
        check(SDL_SetTextureScaleMode(d.scene, SDL_SCALEMODE_LINEAR));
        check(SDL_SetTextureBlendMode(d.scene, SDL_BLENDMODE_NONE));
    }
    return d.scene;
}

static void uploadFilm(Display &d, const Wash &w) {
    if (d.filmReady && w.film == d.uploaded) return;
    std::vector<SDL_Color> pixels(Coating::width * Coating::rows * Coating::panels);
    auto byte = [](float v) { return Uint8(std::clamp(v * 255.f, 0.f, 255.f)); };
    if (w.film) {
        for (size_t i = 0; i < pixels.size(); ++i) {
            const Film &f = w.film->cells[i];
            pixels[i] = {byte(f.soil), byte(f.water), byte(f.foam), byte(f.mud * 2)};
        }
    }
    check(SDL_UpdateTexture(d.film, nullptr, pixels.data(), Coating::width * sizeof(SDL_Color)));
    d.uploaded = w.film;
    d.filmReady = true;
}

static void washView(Display &d, const Scene &s, int w, int h) {
    auto *r = d.renderer;
    auto *target = sceneTarget(d,w,h,practicePixels);
    const Wash &wash = s.wash;
    auto artwork = instrumentFaces(s);
    check(SDL_SetRenderTarget(r, d.faces));
    check(SDL_RenderGeometry(r,nullptr,artwork.data(),int(artwork.size()),nullptr,0));
    check(SDL_SetRenderTarget(r, nullptr));
    auto &m = s.maintenance;
    auto wear = [](const std::optional<Part> &part) { return part ? part->wear : -1.; };
    auto loop = [&](int i) {
        auto &o = m.loops[i];
        return Float4{{double(o.cover)/coverTicks, wear(o.filter), wear(o.pump)}, o.litres/sumpLitres};
    };
    Float4 camera[] = {
        {s.eye, wash.ticks * dt},
        {s.viewRight, double(target ? target->w : w)},
        {s.viewUp, double(target ? target->h : h)},
        {s.viewForward, double(s.camera == View::Chase)},
        {wash.platform, double(wash.spraying)},
        {s.gun.tip, double(wash.rinse)},
        {s.gun.aim, s.gun.reach},
        {{freightPort.width*.5,freightPort.height,deck}, wash.film->drainedWater},
        loop(0), loop(1),
        {{wear(m.rack[0]), wear(m.rack[1]), wear(m.rack[2])}, wear(m.rack[3])},
        {{double(wash.hands), wear(m.hand), double(m.carrying == Tool::Pump)}, trayZ},
        {{double(m.loops[0].stroke)/24, double(m.loops[1].stroke)/24, cabinet(1).x}, cabinet(1).y},
        {{double(m.loops[0].testTicks>0),double(m.loops[1].testTicks>0),emptySeatYaw},0},
        {s.drinks[0].centre,0}, orientation(s.drinks[0]),
        {s.drinks[1].centre,0}, orientation(s.drinks[1]),
    };
    if (target) check(SDL_SetRenderTarget(r, target));
    check(SDL_SetGPURenderStateFragmentUniforms(d.wash, 0, camera, sizeof camera));
    check(SDL_SetGPURenderState(r, d.wash));
    check(SDL_RenderTexture(r, d.faces, nullptr, nullptr));
    check(SDL_SetGPURenderState(r, nullptr));
    if (target) {
        check(SDL_SetRenderTarget(r, nullptr));
        check(SDL_RenderTexture(r, target, nullptr, nullptr));
    }
}

// Compare the artwork too. A change to a gauge, warning or phone page
// can leave all camera uniforms untouched. A cache hit skips both draws.
static bool drawInstruments(Display &d, const Scene &s, std::span<const std::byte> inputs = {}) {
    auto faces = instrumentFaces(s);
    if (!inputs.empty() && std::ranges::equal(inputs, d.cabinInputs) &&
        faces.size() == d.cabinFaces.size() && !faces.empty() &&
        !std::memcmp(faces.data(), d.cabinFaces.data(), faces.size() * sizeof(SDL_Vertex))) return true;

    auto *r = d.renderer;
    check(SDL_SetRenderTarget(r, d.faces));
    check(SDL_SetRenderDrawColor(r, 0, 0, 0, 0));
    check(SDL_RenderClear(r));
    if (!faces.empty()) check(SDL_RenderGeometry(r, nullptr, faces.data(), int(faces.size()), nullptr, 0));
    check(SDL_SetRenderTarget(r, nullptr));
    if (!inputs.empty()) {
        d.cabinInputs.assign(inputs.begin(), inputs.end());
        d.cabinFaces = std::move(faces);
    }
    return false;
}

static void present(Display &d, const char *capture) {
    auto *r = d.renderer;
    if (capture) {
        auto *pixels = SDL_RenderReadPixels(r, nullptr);
        check(pixels);
        bool ok = SDL_SavePNG(pixels, capture);
        SDL_DestroySurface(pixels);
        check(ok);
    }
    check(SDL_RenderPresent(r));
}

bool loading(Display &d, LoadStage stage, const char *capture) {
    // Service the window between batches. Discard input meant for the loading screen.
    SDL_Event event;
    while (SDL_PollEvent(&event))
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            return false;
    int w, h;
    check(SDL_GetRenderOutputSize(d.renderer, &w, &h));
    if (!w || !h) return true;
    auto vertices = loadingPanel(stage, w, h);
    check(SDL_SetRenderDrawColor(d.renderer, 6, 15, 21, 255));
    check(SDL_RenderClear(d.renderer));
    check(SDL_RenderGeometry(d.renderer, nullptr, vertices.data(), int(vertices.size()), nullptr, 0));
    present(d, capture);
    return true;
}

void render(Display &d, const Scene &s, Overlay ui, const char *capture) {
    auto *r = d.renderer;
    int w, h;
    check(SDL_GetRenderOutputSize(r, &w, &h));
    if (!w || !h) {
        if (capture) throw std::runtime_error("Cannot capture an empty render target");
        return;
    }
    if (s.wash.active || s.camera == View::Chase) uploadFilm(d,s.wash);
    if (s.wash.active) {
        d.cabinInputs.clear();
        washView(d,s,w,h);
        auto vertices = prepareHud(s,ui,w,h);
        if (!vertices.empty()) check(SDL_RenderGeometry(r,nullptr,vertices.data(),int(vertices.size()),nullptr,0));
        return present(d,capture);
    }
    const bool bay = s.warehouseView || s.lookingIntoBay;
    auto *pass = bay ? (s.bayWithCockpit ? d.interior : d.warehouse)
                     : (s.camera == View::Chase ? d.chase : d.world);
    const bool scanner = s.player.phoneRaise == 1 && scanning(s.phone) && s.ground.place == Place::Foot && ui.screen == Screen::Play;
    const bool localMoon = bay || (s.body == moon && s.system.detail == 1);
    auto *target = sceneTarget(d, w, h, localMoon ? 1920 * 1080 : practicePixels, scanner);
    const int width = target ? target->w : w, height = target ? target->h : h;
    const float scale = panelScale(width, height);
    const double scannerWidth = scanner ? .5 * viewfinder.w * scale + 1 : 0;
    const double scannerHeight = scanner ? .5 * viewfinder.h * scale + 1 : 0;
    auto lift = s.liftCameras.value_or(LiftCameras{});
    Float4 access{{double(s.ground.shutter.travel)/doorTime, double(s.ground.airstair.travel)/doorTime,
                   0}, double(s.ground.secured)};
    auto pose = [&](const Pallet &p) {
        if (!s.showWarehouse && p.support != Support::Ship) return Float4{{0,-100,0},0};
        return Float4{present(p, s.depot) ? p.position : Vec{0, -100, 0}, p.angle};
    };
    const auto &person = s.player;
    const auto &l = person.left, &rHand = person.right;
    const auto &bridge = s.ground.bridges[s.depot];
    Float4 base[] = {
        {s.eye, length(s.eye) - s.body.radius},
        {s.viewRight, double(width)},
        {s.viewUp, double(height)},
        {s.viewForward, s.body.radius},
        {beacon, padRadius},
        {padNormal(NorthRidge), s.body == practice ? 0. : routeLength},
        {}, {}, {}, {}, // towers
        {}, {}, // nozzles
        {selectorCentre, double(s.steering)},
        {stickPivot, armPadTop},
        {buildings[0].centre, 0},
        {buildings[0].halfSize, 0},
        {buildings[1].centre, 0},
        {buildings[1].halfSize, 0},
        {buildings[2].centre, 0},
        {buildings[2].halfSize, 0},
        {ridgeWall.centre, 0},
        {ridgeWall.halfSize, 0},
        {{scale * cockpitScale * s.zoom, double(s.camera == View::Chase), double(s.phase == Phase::Crashed)}, double(s.phoneDocked)},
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
        {{s.stickX, s.stickY, s.wash.dust}, double(s.maintenance.loops[0].cover)/coverTicks},
        {{double(s.nav), double(s.amberFlash), double(s.redFlash)}, double(s.whiteFlash)},
        {{s.ship.type.gearHalfWidth, s.ship.type.gearHalfLength, eyeHeight}, gearStroke},
        {s.worldToShip.apply(unit(s.eye)), double(s.sunVisible)},
        {s.padLamps[0], 0}, {s.padLamps[1], 0}, {s.padLamps[2], 0}, {s.padLamps[3], 0},
        {taxiLamp, lampPitch},
        {s.chaseOffset, double(s.cabinLight)},
        {{s.hud.engines.output.main, s.hud.engines.output.lift, deck}, double(s.towerFlash)},
        {s.vents[0], s.reverserExtension}, {s.vents[1], s.exhaustSeconds},
        {s.vents[2], 0}, {s.vents[3], 0},
        {{s.weatherSeconds, double(s.weather), s.rain}, s.glass.wet},
        {tabletCentre, tabletScale},
        {{tablet.x, tablet.y, tablet.w}, tablet.h},
        {s.corridor.along, double(s.corridor.count)},
        {s.corridor.vertical, double(s.corridor.ring)},
        {s.corridor.pad, 0},
        {s.corridor.gates[0], 0}, {s.corridor.gates[1], 0},
        {s.corridor.gates[2], 0}, {s.corridor.gates[3], 0},
        {{cloudBase, cloudTop, skyWidth}, skyHeight},
        {{double(s.ground.secured),double(s.ground.shutter.open),double(s.ground.airstair.open)},s.ground.stairDragMetres},
        {{0,double(s.ground.parking),double(s.station.mode != Capture::Free)},double(s.ground.engines)},
        access,
        {s.terminal, s.dock.extension},
        {s.terminalX, dockStop}, {s.terminalZ, depotFace},
        {{s.dock.clamps, s.dock.gapKPa / DockView::bridgeKPa, s.dock.door}, double(s.dock.approach.contact)},
        {{freightPort.width / 2, freightPort.height, bridgeLength}, tailArm},
        {{bridge.gap, bridge.offset, bridge.yaw}, 0},
        {overheadCentre, overheadScale},
        {{s.ground.gear.wheels[0].angle,s.ground.gear.wheels[1].angle,0},double(s.ground.serviceBrake)},
        {{s.ground.gear.wheels[0].spin,s.ground.gear.wheels[1].spin,s.ground.gear.wheels[2].spin},s.ground.gear.wheels[3].spin},
        {person.hips,person.phoneRaise}, {person.chest,person.seatYaw}, {person.head,person.harness}, {person.facing,seatPivot.z},
        {l.shoulder,0}, {l.elbow,0}, {l.hand,0}, {l.knee,0}, {l.ankle,0}, {l.toe,0},
        {rHand.shoulder,0}, {rHand.elbow,0}, {rHand.hand,0}, {rHand.knee,0}, {rHand.ankle,0}, {rHand.toe,0},
        {s.drinks[0].centre,0}, orientation(s.drinks[0]),
        {s.drinks[1].centre,0}, orientation(s.drinks[1]),
        {{apronRadius, taxiHalfWidth, s.system.detail}, double(s.maintenance.loops[1].cover)/coverTicks},
        {s.system.home, practice.radius}, {s.system.satellite, moon.radius},
        {freightScreen, double(s.freightCamera)},
        {}, {}, {}, {}, // terrain frame and detail map
        {}, {}, {}, {}, {}, {}, {}, {}, // glass
        {s.showWarehouse ? s.bay.truck.position : Vec{0,-100,0}, s.bay.truck.heading},
        pose(s.pallets[0]),
        {{s.bay.lift, deck, hatch}, forkReach},
        {lift.mast, double(s.warehouseView && s.ground.place != Place::Foot && s.camera == View::Cab)},
        {lift.leftTip, double(s.loadStatus == LoadStatus::Secured)},
        {{forkScreen.x, forkScreen.y, forkScreen.w}, forkScreen.h},
        {{s.bay.liftSpeed, scannerWidth, scannerHeight}, 0},
        {s.chassis.tilt.v, s.chassis.tilt.w},
        {{s.chassis.heave, forklift.radius, s.bay.truck.steering}, s.bay.truck.speed},
        {}, {}, {}, {}, {}, // forklift hubs and spin
        {servicePanel, servicePitch},
        {{stairX, stepRun, buttonOffset}, capRadius},
        {s.berthEye, double(s.lookingIntoBay)},
        {stairPanel, s.buttonDepth[dockButton]},
        {leverPivot, leverThrow},
        {{s.zoom, double(s.bay.truck.braking), double(s.depot)}, 360. / s.bayFocal},
        pose(s.pallets[1]),
        {inbound, double(s.counter.shelf[0])}, {s.depot == Central ? palletStand : outbound, double(s.counter.shelf[1])},
        {shelf(1), double(s.counter.shelf[2])}, {tray, double(s.counter.tray)},
        {badge, double(s.counter.rack[0].has_value())}, {rack(0), double(s.counter.rack[1].has_value())},
        {cellSocket, double(s.socket)}, {cartonHalf, double(s.carried)},
        {{s.baySeconds, double(s.ground.place == Place::Foot), double(s.carriedCell.has_value())}, double(s.phone.held)},
        {monitorFront, monitorWidth}, {monitorNormal, monitorHeight},
        {aisleScreen, double(s.ground.aisleCamera)},
        {{bulkheadHalfWidth, bulkheadZ, doorwayHalfWidth}, doorwayZ},
        {{s.buttonDepth[0],s.buttonDepth[1],s.buttonDepth[2]},s.buttonDepth[3]},
        {{s.buttonDepth[4],s.buttonDepth[5],s.buttonDepth[6]},s.buttonDepth[7]},
        {hatchSpindle,lockAngle(s.ground.shutter)},
        {stairSpindle,lockAngle(s.ground.airstair)},
        {{handleDepth(s.ground.shutter),handleDepth(s.ground.airstair),handleLength},0},
        {{double(s.ground.shutter.locked()),double(s.ground.airstair.locked()),
          double(s.ground.shutter.sealFault)},double(s.ground.airstair.sealFault)}};
    // camera.glsl shares the first 108 vectors. The warehouse tail starts
    // at truck and ends at the door lamps. Flight uses dust and station instead.
    constexpr int flightSlots = 108;
    static_assert(std::size(base) == flightSlots + 40);
    constexpr int dustSlots = 4 + 2 * dustSources * dustIntervals;
    static_assert(dustSlots == 132); // camera.glsl
    constexpr int stationSlots = 5 + 2 * std::size(yard);
    static_assert(stationSlots == 19);
    Float4 camera[flightSlots + dustSlots + stationSlots]{};
    // HOLD can see the forklift through the open hatch, even from the cab.
    if (s.showWarehouse) {
        const auto &wheels = s.bay.truck.wheels;
        auto *hubs = base + flightSlots + 9;
        for (int i = 0; i < 4; ++i)
            hubs[i] = {wheelCentre(forklift, i) + up * wheels[i].ground, wheels[i].angle};
        hubs[4] = {{wheels[0].spin, wheels[1].spin, wheels[2].spin}, wheels[3].spin};
    }
    std::copy_n(base, bay ? std::size(base) : flightSlots, camera);
    if (!bay) {
        auto *port = camera + flightSlots + dustSlots;
        const auto &v = s.station;
        port[0] = {v.eye, double(v.number)};
        port[1] = {v.local.v, v.local.w};
        port[2] = {v.ship.v, v.ship.w};
        port[3] = {v.relative.point, double(v.display)};
        port[4] = {v.carriage, v.clamp};
        for (size_t i = 0; i < std::size(yard); ++i) {
            port[5 + 2*i] = {yard[i].centre, double(yard[i].kind)};
            port[6 + 2*i] = {yard[i].half, 0};
        }
        auto *dust = camera + flightSlots;
        dust[0] = {s.dust.low, double(s.dust.count)};
        dust[1] = {s.dust.high, 0};
        dust[2] = {s.dust.east, s.dust.ground};
        dust[3] = {s.dust.vertical, 0};
        for (int i = 0; i < s.dust.count; ++i) {
            const auto &w = s.dust.waves[i];
            dust[4 + i*2] = {w.centre, w.radius};
            dust[5 + i*2] = {{1 / w.width, 1 / w.thickness, w.density}, 0};
        }
        for (int i = 0; i < 2; ++i) {
            const auto &bell = s.nozzles[i];
            camera[10 + i] = {{bell.main.x, bell.main.y, bell.lift.x}, bell.lift.z};
        }
    }
    if (s.body == practice) {
        camera[6] = {s.windVelocity, 0};
        for (int i = 0; i < 8; ++i) {
            const double *arc = &s.glass.arc[4 * i];
            camera[flightSlots - 8 + i] = {{arc[0], arc[1], arc[2]}, arc[3]};
        }
    }
    // Only the flight deck has windows onto the landscape.
    if ((!bay || s.bayWithCockpit) && s.system.detail > 0) {
        const bool lunar = s.body == moon;
        const double altitude = length(s.eye) - s.body.radius;
        // Widen the lunar maps above the local hills to cover the visible hemisphere.
        const double mapWidth = !lunar ? 128. : altitude < 650 ? 8.192 : altitude < 12000 ? 32. : 68.;
        Vec normal = unit(s.eye);
        bool refresh = d.mapWidth != mapWidth || length(normal - d.mapCentre) * s.body.radius > mapWidth * 250;
        if (refresh) {
            d.mapCentre = normal;
            d.mapWidth = mapWidth;
        }
        auto *projection = camera + flightSlots - 12;
        Vec x = unit(cross(d.mapCentre, std::abs(d.mapCentre.z) < .9 ? forward : right));
        projection[0] = {d.mapCentre, mapWidth};
        projection[1] = {x, double(d.heights->w)};
        Vec y = cross(d.mapCentre, x);
        projection[2] = {y, groundHeight(s.eye, s.body)};
        auto bake = [&](SDL_Texture *target) {
            check(SDL_SetRenderTarget(r, target));
            check(SDL_SetGPURenderStateFragmentUniforms(d.bake, 0, camera, flightSlots * sizeof(Float4)));
            check(SDL_SetGPURenderState(r, d.bake));
            check(SDL_RenderTexture(r, d.noise, nullptr, nullptr));
            check(SDL_SetGPURenderState(r, nullptr));
        };
        auto &detailMap = camera[flightSlots - 9];
        if (refresh) bake(d.heights);
        // Snap to the texel grid so overlapping detail stays still.
        const double detailWidth = lunar ? .256 : 2.; // kilometres
        // Detail samples reach at most 700 m from the camera. Leave room
        // for the tallest ridge, then bake only on the final descent.
        if (refresh) d.detailCentre = {};
        bool refreshDetail = altitude < (lunar ? 600 : 5000) &&
                             length(normal - d.detailCentre) * s.body.radius > detailWidth * 128;
        if (refreshDetail) d.detailCentre = normal;
        auto centre = [&](Vec axis) {
            double km = dot(axis, d.detailCentre) * s.body.radius * .001;
            double spacing = detailWidth / d.detail->w;
            return std::round(km / spacing) * spacing;
        };
        detailMap = {{centre(x), centre(y), detailWidth}, double(d.detail->w)};
        if (refreshDetail) bake(d.detail);
        if (refresh || refreshDetail) check(SDL_SetRenderTarget(r, nullptr));
    }
    if (s.body == practice && s.system.detail > 0) {
        check(SDL_SetRenderTarget(r, d.atmosphere));
        check(SDL_SetGPURenderStateFragmentUniforms(d.weather, 0, camera, flightSlots * sizeof(Float4)));
        check(SDL_SetGPURenderState(r, d.weather));
        check(SDL_RenderTexture(r, d.noise, nullptr, nullptr));
        check(SDL_SetGPURenderState(r, nullptr));
        check(SDL_SetRenderTarget(r, nullptr));
    } else if (s.body == moon) {
        // The same two tower crews are visible from the aisle and the pilot seat.
        for (int i = 0; i < 2; ++i) {
            const auto &shift = s.towers[i];
            camera[6 + 2 * i] = {{shift.position, shift.facing, shift.stride}, shift.reach};
            camera[7 + 2 * i] = {shift.contact, double(shift.staffed)};
        }
    }
    if (s.lookingIntoBay) {
        camera[1] = {s.worldToShip.apply(s.viewRight), double(width)};
        camera[2] = {s.worldToShip.apply(s.viewUp), double(height)};
        camera[3] = {s.worldToShip.apply(s.viewForward), s.body.radius};
    }
    // Keep the instrument sheet and the seated cabin together. Weather
    // lighting and station cameras also have inputs outside the sheet.
    const bool freightVisible = freightMonitorVisible(s, width, height);
    const bool cacheCabin = pass == d.world && s.body == moon && !s.dust.count &&
                            !s.station.number && !freightVisible;
    if (!cacheCabin) d.cabinInputs.clear();
    bool reuseCabin = false;
    if (bay || s.camera == View::Cab || (s.body == moon && length(s.terminal) <= 800)) {
        if (cacheCabin) {
            // Only the exterior pass reads these changing values. Keep
            // the light, pose, controls and projection in the comparison.
            auto inputs = std::to_array(camera);
            std::fill_n(inputs.begin() + 6, 4, Float4{}); // tower crews
            inputs[49].x = 0; // weather time
            inputs[flightSlots - 15] = {}; // Home in the lunar sky
            reuseCabin = drawInstruments(d, s, std::as_bytes(std::span(inputs)));
        } else drawInstruments(d, s);
    }

    auto sensor = [&](SDL_Texture *screen, const Float4 *data) {
        check(SDL_SetRenderTarget(r, screen));
        check(SDL_SetGPURenderStateFragmentUniforms(d.cameras, 0, data, sizeof base));
        check(SDL_SetGPURenderState(r, d.cameras));
        check(SDL_RenderTexture(r, d.faces, nullptr, nullptr));
        check(SDL_SetGPURenderState(r, nullptr));
        check(SDL_SetRenderTarget(r, nullptr));
    };
    if (bay && liftMonitorVisible(s, width, height)) sensor(d.feeds, camera);
    auto screen = [&](SDL_Texture *target, FreightCamera lens) {
        if (lens == FreightCamera::Dock && !s.dock.approach.contact) return;
        base[flightSlots+6].w = float(int(lens)+1); // tools.w is zero for the forklift
        sensor(target, base);
    };
    if (freightVisible) screen(d.freightCam,s.freightCamera);
    if (aisleMonitorVisible(s, width, height)) screen(d.aisleCam,s.ground.aisleCamera);

    // The airless moon can reuse the practice sky target as a volume atlas.
    if (!bay && s.dust.count) {
        check(SDL_SetRenderTarget(r, d.atmosphere));
        check(SDL_SetGPURenderStateFragmentUniforms(d.dust, 0, camera, sizeof camera));
        check(SDL_SetGPURenderState(r, d.dust));
        check(SDL_RenderTexture(r, d.noise, nullptr, nullptr));
        check(SDL_SetGPURenderState(r, nullptr));
        check(SDL_SetRenderTarget(r, nullptr));
    }
    // Use one intermediate image. The seated view stores a glass mask
    // in alpha. The deck and chase views need floating-point depth in metres.
    auto *first = bay ? (s.bayWithCockpit ? d.deckView : nullptr)
                      : (s.camera == View::Chase ? d.terrain : d.cabin);
    const auto bytes = bay ? sizeof base : sizeof camera;
    auto draw = [&](SDL_GPURenderState *state, SDL_Texture *source, bool warm = false) {
        check(SDL_SetGPURenderStateFragmentUniforms(state, 0, camera, bytes));
        check(SDL_SetGPURenderState(r, state));
        if (warm) {
            SDL_Vertex triangle[3]{};
            check(SDL_RenderGeometry(r, source, triangle, 3, nullptr, 0));
        } else check(SDL_RenderTexture(r, source, nullptr, nullptr));
        check(SDL_SetGPURenderState(r, nullptr));
    };
    // SDL compiles a pipeline for each target format on first use. Warm
    // both sides of the doorway at dispatch with a triangle of zero area.
    bool warm = bay && !first && !d.interiorReady;
    if ((first && !reuseCabin) || warm) {
        auto format = first == d.cabin ? SDL_PIXELFORMAT_RGBA32 : SDL_PIXELFORMAT_RGBA64_FLOAT;
        if (!d.layer || d.layer->w != width || d.layer->h != height || d.layer->format != format) {
            if (d.layer) SDL_DestroyTexture(d.layer);
            d.layer = SDL_CreateTexture(r, format, SDL_TEXTUREACCESS_TARGET, width, height);
            check(d.layer);
            check(SDL_SetTextureBlendMode(d.layer, SDL_BLENDMODE_NONE));
        }
        check(SDL_SetRenderTarget(r, d.layer));
        draw(warm ? d.deckView : first, d.faces, warm);
        check(SDL_SetRenderTarget(r, nullptr));
    }
    if (target) check(SDL_SetRenderTarget(r, target));
    if (warm) draw(d.interior, d.layer, true);
    if (bay) d.interiorReady = true;
    draw(pass, first ? d.layer : d.faces);
    if (target) {
        check(SDL_SetRenderTarget(r, nullptr));
        check(SDL_RenderTexture(r, target, nullptr, nullptr));
    }
    auto vertices = prepareHud(s, ui, w, h);
    check(SDL_RenderGeometry(r, nullptr, vertices.data(), int(vertices.size()), nullptr, 0));
    if (scanner) {
        // Reuse the centre crop of this frame as a co-aligned camera feed.
        const float k = panelScale(w, h);
        const float dx = float(viewfinder.w) * k, dy = float(viewfinder.h) * k;
        SDL_FRect dest{(w-dx)/2, (h-dy)/2, dx, dy};
        SDL_FRect source{dest.x*width/w, dest.y*height/h, dx*width/w, dy*height/h};
        check(SDL_RenderTexture(r, target, &source, &dest));
        check(SDL_SetRenderDrawColor(r, 255, 62, 37, 215));
        check(SDL_RenderLine(r, dest.x + 9*k, h*.5f, dest.x + dx - 9*k, h*.5f));
        check(SDL_RenderLine(r, w*.5f, h*.5f - 6*k, w*.5f, h*.5f + 6*k));
    }
    present(d,capture);
}
