#version 450
#extension GL_GOOGLE_include_directive : require
#include "instruments.glsl"
layout(set=3,binding=0,std140) uniform Camera {
    vec4 eye,viewX,viewY,viewZ,site,route;
    vec4 truck,loadPose; // position, yaw
    vec4 equipment;      // fork height, deck height, hatch z, reach
    vec4 mastEye;        // high lens position, cab view enabled
    vec4 forkEye;        // low lens position, ship restraints engaged
    vec4 monitor;        // active glass on the instrument sheet
    vec4 driverLean;     // rotation about the hips
};
layout(location=0) out vec4 color;

const vec3 dark=vec3(.067,.087,.105), steel=vec3(.28,.34,.38), white=vec3(.84,.84,.79);
const vec3 gold=vec3(1.,.59,.055), orange=vec3(.94,.26,.053), teal=vec3(.07,.46,.48);
const vec3 light=vec3(1.45,1.56,1.6), green=vec3(.29,1.55,.93), red=vec3(1.45,.15,.04);
float hash(vec2 p) {
    vec3 q=fract(p.xyx*vec3(.1031,.1030,.0973));
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float stripe(float x,float w) {return 1.-smoothstep(w,w+.012,abs(x));}
vec3 caution(float x) {return mix(dark,gold,step(.5,fract(x)));}
mat2 yaw(float a) {return mat2(cos(a),-sin(a),sin(a),cos(a));}

struct Hit {float t; vec3 c;};
Hit scene;
vec3 ro,dir,inv;

void frame(vec3 origin,vec3 ray) {
    ro=origin;
    dir=ray;
    inv=1./(ray+vec3(1.e-8));
}

// Analytic boxes in the current object's local frame, with bevels and painted panels.
void box(vec3 pos,vec3 halfSize,vec3 paint,int material) {
    vec3 mid=(pos-ro)*inv, span=abs(inv)*halfSize;
    vec3 a=mid-span,b=mid+span;
    float t=max(a.x,max(a.y,a.z));
    if(t<.005 || t>scene.t || t>min(b.x,min(b.y,b.z))) return;
    vec3 p=ro+dir*t-pos;
    vec3 n=step(vec3(t),a);
    vec2 uv=n.y>.5?p.xz:(n.x>.5?p.zy:p.xy);
    vec2 sz=n.y>.5?halfSize.xz:(n.x>.5?halfSize.zy:halfSize.xy);
    float trim=min(sz.x-abs(uv.x),sz.y-abs(uv.y));
    vec3 c=paint;
    if(material==1) { // corrugated steel containers with reinforced corners
        c*=.76+.24*smoothstep(.1,.24,abs(fract(uv.x*3.)-.5));
        if(trim<.075 || abs(abs(uv.x)-sz.x*.72)<.04) c=paint*1.18;
        if(uv.y>sz.y-.5 && uv.y<sz.y-.2 && uv.x<-.4 && uv.x>-.95) c=white;
    }
    if(material==2) c=caution((uv.x+uv.y)*2.7);
    if(material==3) { // hull plates, seams and inspection hatches
        c*=.95+.09*hash(floor(uv*vec2(1,2)));
        if(min(fract(uv.x),fract(uv.y*2.))<.023) c*=.55;
        if(trim<.075) c*=.76;
    }
    if(material==4) { // nested engine bells
        float r=length(uv);
        if(r<1.09) c=dark*.7;
        if(r<.99) c=steel*(.64+.28*sin(atan(uv.y,uv.x)*36.));
        if(r<.84) c=dark*.38+steel*.7*stripe(r-.75,.028)+steel*.4*stripe(r-.49,.018);
    }
    if(material==5) {
        if(abs(uv.x)<.79 && abs(uv.y)<.24) c=dark;
        if(abs(uv.x)<.68 && abs(uv.y)<.06) c=mix(dark,white,step(.38,fract(uv.x*11.)));
    }
    if(material==7 && n.z>.5) {
        // The waybill and the ship both carry dispatch number 17.
        vec2 g=uv/sz;
        float one=max(stripe(g.x+.45,.09)*stripe(g.y,.72),stripe(g.x+.59,.17)*stripe(g.y-.6,.12));
        float seven=max(stripe(g.y-.58,.12)*stripe(g.x-.33,.35),
                        stripe(g.x-.33-.33*g.y,.083)*stripe(g.y,.71));
        c=mix(paint,dark,max(one,seven));
    }
    if(max(paint.x,max(paint.y,paint.z))<=1.) {
        float shade=.66+.35*n.y+.16*n.z+.07*dot(n,-sign(dir));
        c*=shade*(.83+.17*smoothstep(0.,.12,trim));
        c+=vec3(.115)*stripe(trim,.012);
    }
    scene=Hit(t,c);
}

void room(vec3 d) {
    // Intersect the enclosing walls, roof and floor once.
    vec3 farSide=(sign(d)*vec3(16.,6.,21.)+vec3(0.,6.,0.)-ro)*inv;
    float t=min(farSide.x,min(farSide.y,farSide.z));
    vec3 p=ro+t*d;
    vec2 q=p.xz;
    vec3 c;
    if(t==farSide.y && d.y<0.) {
        c=vec3(.34,.391,.412)*(.95+.045*hash(floor(q*.5)));
        vec2 seam=abs(fract(q*.5)-.5);
        if(min(seam.x,seam.y)<.003) c*=.51;
        c+=.02*hash(floor(q*85.));
        float x=abs(p.x);
        if(x<2.35 && p.z<11.) {
            c*=.76;
            c=mix(c,gold,stripe(x-2.23,.045));
            c=mix(c,white,stripe(x-1.97,.022));
            if(abs(p.z-3.5)<1.14) {
                c=mix(c,teal,.52*stripe(x,1.34));
                c=mix(c,white,stripe(max(x-1.33,abs(p.z-3.5)-1.06),.035));
            }
            if(abs(p.z-equipment.z)<.23) c=caution(p.x*1.72+p.z);
            if(fract(p.z)>.62 && p.z<1. && p.z>-7.) c=mix(c,white,stripe(x-1.72,.04));
        }
        if(x>8.8 && x<9.4) c=caution(p.z*1.2+x);
        if(abs(p.z-14.8)<.12) c=gold;
        float lit=exp(-.11*pow(abs(mod(q.y+4.,8.)-4.),2.));
        c*=.75+.3*lit;
        c+=vec3(.05,.09,.11)*exp(-.48*abs(x-4.));
        c*=.47+.53*smoothstep(-10.,-6.,p.z);
        c*=.52+.48*(1.-smoothstep(6.,8.8,x));
        vec2 v=yaw(truck.w)*(q-truck.xz);
        c*=.27+.73*smoothstep(.8,1.7,length(v*vec2(1.,.68)));
        c*=.44+.56*smoothstep(.67,1.52,length((q-loadPose.xz)*vec2(.82,1.)));
        c+=vec3(.24,.22,.15)*exp(-.32*abs(v.y+2.))*exp(-v.x*v.x*.7);
    } else if(t==farSide.y) {
        c=dark;
        if(abs(fract(p.z/4.)-.5)<.05) c=steel;
        if(abs(fract(p.x/5.)-.5)<.055 && fract(p.z/4.)<.85) c=light;
    } else {
        float u=t==farSide.x?p.z:p.x;
        c=steel*(.56+.12*step(.25,fract(u*3.)));
        if(p.y<3.) c*=.5;
        if(abs(p.y-3.)<.22) c=orange;
        if(p.y>6. && p.y<8.5) {
            c=vec3(.045,.095,.14);
            if(fract(u*.34)<.82 && fract(p.y*1.3)>.24) c=vec3(.82,.71,.49)*hash(floor(vec2(u*.34,p.y*1.3)));
        }
        if(abs(p.y-9.7)<.13) c=light;
        if(abs(fract(u*.2)-.5)<.046) c=dark;
    }
    scene=Hit(t,c);
}

void hangar() {
    // Repeated bays along the loading lane. The nearest stack occludes the next.
    for(int i=0;i<2;i++) {
        float k=i==0?-1.:1.;
        for(int j=0;j<6;j++) {
            float z=float(j)*5.-10.;
            box(vec3(k*11.62,1.35,z),vec3(2.02,1.32,2.42),j%3==0?orange:steel,1);
            box(vec3(k*11.62,4.04,z),vec3(2.02,1.32,2.42),j%2==i?teal:dark*2.,1);
            box(vec3(k*13.9,6.,z),vec3(.31,6.,.33),steel,0);
            box(vec3(k*10.6,7.,z),vec3(3.35,.28,.24),gold,0);
            box(vec3(k*8.,6.85,z),vec3(.78,.15,.13),light,0);
        }
        box(vec3(k*8.3,7.38,0.),vec3(.08,.19,20.),dark,0);
        box(vec3(k*9.5,.27,2.5),vec3(.085,.27,14.6),gold,0);
        box(vec3(k*7.,.47,-6.6),vec3(.13,.47,.13),gold,2);
        box(vec3(k*7.,.96,-6.6),vec3(.13,.04,.13),light,0);
    }
    box(vec3(0,7.55,-10.),vec3(15.,.38,.45),gold,0);
    box(vec3(0,7.14,-9.8),vec3(4.,.08,.08),light,0);
}

void ship() {
    // The cargo deck projects from the open rear hatch between two engine pods.
    float h=equipment.z;
    float y=equipment.y;
    vec3 latchLight=forkEye.w>.5?green:vec3(1.35,.64,.06);
    box(vec3(0,3.36,h-6.),vec3(3.,2.53,2.9),white,3);
    box(vec3(0,2.83,h-3.05),vec3(2.03,1.84,.13),dark,3);
    box(vec3(0,2.85,h-2.9),vec3(1.2,.09,.05),latchLight,0);
    box(vec3(0,y-.25,h-2.8),vec3(2.5,.25,2.8),steel,3);
    box(vec3(0,y-.095,h+.01),vec3(2.52,.095,.04),gold,2);
    box(vec3(0,5.05,h-3.),vec3(2.79,.58,2.8),white,3);
    box(vec3(0,5.79,h-3.),vec3(1.55,.17,2.6),orange,0);
    box(vec3(0,4.87,h-.17),vec3(1.72,.25,.08),dark,0);
    box(vec3(0,4.87,h-.08),vec3(1.29,.065,.04),light,0);
    box(vec3(0,5.38,h-.13),vec3(.46,.24,.11),white,7);
    for(int i=0;i<2;i++) {
        float k=i==0?-1.:1.;
        box(vec3(k*2.4,2.85,h-2.64),vec3(.46,1.8,2.39),white,3);
        box(vec3(k*2.36,2.78,h-.155),vec3(.23,1.92,.13),orange,0);
        box(vec3(k*2.105,2.58,h-.06),vec3(.035,1.48,.065),latchLight,0);
        box(vec3(k*1.78,y+.025,h-1.43),vec3(.055,.025,1.43),gold,0);
        box(vec3(k*4.34,3.11,h-4.9),vec3(1.63,1.56,3.8),white,3);
        box(vec3(k*4.34,3.11,h-1.02),vec3(1.44,1.4,.19),dark*2.,4);
        box(vec3(k*4.34,4.75,h-5.25),vec3(1.12,.16,3.2),orange,0);
        box(vec3(k*6.35,3.21,h-5.75),vec3(.54,.82,2.8),orange,3);
        box(vec3(k*6.86,3.3,h-2.89),vec3(.07,.22,.085),i==0?red:green,0);
        box(vec3(k*4.34,.91,h-3.2),vec3(.26,.88,.4),steel,0);
        box(vec3(k*4.34,.16,h-3.2),vec3(.86,.16,1.13),dark,0);
        box(vec3(k*3.,.81,h-2.9),vec3(.63,.095,.09),light,0);
    }
}

void pallet() {
    box(vec3(0,.22,0),vec3(1.02,.04,.71),steel,0);
    box(vec3(0,.89,0),vec3(.97,.63,.68),teal,1);
    box(vec3(0,1.52,0),vec3(1.01,.058,.715),white,0);
    box(vec3(0,.88,.695),vec3(.43,.23,.025),white,7);
    for(int i=-1;i<=1;i++) {
        float x=float(i);
        box(vec3(x*.9,.09,0),vec3(.1,.09,.7),gold,0);
        if(i==0) continue;
        box(vec3(x*.72,.9,0),vec3(.06,.69,.73),gold,0);
        box(vec3(x*.94,.91,0),vec3(.05,.63,.71),dark,0);
    }
}

// Finite cylinder along the axle. Use the nearer of the two outside faces.
void wheel(vec3 center) {
    vec3 o=ro-center;
    float a=dot(dir.yz,dir.yz), b=dot(o.yz,dir.yz);
    float disc=b*b-a*(dot(o.yz,o.yz)-.38*.38);
    if(disc<0.) return;
    float nearX=-o.x*inv.x-.15*abs(inv.x);
    float farX=-o.x*inv.x+.15*abs(inv.x);
    float nearR=(-b-sqrt(disc))/max(.000001,a);
    float farR=(-b+sqrt(disc))/max(.000001,a);
    float t=max(nearX,nearR);
    if(t<.005 || t>scene.t || t>min(farX,farR)) return;
    vec3 p=o+t*dir;
    vec3 c=dark*.55;
    if(t==nearX) {
        float r=length(p.yz);
        if(r<.23) c=steel;
        if(r<.17) c=dark;
        if(r<.085) c=gold;
    } else {
        c*=.68+.82*max(0.,p.y/.38);
        if(abs(p.x)<.01 || abs(abs(p.x)-.09)<.01) c*=.4;
    }
    scene=Hit(t,c);
}

void operatorSeat() {
    box(vec3(0,1.29,.31),vec3(.42,.32,.12),dark,0);
    box(vec3(0,1.53,-.62),vec3(.41,.08,.12),dark,0);
    for(int i=0;i<2;i++) {
        float k=i==0?-1.:1.;
        box(vec3(k*.32,1.53,-.29),vec3(.095,.11,.3),steel,0);
        box(vec3(k*.32,1.54,-.58),vec3(.1,.1,.1),dark,0);
        box(vec3(k*.18,1.23,-.26),vec3(.14,.14,.25),steel,0);
    }
    vec3 hip=vec3(0,1.23,-.01), q=-driverLean.xyz;
    vec3 o=ro-hip;
    frame(hip+o+2.*cross(q,cross(q,o)+driverLean.w*o),
          dir+2.*cross(q,cross(q,dir)+driverLean.w*dir));
    box(vec3(0,1.54,-.01),vec3(.29,.35,.19),orange,0);
    box(vec3(0,1.65,-.01),vec3(.30,.043,.20),white,0);
    // White work helmet with a dark visor.
    o=ro-vec3(0,2.,-.055);
    float b=dot(o,dir), disc=b*b-dot(o,o)+.22*.22;
    if(disc<0.) return;
    float t=-b-sqrt(disc);
    if(t<0. || t>scene.t) return;
    vec3 n=(o+dir*t)/.22;
    vec3 c=n.z<-.35 && abs(n.y)<.45 ? dark : white;
    scene=Hit(t,c*(.7+.36*n.y));
}

void steeringWheel() {
    vec3 centre=vec3(-.208,1.37,-.16);
    vec3 normal=vec3(0,.6,.8);
    float t=dot(centre-ro,normal)/(dot(dir,normal)+1.e-8);
    if(t<.005 || t>=scene.t) return;
    vec3 p=ro+t*dir-centre;
    vec2 q=vec2(p.x,dot(p,vec3(0,.8,-.6)));
    float r=length(q);
    if(abs(r-.175)<.019) {
        float u=(r-.175)/.019;
        scene=Hit(t,dark*(.52+sqrt(1.-u*u))+.06*stripe(u-.42,.09));
    } else if(r<.16 && (r<.045 || abs(q.y)<.014 || (q.y<0. && abs(q.x)<.012))) {
        scene=Hit(t,r<.036?dark:steel*.56);
    }
}

void vehicle(bool cab) {
    float lift=equipment.x;
    steeringWheel();
    box(vec3(-.208,1.17,-.22),vec3(.04,.19,.065),dark,0);
    box(vec3(0,.49,0),vec3(.82,.33,1.12),dark,0);
    box(vec3(0,.91,.25),vec3(.86,.26,.91),gold,0);
    box(vec3(0,2.60,0),vec3(.85,.1,.99),gold,0);
    box(vec3(0,1.17,-.20),vec3(.72,.022,.445),dark,0);
    if(!cab) {
        box(vec3(0,.68,.98),vec3(.86,.31,.28),gold,5);
        box(vec3(0,.37,1.28),vec3(.83,.08,.055),gold,2);
        vec3 origin=ro,ray=dir;
        operatorSeat();
        frame(origin,ray);
        box(vec3(0,2.76,.65),vec3(.16,.095,.16),orange*1.65,0);
    }
    // Fixed steel brackets behind the cab instruments.
    box(vec3(-.59,1.58,-.51),vec3(.034,.42,.04),steel,0);
    box(vec3(.58,1.42,-.48),vec3(.038,.30,.04),steel,0);
    box(vec3(-.59,1.85,-.70),vec3(.036,.034,.19),dark,0);
    box(vec3(.58,1.58,-.70),vec3(.038,.034,.19),dark,0);
    // The inner mast carries the upper camera above the load.
    box(vec3(0,lift+2.85,-.96),vec3(.74,.05,.045),steel,0);
    box(vec3(0,lift+2.85,-.96),vec3(.095,.065,.08),dark,0);
    box(vec3(0,lift+.24,-1.1),vec3(.75,.065,.08),gold,0);
    box(vec3(-.46,lift-.04,-equipment.w-1.01),vec3(.033,.028,.006),dark,0);
    for(int i=0;i<2;i++) {
        float k=i==0?-1.:1.;
        if(!cab) {
            wheel(vec3(k*.82,.38,.69));
            wheel(vec3(k*.82,.38,-.73));
            box(vec3(k*.68,1.01,1.18),vec3(.12,.075,.026),red,0);
        }
        box(vec3(k*.76,1.79,.86),vec3(.06,.76,.06),dark,0);
        box(vec3(k*.58,1.20,-.51),vec3(.076,.02,.096),steel,0);
        box(vec3(k*.69,lift+1.54,-.96),vec3(.054,1.31,.054),steel,0);
        box(vec3(k*.69,1.44,-.96),vec3(.095,1.42,.11),dark,0);
        box(vec3(k*.54,1.39,-.96),vec3(.036,1.31,.046),steel*1.6,0);
        box(vec3(k*.72,2.13,-.835),vec3(.035,.55,.028),gold,2);
        box(vec3(k*.46,lift+.28,-1.16),vec3(.085,.34,.068),steel,0);
        box(vec3(k*.46,lift-.04,-equipment.w),vec3(.091,.04,1.0),steel,0);
        box(vec3(k*.46,lift-.038,-equipment.w-.93),vec3(.093,.039,.08),gold,0);
    }
}

Panel liftCab(vec3 origin,vec3 ray) {
    origin.xz=yaw(truck.w)*origin.xz;
    ray.xz=yaw(truck.w)*ray.xz;
    Panel hit=noPanel();
    housing(hit,origin,ray,vec3(-.524,1.773,-.369),vec3(.368,.481,.092),
            vec2(.36,.22),vec4(75,270,330,386),steel);
    housing(hit,origin,ray,vec3(.515,1.642,-.337),vec3(.316,.247,.113),
            vec2(-.36,.34),vec4(907,460,284,208),gold);
    return hit;
}

void main() {
    vec2 uv=(2.*gl_FragCoord.xy-vec2(viewX.w,viewY.w))/min(viewY.w,viewX.w*720./1180.);
    uv/=viewZ.w; // Pilot zoom. The two monitor feeds have fixed lenses.
    vec3 origin=eye.xyz;
    vec3 d=normalize(viewZ.xyz+.62*(uv.x*viewX.xyz-uv.y*viewY.xyz));
    // Each pixel traces one ray, either from the seat, the chase view or one of the two lenses.
    bool cab=mastEye.w>.5;
    Panel panel=liftCab(origin-truck.xyz,d);
    vec2 st=(panel.pixel-monitor.xy)/monitor.zw;
    bool feed=cab && all(greaterThanEqual(st,vec2(0))) && all(lessThan(st,vec2(1)));
    if(feed) {
        bool high=st.y<.5;
        st.y=fract(st.y*2.);
        vec2 pixels=vec2(192,108);
        uv=(2.*(floor(st*pixels)+.5)-pixels)/pixels.y;
        origin=high?mastEye.xyz:forkEye.xyz;
        vec3 ahead=vec3(sin(truck.w),0,-cos(truck.w));
        vec3 right=vec3(-ahead.z,0,ahead.x);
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
    }
    frame(origin,d);
    room(d);
    hangar();
    ship();
    vec3 offset=origin-loadPose.xyz, ray=d;
    offset.xz=yaw(loadPose.w)*offset.xz;
    ray.xz=yaw(loadPose.w)*ray.xz;
    frame(offset,ray);
    pallet();
    offset=origin-truck.xyz;
    offset.xz=yaw(truck.w)*offset.xz;
    ray=d;
    ray.xz=yaw(truck.w)*ray.xz;
    frame(offset,ray);
    vehicle(cab);
    vec3 c=mix(scene.c,vec3(.34,.42,.51),clamp(scene.t*.005,0.,.31));
    if(!feed && panel.t<scene.t) c=panelColor(panel);
    if(feed) {
        // Washed-out colour and a low-resolution, slightly green panel.
        c=mix(vec3(dot(c,vec3(.3,.59,.11))),c,.74);
        c=vec3(.055,.09,.075)+floor(clamp(c,0.,1.)*31.+.5)/31.*vec3(.89,.96,.82);
        c*=.98-.04*dot(st-.5,st-.5)-.05*mod(floor(st.y*108.),2.);
        vec4 labels=textureLod(faces,panel.pixel/sheetSize,0.);
        c=c*(1.-labels.a)+labels.rgb;
    } else c*=1.-.105*dot(uv,uv);
    color=vec4(c,1.);
}
