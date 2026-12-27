#version 450
#extension GL_GOOGLE_include_directive : require
#ifdef VIEW_PLANET
#define FACE_BINDING 4
#endif
#include "camera.glsl"
#include "cabin-light.glsl"
#include "flight.glsl"
layout(location=0) out vec4 color;
#include "instruments.glsl"
#include "surface.glsl"
#include "school.glsl"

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

#ifdef VIEW_PLANET
#include "combiner.glsl"

// A projected lane extends across the pad, so the pilot can sight down
// its centre through the front windows even while reversing to the dock.
vec3 taxiGuide(vec3 c,vec3 d,float depth,float pixel,float light) {
    vec3 r=vec3(dot(d,terminalX.xyz),dot(d,cross(terminalZ.xyz,terminalX.xyz)),dot(d,terminalZ.xyz));
    float t=(.16-terminal.y)/min(-.0001,r.y);
    vec3 p=terminal.xyz+t*r;
    float ink=0.;
    bool inbound=combiner.y>0.;
    if(r.y<0. && t>0. && t<depth && p.z> -site.w && p.z<terminalX.w-portSize.w) {
        float x=abs(p.x);
        float aa=pixel*t*1.3;
        float bar=abs(x-2.3)-.045;
        float arrow=abs(mod(p.z*combiner.y+.72*x+3.,6.)-3.)-.17;
        float line=min(bar,max(arrow,x-1.46));
        ink=1.-smoothstep(0.,aa*2.,line);
        if(!inbound) ink*=smoothstep(0.,8.,p.z);
    }
    // A pair of range marks on the far side of the pad brackets
    // the extended centreline. The inner tick follows the rear sill.
    if(inbound && r.z<-.001) {
        float ahead=(-site.w-terminal.z)/r.z;
        if(ahead>0. && ahead<depth) {
            vec2 q=(terminal.xy+ahead*r.xy-vec2(0.,3.6))/ahead;
            float tick=abs(q.x-clamp(combiner.z*.018,-.055,.055));
            float posts=abs(abs(q.x)-.026);
            float edge=min(max(tick-.0015,abs(q.y)-.011),max(posts-.0018,abs(q.y)-.017));
            ink=max(ink,1.-smoothstep(0.,pixel*1.55,edge));
        }
    }
    return mix(c,taxiColour(),ink*light*.9);
}

// The combiner only projects through clear panes, after window tint.

vec3 guidance(vec3 c,vec3 d,float depth,vec3 ray) {
    vec3 along=alongLeg.xyz, vertical=legUp.xyz, across=cross(along,vertical);
    float ink=0., pixel=.68/(360.*console.x);
    float light=smoothstep(2.,7.,paneEdgeMm(panePoint(ray,1.e6)));
    if(light<=0.) return c;
    if(combiner.y!=0.) return taxiGuide(c,d,depth,pixel,light);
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
    return mix(c,vec3(1.,.37,.89),ink*.94*light);
}
#endif

// In the cab, only clear glass needs the world behind it. Keep the
// distance to the first outside surface for the seat HUD.
vec3 flightView(vec3 offset,out vec3 d,out float t) {
    vec2 uv=viewPlane();
    vec3 direction=flightDirection(uv);
    d=normalize(direction);
    if(schoolWorld>0.) {
        vec3 ink=testRange(d,t);
        if(portEye.w>0.) station(portEye.xyz,portRotate(portFrame,d),t,ink);
        return ink;
    }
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
#ifndef VIEW_TERRAIN
    if(dustLow.w>0.) c=scatterLight(c,d,t);
    if(weather.z>0.) c=fallingRain(c,d);
#endif
    return c;
}

#ifdef VIEW_PLANET
#include "drinks.glsl"
#include "cockpit.glsl"
#endif

void main() {
    flightLight();
#ifdef VIEW_TERRAIN
    // Keep linear colour and the distance in metres for the ship pass.
    vec3 d;
    float t;
    vec3 c=flightView(chase.xyz,d,t);
    color=vec4(c,min(t,65000.));
#else
    vec2 uv=viewPlane();
    vec3 ray=normalize(vec3(uv.x,-uv.y,-fittings.w/360.));
    vec3 v=toCabin(ray);
    color=texelFetch(previousLayer,ivec2(gl_FragCoord.xy),0);
    if(color.a>.5) return;
    vec3 o=toShip(cabinEye.xyz),r=toShip(v);
    Skin h=hull(o,r);
    vec3 light=shipDirection(normalize(sun))*localUp.w*shipLight.x;
    bool glass;
    color=vec4(hudGlass(canopy(o+h.t*r,h,r,light,glass),r,h.t),1.);
#endif
}
