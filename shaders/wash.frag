#version 450
#extension GL_GOOGLE_include_directive : require
layout(set=2,binding=0) uniform sampler2D labels;
layout(set=2,binding=1) uniform sampler2D film;
layout(set=3,binding=0,std140) uniform Service {
    vec4 eye,viewX,viewY,viewZ,platform,tip,aim,portSize;
    vec4 oil[2],rack,tools,strokes,testing;
    vec4 drinks[4];
};
layout(location=0) out vec4 color;
#define VIEW_CHASE 1
#define chairYaw testing.z
const vec4 rockers[1]=vec4[](vec4(0));
const vec4 nozzles[2]=vec4[](vec4(0),vec4(0));
const vec4 fittings=vec4(0),tyres=vec4(0),axleSpin=vec4(0),accessState=vec4(0);
const float cabinLight=.2;
#include "random.glsl"
#include "freighter.glsl"
#include "grime.glsl"

// Rounded pipes, hydraulic links, limbs and the business end of the lance.
void rod(vec3 start,vec3 end,float r,vec3 c) {
    vec3 v=end-start,u=ro-start;
    float vv=dot(v,v),dv=dot(dir,v),uv=dot(u,v),du=dot(dir,u);
    float a=vv-dv*dv,b=vv*du-uv*dv;
    float disc=b*b-a*(vv*(dot(u,u)-r*r)-uv*uv);
    if(disc<0.) return;
    float t=(-b-sqrt(disc))/max(a,.0000001);
    float k=clamp((uv+t*dv)/vv,0.,1.);
    vec3 centre=start+k*v;
    if(k==0. || k==1.) {
        vec3 o=ro-centre;
        float s=dot(dir,o),d=s*s-dot(o,o)+r*r;
        if(d<0.) return;
        t=-s-sqrt(d);
    }
    if(t>.005 && t<scene.t) scene=Hit(t,c,normalize(ro+t*dir-centre));
}

void liftRig() {
    vec3 base=platform.xyz;
    vec3 floorPoint=vec3(base.x,0,base.z);
    if(inRay(base+vec3(0,.5,0),vec3(1.2,1.,1.2))) {
        box(base-vec3(0,.084,0),vec3(.91,.085,.78),teal,6);
        for(int i=-1;i<=1;i+=2) {
            float x=.87*i,z=.74*i;
            box(base+vec3(x,.08,0),vec3(.035,.08,.75),gold,0);
            box(base+vec3(0,.08,z),vec3(.87,.08,.035),gold,2);
            for(int j=1;j<=2;++j) {
                vec3 h=base+vec3(0,.49*j,0);
                rod(h+vec3(x,0,-.74),h+vec3(x,0,.74),.024,gold);
                rod(h+vec3(-.87,0,z),h+vec3(.87,0,z),.024,gold);
            }
            for(int k=-1;k<=1;k+=2) {
                vec3 post=base+vec3(x,0,.74*k);
                rod(post,post+vec3(0,.98,0),.029,gold);
            }
        }
    }
    if(viewZ.w>.5) {
        box(floorPoint+vec3(0,.27,0),vec3(.89,.16,.67),teal,6);
        float stepY=(base.y-.59)/5.;
        float halfSpan=.5*sqrt(2.28-stepY*stepY);
        for(int i=-1;i<=1;i+=2) {
            for(int k=-1;k<=1;k+=2) {
                vec3 wheel=floorPoint+vec3(.64*i,.194,.66*k);
                tube(wheel+vec3(0,0,.11),.19,0.,.22,dark);
                tube(wheel+vec3(0,0,.12),.11,0.,.24,steel);
            }
            for(int j=0;j<5;++j) {
                vec3 pin=floorPoint+vec3(0,.43+j*stepY,.45*i);
                rod(pin+vec3(-halfSpan,0,0),pin+vec3(halfSpan,stepY,0),.066,teal);
                rod(pin+vec3(halfSpan,0,0),pin+vec3(-halfSpan,stepY,0),.066,steel);
                rod(pin+vec3(0,stepY*.5,0),pin+vec3(0,stepY*.5,.10*i),.082,gold);
            }
            vec3 hip=base+vec3(0,.84,0);
            rod(hip,base+vec3(.17*i,.10,0),.116,dark);
            rod(hip+vec3(0,.49,0),tip.xyz-aim.xyz*(.4-.13*i),.075,orange);
        }
        rod(base+vec3(0,.88,0),base+vec3(0,1.3,0),.218,orange);
        rod(base+vec3(0,1.09,0),base+vec3(0,1.13,0),.226,white);
        rod(base+vec3(0,1.54,0),base+vec3(0,1.65,0),.146,gold);
    }
    if(tools.x>.5) {
        partsTray(base);
        return;
    }
    vec3 a=aim.xyz,b=normalize(cross(a,vec3(0,1,0))),c=cross(b,a);
    vec3 end=tip.xyz,grip=end-a*.49;
    // Brass quick coupling, reinforced hose and insulated glove.
    rod(grip-c*.32,grip-c*.17,.024,dark);
    rod(grip-c*.185,grip-c*.13,.029,gold);
    rod(grip,grip-c*.15,.036,dark);
    rod(grip-c*.09,grip-c*.26+b*.05,.065,orange);
    rod(grip,grip-c*.084,.056,steel);
    for(int j=0;j<4;++j) {
        vec3 knuckle=grip-c*(.027+.025*j);
        rod(knuckle-b*.042,knuckle+b*.024,.015,dark);
    }
    rod(grip-b*.048-c*.055,grip-b*.046-a*.027,.021,steel);
    rod(grip,grip+.094*a,.059,orange);
    rod(grip,end,.017,white);
    rod(grip,grip+.17*a,.041,dark);
    for(int i=0;i<6;++i) {
        vec3 ring=grip+a*(.023*i);
        rod(ring,ring+a*.006,.043,steel);
    }
    rod(end-a*.105,end-a*.045,.032,gold);
    rod(end-a*.068,end-a*.026,.04,dark);
    rod(end-a*.032,end,.031,tip.w>.5?vec3(.08,.49,.91):white);
}

