#pragma once
#include "audio.hpp"
#include <chrono>
#include <memory>
#include <mutex>
#include <thread>

using Clock = std::chrono::steady_clock;
struct Snapshot {
    State state;
    Clock::time_point published{}, lastInput{};
    uint64_t lateTicks{};
};

// One producer, one display. Never hold this lock while updating or drawing.
struct Exchange {
    std::mutex mutex;
    Controls pending;
    Cues sounds;
    bool paused{};
    Clock::time_point lastInput{};
    std::shared_ptr<const Snapshot> latest{std::make_shared<Snapshot>(Snapshot{{}, Clock::now()})};
};

void send(Exchange *e, Controls input, bool changed, bool paused);
std::shared_ptr<const Snapshot> readSnapshot(Exchange *e, Cues *sounds = nullptr);
// Use simulateFrame on a single thread or run simulate on a worker.
void simulateFrame(Exchange *e, double *remainder, double seconds);
void simulate(std::stop_token stop, Exchange *e);
