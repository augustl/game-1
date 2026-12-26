// Vector School. Anti-alias in metres so grid lines stay attached to the
// training floor as the student changes altitude, camera or magnification.
const vec3 phosphor=vec3(.13,1.,.74), traceBlue=vec3(.08,.58,.94);
const vec3 targetInk=vec3(1.,.63,.095);
float traceLine(float distance,float radius,float pixel) {
    float w=max(.001,pixel);
    return (1.-smoothstep(max(0.,radius-w),radius+w,abs(distance)))*min(1.,radius/w+.36);
}
float traceGrid(vec2 p,float spacing,float pixel) {
    vec2 q=abs(mod(p+spacing*.5,spacing)-spacing*.5);
    return traceLine(min(q.x,q.y),spacing*.006,pixel)*(1.-smoothstep(.08,.48,pixel/spacing));
}

// Real geometry still determines occlusion. Replace only the surface finish.
vec3 meshSurface(vec3 p,vec3 n,vec3 paint,float t) {
    vec2 uv=abs(n.y)>.6?p.xz:abs(n.x)>.6?p.zy:p.xy;
    float px=.0013*t;
    float l=dot(paint,vec3(.24,.64,.12));
    vec3 tint=paint.r>paint.b*1.5&&paint.r>.46?targetInk:phosphor;
    return vec3(.007,.022,.052)+tint*(.28*l+.045+.05*n.y+
        .22*traceGrid(uv,.5,px)+.34*traceGrid(uv,2.,px));
}

#if defined(VIEW_PLANET) || defined(VIEW_TERRAIN) || defined(VIEW_DECK)
vec3 testRange(vec3 d,out float distance) {
    bool space=schoolWorld==3.;
    vec3 o=space?vec3(0,17,0):vec3(eye.x,eye.w,eye.z);
    float pixel=.68/(360.*console.x);
    distance=1.e6;
    float horizon=exp(-abs(d.y)*6.);
    vec3 c=vec3(.008,.017,.066)+vec3(.016,.22,.28)*horizon;
    // The virtual dome has latitude lines and a striped artificial sun.
    vec2 skyUV=vec2(atan(d.x,-d.z),asin(clamp(d.y,-1.,1.)));
    c+=traceBlue*.19*traceGrid(skyUV,3.141593/12.,pixel);
    float sunDisc=length(d-normalize(vec3(.35,.23,-1.)));
    c+=vec3(.12,.53,.47)*exp(-sunDisc*7.);
    if(sunDisc<.118 && (d.y>.225 || fract(d.y*96.)>.38))
        c=mix(phosphor,vec3(.85,1.,.53),smoothstep(.12,.33,d.y));
    // Intersect four distant walls. Their top edges form a stepped skyline.
    vec2 side=(sign(d.xz)*74.-o.xz)/(d.xz+1.e-8);
    float wall=min(side.x,side.y);
    vec3 b=o+wall*d;
    float x=side.x<side.y?b.z:b.x;
    float roof=4.+2.*floor(hash(vec2(floor(x/6.),1.))*9.);
    if(wall>0. && b.y>=0. && b.y<roof) {
        float px=wall*pixel;
        c=vec3(.012,.058,.108)+traceBlue*(.38*traceGrid(vec2(x,b.y),6.,px)+
          .15*traceGrid(vec2(x,b.y),2.,px))+phosphor*traceLine(b.y-roof,.13,px);
        c+=phosphor*.55*traceLine(b.y-10.,.12,px);
    }
    if(d.y>=-.0001) return c;
    float t=-o.y/d.y;
    if(t>wall || t<0.) return c;
    if(!space) distance=t;
    vec2 p=o.xz+t*d.xz;
    float px=t*pixel*min(4.,1./abs(d.y));
    if(space) p.y-=mod(weather.x*6.,10.);
    vec3 floorInk=vec3(.009,.052,.084)+traceBlue*.4*traceGrid(p,2.,px)+phosphor*.76*traceGrid(p,10.,px);
    if(schoolWorld==2.) {
        vec2 gate=gates[0].xz, bay=gates[1].xz;
        vec2 q=abs(p-bay);
        float line=traceLine(max(q.x,q.y)-7.,.1,px);
        if(p.y<bay.y-6.8 && q.x<6.9) line=0.;
        float courseX=mix(gate.x,-bay.x,smoothstep(gate.y,bay.y,p.y));
        if(p.y>gate.y && p.y<bay.y && fract(p.y*.48)>.34)
            line+=traceLine(p.x-(vents[3].w>.5?bay.x:courseX),.10,px);
        if(abs(p.x-gate.x)<gates[0].w) line+=traceLine(p.y-gate.y,.19,px);
        line+=traceLine(max(q.x,q.y)-1.,.07,px);
        floorInk+=targetInk*line;
    } else if(!space) {
        float radius=length(p);
        floorInk+=targetInk*(traceLine(radius-3.,.09,px)+.5*traceLine(radius-3.42,.035,px));
        floorInk+=phosphor*(traceLine(radius-12.,.1,px)+.28*exp(-abs(radius-12.)*.9));
    }
    return floorInk;
}
#endif
