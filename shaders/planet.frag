#version 450
#extension GL_GOOGLE_include_directive : require
#include "instruments.glsl"
layout(set=3, binding=0, std140) uniform Camera {
    vec4 eye;        // xyz relative to planet centre, w height above sphere
    vec4 viewX;      // w output width
    vec4 viewY;      // w output height
    vec4 viewZ;      // w radius
    vec4 site;       // beacon x, z, height, pad radius
    vec4 route;      // destination normal, arc length (zero in practice)
    vec4 unusedBay[7];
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
    vec4 drive; // delivered main and lift thrust, deck height
};
layout(location=0) out vec4 color;

#define sun sunlight.xyz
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

vec3 sky(vec3 d) {
    vec3 a=abs(d);
    vec2 p = a.z>max(a.x,a.y) ? d.xy/a.z : (a.x>a.y ? d.zy/a.x : d.xz/a.y);
    float dust = noise(d.xz*12.+d.y)*.55 + noise(d.xy*35.)*.3 + noise(d.xy*130.)*.15;
    float band = exp(-7.*abs(dot(d,vec3(.47,.84,.26))+.08*(dust-.5)));
    vec3 c = vec3(.008,.016,.035) + vec3(.045,.075,.108)*band*dust;
    for (int i=0;i<2;++i) {
        vec2 s=p*(i==0 ? 90. : 220.);
        vec2 id=floor(s);
        float n=hash(id);
        vec2 off=fract(s)-.2-.6*vec2(hash(id+7.),hash(id+8.));
        float star=exp(-dot(off,off)*(i==0 ? 125. : 46.));
        c+=vec3(.85,.92,1.)*star*smoothstep(.95-.04*band,1.,n)*(i==0 ? .94 : .48);
    }
    if(route.w>0.) {
        // The parent planet is a distant backdrop in this local flight.
        vec3 axis=normalize(vec3(-.315,.159,-1.));
        vec3 off=(d-axis)/.102;
        float disc=length(off);
        if(disc<1.) {
            vec3 n=normalize(off-axis*sqrt(1.-disc*disc));
            vec2 p=n.xy*3.4;
            float land=noise(p)+.36*noise(p*4.)+.22*noise(p*11.);
            vec3 globe=mix(vec3(.04,.24,.46),vec3(.37,.44,.31),smoothstep(.82,.91,land));
            vec2 cloud=vec2(p.x,p.y*2.+noise(p*2.));
            float vapor=noise(cloud)+.46*noise(cloud*4.)+.24*noise(cloud*10.);
            globe=mix(globe,vec3(.94),smoothstep(.83,1.25,vapor));
            globe+=vec3(.19,.4,.6)*pow(disc,9.);
            c=globe*(.11+.97*smoothstep(-.04,.75,dot(n,sun)));
        }
        c+=vec3(.14,.36,.59)*exp(-abs(disc-1.)*47.);
    }
    vec3 skyBase=c;
    float r=length(d-normalize(sun));
    vec3 axis = normalize(sun);
    float streak = abs(dot(d-axis,viewY.xyz));
    c+=vec3(1.,.72,.42)*(.009/(r+.01)+.55*exp(-r*23.)+.28*exp(-streak*570.-r*5.));
    c+=vec3(1.,.94,.78)*(1.-smoothstep(.012,.014,r));
    return console.y>.5?c:mix(c,skyBase,smoothstep(0.,.86,systems.z));
}

float stripe(float d, float width, float aa) {
    return 1.-smoothstep(max(0.,width-aa),width+aa,abs(d));
}
float grid(vec2 p,float scale,float width,vec2 aa) {
    vec2 dist=abs(fract(p/scale+.5)-.5)*scale;
    vec2 lines=(1.-smoothstep(vec2(width),vec2(width)+aa,dist))*
        (1.-smoothstep(.05*scale,.35*scale,aa));
    return max(lines.x,lines.y);
}

