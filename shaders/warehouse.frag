#version 450
#extension GL_GOOGLE_include_directive : require
// The flight deck and the hold use the same rays on either side of the door.
#ifdef VIEW_INTERIOR
#define FACE_BINDING 3
#endif
#ifndef VIEW_WAREHOUSE
#define VIEW_WAREHOUSE 1
#endif
#include "camera.glsl"
#include "drinks.glsl"
#include "instruments.glsl"
#include "cabin-light.glsl"
#include "school.glsl"
layout(location=0) out vec4 color;

vec2 bayPlane() {
    vec2 uv=(2.*gl_FragCoord.xy-vec2(viewX.w,viewY.w))/min(viewY.w,viewX.w*720./1180.);
    return uv/baySettings.x;
}

vec3 bayRay(vec2 uv) {
    return normalize(viewZ.xyz+baySettings.w*(uv.x*viewX.xyz-uv.y*viewY.xyz));
}

#ifdef VIEW_DECK
#include "surface.glsl"
#include "exterior.glsl"
#include "cockpit.glsl"

// A zero distance leaves the cargo aisle visible. Keep the entry plane
// in the depth test so the near side of the door frame always wins.
void main() {
    shipLight=vec2(1);
    vec3 ray=bayRay(bayPlane());
    float entry=0.;
    color=vec4(0);
    if(berthEye.z>passage.w) {
        if(ray.z>=0.) return;
        entry=(passage.w-berthEye.z)/ray.z;
        vec3 q=toShip(cabinEye.xyz)+ray*entry;
        if(abs(q.x)>passage.z || q.y< -1.49 || q.y>.61) return;
    }
    vec3 v=vec3(ray.x,mat2(restUp.y,-restUp.z,restUp.z,restUp.y)*ray.yz);
    vec3 panel;
    float distance;
    bool fitted=cabinFittings(v,panel,distance);
    Panel shell=cabinShell(v,distance);
    if(fitted && distance<shell.t) color=vec4(panel,max(entry,distance));
    else if(shell.t<1.e6) color=vec4(shadeCabin(shell,ray),max(entry,shell.t));
    if(color.a>0.) color.rgb=hudGlass(color.rgb,ray,color.a);
}

#else
#include "terminal.glsl"
#include "depot.glsl"
#ifndef VIEW_FEEDS
#include "player.glsl"
layout(set=2,binding=1) uniform sampler2D feeds;
layout(set=2,binding=2) uniform sampler2D aisleCam;
#endif
#ifdef VIEW_INTERIOR
#include "cockpit.glsl"
#endif
#include "freighter.glsl"
#include "crew.glsl"
#include "receiving.glsl"
#include "central.glsl"

#include "motor-pool.glsl"

void room(vec3 d) {
    if(liftPool.w>0.) motorPool();
    // The training terminal is mounted on the rear wall at both depots.
    if(d.z>0. && inRay(vec3(0,1.77,20.94),vec3(1.25,.75,.08))) {
        block(vec3(0,1.52,20.96),vec3(.46,.30,.04),dark);
        block(vec3(0,1.52,20.91),vec3(.4,.225,.01),navy);
        block(vec3(0,2.26,20.96),vec3(1.24,.17,.04),gold);
    }
    // Intersect the enclosing walls, roof and floor once.
    vec3 farSide=(sign(d)*vec3(16.,6.,21.)+vec3(0.,6.,0.)-ro)*inv;
    float t=min(farSide.x,min(farSide.y,farSide.z));
    if(t>=scene.t) return;
    vec3 p=ro+t*d;
    vec2 q=p.xz;
    vec3 c;
    if(t==farSide.y && d.y<0.) {
        c=vec3(.34,.391,.412)*(.95+.045*hash(floor(q*.5)));
        vec2 seam=abs(fract(q*.5)-.5);
        if(min(seam.x,seam.y)<.003) c*=.51;
        c+=.02*hash(floor(q*85.));
        // Raised expansion strips cross the aisle at the wheel contact samples.
        float joint=abs(mod(p.z-7.+2.,4.)-2.);
        if(joint<.074) {
            c=joint<.05?steel*.68:dark;
            if(joint<.008) c=dark;
        }
        float x=abs(p.x);
        // The forklift lane stops at the warehouse threshold. Ships sharing
        // this bridge can put doors and steps anywhere across the port.
        float threshold=equipment.z+portSize.z;
        if(x<2.35 && p.z<11. && p.z>threshold) {
            c*=.76;
            c=mix(c,gold,stripe(x-2.23,.045));
            c=mix(c,white,stripe(x-1.97,.022));
            if(fract(p.z)>.62 && p.z<1.) c=mix(c,white,stripe(x-1.72,.04));
        }
        c=binMark(c,q-inbound.xz,3);
        if(outbound.y==0.) c=binMark(c,q-outbound.xz,4);
        if(liftPool.w>0.) {
            vec2 space=abs(vec2(x-3.5,p.z-14.89))-vec2(1.38,2.64);
            if(abs(max(space.x,space.y))<.048) c=white;
            if(x>5.9 && x<6.9 && p.z>9. && p.z<15.9 && fract(p.z*1.6)>.53) c=gold;
            if(p.z>17.77 && p.z<20.35 && abs(p.x+2.1)<1.06 && fract(p.z*2.4)>.34) c=white;
            if(p.z>18.8 && p.z<20. && p.x>4.6) c=caution(p.x*2.+p.z);
            c*=.32+.68*smoothstep(.8,1.7,length((yaw(parkedBase.w)*(q-parkedBase.xz))*vec2(1.,.68)));
        }
        if(p.z> -1.75 && p.z<12.25 && x>6.3) {
            float edge=abs(mod(p.z+1.75,3.5)-1.75);
            if(x<8.4 && (edge>1.69 || x<6.37)) c=white;
            c*=1.-.53*smoothstep(6.45,7.4,x);
        }
        if(p.z< -2.3 && x>3.4 && x<7.35) c*=.55;
        if(x>8.8 && x<9.4) c=caution(p.z*1.2+x);
        if(abs(p.z-(liftPool.w>0.?17.65:14.8))<.08) c=gold;
        c*=.72+.28*smoothstep(-10.,-6.,p.z);
        c*=.68+.32*(1.-smoothstep(7.,9.6,x));
        vec2 v=yaw(truck.w)*(q-truck.xz);
        c*=.27+.73*smoothstep(.8,1.7,length(v*vec2(1.,.68)));
        for(int i=0;i<int(cargoCount.x);++i)
            c*=.44+.56*smoothstep(.67,1.52,length(q-skids[2*i].xz));

    } else if(t==farSide.y) {
        c=dark;
        if(abs(fract(p.z/4.)-.5)<.05) c=steel;
        if(abs(fract(p.x/5.)-.5)<.015) c=steel*.75;
    } else {
        float u=t==farSide.x?p.z:p.x;
        c=steel*(.56+.12*step(.25,fract(u*3.)));
        if(p.y<3.) c*=.5;
        if(abs(p.y-3.)<.22) c=orange;
        if(abs(mod(p.y,2.94)-.04)<.04) c*=.52;
        if(abs(p.y-9.7)<.13) c=light;
        if(abs(fract(u*.2)-.5)<.046) c=dark;
    }
    scene=Hit(t,c,-sign(d)*step(farSide,vec3(t)));
}

