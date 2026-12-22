#version 450
layout(set=3, binding=0, std140) uniform Camera {
    vec4 eye;        // xyz relative to planet centre, w height above sphere
    vec4 viewX;      // w output width
    vec4 viewY;      // w output height
    vec4 viewZ;      // w radius
    vec4 site;       // beacon x, z, height, pad radius
};
layout(location=0) out vec4 color;

const vec3 sun = vec3(.531, .175, -.829);
const vec3 paint = vec3(.89,.88,.79);
const vec3 amber = vec3(.99,.43,.09);
const vec3 lamp = vec3(.37,.96,1.0);

float hash(vec2 p) {
    vec3 q = fract(p.xyx*vec3(.1031,.1030,.0973));
    q += dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float noise(vec2 p) {
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),
               mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}

vec3 sky(vec3 d) {
    vec3 a=abs(d);
    vec2 p = a.z>max(a.x,a.y) ? d.xy/a.z : (a.x>a.y ? d.zy/a.x : d.xz/a.y);
    float dust = noise(d.xz*12.+d.y)*.55 + noise(d.xy*35.)*.3 + noise(d.xy*130.)*.15;
    float band = exp(-7.*abs(dot(d,vec3(.47,.84,.26))+.08*(dust-.5)));
    vec3 c = vec3(.008,.016,.035) + vec3(.045,.075,.108)*band*dust;
    for (int i=0;i<2;++i) {
        vec2 s=p*(i==0 ? 90. : 220.);
        vec2 id=floor(s);
        float n=hash(id);
        vec2 off=fract(s)-.2-.6*vec2(hash(id+7.),hash(id+8.));
        float star=exp(-dot(off,off)*(i==0 ? 125. : 46.));
        c+=vec3(.85,.92,1.)*star*smoothstep(.95-.04*band,1.,n)*(i==0 ? .94 : .48);
    }
    float r=length(d-normalize(sun));
    vec3 axis = normalize(sun);
    float streak = abs(dot(d-axis,viewY.xyz));
    c+=vec3(1.,.72,.42)*(.009/(r+.01)+.55*exp(-r*23.)+.28*exp(-streak*570.-r*5.));
    c+=vec3(1.,.94,.78)*(1.-smoothstep(.012,.014,r));
    return c;
}

float stripe(float d, float width, float aa) {
    return 1.-smoothstep(max(0.,width-aa),width+aa,abs(d));
}
float grid(vec2 p,float scale,float width,vec2 aa) {
    vec2 dist=abs(fract(p/scale+.5)-.5)*scale;
    vec2 lines=(1.-smoothstep(vec2(width),vec2(width)+aa,dist))*
        (1.-smoothstep(.05*scale,.35*scale,aa));
    return max(lines.x,lines.y);
}

// Painted approach lane and concentric landing marks share the sphere's contact surface.
vec3 deck(vec2 p,vec2 aa,float grain) {
    float r=length(p), edge=site.w;
    float w=max(.002,length(aa)*.5);
    vec2 q=abs(p);
    float angle=atan(p.y,p.x);
    float panel=hash(floor((p+1.)/2.));
    vec3 c=vec3(.212,.234,.245)+.035*panel;
    c*=1.-.5*grid(p+1.,2.,.008,aa);
    c+=.05*grid(p+1.025,2.,.004,aa);
    c*=1.-.38*stripe(r-17.,.045,w);
    c=mix(c,paint,.86*stripe(r-edge+1.,.16,w));
    c=mix(c,amber,stripe(r-edge+2.1,.5,w)*step(.22,fract(angle*3.82)));
    c=mix(c,paint,.92*stripe(r-10.,.1,w));
    c=mix(c,paint,.8*stripe(r-9.48,.22,w)*step(.88,fract(angle*7.64+.44)));
    if(q.x < 4.6 && q.y < 18.) {
        c=mix(c,paint,stripe(q.x-4.,.075,w));
        c=mix(c,amber,stripe(q.x-4.4,.075,w));
        if(q.y<8.) {
            c=mix(c,paint,stripe(q.x-2.85,.14,w)*stripe(q.y,4.,w));
            c=mix(c,paint,stripe(q.y,.14,w)*stripe(q.x,2.85,w));
            if(q.y>4.8) c=mix(c,amber,stripe(q.y+.43*q.x-7.,.28,w)*stripe(q.x,2.6,w));
        }
        if(q.y>11.) {
            float u=abs(p.x+1.05);
            float v=abs(q.y-14.3);
            float zero=stripe(max(u-.78,v-1.65),.22,w);
            float one=max(stripe(p.x-1.3,.24,w)*stripe(v,1.85,w),
                          stripe(p.x-.97,.35,w)*stripe(q.y-15.83,.32,w));
            c=mix(c,paint,max(zero,one));
        }
    }
    if(q.y>18. && q.x<5.) c=mix(c,paint,.8*stripe(q.x-3.7,.35,w)*step(.5,fract(q.y*.8)));
    vec2 l=vec2(q.x-5.6,mod(p.y+2.,4.)-2.);
    c+=lamp*(1.6*exp(-length(l)*10.)+.12*exp(-length(l)*1.9));
    return c*(.85+.24*grain);
}

