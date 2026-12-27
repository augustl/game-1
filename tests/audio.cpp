#include "simulation.hpp"
#include "freight.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>

#define CHECK(condition)                                                                               \
    do {                                                                                               \
        if (!(condition)) {                                                                            \
            std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition);                          \
            std::exit(1);                                                                              \
        }                                                                                              \
    } while (false)

static AudioScene listen(const State &s, View view = View::Cab) {
    return prepareAudio(s, prepare(s, view));
}

static Layer layer(const State &s, Sound sound) {
    return listen(s).loops[size_t(sound)];
}

static void starter() {
    auto s = coldStart();
    auto silent = listen(s);
    for (auto sound : {Sound::Cabin, Sound::Pump, Sound::Motor, Sound::Servo})
        CHECK(silent.loops[size_t(sound)].gain == 0);
    for (int i : {0,1,2}) {
        Controls c{};
        c.clicks.set(size_t(powerKeys[i]));
        auto next = update(s,c);
        auto cues = soundCues(s,next,c);
        CHECK(cues.flags[size_t(Cue::Switch)]);
        CHECK(cues.sources[size_t(Cue::Switch)] == vec_add(pilotEye, powerKey(i)));
        s = next;
    }
    for (int i = 0; i < flowTicks; ++i) s = update(s,{});
    CHECK(listen(s).loops[size_t(Sound::Pump)].gain > 0);
    CHECK(layer(s, Sound::Motor).gain == 0);
    for (int i = 0; i < startTicks / 2; ++i) s = update(s,{.heldButton = Switch::Start});
    auto half = layer(s, Sound::Motor);
    CHECK(half.gain > 0);
    s = update(s,{.heldButton = Switch::Start});
    CHECK(layer(s, Sound::Motor).rate > half.rate);
    for (int i = 0; i < startTicks / 2; ++i) s = update(s,{.heldButton = Switch::Start});
    CHECK(layer(s, Sound::Motor).gain == 0);
}

static void ringback() {
    auto s = coldStart();
    for (auto action : {PhoneAction::Toggle, PhoneAction::Home, PhoneAction::Dialler, PhoneAction::RidgeLine})
        s = update(s,{.phone=action});
    const auto channel = size_t(Sound::Ringback);
    CHECK(listen(s).loops[channel].gain > 0);
    auto pocket = update(s,{.phone=PhoneAction::Toggle});
    // Raising the handset forces the cab view until the hand drops.
    for (int i=0; i<phoneTicks; ++i) pocket = update(pocket,{});
    auto gain = listen(pocket).loops[channel].gain;
    CHECK(gain > 0 && gain < listen(s).loops[channel].gain);
    CHECK(listen(pocket,View::Chase).loops[channel].gain == 0);
    for (int i=0; i<contacts[1].connectTicks; ++i) s = update(s,{});
    CHECK(!listen(s).loops[channel].gain);
}

static void compressor() {
    constexpr auto index = size_t(Sound::Compressor);
    auto s = dispatch();
    CHECK(listen(s).loops[index].gain == 0);
    s = update(s, {.wheel = 20});
    auto start = listen(s).loops[index];
    for (int i = 0; i < 120; ++i) s = update(s, {});
    auto ready = listen(s).loops[index];
    CHECK(ready.gain > start.gain && ready.rate > start.rate);
    CHECK(s.output == EngineOutput{} && s.fuelKg == openingShift().fuelKg);
    CHECK(listen(s, View::Chase).loops[index].gain == 0);
    for (Vec axis : {up, forward}) {
        auto loaded = listen(update(s, {axis})).loops[index];
        CHECK(loaded.rate > ready.rate && loaded.gain > ready.gain);
    }
    s.fuelKg = 0;
    CHECK(listen(s).loops[index].gain == 0);
}

