#version 450
#extension GL_GOOGLE_include_directive : require
#include "instruments.glsl"
#include "camera.glsl"
#include "player.glsl"
layout(set=2,binding=1) uniform sampler2D atmosphere;
#include "surface.glsl"
layout(location=0) out vec4 color;
#include "cabin-light.glsl"

// The climate axis puts the practice pad in the temperate belt. The
// height field supplies both ocean coasts and enclosed lake shores.
vec3 landscape(vec3 hit,vec3 d,float fine,float rock,float grain,float distance) {
    vec3 vertical=normalize(hit);
    vec3 p=vertical*(viewZ.w*.001);
    float fromPad=length(p-vec3(0,viewZ.w*.001,0));
    float coast=continent(p);
    float h=max(0.,(length(hit)-viewZ.w)*.001);
    float latitude=abs(dot(vertical,vec3(0,.6,-.8)));
    float temperature=1.-latitude*latitude-.29*h+.14*(terrainNoise(p*.073)-.5);
    if(coast<0.) {
        float gloss=pow(max(0.,dot(reflect(d,vertical),sun)),88.);
        vec3 water=mix(vec3(.026,.125,.245),vec3(.075,.48,.53),exp(coast*45.));
        return mix(vec3(.76,.86,.89),water,smoothstep(.015,.13,temperature))+
               vec3(1.,.86,.6)*gloss*(.72+.24*fine);
    }
    vec2 km=p.xz+.36*(p.y-viewZ.w*.001);
    vec2 field=mat2(.93,.37,-.37,.93)*km*vec2(2.9,4.9)+noise(km*.23);
    float crop=hash(floor(field));
    vec3 grass=mix(vec3(.16,.31,.11),vec3(.55,.56,.23),crop);
    grass*=.74+.28*rock+.19*fine+.12*(grain-.5);
    vec2 edge=abs(fract(field)-.5);
    grass*=1.-.32*smoothstep(.486,.5,max(edge.x,edge.y))*(1.-smoothstep(2.e3,10.e3,distance));
    float wood=noise(km*.42)+.6*rock+.23*fine;
    float moisture=terrainNoise(p*.019+vec3(4,6,9))+.26*(wood-.86);
    vec3 forest=mix(vec3(.06,.18,.16),vec3(.13,.32,.09),smoothstep(.38,.87,temperature));
    forest*=.64+.44*rock+.3*noise(km*2.3);
    vec3 scrub=mix(vec3(.63,.48,.27),vec3(.36,.46,.19),smoothstep(.18,.54,moisture));
    float farms=(1.-smoothstep(6.,18.,fromPad))*(1.-smoothstep(.13,.53,h));
    vec3 turf=mix(scrub,grass,farms);
    float trees=mix(smoothstep(.39,.63,moisture),smoothstep(.88,1.16,wood),farms);
    turf=mix(turf,forest,trees);
    turf=mix(vec3(.24,.39,.135)*(.45+fine+grain*.18),turf,smoothstep(70.,240.,length(km)*1000.));
    turf=mix(vec3(.76,.68,.45),turf,smoothstep(0.,.005,coast));
    vec3 stone=vec3(.39,.355,.33)*(.53+.7*rock+.25*fine);
    turf=mix(turf,stone,1.-smoothstep(.17,.35,temperature));
    float snow=1.-smoothstep(.08,.19,temperature+.13*(rock-.5)+.09*(noise(km*3.5)-.5));
    return mix(turf,vec3(.85,.9,.96)*(.89+.18*rock),snow);
}

// Map slopes keep lighting independent of the view. Screen derivatives
// can span a cliff or even cross into the sky at a ridge.
vec3 terrainNormal(vec3 vertical,float t) {
    vec3 p=vertical*(viewZ.w*.001);
    vec2 gradient=vec2(0);
    if(t>400.) {
        vec2 q=projectMap(p)/mapWidth+.5;
        vec2 dx=vec2(.25/mapSize,0.);
        vec2 dh=textureLod(heights,q+dx,0.).rg-textureLod(heights,q-dx,0.).rg;
        vec2 dv=textureLod(heights,q+dx.yx,0.).rg-textureLod(heights,q-dx.yx,0.).rg;
        gradient=vec2(dot(dh,heightScale),dot(dv,heightScale))*(2.*mapSize/mapWidth);
    }
    if(t<700.) {
        vec2 local=nearbyTerrain(p).ba*2.-1.;
        local/=sqrt(max(.01,1.-dot(local,local)));
        gradient=mix(local,gradient,smoothstep(400.,700.,t));
    }
    return normalize(vertical-gradient.x*mapX-gradient.y*mapY);
}

