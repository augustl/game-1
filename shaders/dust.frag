#version 450
#extension GL_GOOGLE_include_directive : require
#include "camera.glsl"
#include "cabin-light.glsl"
#include "dust.glsl"
layout(location=0) out vec4 color;

// Fill the volume once per frame. Each pulse is a thick expanding ring.
// The near and far sides of the ring can catch different light.
float dustDensity(vec3 point) {
    float density=0.;
    vec2 drift=vec2(0);
    for(int j=0;j<int(dustLow.w);++j) {
        vec4 ring=waves[j*2],shape=waves[j*2+1];
        vec3 q=point-ring.xyz;
        float x=(length(q.xz)-ring.w)*shape.x;
        float y=q.y*shape.y;
        float weight=max(0.,1.-x*x-y*y);
        float mass=weight*weight*shape.z;
        density+=mass;
        drift+=q.xz*mass;
    }
    if(density<.00002) return 0.;

    // Grains leave in streaks. Advect the finer variation with the sheet.
    vec2 radial=drift/density;
    float r=length(radial);
    vec2 fan=radial/(1.+r*.15);
    float flow=r-weather.x*10.;
    float h=point.y-dustEast.w;
    float grain=noise(fan*.84+vec2(flow*.095,h*.53));
    float streak=noise(fan*2.73+vec2(flow*.21,h*1.11)+grain*2.);
    float gaps=smoothstep(.16,.9,.58*grain+.42*streak);
    return density*(.33+2.7*gaps*gaps);
}

void main() {
    vec2 size=layer.zw/dustTiles;
    vec2 tile=floor(gl_FragCoord.xy/size);
    vec2 uv=(mod(gl_FragCoord.xy,size)-.5)/(size-1.);
    float level=tile.x+tile.y*dustTiles.x;
    vec3 point=mix(dustLow.xyz,dustHigh.xyz,vec3(uv.x,level/11.,uv.y));
    float density=dustDensity(point);
    if(density==0.) { color=vec4(0); return; }
    vec3 delta=dustFrame()*point;
    vec3 offset=console.y>.5?chase.xyz:toShip(cabinEye.xyz);
    vec3 p=offset+shipDirection(delta);
    vec3 source=vec3(.046,.053,.074);
    if(localUp.w>0.) {
        // The low sun shines through the gaps between the hull and pods.
        vec3 light=shipDirection(sun);
        bool shade=blocksLight(p,light,vec3(0,0,-.4),vec3(2.86,2.5,5.3));
        for(int side=-1;side<=1;side+=2)
            shade=shade || blocksLight(p,light,vec3(float(side)*4.46,.18,-.35),vec3(1.55,1.49,4.));
        // A hangar can shade just one part of an otherwise sunlit plume.
        vec3 local=eye.xyz+delta;
        if(local.y>0. && length(local.xz)<2400.) {
            bool second=local.z<-.5*route.w;
            vec3 siteSun=second?atB(sun):sun;
            if(second) local=atB(local);
            local.y-=viewZ.w;
            for(int i=0;i<(second?4:3);++i)
                shade=shade || blocksLight(local,siteSun,buildings[i*2].xyz,buildings[i*2+1].xyz);
        }
        float depth=0.;
        if(!shade) {
            // Light crossing the plume loses energy to nearer grains.
            vec3 towardSun=sun*dustFrame();
            float stepM=1.;
            for(int i=0;i<5;++i) {
                depth+=stepM*dustDensity(point+towardSun*(stepM-.5));
                stepM*=2.;
            }
        }
        float phase=max(0.,dot(normalize(delta),sun));
        float backlit=.52+.32*phase+.92*pow(phase,12.);
        source+=vec3(1.,.89,.74)*backlit*(shade?.05:.16+.84*exp(-.78*depth));
    }
    source+=.79*workLights(p);
    // The coloured lamps illuminate only the dust close to their lenses.
    vec3 side=vec3(abs(p.x),p.yz);
    vec3 front=side-podLamp();
    vec3 aft=side+lampOrigin()-vec3(6.25,3.324,-2.59);
    float r2=min(dot(front,front),dot(aft,aft));
    source+=(signals.x*markerHue(p.x)+signals.w*vec3(1.2))/(1.+r2*.65);
    vec3 beacon=p+lampOrigin()-vec3(0,6.12,-3.8);
    source+=signals.z*vec3(1.5,.035,.012)/(1.+dot(beacon,beacon)*.5);
    vec3 blink=side-headlamp()+vec3(0,.23,0);
    source+=signals.y*amber/(1.+dot(blink,blink)*.54);
    for(int k=0;k<4;k++) {
        vec3 v=padLamps[k].xyz-p;
        if(dot(padLamps[k].xyz,padLamps[k].xyz)>0.)
            source+=lamp*14./(5.+dot(v,v));
    }
    color=vec4(source/1.7,sqrt(density*.5));
}
