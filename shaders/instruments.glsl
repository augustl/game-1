// One sheet of live instrument faces, drawn from the same snapshot as the vehicle.
// SDL binds the source at zero. Compositing passes read the previous
// layer there and bind the instrument sheet after their other textures.
#ifdef FACE_BINDING
layout(set=2,binding=0) uniform sampler2D previousLayer;
layout(set=2,binding=FACE_BINDING) uniform sampler2D faces;
#else
layout(set=2,binding=0) uniform sampler2D faces;
#endif
const vec2 sheetSize=vec2(1980.,1080.);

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

// Identical hardware in the cab and at the crew entry. Only the selected
// lens and the mounting bracket differ.
void cameraMonitor(inout Panel h,vec3 o,vec3 r,vec3 c,vec2 tilt,sampler2D feed,
                   float lens,bool linked,vec3 alloy,vec3 gasket) {

    vec3 n=normalize(vec3(tilt,1.)),x=normalize(cross(vec3(0,1,0),n)),y=cross(n,x);
    housing(h,o,r,c-.006*n-.024*y,vec3(.393,.282,.069),tilt,vec4(0),alloy);
    housing(h,o,r,c,vec3(.362,.204,.018),tilt,vec4(0),gasket);
    housing(h,o,r,c+.111*y+.037*n,vec3(.385,.009,.055),tilt,vec4(0),gasket);
    for(int i=0;i<3;i++) {
        vec3 key=c+(.111*(float(i)-1.))*x-.126*y;
        housing(h,o,r,key,vec3(.101,.052,.014),tilt,vec4(0),gasket);
        housing(h,o,r,key+.016*n,vec3(.096,.047,.019),tilt,vec4(1168,728+50*i,104,48),alloy);
    }

    if(h.t>=1.e6) return;
    vec3 p=o+h.t*r-c;
    vec2 uv=.5+vec2(dot(x,p),-dot(y,p))/vec2(.32,.18);
    if(abs(dot(p,n))<.0002 && all(lessThan(abs(uv-.5),vec2(.5)))) {
        if(contactors.z<.5) return;
        float grey=lens>1.5 && (!linked || uv.y>.75) ?
            textureLod(faces,(vec2(980,720)+uv*vec2(180,88))/sheetSize,0.).r : textureLod(feed,uv,0.).r;
        grey*=.95+.05*cos(uv.y*678.58);
        h.paint=vec3(.021,.038,.045)+vec3(.87,.97,.94)*grey;
        h.normal=vec3(0);
    } else if(h.pixel.x>=0.) {
        h.paint=panelColor(h);
        float row=(h.pixel.y-728.)/50.;
        h.pixel=vec2(-1);
        if(contactors.z>.5 && floor(row)==lens && fract(row)<.18) h.paint=vec3(.32,1.,.78);
        h.normal=vec3(0);
    }
}
