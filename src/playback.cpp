#include "playback.hpp"
#include <algorithm>
#include <utility>
#include <string>

Playback::~Playback() {
    if (stream) SDL_DestroyAudioStream(stream);
}

#ifdef AUDIO_DIR
static bool load(Samples &samples) {
    constexpr const char *names[] = {"cabin", "pump", "drive", "lift", "turbine", "exhaust",
                                     "wind", "rain", "servo", "apu", "ignition", "switch", "vent", "lock"};
    static_assert(std::size(names) == size_t(Sound::Count));
    bool loaded = false;
    for (size_t i = 0; i < samples.size(); ++i) {
        SDL_AudioSpec spec{};
        Uint8 *data{};
        Uint32 bytes{};
        std::string path = AUDIO_DIR + std::string(names[i]) + ".wav";
        if (!SDL_LoadWAV(path.c_str(), &spec, &data, &bytes)) {
            SDL_Log("Skipping %s: %s", path.c_str(), SDL_GetError());
            continue;
        }
        if (spec.format == SDL_AUDIO_S16LE && spec.channels == 2 && spec.freq == sampleRate && bytes >= 8) {
            auto &clip = samples[i];
            clip.resize(bytes / 4);
            const auto *pcm = reinterpret_cast<const Sint16 *>(data);
            for (auto &frame : clip) {
                frame.left = Sint16(SDL_Swap16LE(*pcm++)) / 32768.f;
                frame.right = Sint16(SDL_Swap16LE(*pcm++)) / 32768.f;
            }
            loaded = true;
        } else {
            SDL_Log("Unexpected audio format in %s", path.c_str());
        }
        SDL_free(data);
    }
    return loaded;
}

// SDL holds the stream lock during this callback. Only playback state changes here.
static void SDLCALL supply(void *user, SDL_AudioStream *stream, int bytes, int) {
    auto &audio = *static_cast<Playback *>(user);
    static_assert(sizeof(Stereo) == 2 * sizeof(float));
    constexpr int stride = sizeof(Stereo);
    Stereo frames[512];
    while (bytes > 0) {
        int count = std::min(512, (bytes + stride - 1) / stride);
        mix(audio.mixer, audio.samples, audio.scene, std::exchange(audio.pending, Cues{}),
            std::span(frames, count));
        if (!SDL_PutAudioStreamData(stream, frames, count * stride)) break;
        bytes -= count * stride;
    }
}

void open(Playback &audio) {
    if (!load(audio.samples)) return;
    SDL_AudioSpec spec{SDL_AUDIO_F32, 2, sampleRate};
    if (SDL_InitSubSystem(SDL_INIT_AUDIO))
        audio.stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, supply, &audio);
    if (!audio.stream || !SDL_ResumeAudioStreamDevice(audio.stream))
        SDL_Log("Flight audio disabled: %s", SDL_GetError());
}
#else
void open(Playback &) {}
#endif

void play(Playback &audio, const AudioScene &scene, Cues cues) {
    if (!audio.stream) return;
    SDL_LockAudioStream(audio.stream);
    audio.scene = scene;
    collect(audio.pending, cues);
    SDL_UnlockAudioStream(audio.stream);
}