static void perspective() {
    auto s = dispatch();
    s.throttle = s.actualThrottle = 1;
    auto idle = listen(s);
    CHECK(idle.volume == 1 && idle.loops[size_t(Sound::Cabin)].gain > 0);
    CHECK(idle.loops[size_t(Sound::Drive)].gain == 0);
    s.cockpit.headlights = true;
    CHECK(listen(s).loops[size_t(Sound::Pump)].rate > idle.loops[size_t(Sound::Pump)].rate);
    s.output.main = .25;
    auto low = listen(s);
    s.output.main = 1;
    auto full = listen(s);
    CHECK(low.loops[size_t(Sound::Drive)].gain > 0);
    CHECK(full.loops[size_t(Sound::Drive)].gain > low.loops[size_t(Sound::Drive)].gain);
    CHECK(full.loops[size_t(Sound::Turbine)].rate > low.loops[size_t(Sound::Turbine)].rate);
    CHECK(full.loops[size_t(Sound::Lift)].gain == 0);
    CHECK(full.loops[size_t(Sound::Exhaust)].gain == 0);
    CHECK(listen(s, View::Chase).volume == 0);
    s = State{};
    s.output.lift = 1;
    auto surface = listen(s, View::Chase);
    CHECK(surface.volume == 1 && surface.loops[size_t(Sound::Exhaust)].gain > 0);
    CHECK(surface.loops[size_t(Sound::Cabin)].gain == 0);
    s.position.y += 10000;
    auto high = listen(s, View::Chase);
    CHECK(high.volume > 0 && high.volume < surface.volume);
    CHECK(high.loops[size_t(Sound::Exhaust)].cutoff < surface.loops[size_t(Sound::Exhaust)].cutoff);
    s.position.y += 40000;
    CHECK(listen(s, View::Chase).volume == 0);
    CHECK(listen(s).loops[size_t(Sound::Lift)].gain > 0);
    s.ground.place = Place::Forklift;
    CHECK(listen(s).volume == 0);
}

static Cues tick(State *s, const Controls &c, Cues *pending = nullptr) {
    auto next = update(*s, c);
    auto events = soundCues(*s, next, c);
    if (pending) collect(pending, events);
    *s = next;
    return events;
}

static void mechanisms() {
    State s{.throttle = 1, .actualThrottle = 1};
    Exchange e{};
    CHECK(tick(&s, {forward}, &e.sounds).flags[size_t(Cue::Ignite)]);
    CHECK(!tick(&s, {forward}, &e.sounds).flags[size_t(Cue::Ignite)]);
    tick(&s, {.toggleReverser = true}, &e.sounds);
    CHECK(s.reverser.ticksLeft == reverserTravel);
    CHECK(listen(s).loops[size_t(Sound::Servo)].gain == 0);
    for (int i = 0; i < 120 && s.output.main; ++i) tick(&s, {}, &e.sounds);
    CHECK(e.sounds.flags[size_t(Cue::Release)] && e.sounds.flags[size_t(Cue::Hydraulic)]);
    CHECK(listen(s).loops[size_t(Sound::Servo)].gain > 0);
    for (int i = 1; i < reverserTravel; ++i) tick(&s, {}, &e.sounds);
    CHECK(listen(s).loops[size_t(Sound::Servo)].gain == 0);
    Cues cues{};
    readSnapshot(&e, &cues);
    CHECK(cues.flags[size_t(Cue::Ignite)] && cues.flags[size_t(Cue::Lock)]);
    readSnapshot(&e, &cues);
    CHECK(cues.flags.none());
    tick(&s, {forward}, &e.sounds);
    CHECK(s.output.main < 0 && listen(s).loops[size_t(Sound::Drive)].gain > 0);
    tick(&s, {.reset = true}, &e.sounds);
    CHECK(e.sounds.flags.count() == 1 && e.sounds.flags[size_t(Cue::Reset)]);
}

static void panelClicks() {
    for (bool inside : {false,true}) {
        auto s = opening();
        s.ground.place = Place::Foot;
        s.ground.feet = inside ? Vec{-1.88,deck,stairPanel.z} : Vec{-1.45,0,hatch+1.4};
        auto listener = listen(s);
        CHECK(listener.volume > 0);
        CHECK(listener.loops[size_t(Sound::Cabin)].gain > 0);
        Controls press{.heldButton=Switch::CloseHatch};
        press.clicks.set(size_t(press.heldButton));
        auto next = update(s,press);
        auto down = soundCues(s,next,press);
        CHECK(down.flags.count() == 1 && down.flags[size_t(Cue::ButtonDown)]);
        press.clicks.reset();
        s = next;
        for (int i = 0; i < 60; ++i) {
            next = update(s,press);
            CHECK(soundCues(s,next,press).flags.none());
            s = next;
        }
        int releases = 0;
        for (int i = 0; i < buttonCycle; ++i) {
            next = update(s,{});
            releases += soundCues(s,next,{}).flags[size_t(Cue::ButtonUp)];
            s = next;
        }
        CHECK(releases == 1);
        Mixer mixer{};
        Samples clips{};
        clips[size_t(Sound::Switch)] = std::vector<Stereo>(64, {.5f,.5f});
        std::array<Stereo, 32> out{};
        mix(&mixer, clips, listener, down, out);
        CHECK(out[31].left > 0);
    }
}

