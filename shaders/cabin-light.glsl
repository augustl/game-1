// Direct sunlight and diffuse skylight at the ship, from the weather pass.
vec2 shipLight;

#define cabinLight sunlight.w
const vec3 paint = vec3(.89,.88,.79);
const vec3 amber = vec3(.99,.43,.09);
const vec3 lamp = vec3(.37,.96,1.0);

float hash(vec2 p) {
    vec3 q = fract(p.xyx*vec3(.1031,.1030,.0973));
    q += dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float noise(vec2 p) {
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),
               mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}

vec3 atB(vec3 p) { return vec3(p.x,dot(p,route.xyz),dot(p.yz,vec2(-route.z,route.y))); }
vec3 toShip(vec3 v) {
    return vec3(v.x,mat2(restUp.y,restUp.z,-restUp.z,restUp.y)*v.yz);
}

vec3 shipDirection(vec3 d) {
    vec3 q=worldToShip.xyz;
    return d+2.*cross(q,cross(q,d)+worldToShip.w*d);
}

// Illuminate the nearest visible surface in metres relative to the ship.
// In vacuum there is no visible cone between a lamp and the surface.
vec3 exteriorLights(vec3 p) {
    float dist2=dot(p,p);
    vec3 light=vec3(0.);
    if(drive.y>0. && p.y<-2.) {
        vec3 exhaustOffset=vec3(abs(p.x)-3.12,p.y+2.13,p.z);
        light+=drive.y*vec3(.34,.87,1.76)/(1.+dot(exhaustOffset,exhaustOffset)*.42);
    }
    if(systems.x>.5 && p.z<-1.6) {
        vec3 beam=p-vec3(sign(p.x)*2.1,-1.,-1.6);
        float axis=dot(normalize(beam),normalize(vec3(.08*sign(p.x),-.135,-1)));
        float spot=smoothstep(.93,.996,axis)+.36*smoothstep(.85,.976,axis);
        light+=vec3(.69,.77,.81)*spot/(1.+dist2/1740.);
    }
    if(systems.y>.5 && p.y<-.8) {
        // Four broad pools overlap under the load deck.
        vec3 q=vec3(abs(p.x)-3.,p.y+.8,abs(p.z)-2.);
        float pool=smoothstep(.06,.72,-normalize(q).y);
        light+=vec3(.85,.82,.69)*pool/(1.+dot(q,q)/175.);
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
