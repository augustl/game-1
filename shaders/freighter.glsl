// Shared solids and MF-10 exterior. The loading sill is at z = h.
const vec3 dark=vec3(.067,.087,.105), steel=vec3(.28,.34,.38), white=vec3(.84,.84,.79);
const vec3 gold=vec3(1.,.59,.055), orange=vec3(.94,.26,.053), teal=vec3(.07,.46,.48);
const vec3 light=vec3(1.45,1.56,1.6), green=vec3(.29,1.55,.93), red=vec3(1.45,.15,.04);
float stripe(float x,float w) {return 1.-smoothstep(w,w+.012,abs(x));}
vec3 caution(float x) {return mix(dark,gold,step(.5,fract(x)));}
mat2 yaw(float a) {return mat2(cos(a),-sin(a),sin(a),cos(a));}

struct Hit {float t; vec3 c,n;};
Hit scene;
vec3 ro,dir,inv;

void frame(vec3 origin,vec3 ray) {
    ro=origin;
    dir=ray;
    inv=1./(ray+vec3(1.e-8));
}

// Skip whole assemblies when their bounds miss the ray or lie behind a hit.
bool inRay(vec3 centre,vec3 halfSize) {
    vec3 mid=(centre-ro)*inv,span=halfSize*abs(inv);
    vec3 a=mid-span,b=mid+span;
    float enter=max(0.,max(a.x,max(a.y,a.z)));
    return enter<=min(scene.t,min(b.x,min(b.y,b.z)));
}

// Analytic boxes in the current object's local frame, with bevels and painted panels.
void box(vec3 pos,vec3 halfSize,vec3 paint,int material) {
    vec3 mid=(pos-ro)*inv, span=abs(inv)*halfSize;
    vec3 a=mid-span,b=mid+span;
    float t=max(a.x,max(a.y,a.z));
    if(t<.005 || t>scene.t || t>min(b.x,min(b.y,b.z))) return;
    // Clip the corners of the cast counterweight.
    vec3 normal=-sign(dir)*step(vec3(t),a);
    if(material==6) {
        vec2 q=(ro-pos).xz;
        vec2 v=dir.xz;
        vec2 extent=halfSize.xz;
        float cut=min(extent.x,extent.y)*.46;
        vec2 slope=1./(vec2(v.x+v.y,v.x-v.y)+1.e-8);
        vec2 midT=-vec2(q.x+q.y,q.x-q.y)*slope;
        vec2 spanT=abs(slope)*(extent.x+extent.y-cut);
        vec2 enter=midT-spanT,leave=midT+spanT;
        if(max(enter.x,enter.y)>t) {
            bool first=enter.x>enter.y;
            vec2 edge=first?vec2(1,1)*-sign(slope.x):vec2(1,-1)*-sign(slope.y);
            normal=normalize(vec3(edge.x,0,edge.y));
            t=max(enter.x,enter.y);
        }
        if(t>scene.t || t>min(min(leave.x,leave.y),min(b.x,min(b.y,b.z)))) return;
    }
    vec3 p=ro+dir*t-pos;
    vec3 n=abs(normal);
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
    if(material==11) { // Recessed gas ports in the four faces of a jet block.
        float r=length(uv);
        c=trim<.04?steel:orange;
        if(r<.226) c=dark;
        if(r<.18) c=steel*1.65;
        if(r<.139) c=dark*(.18+2.*r);
        if(length(abs(uv)-.221)<.023) c=white;
    }
    if(material==3) { // hull plates, seams and inspection hatches
        c*=.95+.09*hash(floor(uv*vec2(1,2)));
        if(min(fract(uv.x),fract(uv.y*2.))<.023) c*=.55;
        if(trim<.075) c*=.76;
    }
    if(material==10) {
        float slat=fract(uv.y*4.);
        c*=.66+.25*smoothstep(0.,.16,slat);
        if(slat<.026) c=dark;
        if(abs(uv.y-.81)<.13) c=orange;
        if(trim<.06) c=steel;
    }
    if(material==9 && n.z>.5) { // Recessed service grille with captive screws.
        float rib=fract(uv.y*21.);
        c=trim<.055?steel:mix(dark*.53,steel*.78,smoothstep(.48,.95,rib));
        if(length(abs(uv)-sz+.029)<.012) c=white;
    }
    if(material==7 && n.z>.5) {
        // Fleet number painted on the MF-10.
        vec2 g=uv/sz;
        g.x*=normal.z;
        float one=max(stripe(g.x+.45,.09)*stripe(g.y,.72),stripe(g.x+.59,.17)*stripe(g.y-.6,.12));
        float seven=max(stripe(g.y-.58,.12)*stripe(g.x-.33,.35),
                        stripe(g.x-.33-.33*g.y,.083)*stripe(g.y,.71));
        c=mix(paint,dark,max(one,seven));
    }
    if(max(paint.x,max(paint.y,paint.z))<=1.) {
        float lip=min(.035,.22*min(halfSize.x,min(halfSize.y,halfSize.z)));
        if(trim<lip && max(n.x,max(n.y,n.z))>.99) {
            vec3 inner=halfSize-lip;
            normal=normalize(p-clamp(p,-inner,inner));
        }
        c*=.83+.17*smoothstep(0.,.09,trim);
        c+=vec3(.055)*stripe(trim,.006);
    }
    scene=Hit(t,c,normal);
}

