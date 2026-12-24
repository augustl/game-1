layout(set=3, binding=0, std140) uniform Camera {
    vec4 eye;        // xyz relative to planet centre, w height above sphere
    vec4 viewX;      // w output width
    vec4 viewY;      // w output height
    vec4 viewZ;      // w radius
    vec4 site;       // beacon x, z, height, pad radius
    vec4 route;      // destination normal, arc length (zero in practice)
    vec4 towers[4]; // Pad crews, or wind and terrain maps in practice.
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
    vec4 layer;   // cumulus base and top in metres, weather buffer size
    vec4 detailMap; // centre and width in kilometres, texture size
    vec4 wetArc[8];
};
// Practice uses the other tower slots for the terrain map.
#define mapNormal towers[1].xyz
#define mapWidth towers[1].w
#define mapX towers[2].xyz
#define mapSize towers[2].w
#define mapY towers[3].xyz
#define eyeGround towers[3].w // terrain in metres directly below the camera
#define sun sunlight.xyz
#define forceRain (weather.y==2.)
#define forceFog (weather.y==3.)
#define practiceWorld (route.w==0.)

// Share the pad shadow with the ground pass so electric lamps stay lit.
// The two passes multiply their respective fractions of the attenuation.
float padWeight(vec3 pointMetres) {
    return 1.-smoothstep(50.,130.,length(pointMetres-vec3(0,viewZ.w,0)));
}
float groundLight(vec2 light,float elevation) {
    return mix(1.,mix(.34*light.y,1.,light.x),smoothstep(0.,.14,elevation));
}