#include "exterior.glsl"
#include "dust.glsl"
#include "station.glsl"

#ifdef VIEW_CHASE
#include "freighter.glsl"
layout(set=2,binding=4) uniform sampler2D film;
#include "grime.glsl"
#include "exhaust.glsl"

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
    if (pane.t>=scene.t) c=grime(c,p,stick.z,0.);
    float key=max(0.,dot(n,l))*localUp.w;
    float reflected=pow(max(0.,dot(reflect(ray,n),l)),26.)*localUp.w;
    vec3 ambient=vec3(.15,.20,.27)+vec3(.20,.21,.22)*localUp.w;
    vec3 direct=vec3(1.,.89,.72);
    if(practiceWorld) {
        float altitude=dot(normalize(eye.xyz),sun);
        float fill=smoothstep(-.135,.24,altitude)*(1.-smoothstep(9000.,32000.,eye.w));
        ambient+=vec3(.19,.23,.28)*fill*(.77+.23*n.y);
        direct=mix(vec3(1.,.37,.18),vec3(1.,.94,.84),smoothstep(-.02,.26,altitude));
        key*=shipLight.x;
        reflected*=shipLight.x;
        ambient*=shipLight.y;
    }
    vec3 result=c*(ambient+direct*key)+reflected*vec3(.33,.29,.24);
    for(int i=0;i<4;i++) {
        vec3 delta=padLamps[i].xyz-(p-vec3(0,gear.z,-portSize.w));
        if(dot(padLamps[i].xyz,padLamps[i].xyz)>0.)
            result+=c*lamp*max(0.,dot(n,normalize(delta)))*32./(18.+dot(delta,delta));
    }
    if(!practiceWorld && length(terminal.xyz-vec3(0,0,taxiLamp.z))<65.) {
        mat3 lane=terminalToShip();
        vec3 point=terminal.xyz+(ray*scene.t)*lane;
        for(int side=-1;side<=1;side+=2) {
            vec3 v=toFixture(point,float(side));
            result+=c*laneBlue*laneBeam(v)*max(0.,dot(n,lane*v)*inversesqrt(max(.001,dot(v,v))));
        }
    }
    vec2 nozzle=vec2(abs(p.x)-4.46,p.y-3.18);
    if(p.z<-.80 && p.z>-2.6)
        result+=vec3(.27,.56,.84)*max(0.,drive.x)*exp(-dot(nozzle,nozzle)*1.55);
    if(drive.x<0.) {
        vec3 vent=vec3(nozzle.x,abs(nozzle.y)-1.51,p.z+.46);
        result+=vec3(.24,.53,.95)*(-drive.x)*exp(-dot(vent,vent)*1.24);
    }
    float lift=drive.y*exp(-.72*abs(p.y-1.34)-.65*abs(abs(p.x)-3.2));
    result+=vec3(.12,.33,.58)*lift;
    return result;
}