// The same circular section forms the outer skin and the bore of a nozzle.
// Each tube has a near lip, an inner wall and an outer wall. Its axis is Z.
void tube(vec3 centre,float radius,float bore,float depth,vec3 finish) {
    vec3 o=ro-centre;
    float a=max(dot(dir.xy,dir.xy),1.e-9),b=dot(o.xy,dir.xy);
    float disc=b*b-a*(dot(o.xy,o.xy)-radius*radius);
    if(disc<0.) return;
    // A ray approaching the nose enters at the opposite end of the tube.
    float endZ=dir.z>0.?-depth:0.;
    float tz=(endZ-o.z)*inv.z;
    vec2 face=o.xy+tz*dir.xy;
    float r=length(face);
    if(tz>.005 && tz<scene.t && r<=radius && r>=bore && dir.z!=0.) {
        vec3 c=finish;
        float rim=min(radius-r,r-bore);
        vec3 n=vec3(0,0,-sign(dir.z));
        if(rim<.025 && r>.01) {
            n=normalize(vec3(face/r*(r>(radius+bore)*.5?1.:-1.)*(1.-rim/.025),.55*n.z));
            c+=.13;
        }
        if(bore>.7 && radius-bore>.14) {
            float bolt=fract(atan(face.y,face.x)*3.82+.5)-.5;
            if(length(vec2(r-(radius+bore)*.5,bolt*.32))<.036) c=dark;
        }
        scene=Hit(tz,c,n);
    }
    float t=(-b-sqrt(disc))/a;
    float z=o.z+t*dir.z;
    if(t>.005 && t<scene.t && z<=0. && z>=-depth) {
        vec2 normal=(o.xy+t*dir.xy)/radius;
        vec3 c=finish;
        if(depth>3.) {
            float u=abs(atan(normal.y,normal.x))*radius;
            float panel=abs(fract(u*1.2)-.5);
            if(normal.y>.55) c=orange;
            if(panel<.012 || fract(-z*.86)<.018) c*=.35;
            if(abs(normal.y-.44)<.055) c=gold;
            if(-z<.25 || -z>depth-.25) c=steel;
        }
        scene=Hit(t,c,vec3(normal,0));
    }
    float inside=disc-a*(radius*radius-bore*bore);
    if(bore<=0. || inside<0.) return;
    t=(-b+sqrt(inside))/a;
    z=o.z+t*dir.z;
    if(t>.005 && t<scene.t && z<=0. && z>=-depth) {
        vec2 n=-(o.xy+t*dir.xy)/bore;
        float rib=fract(atan(n.y,n.x)*6.36);
        scene=Hit(t,steel*(.24+.36*rib)*exp(z),vec3(n,0));
    }
}

#include "airstair.glsl"
void loadingFace(float h,float y) {
    // Continuous landing face for the bridge gasket, outside both rear doors.
    float w=portSize.x,top=portSize.y;
    box(vec3(0,top+.09,h+.05),vec3(w+.13,.09,.05),steel,0);
    box(vec3(0,.36,h-.07),vec3(w,.36,.07),dark,3);
    for(int k=-1;k<=1;k+=2) {
        box(vec3(k*(w+.064),top*.5,h+.05),vec3(.064,top*.5,.05),steel,0);
        box(vec3(k*(w-.52),.34,h),vec3(.23,.095,.02),gold,0);
        for(int j=0;j<2;j++)
            box(vec3(k*(w+.083),.83+2.86*j,h),vec3(.083,.18,.085),orange,0);
    }
    // Door roller, threshold rollers and a rub strip below the cargo deck.
    box(vec3(0,4.48,h-.09),vec3(1.96,.135,.16),steel,9);
    box(vec3(0,y-.38,h+.05),vec3(2.55,.11,.095),dark,0);
    if(!inRay(vec3(0,y-.32,h+.1),vec3(2.3,.15,.11))) return;
    for(int i=-5;i<=5;++i) {
        box(vec3(float(i)*.42,y-.25,h+.065),vec3(.183,.052,.068),steel,0);
        box(vec3(float(i)*.42,y-.38,h+.15),vec3(.083,.025,.008),white,0);
    }
}

