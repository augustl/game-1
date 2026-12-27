#ifndef SEAT_HUD
#define SEAT_HUD

// The clear plate pivots on a vertical pin. Intersect the same ship-space
// ray used for the cabin, then measure from the plate centre in millimetres.
const vec2 paneHalfMm=vec2(150.,70.);
vec3 hudPivot() { return vec3(hudMount.x,.067,hudMount.y); }
mat3 paneAxes() {
    vec3 right=vec3(hudMount.z,0,hudMount.w);
    return mat3(right,vec3(0,1,0),vec3(-right.z,0,right.x));
}
vec2 panePoint(vec3 ray,float limit) {
    mat3 axes=paneAxes();
    vec3 o=(toShip(cabinEye.xyz)-hudPivot())*axes;
    vec3 d=ray*axes;
    if(abs(d.z)<.0001) return vec2(1000.);
    float t=-o.z/d.z;
    if(t<=.001 || t>=limit) return vec2(1000.);
    return (o.xy+t*d.xy)*1000.+vec2(190.,32.);
}

float paneEdgeMm(vec2 p) {
    vec2 q=abs(p)-paneHalfMm+19.;
    return 19.-length(max(q,0.))-min(max(q.x,q.y),0.);
}

bool hasGuidance() {
    return alongLeg.w>0. || legUp.w>.5 || combiner.y!=0.;
}
vec3 taxiColour() {
    if(combiner.y<0.) return vec3(1.,.71,.21);
    return combiner.w<3. ? vec3(.76,.71,.4) : vec3(.24,1.,.9);
}

// The pointer lives on the plate. Project the first gate, pad or taxi
// heading from the moving eye, independent of where the pilot is looking.
vec3 edgePointer(vec3 c,vec2 p) {
    bool taxi=combiner.y!=0.;
    vec3 aim=taxi ? -terminalZ.xyz : alongLeg.w>0. ? gates[0].xyz : padRing.xyz;
    mat3 axes=paneAxes();
    vec3 v=shipDirection(aim)*axes;
    vec3 o=(toShip(cabinEye.xyz)-hudPivot())*axes;
    float z=max(-v.z,0.);
    vec2 delta=(o.xy*1000.+vec2(190.,32.))*z+v.xy*(o.z*1000.);
    if(z>0. && paneEdgeMm(delta/z)>5.) return c;
    if(length(delta)<.001) delta=vec2(1.,0.);
    vec2 ratio=abs(delta)/(paneHalfMm-16.);
    vec2 q=p-delta/max(ratio.x,ratio.y);
    vec2 axis=normalize(delta);
    float x=dot(q,axis),y=abs(dot(q,vec2(-axis.y,axis.x)));
    float arrow=max(abs(x+.85*y-2.5)-1.15,y-6.);
    vec3 tint=taxi ? taxiColour() : vec3(1.,.37,.89);
    return mix(c,tint,1.-smoothstep(0.,.85,arrow));
}

vec3 hudGlass(vec3 c,vec3 ray,float limit) {
    vec2 p=panePoint(ray,limit);
    float edge=paneEdgeMm(p);
    if(edge< -3.) return c;
    float rim=1.-smoothstep(.5,2.,abs(edge));
    float glint=1.-smoothstep(.15,.9,abs(edge-1.));
    float ghost=1.-smoothstep(.0,1.5,abs(edge-3.));
    float gleam=.52+.0016*p.x+.0026*p.y;
    c=mix(c,c*vec3(.93,.987,1.)+vec3(.001,.009,.012),smoothstep(-.5,1.5,edge));
    c=mix(c,vec3(.023,.036,.043),.66*rim);
    c+=gleam*(glint*vec3(.17,.29,.34)+ghost*vec3(.047,.021,.069));
    if(combiner.x==1. && hasGuidance() && edge>3.) c=edgePointer(c,p);
    return c;
}

#endif