vec3 ground(vec3 d,float t) {
    vec3 hit=eye.xyz+d*t;
    vec2 p=hit.xz;
    vec2 aa=max(vec2(.0001),fwidth(p)*.65);
    float r=length(p);
    float grain=hash(floor(p*140.));
    float fine=noise(p*4.)*.27 + noise(p*.93)*.33 + noise(p*.16)*.4;
    float rock=noise(p*.033)*.4+noise(p*.01)*.35+noise(p*.002)*.25;
    vec3 c=mix(vec3(.25,.238,.236),vec3(.56,.54,.51),rock);
    c+=.16*(fine-.5)+.08*(grain-.5);
    c+=vec3(.115,.13,.145)*(grid(p,10.,.035,aa)+grid(p,100.,.13,aa)+grid(p,1000.,1.,aa));
    if(hit.y>0. && r<site.w) c=deck(p,aa,grain);
    if(hit.y>0. && r>=site.w && abs(p.x)<5. && abs(p.y)<450.) {
        float lane=stripe(abs(p.x)-3.,.09,aa.x);
        c=mix(c,paint,.75*lane);
        c=mix(c,amber,.85*stripe(p.x,.14,aa.x)*step(.4,fract(p.y*.12)));
    }
    // Long shadows from four perimeter markers.
    if(hit.y>0. && r<80.) {
        float dz=mod(p.y+site.y,2.*site.y);
        float dx=abs(p.x-sun.x*dz/sun.z)-site.x;
        if(dz < -site.z*sun.z/sun.y) c*=1.-.7*stripe(dx,.36,.05+aa.x);
    }
    float light=dot(normalize(hit),sun);
    c*=.11+.89*smoothstep(-.01,.17,light);
    return mix(c,vec3(.38,.398,.43),.27*smoothstep(70.,2200.,t)*max(0.,light)*5.);
}

vec3 markers(vec3 d,float maxT,vec3 c) {
    vec3 ro=vec3(eye.x,eye.y-viewZ.w,eye.z);
    vec3 inv=1./(d+vec3(1.e-9));
    for(int i=0;i<4;++i) {
        vec3 base=vec3((i<2?-1.:1.)*site.x,0.,(i%2==0?-1.:1.)*site.y);
        vec3 centre=base+vec3(0.,site.z*.5,0.);
        vec3 extent=vec3(.28,site.z*.5,.28);
        vec3 t1=(centre-ro-extent)*inv, t2=(centre-ro+extent)*inv;
        vec3 a=min(t1,t2), b=max(t1,t2);
        float t=max(max(a.x,a.y),a.z);
        if(t>0. && t<maxT && t<min(min(b.x,b.y),b.z)) {
            maxT=t;
            float h=ro.y+d.y*t;
            vec3 col=vec3(.105,.13,.16);
            if(h<1.65) col=fract(h*1.7)>.5?amber:col;
            if(h>2.2 && h<3.45) col=paint;
            c=col*(a.x>a.z?.63:.95);
            if(h>site.z-.44) c=lamp*1.5;
        }
        vec3 delta=base+vec3(0.,site.z-.22,0.)-ro;
        float f=length(normalize(delta)-d);
        if(dot(delta,d)<maxT+.65) c+=lamp*.62*exp(-f*length(delta)*1.9);
    }
    return c;
}

void main() {
    vec2 uv=(2.*gl_FragCoord.xy-vec2(viewX.w,viewY.w))/viewY.w;
    vec3 d=normalize(viewZ.xyz+.68*(uv.x*viewX.xyz-uv.y*viewY.xyz));
    // Factoring |eye|^2-R^2 preserves centimetres at pad level.
    float b=dot(eye.xyz,d), k=eye.w*(2.*viewZ.w+eye.w);
    float disc=b*b-k;
    bool visible=b<0. && disc>=0.;
    float t=visible ? k/(-b+sqrt(max(0.,disc))) : 1.e15;
    vec3 c=visible ? ground(d,t) : sky(d);
    if(eye.w<5000. && eye.y>0. && length(eye.xz)<5000.) c=markers(d,t,c);
    c*=1.-.10*dot(uv,uv);
    color=vec4(c,1.);
}
