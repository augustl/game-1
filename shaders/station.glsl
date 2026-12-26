// Freight station in metres relative to the fixed seal. The rear camera
// and the exterior view use the same model, carriage and approach lights.
vec3 portRotate(vec4 q,vec3 d) {
    return d+2.*cross(q.xyz,cross(q.xyz,d)+q.w*d);
}

struct YardHit { float t; vec3 n,p,halfSize; int kind; };
void bayPart(inout YardHit h,vec3 o,vec3 invRay,vec3 centre,vec3 extent,int kind) {
    vec3 m=(centre-o)*invRay,r=extent*abs(invRay),a=m-r,b=m+r;
    float t=max(a.x,max(a.y,a.z));
    if(t<.001 || t>=h.t || t>min(b.x,min(b.y,b.z))) return;
    vec3 p=o-centre+t/invRay;
    vec3 normal=abs(p/extent);
    vec3 n=sign(p)*step(normal.yzx,normal)*step(normal.zxy,normal);
    if(kind==4) {
        // Cylindrical gas stores.
        vec3 d=1./invRay;
        vec2 v=d.xy/extent.xy,q=(o-centre).xy/extent.xy;
        float k=dot(v,v),j=dot(v,q);
        float disc=j*j-k*(dot(q,q)-1.);
        if(disc<0.) return;
        if(dot(p.xy/extent.xy,p.xy/extent.xy)>1. || abs(n.z)<.5) {
            t=(-j-sqrt(disc))/max(k,1.e-12);
            p=o-centre+t*d;
            if(t<=0. || t>=h.t || abs(p.z)>extent.z) return;
            n=normalize(vec3(p.xy/(extent.xy*extent.xy),0));
        }
    }
    h=YardHit(t,n,p,extent,kind);
}