static void lockSounds() {
    for (bool inside : {false,true}) {
        auto s = receiving();
        s.ground.place = Place::Foot;
        s.ground.feet = inside ? Vec{stairX,deck,hatch-1.4} : Vec{-.98,0,hatch+1.2};
        auto spindle = inside ? stairSpindle : hatchSpindle;
        for (int cycle=0; cycle<2; ++cycle) {
            for (int i=0; i<lockTicks; ++i) {
                Controls c{};
                if (!i) c.clicks.set(size_t(inside ? Switch::StairLock : Switch::HatchLock));
                auto next = update(s,c);
                auto cues = soundCues(s,next,c);
                CHECK(cues.flags[size_t(Cue::Switch)] == (i == 0));
                CHECK(cues.flags[size_t(Cue::Bolt)] == (i == lockTicks-1));
                if (!i) CHECK(cues.sources[size_t(Cue::Switch)] == spindle);
                if (i == lockTicks-1) CHECK(cues.sources[size_t(Cue::Bolt)] == spindle);
                s = next;
            }
        }
    }
}

static Stereo hear(const Samples &clips, const AudioScene &scene, Cues cue) {
    Mixer mixer{};
    mixer.volume = 1;
    std::array<Stereo, 64> out{};
    mix(&mixer, clips, scene, cue, out);
    return out.back();
}

static float peak(std::span<const Stereo> out, int tenth) {
    float value = 0;
    for (int i = tenth*sampleRate/10; i < (tenth+1)*sampleRate/10; ++i)
        value = std::max(value,std::abs(out[i].left));
    return value;
}

static void acoustics() {
    auto s = opening();
    auto hum = [](const AudioScene &scene) { return scene.loops[size_t(Sound::Cabin)]; };
    CHECK(hum(listen(s)).gain > 0 && hum(listen(s,View::Chase)).gain > 0);
    s.ground.place = Place::Foot;
    s.ground.feet = {-1.45,0,hatch+1.4};
    auto near = listen(s);
    s.ground.feet.z += 15;
    auto far = listen(s);
    CHECK(hum(far).gain > 0 && hum(far).gain < hum(near).gain);
    CHECK(hum(far).cutoff < hum(near).cutoff);
    s.ground.feet.z -= 15;
    s.ground.shutter = {};
    auto shut = listen(s);
    CHECK(hum(shut).gain > 0 && hum(shut).gain < hum(near).gain);
    CHECK(hum(shut).cutoff < hum(near).cutoff);
    s.ground.airstair = {true,doorTime-1};
    CHECK(hum(listen(s)).gain > hum(shut).gain);
    CHECK(listen(s).loops[stairLoop].gain > 0);
    auto stopped = update(s,{});
    CHECK(soundCues(s,stopped,{}).flags[size_t(Cue::StairStop)]);
    CHECK(listen(stopped).loops[stairLoop].gain == 0);
    s.ground.shutter = {false,1};
    CHECK(listen(s).loops[hatchLoop].gain > 0 && listen(s).loops[stairLoop].gain > 0);
    auto both = soundCues(s,update(s,{}),{});
    CHECK(both.flags[size_t(Cue::HatchStop)] && both.flags[size_t(Cue::StairStop)]);
    s.ground.bridges[size_t(Depot::Central)] = {};
    CHECK(hum(listen(s)).gain == 0);

    // The switch stays put while the listener looks across the dashboard.
    Samples clips{};
    clips[size_t(Sound::Switch)] = std::vector<Stereo>(128, {.5f,.5f});
    auto cab = dispatch();
    auto click = [](const State &s, Switch key) {
        Controls c{};
        c.clicks.set(size_t(key));
        return soundCues(s,update(s,c),c);
    };
    auto left = click(cab,Switch::Head);
    auto right = click(cab,Switch::Glovebox);
    auto a = hear(clips, listen(cab),left), b = hear(clips, listen(cab),right);
    CHECK(a.left > a.right && b.left < b.right);
    cab.cabLook.x = -1.45;
    auto turned = hear(clips, listen(cab),left);
    CHECK(turned.left < turned.right);
    auto key = click(opening(),Switch::CloseHatch);
    CHECK(key.flags.none()); // Still seated on the forklift.
    s.ground.bridges[size_t(Depot::Central)] = {bridgeOpen,true};
    key = click(s,Switch::CloseHatch);
    auto close = hear(clips, near,key), distant = hear(clips, far,key);
    CHECK(close.left + close.right > distant.left + distant.right);
    Mixer mixer{};
    std::vector<Stereo> out(sampleRate);
    mix(&mixer,clips,near,key,out);
    CHECK(out[800].left == 0 && out[1600].left > 0 && out[1600].right == 0);
    CHECK(out[2100].right > 0);
    CHECK(peak(out, 1) > peak(out, 4) && peak(out, 4) > peak(out, 9));
    CHECK(peak(out, 9) < .001f * peak(out, 0));
}