// Use the same finite banks of fluorescent tubes for the ceiling and
// its reflection. Blur the reflected edges on the rough deck.
float ceilingStrips(vec2 p,float blur) {
    vec2 tile=fract(p*vec2(.16,.17));
    vec2 edge=abs(tile-vec2(.5,.575))-vec2(.046,.425);
    vec2 fade=1.-smoothstep(-vec2(blur),vec2(blur),edge);
    vec2 wall=abs(p+vec2(0,5))-vec2(15,14);
    return fade.x*fade.y*(1.-smoothstep(-.65,0.,max(wall.x,wall.y)));
}

// Two grated channels lead to the reclaim sump.
vec3 lockRoom(vec3 p,vec3 n,vec3 ray) {
    if(n.y>.5) {
        float footprint=1.28*scene.t/(viewY.w*max(.08,-ray.y));
        float grain=noise(p.xz*52.);
        grain=mix(grain,.5,smoothstep(.007,.04,footprint));
        float mottling=noise(p.xz*.92)*.68+noise(p.xz*4.4)*.32;
        vec2 grid=abs(fract(p.xz*.5)-.5);
        vec3 c=mix(steel*.62,steel*.91,mottling);
        float seam=.5-max(grid.x,grid.y);
        float width=max(.004,.35*footprint);
        c*=1.-.42*(1.-smoothstep(0.,width,seam))*.004/width;
        if(abs(abs(p.x)-7.25)<.067 || abs(abs(p.z+5.25)-6.)<.062) c=gold*.85;
        float gutter=abs(abs(p.x)-7.63);
        float slots=mix(step(.6,fract(p.z*16.)),.4,smoothstep(.015,.07,footprint));
        if(gutter<.21) c=gutter>.186?steel:mix(dark*.3,steel*.92,slots);
        float shadow=1.-smoothstep(.05,2.25,length(max(abs(p.xz+vec2(0,5.2))-vec2(5.6,4.75),0.)));
        c*=1.-shadow*.65;
        c*=.42+.58*smoothstep(.5,1.4,length(p.xz-platform.xz));
        float wet=smoothstep(.51,.69,noise(p.xz*.68)*.67+mottling*.33+
                             min(.3,portSize.w*.0001)*exp(-gutter*.38));
        vec2 ceiling=p.xz+12.*ray.xz/max(.001,-ray.y);
        ceiling+=.26*(vec2(mottling,grain)-.5);
        float reflection=ceilingStrips(ceiling,.075)*wet*(1.-shadow)*smoothstep(.18,.29,gutter);
        return c*(.9+.19*grain-.19*wet)+.16*reflection*vec3(.8,.91,1.);
    }
    float grain=hash(floor((p.xz+p.y)*155.));
    vec2 uv=vec2(abs(n.x)>.5?p.z:p.x,p.y);
    if(n.y<-.5) uv=p.xz;
    vec3 c=steel*(1.07+.32*grain+.42*smoothstep(1.,7.,uv.y));
    float rib=abs(fract(uv.x*.2)-.5);
    if(rib<.036) c=dark*1.25;
    if(fract(uv.y*1.5)<.026) c*=.72;
    if(n.y<-.5) {
        c=mix(c*.43,light,ceilingStrips(p.xz,.002));
    } else {
        if(p.y<2.34) c=teal*.73;
        if(abs(p.y-2.45)<.11) c=gold;
        if(abs(n.z)>.5 && abs(p.x)<9.7 && p.y<9.) {
            c=steel*(.74+.13*fract(p.y*2.2));
            if(fract(p.y*2.2)<.046) c=dark;
            if(abs(p.x)>9.24 || p.y>8.58) c=caution(p.x+p.y);
            if(abs(p.x)<.1) c=dark;
            if(abs(p.y-2.4)<.19) c=orange;
            if(abs(abs(p.x)-8.81)<.06 && p.y<8.27) c=green;
        }
        if(abs(p.y-9.7)<.15 && rib>.08) c=light;
        c*=.65+.31*smoothstep(0.,6.,p.y);
    }
    return c;
}