const float lampX=3.6,lampY=10.6;
void loadingBridge() {
    float w=portSize.x,h=portSize.y,halfZ=bridgeSpan()*.5;
    float wall=equipment.z+portSize.z,z=wall-halfZ;
    // Rays outside the opening only need the three fixed wall panels.
    box(vec3(0.,6.+h*.5,wall-.18),vec3(16.,6.-h*.5,.18),steel,3);
    for(int k=-1;k<=1;k+=2) {
        float side=float(k);
        box(vec3(side*(8.+w*.5),h*.5,wall-.18),vec3(8.-w*.5,h*.5,.18),steel,3);
    }
    if(!inRay(vec3(0,h*.5,z),vec3(w+.46,h*.5+.5,halfZ+.3))) return;
    // The moving shutter seals the ship end. The warehouse end stays open.
    float gate=shutterCentre(wall),leaf=.5*shutterDrop();
    if(leaf>0.) {
        float previous=scene.t;
        box(vec3(0,h-leaf,gate),vec3(w,leaf,shutterHalfDepth),steel,0);
        if(scene.t<previous) scene.c=shutterPaint((ro+dir*scene.t).xy);
    }
    box(vec3(0,h-.064,gate),vec3(w,.064,.102),steel,0);
    box(vec3(0,.006,gate),vec3(w,.006,.104),dark,0);
    box(vec3(0.,h+.24,wall+.10),vec3(w+.45,.24,.17),gold,2);
    box(vec3(0.,h+.038,z),vec3(w,.038,halfZ),dark,0);
    box(vec3(0.,.008,wall),vec3(w,.008,.105),gold,2);
    for(int k=-1;k<=1;k+=2) {
        float side=float(k);
        box(vec3(side*(w+.21),h*.5,wall+.082),vec3(.21,h*.5,.13),dark,0);
        box(vec3(side*(w+.21),1.15,wall+.16),vec3(.22,1.15,.11),gold,2);
        box(vec3(side*(w+.21),3.22,wall+.21),vec3(.064,.74,.02),green,0);
        box(vec3(side*(w-.034),h*.5,gate),vec3(.034,h*.5,.102),steel,0);
        box(vec3(side*(w+.05),h*.5,z),vec3(.05,h*.5,halfZ),dark,0);
        box(vec3(side*(w-.07),.14,z),vec3(.07,.14,halfZ),gold,0);
        box(vec3(side*(w-.06),1.04,z),vec3(.06,.065,halfZ),steel,0);
        box(vec3(side*1.94,h-.105,z),vec3(.14,.04,halfZ-.14),light,0);
    }
    for(int j=0;j<=bridgeSections;j++) {
        float t=wall-float(j)*bridgeSpan()/float(bridgeSections);
        box(vec3(0,h-.04,t),vec3(w,.04,.045),steel,0);
        for(int k=-1;k<=1;k+=2)
            box(vec3(k*(w-.04),h*.5,t),vec3(.04,h*.5,.045),steel,0);
    }
}

// A pair of suspended high bays every eight metres along the aisle.
void hangar() {
    for(int k=-1;k<=1;k+=2) {
        float x=float(k)*lampX;
        if(!inRay(vec3(x,11.,0),vec3(.7,.7,21.))) continue;
        box(vec3(x,11.48,0),vec3(.086,.12,20.9),steel,0);
        for(int j=-2;j<=2;++j) {
            float z=8.*float(j);
            box(vec3(x,11.12,z),vec3(.046,.4,.046),dark,0);
            box(vec3(x,lampY+.14,z),vec3(.63,.15,1.49),steel,0);
            box(vec3(x,lampY,z),vec3(.52,.035,1.37),light,0);
        }
    }
    // Service wall and guard rail behind the staging lanes.
    for(int i=0;i<2;i++) {
        float k=i==0?-1.:1.;
        if(!inRay(vec3(k*10.6,6.,0.),vec3(3.8,6.,21.))) continue;
        for(int j=0;j<6;j++) {
            float z=float(j)*5.-10.;
            if(!inRay(vec3(k*10.6,6.,z),vec3(3.6,6.,2.5))) continue;
            box(vec3(k*10.24,3.25,z),vec3(.14,3.25,2.51),steel*.65,1);
            box(vec3(k*9.97,3.25,z-2.37),vec3(.19,3.25,.13),steel,0);
            box(vec3(k*9.98,2.55,z),vec3(.08,.17,2.5),orange,0);
            box(vec3(k*9.84,4.72,z),vec3(.11,.13,2.5),dark,0);
            box(vec3(k*13.9,6.,z),vec3(.31,6.,.33),steel,0);
            box(vec3(k*10.6,7.,z),vec3(3.35,.28,.24),gold,0);
            box(vec3(k*8.,6.72,z),vec3(.79,.11,.18),dark,0);
            box(vec3(k*8.,6.59,z),vec3(.70,.04,.14),vec3(1.6,.68,.18),0);
        }
        box(vec3(k*8.3,7.38,0.),vec3(.08,.19,20.),dark,0);
        box(vec3(k*9.5,.27,2.5),vec3(.085,.27,14.6),gold,0);
    }
    // The wall spans the room. The bridge extends from the wall to the sill.
    if(inRay(vec3(0,6.,equipment.z+portSize.z*.5),vec3(16.1,6.2,portSize.z*.5+.45)))
        loadingBridge();
    plate(vec3(0,4.58,equipment.z+portSize.z+.31),vec2(1.48,.20),legend(0));
    storageRows();
    aisleSign(inbound.xyz,3);
    if(outbound.y>0.) {
        plate(vec3(0,5.08,equipment.z+portSize.z+.34),vec2(2.15,.24),legend(10));
    } else aisleSign(outbound.xyz,4);
    receiving();
    cellBay(socket.xyz,2,socket.w>.5);
    plate(socket.xyz+vec3(0,.56,.055),vec2(.47,.081),legend(5));
}

void gasRack(float remaining) {
    // Five cylinders behind the steel straps. A burst disk exposes a
    // red flag and the sight gauge on both ends falls as the rack vents.
    vec3 origin=ro,ray=dir;
    float before=scene.t;
    frame(origin.xzy,ray.xzy);
    for(int i=-2;i<=2;i++) {
        vec3 top=vec3(.35*i,0,1.39);
        tube(top,.163,0.,1.13,vec3(.79,.105,.035));
        tube(top+vec3(0,0,.08),.092,0.,.14,steel);
        tube(top+vec3(0,0,.09),.065,0.,.1,gold);
    }
    tube(vec3(0,0,1.599),.109,.044,.07,gold);
    if(scene.t<before) scene.n=scene.n.xzy;
    frame(origin,ray);
    for(int k=-1;k<=1;k+=2) {
        float z=.64*k;
        box(vec3(0,.49,z),vec3(.94,.083,.041),steel,2);
        box(vec3(0,1.37,z),vec3(.94,.066,.041),steel,0);
        box(vec3(-.51,.96,z),vec3(.12,.30,.04),dark,0);
        float fill=remaining<0.?1.:remaining;
        box(vec3(-.51,.75+.22*fill,z*1.08),vec3(.067,.01+.22*fill,.016),teal*2.,0);
        box(vec3(-.51,.696,z*1.08),vec3(.09,.036,.019),remaining<0.?white:red,0);
        float last=scene.t;
        box(vec3(.51,.97,z),vec3(.166,.18,.052),dark,0);
        if(scene.t<last && abs(scene.n.z)>.98) {
            vec2 q=(ro+dir*scene.t).xy-vec2(.51,.97);
            float r=abs(q.x)+abs(q.y);
            if(r<.16) scene.c=r>.14?white:vec3(.035,.59,.26);
            if(abs(q.x)<.085 && abs(q.y)<.03) scene.c=dark;
        }
    }
}

