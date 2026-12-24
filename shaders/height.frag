#version 450
#extension GL_GOOGLE_include_directive : require
#include "camera.glsl"
#include "terrain.glsl"
layout(location=0) out vec4 color;

vec3 surface(vec2 xy) {
    float radius=viewZ.w*.001;
    return xy.x*mapX+xy.y*mapY+sqrt(radius*radius-dot(xy,xy))*mapNormal;
}

void main() {
    vec2 xy=(gl_FragCoord.xy/mapSize-.5)*mapWidth;
    vec3 p=surface(xy);
    // Split height across two channels so linear filtering preserves centimetres.
    float height=max(0.,relief(p))*64.;
    // One channel suffices for distant ridges on the wider map.
    float distant=max(0.,relief(surface(xy*5.)));
    color=vec4(floor(height)/255.,fract(height),mountainBelt(p),distant*.25);
}
