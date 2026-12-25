#include "audio.hpp"
#include <algorithm>

// The dashboard is tilted with the resting gaze. The overhead and the
// chair are already in ship axes. Keep the source fixed as the head turns.
static Vec switchPosition(Switch sw, const State &s) {
    if (sw < Switch::Glovebox)
        return pilotEye + cockpitRest.apply(firstButton - up * (int(sw) * buttonStep));
    if (sw == Switch::Glovebox) return pilotEye + cockpitRest.apply(gloveButton);
    if (sw <= Switch::Warmer) {
        auto key = sw == Switch::Cooler ? cooler : sw == Switch::Warmer ? warmer :
                   rocker(int(sw) - int(Switch::Cabin));
        Vec point = stripCentre + Vec{key.x + key.w*.5 - strip.w*.5,strip.h*.5 - key.y - key.h*.5,0} * stripScale;
        return pilotEye + cockpitRest.apply(point);
    }
    if (sw <= Switch::Gimbal) {
        Vec key = selectorCentre + selectorUp * ((int(Switch::Rcs)-int(sw))*selectorPitch);
        return pilotEye + seatPivot + turn(up*chairAngle(s)).apply(key-seatPivot);
    }
    if (sw <= Switch::Engines) {
        int key = int(sw) - int(Switch::Parking) + 1;
        return pilotEye + overheadCentre + right*((overheadX(key)-480)*overheadScale) + unit({0,-1,1})*.030;
    }
    int lens = int(sw) - int(Switch::HoldCamera);
    return inBay(s) ? aisleKey(lens) : pilotEye + freightKey(lens);
}

constexpr Vec shutterMotor{0,3.54,hatch}, stairMotor{stairX,deck,hatch};

Cues soundCues(const State &a, const State &b, const Controls &c) {
    Cues cues;
    auto &events = cues.flags;
    auto at = [&](Cue cue, Vec source) {
        events.set(size_t(cue));
        cues.sources[size_t(cue)] = source;
    };
    if (c.restart || c.reset || (a.phase == Phase::Crashed && b.phase != Phase::Crashed)) {
        events.set(size_t(Cue::Reset));
        return cues;
    }
    if (a.phase == Phase::Crashed) return cues;
    if (b.phase == Phase::Crashed) {
        events.set(size_t(Cue::Impact));
        return cues;
    }
    if (a.phase == Phase::Flying && b.phase == Phase::Parked) events.set(size_t(Cue::Touchdown));
    for (int i = 0; i <= dockButton; ++i) {
        int left = b.ground.rearButtons[i];
        if (!left) continue;
        Vec key = i == dockButton ? aisleKey(3) : serviceButton(i % 4, i >= 4);
        if (left == buttonCycle) at(Cue::ButtonDown, key);
        // Leave three ticks for the recording's lead-in before the spring tops out.
        if (left == 3 && a.ground.rearButtons[i] == 4) at(Cue::ButtonUp, key);
    }
    auto stops = [](Actuator old, Actuator now) {
        return old.travel != now.travel && (now.travel == 0 || now.travel == doorTime);
    };
    if (stops(a.ground.shutter,b.ground.shutter)) at(Cue::HatchStop, shutterMotor);
    if (stops(a.ground.airstair,b.ground.airstair)) at(Cue::StairStop, stairMotor);
    auto bolt = [&](Actuator old, Actuator now, Vec spindle) {
        if (old.locking != now.locking) at(Cue::Switch, spindle);
        if (old.bolts != now.bolts && (now.bolts == 0 || now.bolts == lockTicks))
            at(Cue::Bolt, spindle);
    };
    bolt(a.ground.shutter,b.ground.shutter,hatchSpindle);
    bolt(a.ground.airstair,b.ground.airstair,stairSpindle);
    if (a.ground.secured != b.ground.secured) at(Cue::Switch,palletGrip(b.ground.secured));
    if (!b.phone.held && !a.pilot.unconsciousTicks && !a.wash.active) {
        for (int i = 0; i <= int(Switch::DockCamera); ++i)
            if (c.clicks[i] || (Switch(i) == Switch::WipeMode && c.wiperSteps))
                at(Cue::Switch, switchPosition(Switch(i),a));
    }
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
    return cues;
}

void collect(Cues &pending, Cues incoming) {
    if (incoming.flags[size_t(Cue::Reset)]) pending = {};
    for (size_t i = 0; i < incoming.sources.size(); ++i)
        if (incoming.flags[i]) pending.sources[i] = incoming.sources[i];
    pending.flags |= incoming.flags;
}

