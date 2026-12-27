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
                       &chase, &world, &dust, &weather, &bake}) release(this, pass);
    for (auto **t : {&layer, &scene, &detail, &heights, &atmosphere, &noise, &film, &aisleCam,
                     &freightCam, &feeds, &faces}) destroy(t);
    if (arrow) SDL_DestroyCursor(arrow);
    if (glove) SDL_DestroyCursor(glove);
    closeDevice(this);
}

constexpr int skyWidth = 576, skyHeight = 324;

// Adjacent slices of a repeating 3D noise field share the red and green
// channels. A one-pixel border lets the linear filter cross a tile edge.
static Texture *cloudNoise(Display *d) {
    constexpr int size = 256;
    std::vector<SDL_Color> pairs{};
    for (int y = -1; y <= size; ++y)
        for (int x = -1; x <= size; ++x) {
            auto pair = weatherNoise(x, y);
            pairs.push_back({pair.lower, pair.upper, 0, 255});
        }
    auto *noise = texture(d, size + 2, size + 2, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC);
    upload(noise, pairs.data());
    return noise;
}

bool open(Display *d, WindowMode mode) {
    openDevice(d, mode);
    for (auto stage : {LoadStage::Displays, LoadStage::Landscape, LoadStage::Vehicles, LoadStage::Depot}) {
        if (mode == WindowMode::Play && !loading(d, stage)) return false;
        loadGraphics(d, stage);
    }
    return true;
}

// Browsers must return to the event loop between batches to display progress.
void loadGraphics(Display *d, LoadStage stage) {
    if (stage == LoadStage::Displays) {
        d->faces = texture(d, 1980 * faceScale, 1080 * faceScale);
        d->feeds = texture(d, 192, 216);
        d->freightCam = texture(d, 192, 108);
        d->aisleCam = texture(d, 192, 108);
        d->film = texture(d, Coating::width, Coating::rows * Coating::panels,
                         SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC);
        d->noise = cloudNoise(d);
        // Reserve a row below the sky for ship and pad lighting.
        d->atmosphere = texture(d, skyWidth, skyHeight + 1);
        d->heights = texture(d, 2048, 2048);
        d->detail = texture(d, 512, 512);
    } else if (stage == LoadStage::Landscape) {
        // Source is sampler zero. SDL uses binding order and WebGL uses the GLSL names.
        TextureBinding sky{"atmosphere", d->atmosphere}, heights{"heights", d->heights}, detail{"detailHeights", d->detail};
        load(d, &d->bake, HEIGHT_SHADER);
        load(d, &d->dust, DUST_SHADER);
        load(d, &d->weather, WEATHER_SHADER, {heights, detail});
        load(d, &d->world, PLANET_SHADER, {sky, heights, detail, {"faces", d->faces}, {"slices", d->noise}});
        load(d, &d->terrain, TERRAIN_SHADER, {sky, heights, detail, {"slices", d->noise}});
    } else if (stage == LoadStage::Vehicles) {
        TextureBinding sky{"atmosphere", d->atmosphere}, film{"film", d->film};
        load(d, &d->cabin, CABIN_SHADER, {sky, {"freightCam", d->freightCam}});
        load(d, &d->chase, CHASE_SHADER, {sky, film});
        load(d, &d->wash, WASH_SHADER, {film});
    } else if (stage == LoadStage::Depot) {
        TextureBinding feeds{"feeds", d->feeds}, aisle{"aisleCam", d->aisleCam};
        load(d, &d->cameras, FEEDS_SHADER);
        load(d, &d->warehouse, WAREHOUSE_SHADER, {feeds, aisle});
        load(d, &d->deckView, DECK_SHADER, {{"heights", d->heights}, {"detailHeights", d->detail},
                                         {"freightCam", d->freightCam}, {"slices", d->noise}});
        load(d, &d->interior, INTERIOR_SHADER, {feeds, aisle, {"faces", d->faces}});
    }
}

struct Float4 {
    float x{}, y{}, z{}, w{};
};
static_assert(sizeof(Float4) == 4 * sizeof(float));

static Float4 float4(Vec v, double w) {
    return {float(v.x), float(v.y), float(v.z), float(w)};
}

static Float4 orientation(const ItemPose &p) {
    return float4(p.attitude.v,p.attitude.w);
}

