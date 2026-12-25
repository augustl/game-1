#include "audio.hpp"
#include <algorithm>

Cues soundCues(const State &a, const State &b, const Controls &c) {
    Cues events;
    if (c.restart || c.reset || (a.phase == Phase::Crashed && b.phase != Phase::Crashed))
        return events.set(size_t(Cue::Reset));
    if (a.phase == Phase::Crashed) return events;
    if (b.phase == Phase::Crashed) return events.set(size_t(Cue::Impact));
    if (a.phase == Phase::Flying && b.phase == Phase::Parked) events.set(size_t(Cue::Touchdown));
    if (c.clicks.any() && !b.phone.held && !a.pilot.unconsciousTicks) events.set(size_t(Cue::Switch));
    if (!a.output.main && b.output.main) events.set(size_t(Cue::Ignite));
    if (!a.output.lift && b.output.lift) events.set(size_t(Cue::Lift));
    if ((a.output.main && !b.output.main) || (a.output.lift && !b.output.lift))
        events.set(size_t(Cue::Release));
    const int gear = b.cockpit.retractionTicks;
    if (a.cockpit.gearUp != b.cockpit.gearUp ||
        (b.reverser.ticksLeft == reverserTravel - 1 && a.reverser.ticksLeft != b.reverser.ticksLeft))
        events.set(size_t(Cue::Hydraulic));
    if ((a.reverser.ticksLeft && !b.reverser.ticksLeft) ||
        (a.cockpit.retractionTicks != gear && (gear == 0 || gear == gearTravel)))
        events.set(size_t(Cue::Lock));
    return events;
}

void collect(Cues &pending, Cues incoming) {
    if (incoming[size_t(Cue::Reset)]) pending.reset();
    pending |= incoming;
}

AudioScene prepareAudio(const State &s, const Scene &scene) {
    if (s.wash.active || driving(s) || (inBay(s) && s.ground.feet.z > hatch)) return {};
    const bool cab = scene.camera == View::Cab;
    const float height = float(std::max(0., altitude(s.position, s.body)));
    // Use the sky's 5.3 km scale height. Let the low end carry further than the hiss.
    const float air = s.body == practice ? std::exp(-height / 5300.f) : 0;
    const float outside = air < .001f ? 0 : std::sqrt(air);
    AudioScene result;
    result.inside = cab;
    result.volume = cab ? 1 : outside;
    auto &layer = result.loops;
    if (s.phase == Phase::Crashed) return result;

    const float drive = std::sqrt(std::abs(float(s.output.main)));
    const float lift = std::sqrt(float(s.output.lift));
    const float jet = float(std::min(1., scene.hud.engines.jetLevel + length(s.output.steering)));
    const float power = std::max(drive, lift * .8f);
    const float load = std::min(1.f, float(scene.busAmps) / 100);
    const float wind = std::min(1.f, float(length(s.velocity)) / 180);
    const bool reverse = s.output.main < 0;
    if (cab) {
        layer[size_t(Sound::Cabin)] = {.125f, .94f};
        layer[size_t(Sound::Pump)] = {scene.onBattery ? 0 : .068f + .07f * load + .04f * power,
                                     .79f + .15f * load + .11f * power};
    }
    // The feed compressor spins up with ACT before ignition. Loading either
    // engine raises its pitch again. Only the cabin carries the unloaded whirr.
    const float throttle = scene.onBattery ? 0 : float(s.actualThrottle);
    const float thrust = std::max(drive, lift);
    layer[size_t(Sound::Compressor)] = {cab ? .067f * std::sqrt(throttle) + .105f * thrust : .15f * thrust,
                                        .49f + .51f * throttle + .37f * thrust, cab ? 1800.f : 3700.f};
    layer[size_t(Sound::Drive)] = {(cab ? .56f : .42f) * drive,
                                   (reverse ? .69f : .83f) + .32f * drive, cab ? 840.f : 3600.f};
    layer[size_t(Sound::Lift)] = {(cab ? .39f : .36f) * lift, .78f + .64f * lift};
    layer[size_t(Sound::Turbine)] = {(cab ? .115f : .19f) * power,
                                     .46f + .72f * drive + .28f * lift, cab ? 950.f : 4300.f};
    const float roar = drive + .72f * lift + .25f * jet;
    layer[size_t(Sound::Exhaust)] = {cab ? .12f * outside * roar : .68f * roar,
                                     .72f + .36f * power, cab ? 540.f : 420.f + 14500 * outside};
    layer[size_t(Sound::Wind)] = {cab ? .16f * outside * wind + .13f * jet : .48f * wind,
                                  .85f + .48f * wind, cab ? 850.f : 6400.f};
    layer[size_t(Sound::Rain)] = {float(scene.rain) * (cab ? .15f : .09f)};
    const bool reversing = s.reverser.ticksLeft && !s.output.main;
    const bool gear = scene.gear == Gear::Raising || scene.gear == Gear::Lowering;
    if (reversing || gear)
        layer[size_t(Sound::Servo)] = {.21f, reversing ? .93f : .62f, cab ? 1600.f : 8200.f};
    else if (cab && s.cockpit.wipeTicks)
        layer[size_t(Sound::Servo)] = {.052f, .48f + .18f * float(scene.blade), 730};
    return result;
}

