// The gear, pressure sensors and walls use the same pad-local frame.
// An open gate leaves a real opening all the way to the lunar landscape.
void structure(vec3 o,vec3 reciprocal,vec3 centre,vec3 extent,vec3 paint,int material,
               inout float best,inout vec3 colour) {
    vec3 m=(centre-o)*reciprocal,r=extent*abs(reciprocal),a=m-r,b=m+r;
    float t=max(a.x,max(a.y,a.z));
    if(t<.001 || t>=best || t>min(b.x,min(b.y,b.z))) return;
    best=t;
    vec3 p=o+t/reciprocal;
    vec3 n=-sign(reciprocal)*step(vec3(t),a);
    float u=t==a.x?p.z:p.x;
    vec3 ink=vec3(.041,.065,.091),yellow=vec3(1.,.61,.07);
    vec3 c=paint;
    if(material==1) {
        // Ribbed steel, impact rail, illuminated service boxes.
        c*=.76+.21*smoothstep(.0,.1,fract(u*2.));
        if(p.y<1.5) c=ink*1.9;
        if(abs(p.y-1.5)<.10 || abs(p.y-6.7)<.09) c=yellow;
        if(abs(p.y-3.)<.24 && fract(u*.23)<.18) c=vec3(1.1,1.24,1.4);
        if(abs(p.y-4.85)<.59 && fract(u*.13)<.72) c=ink;
        if(abs(p.y-4.85)<.47 && fract(u*.13)<.69 && fract(u*.92)>.095)
            c=vec3(.54,.74,.82);
    }
    if(material==2) {
        vec2 uv=p.xy-centre.xy;
        // A recessed sign travels with the lower door section. Read it from either side.
        vec2 board=vec2(n.z*uv.x, p.y-(centre.y-extent.y)-4.35);
        if(abs(n.z)>.5 && abs(board.x)<5. && abs(board.y)<1.38) {
            vec2 pixel=vec2(1122,1034)+board*vec2(30.4,-30.4);
            colour=textureLod(faces,pixel/sheetSize,0.).rgb;
            return;
        }
        if(abs(uv.y)>extent.y-.57 || abs(uv.x)>extent.x-.48)
            c=mix(ink,yellow,step(.5,fract(.48*(uv.x+uv.y))));
        else {
            vec2 seam=abs(fract(uv/vec2(4.,.59))-.5);
            c*=.61+.34*smoothstep(.0,.085,min(seam.x,seam.y));
            if(abs(uv.x)<.095 || abs(abs(uv.x)-5.5)<.1) c=ink;
            if(abs(abs(uv.x)-3.)<1.66 && abs(uv.y)<.43)
                c=abs(uv.y)<.27?vec3(.98,.17,.045):ink;
        }
    }
    if(material==3) {
        float x=abs(p.x);
        c*=.88+.12*step(.018,min(fract(x*.5),fract(p.z*.25)));
        if(x<.105 || abs(x-7.3)<.12) c=yellow;
        if(abs(x-6.9)<.064 || (abs(x-4.34)<.083 && fract(p.z*.33)<.54)) c=vec3(.88,.88,.77);
        if(abs(fract(p.z/5.)-.5)<.079 && abs(x-7.65)<.076) c=vec3(.16,.81,1.8);
        if(x<3. && abs(mod(p.z,7.)-2.-x*.56)<.24) c=yellow;
        if(abs(p.z-40.)<.23 || abs(p.z-61.)<.23)
            c=mix(ink,yellow,step(.5,fract(p.x*.7)));
        if(p.z>terminalZ.w) c+=vec3(.12,.16,.18)*pow(.5+.5*cos(p.z*1.23),4.);
    }
    if(material==4) {
        colour=paint;
        return;
    }
    vec3 localSun=vec3(dot(sun,terminalX.xyz),sun.y,dot(sun,terminalZ.xyz));
    float sunlit=max(0.,dot(localSun,n))*localUp.w;
    float indoor=step(terminalZ.w+.21,p.z)*step(p.y,9.99)*step(abs(p.x),9.49);
    float lamp=.75+.16*cos(p.z*1.23);
    colour=c*mix(vec3(.23,.27,.35)+vec3(.81,.77,.64)*sunlit,
                 vec3(.81,.91,1.)*lamp,indoor);
    if(max(c.r,max(c.g,c.b))>1.) colour=c;
}