#if defined(VIEW_CHASE) || defined(VIEW_FEEDS)
// Shallow dished covers close the forward ends of the engines and reservoirs.
void endCover(vec3 centre,float radius,float depth,vec3 paint) {
    vec3 scale=vec3(radius,radius,depth);
    vec3 o=(ro-centre)/scale,v=dir/scale;
    float a=dot(v,v),b=dot(o,v);
    vec3 closest=o-v*(b/a);
    float span=1.-dot(closest,closest);
    if(span<0.) return;
    float t=-b/a-sqrt(span/a);
    vec3 p=o+t*v;
    if(t<.005 || t>=scene.t || p.z>0.) return;
    float r=length(p.xy);
    vec3 c=paint;
    if(r>.95 || abs(r-.68)<.022) c=steel;
    if(radius>1.) {
        if(r>.73 && r<.88) c=orange;
        if(r<.55) c=steel;
        if(r<.46) c=fract(p.y*19.)<.65?dark:steel;
        if(abs(r-.61)<.028 && abs(fract(atan(p.y,p.x)*2.54648)-.5)<.095) c=dark;
    }
    scene=Hit(t,c,normalize(p/scale));
}

// Map the local bell's +Z axis to the exhaust direction.
mat3 bellFrame(float side,bool lift) {
    mat3 base=lift?mat3(1,0,0, 0,0,1, 0,-1,0):mat3(1.);
    vec4 thrust=nozzles[side<0.?0:1];
    vec2 lateral=lift?thrust.zw:thrust.xy;
    vec3 z=vec3(-lateral,sqrt(1.-dot(lateral,lateral)));
    vec3 x=normalize(vec3(z.z,0,-z.x));
    return base*mat3(x,cross(z,x),z);
}

vec3 engineAxis(float side,float h) {return vec3(side*4.46,3.18,h-1.32);}
vec3 jetBlock(float side,float end,float h) {return vec3(side*6.25,2.91,h-5.31+end*2.89);}
vec3 liftExit(float side,float h) {return vec3(side*3.12,.87,h-4.9);}
// Pivot at the throat so the exit rim sweeps across the fixed collar.
vec3 mainPivot(vec3 axis) {return axis-vec3(0,0,.87);}
vec3 liftPivot(float side,float h) {return liftExit(side,h)+vec3(0,1,0);}

// The buckets swing in from above and below. Fixed cheek plates hold
// the pivot pins and leave an opening for the redirected gas.
void reverser(vec3 axis,float extension) {
    if(!inRay(axis+vec3(0,0,1.27),vec3(1.43,1.64,1.85))) return;
    vec3 origin=ro,ray=dir;
    for(int i=-1;i<=1;i+=2) {
        float k=float(i);
        vec3 pivot=axis+vec3(0,k*1.36,1.2);
        // The cheek covers the side of the nozzle up to the hinge.
        box(axis+vec3(k*1.19,0,.77),vec3(.061,1.15,.56),steel,6);
        box(axis+vec3(k*1.25,0,.78),vec3(.028,.84,.32),dark*1.8,6);
        for(int j=-1;j<=1;j+=2) {
            vec3 pin=pivot+vec3(j*1.16,0,0);
            box(pin-vec3(0,.21*k,.74),vec3(.098,.29,.87),steel,6);
            box(pin,vec3(.172,.175,.175),orange,6);
            float before=scene.t;
            frame((origin-pin).zyx,ray.zyx);
            tube(vec3(0,0,.21),.124,0.,.42,dark);
            tube(vec3(0,0,.22),.071,0.,.44,steel*1.6);
            if(scene.t<before) scene.n=scene.n.zyx;
            frame(origin,ray);
        }
        vec3 local=origin-pivot,v=ray;
        mat2 hinge=yaw(k*asin(1.36/1.72)*extension);
        frame(vec3(local.x,hinge*local.yz),vec3(v.x,hinge*v.yz));
        float previous=scene.t;
        box(vec3(0,0,.86),vec3(1.12,.067,.86),steel,6);
        for(int j=-1;j<=1;j+=2)
            box(vec3(j*1.077,-k*.29,.676),vec3(.048,.34,.51),steel,6);
        box(vec3(0,k*.075,.84),vec3(.96,.033,.66),dark*1.65,6);
        for(int j=-1;j<=1;j++)
            box(vec3(j*.79,k*.126,.83),vec3(.041,.04,.71),steel*1.38,0);
        box(vec3(0,0,1.63),vec3(1.06,.081,.083),gold,2);
        if(scene.t<previous) scene.n.yz=transpose(hinge)*scene.n.yz;
        frame(origin,ray);
    }
}

