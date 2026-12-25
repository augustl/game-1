#include "simulation.hpp"
#include <algorithm>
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

static void mechanisms() {
    State s{.throttle = 1, .actualThrottle = 1};
    Exchange e;
    auto tick = [&](Controls c) {
        auto next = update(s, c);
        auto events = soundCues(s, next, c);
        collect(e.sounds, events);
        s = next;
        return events;
    };
    CHECK(tick({forward}).flags[size_t(Cue::Ignite)]);
    CHECK(!tick({forward}).flags[size_t(Cue::Ignite)]);
    tick({.toggleReverser = true});
    CHECK(s.reverser.ticksLeft == reverserTravel);
    CHECK(listen(s).loops[size_t(Sound::Servo)].gain == 0);
    for (int i = 0; i < 120 && s.output.main; ++i) tick({});
    CHECK(e.sounds.flags[size_t(Cue::Release)] && e.sounds.flags[size_t(Cue::Hydraulic)]);
    CHECK(listen(s).loops[size_t(Sound::Servo)].gain > 0);
    for (int i = 1; i < reverserTravel; ++i) tick({});
    CHECK(listen(s).loops[size_t(Sound::Servo)].gain == 0);
    Cues cues;
    readSnapshot(e, &cues);
    CHECK(cues.flags[size_t(Cue::Ignite)] && cues.flags[size_t(Cue::Lock)]);
    readSnapshot(e, &cues);
    CHECK(cues.flags.none());
    tick({forward});
    CHECK(s.output.main < 0 && listen(s).loops[size_t(Sound::Drive)].gain > 0);
    tick({.reset = true});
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
        Mixer mixer;
        Samples clips;
        clips[size_t(Sound::Switch)] = std::vector<Stereo>(64, {.5f,.5f});
        Stereo out[32];
        mix(mixer, clips, listener, down, out);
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
                Controls c;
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
    s.ground.bridges[Central] = {};
    CHECK(hum(listen(s)).gain == 0);

    // The switch stays put while the listener looks across the dashboard.
    Samples clips;
    clips[size_t(Sound::Switch)] = std::vector<Stereo>(128, {.5f,.5f});
    auto cab = dispatch();
    auto click = [](const State &s, Switch key) {
        Controls c;
        c.clicks.set(size_t(key));
        return soundCues(s,update(s,c),c);
    };
    auto left = click(cab,Switch::Head);
    auto right = click(cab,Switch::Glovebox);
    auto hear = [&](AudioScene scene, Cues cue) {
        Mixer mixer;
        mixer.volume = 1;
        Stereo out[64];
        mix(mixer,clips,scene,cue,out);
        return out[63];
    };
    auto a = hear(listen(cab),left), b = hear(listen(cab),right);
    CHECK(a.left > a.right && b.left < b.right);
    cab.cabLook.x = -1.45;
    auto turned = hear(listen(cab),left);
    CHECK(turned.left < turned.right);
    auto key = click(opening(),Switch::CloseHatch);
    CHECK(key.flags.none()); // Still seated on the forklift.
    s.ground.bridges[Central] = {bridgeOpen,true};
    key = click(s,Switch::CloseHatch);
    auto close = hear(near,key), distant = hear(far,key);
    CHECK(close.left + close.right > distant.left + distant.right);
    Mixer mixer;
    std::vector<Stereo> out(sampleRate);
    mix(mixer,clips,near,key,out);
    CHECK(out[800].left == 0 && out[1600].left > 0 && out[1600].right == 0);
    CHECK(out[2100].right > 0);
    auto peak = [&](int tenth) {
        float value = 0;
        for (int i = tenth*sampleRate/10; i < (tenth+1)*sampleRate/10; ++i)
            value = std::max(value,std::abs(out[i].left));
        return value;
    };
    CHECK(peak(1) > peak(4) && peak(4) > peak(9));
    CHECK(peak(9) < .001f * peak(0));
}

static void playback() {
    Samples samples;
    Mixer mixer;
    Stereo output[1600];
    auto cab = listen(dispatch());
    mix(mixer, samples, cab, {}, output);
    auto silent = [](Stereo x) { return x.left == 0 && x.right == 0; };
    CHECK(std::all_of(std::begin(output), std::end(output), silent));
    // Two frames force fractional interpolation across the loop seam.
    samples[size_t(Sound::Cabin)] = {{.1f, -.1f}, {.2f, -.2f}};
    mix(mixer, samples, cab, {}, output);
    CHECK(output[1599].left > 0 && output[1599].right < 0);
    samples[size_t(Sound::Lock)] = std::vector<Stereo>(4000, {.4f, .4f});
    mix(mixer, samples, cab, Cues{.flags = 1u << size_t(Cue::Lock)}, output);
    CHECK(output[0].right > 0);
    mix(mixer, samples, listen(dispatch(), View::Chase), {}, output);
    CHECK(std::all_of(output + 1100, std::end(output), silent));
    mix(mixer, samples, cab, Cues{.flags = 1u << size_t(Cue::Reset)}, output);
    CHECK(output[1599].right < 0);
}

int main() {
    compressor();
    perspective();
    mechanisms();
    panelClicks();
    lockSounds();
    acoustics();
    playback();
}
