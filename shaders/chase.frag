#version 450
#extension GL_GOOGLE_include_directive : require
#include "camera.glsl"
#include "cabin-light.glsl"
#include "flight.glsl"
layout(location=0) out vec4 color;
layout(set=2,binding=0) uniform sampler2D previousLayer;
#include "player.glsl"
#include "dust.glsl"
#include "freighter.glsl"
layout(set=2,binding=2) uniform sampler2D film;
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

void main() {
    flightLight();
    vec4 background=texelFetch(previousLayer,ivec2(gl_FragCoord.xy),0);
    vec2 uv=viewPlane();
    vec3 d=normalize(flightDirection(uv));
    vec3 c=chaseView(background.rgb,shipDirection(d),background.a);
    if(dustLow.w>0.) c=scatterLight(c,d,min(scene.t,pane.t));
    if(weather.z>0.) c=fallingRain(c,d);
    color=vec4(c,1.);
}
