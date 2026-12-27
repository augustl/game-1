layout(set=3, binding=0, std140) uniform Camera {
    vec4 eye;        // xyz relative to planet centre, w height above sphere
    vec4 viewX;      // w output width
    vec4 viewY;      // w output height
    vec4 viewZ;      // w radius
    vec4 site;       // beacon x, z, height, pad radius
    vec4 route;      // destination normal, arc length (zero in practice)
    vec4 towers[4]; // Pad crews, or wind in practice.
    vec4 nozzles[2]; // port and starboard thrust directions: main xy, lift xz
    vec4 selector; // stick selector centre in seat space and detent index
    vec4 armrest; // stick pivot in seat space, w height of elbow pad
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
    vec4 taxiLamp; // middle fixture in terminal metres, longitudinal pitch
    vec4 chase; // camera offset in ship space
    vec4 drive; // delivered main and lift thrust, deck height, tower flash
    vec4 vents[4]; // xyz thrust. w holds reverser travel, time, school environment and gate status.
    vec4 weather; // seconds, preset, local rainfall, glass film
    vec4 tabletCentre, tabletArt;
    vec4 alongLeg, legUp, padRing, gates[4]; // Eye-relative AR, count and ring flag in w.
    vec4 layer;   // cumulus base and top in metres, weather buffer size
    vec4 rockers[3]; // Light switches, then services. First two w carry stair wear and gear lever.
    vec4 masters, contactors; // Battery, feed, coolant, avionics. Start, stop, bus and displays.
    vec4 accessState, terminal, terminalX, terminalZ;
    vec4 bridge; // clamp stroke, seal gap pressure fraction, collar shutter, electrical contact
    vec4 portSize; // clear half width, height, bridge length and sill offset
    vec4 collarTarget; // gap, lateral offset and yaw at DOCK, then terminal rear wall
    vec4 overhead, tyres, axleSpin;
    vec4 powerGrip; // lever and slot midpoint
    vec4 skinTone, hairTone, shirtTone, vestTone; // skinTone.w carries haircut
    vec4 hudMount; // hinge xz and pane right axis xz in ship coordinates
    vec4 combiner; // lens travel, taxi direction in terminal Z, sill offset, gap
    vec4 hips, chest, operatorHead, facing; // w carries phone travel, seat swivel, harness engagement and pivot z
    vec4 joints[12]; // Shoulder, elbow, glove, knee, ankle and toe on each side
    vec4 drinks[4]; // pairs of centre and orientation in ship axes from the resting eye
    vec4 waterPlane; // bottle-local normal and ripple strength
    vec4 cupLid, lidRotation; // w of centre is one when detached
    vec4 spillLow, spillHigh; // stain bounds, flying and total spot counts
    vec4 coffee[12]; // centre and stretch of flying drops, then stain centres
    vec4 coffeeAxis[12]; // travel direction or contact normal
    vec4 gripFace[8], gripRight[8], gripTop[8]; // seat axes, w holds depth, width and height
    vec4 paving; // apron radius, taxi half-width, local detail weight
    vec4 homeSphere, lunarSphere; // camera-relative centres and radii, metres
    vec4 freightScreen; // left monitor centre and selected lens
    vec4 terrainMap[3]; // projection frame, width, texture size and elevation at the eye
    vec4 detailMap; // centre and width in kilometres, texture size
    vec4 wetArc[8];
#ifdef VIEW_WAREHOUSE
    vec4 truck,cargoCount; // skid count, two venting skid indices, forklift phone in dock
    vec4 equipment;      // fork height, deck height, hatch z, reach
    vec4 mastEye;        // high lens position, cab view enabled
    vec4 forkEye;        // low lens position, ship restraints engaged
    vec4 monitor;        // active glass on the instrument sheet
    vec4 tools;          // lift speed, scanner half width and height in pixels
    vec4 chassisTilt;
    vec4 running;        // sprung height, tyre radius, steering rack, speed
    vec4 hubs[4];        // local centre and steering angle
    vec4 spins;
    vec4 service,boarding,berthEye,stairPanel,lever;
    vec4 baySettings; // zoom, forklift brake lights, residential demo, projection scale
    vec4 inbound, outbound, shelf, tray; // w holds the three shelf IDs and the tray ID
    vec4 badge, rack, socket; // w is occupancy of both rack slots and the socket
    vec4 carton; // half extents, carried parcel ID
    vec4 handling; // time, on foot, carrying a cell, phone in hand
    vec4 monitorFront, monitorNormal; // w is panel width and height
    vec4 aisleScreen; // wall screen, w selected lens
    vec4 passage; // half width and z of the cargo bulkhead, then the flight deck opening
    vec4 outsideButtons, insideButtons; // hatch and stair push depths, OPEN then SHUT
    vec4 hatchLock,stairLock; // closed spindle position and lever angle
    vec4 gripSize,doorLamps; // depths and length, lock and fault pairs
    vec4 transit, shops; // car position, gates, apartment door and lights, then shop settings
    vec4 lunch; // centre relative to the walking eye, meal in hand
    vec4 boost; // bench, carried, active truck and spare pack charge (-1 if absent)
    vec4 parkedBase, parkedTip, liftPool; // parked lift height, pack levels, second truck number (0 if absent)
    vec4 post[2], plug[2]; // post[1].w holds parked skid index, plug w selects cradle, current truck or spare
    vec4 truckTip, truckBase; // rigid rotation, tipped origin and one-based carried skid index
    vec4 skids[20]; // centre and cos yaw, then sin yaw, document, kind and remaining gas (-1 intact)
#elif defined(VIEW_PLANET) || defined(VIEW_TERRAIN) || defined(VIEW_CABIN) || defined(VIEW_CHASE) || defined(VIEW_DUST)
    vec4 dustLow, dustHigh; // camera-relative bounds, count in dustLow.w
    vec4 dustEast, dustUp; // surface frame, strike height in dustEast.w
    vec4 waves[128]; // centre, radius then inverse widths and density
    vec4 portEye, portFrame, shipInPort; // local eye and station number, world and ship rotations
    vec4 rearLens, carriage; // stern and camera enable, collar position and clamp travel
    vec4 sections[14]; // pairs of centre with material, then half extents
#endif
};

// The hand and trigger use the same moving frame as the stick shaft.
mat3 stickFrame() {
    float fore=selector.w==0. ? stick.y : -stick.y;
    vec3 y=normalize(vec3(.31*stick.x,1.,.27*fore));
    vec3 x=normalize(cross(y,vec3(-.56,0,.83)));
    return mat3(x,y,cross(x,y));
}

// Common surface hit for controls, the cab and the player.
struct Panel {
    float t;
    vec2 pixel;
    vec3 paint,normal;
};
Panel noPanel() { return Panel(1.e6,vec2(-1.),vec3(0),vec3(0)); }

#define chairYaw chest.w
#define schoolWorld vents[2].w
#define localDetail paving.z
#define mapNormal terrainMap[0].xyz
#define mapWidth terrainMap[0].w
#define mapX terrainMap[1].xyz
#define mapSize terrainMap[1].w
#define mapY terrainMap[2].xyz
#define eyeGround terrainMap[2].w // terrain in metres directly below the camera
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
