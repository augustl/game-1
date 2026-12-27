#pragma once
#include "audio.hpp"
#include <SDL3/SDL.h>

struct Playback {
    SDL_AudioStream *stream{};
    Samples samples;
    Mixer mixer;
    AudioScene scene;
    Cues pending;
    Playback() = default;
    Playback(const Playback &) = delete;
    Playback &operator=(const Playback &) = delete;
    ~Playback();
};

#ifdef __EMSCRIPTEN__
bool audioReady();
#endif
void open(Playback *audio);
void play(Playback *audio, const AudioScene &scene, Cues cues);