void pallet(vec4 info) {
    int index=int(info.y),kind=int(info.z);
    box(vec3(0,.22,0),vec3(1.02,.04,.71),steel,0);
    if(kind==1) gasRack(info.w);
    else {
        vec3 tint=kind==2?steel:kind==3?white:kind==4?orange:teal;
        box(vec3(0,.89,0),vec3(.97,.63,.68),tint,1);
    }
    box(vec3(0,1.52,0),vec3(1.01,.058,.715),kind==1?dark:white,0);
    for(int k=-1;k<=1;k+=2) {
        box(vec3(0,1.02,k*.695),vec3(.366,.245,.014),dark,0);
        float last=scene.t;
        box(vec3(0,1.02,k*.718),vec3(.34,.226,.008),white,0);
        if(scene.t<last && abs(scene.n.z)>.98) {
            vec2 q=(ro+dir*scene.t).xy-vec2(0,1.02);
            scene.c=printAt(q*vec2(k/.68,-1./.452)+.5,form(index));
        }
        box(vec3(0,1.263,k*.712),vec3(.36,.015,.02),gold,0);
    }
    for(int i=-1;i<=1;i++) {
        float x=float(i);
        // Hollow fork pockets are part of the frame. The feet carry a
        // continuous locking flange down each side of the crate.
        box(vec3(x*.9,.09,0),vec3(.09,.09,.70),steel,0);
        box(vec3(x*.9,.023,0),vec3(.12,.02,.72),dark,0);
        for(int j=-1;j<=1;j+=2) {
            box(vec3(x*.9,.104,.704*j),vec3(.089,.071,.011),gold,0);
            box(vec3(x*.9,.11,.717*j),vec3(.054,.036,.004),dark,0);
        }
        if(i==0) continue;
        box(vec3(x*.72,.9,0),vec3(.06,.69,.73),gold,0);
        if(kind==1) {
            box(vec3(x*.94,1.37,0),vec3(.05,.066,.71),steel,0);
            box(vec3(x*.94,.49,0),vec3(.05,.083,.71),steel,2);
        } else box(vec3(x*.94,.91,0),vec3(.05,.63,.71),dark,0);
    }
}

// Finite cylinder along the axle. Use the nearer of the two outside faces.
void wheel(vec4 hub,float spin) {
    vec3 o=ro-hub.xyz,ray=dir;
    mat2 steer=yaw(hub.w);
    o.xz=steer*o.xz;
    ray.xz=steer*ray.xz;
    float a=dot(ray.yz,ray.yz), b=dot(o.yz,ray.yz);
    float disc=b*b-a*(dot(o.yz,o.yz)-running.y*running.y);
    if(disc<0.) return;
    float invX=1./(ray.x+1.e-8);
    float nearX=-o.x*invX-.15*abs(invX);
    float farX=-o.x*invX+.15*abs(invX);
    float nearR=(-b-sqrt(disc))/max(.000001,a);
    float farR=(-b+sqrt(disc))/max(.000001,a);
    float t=max(nearX,nearR);
    if(t<.005 || t>scene.t || t>min(farX,farR)) return;
    vec3 p=o+t*ray;
    float rotation=atan(p.y,p.z)-spin;
    vec3 c=dark*.55;
    if(t==nearX) {
        float r=length(p.yz);
        if(r<.30) c=dark;
        if(r>.30 && r<.355 && cos(rotation)>.985) c=white*.65;
        if(r<.265) c=steel;
        if(r<.225) c=gold;
        float angle=rotation*1.27323954;
        if(length(vec2(r-.192,(fract(angle+.5)-.5)*.14))<.022) c=dark;
        if(r<.17) c=dark;
        if(r<.085) c=gold;
    } else {
        c*=.62+.48*step(.24,fract(rotation*5.729578+abs(p.x)*2.));
        if(abs(p.x)<.01 || abs(abs(p.x)-.09)<.01) c*=.4;
    }
    vec3 normal=t==nearX?vec3(sign(p.x),0,0):normalize(vec3(0,p.yz));
    normal.xz=transpose(steer)*normal.xz;
    scene=Hit(t,c,normal);
}

void operatorSeat() {
    // Suspended cushion, bolsters, backrest and a belt buckle.
    box(vec3(0,1.215,.38),vec3(.25,.12,.22),steel,6);
    box(vec3(0,1.35,.36),vec3(.321,.073,.26),dark,0);
    box(vec3(0,1.654,.659),vec3(.314,.337,.074),dark,0);
    for(int i=-1;i<=1;i+=2) {
        float x=.286*float(i);
        box(vec3(x,1.41,.36),vec3(.034,.044,.231),steel*.48,0);
        box(vec3(x,1.72,.595),vec3(.038,.235,.037),steel*.48,0);
    }
    for(int j=0;j<5;++j)
        box(vec3(0,1.52+.09*float(j),.58),vec3(.24,.037,.014),steel*.40,0);
    box(vec3(.32,1.464,.463),vec3(.032,.058,.041),red,0);
    // Hydraulic lever beside the right knee.
    float dz=-.09*tools.x;
    box(vec3(.343,1.28,-.06),vec3(.073,.15,.086),dark,0);
    box(vec3(.343,1.51,-.06+dz*.5),vec3(.014,.098,.016+abs(dz)*.5),steel,0);
    box(vec3(.343,1.62,-.06+dz),vec3(.037,.036,.037),gold,0);
}

void steeringWheel() {
    vec3 centre=vec3(-.168,1.63,-.20);
    vec3 normal=vec3(0,.6,.8);
    float t=dot(centre-ro,normal)/(dot(dir,normal)+1.e-8);
    if(t<.005 || t>=scene.t) return;
    vec3 p=ro+t*dir-centre;
    vec2 q=vec2(p.x,dot(p,vec3(0,.8,-.6)));
    q=yaw(-running.z*2.1)*q;
    float r=length(q);
    if(abs(r-.175)<.019) {
        float u=(r-.175)/.019;
        scene=Hit(t,q.y>.17 && abs(q.x)<.018?gold:dark*(.52+sqrt(max(0.,1.-u*u)))+.06*stripe(u-.42,.09),normal);
    } else if(r<.16 && (r<.045 || abs(q.y)<.014 || (q.y<0. && abs(q.x)<.012))) {
        scene=Hit(t,r<.036?dark:steel*.56,normal);
    }
}

// Rotation about the supporting tyres applies to the rigid assembly.
// Only the cab has an additional small suspension deflection.
vec3 tip(vec3 v,float signW) {
    vec3 q=truckTip.xyz;
    return v+2.*cross(q,cross(q,v)+signW*truckTip.w*v);
}

vec3 tilt(vec3 v,float signW) {
    vec3 q=chassisTilt.xyz;
    return v+2.*cross(q,cross(q,v)+signW*chassisTilt.w*v);
}

vec3 sprungOrigin(vec3 p) {
    return tilt(p-vec3(0,running.x,0),-1.);
}