vec3 mist(vec3 c,vec3 ray,float t) {
    if(platform.w==0.) return c;
    vec3 o=eye.xyz-tip.xyz,a=aim.xyz;
    float fan=tip.w>.5?.105:.158;
    float cosine=dot(ray,a);
    float nearT=clamp((dot(o,a)*cosine-dot(o,ray))/max(.00001,1.-cosine*cosine),0.,t);
    // A narrow coherent core breaks up into a wider fan of droplets.
    float fog=0.;
    vec3 tipRay=-o, target=tipRay+a*aim.w;
    vec3 line=normalize(cross(tipRay,a));
    float alongRay=dot(ray,cross(line,tipRay));
    float span=dot(normalize(target),cross(line,tipRay));
    float u=alongRay/max(.0001,span);
    float across=dot(ray,line);
    if(u>0. && u<1. && dot(ray,tipRay)>0. && t>length(tipRay)) {
        float spread=.006+fan*u*u*.54;
        float thread=noise(vec2(across/spread*14.,u*11.-eye.w*28.));
        fog+=exp(-abs(across)/spread)*(1.1+thread*2.)*(1.-.67*u);
    }
    float jitter=hash(gl_FragCoord.xy+floor(eye.w*60.));
    for(int i=0;i<12;++i) {
        float sampleT=mix(0.,min(t,aim.w+1.4),(float(i)+jitter)/12.);
        if(i==0) sampleT=nearT;
        vec3 v=o+ray*sampleT;
        float along=dot(v,a);
        if(along<0. || along>aim.w) continue;
        float radius=.012+fan*along;
        float f=length(v-a*along)/radius;
        fog+=max(0.,1.-f)*(.26+.65*jitter)/(1.+along);
    }
    if(aim.w<10.) {
        vec3 to=aim.w*a-o;
        float r=length(to-ray*clamp(dot(to,ray),0.,t));
        fog+=.43*exp(-r/(.05+.14*aim.w))*jitter;
    }
    return mix(c,tip.w>.5?vec3(.68,.89,1.):vec3(1.),1.-exp(-fog));
}

void main() {
    vec2 uv=(2.*gl_FragCoord.xy-vec2(viewX.w,viewY.w))/viewY.w;
    vec3 ray=normalize(viewZ.xyz+.64*(uv.x*viewX.xyz-uv.y*viewY.xyz));
    frame(eye.xyz,ray);
    scene=Hit(1.e5,vec3(0),vec3(0));
    pane=scene;
    paneExit=0.;
    ship(0.,portSize.z,true,0.,0.,vec4(0),0.,0.);
    if(pane.t<scene.t) scene=Hit(pane.t,vec3(.073,.171,.222),pane.n);
    float shipT=scene.t;
    liftRig();
    vec3 c;
    if(scene.t>100.) {
        vec3 span=(vec3(0,6,-5)-ro)*inv+abs(inv)*vec3(15,6,14);
        scene.t=min(span.x,min(span.y,span.z));
        vec3 n=-sign(ray)*step(span,vec3(scene.t));
        c=lockRoom(ro+scene.t*ray,n,ray);
    } else {
        vec3 n=scene.n,p=ro+scene.t*ray;
        vec3 r=reflect(ray,n);
        float shine=.14+.72*pow(max(0.,r.y),9.)+.37*pow(abs(r.x),28.);
        c=scene.c;
        if(scene.t==shipT && max(c.r,max(c.g,c.b))<=1.) c=grime(c,p,0.,shine);
        vec3 key=normalize(vec3(6.,10.,3.)-p);
        vec3 fill=normalize(vec3(-8.,8.,-11.)-p);
        c*=vec3(.45,.52,.59)+vec3(.84,.76,.64)*max(0.,dot(n,key))+
            vec3(.41,.51,.62)*max(0.,dot(n,fill))+.16*n.y;
        c+=.13*shine;
        c*=.7+.3*smoothstep(0.,1.5,p.y);
    }
    color=vec4(mist(c,ray,scene.t),1.);
}
