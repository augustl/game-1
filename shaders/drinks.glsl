// Only rays that hit the bottle pay for the water. Intersect a tilted
// plane through the clear plastic and tint the path to the far wall.
vec3 bottle(vec3 p,vec3 r,vec3 n) {
    vec3 normal=waterPlane.xyz;
    p.y-=.047; // cylinder midpoint
    float level=length(normal*vec3(.012,.035,.012));
    float wave=waterPlane.w*.003*sin(117.*p.x+61.*p.z+9.*normal.y);
    float depth=level+wave-dot(p,normal);
    float slope=dot(normal,r);
    float t=depth/(abs(slope)<.0001?.0001:slope);
    vec3 surface=p+r*t;
    float radius=length(surface.xz);
    float shoulder=clamp((surface.y-.109)/.04,0.,1.);
    float edge=min(.043-.025*shoulder-radius,min(.109+surface.y,.165-surface.y));
    float wet=smoothstep(-.001,.001,depth);
    float fresnel=pow(1.-clamp(-dot(n,r),0.,1.),3.);
    vec3 air=mix(vec3(.115,.19,.24),vec3(.47,.65,.72),fresnel);
    vec3 liquid=mix(vec3(.025,.28,.52),vec3(.13,.64,.78),.5+.5*n.z);
    vec3 c=mix(air,liquid,wet);
    if(t>0. && edge>0.) {
        float glint=smoothstep(.68,1.,dot(normal,normalize(vec3(.32,1.,.22))));
        vec3 face=mix(vec3(.17,.54,.68),vec3(.50,.83,.92),glint);
        c=mix(c,face,.87-.47*wet);
        c+=.32*(1.-smoothstep(.0005,.003,edge));
    }
    c+=vec3(.61,.81,.94)*(1.-smoothstep(.0004,.0024,abs(depth)));
    return c;
}

// A tapered section of a bottle or cup, including the top rim.
void vessel(inout Panel hit,vec3 o,vec3 r,float low,float high,float base,float rim,
            vec3 finish,int part) {
    float slope=(rim-base)/(high-low);
    float radius=base+slope*(o.y-low);
    float a=dot(r.xz,r.xz)-slope*slope*r.y*r.y;
    float b=dot(r.xz,o.xz)-radius*slope*r.y;
    float delta=b*b-a*(dot(o.xz,o.xz)-radius*radius);
    // Once loose, the base can face the viewer.
    float lid=((r.y<0.?high:low)-o.y)/r.y;
    vec2 top=o.xz+lid*r.xz;
    if(lid>0. && lid<hit.t && length(top)<(r.y<0.?rim:base)) {
        vec3 c=finish;
        if(part==5 && r.y<0. && cupLid.w>.5 && length(top)<rim-.003) {
            // Look down the empty paper liner after the splash.
            float wall=dot(top,r.xz);
            float reach=(-wall+sqrt(max(0.,wall*wall+dot(r.xz,r.xz)*(.046*.046-dot(top,top)))))
                       /max(.00001,dot(r.xz,r.xz));
            float depth=min(.14,-reach*r.y);
            c=mix(vec3(.56,.31,.16),vec3(.074,.027,.012),smoothstep(0.,.088,depth));
            c*=.94+.06*sin(42.*atan(top.y,top.x));
        }
        if(part==4 && r.y<0.) {
            float d=length(top);
            if(abs(d-.039)<.0017 || abs(d-.028)<.0015) c*=.54;
            if(abs(d-.033)<.0012 || abs(d-.049)<.0014) c+=.11;
            if(length((top-vec2(.042,0))*vec2(2,1))<.007) c=vec3(.015);
        }
        if(part==3 && length(top)<(r.y<0.?rim:base)-.003) c*=.68;
        hit=Panel(lid,vec2(-1),c,vec3(0,-sign(r.y),0));
    }
    if(delta<0. || abs(a)<1.e-7) return;
    float t=(-b-sqrt(delta))/a;
    vec3 p=o+r*t;
    if(t<0. || t>=hit.t || p.y<low || p.y>high) return;
    vec3 n=normalize(vec3(normalize(p.xz),-slope).xzy);
    float u=atan(p.z,p.x),h=(p.y-low)/(high-low);
    vec3 c=finish;
    if(part==1 || part==2) c=bottle(p,r,n);
    if(part==1) {
        // Moulded ribs, a paper band and a seam in the blue plastic.
        c*=.91+.09*sin(72.*h);
        if(h>.21 && h<.49) {
            c=vec3(.62,.63,.57)*1.36;
            if(h<.25 || h>.46 || abs(h-.35-.033*sin(4.*u))<.046)
                c=vec3(.04,.36,.56);
        }
    }
    if(part==3) c*=.72+.28*step(.45,fract(6.*u));
    if(part==1 || part==2) {
        c+=vec3(.46,.6,.71)*pow(max(0.,dot(n,normalize(vec3(1,.3,.35)))),26.);
        c+=.25*pow(max(0.,1.-abs(dot(n,r))),3.);
    }
    if(part==5 && h<.77 && h>.18) {
        c=vec3(.67,.356,.148)*(.82+.16*fract(u*21.));
        if(abs(u)<.47 && abs(h-.48)<.17) c=vec3(.155,.075,.035);
        if(abs(u)<.31 && abs(h-.48)<.037) c=vec3(.62,.63,.57);
    }
    hit=Panel(t,vec2(-1),c,n);
}