static void trigger(Mixer &m, Cues cues, bool inside) {
    auto play = [&](Sound sound, float gain, float rate, double delay = 0) {
        m.effects[m.next++ % m.effects.size()] = {sound, -delay * sampleRate, gain, rate};
    };
    if (inside && cues[size_t(Cue::Switch)]) play(Sound::Switch, .35f, .87f);
    if (cues[size_t(Cue::Ignite)]) play(Sound::Ignition, .32f, .91f);
    if (cues[size_t(Cue::Lift)]) play(Sound::Ignition, .19f, 1.33f);
    if (cues[size_t(Cue::Release)]) play(Sound::Vent, .105f, .58f);
    if (cues[size_t(Cue::Hydraulic)]) play(Sound::Vent, .16f, .84f);
    if (cues[size_t(Cue::Lock)]) {
        play(Sound::Lock, .44f, .95f);
        play(Sound::Vent, .12f, .72f, .37);
    }
    if (cues[size_t(Cue::Touchdown)]) play(Sound::Lock, .48f, .66f);
    if (cues[size_t(Cue::Impact)]) {
        play(Sound::Lock, .89f, .53f);
        play(Sound::Ignition, .65f, .61f, .09);
    }
}

static Stereo sample(const std::vector<Stereo> &clip, double position) {
    const size_t i = size_t(position);
    const float t = float(position - i);
    const auto a = clip[i], b = clip[i + 1 == clip.size() ? 0 : i + 1];
    return {a.left + t * (b.left - a.left), a.right + t * (b.right - a.right)};
}

void mix(Mixer &m, const Samples &samples, const AudioScene &scene, Cues cues, std::span<Stereo> output) {
    if (cues[size_t(Cue::Reset)]) m = {};
    if (scene.volume > 0) trigger(m, cues, scene.inside);
    std::fill(output.begin(), output.end(), Stereo{});
    for (size_t i = 0; i < loopCount; ++i) {
        const auto &clip = samples[i];
        auto &v = m.loops[i];
        auto target = scene.loops[i];
        if (clip.empty()) continue;
        // Fractional playback keeps the rotor in phase as its speed changes.
        // Let its bearings coast long after combustion stops.
        const bool compressor = i == size_t(Sound::Compressor);
        const bool rotor = compressor || i == size_t(Sound::Turbine);
        float glide = 1.f / (sampleRate * (rotor ? .22f : .04f));
        if (compressor) glide = 1.f / (sampleRate * (target.rate > v.rate ? .12f : .36f));
        float fade = rotor && target.gain < v.gain ? 1.f / (sampleRate * .42f) : .0018f;
        float filter = 1 - std::exp(-2 * float(std::numbers::pi) * target.cutoff / sampleRate);
        for (auto &frame : output) {
            v.rate += glide * (target.rate - v.rate);
            v.gain += fade * (target.gain - v.gain);
            v.filter += .002f * (filter - v.filter);
            auto x = sample(clip, v.position);
            v.position += v.rate;
            if (v.position >= clip.size()) v.position -= clip.size();
            v.low.left += v.filter * (x.left - v.low.left);
            v.low.right += v.filter * (x.right - v.low.right);
            frame.left += v.gain * v.low.left;
            frame.right += v.gain * v.low.right;
        }
    }
    for (auto &e : m.effects) {
        if (!e.gain) continue;
        const auto &clip = samples[size_t(e.sound)];
        for (auto &frame : output) {
            if (e.position < 0) {
                ++e.position;
                continue;
            }
            if (e.position >= clip.size()) {
                e = {};
                break;
            }
            auto x = sample(clip, e.position);
            e.position += e.rate;
            frame.left += e.gain * x.left;
            frame.right += e.gain * x.right;
        }
    }
    for (auto &frame : output) {
        // Short, bounded fade to digital silence for pause and vacuum.
        m.volume += std::clamp(scene.volume - m.volume, -.001f, .001f);
        frame.left = std::tanh(frame.left * m.volume);
        frame.right = std::tanh(frame.right * m.volume);
    }
}
