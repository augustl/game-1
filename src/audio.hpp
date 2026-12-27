#pragma once
#include "prepare.hpp"
#include <span>
#include <vector>

// The simulation keeps short cues until the display collects them. Multiple
// identical cues in a stalled frame sound once when the display catches up.
enum class Cue { Switch, ButtonDown, ButtonUp, HatchStop, StairStop, Bolt,
                 Pickup, SetDown, Deck, MastStop, Bump, Joint, Carton, Cell, ConcreteStep, MetalStep, Rupture,
                 PcKey, PcPass, PcClank, PcCrash, Reset, Ignite, Lift, Release, Hydraulic, Lock, Touchdown, Impact, Count };
struct Cues {
    std::bitset<size_t(Cue::Count)> flags;
    std::array<Vec, size_t(Cue::Reset)> sources{}; // In the same metres as the cargo deck.
    std::array<float, size_t(Cue::Reset)> strength{};
};
Cues soundCues(const State &before, const State &after, const Controls &input);
void collect(Cues *pending, Cues incoming);

enum class Sound { Cabin, Pump, Drive, Lift, Turbine, Exhaust, Wind, Rain, Servo, Compressor,
                   Fans, Motor, Tyres, Hoist, Valve, Scrape, Leak, Ringback, PcMotor, PcJet,
                   Ignition, Switch, Vent, Lock, Clank, Thump, Rattle, PcKey, PcPass, PcClank, PcCrash,
                   Caution, Proximity, Count };
// Each door has its own playhead on the servo recording.
constexpr size_t hatchLoop = size_t(Sound::Ignition), stairLoop = hatchLoop+1, loopCount = stairLoop+1;
constexpr int sampleRate = 48000;
struct Layer {
    float gain{}, rate{1}, cutoff{16000}, pan{};
};
enum class Room { Outside, Cabin, Warehouse };
// One bit per amber fault lamp. A new fault can sound while another stays lit.
using Cautions = std::bitset<7>;
struct AudioScene {
    std::array<Layer, loopCount> loops{};
    float volume{};
    Vec ear{}, earRight{right}, gaze{forward};
    Room room{};
    Cautions cautions{};
    int proximityPeriod{}; // Sample frames between pings, zero outside sensor range.
};
AudioScene prepareAudio(const State &s, const Scene &scene);

struct Stereo {
    float left{}, right{};
};
using Samples = std::array<std::vector<Stereo>, size_t(Sound::Count)>;

void warehouseSamples(Samples *samples);

struct Voice {
    double position{};
    float gain{}, rate{1}, filter{1}, pan{};
    Stereo low{};
};
struct Effect {
    Sound sound{};
    double position{};
    float gain{}, rate{};
    std::optional<Vec> source{};
    float low{};
};
struct Mixer {
    std::array<Voice, loopCount> loops{};
    std::array<Effect, 16> effects{};
    size_t next{};
    float volume{};
    std::array<float,4096> reflections{};
    size_t write{};
    float damped{};
    Cautions cautions{};
    int sincePing{};
};
void mix(Mixer *m, const Samples &samples, const AudioScene &scene, Cues cues, std::span<Stereo> output);
