// One sheet of live instrument faces, drawn from the same snapshot as the vehicle.
layout(set=2,binding=0) uniform sampler2D faces;
const vec2 sheetSize=vec2(1980.,1080.);

struct Panel {
    float t;
    vec2 pixel;
    vec3 paint,normal;
};
Panel noPanel() { return Panel(1.e6,vec2(-1.),vec3(0),vec3(0)); }

// Intersect a housing in vehicle space. The origin of the part is the centre of
// its front face. Its width, height and depth are in metres. Only the front
// carries the artwork, so the same part also works from outside the vehicle.
void housing(inout Panel hit,vec3 origin,vec3 ray,vec3 front,vec3 size,
             vec2 tilt,vec4 art,vec3 paint) {
    vec3 z=normalize(vec3(tilt,1.));
    vec3 x=normalize(vec3(1.,0.,-tilt.x));
    mat3 axes=mat3(x,cross(z,x),z);
    vec3 o=(origin-front)*axes;
    vec3 d=ray*axes;
    vec3 invD=1./(d+1.e-8);
    vec3 lo=(vec3(-.5*size.xy,-size.z)-o)*invD;
    vec3 hi=(vec3(.5*size.xy,0.)-o)*invD;
    vec3 nearSide=min(lo,hi),farSide=max(lo,hi);
    float t=max(max(nearSide.x,nearSide.y),nearSide.z);
    float exitT=min(min(farSide.x,farSide.y),farSide.z);
    if(t<.001 || t>=hit.t || t>exitT) return;
    // Clip the four vertical edges to give the case chamfered corners.
    float edge=.5*(size.x+size.y)-min(.013,.12*min(size.x,size.y));
    vec2 diagonal=vec2(o.x+o.y,o.x-o.y);
    vec2 slope=1./(vec2(d.x+d.y,d.x-d.y)+1.e-8);
    vec2 entry=-diagonal*slope-edge*abs(slope);
    vec2 leave=-diagonal*slope+edge*abs(slope);
    t=max(t,max(entry.x,entry.y));
    if(t>=hit.t || t>min(exitT,min(leave.x,leave.y))) return;
    vec3 p=o+t*d;
    bool face=t==nearSide.z && d.z<0.;
    vec2 pixel=vec2(-1.);
    vec3 c=paint;
    if(face && art.z>0.) {
        vec2 uv=.5+p.xy*vec2(1.,-1.)/size.xy;
        pixel=art.xy+clamp(uv*art.zw,vec2(.5),art.zw-.5);
    } else {
        float light=t==nearSide.y ? (d.y<0.?1.35:.38) : .72;
        if(t>nearSide.z && t>nearSide.x && t>nearSide.y) light=1.12;
        c*=light*(.58+.42*smoothstep(-size.z,0.,p.z));
        if(abs(p.z+.009)<.0015) c*=.36;
        if(p.z>-.003) c+=.10;
    }
    vec3 n;
    if(t==entry.x) n=normalize(vec3(sign(p.x+p.y),sign(p.x+p.y),0));
    else if(t==entry.y) n=normalize(vec3(sign(p.x-p.y),-sign(p.x-p.y),0));
    else if(t==nearSide.x) n=vec3(-sign(d.x),0,0);
    else if(t==nearSide.y) n=vec3(0,-sign(d.y),0);
    else n=vec3(0,0,-sign(d.z));
    // Round the lighting normal over the last few millimetres of each lip.
    float radius=min(.005,min(size.z*.4,min(size.x,size.y)*.1));
    vec3 centre=vec3(0,0,-size.z*.5);
    vec3 edgePoint=clamp(p-centre,-size*.5+radius,size*.5-radius);
    vec3 rounded=normalize(p-centre-edgePoint);
    if(abs(n.x*n.y)<.01) n=rounded;
    hit=Panel(t,pixel,c,axes*n);
}

vec3 panelColor(Panel hit) {
    if(hit.pixel.x<0.) return hit.paint;
    return textureLod(faces,hit.pixel/sheetSize,0.).rgb;
}
