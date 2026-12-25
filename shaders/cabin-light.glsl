// Direct sunlight and diffuse skylight at the ship, from the weather pass.
vec2 shipLight;

#define cabinLight sunlight.w
const vec3 paint = vec3(.89,.88,.79);
const vec3 amber = vec3(.99,.43,.09);
const vec3 lamp = vec3(.37,.96,1.0);

#include "random.glsl"

vec3 atB(vec3 p) { return vec3(p.x,dot(p,route.xyz),dot(p.yz,vec2(-route.z,route.y))); }
vec3 toShip(vec3 v) {
    return vec3(v.x,mat2(restUp.y,restUp.z,-restUp.z,restUp.y)*v.yz);
}

vec3 shipDirection(vec3 d) {
    vec3 q=worldToShip.xyz;
    return d+2.*cross(q,cross(q,d)+worldToShip.w*d);
}

const vec3 laneBlue=vec3(.095,.49,1.);

// Stagger the two rows so the light crosses the cab from one side to the other.
vec3 fixture(float side,float row) {
    return vec3(side*taxiLamp.x,taxiLamp.y,taxiLamp.z+(row+.15*side)*taxiLamp.w);
}
vec3 toFixture(vec3 p,float side) {
    float row=round((p.z-taxiLamp.z)/taxiLamp.w-.15*side);
    return fixture(side,clamp(row,-1.,1.))-p;
}
// A louvred lens spreads light across the road and cuts it off along the lane.
// The beam reaches zero before the next fixture becomes the nearest one.
float laneBeam(vec3 v) {
    float band=1.-smoothstep(.07,.48,abs(v.z)/taxiLamp.w);
    return band*smoothstep(0.,1.8,v.y)*138./(32.+dot(v,v));
}
mat3 terminalToShip() {
    vec3 x=shipDirection(terminalX.xyz),z=shipDirection(terminalZ.xyz);
    return mat3(x,cross(z,x),z);
}

// Lamp positions in freighter.glsl are measured from the loading sill.
// The pilot looks out from the seat. Chase view uses the ship pivot.
vec3 lampOrigin() {
    return console.y>.5?vec3(0,gear.z,-portSize.w):vec3(0,3.46,-9.15);
}
vec3 headlamp() { return vec3(1.82,1.92,-10.67)-lampOrigin(); }
const vec2 beamSlope=vec2(.065,-.11);

// Illuminate the nearest visible surface in metres relative to the ship.
// In vacuum there is no visible cone between a lamp and the surface.
vec3 workLights(vec3 p) {
    vec3 light=vec3(0.);
    if(drive.y>0. && p.y<-2.) {
        vec3 exhaustOffset=vec3(abs(p.x)-3.12,p.y+2.13,p.z);
        light+=drive.y*vec3(.34,.87,1.76)/(1.+dot(exhaustOffset,exhaustOffset)*.42);
    }
    if(systems.y>.5 && p.y<-.8) {
        // Four broad pools overlap under the load deck.
        vec3 q=vec3(abs(p.x)-3.,p.y+.8,abs(p.z)-2.);
        float pool=smoothstep(.06,.72,-normalize(q).y);
        light+=vec3(.85,.82,.69)*pool/(1.+dot(q,q)/175.);
    }
    return light;
}

vec3 exteriorLights(vec3 p) {
    vec3 light=workLights(p);
    float dist2=dot(p,p);
    if(systems.x>.5 && p.z<headlamp().z) {
        vec3 beam=vec3(abs(p.x),p.yz)-headlamp();
        float axis=dot(normalize(beam),normalize(vec3(beamSlope,-1.)));
        float spot=smoothstep(.93,.996,axis)+.36*smoothstep(.85,.976,axis);
        light+=vec3(.69,.77,.81)*spot/(1.+dist2/1740.);
    }
    vec3 side=p.x<0.?vec3(.82,.025,.01):vec3(.015,.71,.32);
    float edge=smoothstep(1.,4.,abs(p.x));
    vec3 nav=p.z>abs(p.x)?vec3(.84):side*edge;
    vec3 flash=signals.x*nav*.62+signals.y*vec3(1.,.42,.035)*edge;
    flash+=signals.z*vec3(.68,.025,.018)+signals.w*vec3(.65,.75,.9)*edge;
    return light+flash/(1.+dist2/58.);
}

bool blocksLight(vec3 p,vec3 d,vec3 centre,vec3 halfSize) {
    vec3 inv=1./(d+1.e-8);
    vec3 mid=(centre-p)*inv,span=halfSize*abs(inv);
    vec3 a=mid-span,b=mid+span;
    float start=max(a.x,max(a.y,a.z));
    return start>.002 && start<min(b.x,min(b.y,b.z));
}

float stripe(float d, float width, float aa) {
    return 1.-smoothstep(max(0.,width-aa),width+aa,abs(d));
}