void station(vec3 o,vec3 d,inout float distance,inout vec3 colour) {
    if(dot(o,d)>0. && length(o)>41.) return;
    if(length(cross(o,d))>42.) return;
    vec3 invRay=1./(d+1.e-9);
    YardHit h=YardHit(distance,vec3(0),vec3(0),vec3(1),0);
    for(int i=0;i<14;i+=2)
        bayPart(h,o,invRay,sections[i].xyz,sections[i+1].xyz,int(sections[i].w));
    // Trunnions, service rails and red obstruction lamps above the watch room.
    for(int i=-1;i<=1;i+=2) {
        float x=float(i);
        bayPart(h,o,invRay,vec3(8.5*x,0,8.2),vec3(.55,6.24,3.6),5);
        bayPart(h,o,invRay,vec3(5.5*x,9.9,10.),vec3(.09,1.5,.09),2);
        bayPart(h,o,invRay,vec3(5.5*x,11.45,10.),vec3(.17,.14,.17),6);
        bayPart(h,o,invRay,vec3(27*x,0,13.6),vec3(9.1,.24,.28),2);
        bayPart(h,o,invRay,vec3(36*x,0,14.),vec3(.16,11.1,.5),5);
        for(int j=-1;j<=1;j+=2) {
            float y=float(j);
            bayPart(h,o,invRay,vec3(36*x,11.1*y,14.),vec3(.24,.21,.48),6);
            bayPart(h,o,invRay,vec3(5.93*x,4.3*y,4.84),vec3(1.32,.24,.21),7);
        }
    }
    vec2 seal=vec2(portSize.x,portSize.y*.5);
    vec3 slider=carriage.xyz;
    // A corrugated pressure sleeve runs from the closed shutter to the shoe.
    bayPart(h,o,invRay,vec3(0,0,3.25),vec3(seal+.65,1.86),8);
    bayPart(h,o,invRay,vec3(0,0,1.32),vec3(seal,.12),9);
    float lengthZ=(1.42-slider.z)*.5;
    // Shear only the bellows. Its fixed end stays on the station as
    // the four jaws take up the sideways error at the moving end.
    vec2 slope=slider.xy/(2.*lengthZ);
    vec3 sleeve=o+vec3(slope*(o.z-1.42),0);
    vec3 invSleeve=1./(d+vec3(slope*d.z,0)+1.e-9);
    vec3 middle=vec3(0,0,slider.z+lengthZ);
    for(int i=-1;i<=1;i+=2) {
        float x=float(i);
        bayPart(h,sleeve,invSleeve,middle+vec3((seal.x+.18)*x,0,0),vec3(.18,seal.y+.28,lengthZ),8);
        bayPart(h,sleeve,invSleeve,middle+vec3(0,(seal.y+.18)*x,0),vec3(seal.x,.18,lengthZ),8);
        bayPart(h,o,invRay,slider+vec3((seal.x+.22)*x,0,.37),vec3(.22,seal.y+.42,.22),5);
        bayPart(h,o,invRay,slider+vec3(0,(seal.y+.21)*x,.37),vec3(seal.x,.21,.22),5);
        bayPart(h,o,invRay,slider+vec3((seal.x+.22)*x,0,.129),vec3(.09,1.41,.023),10);
        for(int j=-1;j<=1;j+=2) {
            float y=float(j);
            vec3 corner=slider+vec3((seal.x+.3)*x,(seal.y+.23)*y,0);
            bayPart(h,o,invRay,corner+vec3(0,0,.72),vec3(.41,.37,.49),2);
            bayPart(h,o,invRay,corner+vec3(-x*carriage.w*.29,0,.14),vec3(.22,.24,.18),11);
            bayPart(h,o,invRay,corner+vec3(0,.27*y,.1),vec3(.12,.074,.09),7);
        }
    }
    if(h.t>=distance) return;
    distance=h.t;
    vec3 p=h.p,n=h.n;
    vec2 uv=abs(n.z)>.5?p.xy:abs(n.x)>.5?p.zy:p.xz;
    vec3 ivory=vec3(.77,.798,.78),ochre=vec3(1.,.48,.055),iron=vec3(.18,.236,.284);
    vec3 ink=vec3(.042,.057,.075),c=ivory,lit=vec3(0);
    float aa=min(.075,.0009*h.t);
    if(h.kind==0) {
        vec2 seam=abs(fract(uv/vec2(2.6,1.75))-.5);
        float line=min(seam.x,seam.y);
        c*=.88+.13*hash(floor(uv/vec2(2.6,1.75)+.5));
        c*=.58+.42*smoothstep(.012,.028+aa,line);
        if(abs(p.y)>5.35) c=iron;
        // Painted berth number above the service opening.
        if(n.z<-.5 && abs(p.x)<1.47 && abs(p.y-4.1)<.94) {
            c=ink;
            vec2 q=vec2(p.x,p.y-4.1);
            bool one=abs(q.x)<.12 && abs(q.y)<.72;
            bool two=(abs(q.x)<.46 && (abs(q.y)<.095 || abs(abs(q.y)-.64)<.095)) ||
                     (abs(q.x-.37*sign(q.y))<.096 && abs(q.y)<.64);
            if(portEye.w<1.5 ? one : two) c=ochre;
        }
        if(abs(p.y+4.5)<.23) c=ochre;
        if(abs(n.z)>.5 && abs(p.x)>4.42 && abs(p.x)<7.6 && abs(p.y)<3.4) {
            c=iron*.63;
            if(abs(p.y)<3.04 && abs(abs(p.x)-6.)<1.35) {
                c=mix(iron,ivory*.75,step(.14,fract(p.y*2.5)));
                if(abs(p.y)<.44) c=ochre;
                if(abs(p.y)<.22) c=ink;
            }
        }
    } else if(h.kind==1) {
        c=iron;
        float id=floor(uv.x*1.18);
        if(abs(p.y)<.83 && abs(n.y)<.5) {
            c=ink;
            if(fract(uv.x*1.18)>.13 && abs(p.y)<.65) {
                lit=mix(vec3(.17,.44,.57),vec3(1.,.76,.38),hash(vec2(id,4.)));
                if(p.y<-.21 || hash(vec2(id,8.))<.17) lit*=.21;
                if(abs(p.y)<.036) lit*=.3;
            }
        }
        if(abs(p.y-1.15)<.12) c=ochre;
    } else if(h.kind==2) {
        c=iron;
        if(fract((uv.x+abs(uv.y))*1.2)<.14) c*=.44;
    } else if(h.kind==3) {
        // Each blue PV blanket has four framed bays on each side of the spar.
        vec2 grid=abs(fract((p.xy+vec2(9,11))/vec2(4.5,5.5))-.5);
        c=vec3(.057,.143,.32)*(.63+.44*hash(floor(p.xy*vec2(1.,2.))));
        vec2 cells=fract(p.xy*vec2(3.,4.));
        if(min(cells.x,cells.y)<.075) c+=vec3(.042,.065,.097);
        if(max(grid.x,grid.y)>.48 || abs(n.z)<.5) c=iron;
    } else if(h.kind==4) {
        float q=length(p.xy/h.halfSize.xy);
        float band=abs(abs(p.z)-3.76);
        if(abs(n.z)>.5) {
            c*=.5+.45*sqrt(max(0.,1.-q*q));
            if(q>.88 || q<.26) c=iron;
            if(q>.72 && q<.81) c=ochre;
            if(q<.13) c=ink;
        } else {
            if(band<.32) c=iron;
            if(abs(p.z)<.91) c=ochre;
            if(fract(p.z*1.2)<.035) c*=.46;
        }
    } else if(h.kind==5 || h.kind==11) {
        c=ochre;
        if(h.kind==11 || (abs(n.z)>.5 && fract((uv.x+uv.y)*2.)<.39)) c=ink;
    } else if(h.kind==6) {
        c=ink;
        lit=vec3(1.,.043,.016)*(.28+2.*drive.w);
    } else if(h.kind==7) {
        c=iron;
        lit=vec3(1.4,1.73,1.96);
    } else if(h.kind==8) {
        c=iron*(.55+.7*step(.45,fract(p.z*4.)));
        if(abs(p.z)>h.halfSize.z-.12) c=ochre;
    } else if(h.kind==9) {
        c=shutterPaint(p.xy+vec2(0,seal.y));
        float r=length(p.xy);
        if(r<1.38) c=ink;
        if(abs(r-1.12)<.081 || abs(r-.51)<.044) lit=vec3(.8,.96,.85);
        if(max(abs(p.x),abs(p.y))<1.28 && min(abs(p.x),abs(p.y))<.035) lit=ochre;
        if(abs(p.x)<.12 && p.y>1.12) lit=ochre;
    } else lit=mix(vec3(.04,.82,1.4),vec3(.1,1.3,.44),carriage.w);
    vec3 light=portRotate(portFrame,sun);
    float key=max(0.,dot(n,light))*localUp.w;
    vec3 fill=vec3(.21,.27,.36)+vec3(.13,.135,.14)*localUp.w;
    vec3 at=o+h.t*d;
    if(at.z<5. && abs(at.x)<8.5) fill+=vec3(.42,.48,.54)*max(.48,-n.z);
    float glint=pow(max(0.,dot(reflect(d,n),light)),48.)*localUp.w;
    colour=c*(fill+key*vec3(.85,.74,.59))+lit+.23*glint;
    if(schoolWorld>0.) colour=meshSurface(at,n,c,h.t)+lit;
}

#ifdef VIEW_CABIN
vec3 sternMonitor(vec2 pixel) {
    vec2 p=floor(pixel-vec2(640,592))+.5;
    vec3 ray=portRotate(shipInPort,normalize(vec3(p.x,-p.y,92)));
    vec3 o=rearLens.xyz+portRotate(shipInPort,vec3(0,0,.23));
    float t=1.e5;
    vec3 c=vec3(.011,.023,.037);
    station(o,ray,t,c);
    c=floor(c*34.)/34.*vec3(.77,.91,.94);
    c*=.95-.07*mod(pixel.y,2.);
    if((min(abs(p.x),abs(p.y))<1. && length(p)>4. && length(p)<19.) || abs(length(p)-21.)<.65)
        c=vec3(.31,1.,.62);
    return c;
}
#endif
