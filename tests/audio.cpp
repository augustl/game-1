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
    CHECK(tick({forward})[size_t(Cue::Ignite)]);
    CHECK(!tick({forward})[size_t(Cue::Ignite)]);
    tick({.toggleReverser = true});
    CHECK(s.reverser.ticksLeft == reverserTravel);
    CHECK(listen(s).loops[size_t(Sound::Servo)].gain == 0);
    for (int i = 0; i < 120 && s.output.main; ++i) tick({});
    CHECK(e.sounds[size_t(Cue::Release)] && e.sounds[size_t(Cue::Hydraulic)]);
    CHECK(listen(s).loops[size_t(Sound::Servo)].gain > 0);
    for (int i = 1; i < reverserTravel; ++i) tick({});
    CHECK(listen(s).loops[size_t(Sound::Servo)].gain == 0);
    Cues cues;
    readSnapshot(e, &cues);
    CHECK(cues[size_t(Cue::Ignite)] && cues[size_t(Cue::Lock)]);
    readSnapshot(e, &cues);
    CHECK(cues.none());
    tick({forward});
    CHECK(s.output.main < 0 && listen(s).loops[size_t(Sound::Drive)].gain > 0);
    tick({.reset = true});
    CHECK(e.sounds.count() == 1 && e.sounds[size_t(Cue::Reset)]);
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
    mix(mixer, samples, cab, Cues{}.set(size_t(Cue::Lock)), output);
    CHECK(output[0].right > 0);
    mix(mixer, samples, listen(dispatch(), View::Chase), {}, output);
    CHECK(std::all_of(output + 1100, std::end(output), silent));
    mix(mixer, samples, cab, Cues{}.set(size_t(Cue::Reset)), output);
    CHECK(output[1599].right < 0);
}

int main() {
    compressor();
    perspective();
    mechanisms();
    playback();
}