void chassis(bool cab) {
    if(inRay(vec3(0,1.55,.31),vec3(.45,.5,.54))) operatorSeat();
    steeringWheel();
    box(vec3(-.168,1.27,-.26),vec3(.04,.32,.052),dark,0);
    if(inRay(vec3(0,.66,0),vec3(.87,.52,1.14))) {
        // The narrow frame clears the rear tyres at full steering lock.
        box(vec3(0,.49,0),vec3(.395,.33,1.12),dark,0);
        box(vec3(0,.53,-.47),vec3(.61,.29,.65),dark,0);
        box(vec3(0,.895,.19),vec3(.86,.084,.9),gold,6);
        box(vec3(0,1.041,.61),vec3(.85,.125,.52),gold,6);
        box(vec3(0,.74,-.19),vec3(.83,.102,.415),gold,6);
    }
    for(int i=-1;i<=1;i+=2)
        box(vec3(.77*i,2.,-.82),vec3(.046,.61,.052),dark,0);
    if(inRay(vec3(0,2.65,0),vec3(.86,.14,1.02))) {
        // Open overhead guard. Leave a clear sight line through the slats.
        for(int i=-1;i<=1;i+=2) {
            float k=float(i);
            box(vec3(.78*k,2.60,0),vec3(.071,.081,.99),gold,0);
            box(vec3(0,2.60,.91*k),vec3(.76,.081,.079),gold,0);
            box(vec3(.62*k,2.68,-.89),vec3(.137,.095,.099),dark,0);
            box(vec3(.62*k,2.68,-.995),vec3(.105,.055,.013),light,0);
        }
        if(inRay(vec3(0,2.62,0),vec3(.63,.05,.87))) {
            for(int i=-3;i<=3;++i)
                box(vec3(float(i)*.197,2.62,0),vec3(.026,.04,.86),steel,0);
        }
        box(vec3(0,2.60,.65),vec3(.71,.056,.12),gold,0);
    }
    box(vec3(0,.975,-.24),vec3(.72,.014,.445),dark,0);
    if(!cab) {
        // Cast counterweight, recessed cooling grille and a steel towing eye.
        box(vec3(0,1.,.93),vec3(.898,.17,.48),gold,6);
        box(vec3(0,.565,1.27),vec3(.84,.285,.14),gold,6);
        box(vec3(0,1.18,.93),vec3(.885,.065,.465),steel,6);
        box(vec3(0,.84,1.41),vec3(.48,.21,.033),dark,9);
        box(vec3(0,.38,1.29),vec3(.86,.103,.16),dark,6);
        box(vec3(0,.405,1.461),vec3(.63,.049,.012),gold,2);
        box(vec3(0,.50,1.489),vec3(.135,.099,.078),steel,0);
        box(vec3(0,.50,1.57),vec3(.084,.045,.008),dark,0);
        box(vec3(0,2.70,.65),vec3(.125,.046,.109),dark,6);
        box(vec3(0,2.81,.65),vec3(.092,.091,.084),vec3(1.65,.53,.035),6);
    }
    if(inRay(vec3(0,1.56,-.68),vec3(.64,.46,.23))) {
        // Fixed steel brackets behind the cab instruments.
        box(vec3(-.59,1.58,-.51),vec3(.034,.42,.04),steel,0);
        box(vec3(.58,1.42,-.48),vec3(.038,.30,.04),steel,0);
        box(vec3(-.59,1.85,-.70),vec3(.036,.034,.19),dark,0);
        box(vec3(.58,1.58,-.70),vec3(.038,.034,.19),dark,0);
    }
    for(int i=0;i<2;i++) {
        float k=i==0?-1.:1.;
        if(!cab) {
            box(vec3(k*.595,.94,1.40),vec3(.092,.16,.035),dark,0);
            box(vec3(k*.595,1.,1.447),vec3(.065,.059,.021),mix(red*.3,red,baySettings.y),0);
            box(vec3(k*.595,.87,1.447),vec3(.065,.041,.021),running.w<-.015?light:white,0);
            box(vec3(k*.872,.883,-.72),vec3(.126,.06,.46),steel,0);
            box(vec3(k*.868,.38,-.02),vec3(.14,.052,.293),steel,0);
            box(vec3(k*.872,1.03,.06),vec3(.048,.14,.36),gold,0);
        }
        box(vec3(k*.76,1.79,.86),vec3(.06,.76,.06),dark,0);
        box(vec3(k*.58,1.20,-.51),vec3(.076,.02,.096),steel,0);
    }
}

void vehicle(bool cab,bool parked) {
    vec3 origin=ro, ray=dir;
    float previous=scene.t;
    if(!parked) frame(sprungOrigin(origin),tilt(ray,-1.));
    chassis(cab);
    if(!parked && scene.t<previous) scene.n=tilt(scene.n,1.);
    frame(origin,ray);
    if(!cab) {
        for(int i=0;i<4;++i) wheel(parked?vec4(hubs[i].x,.38,hubs[i].z,0):hubs[i],parked?0.:spins[i]);
        if(parked) {
            // An unattended truck keeps the cab hardware with its screens asleep.
            box(monitorFront.xyz,vec3(.165,.20,.065),dark,6);
            box(vec3(.515,1.64,-.34),vec3(.175,.13,.084),gold,6);
            box(vec3(.515,1.64,-.25),vec3(.14,.095,.012),dark,0);
            box(vec3(.55,1.945,-.43),vec3(.09,.13,.02),steel,0);
        }
        box(vec3(0,.87,1.46),vec3(.138,.119,.035),steel,0);
        box(vec3(0,.87,1.502),vec3(.093,.078,.012),dark,0);
        float clip=parked?boost.w:boost.z;
        if(clip>=0.) booster(vec3(0,.87,1.59),clip);
        if(liftPool.w>0.) {
            plate(vec3(.426,.565,1.417),vec2(.178,.064),vec4(1522,parked?321.:286.,106,33));
        }
        float pack=parked?liftPool.y:liftPool.z;
        for(int j=0;j<8;j++)
            box(vec3((float(j)-3.5)*.066,1.13,1.42),vec3(.025,.022,.012),float(j)<8.*pack?green:dark,0);
        for(int i=0;i<2;++i) {
            vec3 mid=.5*(hubs[2*i].xyz+hubs[2*i+1].xyz);
            box(mid,vec3(.81,.08,.08),steel,0);
        }
    }
    // The mast follows the axles and carries the upper camera.
    float lift=parked?liftPool.x:equipment.x;
    box(vec3(0,lift+2.85,-.96),vec3(.74,.05,.045),steel,0);
    box(vec3(0,lift+2.85,-.96),vec3(.095,.065,.08),dark,0);
    box(vec3(0,lift+.24,-1.1),vec3(.75,.065,.08),gold,0);
    box(vec3(-.46,lift-.04,-equipment.w-1.01),vec3(.033,.028,.006),dark,0);
    for(int i=0;i<2;i++) {
        float k=i==0?-1.:1.;
        if(inRay(vec3(k*.64,2.6,-.96),vec3(.17,2.7,.17))) {
            box(vec3(k*.69,lift+1.54,-.96),vec3(.054,1.31,.054),steel,0);
            box(vec3(k*.69,1.44,-.96),vec3(.095,1.42,.11),dark,0);
            // Sliding chrome piston, ram, return hose and orange retaining bands.
            box(vec3(k*.54,2.26+lift*.5,-.96),vec3(.032,.59+lift*.5,.036),white*.79,0);
            box(vec3(k*.54,.94,-.96),vec3(.056,.78,.061),steel*.67,0);
            box(vec3(k*.54,1.71,-.96),vec3(.062,.057,.068),gold,0);
            box(vec3(k*.615,1.41,-.906),vec3(.016,1.26,.016),dark,0);
            box(vec3(k*.613,1.74,-.902),vec3(.019,.037,.02),orange,0);
            box(vec3(k*.72,2.13,-.835),vec3(.035,.55,.028),gold,2);
        }
        if(!inRay(vec3(k*.46,lift+.28,-2.),vec3(.1,.37,1.25))) continue;
        box(vec3(k*.46,lift+.28,-1.16),vec3(.085,.34,.068),steel,0);
        box(vec3(k*.46,lift-.04,-equipment.w),vec3(.091,.04,1.0),steel,0);
        box(vec3(k*.46,lift-.038,-equipment.w-.93),vec3(.093,.039,.08),gold,0);
    }
}

