#include "playback.hpp"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif
#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <utility>

Playback::~Playback() {
    if (stream) SDL_DestroyAudioStream(stream);
}

#ifdef __EMSCRIPTEN__
// Decode at the mixer's rate, independent of the output device. Each clip
// downloads separately so a new build can reuse unchanged sounds.
EM_JS(int, downloadAudio, (int rate), {
    if (!Module.audioFiles.length || !window.OfflineAudioContext) return 1;
    if (!Module.clips) {
        Module.clips = new Map();
        Module.remaining = Module.audioFiles.length;
        let decoder;
        try {
            decoder = new OfflineAudioContext(2, 1, rate);
        } catch (error) {
            console.warn('Audio unavailable', error);
            return 1;
        }
        for (const [name, url] of Module.audioFiles) {
            fetch(url, {signal: AbortSignal.timeout?.(30000)})
                .then(response => {
                    if (!response.ok) throw Error(response.status);
                    return response.arrayBuffer();
                })
                .then(bytes => decoder.decodeAudioData(bytes))
                .then(buffer => Module.clips.set(name, buffer))
                .catch(error => console.warn('Skipping ' + name, error))
                .finally(() => --Module.remaining);
        }
    }
    return Module.remaining === 0;
});

bool audioReady() {
    return downloadAudio(sampleRate);
}

EM_JS(int, readClip, (const char *key, Stereo *out), {
    const name = UTF8ToString(key);
    const buffer = Module.clips?.get(name);
    if (!buffer) return 0;
    if (!out) return buffer.length;
    const left = buffer.getChannelData(0);
    const right = buffer.numberOfChannels > 1 ? buffer.getChannelData(1) : left;
    let p = out >>> 2;
    for (let i = 0; i < buffer.length; ++i) {
        HEAPF32[p++] = left[i];
        HEAPF32[p++] = right[i];
    }
    Module.clips.delete(name);
    return buffer.length;
});
#endif

#if defined(AUDIO_DIR) || defined(__EMSCRIPTEN__)
static void load(Samples *samples) {
    struct Recording { Sound sound; const char *name; };
    constexpr auto recordings = std::to_array<Recording>({
        {Sound::Cabin,"cabin"}, {Sound::Pump,"pump"}, {Sound::Drive,"drive"}, {Sound::Lift,"lift"},
        {Sound::Turbine,"turbine"}, {Sound::Exhaust,"exhaust"}, {Sound::Wind,"wind"}, {Sound::Rain,"rain"},
        {Sound::Servo,"servo"}, {Sound::Compressor,"apu"}, {Sound::Ignition,"ignition"},
        {Sound::Switch,"switch"}, {Sound::Vent,"vent"}, {Sound::Lock,"lock"}});
    for (auto [sound,name] : recordings) {
#ifdef __EMSCRIPTEN__
        auto &clip = (*samples)[size_t(sound)];
        clip.resize(readClip(name, nullptr));
        if (!clip.empty()) readClip(name, clip.data());
#else
        SDL_AudioSpec spec{};
        Uint8 *data{};
        Uint32 bytes{};
        std::string path = AUDIO_DIR + std::string(name) + ".wav";
        if (!SDL_LoadWAV(path.c_str(), &spec, &data, &bytes)) {
            SDL_Log("Skipping %s: %s", path.c_str(), SDL_GetError());
            continue;
        }
        std::unique_ptr<Uint8, decltype(&SDL_free)> buffer(data, SDL_free);
        if (spec.format == SDL_AUDIO_S16LE && spec.channels == 2 && spec.freq == sampleRate && bytes >= 8) {
            auto &clip = (*samples)[size_t(sound)];
            clip.resize(bytes / 4);
            const auto *pcm = reinterpret_cast<const Sint16 *>(buffer.get());
            for (auto &frame : clip) {
                frame.left = Sint16(SDL_Swap16LE(*pcm++)) / 32768.f;
                frame.right = Sint16(SDL_Swap16LE(*pcm++)) / 32768.f;
            }
        } else {
            SDL_Log("Unexpected audio format in %s", path.c_str());
        }
#endif
    }
}
#endif

// SDL holds the stream lock during this callback. Only playback state changes here.
static void SDLCALL supply(void *user, SDL_AudioStream *stream, int bytes, int) {
    auto &audio = *static_cast<Playback *>(user);
    static_assert(sizeof(Stereo) == 2 * sizeof(float));
    constexpr int stride = sizeof(Stereo);
    std::array<Stereo, 512> frames{};
    while (bytes > 0) {
        int count = std::min(int(frames.size()), (bytes + stride - 1) / stride);
        mix(&audio.mixer, audio.samples, audio.scene, std::exchange(audio.pending, Cues{}),
            std::span(frames).first(count));
        if (!SDL_PutAudioStreamData(stream, frames.data(), count * stride)) break;
        bytes -= count * stride;
    }
}

void open(Playback *audio) {
    warehouseSamples(&audio->samples);
#if defined(AUDIO_DIR) || defined(__EMSCRIPTEN__)
    load(&audio->samples);
#endif
    SDL_AudioSpec spec{SDL_AUDIO_F32, 2, sampleRate};
    if (SDL_InitSubSystem(SDL_INIT_AUDIO))
        audio->stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, supply, audio);
    if (!audio->stream || !SDL_ResumeAudioStreamDevice(audio->stream))
        SDL_Log("Audio disabled: %s", SDL_GetError());
}

void play(Playback *audio, const AudioScene &scene, Cues cues) {
    if (!audio->stream) return;
    SDL_LockAudioStream(audio->stream);
    audio->scene = scene;
    collect(&audio->pending, cues);
    SDL_UnlockAudioStream(audio->stream);
}
