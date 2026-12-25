#version 450
#extension GL_GOOGLE_include_directive : require
#include "camera.glsl"
#include "terrain.glsl"
#include "lunar.glsl"
layout(location=0) out vec4 color;

vec3 surface(vec2 xy) {
    float radius=viewZ.w*.001;
    return xy.x*mapX+xy.y*mapY+sqrt(max(0.,radius*radius-dot(xy,xy)))*mapNormal;
}

// Pack height in kilometres into two channels with a linear decode.
vec2 packHeight(float h) {
    return vec2(floor(h*64.)/255.,fract(h*64.));
}

// The moon has no sea. Encode signed relief at about 3 cm resolution.
vec2 moonSample(vec2 xy,int detail) {
    vec3 p=normalize(surface(xy))*viewZ.w;
    float h=lunarHeight(p,route.xyz,buildings[6].z,buildings[7].x,detail);
    return packHeight(1.+h/512.);
}

void main() {
    if(!practiceWorld) {
        if(detailMap.w>0.) {
            vec2 q=(gl_FragCoord.xy/detailMap.w-.5)*detailMap.z;
            color=vec4(moonSample(detailMap.xy+q,2),0.,1.);
        } else {
            vec2 q=(gl_FragCoord.xy/mapSize-.5)*mapWidth;
            color=vec4(moonSample(q,1),moonSample(q*5.,0));
        }
        return;
    }
    if(detailMap.w>0.) {
        vec2 q=(gl_FragCoord.xy/detailMap.w-.5)*detailMap.z;
        float h=max(0.,relief(surface(detailMap.xy+q)));
        // Save the horizontal components of the slope for close lighting.
        vec2 gradient=vec2(dFdx(h),dFdy(h))*detailMap.w/detailMap.z;
        color=vec4(packHeight(h),.5+.5*gradient/sqrt(1.+dot(gradient,gradient)));
        return;
    }
    vec2 xy=(gl_FragCoord.xy/mapSize-.5)*mapWidth;
    vec3 p=surface(xy);
    float height=max(0.,relief(p));
    // One channel suffices for distant ridges on the wider map.
    float distant=max(0.,relief(surface(xy*5.)));
    color=vec4(packHeight(height),mountainBelt(p),distant*.25);
}