// Transform the sight line into each container's frame, independent of
// the chair. The rotating paper band makes a rolling bottle easy to see.
vec3 drinkRotate(vec3 p,vec3 q,float w) {
    return p+2.*cross(q,cross(q,p)+w*p);
}
void coffeeLid(inout Panel h,vec3 o,vec3 r) {
    vec3 lid=vec3(.25,.30,.32);
    vessel(h,o,r,-.009,-.002,.053,.053,lid*.48,0);
    vessel(h,o,r,-.002,.009,.051,.049,lid*.56,4);
}

void cabinDrinks(inout Panel h,vec3 origin,vec3 ray) {
    for(int i=0;i<4;i+=2) {
        vec3 delta=origin-drinks[i].xyz;
        float radius=i==0?.18:.105;
        float along=-dot(delta,ray);
        if(along+radius<0. || along-radius>h.t || length(delta+ray*along)>radius) continue;
        vec4 q=drinks[i+1];
        vec3 o=drinkRotate(delta,-q.xyz,q.w);
        vec3 r=drinkRotate(ray,-q.xyz,q.w);
        float before=h.t;
        if(i==0) {
            vec3 blue=vec3(.11,.53,.73);
            o.y+=.064;
            vessel(h,o,r,-.062,.156,.044,.044,blue,1);
            vessel(h,o,r,.156,.196,.044,.019,blue,2);
            vessel(h,o,r,.196,.217,.019,.019,blue,2);
            vessel(h,o,r,.211,.232,.022,.022,vec3(.04,.24,.62),3);
        } else {
            o.y+=.039;
            vessel(h,o,r,-.046,.104,.035,.049,vec3(.97,.9,.74),5);
            if(cupLid.w<.5) coffeeLid(h,o-vec3(0,.113,0),r);
        }
        if(h.t<before) h.normal=drinkRotate(h.normal,q.xyz,q.w);
    }
    if(cupLid.w<.5) return;
    vec3 delta=origin-cupLid.xyz;
    float along=-dot(delta,ray);
    if(along>-.055 && along<h.t+.055 && length(delta+ray*along)<.055) {
        vec4 q=lidRotation;
        float before=h.t;
        coffeeLid(h,drinkRotate(delta,-q.xyz,q.w),drinkRotate(ray,-q.xyz,q.w));
        if(h.t<before) h.normal=drinkRotate(h.normal,q.xyz,q.w);
    }
    for(int i=0;i<int(spillLow.w);++i) {
        vec3 o=origin-coffee[i].xyz;
        vec3 closest=o-dot(o,ray)*ray;
        if(dot(closest,closest)>.0016) continue;
        // Compress along the trajectory to intersect a stretched drop as a sphere.
        float scale=1./coffee[i].w;
        vec3 axis=coffeeAxis[i].xyz;
        vec3 d=ray+axis*((scale-1.)*dot(ray,axis));
        o+=axis*((scale-1.)*dot(o,axis));
        float a=dot(d,d), b=dot(o,d);
        float radius=(.005+.003*mod(coffeeAxis[i].w,5.))*sqrt(scale);
        float disc=b*b-a*(dot(o,o)-radius*radius);
        if(disc<0.) continue;
        float t=(-b-sqrt(disc))/a;
        if(t<=0. || t>=h.t) continue;
        vec3 n=o+t*d;
        n=normalize(n+axis*((scale-1.)*dot(n,axis)));
        vec3 c=vec3(.38,.10,.017)+.92*pow(max(0.,dot(n,normalize(vec3(.3,1.,.2)-ray))),24.);
        c+=vec3(.55,.19,.03)*pow(1.-clamp(-dot(n,ray),0.,1.),2.);
        h=Panel(t,vec2(-1),c,n);
    }
}

