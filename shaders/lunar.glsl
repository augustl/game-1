// Shared by the flight model and the height-map pass. All distances are
// metres on the reference sphere. A bowl can extend below the datum.
const uint lunarSeed = 73519u;

float impact(float r) {
    // A shallow floor, steep wall and an apron of ejecta outside the lip.
    float bowl = smoothstep(.13, 1., r);
    float lip = 1. - smoothstep(.95, 1.42, r);
    return .095 * lip - .39 * (1. - bowl);
}

// Keep the entire rim within its cell. Offset grids at different scales
// let small impacts overlap older ones without a neighbour search.
float craterField(float x, float z, float span, uint seed) {
    float i = floor(x / span), j = floor(z / span);
    uint cell = uint(int(i)) * 25229u + uint(int(j)) * 233u + seed;
    // Most small impacts are eroded or buried. Vary their depth as well as size.
    float age = terrainCorner(cell + 3u);
    float depth = smoothstep(.32, .85, age);
    if (depth <= 0.) return 0.;
    float radius = .095 + .21 * terrainCorner(cell);
    float slack = .5 - 1.43 * radius;
    float a = x / span - i - .5 + slack * (2. * terrainCorner(cell + 1u) - 1.);
    float b = z / span - j - .5 + slack * (2. * terrainCorner(cell + 2u) - 1.);
    return depth * span * radius * impact(sqrt(a*a + b*b) / radius);
}

float boulders(float x, float z) {
    float i = floor(x / 8.), j = floor(z / 8.);
    uint cell = uint(int(i)) * 1973u + uint(int(j)) * 5531u + lunarSeed;
    float size = terrainCorner(cell) * 2.4 - .85;
    if (size <= 0.) return 0.;
    float a = x - 8. * i - 1.8 - 4.4 * terrainCorner(cell + 1u);
    float b = z - 8. * j - 1.8 - 4.4 * terrainCorner(cell + 2u);
    float side = max(abs(a), abs(b) * 1.17f);
    float bevel = max(abs(a + b) * .73, abs(a - b) * .61);
    return max(0., min(size * .81 + .13 * a - .11 * b, 1.8 * (size - max(side, bevel))));
}

float impacts(float x, float z, int detail) {
    float h = craterField(x + 531., z - 182., 2230., lunarSeed);
    float u = .8*x + .6*z, v = .8*z - .6*x;
    h += craterField(u - 270., v + 277., 673., lunarSeed + 1u);
    if (detail > 0) {
        h += craterField(x + 47., z - 71., 212., lunarSeed + 2u);
        h += craterField(u, v, 75., lunarSeed + 3u);
    }
    if (detail > 1) {
        h += craterField(x, z, 21., lunarSeed + 4u);
        h += boulders(u, v);
    }
    return h;
}

// The pad, warehouse, taxi lane and buildings share a compact graded
// terrace. A separate strip supports the long blast wall at North Ridge.
float gradeDistance(vec3 p, vec3 ridgeUp, float wallZ, float wallHalfWidth) {
    if (p.y <= 0.) return 100000.;
    float z = p.z * ridgeUp.y - p.y * ridgeUp.z;
    float pad = sqrt(p.x*p.x + min(float(p.z*p.z), z*z)) - 110.;
    float wall = max(abs(float(p.x)) - wallHalfWidth - 6.f, abs(z - wallZ) - 10.f);
    // Central's residential wing runs behind Bay 04. Leave a graded
    // shoulder on both sides of the 7.2 degree loading lane.
    float homes = max(abs(float(p.x)-16.f)-28.f, abs(float(p.z)-129.f)-38.f);
    return min(homes, min(pad, wall));
}

float lunarHeight(vec3 p, vec3 ridgeUp, float wallZ, float wallHalfWidth, int detail) {
    float edge = gradeDistance(p, ridgeUp, wallZ, wallHalfWidth);
    if (edge <= 0.) return 0.;
    vec3 q = p + vec3(9379., 781., 2842.);
    float broad = terrainNoise(q * .00037);
    float hills = terrainNoise(q * .0016);
    float h = 205. * (broad - .5) + 82. * (hills - .5);
    h += 34. * (ridge(q * .0037) - .65);
    if (detail > 0) {
        h += 8. * (terrainNoise(q * .014) - .5);
        h += 3. * (ridge(q * .036) - .65);
    }
    if (detail > 1) h += .58 * (terrainNoise(q * .25) - .5);
    // Blend projections at high latitudes to avoid a seam on the sphere.
    float radius = length(p);
    float x = smoothstep(.42, .78, abs(p.x) / radius);
    float y = smoothstep(.42, .78, abs(p.y) / radius);
    float z = smoothstep(.42, .78, abs(p.z) / radius);
    // Deflect the impact grids and break up the rims with the same geology.
    p = p + vec3(hills - .5, broad - .5, terrainNoise(q * .0021) - .5) * 83.;
    float pits = 0.;
    if (x > 0.) pits += x * impacts(p.y, p.z, detail);
    if (y > 0.) pits += y * impacts(p.x, p.z, detail);
    if (z > 0.) pits += z * impacts(p.x, p.y, detail);
    h += pits / (x + y + z);
    // Limit the grade where a cut or fill meets the natural surface.
    return h * smoothstep(0., 24. + 2.4 * abs(h), edge);
}