void enginePod(float side,float h,float thrust,float nav,float extension) {
    vec3 axis=engineAxis(side,h);
    endCover(axis-vec3(0,0,7.54),1.63,.72,white*.87);
    tube(axis,1.63,1.33,7.54,white*.78);
    tube(axis+vec3(0,0,.12),1.45,1.28,.32,steel);
    tube(axis-vec3(0,0,.09),1.32,1.03,.28,dark);
    mat3 bell=bellFrame(side,false);
    vec3 origin=ro,ray=dir;
    float previous=scene.t;
    vec3 pivot=mainPivot(axis);
    frame(pivot+(origin-pivot)*bell,ray*bell);
    tube(axis+vec3(0,0,.51),1.15,1.04,.82,steel*1.65);
    tube(axis+vec3(0,0,.53),1.16,1.02,.09,orange);
    tube(axis+vec3(0,0,.27),1.05,.93,1.1,dark*1.6);
    tube(axis-vec3(0,0,.62),.94,.68,.4,steel);
    tube(axis-vec3(0,0,.94),.69,.60,.26,steel*1.7);
    vec3 hot=vec3(.68,1.28,1.8)*sqrt(max(0.,thrust));
    tube(axis-vec3(0,0,1.1),.62,0.,.09,dark*.28+hot);
    tube(axis-vec3(0,0,1.07),.25,0.,.1,steel*.72);
    reverser(axis,extension);
    if(scene.t<previous) scene.n=bell*scene.n;
    frame(origin,ray);
    // Retaining bands and an outboard reservoir with a painted end cap.
    for(int i=0;i<3;++i)
        tube(axis-vec3(0,0,.68+2.67*float(i)),1.675,1.61,.14,steel);
    vec3 tank=axis+vec3(side*1.79,-.27,-1.41);
    endCover(tank-vec3(0,0,5.17),.54,.34,orange);
    tube(tank,.54,0.,5.17,orange);
    tube(tank+vec3(0,0,.04),.45,0.,.06,steel);
    tube(tank+vec3(0,0,.095),.30,0.,.09,orange);
    for(int j=-1;j<=1;j+=2)
        box(jetBlock(side,float(j),h),vec3(.32),steel,11);
    vec3 lens=mix(dark,side<0.?red:green,nav);
    tube(tank+vec3(0,.414,.14),.104,0.,.09,lens);
    tube(tank-vec3(0,0,5.78),.115,0.,.10,lens);
}

// Clip a ray against a closed convex part. Keep the normal of the entry
// plane. An exit before the entry means that the ray missed the part.
void clipPlane(inout Hit entry,inout Hit leave,vec3 o,vec3 n,float bound) {
    float slope=dot(n,dir),gap=bound-dot(n,o);
    if(slope<0.) {
        float t=gap/slope;
        if(t>entry.t) {entry.t=t;entry.n=n;}
    } else if(slope>0.) {
        float t=gap/slope;
        if(t<leave.t) {leave.t=t;leave.n=n;}
    } else if(gap<0.) leave.t=-1.;
}

