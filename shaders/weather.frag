#version 450
#extension GL_GOOGLE_include_directive : require
#include "camera.glsl"
layout(set=2,binding=0) uniform sampler2D slices;
layout(location=0) out vec4 color;

// Distances in this pass are kilometres. Keep rays in planet space, even
// at the horizon, where one ray can cross a cloud layer twice.
float radius;
vec3 camera,ray;
float b;
vec2 shell(float height) {
    float c=(eye.w*.001-height)*(2.*radius+eye.w*.001+height);
    float det=b*b-c;
    if(det<0.) return vec2(1.e8,-1.e8);
    float root=sqrt(det);
    return vec2(-b-root,-b+root);
}

float field(vec3 p) {
    vec3 i=floor(p),f=fract(p);
    f=f*f*(3.-2.*f);
    vec2 uv=mod(i.xz+vec2(37,17)*i.y+f.xz,256.);
    vec2 pair=textureLod(slices,(uv+1.5)/258.,0.).rg;
    return mix(pair.x,pair.y,f.y);
}

// Approximate the slant column through exponential air. The planet's
// shadow falls across the lower air before it reaches the high clouds.
const vec3 blue=vec3(.010,.024,.055);
vec3 sunlightAt(float h,float elevation) {
    float tangent=sqrt(2.*max(h,0.)/radius);
    float day=smoothstep(-.013,.014,elevation+tangent);
    float path=exp(-h/5.3)/(max(0.,elevation)+.066);
    if(elevation<0.) path*=1.-elevation*10.;
    return day*exp(-blue*5.3*path);
}

vec3 sunDisc(vec3 transmission) {
    float angle=length(ray-sun);
    float glow=.12*exp(-angle*7.)+.64*exp(-angle*50.)+2.4*(1.-smoothstep(.010,.014,angle));
    return transmission*vec3(1.,.89,.65)*glow*(1.-.88*systems.z*(1.-console.y));
}

void air(vec2 span,out vec3 scatter,out vec3 transmission) {
    float mu=dot(ray,sun);
    float phase=.78+.56*mu*mu;
    float glare=.16+.023/pow(max(.04,1.045-mu),1.55);
    float ds=(span.y-span.x)/16.;
    transmission=vec3(1);
    scatter=vec3(0);
    for(int i=0;i<16;i++) {
        vec3 p=camera+ray*(span.x+(float(i)+.5)*ds);
        float h=max(0.,length(p)-radius);
        float elevation=dot(normalize(p),sun);
        vec3 light=sunlightAt(h,elevation);
        vec3 molecules=blue*exp(-h/5.3);
        float haze=(storm?.27:.027)*exp(-h/1.38);
        vec3 loss=molecules+haze;
        vec3 stepT=exp(-loss*ds);
        vec3 diffuse=vec3(.10,.145,.235)*smoothstep(-.19,.28,elevation);
        vec3 source=(molecules*phase+haze*glare)*light+loss*diffuse;
        scatter+=transmission*(1.-stepT)*source/max(loss,vec3(1.e-8));
        transmission*=stepT;
    }
    scatter=1.-exp(-scatter*2.18);
    scatter=sqrt(scatter);
    // Late light reaches high air after the surface has fallen into shadow.
    float twilight=dot(normalize(camera),sun);
    float grazing=exp(-abs(dot(ray,normalize(camera)))*5.);
    float amber=exp(-abs(twilight)*13.)*grazing*exp(-eye.w/16000.);
    scatter*=mix(vec3(.74,.90,1.08),vec3(1.32,.87,.69),amber);
    scatter+=vec3(.46,.10,.055)*amber*(.42+.58*max(0.,mu));
}

vec3 drift;
float cloudDensity(vec3 p,float h,bool detail) {
    float q=(h-layer.x*.001)/((layer.y-layer.x)*.001);
    if(q<=0. || q>=1.) return 0.;
    vec3 pos=p+drift;
    float coverage=field(pos*.18);
    vec3 cell=pos*.69;
    float mass=.58*field(cell)+.29*field(cell*2.09)+.13*field(cell*4.25);
    float shape=mass+.56*(coverage-.5)-(storm?.19:.446);
    shape-=.45*q*q+.23*(1.-smoothstep(0.,.17,q));
    if(shape<=0.) return 0.;
    if(detail) {
        float fringe=field(cell*8.51)*.63+field(cell*17.26)*.37;
        shape+=.23*(fringe-.57);
    }
    return smoothstep(0.,.34,shape)*smoothstep(0.,.085,q)*(1.-smoothstep(.88,1.,q));
}

