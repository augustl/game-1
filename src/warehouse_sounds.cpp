#include "audio.hpp"
#include <algorithm>
#include <cstdint>

struct Synth {
    Samples *samples;
    uint32_t seed{71};
};

static double noise(Synth *synth) {
    synth->seed = synth->seed * 1664525u + 1013904223u;
    return double(synth->seed) / 2147483648. - 1.;
}

static double sinHz(double hz, double t) {
    return std::sin(2 * std::numbers::pi * hz * t);
}

static void loop(Synth *synth, Sound sound, double (*wave)(double, double, double, double)) {
    // Overlap the start and end of the filtered noise. Periodic components
    // make an integer number of turns in the two seconds between splices.
    constexpr int frames = sampleRate * 2, overlap = sampleRate / 8;
    auto &clip = (*synth->samples)[size_t(sound)];
    clip.resize(frames);
    double slow = 0, mid = 0, fast = 0;
    for (int i = 0; i < frames + overlap; ++i) {
        double x = noise(synth);
        slow += .017 * (x - slow);
        mid += .092 * (x - mid);
        fast += .47 * (x - fast);
        float v = float(wave(double(i)/sampleRate, slow, mid-slow, fast-mid));
        auto &frame = clip[i % frames];
        if (i >= frames) v = std::lerp(v, frame.left, float(i-frames)/overlap);
        frame = {v,v};
    }
}

// The training PC has a cheap 8 kHz speaker. Hold each value for six mixer
// samples. A square oscillator and two noise bands share the same DAC.
static void pc(Synth *synth, Sound sound, double duration, double (*wave)(double, double, double)) {
    auto &clip = (*synth->samples)[size_t(sound)];
    clip.resize(size_t(duration*sampleRate));
    double low = 0, fast = 0;
    float x = 0;
    for (size_t i=0; i<clip.size(); ++i) {
        if (i%6==0) {
            double n = noise(synth);
            low += .13*(n-low);
            fast += .63*(n-fast);
            double t = double(i)/sampleRate;
            double value = wave(t,low,fast-low);
            x = float(std::round(127*std::clamp(value,-1.,1.))/127);
        }
        clip[i] = {x,x};
    }
}

static double pulse(double phase) {
    return phase-std::floor(phase)<.38 ? .23 : -.14;
}

// A broad initial strike excites several steel resonances. A second,
// smaller contact is the loose carriage settling back against its guides.
struct Mode { double hz, amplitude, decay; };

static double hit(double age, double filtered, std::initializer_list<Mode> modes) {
    if (age < 0) return 0.;
    double v = filtered * std::exp(-age*88);
    for (auto m : modes) v += m.amplitude*sinHz(m.hz,age)*std::exp(-age*m.decay);
    return std::min(1.,age*2600)*v;
}

static void strike(Synth *synth, Sound sound, double seconds, double attack, double bounce,
                   std::initializer_list<Mode> modes) {
    auto &clip = (*synth->samples)[size_t(sound)];
    clip.resize(size_t(sampleRate*seconds));
    double filtered = 0;
    for (size_t i=0; i<clip.size(); ++i) {
        double t = double(i)/sampleRate;
        filtered += attack * (noise(synth)-filtered);
        double impact = hit(t,filtered,modes) + .38*hit(t-bounce,filtered,modes);
        float x = float(std::tanh(impact) * std::min(1.,(seconds-t)*100));
        clip[i] = {x,x};
    }
}

static void beeps(Samples *samples, Sound sound, double hz, int count, int milliseconds) {
    const int on = milliseconds * sampleRate / 1000;
    const int spacing = on + 55 * sampleRate / 1000;
    auto &clip = (*samples)[size_t(sound)];
    clip.assign((count-1)*spacing+on, Stereo{});
    for (int i=0; i<on; ++i) {
        double t = double(i)/sampleRate;
        double envelope = std::min({1., t/.004, (on-1-i)/(.008*sampleRate)});
        float x = float(envelope*(.36*sinHz(hz,t) + .05*sinHz(2*hz,t)));
        for (int n=0; n<count; ++n) clip[n*spacing+i] = {x,x};
    }
}