Panel liftCab(vec3 origin,vec3 ray) {
    origin=tip(origin,-1.);
    ray=tip(ray,-1.);
    origin.xz=yaw(truck.w)*origin.xz;
    ray.xz=yaw(truck.w)*ray.xz;
    origin=sprungOrigin(origin);
    ray=tilt(ray,-1.);
    Panel hit=noPanel();
    housing(hit,origin,ray,monitorFront.xyz,vec3(monitorFront.w,monitorNormal.w,.092),
            monitorNormal.xy,vec4(1645,10,330,386),steel);
    housing(hit,origin,ray,vec3(.515,1.642,-.337),vec3(.316,.247,.113),
            vec2(-.36,.34),vec4(1645,400,284,208),gold);
    // Clamp the same handset above the truck instruments. The contacts
    // stay on the bracket when the operator takes the phone away.
    vec3 mount=vec3(.551,1.961,-.424);
    vec2 face=vec2(-.55,.22);
    housing(hit,origin,ray,vec3(.58,1.806,-.49),vec3(.054,.41,.06),vec2(0),vec4(0),steel);
    housing(hit,origin,ray,mount,vec3(.168,.254,.055),face,
            cargoCount.w>.5?vec4(0):vec4(950,474,164,246),dark);
    if(cargoCount.w>.5)
        housing(hit,origin,ray,mount+vec3(-.022,.009,.04),vec3(.158,.298,.04),face,
                vec4(955,417,154,291),dark);
    for(int i=-1;i<=1;i+=2)
        housing(hit,origin,ray,mount+float(i)*vec3(.079,0,.043)+vec3(-.022,0,.049),
                vec3(.022,.065,.074),face,vec4(0),steel);
    return hit;
}

float softNoise(vec2 p) {
    vec2 i=floor(p),f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),
               mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}

// Trace the expanding spray only inside its bounds and in front of
// the nearest surface. Use the pressure drop as the animation clock.
vec3 gasMist(vec3 c,vec3 eye,vec3 ray,float depth) {
    if(cargoCount.y==0.) return c;
    for(int j=1;j<=2;j++) {
        int index=int(cargoCount[j])-1;
        if(index<0) break;
        vec4 pose=skids[index*2],info=skids[index*2+1];
        vec3 o=eye-pose.xyz,r=ray;
        if(index+1==int(truckBase.w)) { o=tip(o,-1.); r=tip(r,-1.); }
        if(index+1==int(post[1].w)) { o=parkedTilt(o,-1.); r=parkedTilt(r,-1.); }
        o.y-=1.599;
        vec3 centre=o-vec3(0,1.1,0);
        float mid=-dot(centre,r),span=1.85-dot(centre,centre)+mid*mid;
        if(span<=0.) continue;
        float lo=max(0.,mid-sqrt(span)),hi=min(depth,mid+sqrt(span));
        if(lo>=hi) continue;
        float pressure=info.w,travel=17.*(1.-pressure);
        float reach=min(2.25,travel*3.)*sqrt(pressure);
        float stepSize=(hi-lo)/18.,density=0.;
        for(int k=0;k<18;k++) {
            vec3 p=o+r*(lo+(float(k)+.5)*stepSize);
            if(p.y<=0. || p.y>=reach) continue;
            vec2 drift=vec2(pose.w,info.x);
            vec2 q=p.xz-drift*p.y*.19;
            float radius=.048+.26*p.y;
            float r=length(q)/radius;
            if(r>1.6) continue;
            vec2 flow=vec2(dot(q,drift)+.59*q.x-.36*q.y,p.y-travel);
            float ripple=softNoise(flow*5.4)+.46*softNoise(flow.yx*13.);
            float edge=1.-smoothstep(.08,.55+.73*ripple,r);
            density+=edge*(.36+ripple)*(1.-smoothstep(.25*reach,reach,p.y))/radius;
        }
        c=mix(c,vec3(.85,.92,1.),1.-exp(-density*stepSize*sqrt(pressure)*1.45));
    }
    return c;
}

// Shadow ray to a broad fixture. Soften the outline as the gap between
// the casting object and the receiving surface grows.
float visibility(vec3 o,vec3 ray,vec3 halfSize) {
    vec3 invRay=1./(ray+1.e-7);
    vec3 mid=-o*invRay,span=halfSize*abs(invRay);
    vec3 a=mid-span,b=mid+span;
    float nearT=max(a.x,max(a.y,a.z)),farT=min(b.x,min(b.y,b.z));
    if(nearT<0. || nearT>=1.) return 1.;
    float width=.003+.11*nearT;
    return smoothstep(-width,width,nearT-farT);
}

vec3 local(vec3 v,float angle) {
    v.xz=yaw(angle)*v.xz;
    return v;
}

float shadow(vec3 p,vec3 ray) {
    vec3 vehiclePos=local(tip(p-truckBase.xyz,-1.),truck.w),v=local(tip(ray,-1.),truck.w);
    float amount=visibility(vehiclePos-vec3(0,.66,0),v,vec3(.84,.5,1.1));
    amount*=visibility(vehiclePos-vec3(0,2.6,0),v,vec3(.85,.1,.99));
    if(liftPool.w>0.) {
        vec3 q=local(parkedTilt(p-parkedBase.xyz,-1.),parkedBase.w),r=local(parkedTilt(ray,-1.),parkedBase.w);
        amount*=visibility(q-vec3(0,.66,0),r,vec3(.84,.5,1.1));
        amount*=visibility(q-vec3(0,2.6,0),r,vec3(.85,.1,.99));
    }
    for(int i=0;i<int(cargoCount.x);++i) {
        vec4 pose=skids[2*i];
        vec3 q=p-pose.xyz,r=ray;
        if(i+1==int(truckBase.w)) { q=tip(q,-1.); r=tip(r,-1.); }
        if(i+1==int(post[1].w)) { q=parkedTilt(q,-1.); r=parkedTilt(r,-1.); }
        q.y-=.85;
        if(q.y>1. || dot(q.xz,q.xz)>16.) continue;
        float sn=skids[2*i+1].x;
        mat2 m=mat2(pose.w,-sn,sn,pose.w);
        amount*=visibility(vec3(m*q.xz,q.y),vec3(m*r.xz,r.y),vec3(1.,.71,.72));
    }
    float h=equipment.z;
    if(p.z<h+3.) {
        amount*=visibility(p-vec3(0,5.05,h-3.),ray,vec3(2.79,.58,2.8));
        amount*=visibility(p-vec3(0,3.36,h-6.),ray,vec3(3.,2.53,2.9));
        for(int k=-1;k<=1;k+=2)
            amount*=visibility(p-vec3(4.46*k,3.18,h-4.9),ray,vec3(1.63,1.56,3.8));
    }
    return amount;
}

// Scuffed concrete spreads a lamp's reflection along the viewing direction.
vec3 pool(vec3 delta,vec3 n,vec3 view,vec3 paint,float polish) {
    vec3 l=normalize(delta);
    float diffuse=max(0.,dot(n,l));
    vec3 h=normalize(l+view);
    float spec=pow(max(0.,dot(n,h)),mix(32.,150.,polish));
    float rim=pow(1.-max(0.,dot(n,view)),3.);
    return paint*diffuse+(.09+.42*rim)*spec*(.6+polish);
}

