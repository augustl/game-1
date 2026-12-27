// The CPU versions of these operations live in math.hpp.
#ifndef __cplusplus
vec3 vec_add(vec3 a, vec3 b) { return a + b; }
vec3 vec_sub(vec3 a, vec3 b) { return a - b; }
vec3 vec_scale(vec3 v, float s) { return v * s; }
#endif

// Shared by flight and both view passes. Positions and heights in this
// file are in kilometres on the practice planet. Negative relief is water.
const uint terrainSeed = 124217u;
float terrainCorner(uint n) {
    n = (n + terrainSeed * 0xabc25bu) * 0x9e3779b9u;
    n = (n ^ (n >> 16u)) * 0x7feb352du;
    return float(n >> 8u) * (1. / 16777216.);
}

float terrainNoise(vec3 p) {
    float x = floor(p.x), y = floor(p.y), z = floor(p.z);
    uint i = uint(int(x)) + 157u * uint(int(y)) + 11317u * uint(int(z));
    float a = smoothstep(0., 1., p.x - x);
    float b = smoothstep(0., 1., p.y - y);
    float c = smoothstep(0., 1., p.z - z);
    float nearSide = mix(mix(terrainCorner(i), terrainCorner(i + 1u), a),
                         mix(terrainCorner(i + 157u), terrainCorner(i + 158u), a), b);
    i += 11317u;
    float farSide = mix(mix(terrainCorner(i), terrainCorner(i + 1u), a),
                        mix(terrainCorner(i + 157u), terrainCorner(i + 158u), a), b);
    return mix(nearSide, farSide, c);
}

float continent(vec3 p) {
    float land = terrainNoise(vec_scale(p, .009)) + .39 * terrainNoise(vec_scale(p, .033))
         + .17 * terrainNoise(vec_scale(p, .095)) + .071 * terrainNoise(vec_scale(p, .35)) - .8255;
    return mix(.12, land, smoothstep(4., 8., length(vec_sub(p, vec3(0., 600., 0.)))));
}

float mountainBelt(vec3 p) {
    return smoothstep(.44, .89, terrainNoise(vec_add(vec_scale(p, .028), vec3(3., 7., 9.))));
}

float ridge(vec3 p) {
    return 1. - abs(terrainNoise(p) * 2. - 1.);
}

float relief(vec3 p) {
    // Reserve a level approach around the fixed landing site.
    float distance = length(vec_sub(p, vec3(0., 600., 0.)));
    if (distance < 4.) return 0.;
    float land = continent(p);
    if (land <= 0.) return land;
    float range = mountainBelt(p);
    float peak = range * range * smoothstep(0., .22, land);
    float height = land * .5;
    if (peak > .001) {
        float crags = ridge(vec_scale(p, .37)) + .45 * ridge(vec_scale(p, .89)) + .21 * ridge(vec_scale(p, 1.93));
        height += (peak - .001) * (.62 + 1.13 * ridge(vec_scale(p, .12)) + .91 * crags);
    }
    return smoothstep(4., 13., distance) * height;
}
