layout(set=3, binding=0, std140) uniform Camera {
    vec4 eye;        // xyz relative to planet centre, w height above sphere
    vec4 viewX;      // w output width
    vec4 viewY;      // w output height
    vec4 viewZ;      // w radius
    vec4 site;       // beacon x, z, height, pad radius
    vec4 route;      // destination normal, arc length (zero in practice)
    vec4 towers[4]; // Walking pose and ship contact for each pad.
    vec4 nozzles[2]; // port and starboard thrust directions: main xy, lift xz
    vec4 selector; // rocker centre and tilt
    vec4 buildings[8]; // The final pair is the blast wall at North Ridge.
    vec4 console, cabin;
    vec4 cabinEye;   // xyz from the resting eye, w fuel gauge fitted
    vec4 restUp, gloveButton, firstButton; // w switch spacing, width and height
    vec4 stripCentre, stripArt;
    vec4 fittings; // cover, wiper, swept arc, focal length
    vec4 systems;  // headlights, floods, tint, gear extension
    vec4 worldToShip, sunlight, stick;
    vec4 signals;  // position lights, hazards, red beacon, white strobe
    vec4 gear;     // half width, half length, height, stroke
    vec4 localUp; // ship frame, w sunlight clears the planet
    vec4 padLamps[4];
    vec4 chase; // camera offset in ship space
    vec4 drive; // delivered main and lift thrust, deck height, tower flash
    vec4 vents[4]; // x lateral, y vertical, z axial. First two w values are travel and time.
    vec4 weather; // seconds, preset, local rainfall, glass film
    vec4 layer;   // cloud base and top in metres, weather buffer size
    vec4 wetArc[8];
};
#define sun sunlight.xyz
#define storm (weather.y>1.5)
#define practiceWorld (route.w==0.)
