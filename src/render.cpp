#include "render.hpp"
#include "freight.hpp"
#include "hud.hpp"
#include "weather.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <span>
#include <stdexcept>

void check(bool ok) {
    if (!ok) throw std::runtime_error(SDL_GetError());
}

Display::~Display() {
    for (auto *pass : {&wash, &cameras, &warehouse, &cabin, &terrain, &deckView, &interior,
                       &chase, &world, &dust, &weather, &bake}) release(*this, *pass);
    for (auto **t : {&layer, &scene, &detail, &heights, &atmosphere, &noise, &film, &aisleCam,
                     &freightCam, &feeds, &faces}) destroy(*t);
    if (arrow) SDL_DestroyCursor(arrow);
    if (glove) SDL_DestroyCursor(glove);
    closeDevice(*this);
}

constexpr int skyWidth = 576, skyHeight = 324;

// Adjacent slices of a repeating 3D noise field share the red and green
// channels. A one-pixel border lets the linear filter cross a tile edge.
static Texture *cloudNoise(Display &d) {
    constexpr int size = 256;
    std::vector<SDL_Color> pairs;
    for (int y = -1; y <= size; ++y)
        for (int x = -1; x <= size; ++x) {
            auto pair = weatherNoise(x, y);
            pairs.push_back({pair.lower, pair.upper, 0, 255});
        }
    auto *noise = texture(d, size + 2, size + 2, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC);
    upload(noise, pairs.data());
    return noise;
}

bool open(Display &d, WindowMode mode) {
    openDevice(d, mode);
    for (auto stage : {LoadStage::Displays, LoadStage::Landscape, LoadStage::Vehicles, LoadStage::Depot}) {
        if (mode == WindowMode::Play && !loading(d, stage)) return false;
        loadGraphics(d, stage);
    }
    return true;
}