vec3 chaseView(vec3 background,vec3 ray,float distance) {
    // Align the four landing feet with the contact points in the simulation.
    vec3 camera=chase.xyz+vec3(0,gear.z,-portSize.w);
    frame(camera,ray);
    scene=Hit(distance,background,vec3(0));
    pane=scene;
    paneExit=0.;
    ship(0.,drive.z,accessState.w>.5,gear.w*(1.-systems.w),drive.x,signals,systems.x,vents[0].w);
    if(pane.t<scene.t) {
        Panel worker=playerHit(ray);
        if(worker.t>pane.t && worker.t<min(paneExit,scene.t))
            scene=Hit(worker.t,worker.paint,worker.normal);
    }
    vec3 l=shipDirection(normalize(sun));
    vec3 p=camera+ray*scene.t;
    vec3 result=shadeExterior(background,ray,distance,l,p);
    vec3 glow=exhaust();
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

// Project thin streaks along local gravity, with a small crosswind.
vec3 fallingRain(vec3 c,vec3 d) {
    vec3 vertical=normalize(eye.xyz);
    vec3 fall=normalize(vertical-towers[0].xyz*.024);
    vec2 slope=vec2(dot(fall,viewX.xyz),dot(fall,viewY.xyz));
    slope-=dot(fall,d)*vec2(dot(d,viewX.xyz),dot(d,viewY.xyz));
    vec2 p=gl_FragCoord.xy/viewY.w;
    float streak=0.;
    for(int i=0;i<2;++i) {
        vec2 q=p*(i==0?vec2(113.,6.):vec2(175.,11.));
        q.x+=p.y*slope.x*148.;
        float seed=hash(vec2(floor(q.x),i));
        q.y+=seed*30.+weather.x*(7.+seed*4.)*sign(slope.y);
        float r=hash(floor(q));
        vec2 off=fract(q)-vec2(.18+.64*r,.5);
        streak+=smoothstep(.58,.92,r)*exp(-abs(off.x)*14.-abs(off.y)*21.);
    }
    return c+vec3(.64,.76,.85)*weather.z*streak*(.22+.23*localUp.w);
}

// Reconstruct the weather on each side of a skyline independently.
// A quadratic kernel keeps the weights continuous as the view moves.
void sampleAir(vec2 pixel,out vec4 land,out vec4 skyAir,out float coverage) {
    ivec2 centre=ivec2(pixel);
    vec2 f=fract(pixel)-.5;
    vec2 w[3]=vec2[](.5*(.5-f)*(.5-f),.75-f*f,.5*(.5+f)*(.5+f));
    land=skyAir=vec4(0);
    coverage=0.;
    for(int y=0;y<3;y++) for(int x=0;x<3;x++) {
        ivec2 index=clamp(centre+ivec2(x,y)-1,ivec2(0),ivec2(layer.zw)-1);
        vec4 a=texelFetch(atmosphere,index,0);
        float weight=w[x].x*w[y].y;
        float skyBit=step(.5,a.a);
        a.a=(round(a.a*255.)-skyBit*128.)/127.;
        float terrain=weight*(1.-skyBit);
        land+=a*terrain;
        skyAir+=a*(weight-terrain);
        coverage+=terrain;
    }
    coverage=clamp(coverage,0.,1.);
    land/=max(.00001,coverage);
    skyAir/=max(.00001,1.-coverage);
}

// Limit subpixel tracing to the narrow strip where the weather rays
// disagree. Shade the nearest hit once and mix the sky by coverage.
float traceSurface(vec3 direction,bool edge,out float coverage) {
    const vec2 offsets[4]=vec2[](
        vec2(-.375,-.125),vec2(.125,-.375),vec2(.375,.125),vec2(-.125,.375));
    int count=edge?4:1;
    float closest=1.e15;
    coverage=0.;
    for(int i=0;i<count;i++) {
        vec2 off=edge?offsets[i]*(.68/(360.*console.x)):vec2(0);
        vec3 r=normalize(direction+off.x*viewX.xyz+off.y*viewY.xyz);
        float t=terrainHit(r,surfaceDistance(r));
        if(t<1.e15) coverage+=1./float(count);
        closest=min(t,closest);
    }
    return closest;
}

#ifndef VIEW_CHASE
// Only draw the glasses through unobstructed panes, after window tint.
vec3 guidance(vec3 c,vec3 d,float depth) {
    vec3 along=alongLeg.xyz, vertical=legUp.xyz, across=cross(along,vertical);
    float ink=0., pixel=.68/(360.*console.x);
    float slope=dot(d,along);
    if(abs(slope)>.001) {
        for(int i=0;i<int(alongLeg.w);i++) {
            float t=dot(gates[i].xyz,along)/slope;
            if(t<2. || t>depth) continue;
            vec3 v=t*d-gates[i].xyz;
            vec2 q=abs(vec2(dot(v,across),dot(v,vertical)))-vec2(16.,8.);
            float edge=abs(max(q.x,q.y));
            if(q.x>-6. && q.y>-3.)
                ink=max(ink,1.-smoothstep(.6,1.9,edge/(pixel*t)));
        }
    }
    if(legUp.w>.5 && dot(d,vertical)<-.001) {
        float t=dot(padRing.xyz,vertical)/dot(d,vertical);
        if(t>0. && t<=depth) {
            float delta=abs(length(d*t-padRing.xyz)-site.w);
            ink=max(ink,1.-smoothstep(.12,.22+pixel*t*2.,delta));
        }
    }
    return mix(c,vec3(1.,.37,.89),ink*.94);
}
#endif

vec2 viewPlane() {
    vec2 uv=(2.*gl_FragCoord.xy-vec2(viewX.w,viewY.w))/viewY.w;
    return uv*(viewY.w/(720.*console.x));
}

// In the cab, only clear glass needs the world behind it. Keep the
// distance to the first outside surface for the pilot's AR glasses.
vec3 flightView(vec3 offset,out vec3 d,out float t) {
    vec2 uv=viewPlane();
    vec3 direction=viewZ.xyz+.68*(uv.x*viewX.xyz-uv.y*viewY.xyz);
    d=normalize(direction);
    t=surfaceDistance(d);
    vec3 c=vec3(0);
    float landLight=t<1.e15?1.:0.,skyLight=1.-landLight;
    if(practiceWorld && localDetail>0.) {
        vec2 pixel=gl_FragCoord.xy/vec2(viewX.w,viewY.w)*layer.zw;
        vec4 land,skyAir;
        float fraction;
        sampleAir(pixel,land,skyAir,fraction);
        // Even a fully obscured hill can block the ship or its lights.
        bool close=eye.w<4200. && length(eye.xyz-vec3(0,viewZ.w,0))>3500.;
        bool mixed=fraction>.08 && fraction<.92;
        bool edge=mixed && max(land.a,skyAir.a)>.01;
        float coverage=fraction;
        if(edge || (fraction>.08 && land.a>0.) || close)
            t=traceSurface(direction,edge,coverage);
        if(!edge) coverage=mixed?fraction:step(.5,fraction);
        c=mix(skyAir.rgb,land.rgb,coverage);
        landLight=land.a*coverage;
        skyLight=skyAir.a*(1.-coverage);
    }
    if(localDetail>0.) c=exterior(d,offset,t,c,landLight,skyLight);
    if(localDetail<1.) c=mix(sky(d,true),c,localDetail);
    if(portEye.w>0.) station(portEye.xyz,portRotate(portFrame,d),t,c);
    c*=max(.4,1.-.08*dot(uv,uv));
#ifdef VIEW_CHASE
    c=chaseView(c,shipDirection(d),t);
    t=min(scene.t,pane.t);
#endif
    if(dustLow.w>0.) c=scatterLight(c,d,t);
    if(weather.z>0.) c=fallingRain(c,d);
    return c;
}

#ifndef VIEW_CHASE
#include "cockpit.glsl"
#endif

void main() {
    shipLight=practiceWorld && localDetail>0.?texelFetch(atmosphere,ivec2(0,int(layer.w)),0).rg:vec2(1);
#ifdef VIEW_CHASE
    vec3 d;
    float t;
    color=vec4(flightView(chase.xyz,d,t),1.);
#else
    vec2 uv=viewPlane();
    vec3 ray=normalize(vec3(uv.x,-uv.y,-fittings.w/360.));
    vec3 v=toCabin(ray);
    // Resolve fittings first so the pilot hit need not stay live throughout
    // the instrument tests. A glove can still cover any control.
    vec3 panelLight;
    float panelDistance;
    bool fitted=cabinFittings(v,panelLight,panelDistance);
    Panel worker=playerHit(toShip(v));
    if(fitted && panelDistance<worker.t) {
        color=vec4(panelLight,1.);
        return;
    }
    Panel shell=cabinShell(v,worker.t);
    if(worker.t<shell.t) shell=worker;
    color=vec4(shadeCabin(shell,toShip(v)),1.);
#endif
}