void freightDepot(vec3 d,inout float distance,inout vec3 c) {
    vec3 o=terminal.xyz;
    if(length(o)>800.) return;
    vec3 r=vec3(dot(d,terminalX.xyz),dot(d,cross(terminalZ.xyz,terminalX.xyz)),dot(d,terminalZ.xyz));
    vec3 v=1./(r+1.e-8);
    float inner=terminalX.w,outer=terminalZ.w;
    vec3 shell=vec3(.59,.63,.61),rail=vec3(.97,.47,.035),steelGrey=vec3(.22,.27,.30);
    vec3 mid=(vec3(0,5,55)-o)*v,span=abs(v)*vec3(16.5,8.,45.);
    vec3 near=mid-span,far=mid+span;
    if(max(0.,max(near.x,max(near.y,near.z)))>min(distance,min(far.x,min(far.y,far.z)))) return;
    structure(o,v,vec3(0,.003,55.),vec3(9.44,.025,44.),steelGrey,3,distance,c);
    structure(o,v,vec3(0,10.28,66.5),vec3(9.65,.28,32.5),steelGrey,0,distance,c);
    structure(o,v,vec3(0,5.,99.),vec3(9.59,5.,.24),shell,1,distance,c);
    for(int i=0;i<2;i++) {
        float side=i==0?-1.:1.;
        structure(o,v,vec3(side*9.68,5.,66.5),vec3(.23,5.,32.5),shell,1,distance,c);
        structure(o,v,vec3(side*12.64,5.8,78.),vec3(3.36,5.8,21.),steelGrey,1,distance,c);
        structure(o,v,vec3(side*7.98,.25,22.),vec3(.084,.26,12.),rail,0,distance,c);
        for(int k=0;k<5;k++) {
            float z=36.+5.2*float(k);
            structure(o,v,vec3(side*9.32,4.93,z),vec3(.14,4.93,.18),steelGrey,0,distance,c);
            structure(o,v,vec3(side*7.7,8.7,z),vec3(1.66,.12,.14),vec3(1.7,1.8,2.),4,distance,c);
        }
    }
    for(int i=0;i<2;i++) {
        float z=i==0?outer:inner;
        float open=i==0?clamp((terminal.w-960.)/240.,0.,1.):clamp(1.-terminal.w/240.,0.,1.);
        float halfH=4.35*(1.-open);
        structure(o,v,vec3(0,9.36,z),vec3(9.7,.66,.46),rail,0,distance,c);
        if(halfH>.001)
            structure(o,v,vec3(0,8.7-halfH,z),vec3(9.48,halfH,.18),shell,2,distance,c);
        bool running=terminal.w>0. && terminal.w<1200.;
        vec3 signalColor=open>=1.?vec3(.08,1.5,.62):running?
            vec3(1.65,.71,.04)*(.32+.68*step(.48,fract(terminal.w/70.))):vec3(1.52,.08,.024);
        for(int k=-1;k<=1;k+=2) {
            structure(o,v,vec3(k*8.94,4.3,z),vec3(.38,4.3,.53),steelGrey,0,distance,c);
            structure(o,v,vec3(k*8.93,4.,z),vec3(.15,2.6,.58),signalColor,4,distance,c);
            structure(o,v,vec3(k*2.47,9.29,z),vec3(1.78,.11,.51),signalColor,4,distance,c);
            // Graduated pressure strips on the jambs.
            float fill=clamp((960.-terminal.w)/720.,0.,1.);
            structure(o,v,vec3(k*8.61,1.55+2.4*fill,z),vec3(.055,.035+2.4*fill,.59),
                      vec3(.24,1.,1.25),4,distance,c);
        }
    }
}