// The cargo roof is a half ellipse with a flat rear and a raked front cap.
void cargoRoof(float h) {
    vec3 o=ro-vec3(0,4.42,h-.18);
    vec2 size=vec2(3.05,1.67);
    vec2 q=o.xy/size,v=dir.xy/size;
    float a=dot(v,v),b=dot(q,v),disc=b*b-a*(dot(q,q)-1.);
    if(disc<0.) return;
    Hit entry=Hit(.005,white,vec3(0));
    Hit leave=Hit(1.e15,white,vec3(0));
    if(a>1.e-12) {
        float t=(-b-sqrt(disc))/a;
        if(t>entry.t) {
            entry.t=t;
            entry.n=vec3((q+t*v)/size,0);
        }
        leave.t=(-b+sqrt(disc))/a;
    } else if(dot(q,q)>1.) return;
    clipPlane(entry,leave,o,vec3(0,0,1),0.);
    clipPlane(entry,leave,o,vec3(0,.82,-1),7.4);
    clipPlane(entry,leave,o,vec3(0,-1,0),0.);
    if(entry.t>min(leave.t,scene.t) || entry.t<=.005) return;
    vec3 p=o+entry.t*dir;
    vec2 uv=p.xy/size;
    vec3 c=white,n=normalize(entry.n);
    if(n.z>.5) {
        float r=length(uv);
        n=normalize(vec3(uv*smoothstep(.96,1.,r),1.));
        c*=.75+.14*uv.y;
        if(r>.81) c=orange;
        if(r>.94 || r<.77 && r>.746) c=steel;
        if(r>.97 || abs(p.x)<.64) c=dark;
        if(abs(p.x)>.68 && abs(p.x)<1.74 && p.y>.95 && p.y<1.27)
            c=fract(p.x*15.)<.62?dark:steel;
    } else if(n.z<-.5) {
        float r=length(uv);
        if(r>.77) c=orange;
        if(r>.94 || r<.73 && r>.70 || p.y<.09) c=steel;
        vec2 vent=abs(vec2(abs(p.x)-.96,p.y-.61));
        if(vent.x<.75 && vent.y<.30 && r<.68)
            c=fract(p.y*14.)<.76?dark:steel;
    } else if(n.y<0.) c=steel;
    else {
        if(abs(p.x)<1.42) c=orange;
        if(fract(-p.z*.61)<.059 || abs(abs(p.x)-1.52)<.09) c=steel;
    }
    scene=Hit(entry.t,c,n);
}

// Window openings are the same on the way in and on the way out.
// A positive distance is inside the perimeter of the rubber seal.
float windowEdge(vec3 p,vec3 plane) {
    float x=abs(p.x),y=p.y,z=p.z;
    float cheek=1.65-x-.52*y+.85*z;
    if(plane.z<0.) {
        if(plane.x!=0.) return min(min(z-.46*y,2.66-x-.18*y),min(1.62-y,y-.04));
        if(plane.y>0.) return min(min(cheek,1.62-y),y-.04);
        return min(min(x-.388,1.55-x),min(-y-.15,y+1.08));
    }
    if(plane.x!=0. && plane.y>0.)
        return min(min(cheek,3.06-z),min(1.55-y,y-.04));
    return -1.;
}

// Keep the pane separate from the nearest solid so an engine or the
// visor can hide it. Only rays through glass need to test the furniture.
Hit pane;
float paneExit;
void cabInterior(vec3 o,Hit entry,Hit leave) {
    pane=entry;
    pane.n=normalize(entry.n);
    paneExit=leave.t;
    if(leave.t<scene.t) {
        vec3 farPoint=o+dir*leave.t;
        float edge=windowEdge(farPoint,leave.n);
        if(edge<=.082) scene=Hit(leave.t,edge<0.?steel:dark,-normalize(leave.n));
    }
    vec3 saved=ro;
    ro=o;
    // Bulkhead, sliding door and overhead light.
    box(vec3(0,.12,3.31),vec3(2.31,1.66,.04),steel,3);
    box(vec3(0,.06,3.23),vec3(.76,1.32,.06),dark,0);
    box(vec3(0,.06,3.15),vec3(.66,1.22,.04),white*.59,0);
    box(vec3(0,.54,3.08),vec3(.54,.48,.035),steel,6);
    box(vec3(.5,.04,3.06),vec3(.04,.17,.045),orange,0);
    box(vec3(0,1.48,3.12),vec3(1.44,.041,.08),mix(dark,light,cabinLight),0);
    // The pedestal stays fixed. Turn the simplified chair seen through the glass.
    box(vec3(0,-.88,1.95),vec3(.25,.52,.25),steel,0);
    vec3 ray=dir;
    float previous=scene.t;
    mat2 swivel=yaw(chairYaw);
    vec2 pivot=vec2(0,1.95);
    ro.xz=pivot+(ro.xz-pivot)*swivel;
    dir.xz=dir.xz*swivel;
    inv=1./(dir+vec3(1.e-8));
    box(vec3(0,-.24,1.95),vec3(.51,.16,.45),dark,0);
    box(vec3(0,.34,2.27),vec3(.5,.61,.15),dark,6);
    box(vec3(0,1.08,2.29),vec3(.34,.21,.16),dark*1.46,6);
    box(vec3(0,.42,2.104),vec3(.25,.44,.022),steel*.56,0);
    for(int k=-1;k<=1;k+=2) {
        box(vec3(.32*k,.53,2.10),vec3(.048,.43,.027),gold*.82,0);
        box(vec3(.58*k,.15,1.92),vec3(.09,.079,.34),steel,0);
    }
    box(vec3(.57,.14,1.49),vec3(.14,.10,.21),steel,0);
    box(vec3(.56,.34,1.55),vec3(.049,.16,.063),dark,0);
    box(vec3(-.79,.075,1.79),vec3(.145,.077,.25),steel,0);
    if(scene.t<previous) scene.n.xz=swivel*scene.n.xz;
    frame(o,ray);
    // The distant cab uses the same poses at the scale of its simplified seat.
    for(int i=0;i<4;i+=2) {
        vec3 centre=vec3(0,.95,1.85)+1.42*drinks[i].xyz;
        if(centre.z>3.3 || !inRay(centre,vec3(.25))) continue;
        vec4 q=drinks[i+1];
        vec3 a=o-centre;
        frame(a+2.*cross(-q.xyz,cross(-q.xyz,a)+q.w*a),
              ray+2.*cross(-q.xyz,cross(-q.xyz,ray)+q.w*ray));
        float t=scene.t;
        box(vec3(0),vec3(.06,i==0?.18:.11,.06),i==0?vec3(.11,.53,.73):gold*.58,6);
        if(scene.t<t) scene.n+=2.*cross(q.xyz,cross(q.xyz,scene.n)+q.w*scene.n);
        frame(o,ray);
    }
    // The backs of the dashboard housings face the windscreen.
    box(vec3(0,.044,.64),vec3(1.53,.125,.21),dark,0);
    box(vec3(0,.23,.73),vec3(.94,.15,.14),steel,9);
    box(vec3(0,.38,.71),vec3(1.,.023,.21),dark,0);
    box(vec3(-1.18,.37,.8),vec3(.13,.237,.06),dark,0);
    ro=saved;
}

