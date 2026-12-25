// See cell() in wash.cpp. Keep filtering inside the current strip.
vec4 coating(vec3 p) {
    float x=abs(p.x);
    bool pod=x>3.07;
    bool rear=p.z>(pod?-1.38:-.32);
    bool front=p.z<(pod?-8.83:p.y>4.48?-7.49+.82*(p.y-4.42):-9.42);
    int panel=rear?0:front?1:(pod?4:2)+(p.x>0.?1:0);
    vec2 uv=vec2(panel<2?7.2+p.x:1.-p.z,p.y);
    if(panel>=2) uv.y+=pod?.8*max(0.,6.1-x)*clamp(p.y-3.,0.,1.)
                         :.8*max(0.,2.86-x)*clamp(p.y-3.4,0.,1.);
    vec2 pixel=clamp(uv*10.,vec2(.5),vec2(143.5,87.5));
    pixel.y+=88.*float(panel);
    return textureLod(film,pixel/vec2(144,528),0.);
}

vec3 grime(vec3 paintwork,vec3 p,float fallout,float shine) {
    vec4 f=coating(p);
    if(fallout+dot(f,vec4(1))==0.) return paintwork;
    vec2 uv=vec2(p.x+.78*p.z,p.y-.52*p.z);
    float grit=noise(uv*87.);
    float streak=noise(vec2(uv.x*23.,p.y*2.));
    float patchiness=noise(uv*2.)*.72+.28*noise(uv*7.);
    float deposit=min(1.,f.r+fallout)*(.32+patchiness*.76+grit*.22+streak*.28);
    vec3 dustColour=vec3(.32,.262,.192)*(.24+.74*patchiness+.53*grit+.24*streak);
    vec3 c=mix(paintwork,dustColour,clamp(deposit,0.,.88));
    float wet=smoothstep(.006,.11,f.g);
    float silt=smoothstep(.004,.36,f.a);
    c=mix(c,vec3(.28,.16,.068)*(.78+.52*grit),silt*.89);
    c=c*(1.-.28*wet)+wet*shine*vec3(.65,.85,.96);
    float froth=smoothstep(.03,.29,f.b*(.72+.59*grit+.29*streak));
    vec3 bubbles=vec3(.79,.94,1.)*(.69+.34*grit+.12*patchiness+.18*shine);
    return mix(c,bubbles*(1.-.51*silt),froth);
}