static double energy(Mixer *mixer, const Samples &clips, const AudioScene &audio, Cues cue = {}) {
    std::array<Stereo, 400> out{};
    mix(mixer, clips, audio, cue, out);
    double power = 0;
    for (auto x : out) power += x.left*x.left+x.right*x.right;
    return power;
}

static void warehouse() {
    Samples clips{};
    warehouseSamples(&clips);
    auto s = opening();
    CHECK(layer(s, Sound::Fans).gain > 0 && !layer(s, Sound::Motor).gain);
    CHECK(!layer(s, Sound::Leak).gain && !clips[size_t(Sound::Leak)].empty());
    auto broken = s;
    auto &gas = broken.bay.pallets[2];
    shock(&gas,2);
    auto burst = soundCues(s,broken,{});
    CHECK(burst.flags[size_t(Cue::Rupture)] && burst.sources[size_t(Cue::Rupture)] == vec_add(gas.position, vec_scale(up, 1.57)));
    CHECK(!soundCues(broken,update(broken,{}),{}).flags[size_t(Cue::Rupture)]);
    auto full = layer(broken, Sound::Leak);
    CHECK(full.gain > 0 && full.pan < 0);
    gas.lostGasKg = 80;
    CHECK(layer(broken, Sound::Leak).gain > 0 && layer(broken, Sound::Leak).gain < full.gain);
    gas.site = Depot::NorthRidge;
    CHECK(!layer(broken, Sound::Leak).gain);
    gas.site = Depot::Central;
    gas.lostGasKg = gasKg;
    CHECK(!layer(broken, Sound::Leak).gain);
    auto parked = s;
    parked.ground.bridges[0] = {};
    CHECK(listen(parked).loops[size_t(Sound::Fans)].gain > 0);
    CHECK(!listen(parked).loops[size_t(Sound::Cabin)].gain);
    CHECK(!listen(dispatch()).loops[size_t(Sound::Fans)].gain);

    Mixer mixer{};
    CHECK(energy(&mixer, clips, listen(s)) > 0);
    for (int i=0; i<30; ++i) tick(&s, {forward});
    auto slow = layer(s, Sound::Motor);
    int joints = 0;
    for (int i=30; i<200; ++i) {
        auto c = tick(&s, {forward});
        joints += c.flags[size_t(Cue::Joint)];
        CHECK(!c.flags[size_t(Cue::Bump)]);
        CHECK(!layer(s, Sound::Scrape).gain);
    }
    auto fast = layer(s, Sound::Motor);
    CHECK(fast.rate > slow.rate && fast.gain > 0 && layer(s, Sound::Tyres).gain > 0);
    CHECK(listen(s,View::Chase).loops[size_t(Sound::Motor)].gain < fast.gain);
    CHECK(energy(&mixer, clips, listen(s)) > 0);
    auto braking = s;
    for (int i=0; i<300; ++i) {
        auto next = update(braking,{up});
        CHECK(!soundCues(braking,next,{up}).flags[size_t(Cue::Bump)]);
        braking = next;
    }
    CHECK(!braking.bay.lifts[size_t(Depot::Central)].truck.speed);
    int hits = 0;
    for (int i=200; i<400; ++i) {
        auto c = tick(&s, {forward});
        joints += c.flags[size_t(Cue::Joint)];
        hits += c.flags[size_t(Cue::Bump)];
    }
    CHECK(hits == 1 && joints == 2);
    auto falling = opening();
    falling.bay.lifts[size_t(Depot::Central)].tip = {1,89.9*rad,.65};
    auto down = update(falling,{});
    auto thud = soundCues(falling,down,{});
    CHECK(onSide(down.bay.lifts[size_t(Depot::Central)]) && thud.flags[size_t(Cue::Bump)]);
    CHECK(thud.sources[size_t(Cue::Bump)].y < .2);
    CHECK(!soundCues(down,update(down,{}),{}).flags[size_t(Cue::Bump)]);
    CHECK(!layer(s, Sound::Motor).gain && !layer(s, Sound::Scrape).gain);
    int pickups = 0;
    for (int i=0; i<70; ++i) {
        auto c = tick(&s, {.rotation=vec_scale(up, -1)});
        CHECK(!c.flags[size_t(Cue::Bump)]);
        if (c.flags[size_t(Cue::Pickup)]) {
            ++pickups;
            CHECK(c.sources[size_t(Cue::Pickup)] == s.bay.pallets[0].position);
        }
    }
    CHECK(pickups == 1 && carrying(s.bay,Depot::Central));
    CHECK(layer(s, Sound::Hoist).gain > 0 && !layer(s, Sound::Valve).gain);
    auto empty = s;
    empty.bay.pallets[0] = {palletStand};
    CHECK(layer(s, Sound::Hoist).gain > listen(empty).loops[size_t(Sound::Hoist)].gain);
    auto floor = s;
    int drops = 0;
    for (int i=0; i<180; ++i) {
        auto c = tick(&s, {.rotation=up});
        if (i == 30) CHECK(!layer(s, Sound::Hoist).gain && layer(s, Sound::Valve).gain > 0);
        drops += c.flags[size_t(Cue::SetDown)];
    }
    CHECK(drops == 1 && !layer(s, Sound::Valve).gain);
    s = floor;
    for (int i=0; i<1400; ++i) tick(&s, {forward});
    for (int i=0; i<200; ++i) tick(&s, {.rotation=vec_scale(up, -1)});
    for (int i=0; i<350; ++i) tick(&s, {forward});
    Cues pending{};
    int landings = 0, stops = 0;
    for (int i=0; i<300; ++i) {
        auto c = tick(&s, {.rotation=up});
        landings += c.flags[size_t(Cue::Deck)];
        stops += c.flags[size_t(Cue::MastStop)];
        collect(&pending,c);
    }
    CHECK(landings == 1 && stops == 1 && onDeck(s.bay));
    CHECK(pending.strength[size_t(Cue::Deck)] > .8f);
    mixer = {};
    mixer.volume = 1;
    CHECK(energy(&mixer, clips, {.volume=1,.ear=listen(s).ear,.room=Room::Warehouse},pending) > .1);
    CHECK(!layer(s, Sound::Scrape).gain);
    for (int i=0; i<40; ++i) tick(&s, {vec_scale(forward, -1)});
    CHECK(layer(s, Sound::Scrape).gain > 0);
    for (int i=0; i<330; ++i) tick(&s, {vec_scale(forward, -1)});
    CHECK(!layer(s, Sound::Scrape).gain);

    // A clean pass fits between the skids. Moving a tine against a runner scrapes.
    s = opening();
    auto &truck = s.bay.lifts[size_t(Depot::Central)].truck;
    truck.position = vec_sub(palletStand, vec_scale(forward, forkReach));
    truck.speed = .5;
    CHECK(!layer(s, Sound::Scrape).gain);
    truck.position.x += .27;
    CHECK(layer(s, Sound::Scrape).gain > 0);

    s = receiving();
    s.ground.place = Place::Foot;
    s.ground.feet = {-5.85,0,-1.25};
    Controls box{};
    box.clicks.set(size_t(Switch::ShelfMiddle));
    auto pickup = tick(&s, box);
    auto drop = tick(&s, box);
    CHECK(pickup.flags[size_t(Cue::Carton)] && drop.flags[size_t(Cue::Carton)]);
    CHECK(drop.sources[size_t(Cue::Carton)] == shelf(1));
    CHECK(drop.strength[size_t(Cue::Carton)] > pickup.strength[size_t(Cue::Carton)]);
    s.ground.feet = {4.48,0,-1.85};
    Controls battery{};
    battery.clicks.set(size_t(Switch::RackRight));
    auto cell = tick(&s, battery);
    CHECK(cell.flags[size_t(Cue::Cell)] && cell.sources[size_t(Cue::Cell)] == rack(1));
    for (bool metal : {true,false}) {
        s.ground.feet = {stairX,0,metal ? bridgeThreshold-.8 : 0.};
        s.player.stride = 0;
        int steps = 0;
        for (int i=0; i<76; ++i)
            steps += tick(&s, {vec_scale(forward, -1)}).flags[size_t(metal ? Cue::MetalStep : Cue::ConcreteStep)];
        CHECK(steps == (metal ? 1 : 2));
    }
}