void cabShell(float h) {
    // Local origin at the lower edge of the main windscreen.
    vec3 o=ro-vec3(0,2.58,h-10.95);
    Hit entry=Hit(.005,white,vec3(0));
    Hit leave=Hit(1.e15,white,vec3(0));
    clipPlane(entry,leave,o,vec3(0,.46,-1),0.);
    clipPlane(entry,leave,o,vec3(0,-.68,-1),0.);
    clipPlane(entry,leave,o,vec3(0,1,0),1.87);
    clipPlane(entry,leave,o,vec3(0,-1,0),1.53);
    clipPlane(entry,leave,o,vec3(0,0,1),3.58);
    for(int i=-1;i<=1;i+=2) {
        clipPlane(entry,leave,o,vec3(i,.18,0),2.66);
        clipPlane(entry,leave,o,vec3(i,.52,-.85),1.65);
        clipPlane(entry,leave,o,vec3(i,-.62,0),3.11);
    }
    if(entry.t>min(leave.t,scene.t) || entry.t<=.005) return;
    vec3 p=o+entry.t*dir,n=normalize(entry.n);
    float x=abs(p.x),y=p.y,z=p.z;
    float edge=windowEdge(p,entry.n);
    vec3 c=white;
    if(abs(n.x)>.95) {
        if(abs(z-3.22)<.022 || abs(y+.74)<.024) c=steel;
        if(abs(z-2.82)<.21 && abs(y+.39)<.08) c=dark;
    } else if(n.y>.99) {
        c=steel*1.5;
        if(abs(x-1.75)<.09 || abs(z-2.85)<.045) c=dark;
        if(x<1.45 && abs(z-2.13)<.73) c=white*.86;
    }
    if(abs(y+.055)<.095 || y< -1.14) c=steel;
    if((y>1.58 && n.y<.99) || abs(y+1.06)<.075) c=orange;
    if(n.x!=0. && y<-.16 && y>-.88 && z<1.76) {
        float panel=min(min(z+.68*y,1.76-z),min(-y-.16,y+.88));
        if(panel>.05 && panel<.08) c=steel;
        if(panel>.16 && z>1.14) c=fract(y*13.)<.47?dark:steel;
    }
    if(edge>0.) c=edge<.028?steel:dark*.6;
    if(edge>.082) {
        bool windscreen=entry.n.z<0. && entry.n.y>0. && entry.n.x==0.;
        float angle=1.5*fittings.y;
        vec2 arm=vec2(x-.10,(y-.16)*1.1);
        vec2 blade=mat2(cos(angle),-sin(angle),sin(angle),cos(angle))*arm;
        if(!windscreen || abs(blade.x-.68)>.66 || abs(blade.y)>.023) {
            cabInterior(o,entry,leave);
            return;
        }
    }
    scene=Hit(entry.t,c,n);
}