// Painted approach lane and concentric landing marks share the sphere's contact surface.
vec3 deck(vec2 p,vec2 aa,float grain,bool second) {
    float r=length(p), edge=site.w;
    float w=max(.002,length(aa)*.5);
    vec2 q=abs(p);
    float angle=atan(p.y,p.x);
    float panel=hash(floor((p+1.)/2.));
    vec3 c=vec3(.212,.234,.245)+.035*panel;
    c*=1.-.5*grid(p+1.,2.,.008,aa);
    c+=.05*grid(p+1.025,2.,.004,aa);
    c*=1.-.38*stripe(r-17.,.045,w);
    c=mix(c,paint,.86*stripe(r-edge+1.,.16,w));
    c=mix(c,amber,stripe(r-edge+2.1,.5,w)*step(.22,fract(angle*3.82)));
    c=mix(c,paint,.92*stripe(r-10.,.1,w));
    c=mix(c,paint,.8*stripe(r-9.48,.22,w)*step(.88,fract(angle*7.64+.44)));
    if(q.x < 4.6 && q.y < 18.) {
        c=mix(c,paint,stripe(q.x-4.,.075,w));
        c=mix(c,amber,stripe(q.x-4.4,.075,w));
        if(q.y<8.) {
            c=mix(c,paint,stripe(q.x-2.85,.14,w)*stripe(q.y,4.,w));
            c=mix(c,paint,stripe(q.y,.14,w)*stripe(q.x,2.85,w));
            if(q.y>4.8) c=mix(c,amber,stripe(q.y+.43*q.x-7.,.28,w)*stripe(q.x,2.6,w));
        }
        if(q.y>11.) {
            float labelX=p.y<0.?p.x:-p.x;
            float u=abs(labelX+1.05);
            float v=abs(q.y-14.3);
            float zero=stripe(max(u-.78,v-1.65),.22,w);
            float one=max(stripe(labelX-1.3,.24,w)*stripe(v,1.85,w),
                          stripe(labelX-.97,.35,w)*stripe(q.y-15.83,.32,w));
            float two=max(stripe(v-1.65,.22,w),stripe(v,.19,w))*stripe(labelX-1.2,1.,w);
            two=max(two,stripe(labelX-(q.y>14.3?2.:.4),.2,w)*stripe(v,1.65,w));
            c=mix(c,paint,max(zero,second?two:one));
        }
    }
    if(q.y>18. && q.x<5.) c=mix(c,paint,.8*stripe(q.x-3.7,.35,w)*step(.5,fract(q.y*.8)));
    vec2 l=vec2(q.x-5.6,mod(p.y+2.,4.)-2.);
    c+=lamp*(1.6*exp(-length(l)*10.)+.12*exp(-length(l)*1.9));
    return c*(.85+.24*grain);
}

vec3 atB(vec3 p) { return vec3(p.x,dot(p,route.xyz),dot(p.yz,vec2(-route.z,route.y))); }

vec3 ground(vec3 d,float t) {
    vec3 hit=eye.xyz+d*t;
    bool second = route.w>0. && hit.z < -.5*route.w;
    vec3 local=second?atB(hit):hit;
    vec2 p=local.xz;
    vec2 aa=max(vec2(.0001),fwidth(p)*.65);
    float r=length(p);
    float grain=hash(floor(p*140.));
    float fine=noise(p*4.)*.27 + noise(p*.93)*.33 + noise(p*.16)*.4;
    float rock=noise(p*.033)*.4+noise(p*.01)*.35+noise(p*.002)*.25;
    vec3 c=mix(vec3(.25,.238,.236),vec3(.56,.54,.51),rock);
    c+=.16*(fine-.5)+.08*(grain-.5);
    c+=vec3(.115,.13,.145)*(grid(p,10.,.035,aa)+grid(p,100.,.13,aa)+grid(p,1000.,1.,aa));
    if(local.y>0. && r<site.w) c=deck(p,aa,grain,second);
    if(local.y>0. && r>=site.w && abs(p.x)<5. && abs(p.y)<450.) {
        float lane=stripe(abs(p.x)-3.,.09,aa.x);
        c=mix(c,paint,.75*lane);
        c=mix(c,amber,.85*stripe(p.x,.14,aa.x)*step(.4,fract(p.y*.12)));
    }
    // Long shadows from four perimeter markers.
    if(local.y>0. && r<80.) {
        float dz=mod(p.y+site.y,2.*site.y);
        float dx=abs(p.x-sun.x*dz/sun.z)-site.x;
        if(dz < -site.z*sun.z/sun.y) c*=1.-.7*stripe(dx,.36,.05+aa.x);
    }
    if(route.w>0. && local.y>0. && abs(p.x)<14. && r>site.w && abs(p.y)<225.) {
        float dist=length(vec2(abs(p.x)-8.,mod(p.y+6.,12.)-6.));
        c+=lamp*exp(-dist*2.);
    }
    // Sunlit side and cast shadows tie the sheds to the surface.
    if(route.w>0. && local.y>0. && r<(second?900.:230.)) {
        vec3 foot=vec3(p.x,0.,p.y);
        for(int i=0;i<(second?4:3);i++) {
            vec3 q=(buildings[i*2].xyz-foot)/sun;
            vec3 size=buildings[i*2+1].xyz/abs(sun);
            vec3 a=q-size,b=q+size;
            if(max(max(a.x,a.y),a.z)<min(min(b.x,b.y),b.z)) c*=i==3?.58:.32;
        }
    }
    float light=dot(normalize(hit),sun);
    c*=.11+.89*smoothstep(-.01,.17,light);
    return mix(c,vec3(.38,.398,.43),.27*smoothstep(70.,2200.,t)*max(0.,light)*5.);
}