// Count separate impulses in the mixed signal, ignoring the quiet reverb tail.
static int bursts(std::span<const Stereo> audio) {
    int count = 0, quiet = sampleRate;
    for (auto frame : audio) {
        if (std::abs(frame.left) < .025f) {
            ++quiet;
            continue;
        }
        if (quiet > sampleRate/50) ++count;
        quiet = 0;
    }
    return count;
}

static void instruments() {
    Samples clips{};
    warehouseSamples(&clips);
    Mixer mixer{};
    std::vector<Stereo> audio(sampleRate);
    auto idle = listen(receiving());
    CHECK(idle.cautions.none() && !idle.proximityPeriod);
    auto brake = listen(update(receiving(),{forward}));
    CHECK(brake.cautions.count()==1);
    auto throttle = listen(update(dispatch(),{up}));
    CHECK(throttle.cautions.count()==1 && throttle.cautions != brake.cautions);
    CHECK(listen(update(dispatch(),{forward})).cautions==throttle.cautions);
    CHECK(listen(update(dispatch(),{right})).cautions.none());
    auto dark = update(dispatch(),{up});
    dark.power.avionics = false;
    CHECK(listen(dark).cautions.none());
    auto service = dispatch();
    service.maintenance.loops[0].cover = coverTicks;
    service.maintenance.loops[1].filter->wear = .8;
    CHECK(listen(service).cautions.count()==2);
    service.maintenance.loops[1].temperature = 121;
    CHECK(listen(service).cautions.count()==1); // HOT replaces FILT.
    State home{};
    home.position.y += 10;
    home.phase = Phase::Flying;
    home.velocity.y = -.2;
    CHECK(listen(home).proximityPeriod>0);
    mix(&mixer,clips,listen(home,View::Chase),{},audio);
    CHECK(bursts(audio)==0);
    mixer = {};
    mix(&mixer,clips,brake,{},audio);
    CHECK(bursts(audio)==4);
    mix(&mixer,clips,brake,{},audio);
    CHECK(bursts(audio)==0);
    mix(&mixer,clips,idle,{},audio);
    mix(&mixer,clips,brake,{},audio);
    CHECK(bursts(audio)==4);

    for (auto site : {Depot::Central,Depot::NorthRidge}) {
        auto s = dispatch();
        s.phase = Phase::Flying;
        s.computer = {};
        Vec normal = padNormal(site);
        s.attitude = terminalFrame(site);
        s.velocity = vec_scale(normal,-.3);
        s.throttle = s.actualThrottle = .9;
        s.position = vec_scale(normal,moon.radius+eyeHeight+21);
        CHECK(!listen(s).proximityPeriod);
        s.position = vec_scale(normal,moon.radius+eyeHeight+16);
        auto high = listen(s);
        s.position = vec_scale(normal,moon.radius+eyeHeight+1);
        auto low = listen(s);
        CHECK(high.proximityPeriod > low.proximityPeriod && low.proximityPeriod > 0);
        CHECK(low.cautions.none());
        s.throttle = s.actualThrottle = 0;
        CHECK(listen(s).cautions.count()==1); // SINK RATE
        s.velocity = normal;
        CHECK(!listen(s).proximityPeriod);
        s.velocity = vec_scale(normal,-.3);
        s.position = vec_add(s.position,vec_scale(right,30));
        CHECK(!listen(s).proximityPeriod);

        s.phase = Phase::Parked;
        s.ground.engines = false;
        s.ground.parking = false;
        s.ground.gear.speed = -.4;
        s.velocity = rotate(s.attitude,{0,0,.4});
        s.position = rotate(s.attitude,{0,moon.radius+eyeHeight,dockStop-tailArm-13});
        CHECK(!listen(s).proximityPeriod);
        s.position = rotate(s.attitude,{0,moon.radius+eyeHeight,dockStop-tailArm-10});
        auto far = listen(s);
        s.position = rotate(s.attitude,{0,moon.radius+eyeHeight,dockStop-tailArm-.5});
        auto near = listen(s);
        CHECK(far.proximityPeriod > near.proximityPeriod && near.proximityPeriod > 0);
        CHECK(!listen(s,View::Chase).volume);
        auto wide = s;
        wide.position = rotate(s.attitude,{6,moon.radius+eyeHeight,dockStop-tailArm-.5});
        CHECK(!listen(wide).proximityPeriod);
        s.ground.gear.speed = 0;
        CHECK(!listen(s).proximityPeriod);
        s.ground.gear.speed = .4;
        CHECK(!listen(s).proximityPeriod);
        s.ground.gear.speed = -.4;
        s.power.avionics = false;
        CHECK(!listen(s).proximityPeriod);

        mixer = {};
        mix(&mixer,clips,far,{},audio);
        CHECK(bursts(audio)==2);
        mixer = {};
        // SDL pulls many small buffers per second. The ping clock spans them.
        for (size_t i=0; i<audio.size(); i+=400)
            mix(&mixer,clips,near,{},std::span(audio).subspan(i,400));
        CHECK(bursts(audio)==7);
    }
}