AudioScene prepareAudio(const State &s, const Scene &scene) {
    if (s.wash.active) return {};
    const bool warehouse = driving(s) || (inBay(s) && s.ground.feet.z > hatch);
    if (warehouse && (!scene.dock.approach.contact || !scene.dock.door)) return {};
    const bool cab = scene.camera == View::Cab || warehouse;
    const float height = float(std::max(0., altitude(s.position, s.body)));
    // Use the sky's 5.3 km scale height. Let the low end carry further than the hiss.
    const float air = s.body == practice ? std::exp(-height / 5300.f) : 0;
    const float outside = air < .001f ? 0 : std::sqrt(air);
    AudioScene result;
    result.volume = cab ? 1 : outside;
    result.room = warehouse ? Room::Warehouse : cab ? Room::Cabin : Room::Outside;
    if (inBay(s)) {
        result.ear = scene.berthEye;
        result.earRight = scene.viewRight;
        result.gaze = scene.viewForward;
    } else {
        auto q = scene.cabinToView;
        Rotation gaze = cockpitRest * Rotation{q.w,q.v * -1};
        result.ear = pilotEye + cockpitRest.apply(scene.cabinEye);
        result.earRight = gaze.apply(right);
        result.gaze = gaze.apply(forward);
    }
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
    // Sound reaches the loading lane through both openings. A closed
    // door still conducts a muffled hum through the connected structure.
    const auto &g = s.ground;
    auto side = [&](Vec delta) {
        return .74f * float(dot(delta,result.earRight) / std::max(.3,length(delta)));
    };
    if (warehouse) {
        float cargo = float(g.shutter.travel)/doorTime;
        float stair = float(g.airstair.travel)/doorTime;
        float aperture = std::min(1.f,cargo + .55f*stair);
        Vec delta = Vec{stairX * stair / (1 + cargo*2),deck+1.,hatch} - result.ear;
        float range = float(length(delta));
        float gain = float(scene.dock.door) * (.16f + .84f*aperture) / (1 + .24f*range);
        for (auto &loop : layer) {
            loop.gain *= gain;
            loop.cutoff = std::min(loop.cutoff,(480.f + 8700*aperture)/(1 + .09f*range));
            loop.pan = side(delta);
        }
    }
    auto motor = [&](size_t channel, Actuator door, Vec at, float speed) {
        if (!cab || door.travel == 0 || door.travel == doorTime) return;
        Vec delta = at - result.ear;
        float level = .31f / (1 + .36f*float(length(delta)));
        layer[channel] = {level, speed, 4900, side(delta)};
    };
    motor(hatchLoop,g.shutter,shutterMotor,1.12f);
    motor(stairLoop,g.airstair,stairMotor,.69f);
    return result;
}

static void trigger(Mixer &m, const Cues &events, bool local) {
    const auto &cues = events.flags;
    auto play = [&](Sound sound, float gain, float rate, double delay = 0) {
        m.effects[m.next++ % m.effects.size()] = {sound, -delay * sampleRate, gain, rate};
    };
    auto point = [&](Cue cue, Sound sound, float gain, float rate) {
        if (local && cues[size_t(cue)])
            m.effects[m.next++ % m.effects.size()] = {sound, 0, gain, rate, events.sources[size_t(cue)]};
    };
    point(Cue::Switch, Sound::Switch, .41f, .87f);
    point(Cue::ButtonDown, Sound::Switch, .55f, .76f);
    point(Cue::ButtonUp, Sound::Switch, .26f, 1.24f);
    point(Cue::Bolt, Sound::Lock, .52f, .77f);
    point(Cue::HatchStop, Sound::Lock, .36f, 1.17f);
    point(Cue::StairStop, Sound::Lock, .31f, .89f);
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
    if (cues.flags[size_t(Cue::Reset)]) m = {};
    const bool local = scene.room != Room::Outside;
    if (scene.volume > 0) trigger(m, cues, local);
    std::fill(output.begin(), output.end(), Stereo{});
    for (size_t i = 0; i < loopCount; ++i) {
        const auto &clip = samples[i >= hatchLoop ? size_t(Sound::Servo) : i];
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
            v.pan += .002f * (target.pan - v.pan);
            frame.left += v.gain * (1 - v.pan) * v.low.left;
            frame.right += v.gain * (1 + v.pan) * v.low.right;
        }
    }
    for (auto &e : m.effects) {
        if (!e.gain) continue;
        const auto &clip = samples[size_t(e.sound)];
        float gain = e.gain, pan = 0, filter = 1;
        if (e.source) {
            Vec delta = *e.source - scene.ear;
            float range = float(std::max(.1,length(delta)));
            pan = .78f * float(dot(delta,scene.earRight)) / range;
            float behind = std::max(0.f, -float(dot(delta,scene.gaze)) / range);
            gain *= local ? 1.42f / (1 + .62f*range) : 0;
            filter = .92f / (1 + .11f*range + 2.3f*behind);
        }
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
            if (e.source) {
                e.low += filter * (.5f * (x.left + x.right) - e.low);
                x = {e.low * (1-pan), e.low * (1+pan)};
            }
            frame.left += gain * x.left;
            frame.right += gain * x.right;
        }
    }
    // Approximate the different paths to the walls and ceiling. Reflections
    // arrive after 5–14 ms inside the ship and 32–84 ms in the warehouse.
    const bool hall = scene.room == Room::Warehouse;
    const float wet = hall ? .23f : local ? .10f : 0;
    for (auto &frame : output) {
        auto tap = [&](size_t delay) {
            return m.reflections[(m.write + m.reflections.size() - delay) % m.reflections.size()];
        };
        float left = tap(hall ? 1559 : 239) + .66f*tap(hall ? 3581 : 563);
        float right = tap(hall ? 2047 : 313) + .66f*tap(hall ? 4021 : 661);
        float reflected = (hall ? .18f : .09f) * (left + right);
        m.damped += .32f * (.5f*(frame.left+frame.right) + reflected - m.damped);
        if (!local || std::abs(m.damped) < 1e-12f) m.damped = 0;
        m.reflections[m.write] = m.damped;
        m.write = (m.write+1) % m.reflections.size();
        frame.left += wet * left;
        frame.right += wet * right;
        // Short, bounded fade to digital silence for pause and vacuum.
        m.volume += std::clamp(scene.volume - m.volume, -.001f, .001f);
        frame.left = std::tanh(frame.left * m.volume);
        frame.right = std::tanh(frame.right * m.volume);
    }
}
