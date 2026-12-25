#pragma once
#include "prepare.hpp"

struct PlayerView {
    Vec eye; // Loading lane coordinates, even while climbing into a seat.
    Rotation gaze;
    double zoom, pilotWeight;
    PlayerPose pose;
};

PlayerView playerView(const State &s, const Lift &lift, Ride chassis, Stick stick);