// Browsers must return to the event loop between batches to display progress.
void loadGraphics(Display &d, LoadStage stage) {
    if (stage == LoadStage::Displays) {
        d.faces = texture(d, 1980 * faceScale, 1080 * faceScale);
        d.feeds = texture(d, 192, 216);
        d.freightCam = texture(d, 192, 108);
        d.aisleCam = texture(d, 192, 108);
        d.film = texture(d, Coating::width, Coating::rows * Coating::panels,
                         SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC);
        d.noise = cloudNoise(d);
        // Reserve a row below the sky for ship and pad lighting.
        d.atmosphere = texture(d, skyWidth, skyHeight + 1);
        d.heights = texture(d, 2048, 2048);
        d.detail = texture(d, 512, 512);
    } else if (stage == LoadStage::Landscape) {
        // Source is sampler zero. SDL uses binding order and WebGL uses the GLSL names.
        TextureBinding sky{"atmosphere", d.atmosphere}, heights{"heights", d.heights}, detail{"detailHeights", d.detail};
        load(d, d.bake, HEIGHT_SHADER);
        load(d, d.dust, DUST_SHADER);
        load(d, d.weather, WEATHER_SHADER, {heights, detail});
        load(d, d.world, PLANET_SHADER, {sky, heights, detail, {"faces", d.faces}, {"slices", d.noise}});
        load(d, d.terrain, TERRAIN_SHADER, {sky, heights, detail, {"slices", d.noise}});
    } else if (stage == LoadStage::Vehicles) {
        TextureBinding sky{"atmosphere", d.atmosphere}, film{"film", d.film};
        load(d, d.cabin, CABIN_SHADER, {sky, {"freightCam", d.freightCam}});
        load(d, d.chase, CHASE_SHADER, {sky, film});
        load(d, d.wash, WASH_SHADER, {film});
    } else if (stage == LoadStage::Depot) {
        TextureBinding feeds{"feeds", d.feeds}, aisle{"aisleCam", d.aisleCam};
        load(d, d.cameras, FEEDS_SHADER);
        load(d, d.warehouse, WAREHOUSE_SHADER, {feeds, aisle});
        load(d, d.deckView, DECK_SHADER, {{"heights", d.heights}, {"detailHeights", d.detail},
                                         {"freightCam", d.freightCam}, {"slices", d.noise}});
        load(d, d.interior, INTERIOR_SHADER, {feeds, aisle, {"faces", d.faces}});
    }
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
static Texture *sceneTarget(Display &d, int w, int h, int pixels, bool copy = false) {
#ifdef __EMSCRIPTEN__
    // WebGL flips the finished scene on its way to the canvas.
    copy = true;
    pixels = std::min(pixels, 1280 * 720);
#endif
    if (!copy && double(w) * h <= pixels) return nullptr;
    double scale = std::min(1., std::sqrt(pixels / (double(w) * h)));
    int width = std::max(1, int(std::lround(w * scale)));
    int height = std::max(1, int(std::lround(h * scale)));
    if (!d.scene || d.scene->w != width || d.scene->h != height) {
        destroy(d.scene);
        d.scene = texture(d, width, height);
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
    upload(d.film, pixels.data());
    d.uploaded = w.film;
    d.filmReady = true;
}

static void washView(Display &d, const Scene &s, int w, int h) {
    auto *target = sceneTarget(d,w,h,practicePixels);
    const Wash &wash = s.wash;
    auto artwork = instrumentFaces(s);
    geometry(d, d.faces, artwork);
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
    drawPass(d, d.wash, d.faces, target, camera, sizeof camera);
    if (target) copyScene(d, target);
}

// Compare the artwork too. A change to a gauge, warning or phone page
// can leave all camera uniforms untouched. A cache hit skips both draws.
static bool drawInstruments(Display &d, const Scene &s, std::span<const std::byte> inputs = {}) {
    auto faces = instrumentFaces(s);
    if (!inputs.empty() && std::ranges::equal(inputs, d.cabinInputs) &&
        faces.size() == d.cabinFaces.size() && !faces.empty() &&
        !std::memcmp(faces.data(), d.cabinFaces.data(), faces.size() * sizeof(SDL_Vertex))) return true;

    geometry(d, d.faces, faces);
    if (!inputs.empty()) {
        d.cabinInputs.assign(inputs.begin(), inputs.end());
        d.cabinFaces = std::move(faces);
    }
    return false;
}

bool loading(Display &d, LoadStage stage, const char *capture) {
    // Service the window between batches. Discard input meant for the loading screen.
    SDL_Event event;
    while (SDL_PollEvent(&event))
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            return false;
    int w, h;
    outputSize(d, w, h);
    if (!w || !h) return true;
    geometry(d, nullptr, loadingPanel(stage, w, h));
    present(d, capture);
    return true;
}

void render(Display &d, const Scene &s, Overlay ui, const char *capture) {
    int w, h;
    outputSize(d, w, h);
    if (!w || !h) {
        if (capture) throw std::runtime_error("Cannot capture an empty render target");
        return;
    }
    if (s.wash.active || s.camera == View::Chase) uploadFilm(d,s.wash);
    if (s.wash.active) {
        d.cabinInputs.clear();
        washView(d,s,w,h);
        auto vertices = prepareHud(s,ui,w,h);
        geometry(d, nullptr, vertices);
        return present(d,capture);
    }
    const bool bay = s.warehouseView || s.lookingIntoBay;
    auto *pass = bay ? (s.bayWithCockpit ? &d.interior : &d.warehouse)
                     : (s.camera == View::Chase ? &d.chase : &d.world);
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
    const auto &person = s.player;
    const auto &l = person.left, &rHand = person.right;
    const auto &bridge = s.ground.bridges[s.depot];
    const auto pose = liftPose(s.bay);
    constexpr int flightSlots = 165, baySlots = 52;
    const auto &spill = s.spill;
    constexpr int spots = std::tuple_size_v<decltype(spill.spots)>;
    static_assert(spots == 12); // camera.glsl
    static_assert(std::tuple_size_v<Pallets> == 10); // camera.glsl
    const auto &lights = s.lightSwitches;
    const bool exercise = s.school.live();
    const double course = !exercise ? 0 : s.school.lesson == Lesson::Taxi ? 2 :
                          s.school.lesson == Lesson::Dock || s.school.lesson == Lesson::Burn ? 3 : 1;
    const Lift &other = s.parkedLift ? *s.parkedLift : s.bay;
    const auto parkedPose = liftPose(other);
    auto plug = [&](int i) {
        const Lift *connected = connectedTruck(i,s.bay,other);
        return Float4{plugPosition(i,s.bay,other), connected == &s.bay ? 1. : connected ? 2. : 0.};
    };
    const Float4 prefix[] = {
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
        {{scale * cockpitScale * s.zoom, double(s.camera == View::Chase), double(s.phase == Phase::Crashed)}, double(s.phoneDocked && s.ground.place == Place::Pilot)},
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
        {s.vents[2], course}, {s.vents[3], double(s.school.reached)},
        {{s.weatherSeconds, double(s.weather), s.rain}, s.glass.wet},
        {tabletCentre, tabletScale},
        {{tablet.x, tablet.y, tablet.w}, tablet.h},
        {s.corridor.along, double(s.corridor.count)},
        {s.corridor.vertical, double(s.corridor.ring)},
        {s.corridor.pad, 0},
        {exercise ? taxiGate : s.corridor.gates[0], taxiGateHalfWidth},
        {exercise ? taxiBay : s.corridor.gates[1], 0},
        {s.corridor.gates[2], 0}, {s.corridor.gates[3], 0},
        {{cloudBase, cloudTop, skyWidth}, skyHeight},
        {{double(lights[0]),double(lights[1]),double(lights[2])},s.ground.stairDragMetres},
        {{double(lights[3]),double(lights[4]),double(lights[5])},double(s.gearLeverUp)},
        {{0,double(s.ground.parking),double(s.station.mode != Capture::Free)},double(s.ground.engines)},
        {{double(s.power.battery),double(s.power.feed),double(s.power.coolant)},double(s.power.avionics)},
        {{double(s.power.starting),double(s.power.stopping),double(s.bus)},double(s.displays)},
        access,
        {s.terminal, s.dock.extension},
        {s.terminalX, dockStop}, {s.terminalZ, depotFace},
        {{s.dock.clamps, s.dock.gapKPa / DockView::bridgeKPa, s.dock.door}, double(s.dock.approach.contact)},
        {{freightPort.width / 2, freightPort.height, bridgeLength}, tailArm},
        {{bridge.gap, bridge.offset, bridge.yaw}, terminalEnd},
        {overheadCentre, overheadScale},
        {{s.ground.gear.wheels[0].angle,s.ground.gear.wheels[1].angle,s.rightPedal},s.leftPedal},
        {{s.ground.gear.wheels[0].spin,s.ground.gear.wheels[1].spin,s.ground.gear.wheels[2].spin},s.ground.gear.wheels[3].spin},
        {throttleGrip(s.throttle),throttleGrip(.5).z},
        {person.hips,person.phoneRaise}, {person.chest,person.seatYaw}, {person.head,person.harness}, {person.facing,seatPivot.z},
        {l.shoulder,0}, {l.elbow,0}, {l.hand,0}, {l.knee,0}, {l.ankle,0}, {l.toe,0},
        {rHand.shoulder,0}, {rHand.elbow,0}, {rHand.hand,0}, {rHand.knee,0}, {rHand.ankle,0}, {rHand.toe,0},
        {s.drinks[0].centre,0}, orientation(s.drinks[0]),
        {s.drinks[1].centre,0}, orientation(s.drinks[1]),
        {s.waterNormal,s.ripple},
        {spill.lid.centre,double(s.openCup)}, orientation(spill.lid),
        {spill.low,double(spill.flying)}, {spill.high,double(spill.count)},
        {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, // coffee centres
        {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, // directions
        {}, {}, {}, {}, {}, {}, {}, {}, // grip faces
        {}, {}, {}, {}, {}, {}, {}, {}, // horizontal axes
        {}, {}, {}, {}, {}, {}, {}, {}, // vertical axes
        {{apronRadius, taxiHalfWidth, s.system.detail}, double(s.maintenance.loops[1].cover)/coverTicks},
        {s.system.home, practice.radius}, {s.system.satellite, moon.radius},
        {freightScreen, double(s.freightCamera)},
        {}, {}, {}, {}, // terrain frame and detail map
        {}, {}, {}, {}, {}, {}, {}, {}, // glass
        {s.showWarehouse ? s.bay.truck.position : Vec{0,-100,0}, s.bay.truck.heading},
        {}, // cargo count
        {{s.bay.lift, deck, hatch}, forkReach},
        {lift.mast, double(s.warehouseView && s.ground.place != Place::Foot && s.camera == View::Cab)},
        {lift.leftTip, double(s.loadStatus == LoadStatus::Secured)},
        {{forkScreen.x, forkScreen.y, forkScreen.w}, forkScreen.h},
        {{s.bay.liftSpeed, scannerWidth, scannerHeight}, s.school.desktop() ? -1. : 0.},
        {s.chassis.tilt.v, s.chassis.tilt.w},
        {{s.chassis.heave, forklift.radius, s.bay.truck.steering}, s.bay.truck.speed},
        {}, {}, {}, {}, {}, // forklift hubs and spin
        {servicePanel, servicePitch},
        {{stairX, stepRun, buttonOffset}, capRadius},
        {s.berthEye, double(s.lookingIntoBay)},
        {stairPanel, s.buttonDepth[dockButton]},
        {leverPivot, leverThrow},
        {{s.zoom, double(s.bay.truck.braking), double(s.district.active)}, 360. / s.bayFocal},
        {inbound, double(s.counter.shelf[0])}, {s.pickupBin, double(s.counter.shelf[1])},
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
          double(s.ground.shutter.sealFault)},double(s.ground.airstair.sealFault)},
        {{s.tram.z,s.tram.opening,double(s.district.door)/flatTravel},double(s.district.light)},
        {{double(s.district.model),double(s.district.meal),double(s.district.heating)/heatTicks},double(s.district.desk)},
        {lunchPosition,double(s.district.carried)},
        {{s.benchPack.value_or(-1.), s.carriedPack.value_or(-1.), s.bay.booster.value_or(-1.)},
            other.booster.value_or(-1.)},
        {parkedPose.apply(other.truck.position),other.truck.heading},
        {parkedPose.turn.v,parkedPose.turn.w},
        {{other.lift, other.charge, s.bay.charge},s.parkedLift ? double(other.number) : 0.},
        {chargingPost(0), double(s.bay.number)}, {chargingPost(1),0}, plug(0), plug(1),
        {pose.turn.v,pose.turn.w}, {s.showWarehouse ? pose.apply(s.bay.truck.position) : Vec{0,-100,0},0}};
    static_assert(std::size(prefix) == flightSlots + baySlots);
    Float4 base[std::size(prefix) + 2 * std::tuple_size_v<Pallets>]{};
    std::copy_n(prefix, std::size(prefix), base);
    constexpr int controls = std::tuple_size_v<GripFaces>;
    static_assert(controls == 8);
    auto *faces = base + flightSlots - 16 - 3*controls; // before paving
    for (int i=0; i<controls; ++i) {
        const auto &face = s.grips[i];
        faces[i] = {face.centre,face.depth};
        faces[controls+i] = {face.across,face.width};
        faces[2*controls+i] = {face.top,face.height};
    }
    auto *drops = faces - 2*spots;
    for (int i=0; i<spill.count; ++i) {
        drops[i] = {spill.spots[i].centre,spill.spots[i].stretch};
        drops[spots+i] = {spill.spots[i].direction,double(spill.spots[i].index)};
    }
    auto &cargo = base[flightSlots+1];
    // Both forklift and ship cameras see the same skids. Pack only those
    // at this depot or on the deck, keeping the original document index.
    int count = 0;
    for (int i = 0; i < int(s.pallets.size()); ++i) {
        const auto &p = s.pallets[i];
        if (p.support != Support::Ship && (!s.showWarehouse || p.site != s.depot)) continue;
        auto *entry = base + flightSlots + baySlots + 2 * count++;
        entry[0] = {p.position, std::cos(p.angle)};
        if (s.parkedLift && p.onForks(other) && other.tip.angle)
            base[flightSlots + baySlots - 5].w = float(count);
        if (p.onForks(s.bay) && s.bay.tip.angle)
            base[flightSlots + baySlots - 1].w = float(count);
        const int form = p.tag ? 6 + (i - 2) : i; // After the two orders, three cartons and staff ID.
        const auto kind = p.tag ? p.tag->kind : Freight::General;
        entry[1] = {{std::sin(p.angle), double(form), double(kind)},
                    p.leaking ? 1 - p.lostGasKg / gasKg : -1};
        // One-based indices of the two possible gas jets. Skip all
        // volume work when neither rack is venting.
        if (p.leaking && p.lostGasKg < gasKg) (cargo.y ? cargo.z : cargo.y) = float(count);
    }
    cargo.x = float(count);
    cargo.w = s.phoneDocked && s.ground.place == Place::Forklift;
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
    if (!exercise && (!bay || s.bayWithCockpit) && s.system.detail > 0) {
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
        auto bake = [&](Texture *target) {
            drawPass(d, d.bake, d.noise, target, camera, flightSlots * sizeof(Float4));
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
    }
    if (!exercise && s.body == practice && s.system.detail > 0) {
        drawPass(d, d.weather, d.noise, d.atmosphere, camera, flightSlots * sizeof(Float4));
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
    const bool cacheCabin = pass == &d.world && s.body == moon && !s.dust.count &&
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

    auto sensor = [&](Texture *screen, const Float4 *data) {
        drawPass(d, d.cameras, d.faces, screen, data, sizeof base);
    };
    if (bay && liftMonitorVisible(s, width, height)) sensor(d.feeds, camera);
    auto screen = [&](Texture *target, FreightCamera lens) {
        if (lens == FreightCamera::Dock && !s.dock.approach.contact) return;
        base[flightSlots+6].w = float(int(lens)+1); // tools.w is zero for the forklift
        sensor(target, base);
    };
    if (freightVisible) screen(d.freightCam,s.freightCamera);
    if (aisleMonitorVisible(s, width, height)) screen(d.aisleCam,s.ground.aisleCamera);

    // The airless moon can reuse the practice sky target as a volume atlas.
    if (!bay && s.dust.count) {
        drawPass(d, d.dust, d.noise, d.atmosphere, camera, sizeof camera);
    }
    // Use one intermediate image. The seated view stores a glass mask
    // in alpha. The deck and chase views need floating-point depth in metres.
    auto *first = bay ? (s.bayWithCockpit ? &d.deckView : nullptr)
                      : (s.camera == View::Chase ? &d.terrain : &d.cabin);
    const auto bytes = bay ? sizeof base : sizeof camera;
    // SDL compiles a pipeline for each target format on first use. Warm
    // both sides of the doorway at dispatch with a triangle of zero area.
    bool warm = bay && !first && !d.interiorReady;
    if ((first && !reuseCabin) || warm) {
        auto format = first == &d.cabin ? SDL_PIXELFORMAT_RGBA32 : SDL_PIXELFORMAT_RGBA64_FLOAT;
        if (!d.layer || d.layer->w != width || d.layer->h != height || d.layer->format != format) {
            destroy(d.layer);
            d.layer = texture(d, width, height, format);
        }
        drawPass(d, warm ? d.deckView : *first, d.faces, d.layer, camera, bytes, warm);
    }
    if (warm) drawPass(d, d.interior, d.layer, target, camera, bytes, true);
    if (bay) d.interiorReady = true;
    drawPass(d, *pass, first ? d.layer : d.faces, target, camera, bytes);
    if (target) copyScene(d, target);
    geometry(d, nullptr, prepareHud(s, ui, w, h));
    if (scanner) {
        // Reuse the centre crop of this frame as a co-aligned camera feed.
        const float k = panelScale(w, h);
        const float dx = float(viewfinder.w) * k, dy = float(viewfinder.h) * k;
        SDL_FRect dest{(w-dx)/2, (h-dy)/2, dx, dy};
        SDL_FRect source{dest.x*width/w, dest.y*height/h, dx*width/w, dy*height/h};
        copyScene(d, target, &source, &dest);
        crosshair(d, dest, k);
    }
    present(d,capture);
}