// Limit the number of rays on high-density displays. The HUD and input
// still use the window dimensions. Smaller windows render directly.
static Texture *sceneTarget(Display *d, int w, int h, int pixels, bool copy = false) {
#ifdef __EMSCRIPTEN__
    // WebGL flips the finished scene on its way to the canvas.
    copy = true;
    pixels = std::min(pixels, 1280 * 720);
#endif
    if (!copy && double(w) * h <= pixels) return nullptr;
    double scale = std::min(1., std::sqrt(pixels / (double(w) * h)));
    int width = std::max(1, int(std::lround(w * scale)));
    int height = std::max(1, int(std::lround(h * scale)));
    if (!d->scene || d->scene->w != width || d->scene->h != height) {
        destroy(&d->scene);
        d->scene = texture(d, width, height);
    }
    return d->scene;
}

static Uint8 filmByte(float value) {
    return Uint8(std::clamp(value * 255.f, 0.f, 255.f));
}

static void uploadFilm(Display *d, const Wash &w) {
    if (d->filmReady && w.finish.film == d->uploaded) return;
    std::vector<SDL_Color> pixels(Coating::width * Coating::rows * Coating::panels);
    if (w.finish.film) {
        for (size_t i = 0; i < pixels.size(); ++i) {
            const Film &f = w.finish.film->cells[i];
            pixels[i] = {filmByte(f.soil), filmByte(f.water), filmByte(f.foam), filmByte(f.mud * 2)};
        }
    }
    upload(d->film, pixels.data());
    d->uploaded = w.finish.film;
    d->filmReady = true;
}

static double wear(const std::optional<Part> &part) {
    return part ? part->wear : -1.;
}

static Float4 oilUniform(const OilLoop &loop) {
    return float4({double(loop.cover)/coverTicks, wear(loop.filter), wear(loop.pump)}, loop.litres/sumpLitres);
}

static void washView(Display *d, const Scene &s, int w, int h) {
    auto *target = sceneTarget(d,w,h,practicePixels);
    const Wash &wash = s.wash;
    auto artwork = instrumentFaces(s);
    geometry(d, d->faces, artwork);
    auto &m = s.maintenance;
    const auto camera = std::to_array<Float4>({
        float4(s.eye, wash.ticks * dt),
        float4(s.viewRight, double(target ? target->w : w)),
        float4(s.viewUp, double(target ? target->h : h)),
        float4(s.viewForward, double(s.camera == View::Chase)),
        float4(wash.platform, double(wash.spraying)),
        float4(s.gun.tip, double(wash.rinse)),
        float4(s.gun.aim, s.gun.reach),
        float4({freightPort.width*.5,freightPort.height,deck}, wash.finish.film->drainedWater),
        oilUniform(m.loops[0]), oilUniform(m.loops[1]),
        float4({wear(m.rack[0]), wear(m.rack[1]), wear(m.rack[2])}, wear(m.rack[3])),
        float4({double(wash.hands), wear(m.hand), double(m.carrying == Tool::Pump)}, trayZ),
        float4({double(m.loops[0].stroke)/24, double(m.loops[1].stroke)/24, cabinet(1).x}, cabinet(1).y),
        float4({double(m.loops[0].testTicks>0),double(m.loops[1].testTicks>0),emptySeatYaw},0),
        float4(s.drinks[0].centre,0), orientation(s.drinks[0]),
        float4(s.drinks[1].centre,0), orientation(s.drinks[1]),
    });
    drawPass(d, d->wash, d->faces, target, camera.data(), sizeof camera);
    if (target) copyScene(d, target);
}

// Compare the artwork too. A change to a gauge, warning or phone page
// can leave all camera uniforms untouched. A cache hit skips both draws.
static bool drawInstruments(Display *d, const Scene &s, std::span<const std::byte> inputs = {}) {
    auto faces = instrumentFaces(s);
    if (!inputs.empty() && std::ranges::equal(inputs, d->cabinInputs) &&
        faces.size() == d->cabinFaces.size() && !faces.empty() &&
        !std::memcmp(faces.data(), d->cabinFaces.data(), faces.size() * sizeof(SDL_Vertex))) return true;

    geometry(d, d->faces, faces);
    if (!inputs.empty()) {
        d->cabinInputs.assign(inputs.begin(), inputs.end());
        d->cabinFaces = std::move(faces);
    }
    return false;
}