// Soft contact shadow along the part of each container nearest the deck.
float drinkShadow(vec3 p) {
    float light=1.;
    for(int i=0;i<4;i+=2) {
        vec3 delta=p-drinks[i].xyz;
        if(dot(delta,delta)>.16) continue;
        vec4 q=drinks[i+1];
        vec3 axis=drinkRotate(vec3(0,1,0),q.xyz,q.w);
        float h=clamp(dot(delta,axis),i==0?-.082:-.049,i==0?.116:.034);
        float gap=max(0.,length(delta-axis*h)-.044);
        light*=1.-.72*exp(-28.*gap);
    }
    return light;
}

// Project from the collision surface onto the nearby detailed panel.
// Keep all marks in ship coordinates, even when the pilot walks away.
vec3 coffeeMarks(vec3 c,vec3 p) {
    if(spillLow.w==spillHigh.w || any(lessThan(p,spillLow.xyz-.22)) ||
       any(greaterThan(p,spillHigh.xyz+.22))) return c;
    for(int i=int(spillLow.w);i<int(spillHigh.w);++i) {
        vec3 spot=coffee[i].xyz;
        vec3 d=p-spot,n=coffeeAxis[i].xyz;
        float reach=n.z>.98 && abs(spot.z+.77)<.025?.20:.065;
        float gap=dot(d,n);
        if(abs(gap)>reach || dot(d,d)-gap*gap>.007) continue;
        vec3 side=normalize(cross(abs(n.y)>.9?vec3(0,0,1):vec3(0,1,0),n));
        float seed=2.4*coffeeAxis[i].w;
        vec2 uv=vec2(dot(side,d),dot(cross(n,side),d))/(.021+.004*mod(coffeeAxis[i].w,5.));
        float angle=atan(uv.y,uv.x)+seed;
        float rim=length(uv)-.85-.12*sin(5.*angle)-.09*cos(9.*angle+seed);
        rim-=.1*sin(3.*angle+seed)+.035*cos(17.*angle);
        vec2 fleck=uv-vec2(cos(seed),sin(seed))*1.36;
        float dist=min(rim,length(fleck)-.15);
        dist=min(dist,length(fleck+vec2(.31,.24))-.085);
        float film=1.-smoothstep(-.04,.04,dist);
        vec3 brown=c*vec3(.58,.22,.08)+vec3(.082,.022,.005);
        brown*=.64+.36*smoothstep(.0,.18,-dist);
        brown+=vec3(.36,.23,.13)*(1.-smoothstep(.02,.09,abs(dist+.10)))*max(0.,uv.y);
        c=mix(c,brown,.86*film);
    }
    return c;
}