vec3 blastWall(vec3 hit,vec3 extent) {
    vec2 p=vec2(hit.x,hit.y+extent.y);
    float x=abs(p.x);
    float rib=abs(mod(p.x+10.,20.)-10.);
    float seam=abs(mod(p.y+3.,6.)-3.);
    vec3 c=mix(vec3(.19,.22,.24),vec3(.34,.36,.36),hash(floor(p/vec2(20.,6.))));
    if(seam<.17 || rib<1.) c*=.36;
    if(rib<.55) c=vec3(.13,.15,.17);
    if(p.y<6. || hit.y>extent.y-7.)
        c=fract((x+p.y)/12.)<.5?amber:vec3(.065,.074,.08);
    if(abs(x-26.)<2.) c=paint;
    if(abs(x-26.)<1. && fract(p.y/12.)<.42) c=amber;
    // Pad number painted between the two vertical approach stripes.
    vec2 q=vec2(x-10.,hit.y);
    if(abs(q.x)<8. && abs(q.y)<16.) {
        bool stroke=abs(q.y)>12. || abs(q.x)>4.;
        if(p.x>0.) stroke=abs(q.y)>12. || abs(q.y)<2. || (q.y>0.?q.x:-q.x)>4.;
        if(stroke) c=paint;
    }
    if(hit.y>extent.y-2. && rib<2.) c=vec3(1.7,.13,.04);
    return c;
}

