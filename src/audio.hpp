#pragma once
#include "prepare.hpp"
#include <span>
#include <vector>

// The simulation keeps short cues until the display collects them. Multiple
// identical cues in a stalled frame sound once when the display catches up.
enum class Cue { Reset, Switch, Ignite, Lift, Release, Hydraulic, Lock, Touchdown, Impact, Count };
using Cues = std::bitset<size_t(Cue::Count)>;
Cues soundCues(const State &before, const State &after, const Controls &input);
void collect(Cues &pending, Cues incoming);

enum class Sound { Cabin, Pump, Drive, Lift, Turbine, Exhaust, Wind, Rain, Servo, Compressor,
                   Ignition, Switch, Vent, Lock, Count };
constexpr size_t loopCount = size_t(Sound::Ignition);
constexpr int sampleRate = 48000;
struct Layer {
    float gain{}, rate{1}, cutoff{16000};
};
struct AudioScene {
    std::array<Layer, loopCount> loops{};
    float volume{};
    bool inside{};
};
AudioScene prepareAudio(const State &s, const Scene &scene);

struct Stereo {
    float left{}, right{};
};
using Samples = std::array<std::vector<Stereo>, size_t(Sound::Count)>;

struct Voice {
    double position{};
    float gain{}, rate{1}, filter{1};
    Stereo low{};
};
struct Effect {
    Sound sound{};
    double position{};
    float gain{}, rate{};
};
struct Mixer {
    std::array<Voice, loopCount> loops{};
    std::array<Effect, 16> effects{};
    size_t next{};
    float volume{};
};
void mix(Mixer &m, const Samples &samples, const AudioScene &scene, Cues cues, std::span<Stereo> output);