void truckCab(float h,float headlights,float hazard) {
    cabShell(h);
    // Rain visor, marker lamps and a replaceable bumper with two tow points.
    box(vec3(0,4.31,h-10.15),vec3(1.65,.064,.35),steel,0);
    box(vec3(0,1.11,h-10.03),vec3(2.24,.21,.25),dark,0);
    box(vec3(0,1.15,h-10.29),vec3(.47,.154,.026),white,7);
    for(int i=-1;i<=1;i+=2) {
        float k=float(i);
        box(vec3(k*1.34,4.32,h-10.51),vec3(.18,.045,.02),gold,0);
        box(vec3(k*1.34,1.1,h-10.31),vec3(.19,.105,.06),orange,0);
        box(vec3(k*1.34,1.1,h-10.38),vec3(.095,.046,.02),dark,0);
        box(vec3(k*1.83,1.86,h-10.32),vec3(.45,.27,.34),dark,0);
        box(vec3(k*1.82,1.92,h-10.67),vec3(.345,.12,.024),mix(steel*1.9,light,headlights),0);
        box(vec3(k*1.83,1.69,h-10.67),vec3(.34,.041,.025),mix(orange,light*gold,hazard),0);
        box(vec3(k*2.44,1.36,h-8.75),vec3(.34,.09,.93),steel,0);
    }
}

