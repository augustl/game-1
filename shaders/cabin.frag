#version 450
#extension GL_GOOGLE_include_directive : require
#include "camera.glsl"
#include "cabin-light.glsl"
#include "flight.glsl"
layout(location=0) out vec4 color;
#include "instruments.glsl"
#include "player.glsl"
#include "terminal.glsl"
#include "school.glsl"
#include "station.glsl"
#include "drinks.glsl"
#include "cockpit.glsl"

void main() {
    flightLight();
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
        color=vec4(hudGlass(panelLight,toShip(v),panelDistance),1.);
        return;
    }
    Panel shell=cabinShell(v,worker.t);
    if(worker.t<shell.t) shell=worker;
    // Clear glass leaves a hole for the second pass.
    bool opaque=dot(shell.normal,shell.normal)>.5;
    vec3 lit=shadeCabin(shell,toShip(v));
    color=opaque ? vec4(hudGlass(lit,toShip(v),shell.t),1.) : vec4(0.);
}
