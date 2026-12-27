// Shared by the atmosphere and the simulation's windscreen sample. Rotate
// the surface point in kilometres. No longitude seam or special polar case.
const float spinZ = .000012;
const float spinX = .000030;
vec3 windPosition(vec3 p, float seconds) {
    float a = seconds * spinZ;
    float b = seconds * spinX;
    float y = p.y * cos(a) - p.x * sin(a);
    return vec3(p.x * cos(a) + p.y * sin(a),
                y * cos(b) + p.z * sin(b), p.z * cos(b) - y * sin(b));
}

// Offsets put a shower upwind of the practice pad at departure.
float convection(vec3 surface, float seconds) {
    return .62 * field(vec_add(vec_scale(surface, .0625), vec3(14., 12., 134.)))
         + .38 * field(vec_add(vec_scale(surface, .15), vec3(27., 31. + .00055 * seconds, 142.)));
}

float shower(vec3 surface, float seconds) {
    float strength = convection(surface, seconds);
    if (strength <= .72) return 0.;
    // Dry slots divide a broad storm base into separate rain shafts.
    float bands = field(vec_add(vec_scale(surface, .51), vec3(4., 3., 6.)));
    return smoothstep(.72, .84, strength) * (.12 + .88 * smoothstep(.29, .68, bands));
}