#include "service.glsl"
void ship(float h,float y,bool locked,float retracted,float thrust,vec4 lamps,float headlights,float extension) {
    if(!inRay(vec3(0,3,h-4.65),vec3(7.,3.5,6.8))) return;
    if(inRay(vec3(0,2.4,h),vec3(portSize.x+.18,2.5,.3))) loadingFace(h,y);
    // The cargo deck projects from the open rear hatch between two engine pods.
    vec3 latchLight=locked?green:vec3(1.35,.64,.06);
    vec3 workLight=mix(steel,light,lamps.w);
    float height=1.74*(1.-accessState.x);
    if(height>0.) {
        box(vec3(.43,4.49-height,h-.05),vec3(1.76,height,.09),white,10);
        for(int i=-1;i<=1;i+=2) {
            float x=.43+float(i);
            box(vec3(x,4.49-height,h+.06),vec3(.046,height,.04),steel,0);
            box(vec3(x,4.59-2.*height,h+.12),vec3(.21,.049,.044),dark,0);
        }
    }
    airstair(vec3(-2.15,y,h),1.76,accessState.y);
    box(vec3(-2.15,3.39,h),vec3(.57,.25,.12),white,3);
    box(vec3(.43,2.92,h+.05),vec3(.58,.31,.04),white,7);
    box(vec3(0,6.12,h-3.8),vec3(.22,.081,.19),mix(dark,red,lamps.z),0);
    box(vec3(0,2.65,h-5.34),vec3(2.76,1.82,2.24),white,3);
    box(vec3(0,2.83,h-3.05),vec3(2.03,1.84,.13),dark,3);
    box(vec3(0,2.85,h-2.9),vec3(1.2,.09,.05),latchLight,0);
    box(vec3(0,y-.25,h-2.8),vec3(2.5,.25,2.8),steel,3);
    box(vec3(0,y-.095,h+.01),vec3(2.52,.095,.04),gold,2);
    if(inRay(vec3(0,2.7,h-9.18),vec3(3.,1.85,1.82)))
        truckCab(h,headlights,lamps.y);
    cargoRoof(h);
    serviceDoors(h);
    box(vec3(0,4.48,h-3.),vec3(2.64,.083,2.8),steel,0);
    box(vec3(0,4.87,h-.17),vec3(1.72,.25,.08),dark,0);
    box(vec3(0,4.87,h-.08),vec3(1.29,.065,.04),workLight,0);
    box(vec3(0,5.38,h-.13),vec3(.46,.24,.11),white,7);
    for(int i=0;i<2;i++) {
        float k=i==0?-1.:1.;
        box(vec3(k*2.4,2.85,h-2.64),vec3(.46,1.8,2.39),white,3);
        box(vec3(k*2.36,2.78,h-.155),vec3(.23,1.92,.13),orange,0);
        box(vec3(k*2.105,2.58,h-.06),vec3(.035,1.48,.065),latchLight,0);
        box(vec3(k*1.78,y+.025,h-1.43),vec3(.055,.025,1.43),gold,0);
        box(vec3(k*2.93,2.82,h-5.),vec3(.28,.83,2.45),steel,3);
        if(inRay(vec3(k*4.8,3.18,h-4.),vec3(2.13,2.04,5.96))) enginePod(k,h,thrust,lamps.x,extension);
        // Each oleo carries two tyres on a steering knuckle.
        vec3 savedOrigin=ro,savedRay=dir;
        float previous;
        for(int j=-1;j<=1;j+=2) {
            int index=(j<0?0:2)+i;
            vec3 centre=vec3(k*4.34,.43+retracted,h-4.9+1.7*j);
            if(!inRay(centre+vec3(0,.58,0),vec3(.7,1.12,.7))) continue;
            previous=scene.t;
            frame(savedOrigin.xzy,savedRay.xzy);
            vec3 foot=centre.xzy;
            tube(foot+vec3(0,0,1.57-retracted),.23,0.,.62,steel);
            tube(foot+vec3(0,0,1.-retracted),.26,0.,.12,orange);
            tube(foot+vec3(0,0,1.02-retracted*.5),.13,0.,1.04-retracted*.5,white);
            if(previous>scene.t) scene.n=scene.n.xzy;
            float angle=j<0?tyres[i]:0.;
            vec3 o=savedOrigin-centre,r=savedRay;
            o.xz=yaw(angle)*o.xz;
            r.xz=yaw(angle)*r.xz;
            previous=scene.t;
            frame(o.zyx,r.zyx);
            tube(vec3(0,0,.42),.112,0.,.84,steel);
            for(int a=-1;a<=1;a+=2) {
                float hub=.276*a;
                tube(vec3(0,0,hub+.135),.43,.23,.27,dark*.54);
                tube(vec3(0,0,hub+.126),.236,0.,.252,steel*1.5);
                tube(vec3(0,0,hub+.14),.113,0.,.28,steel);
            }
            if(previous>scene.t) {
                vec3 p=o+scene.t*r;
                float rad=length(p.yz);
                float phase=atan(p.y,p.z)+axleSpin[index];
                if(rad>.414 && fract(phase*9.55)<.12) scene.c*=.45;
                if(rad>.16 && rad<.199 && fract(phase*1.91)<.36) scene.c=dark;
                if(rad>.31 && rad<.385 && cos(phase)>.991) scene.c=white;
                scene.n=scene.n.zyx;
                scene.n.xz=yaw(-angle)*scene.n.xz;
            }
            frame(savedOrigin,savedRay);
        }
        // Lift bells face down between the struts.
        if(inRay(liftPivot(k,h),vec3(2.1))) {
            previous=scene.t;
            mat3 lift=bellFrame(k,true);
            frame((savedOrigin-liftPivot(k,h))*lift,savedRay*lift);
            tube(vec3(0,0,1),.72,.58,1.34,steel);
            tube(vec3(0,0,1.02),.74,.62,.11,orange);
            tube(vec3(0,0,.82),.58,0.,.12,dark);
            if(previous>scene.t) scene.n=lift*scene.n;
            frame(savedOrigin,savedRay);
        }
        // Bolt-on service cabinets, rear running lights and protected bump stops.
        if(k>0. && inRay(vec3(k*2.6,2.6,h),vec3(.7,2.,.4))) {
            box(vec3(k*2.68,2.75,h-.09),vec3(.31,1.76,.19),steel,0);
            box(vec3(k*2.70,3.41,h+.12),vec3(.25,.76,.05),dark,9);
            box(vec3(k*2.70,1.94,h+.12),vec3(.26,.51,.05),white,3);
            box(vec3(k*2.56,1.98,h+.19),vec3(.034,.14,.035),steel,0);
            box(vec3(k*2.21,1.07,h+.12),vec3(.19,.48,.13),dark,0);
        }
        box(vec3(k*2.48,4.98,h-.14),vec3(.35,.18,.16),dark,0);
        box(vec3(k*2.48,4.98,h+.03),vec3(.27,.093,.02),workLight,0);
        box(vec3(k*4.34,1.48,h-1.79),vec3(1.13,.18,.43),steel,0);
        box(vec3(k*4.34,1.48,h-1.33),vec3(.82,.107,.04),dark,0);
        box(vec3(k*4.87,1.48,h-1.28),vec3(.21,.055,.034),mix(dark,red,max(lamps.x,lamps.y)),0);
        box(vec3(k*4.28,1.48,h-1.28),vec3(.28,.061,.034),white,0);
        box(vec3(k*3.,.81,h-2.9),vec3(.63,.095,.09),workLight,0);
    }
}
#endif