static void playback() {
    Samples samples{};
    Mixer mixer{};
    std::array<Stereo, 1600> output{};
    auto cab = listen(dispatch());
    mix(&mixer, samples, cab, {}, output);
    auto silent = [](Stereo x) { return x.left == 0 && x.right == 0; };
    CHECK(std::all_of(output.begin(), output.end(), silent));
    // Two frames force fractional interpolation across the loop seam.
    samples[size_t(Sound::Cabin)] = {{.1f, -.1f}, {.2f, -.2f}};
    mix(&mixer, samples, cab, {}, output);
    CHECK(output[1599].left > 0 && output[1599].right < 0);
    samples[size_t(Sound::Lock)] = std::vector<Stereo>(4000, {.4f, .4f});
    mix(&mixer, samples, cab, Cues{.flags = 1u << size_t(Cue::Lock)}, output);
    CHECK(output[0].right > 0);
    mix(&mixer, samples, listen(dispatch(), View::Chase), {}, output);
    CHECK(std::all_of(output.begin() + 1100, output.end(), silent));
    mix(&mixer, samples, cab, Cues{.flags = 1u << size_t(Cue::Reset)}, output);
    CHECK(output[1599].right < 0);
}

static void thrustButtons() {
    auto idle = dispatch();
    Controls lift{.heldButton = Switch::Lift};
    auto held = update(idle, lift);
    auto press = soundCues(idle, held, lift);
    CHECK(press.flags[size_t(Cue::ButtonDown)]);
    CHECK(length(vec_sub(vec_sub(press.sources[size_t(Cue::ButtonDown)], pilotEye), prepare(held).grips[2].centre)) < 1e-8);
    CHECK(!soundCues(held, update(held, lift), lift).flags[size_t(Cue::ButtonDown)]);
    auto full = update(idle,{.wheel=20});
    auto raised = soundCues(full,update(full,lift),lift);
    auto travel = vec_sub(raised.sources[size_t(Cue::ButtonDown)], press.sources[size_t(Cue::ButtonDown)]);
    CHECK(length(vec_sub(travel, vec_scale(forward, throttleTravel)))<1e-8);
    auto firing = update(idle,{.thrustAxes=forward,.mouseX=130});
    auto trigger = soundCues(idle,firing,{forward});
    CHECK(length(vec_sub(vec_sub(trigger.sources[size_t(Cue::ButtonDown)], pilotEye), prepare(firing).grips[1].centre))<1e-8);
    CHECK(soundCues(held, update(held, {}), {}).flags[size_t(Cue::ButtonUp)]);
}

int main() {
    instruments();
    thrustButtons();
    starter();
    ringback();
    compressor();
    perspective();
    mechanisms();
    panelClicks();
    lockSounds();
    acoustics();
    warehouse();
    playback();
}