bool loading(Display *d, LoadStage stage, const char *capture) {
    // Service the window between batches. Discard input meant for the loading screen.
    SDL_Event event{};
    while (SDL_PollEvent(&event))
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            return false;
    int w{}, h{};
    outputSize(d, &w, &h);
    if (!w || !h) return true;
    geometry(d, nullptr, loadingPanel(stage, w, h));
    present(d, capture);
    return true;
}

constexpr int flightSlots = 171, baySlots = 52;

static Float4 plugUniform(int i, const ChargingLeads &leads, const Lift &lift, const Lift &other) {
    const Lift *connected = connectedTruck(i, lift, other);
    double mount = connected == &lift ? 1. : connected ? 2. : 0.;
    if (leads.loose[i]) mount = leads.hand == i ? -1. : -2.;
    return float4(plugPosition(i, leads, lift, other), mount);
}

static double detailCoordinate(Vec axis, Vec centre, double radius, double spacing) {
    double km = dot(axis, centre) * radius * .001;
    return std::round(km / spacing) * spacing;
}

static void drawMonitor(Display *d, Texture *target, FreightCamera lens, bool contact, std::span<Float4> base) {
    if (lens == FreightCamera::Dock && !contact) return;
    base[flightSlots+6].w = float(int(lens)+1); // tools.w is zero for the forklift
    drawPass(d, d->cameras, d->faces, target, base.data(), base.size_bytes());
}

