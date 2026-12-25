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
    if(part==1) {
        // Moulded ribs, a paper band and a seam in the blue plastic.
        c*=.78+.23*sin(38.*h);
        if(h>.24 && h<.66) {
            c=vec3(.62,.63,.57)*1.36;
            if(h<.30 || h>.61 || abs(h-.46-.054*sin(4.*u))<.066)
                c=vec3(.04,.36,.56);
        }
    }
    if(part==3) c*=.72+.28*step(.45,fract(6.*u));
    if(part==1 || part==2) {
        c+=vec3(.46,.6,.71)*pow(max(0.,dot(n,normalize(vec3(1,.3,.35)))),26.);
        c+=.25*pow(1.-abs(dot(n,r)),3.);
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
            vec3 lid=vec3(.25,.30,.32);
            o.y+=.039;
            vessel(h,o,r,-.046,.104,.035,.049,vec3(.97,.9,.74),5);
            vessel(h,o,r,.104,.111,.053,.053,lid*.48,0);
            vessel(h,o,r,.111,.122,.051,.049,lid*.56,4);
        }
        if(h.t<before) h.normal=drinkRotate(h.normal,q.xyz,q.w);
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