// Build the depot sounds once, before SDL starts pulling samples. All machines
// use the same mixer and room reflections as the optional flight recordings.
void warehouseSamples(Samples *samples) {
    Synth synth{samples};
    beeps(samples, Sound::Caution, 1040, 4, 85);
    beeps(samples, Sound::Proximity, 640, 1, 55);
    loop(&synth, Sound::Fans, [](double t, double low, double mid, double) {
        return 1.36*low + .33*mid + .051*sinHz(97,t) + .032*sinHz(146.5,t);
    });
    loop(&synth, Sound::Motor, [](double t, double low, double mid, double) {
        // Gear mesh and electrical harmonics track wheel rotation together.
        double rotor = t + .000025*sinHz(17,t);
        return .12*sinHz(132,rotor) + .082*sinHz(396,rotor) + .054*sinHz(792,rotor)
             + .021*sinHz(858,t) + .016*sinHz(1584,t) + .53*low + .19*mid;
    });
    loop(&synth, Sound::Tyres, [](double t, double low, double mid, double) {
        return (1.85*low + .28*mid) * (1 + .13*sinHz(13,t));
    });
    loop(&synth, Sound::Hoist, [](double t, double low, double mid, double high) {
        double shaft = t + .00032*sinHz(2,t) + .00008*sinHz(7.5,t);
        return .107*sinHz(98,shaft) + .086*sinHz(343,shaft) + .039*sinHz(686,shaft)
             + .025*sinHz(1029,shaft) + .87*low + .42*mid + .09*high;
    });
    loop(&synth, Sound::Valve, [](double t, double low, double mid, double high) {
        return .67*low + .6*mid + .31*high + .028*sinHz(241,t) + .014*sinHz(723,t);
    });
    loop(&synth, Sound::Leak, [](double t, double, double mid, double high) {
        return (.3*mid + 1.25*high)*(1 + .07*sinHz(42,t)) + .038*sinHz(2759,t);
    });
    loop(&synth, Sound::Scrape, [](double t, double low, double mid, double high) {
        double grit = .54 + std::abs(mid) + .16*sinHz(23.5,t);
        return grit*(.78*high + .56*mid + .09*sinHz(1478,t+.0004*sinHz(19,t))) + .66*low;
    });

    loop(&synth, Sound::Ringback, [](double t, double, double, double) {
        return .12*(sinHz(440,t) + sinHz(480,t));
    });

    pc(&synth, Sound::PcMotor, 1, [](double t, double low, double) {
        return pulse(t*86)*.75 + pulse(t*172)*.34 + .27*low;
    });
    pc(&synth, Sound::PcJet, 1, [](double t, double low, double high) {
        return .62*low + .28*high + pulse(t*54)*.44;
    });
    pc(&synth, Sound::PcKey, .08, [](double t, double, double) {
        return pulse(t*(930-3800*t))*std::exp(-36*t);
    });
    pc(&synth, Sound::PcPass, .42, [](double t, double, double) {
        return pulse(t*(340+40*std::floor(t*80)))*std::exp(-5*t);
    });
    pc(&synth, Sound::PcClank, .26, [](double t, double, double high) {
        return high*std::exp(-42*t) + (pulse(t*323)+pulse(t*931))*std::exp(-21*t);
    });
    pc(&synth, Sound::PcCrash, .92, [](double t, double low, double high) {
        return .89*high*std::exp(-11*t)+(1.7*low+pulse(142*t-72*t*t))*std::exp(-4.6*t);
    });

    strike(&synth, Sound::Thump,.38,.21,.042,{{73,.72,29},{116,.51,38},{217,.28,61},{439,.16,79}});
    strike(&synth, Sound::Clank,.82,.9,.028,{{162,.39,19},{379,.29,13},{721,.21,9},{1253,.15,15},{2728,.13,29}});
    strike(&synth, Sound::Rattle,.32,.63,.067,{{268,.29,39},{563,.31,33},{1139,.25,47},{3241,.21,63}});
}
