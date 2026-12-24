#pragma once
#include <cstdint>

// Adjacent heights in the 3D noise lattice share a pair of texture channels.
struct NoisePair {
    uint8_t lower, upper;
};
NoisePair weatherNoise(int x, int z);