vec3 markers(vec3 ro,vec3 d,inout float maxT,vec3 c,bool second) {
    ro.y-=viewZ.w;
    vec3 inv=1./(d+vec3(1.e-9));
    for(int i=0;i<4;++i) {
        vec3 base=vec3((i<2?-1.:1.)*site.x,0.,(i%2==0?-1.:1.)*site.y);
        vec3 centre=base+vec3(0.,site.z*.5,0.);
        vec3 extent=vec3(.28,site.z*.5,.28);
        vec3 t1=(centre-ro-extent)*inv, t2=(centre-ro+extent)*inv;
        vec3 a=min(t1,t2), b=max(t1,t2);
        float t=max(max(a.x,a.y),a.z);
        if(t>0. && t<maxT && t<min(min(b.x,b.y),b.z)) {
            maxT=t;
            float h=ro.y+d.y*t;
            vec3 col=vec3(.105,.13,.16);
            if(h<1.65) col=fract(h*1.7)>.5?amber:col;
            if(h>2.2 && h<3.45) col=paint;
            c=col*(a.x>a.z?.63:.95);
            if(h>site.z-.44) c=lamp*1.5;
        }
        vec3 delta=base+vec3(0.,site.z-.22,0.)-ro;
        float f=length(normalize(delta)-d);
        if(dot(delta,d)<maxT+.65) c+=lamp*.62*exp(-f*length(delta)*1.9);
    }
    if(route.w>0.) {
        for(int i=0;i<(second?4:3);i++) {
            bool tower=i==2;
            vec3 centre=buildings[2*i].xyz;
            vec3 extent=buildings[2*i+1].xyz;
            vec3 a=(centre-ro)*inv-extent*abs(inv);
            vec3 b=(centre-ro)*inv+extent*abs(inv);
            float t=max(max(a.x,a.y),a.z);
            if(t<=0. || t>=maxT || t>min(min(b.x,b.y),b.z)) continue;
            maxT=t;
            vec3 hit=ro+t*d-centre;
            if(i==3) {
                c=t==a.z?blastWall(hit,extent):vec3(.21,.23,.24);
                continue;
            }
            float x=a.z>a.x ? hit.x : hit.z;
            float y=hit.y;
            vec3 wall=mix(vec3(.34,.32,.29),vec3(.14,.16,.17),step(.9,fract(x*.4)));
            if(y<1. && fract((x+4.)/10.)<.8 && !tower) wall=vec3(.085,.097,.11)+.07*fract(y*2.);
            if(abs(y-2.)<.5) wall=amber;
            if(tower && y>8.) wall=vec3(.06,.085,.12);
            if((abs(y-3.6)<.45 || (tower && y>8. && y<10.5)) && fract(x*.55)<.68) wall=vec3(1.,.84,.54);
            if(tower && y>11.35) wall=vec3(1.,.19,.06);
            c=wall*(t==a.y?1.4:a.x>a.z?.93:.74);
        }
    }
    return c;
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

#ifndef VIEW_CHASE
#include "cockpit.glsl"

// The panel bank is fixed to the hull. Coordinates are metres from the
// pilot's eye in the resting view, before the pilot turns their head.
bool flightDeck(vec3 v,inout Panel hit) {
    if(v.z>=0. || v.y>.04 || v.y<1.02*v.z) return false;
    vec3 eyeLocal=cabinEye.xyz;
    vec3 shell=vec3(.19,.23,.25), rubber=vec3(.057,.071,.078);
    housing(hit,eyeLocal,v,vec3(0,-.427,-.938),vec3(1.99,.48,.32),vec2(0),
            vec4(90,32,1100,255),shell);
    housing(hit,eyeLocal,v,vec3(0,-.186,-.91),vec3(2.02,.038,.37),vec2(0),vec4(0),rubber);
    // Left to right: engines, motion, attitude and braking.
    housing(hit,eyeLocal,v,vec3(-.60,-.352,-.789),vec3(.195,.284,.19),vec2(.21,.14),
            vec4(155,501,152,201),shell);
    housing(hit,eyeLocal,v,vec3(-.365,-.376,-.833),vec3(.28,.295,.16),vec2(.12,.14),
            vec4(312,496,197,206),shell);
    housing(hit,eyeLocal,v,vec3(0,-.385,-.865),vec3(.403,.322,.115),vec2(0,.14),
            vec4(515,490,250,211),shell);
    housing(hit,eyeLocal,v,vec3(.333,-.376,-.836),vec3(.233,.292,.165),vec2(-.12,.14),
            vec4(771,501,161,201),shell);
    // Hood placard, fuel gauge and phone cradle.
    housing(hit,eyeLocal,v,vec3(-.612,-.104,-.803),vec3(.326,.179,.143),vec2(.21,.05),
            vec4(111,376,239,124),shell);
    if(cabinEye.w>.5)
        housing(hit,eyeLocal,v,vec3(.34,-.148,-.86),vec3(.241,.113,.12),vec2(-.12,.04),
                vec4(771,425,161,75),rubber);
    if(v.x>-.28*v.z) {
        housing(hit,eyeLocal,v,vec3(.554,-.256,-.756),vec3(.207,.303,.22),vec2(-.30,.18),
                console.w>.5?vec4(0):vec4(950,474,164,246),rubber);
        if(console.w>.5)
            housing(hit,eyeLocal,v,vec3(.518,-.187,-.695),vec3(.187,.348,.055),vec2(-.30,.18),
                    vec4(955,417,154,291),rubber);
        for(int side=-1;side<=1;side+=2) {
            float k=float(side);
            housing(hit,eyeLocal,v,vec3(.512+.102*k,-.194,-.675+.031*k),
                    vec3(.022,.094,.092),vec2(-.30,.18),vec4(0),shell);
        }
    }
    // Glovebox and switch bezels.
    if(v.x>-.52*v.z) {
        housing(hit,eyeLocal,v,vec3(1.027,-.416,-.937),vec3(.348,.422,.27),vec2(0),vec4(0),shell);
        housing(hit,eyeLocal,v,vec3(1.027,-.461,-.932),vec3(.315,.298,.03),vec2(0),vec4(0),rubber);
        housing(hit,eyeLocal,v,vec3(1.027,-.461,-.928),vec3(.293,.274,.02),vec2(0),
                vec4(1124,402,150,136),shell);
    }
    vec3 size=vec3(gloveButton.w,firstButton.w,.025);
    if(v.x>0.) {
        housing(hit,eyeLocal,v,gloveButton.xyz,size,vec2(0),vec4(632,356,132,58),rubber);
    }
    if(v.x<.62*v.z) {
        housing(hit,eyeLocal,v,firstButton.xyz+vec3(0,-2.5*restUp.w,-.006),
                vec3(.148,.36,.035),vec2(0),vec4(0),rubber);
        for(int i=0;i<6;++i)
            housing(hit,eyeLocal,v,firstButton.xyz-vec3(0,float(i)*restUp.w,0),
                    size,vec2(0),vec4(3,150+i*48,84,40),rubber);
    }
    housing(hit,eyeLocal,v,vec3(-.235,-.058,-.90),vec3(.262,.074,.13),
            vec2(0),vec4(780,356,157,58),rubber);
    housing(hit,eyeLocal,v,stripCentre.xyz,vec3(stripArt.zw*stripCentre.w,.115),
            vec2(0),stripArt,rubber);
    if(hit.t>=1.e6) return false;
    vec3 face=panelColor(hit);
    // The atlas coordinates follow each face as the pilot looks around.
    // Warm dust gathers on paint and leaves the bright legends readable.
    if(hit.pixel.x>=0.) {
        vec2 p=hit.pixel;
        float smear=noise(p*.047)*.65+noise(p*.21)*.35;
        float speck=hash(floor(p*1.8));
        float dirt=smoothstep(.34,.81,smear)*(.09+.12*speck)+.12*step(.985,speck);
        if(p.y<287. && p.x>90.) dirt+=.13*smoothstep(85.,125.,abs(p.y-159.));
        else dirt*=.48;
        float surface=1.-smoothstep(.26,.65,max(face.r,max(face.g,face.b)));
        face=mix(face,vec3(.48,.374,.255),dirt*surface);
    }
    // The cases stand proud of the backplate. Shade the narrow gaps
    // behind their edges, even under diffuse cabin light.
    if(hit.pixel.y>=32. && hit.pixel.y<287. && hit.pixel.x>=90.) {
        vec2 p=(eyeLocal+v*hit.t).xy;
        float gap=plate(p-vec2(-.60,-.352),vec2(.096,.14),.015);
        gap=min(gap,plate(p-vec2(-.365,-.376),vec2(.139,.146),.015));
        gap=min(gap,plate(p-vec2(0,-.385),vec2(.2,.16),.015));
        gap=min(gap,plate(p-vec2(.333,-.376),vec2(.116,.145),.015));
        gap=min(gap,plate(p-vec2(.554,-.256),vec2(.101,.15),.015));
        face*=.48+.52*smoothstep(-.008,.042,gap);
    }
    hit.paint=face;
    hit.normal=toShip(hit.normal);
    return true;
}

#else
#include "freighter.glsl"

vec3 shadeExterior(vec3 background,vec3 ray,float distance,vec3 l,vec3 p) {
    if(scene.t>=distance) {
        if(distance<160. && localUp.w>0.) {
            bool shade=blocksLight(p,l,vec3(0,3.,-5.3),vec3(2.9,2.58,5.3));
            for(int i=-1;i<=1;i+=2)
                shade=shade || blocksLight(p,l,vec3(i*4.46,3.18,-5.25),vec3(1.56,1.49,4.));
            if(shade) background*=.36;
        }
        return background;
    }
    vec3 c=scene.c,n=scene.n;
    if(max(c.r,max(c.g,c.b))>1.) return c;
    float key=max(0.,dot(n,l))*localUp.w;
    float reflected=pow(max(0.,dot(reflect(ray,n),l)),26.)*localUp.w;
    vec3 ambient=vec3(.15,.20,.27)+vec3(.20,.21,.22)*localUp.w;
    vec3 result=c*(ambient+vec3(1.,.89,.72)*key)+reflected*vec3(.33,.29,.24);
    for(int i=0;i<4;i++) {
        vec3 delta=padLamps[i].xyz-(p-vec3(0,gear.z,-4.9));
        if(dot(padLamps[i].xyz,padLamps[i].xyz)>0.)
            result+=c*lamp*max(0.,dot(n,normalize(delta)))*32./(18.+dot(delta,delta));
    }
    vec2 nozzle=vec2(abs(p.x)-4.46,p.y-3.18);
    if(p.z<-.80 && p.z>-2.6)
        result+=vec3(.27,.56,.84)*max(0.,drive.x)*exp(-dot(nozzle,nozzle)*1.55);
    float lift=drive.y*exp(-.72*abs(p.y-1.34)-.65*abs(abs(p.x)-3.2));
    result+=vec3(.12,.33,.58)*lift;
    return result;
}

vec3 chaseView(vec3 background,vec3 ray,float distance) {
    // Align the four landing feet with the contact points in the simulation.
    vec3 camera=chase.xyz+vec3(0,gear.z,-4.9);
    frame(camera,ray);
    scene=Hit(distance,background,vec3(0));
    pane=scene;
    paneExit=0.;
    ship(0.,drive.z,false,true,gear.w*(1.-systems.w),drive.x,signals,systems.x);
    vec3 l=shipDirection(normalize(sun));
    vec3 p=camera+ray*scene.t;
    vec3 result=shadeExterior(background,ray,distance,l,p);
    vec3 glow=vec3(0);
    if(pane.t>=scene.t) return result+glow;

    // Light the simplified interior separately. If the ray leaves through
    // a second pane, the scenery or engine beyond it remains visible.
    vec3 transmission=mix(vec3(.84,.92,.95),vec3(.084,.15,.18),systems.z);
    if(scene.t<=paneExit) {
        vec3 fill=vec3(.075,.10,.14)+cabinLight*vec3(.42,.39,.33);
        fill*=.8+.2*scene.n.y;
        result=scene.c*fill+result*(.27-.22*systems.z);
    } else result*=transmission;
    vec3 reflection=reflect(ray,pane.n);
    float horizon=dot(reflection,localUp.xyz);
    float fresnel=.11+.78*pow(clamp(1.+dot(ray,pane.n),0.,1.),3.);
    vec3 sheen=mix(vec3(.46,.55,.60),vec3(.055,.13,.21),smoothstep(-.4,.6,horizon));
    sheen+=vec3(.36,.54,.67)*exp(-abs(horizon)*20.);
    float height=camera.y+ray.y*pane.t;
    sheen+=vec3(.12,.29,.39)*smoothstep(2.6,4.2,height);
    sheen*=.17+.83*localUp.w;
    float glint=pow(max(0.,dot(reflection,l)),140.)*localUp.w;
    return mix((result+glow)*transmission,sheen,fresnel)+vec3(1.,.91,.72)*glint;
}

#endif

void main() {
    vec2 uv=(2.*gl_FragCoord.xy-vec2(viewX.w,viewY.w))/viewY.w;
    uv*=viewY.w/(720.*console.x);
#ifdef VIEW_CHASE
    vec3 offset=chase.xyz;
#else
    vec3 offset=toShip(cabinEye.xyz);
    vec3 ray=normalize(vec3(uv.x,-uv.y,-fittings.w/360.));
    vec3 v=toCabin(ray);
    // Skip the glass, cabin and exterior for rays stopped by an instrument.
    Panel hit=noPanel();
    if(sideStick(v,hit) || flightDeck(v,hit)) {
        color=vec4(shadeCabin(hit,toShip(v)),1.);
        return;
    }
#endif
    vec3 d=normalize(viewZ.xyz+.68*(uv.x*viewX.xyz-uv.y*viewY.xyz));
    // Factoring |eye|^2-R^2 preserves centimetres at pad level.
    float b=dot(eye.xyz,d), k=eye.w*(2.*viewZ.w+eye.w);
    float disc=b*b-k;
    bool visible=b<0. && disc>=0.;
    float t=visible ? k/(-b+sqrt(max(0.,disc))) : 1.e15;
    vec3 c=visible ? ground(d,t) : sky(d);
    if(eye.w<5000. && eye.y>0. && length(eye.xz)<5000.) {
        bool nearB=route.w>0. && eye.z<-.5*route.w;
        if(route.w>0.) c=nearB?markers(eye.xyz,d,t,c,false):markers(atB(eye.xyz),atB(d),t,c,true);
        c=nearB?markers(atB(eye.xyz),atB(d),t,c,true):markers(eye.xyz,d,t,c,false);
    }
    vec3 localRay=shipDirection(d);
    if(t<500. && (systems.x+systems.y+dot(signals,vec4(1.)))>0.) {
        vec3 p=localRay*t+offset;
        c+=exteriorLights(p)*(.3+min(c,vec3(.7)))*(1.-smoothstep(360.,500.,t));
    }
    c*=max(.4,1.-.08*dot(uv,uv));
#ifdef VIEW_CHASE
    c=chaseView(c,localRay,t);
#else
    c=cockpit(c,v);
#endif
    color=vec4(c,1.);
}