float vehicleDepth;
vec3 illuminate(vec3 origin,vec3 d) {
    vec3 p=origin+d*scene.t,n=scene.n,paint=scene.c;
    if(schoolWorld>0. && scene.t!=vehicleDepth) {
        vec3 c=meshSurface(p,n,paint,scene.t);
        if(n.y>.99 && p.y<.03) {
            vec2 q=abs(p.xz-inbound.xz)-vec2(1.3,1.16);
            c+=targetInk*traceLine(max(q.x,q.y),.072,scene.t*.0018);
        }
        return c;
    }
    if(n.z<-.99 && abs(p.x)<.41 && abs(p.z-20.90)<.001) {
        vec2 uv=.5-(p.xy-vec2(0,1.52))/vec2(.8,.45);
        return printAt(uv,tools.w<0.?vec4(0,0,1120,630):vec4(0,720,480,270));
    }
    if(n.z<-.99 && abs(p.x)<1.25 && abs(p.z-20.92)<.001 && p.y>2.)
        return printAt(.5-(p.xy-vec2(0,2.26))/vec2(2.48,.34),vec4(0,996,600,82));
    bool floorHit=p.y<.001;
    bool emissive=max(paint.r,max(paint.g,paint.b))>1.;
    float polish=.35;
    if(floorHit) {
        polish=.28+.48*softNoise(p.xz*vec2(1.4,3.))+.24*hash(floor(p.xz*150.));
        paint*=.45+.18*polish;
        n=normalize(vec3(.035*(softNoise(p.xz*12.)-.5),1.,.025*(polish-.6)));
    }
    vec3 c=paint*vec3(.22,.29,.38)*(.87+.28*n.y);
    vec3 cool=vec3(.73,.89,1.),warm=vec3(1.,.44,.14);
    if(liftPool.w>0. && p.z>14.) {
        vec3 task=vec3(clamp(p.x,5.7,9.),2.42,19.72)-p;
        vec3 rail=vec3(clamp(p.x,-2.,2.),4.65,16.34)-p;
        c+=smoothstep(14.,17.,p.z)*cool*pool(task,n,-d,paint,polish)*2.3/(1.+dot(task,task)*.77);
        c+=smoothstep(14.,17.,p.z)*cool*pool(rail,n,-d,paint,polish)*2.1/(1.+dot(rail,rail)*.16);
    }
    // Only the closest rows contribute. The beam fades before the next
    // row enters range, so there is no change of brightness at a boundary.
    float row=round(p.z/8.);
    for(int k=-1;k<=1;k+=2) {
        float side=float(k);
        for(int j=-1;j<=1;++j) {
            float z=8.*(row+float(j));
            if(abs(z)>16.) continue;
            vec3 delta=vec3(side*lampX,lampY,z)-p;
            if(delta.y<=0.) continue;
            float cone=smoothstep(.73,.995,normalize(delta).y);
            if(cone<=0.) continue;
            float intensity=cone*.82/(.32+dot(delta,delta)*.008);
            float lit=shadow(p+n*.018,delta);
            c+=cool*pool(delta,n,-d,paint,polish)*intensity*lit;
        }
        // Warm service lights along the container racks.
        vec3 sideLamp=vec3(8.*side,6.59,clamp(round(p.z/5.),-2.,3.)*5.)-p;
        float falloff=1./(1.+dot(sideLamp,sideLamp)*.087);
        c+=warm*pool(sideLamp,n,-d,paint,polish)*falloff*1.8;
        vec3 strip=vec3(1.94*side,portSize.y-.11,equipment.z+portSize.z-bridgeSpan()*.5)-p;
        if(strip.y>0.) c+=cool*pool(strip,n,-d,paint,polish)*1.4/(1.+dot(strip,strip)*.23);
    }
    if(p.z<equipment.z && p.z>equipment.z-10.4 && abs(p.x)<2.83 && p.y>1.) {
        float z=clamp(round((equipment.z-p.z-1.23)/1.53),0.,4.);
        vec3 lamp=vec3(sign(p.x)*2.15,3.64,equipment.z-1.23-z*1.53)-p;
        c+=cool*pool(lamp,n,-d,paint,polish)*1.7/(1.+dot(lamp,lamp)*.29);
        c+=paint*vec3(.33,.31,.26);
    }
    vec3 work=vec3(0,4.87,equipment.z+.13)-p;
    c+=cool*pool(work,n,-d,paint,polish)*2.1/(1.+dot(work,work)*.23);
    vec3 latch=vec3(0,2.85,equipment.z-2.75)-p;
    c+=(accessState.w>.5?green:warm)*pool(latch,n,-d,paint,polish)*1.2/(1.+dot(latch,latch)*.45);
    // A small shrouded work light illuminates the engraved controls.
    vec3 station=service.xyz-p;
    if(abs(station.x)<.2 && abs(station.y-.105)<.29 && abs(station.z)<.125)
        c+=paint*vec3(1.12,1.06,.91)*(.36+.64*max(0.,n.z));
    vec3 grip=hatchLock.xyz+vec3(.09,-.09,2.62*accessState.x)-p;
    if(abs(grip.x)<.19 && abs(grip.y)<.19 && abs(grip.z)<.15)
        c+=paint*vec3(.69,.64,.55)*max(0.,n.z);
    station=stairPanel.xyz-p;
    if(abs(station.x)<.125 && abs(station.y-service.w*.5)<.29 && abs(station.z)<.2)
        c+=paint*vec3(1.12,1.06,.91)*(.36+.64*max(0.,n.x));
    // The work lamps catch the polished patches of floor below the hatch.
    if(floorHit) {
        vec3 mirror=reflect(d,n);
        float gloss=pow(max(0.,dot(mirror,normalize(work))),70.);
        c+=cool*gloss*polish*.47;
        for(int i=-1;i<=1;i+=2) {
            vec3 brake=vec3(float(i)*4.87,1.48,equipment.z-.78)-p;
            float reflection=pow(max(0.,dot(mirror,normalize(brake))),170.);
            c+=red*reflection*polish*.31;
        }
    }
    // Compress bright paint before adding light emitted by the fixtures.
    c=c/(.94+.53*c);
    if(p.z< -2.45 && p.z> -4.35 && abs(p.x)>3.4 && abs(p.x)<7.4)
        c+=paint*.51;
    if((p.y>4.36 && p.y<5.1 && abs(n.z)>.98 && abs(p.x)<8.31 &&
        (abs(p.z-inbound.z)<.05 || abs(p.z-outbound.z)<.05 || abs(p.z-equipment.z-portSize.z-.31)<.02)) ||
        all(lessThan(abs(p-socket.xyz),vec3(.49,.66,.36))))
        c+=paint*.56;
    if(liftPool.w>0. && abs(n.z)>.98 &&
       ((abs(p.z-equipment.z-portSize.z-.34)<.02 && abs(p.y-5.08)<.25) ||
        (abs(p.z-16.3)<.05 && abs(p.y-4.49)<.22) ||
        (abs(p.z-20.38)<.02 && abs(p.y-2.73)<.2))) c+=paint*.72;
    if((abs(abs(p.x)-6.594)<.002 && abs(n.x)>.98) ||
       (abs(p.z-8.765)<.002 && p.y>4.63 && p.y<5.29)) c+=paint*.73;
    if(emissive) c=paint;
    if(abs(p.y-equipment.y)<.02 && n.y>.95)
        c*=drinkShadow(p-vec3(0,equipment.y+1.49,equipment.z-9.));
    c=coffeeMarks(c,p-vec3(0,equipment.y+1.49,equipment.z-9.));
    // Integrate thin suspended dust only as far as the first surface.
    // The air drifts in bay coordinates, independent of the driver's gaze.
    // Short paths through the cab need fewer samples of the drifting haze.
    int steps=int(clamp(ceil(scene.t*1.5),2.,14.));
    float stepM=scene.t/float(steps);
    vec3 fog=vec3(0);
    for(int i=0;i<steps;++i) {
        vec3 b=origin+d*((float(i)+.5)*stepM);
        vec2 q=vec2(abs(b.x)-lampX,b.z-clamp(round(b.z/8.),-2.,2.)*8.);
        float drop=lampY-b.y;
        float width=.72+.205*max(0.,drop);
        float beam=exp(-dot(q,q)/(width*width))*step(0.,drop)/(1.+.07*drop*drop);
        float dust=softNoise(b.xz*.59+vec2(b.y*.37-weather.x*.12,b.y*.65));
        float veil=exp(-.32*abs(abs(b.x)-8.)-.68*abs(b.y-6.42));
        fog+=(cool*(.0025+.115*beam)+warm*.025*veil)*(.38+.92*dust)*stepM;
    }
    return c*exp(-.009*scene.t)+fog;
}