void render(Display *d, const Scene &s, Overlay ui, const char *capture) {
    int w{}, h{};
    outputSize(d, &w, &h);
    if (!w || !h) {
        if (capture) throw std::runtime_error("Cannot capture an empty render target");
        return;
    }
    if (s.wash.active || s.camera == View::Chase) uploadFilm(d,s.wash);
    if (s.wash.active) {
        d->cabinInputs.clear();
        washView(d,s,w,h);
        auto vertices = prepareHud(s,ui,w,h);
        geometry(d, nullptr, vertices);
        return present(d,capture);
    }
    const bool bay = s.warehouseView || s.lookingIntoBay;
    auto *pass = bay ? (s.bayWithCockpit ? &d->interior : &d->warehouse)
                     : (s.camera == View::Chase ? &d->chase : &d->world);
    const bool scanner = s.player.phoneRaise == 1 && scanning(s.phone) && s.ground.place == Place::Foot && ui.screen == Screen::Play;
    const bool localMoon = bay || (s.body == moon && s.system.detail == 1);
    auto *target = sceneTarget(d, w, h, localMoon ? 1920 * 1080 : practicePixels, scanner);
    const int width = target ? target->w : w, height = target ? target->h : h;
    const float scale = panelScale(width, height);
    const double scannerWidth = scanner ? .5 * viewfinder.w * scale + 1 : 0;
    const double scannerHeight = scanner ? .5 * viewfinder.h * scale + 1 : 0;
    auto lift = s.liftCameras.value_or(LiftCameras{});
    auto access = float4({double(s.ground.shutter.travel)/doorTime,
                          double(s.ground.airstair.travel)/doorTime, double(s.ground.clamp.travel)/clampTicks},
                         double(clampedCargo(s.ground)));
    const auto &person = s.player;
    const auto &outfit = operatorLooks[s.phone.licence.holder.look];
    const auto guide = s.corridor.taxi;
    const auto &l = person.left, &rHand = person.right;
    const auto &bridge = s.ground.bridges[size_t(s.depot)];
    const auto pose = liftPose(s.bay);
    const auto &spill = s.spill;
    constexpr int spots = std::tuple_size_v<decltype(spill.spots)>;
    static_assert(spots == 12); // camera.glsl
    static_assert(std::tuple_size_v<Pallets> == 10); // camera.glsl
    const auto &lights = s.lightSwitches;
    const bool exercise = liveExercise(s.school);
    const double course = !exercise ? 0 : s.school.lesson == Lesson::Taxi ? 2 :
                          s.school.lesson == Lesson::Dock || s.school.lesson == Lesson::Burn ? 3 : 1;
    const Lift &other = s.parkedLift ? *s.parkedLift : s.bay;
    const auto parkedPose = liftPose(other);
    const auto prefix = std::to_array<Float4>({
        float4(s.eye, length(s.eye) - s.body.radius),
        float4(s.viewRight, double(width)),
        float4(s.viewUp, double(height)),
        float4(s.viewForward, s.body.radius),
        float4(beacon, padRadius),
        float4(padNormal(Depot::NorthRidge), s.body == practice ? 0. : routeLength),
        {}, {}, {}, {}, // towers
        {}, {}, // nozzles
        float4(selectorCentre, double(s.steering)),
        float4(stickPivot, armPadTop),
        float4(buildings[0].centre, 0),
        float4(buildings[0].halfSize, 0),
        float4(buildings[1].centre, 0),
        float4(buildings[1].halfSize, 0),
        float4(buildings[2].centre, 0),
        float4(buildings[2].halfSize, 0),
        float4(ridgeWall.centre, 0),
        float4(ridgeWall.halfSize, 0),
        float4({scale * cockpitScale * s.zoom, double(s.camera == View::Chase), double(s.phase == Phase::Crashed)},
               double(s.phoneDocked && s.ground.place == Place::Pilot)),
        float4(s.cabinToView.v, s.cabinToView.w),
        float4(s.cabinEye, double(s.hud.fuelFraction.has_value())),
        float4(rotate(cockpitRest, up), buttonStep),
        float4(gloveButton, buttonWidth),
        float4(firstButton, buttonHeight),
        float4(stripCentre, stripScale),
        float4({strip.x, strip.y, strip.w}, strip.h),
        float4({s.cover, s.blade, s.swept}, focalLength),
        float4({double(s.headlights), double(s.floods), s.tint}, s.gearExtension),
        float4(s.worldToShip.v, s.worldToShip.w),
        float4(s.sunlight, double(s.cabinLight)),
        float4({s.stickX, s.stickY, s.wash.finish.dust}, double(s.maintenance.loops[0].cover)/coverTicks),
        float4({double(s.nav), double(s.amberFlash), double(s.redFlash)}, double(s.whiteFlash)),
        float4({s.ship.type.gearHalfWidth, s.ship.type.gearHalfLength, eyeHeight}, gearStroke),
        float4(rotate(s.worldToShip, unit(s.eye)), double(s.sunVisible)),
        float4(s.padLamps[0], 0), float4(s.padLamps[1], 0), float4(s.padLamps[2], 0), float4(s.padLamps[3], 0),
        float4(taxiLamp, lampPitch),
        float4(s.chaseOffset, double(s.cabinLight)),
        float4({s.hud.engines.output.main, s.hud.engines.output.lift, deck}, double(s.towerFlash)),
        float4(s.vents[0], s.reverserExtension), float4(s.vents[1], s.exhaustSeconds),
        float4(s.vents[2], course), float4(s.vents[3], double(s.school.reached)),
        float4({s.weatherSeconds, double(s.weather), s.rain}, s.glass.wet),
        float4(tabletCentre, tabletScale),
        float4({tablet.x, tablet.y, tablet.w}, tablet.h),
        float4(s.corridor.along, double(s.corridor.count)),
        float4(s.corridor.vertical, double(s.corridor.ring)),
        float4(s.corridor.pad, 0),
        float4(exercise ? taxiGate : s.corridor.gates[0], taxiGateHalfWidth),
        float4(exercise ? taxiBay : s.corridor.gates[1], 0),
        float4(s.corridor.gates[2], 0), float4(s.corridor.gates[3], 0),
        float4({cloudBase, cloudTop, skyWidth}, skyHeight),
        float4({double(lights[0]),double(lights[1]),double(lights[2])},s.ground.stairDragMetres),
        float4({double(lights[3]),double(lights[4]),double(lights[5])},double(s.gearLeverUp)),
        float4({0,double(s.ground.parking),double(s.station.mode != Capture::Free)},double(s.ground.engines)),
        float4({double(s.power.battery),double(s.power.feed),double(s.power.coolant)},double(s.power.avionics)),
        float4({double(s.power.starting),double(s.power.stopping),double(s.bus)},double(s.displays)),
        access,
        float4(s.terminal, s.dock.extension),
        float4(s.terminalX, dockStop), float4(s.terminalZ, depotFace),
        float4({s.dock.clamps, s.dock.gapKPa / DockView::bridgeKPa, s.dock.door}, double(s.dock.approach.contact)),
        float4({freightPort.width / 2, freightPort.height, bridgeLength}, tailArm),
        float4({bridge.gap, bridge.offset, bridge.yaw}, terminalEnd),
        float4(overheadCentre, overheadScale),
        float4({s.ground.gear.wheels[0].angle,s.ground.gear.wheels[1].angle,s.rightPedal},s.leftPedal),
        float4({s.ground.gear.wheels[0].spin,s.ground.gear.wheels[1].spin,
                s.ground.gear.wheels[2].spin}, s.ground.gear.wheels[3].spin),
        float4(throttleGrip(s.throttle),throttleGrip(.5).z),
        float4(outfit.skin,s.phone.licence.holder.look), float4(outfit.hair,0),
        float4(outfit.shirt,0), float4(outfit.vest,0),
        float4({s.hudHinge.x,s.hudHinge.z,s.hudRight.x},s.hudRight.z),
        float4({s.lensTravel, guide == TaxiGuide::None ? 0. : guide == TaxiGuide::ToDock ? 1. : -1.,
                s.dock.approach.offset},s.dock.approach.gap),
        float4(person.hips,person.phoneRaise), float4(person.chest,person.seatYaw),
        float4(person.head,person.harness), float4(person.facing,seatPivot.z),
        float4(l.shoulder,0), float4(l.elbow,0), float4(l.hand,0),
        float4(l.knee,0), float4(l.ankle,0), float4(l.toe,0),
        float4(rHand.shoulder,0), float4(rHand.elbow,0), float4(rHand.hand,0),
        float4(rHand.knee,0), float4(rHand.ankle,0), float4(rHand.toe,0),
        float4(s.drinks[0].centre,0), orientation(s.drinks[0]),
        float4(s.drinks[1].centre,0), orientation(s.drinks[1]),
        float4(s.waterNormal,s.ripple),
        float4(spill.lid.centre,double(s.openCup)), orientation(spill.lid),
        float4(spill.low,double(spill.flying)), float4(spill.high,double(spill.count)),
        {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, // coffee centres
        {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, // directions
        {}, {}, {}, {}, {}, {}, {}, {}, // grip faces
        {}, {}, {}, {}, {}, {}, {}, {}, // horizontal axes
        {}, {}, {}, {}, {}, {}, {}, {}, // vertical axes
        float4({apronRadius, taxiHalfWidth, s.system.detail}, double(s.maintenance.loops[1].cover)/coverTicks),
        float4(s.system.home, practice.radius), float4(s.system.satellite, moon.radius),
        float4(freightScreen, double(s.freightCamera)),
        {}, {}, {}, {}, // terrain frame and detail map
        {}, {}, {}, {}, {}, {}, {}, {}, // glass
        float4(s.showWarehouse ? s.bay.truck.position : Vec{0,-100,0}, s.bay.truck.heading),
        {}, // cargo count
        float4({s.bay.lift, deck, hatch}, forkReach),
        float4(lift.mast, double(s.warehouseView && s.ground.place != Place::Foot && s.camera == View::Cab)),
        float4(lift.leftTip, double(s.loadStatus == LoadStatus::Secured)),
        float4({forkScreen.x, forkScreen.y, forkScreen.w}, forkScreen.h),
        float4({s.bay.liftSpeed, scannerWidth, scannerHeight}, schoolDesktop(s.school) ? -1. : 0.),
        float4(s.chassis.tilt.v, s.chassis.tilt.w),
        float4({s.chassis.heave, forklift.radius, s.bay.truck.steering}, s.bay.truck.speed),
        {}, {}, {}, {}, {}, // forklift hubs and spin
        float4(servicePanel, servicePitch),
        float4({stairX, stepRun, buttonOffset}, capRadius),
        float4(s.berthEye, double(s.lookingIntoBay)),
        float4(stairPanel, s.buttonDepth[dockButton]),
        float4(leverPivot, s.ground.clamp.down ? -leverThrow : leverThrow),
        float4({s.zoom, double(s.bay.truck.braking), double(s.district.active)}, 360. / s.bayFocal),
        float4(inbound, double(s.counter.shelf[0])), float4(s.pickupBin, double(s.counter.shelf[1])),
        float4(shelf(1), double(s.counter.shelf[2])), float4(tray, double(s.counter.tray)),
        float4(badge, double(s.counter.rack[0].has_value())), float4(rack(0), double(s.counter.rack[1].has_value())),
        float4(cellSocket, double(s.socket)), float4(cartonHalf, double(s.carried)),
        float4({s.baySeconds, double(s.ground.place == Place::Foot), double(s.carriedCell.has_value())},
               double(s.phone.held)),
        float4(monitorFront, monitorWidth), float4(monitorNormal, monitorHeight),
        float4(aisleScreen, double(s.ground.aisleCamera)),
        float4({bulkheadHalfWidth, bulkheadZ, doorwayHalfWidth}, doorwayZ),
        float4({s.buttonDepth[0],s.buttonDepth[1],s.buttonDepth[2]},s.buttonDepth[3]),
        float4({s.buttonDepth[4],s.buttonDepth[5],s.buttonDepth[6]},s.buttonDepth[7]),
        float4(hatchSpindle,lockAngle(s.ground.shutter)),
        float4(stairSpindle,lockAngle(s.ground.airstair)),
        float4({handleDepth(s.ground.shutter),handleDepth(s.ground.airstair),handleLength},0),
        float4({double(isLocked(s.ground.shutter)),double(isLocked(s.ground.airstair)),
                double(s.ground.shutter.sealFault)},double(s.ground.airstair.sealFault)),
        float4({s.tram.z,s.tram.opening,double(s.district.door)/flatTravel},double(s.district.light)),
        float4({double(s.district.model),double(s.district.meal),double(s.district.heating)/heatTicks},
               double(s.district.desk)),
        float4(lunchPosition,double(s.district.carried)),
        float4({s.benchPack.value_or(-1.), s.carriedPack.value_or(-1.), s.bay.booster.value_or(-1.)},
               other.booster.value_or(-1.)),
        float4(transformPoint(parkedPose, other.truck.position),other.truck.heading),
        float4(parkedPose.turn.v,parkedPose.turn.w),
        float4({other.lift, other.charge, s.bay.charge},s.parkedLift ? double(other.number) : 0.),
        float4(chargingPost(0),0), float4(chargingPost(1),0),
        plugUniform(0, s.leads, s.bay, other), plugUniform(1, s.leads, s.bay, other),
        float4(pose.turn.v,pose.turn.w), float4(s.showWarehouse ? transformPoint(pose, s.bay.truck.position) : Vec{0,-100,0},0)
    });
    static_assert(std::size(prefix) == flightSlots + baySlots);
    std::array<Float4, std::size(prefix) + 2 * std::tuple_size_v<Pallets>> base{};
    std::ranges::copy(prefix, base.begin());
    constexpr int controls = std::tuple_size_v<GripFaces>;
    static_assert(controls == 8);
    auto *faces = base.data() + flightSlots - 16 - 3*controls; // before paving
    for (int i=0; i<controls; ++i) {
        const auto &face = s.grips[i];
        faces[i] = float4(face.centre,face.depth);
        faces[controls+i] = float4(face.across,face.width);
        faces[2*controls+i] = float4(face.top,face.height);
    }
    auto *drops = faces - 2*spots;
    for (int i=0; i<spill.count; ++i) {
        drops[i] = float4(spill.spots[i].centre,spill.spots[i].stretch);
        drops[spots+i] = float4(spill.spots[i].direction,double(spill.spots[i].index));
    }
    auto &cargo = base[flightSlots+1];
    // Both forklift and ship cameras see the same skids. Pack only those
    // at this depot or on the deck, keeping the original document index.
    int count = 0;
    for (int i = 0; i < int(s.pallets.size()); ++i) {
        const auto &p = s.pallets[i];
        if (p.support != Support::Ship && (!s.showWarehouse || p.site != s.depot)) continue;
        auto *entry = base.data() + flightSlots + baySlots + 2 * count++;
        entry[0] = float4(p.position, std::cos(p.angle));
        if (s.parkedLift && onForks(p, other) && other.tip.angle)
            base[flightSlots + baySlots - 5].w = float(count);
        if (onForks(p, s.bay) && s.bay.tip.angle)
            base[flightSlots + baySlots - 1].w = float(count);
        const int form = p.tag ? 6 + (i - 2) : i; // After the two orders, three cartons and staff ID.
        const auto kind = p.tag ? p.tag->kind : Freight::General;
        entry[1] = float4({std::sin(p.angle), double(form), double(kind)},
                          p.leaking ? 1 - p.lostGasKg / gasKg : -1);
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
    std::array<Float4, flightSlots + dustSlots + stationSlots> camera{};
    // HOLD can see the forklift through the open hatch, even from the cab.
    if (s.showWarehouse) {
        const auto &wheels = s.bay.truck.wheels;
        auto *hubs = base.data() + flightSlots + 9;
        for (int i = 0; i < 4; ++i)
            hubs[i] = float4(vec_add(wheelCentre(forklift, i), vec_scale(up, wheels[i].ground)), wheels[i].angle);
        hubs[4] = float4({wheels[0].spin, wheels[1].spin, wheels[2].spin}, wheels[3].spin);
    }
    std::copy_n(base.begin(), bay ? base.size() : flightSlots, camera.begin());
    if (!bay) {
        auto *port = camera.data() + flightSlots + dustSlots;
        const auto &v = s.station;
        port[0] = float4(v.eye, double(v.number));
        port[1] = float4(v.local.v, v.local.w);
        port[2] = float4(v.ship.v, v.ship.w);
        port[3] = float4(v.relative.point, double(v.display));
        port[4] = float4(v.carriage, v.clamp);
        for (size_t i = 0; i < std::size(yard); ++i) {
            port[5 + 2*i] = float4(yard[i].centre, double(yard[i].kind));
            port[6 + 2*i] = float4(yard[i].half, 0);
        }
        auto *dust = camera.data() + flightSlots;
        dust[0] = float4(s.dust.low, double(s.dust.count));
        dust[1] = float4(s.dust.high, 0);
        dust[2] = float4(s.dust.east, s.dust.ground);
        dust[3] = float4(s.dust.vertical, 0);
        for (int i = 0; i < s.dust.count; ++i) {
            const auto &w = s.dust.waves[i];
            dust[4 + i*2] = float4(w.centre, w.radius);
            dust[5 + i*2] = float4({1 / w.width, 1 / w.thickness, w.density}, 0);
        }
        for (int i = 0; i < 2; ++i) {
            const auto &bell = s.nozzles[i];
            camera[10 + i] = float4({bell.main.x, bell.main.y, bell.lift.x}, bell.lift.z);
        }
    }
    if (s.body == practice) {
        camera[6] = float4(s.windVelocity, 0);
        for (int i = 0; i < 8; ++i) {
            const double *arc = &s.glass.arc[4 * i];
            camera[flightSlots - 8 + i] = float4({arc[0], arc[1], arc[2]}, arc[3]);
        }
    }
    // Only the flight deck has windows onto the landscape.
    if (!exercise && (!bay || s.bayWithCockpit) && s.system.detail > 0) {
        const bool lunar = s.body == moon;
        const double altitude = length(s.eye) - s.body.radius;
        // Widen the lunar maps above the local hills to cover the visible hemisphere.
        const double mapWidth = !lunar ? 128. : altitude < 650 ? 8.192 : altitude < 12000 ? 32. : 68.;
        Vec normal = unit(s.eye);
        bool refresh = d->mapWidth != mapWidth || length(vec_sub(normal, d->mapCentre)) * s.body.radius > mapWidth * 250;
        if (refresh) {
            d->mapCentre = normal;
            d->mapWidth = mapWidth;
        }
        auto *projection = camera.data() + flightSlots - 12;
        Vec x = unit(cross(d->mapCentre, std::abs(d->mapCentre.z) < .9 ? forward : right));
        projection[0] = float4(d->mapCentre, mapWidth);
        projection[1] = float4(x, double(d->heights->w));
        Vec y = cross(d->mapCentre, x);
        projection[2] = float4(y, groundHeight(s.eye, s.body));
        auto &detailMap = camera[flightSlots - 9];
        if (refresh) drawPass(d, d->bake, d->noise, d->heights, camera.data(), flightSlots * sizeof(Float4));
        // Snap to the texel grid so overlapping detail stays still.
        const double detailWidth = lunar ? .256 : 2.; // kilometres
        // Detail samples reach at most 700 m from the camera. Leave room
        // for the tallest ridge, then bake only on the final descent.
        if (refresh) d->detailCentre = {};
        bool refreshDetail = altitude < (lunar ? 600 : 5000) &&
                             length(vec_sub(normal, d->detailCentre)) * s.body.radius > detailWidth * 128;
        if (refreshDetail) d->detailCentre = normal;
        const double spacing = detailWidth / d->detail->w;
        const double detailX = detailCoordinate(x, d->detailCentre, s.body.radius, spacing);
        const double detailY = detailCoordinate(y, d->detailCentre, s.body.radius, spacing);
        detailMap = float4({detailX, detailY, detailWidth}, double(d->detail->w));
        if (refreshDetail) drawPass(d, d->bake, d->noise, d->detail, camera.data(), flightSlots * sizeof(Float4));
    }
    if (!exercise && s.body == practice && s.system.detail > 0) {
        drawPass(d, d->weather, d->noise, d->atmosphere, camera.data(), flightSlots * sizeof(Float4));
    } else if (s.body == moon) {
        // The same two tower crews are visible from the aisle and the pilot seat.
        for (int i = 0; i < 2; ++i) {
            const auto &shift = s.towers[i];
            camera[6 + 2 * i] = float4({shift.position, shift.facing, shift.stride}, shift.reach);
            camera[7 + 2 * i] = float4(shift.contact, double(shift.staffed));
        }
    }
    if (s.lookingIntoBay) {
        camera[1] = float4(rotate(s.worldToShip, s.viewRight), double(width));
        camera[2] = float4(rotate(s.worldToShip, s.viewUp), double(height));
        camera[3] = float4(rotate(s.worldToShip, s.viewForward), s.body.radius);
    }
    // Keep the instrument sheet and the seated cabin together. Weather
    // lighting and station cameras also have inputs outside the sheet.
    const bool freightVisible = freightMonitorVisible(s, width, height);
    const bool cacheCabin = pass == &d->world && s.body == moon && !s.dust.count &&
                            !s.station.number && !freightVisible;
    if (!cacheCabin) d->cabinInputs.clear();
    bool reuseCabin = false;
    if (bay || s.camera == View::Cab || (s.body == moon && length(s.terminal) <= 800)) {
        if (cacheCabin) {
            // Only the exterior pass reads these changing values. Keep
            // the light, pose, controls and projection in the comparison.
            auto inputs = camera;
            std::fill_n(inputs.begin() + 6, 4, Float4{}); // tower crews
            inputs[49].x = 0; // weather time
            inputs[flightSlots - 15] = {}; // Home in the lunar sky
            reuseCabin = drawInstruments(d, s, std::as_bytes(std::span(inputs)));
        } else drawInstruments(d, s);
    }

    if (bay && liftMonitorVisible(s, width, height))
        drawPass(d, d->cameras, d->faces, d->feeds, camera.data(), sizeof base);
    if (freightVisible)
        drawMonitor(d, d->freightCam, s.freightCamera, s.dock.approach.contact, base);
    if (aisleMonitorVisible(s, width, height))
        drawMonitor(d, d->aisleCam, s.ground.aisleCamera, s.dock.approach.contact, base);

    // The airless moon can reuse the practice sky target as a volume atlas.
    if (!bay && s.dust.count) {
        drawPass(d, d->dust, d->noise, d->atmosphere, camera.data(), sizeof camera);
    }
    // Use one intermediate image. The seated view stores a glass mask
    // in alpha. The deck and chase views need floating-point depth in metres.
    auto *first = bay ? (s.bayWithCockpit ? &d->deckView : nullptr)
                      : (s.camera == View::Chase ? &d->terrain : &d->cabin);
    const auto bytes = bay ? sizeof base : sizeof camera;
    // SDL compiles a pipeline for each target format on first use. Warm
    // both sides of the doorway at dispatch with a triangle of zero area.
    bool warm = bay && !first && !d->interiorReady;
    if ((first && !reuseCabin) || warm) {
        auto format = first == &d->cabin ? SDL_PIXELFORMAT_RGBA32 : SDL_PIXELFORMAT_RGBA64_FLOAT;
        if (!d->layer || d->layer->w != width || d->layer->h != height || d->layer->format != format) {
            destroy(&d->layer);
            d->layer = texture(d, width, height, format);
        }
        drawPass(d, warm ? d->deckView : *first, d->faces, d->layer, camera.data(), bytes, warm);
    }
    if (warm) drawPass(d, d->interior, d->layer, target, camera.data(), bytes, true);
    if (bay) d->interiorReady = true;
    drawPass(d, *pass, first ? d->layer : d->faces, target, camera.data(), bytes);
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