// March front to back. The second short path toward the sun shades the
// folds of a cloud, including the dark underside seen from the pad.
void clouds(vec2 span,inout vec3 radiance,inout float through,inout float depth) {
    if(span.y<=span.x || through<.012) return;
    float len=span.y-span.x;
    float n=clamp(ceil(len*16.),24.,68.);
    // Long grazing rays need the smallest steps near the camera. A
    // uniform step across the whole horizon skips past nearby wisps.
    float bias=.96*smoothstep(6.,32.,len);
    float jitter=fract(52.982*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));
    float mu=max(0.,dot(ray,sun));
    float forwardLight=.22*pow(mu,8.)+1.8*pow(mu,80.);
    for(float i=0.;i<n;i++) {
        float u=i/n;
        float ds=len/n*(1.-bias+bias*(2.*u+1./n));
        float t=span.x+len*mix(u,u*u,bias)+ds*(.08+.84*jitter);
        vec3 p=camera+ray*t;
        float h=length(p)-radius;
        float density=cloudDensity(p,h,true);
        if(density<=0.) continue;
        float v=dot(normalize(p),sun);
        float shadow=0.;
        for(int j=0;j<4;j++) {
            float stepKm=.115*exp2(float(j));
            vec3 probe=p+sun*(stepKm*1.64-.11);
            shadow+=stepKm*cloudDensity(probe,length(probe)-radius,false);
        }
        float q=clamp((h-layer.x*.001)/((layer.y-layer.x)*.001),0.,1.);
        vec3 sunColor=sunlightAt(h,v);
        sunColor*=mix(vec3(1.,.43,.23),vec3(1.,.99,.98),smoothstep(-.07,.22,v));
        float day=smoothstep(-.19,.15,v);
        vec3 ambient=mix(vec3(.24,.31,.43),vec3(.52,.62,.76),sqrt(q));
        ambient*=.09+day*(storm?.64:.92);
        ambient+=vec3(.24,.084,.12)*exp(-abs(v)*11.);
        float silver=exp(-shadow*6.4)*(.57+forwardLight)+.26*exp(-shadow*1.5);
        vec3 lit=ambient+sunColor*silver;
        // Compress the sunlit tops without clipping their contours.
        vec3 bright=max(lit-.68,vec3(0));
        lit=min(lit,vec3(.68))+.36*(1.-exp(-bright*2.7));
        float opacity=1.-exp(-density*ds*6.5);
        radiance+=through*opacity*lit;
        depth+=through*opacity*t;
        through*=1.-opacity;
        if(through<.012) break;
    }
}

void main() {
    vec2 uv=(2.*gl_FragCoord.xy/layer.zw-1.)*vec2(viewX.w,viewY.w)/(720.*console.x);
    ray=normalize(viewZ.xyz+.68*(uv.x*viewX.xyz-uv.y*viewY.xyz));
    radius=viewZ.w*.001;
    camera=eye.xyz*.001;
    b=dot(camera,ray);
    vec2 ground=shell(0.);
    if(b>=0.) ground.x=1.e8;
    vec2 span=shell(52.);
    span.x=max(0.,span.x);
    span.y=min(ground.x,span.y);
    if(span.y<=span.x) {
        color=vec4(sunDisc(vec3(1)),1.);
        return;
    }
    vec3 scatter,transmission;
    air(span,scatter,transmission);
    bool surface=ground.x<1.e8;
    float visibility=transmission.g;
    if(surface) {
        scatter*=mix(.30,.91,smoothstep(.08,.90,1.-transmission.g));
        visibility*=.62+.38*transmission.g;
    } else {
        scatter+=sunDisc(transmission);
        float day=smoothstep(-.16,.08,dot(normalize(camera),sun));
        visibility*=1.-day*(1.-smoothstep(2.,26.,eye.w*.001));
    }
    vec3 cloud=vec3(0);
    float through=1.,depth=0.;
    // A vertical departure from the practice pad cuts through a cloud bank.
    drift=vec3(2.1,0.,0.)+vec3(.012,0.,.004)*weather.x;
    if(weather.y>.5) {
        vec2 top=shell(layer.y*.001),base=shell(layer.x*.001);
        // Project the same weather field onto the ground along the sun ray.
        if(surface) {
            vec3 groundPoint=camera+ray*ground.x;
            float elevation=dot(normalize(groundPoint),sun);
            float shadow=0.;
            for(int j=0;j<4;++j) {
                float h=(layer.x+float(j)*420.+220.)*.001;
                vec3 probe=groundPoint+sun*h/max(.1,elevation);
                shadow+=cloudDensity(probe,h,false);
            }
            visibility*=1.-.54*(1.-exp(-shadow*1.35))*smoothstep(.04,.28,elevation);
        }
        vec2 range=vec2(max(span.x,top.x),min(span.y,top.y));
        if(base.x<base.y) {
            clouds(vec2(range.x,min(range.y,base.x)),cloud,through,depth);
            clouds(vec2(max(range.x,base.y),range.y),cloud,through,depth);
        } else clouds(range,cloud,through,depth);
    }
    if(through<1.) {
        float t=depth/(1.-through);
        float height=max(0.,length(camera+ray*(.5*t))-radius);
        float haze=exp(-.041*t*exp(-height/5.)-(storm?.19:0.)*t*exp(-height/1.6));
        vec3 veil=mix(vec3(.47,.62,.80),min(scatter,vec3(1)),.37);
        veil*=.12+.88*smoothstep(-.18,.05,dot(normalize(camera+ray*t),sun));
        scatter=scatter*through+cloud*haze+veil*(1.-haze)*(1.-through);
    }
    color=vec4(scatter,through*visibility);
}