void looseItems(vec3 origin,vec3 ray) {
    Panel hit=noPanel();
    vec3 pilot=vec3(0,equipment.y+1.49,equipment.z-9.);
    cabinDrinks(hit,origin-pilot,ray);
    if(hit.t<scene.t) scene=Hit(hit.t,hit.paint,hit.normal);
}

void hold(vec3 d) {
    if(truck.y>-50.) room(d);
    if(inRay(vec3(0,2.35,equipment.z-4.1),vec3(2.93,2.37,6.5)))
        crewBay(equipment.z,equipment.y);
}

void loadingFloor(vec3 origin,vec3 d,bool cab,bool outside) {
    // The mast and a carried pallet can hide the loads beyond them.
    for(int index=0;index<(liftPool.w>0.?2:1);index++) {
        bool parked=index==1;
        vec4 base=parked?parkedBase:vec4(truckBase.xyz,truck.w);
        vec3 offset=local(parked?parkedTilt(origin-base.xyz,-1.):tip(origin-base.xyz,-1.),base.w);
        frame(offset,local(parked?parkedTilt(d,-1.):tip(d,-1.),base.w));
        float previous=scene.t;
        if(inRay(vec3(0,2.6,-.81),vec3(1.3,2.64,2.54)))
            vehicle(!parked && cab && abs(offset.x)<.5,parked);
        if(scene.t<previous) {
            vec3 n=local(scene.n,-base.w);
            scene.n=parked?parkedTilt(n,1.):tip(n,1.);
            vehicleDepth=scene.t;
        }
        frame(origin,d);
    }
    for(int i=0;i<int(cargoCount.x);++i) {
        vec4 pose=skids[2*i],info=skids[2*i+1];
        bool carried=i+1==int(truckBase.w);
        bool other=i+1==int(post[1].w);
        if(!carried && !other && !inRay(pose.xyz+vec3(0,.8,0),vec3(1.27,.8,1.27))) continue;
        mat2 m=mat2(pose.w,-info.x,info.x,pose.w);
        vec3 q=origin-pose.xyz,r=d;
        if(carried) { q=tip(q,-1.); r=tip(r,-1.); }
        if(other) { q=parkedTilt(q,-1.); r=parkedTilt(r,-1.); }
        q.xz=m*q.xz;
        r.xz=m*r.xz;
        frame(q,r);
        float before=scene.t;
        if(inRay(vec3(0,.8,0),vec3(1.03,.8,.74))) pallet(info);
        if(scene.t<before) {
            scene.n.xz=scene.n.xz*m;
            if(carried) scene.n=tip(scene.n,1.);
            if(other) scene.n=parkedTilt(scene.n,1.);
        }
        frame(origin,d);
    }
    if(outside) {
        hangar();
        // Only the mating face is exposed inside the sealed bridge.
        if(inRay(vec3(0,2.4,equipment.z),vec3(portSize.x+.18,2.5,.3)))
            loadingFace(equipment.z,equipment.y);
    }
}

// Both the reversing camera and the open crew door see the actual loading
// lane. Outside the depot use a simple horizon, without the indoor haze.
vec3 apronView(vec3 lens,vec3 ray) {
    vec3 rd=ray*terminalToShip();
    float radius=viewZ.w/(viewZ.w+max(0.,eye.w));
    float down=-dot(ray,localUp.xyz);
    bool ground=down>sqrt(max(0.,1.-radius*radius));
    vec3 c=ground?vec3(.12+.14*localUp.w):vec3(practiceWorld?.32:.01);
    if(!practiceWorld && length(lens)<800.) {
        float range=800.;
        if(rd.y<0. && lens.y>0.) range=min(range,-lens.y/rd.y);
        freightDepotLocal(lens,rd,range,c);
    }
    return c;
}

#ifdef VIEW_FEEDS
// Two 192 x 108 sensors stacked in one texture. Each lens traces its own
// pixel grid once, independent of the size of the monitor on screen.
void main() {
    bool high=gl_FragCoord.y<108.;
    vec2 pixels=vec2(192,108);
    vec2 pixel=gl_FragCoord.xy-vec2(0,high?0.:108.);
    vec2 uv=(2.*pixel-pixels)/pixels.y;
    if(tools.w>.5) {
        // Look aft through a rectilinear lens. Port is on the right.
        bool rear=tools.w>1.5;
        vec3 axis=normalize(vec3(0,rear?-.18:-.57,1));
        vec3 ray=normalize(axis+.65*(-uv.x*vec3(1,0,0)-uv.y*vec3(0,axis.z,-axis.y)));
        vec3 c;
        if(tools.w>2.5) {
            // A fixed camera on the warehouse looks across the moving
            // bridge. Both the hull and the dock use the real contact pose.
            vec3 lens=vec3(-9.1,7.3,terminalZ.w-.86);
            vec3 aim=normalize(vec3(0,3,terminalX.w)-lens);
            vec3 across=normalize(cross(aim,vec3(0,1,0)));
            vec3 rd=normalize(aim+.53*(uv.x*across-uv.y*cross(across,aim)));
            float range=100.;
            c=vec3(.025);
            freightDepotLocal(lens,rd,range,c);
            mat3 lane=terminalToShip();
            vec3 eyeShip=lane*(lens-terminal.xyz)+toShip(cabinEye.xyz);
            frame(eyeShip+vec3(0,gear.z,-portSize.w),lane*rd);
            scene=Hit(range,c,vec3(0));
            ship(0.,drive.z,accessState.w>.5,0.,0.,signals,systems.x,vents[0].w);
            if(scene.t<range) c=scene.c*(.36+.54*max(0.,dot(scene.n,normalize(vec3(-1,1,1)))));
        } else if(rear) {
            mat3 lane=terminalToShip();
            vec3 mount=vec3(0,portSize.y+1.-gear.z,portSize.w-1.7);
            vec3 lens=terminal.xyz+(mount-toShip(cabinEye.xyz))*lane;
            c=apronView(lens,ray);
        } else {
            vec3 lens=vec3(-.57,3.59,equipment.z-2.48);
            ray=normalize(ray+vec3(.22,0,0));
            scene=Hit(1.e6,vec3(0),vec3(0));
            bool connected=bridge.z==1. && bridge.w>.5;
            loadingFloor(lens,ray,false,connected);
            if(connected) room(ray);
            crewBay(equipment.z,equipment.y);
            looseItems(lens,ray);
            c=scene.c*(.69+.4*abs(scene.n.z)+.26*max(0.,scene.n.y));
            c=gasMist(c,lens,ray,scene.t);
        }
        float grey=clamp(dot(c,vec3(.28,.58,.14)),0.,1.);
        color=vec4(vec3(floor(sqrt(grey)*31.+.5)/31.),1.);
        return;
    }
    vec3 origin=high?mastEye.xyz:forkEye.xyz;
    vec3 ahead=vec3(sin(truck.w),0,-cos(truck.w));
    vec3 right=vec3(-ahead.z,0,ahead.x);
    vec3 d;
    if(high) {
        vec3 axis=normalize(ahead-vec3(0,.47,0));
        d=normalize(axis+.61*(uv.x*right-uv.y*cross(right,axis)));
    } else {
        // Equidistant fisheye, 150 degrees across the left fork tip.
        float radius=length(uv);
        float angle=radians(75.)*radius*pixels.y/pixels.x;
        vec3 radial=uv.x*right-vec3(0,uv.y,0);
        d=cos(angle)*ahead+sin(angle)*radial/max(radius,1.e-6);
    }
    d=tip(d,1.);
    frame(origin,d);
    scene=Hit(1.e6,vec3(0),vec3(0));
    loadingFloor(origin,d,mastEye.w>.5,true);
    hold(d);

    // Fixed exposure and one broad key. Store the 5-bit level in red.
    float level=dot(gasMist(scene.c,origin,d,scene.t),vec3(.28,.58,.14));
    float facing=max(0.,dot(scene.n,normalize(vec3(.34,.7,.65))));
    float value=clamp(level*(.60+.58*facing),0.,1.);
    color=vec4(floor(value*31.+.5)/255.,0.,0.,1.);
}
#else
vec3 monitorColor(vec2 st,vec2 pixel) {
    ivec2 sensor=ivec2(st*vec2(textureSize(feeds,0)));
    float level=texelFetch(feeds,sensor,0).r*255.;
    vec3 c=vec3(.055,.09,.075)+level/31.*vec3(.89,.96,.82);
    st.y=fract(st.y*2.);
    c*=.98-.04*dot(st-.5,st-.5)-.05*mod(floor(st.y*108.),2.);
    vec4 labels=textureLod(faces,pixel/sheetSize,0.);
    return c*(1.-labels.a)+labels.rgb;
}

void main() {
    vec2 uv=bayPlane();
    vec3 origin=berthEye.xyz,d=bayRay(uv);
    // The panel stays fitted when the driver gets out.
    bool cab=mastEye.w>.5;
    Panel panel=truck.y>-50.?liftCab(origin-truckBase.xyz,d):noPanel();
    vec2 st=(panel.pixel-monitor.xy)/monitor.zw;
    // The phone lens sits in front of the glove. Keep the operator
    // out of the centre crop copied into its viewfinder.
    vec2 centre=.5*vec2(viewX.w,viewY.w);
    bool scanner=all(lessThan(abs(gl_FragCoord.xy-centre),tools.yz));
    frame(origin,d);
    Panel worker=(scanner || tools.w<0.)?noPanel():playerHit(d);
    scene=Hit(worker.t,worker.paint,worker.normal);
    vehicleDepth=worker.t;
    if(baySettings.z>.5) {
        concourse();
        if(tools.w>=0. && handling.y>.5 && lunch.w>.5 && handling.w<.5) {
            mat3 basis=mat3(viewX.xyz,viewY.xyz,-viewZ.xyz);
            frame(-lunch.xyz,transpose(basis)*d);
            float last=scene.t;
            mealTray(vec3(0),lunch.w);
            if(scene.t<last) scene.n=basis*scene.n;
        }
        vec3 lit=districtLight(origin+d*scene.t,scene.n,scene.c,d);
        color=vec4(lit*(1.-.105*dot(uv,uv)),1.);
        return;
    }
    looseItems(origin,d);
    vec3 c;
#ifdef VIEW_INTERIOR
    shipLight=vec2(1);
    bool inside=berthEye.z<=passage.w;
    // From the aisle the door frame can occlude the flight deck.
    if(!inside || d.z>0.) hold(d);
    vec4 deck=texelFetch(previousLayer,ivec2(gl_FragCoord.xy),0);
    // The two rooms share a floor and the header meets the ceiling.
    // Resolve ties within one half-float step consistently on each plane.
    float limit=scene.t*(d.y<0.?1.001:.999);
    if(deck.a>0. && deck.a<limit) {
        color=vec4(deck.rgb,1.);
        return;
    }
    loadingFloor(origin,d,cab,d.z>0. && truck.y>-50.);
#else
    loadingFloor(origin,d,cab,truck.y>-50.);
    hold(d);
#endif
    if(inRay(aisleScreen.xyz+vec3(0,-.21,-.14),vec3(.14,.39,.46))) {
        mat3 wall=mat3(vec3(0,0,-1),vec3(0,1,0),vec3(1,0,0));
        vec3 o=(origin-aisleScreen.xyz)*wall,r=d*wall;
        Panel h=noPanel();
        housing(h,o,r,vec3(0,-.023,-.058),vec3(.31,.24,.11),vec2(0),vec4(0),dark);
        cameraMonitor(h,o,r,vec3(0),vec2(0),aisleCam,aisleScreen.w,bridge.w>.5,steel,dark);
        vec3 bank=(stairPanel.xyz-aisleScreen.xyz)*wall;
        vec3 dock=bank+vec3(.434,-.08,0);
        housing(h,o,r,dock+vec3(0,0,-.008),vec3(.17,.142,.15),vec2(0),vec4(0),dark);
        housing(h,o,r,dock+vec3(0,0,.034-stairPanel.w),vec3(.13,.08,.055),vec2(0),vec4(1168,878,104,48),steel);
        if(h.t<scene.t) {
            color=vec4(panelColor(h),1.);
            return;
        }
    }
    // Carry a parcel at waist height, just inside the operator's field of view.
    if(tools.w>=0. && handling.y>.5 && handling.w<.5 && (carton.w>=0. || handling.z>.5 || boost.y>=0.)) {
        mat3 basis=mat3(viewX.xyz,viewY.xyz,-viewZ.xyz);
        vec3 a=vec3(.305,-.42,-.69);
        if(carton.w>=0.) {
            // Carry the carton with its shipping document facing up.
            a=vec3(a.x,-a.z,-.449);
            basis=mat3(basis[0],-basis[2],basis[1]);
        }
        frame(-a,transpose(basis)*d);
        float last=scene.t;
        if(carton.w>=0.) packageBox(vec3(0),int(carton.w));
        else if(boost.y>=0.) booster(vec3(0),boost.y);
        else {
            box(vec3(0,-.135,0),vec3(.17,.327,.11),orange,6);
            box(vec3(0,.13,0),vec3(.19,.048,.12),dark,6);
            box(vec3(0,.175,.02),vec3(.14,.028,.075),gold,6);
        }
        if(scene.t<last) scene.n=basis*scene.n;
    }
    if(panel.t<scene.t && all(greaterThanEqual(st,vec2(0))) && all(lessThan(st,vec2(1)))) {
        color=vec4(monitorColor(st,panel.pixel),1.);
        return;
    }
#ifdef VIEW_INTERIOR
    if(inside && worker.t==scene.t) c=shadeCabin(worker,d);
    else
#endif
    if(panel.t<scene.t) c=panelColor(panel);
    else if(scene.t>=1.e6) {
        // The walking eye is in aisle coordinates. The apron uses the
        // gear midpoint, 4.9 m forward of the sill, as the ship origin.
        vec3 fromGear=origin-vec3(0,gear.z,equipment.z-portSize.w);
        vec3 lens=terminal.xyz+(fromGear-toShip(cabinEye.xyz))*terminalToShip();
        c=apronView(lens,d);
    } else c=illuminate(origin,d);
    c=gasMist(c,origin,d,min(scene.t,panel.t));
    color=vec4(c*(1.-.105*dot(uv,uv)),1.);
}

#endif
#endif
