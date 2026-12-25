// Twelve horizontal slices occupy a 4 by 3 atlas in the sky buffer.
const vec2 dustTiles=vec2(4,3);
mat3 dustFrame() {
    return mat3(dustEast.xyz,dustUp.xyz,cross(dustEast.xyz,dustUp.xyz));
}

vec3 podLamp() { return vec3(6.25,2.91,-8.61)-lampOrigin(); }
vec3 markerHue(float x) { return x<0.?vec3(1.,.035,.012):vec3(.014,1.,.48); }

#ifdef VIEW_CHASE
// Forward scatter close to a lamp is narrower than a march step. Use
// the ray's closest approach to its lens, clipped by the ship and terrain.
float aureole(vec3 ray,float opaque,vec3 lens,float width) {
    vec3 v=lens-chase.xyz;
    float t=dot(v,ray);
    vec3 miss=v-ray*t;
    float r2=dot(miss,miss)/(width*width);
    float visible=smoothstep(-.36,-.05,opaque-t)*step(0.,t);
    return visible*(1.6/(1.+r2)+.17/(1.+.052*r2));
}
vec3 lampGlow(vec3 ray,float opaque,float transmission) {
    vec3 glow=vec3(0);
    for(int i=-1;i<=1;i+=2) {
        float side=float(i);
        if(systems.x>.5 && ray.z>0.) {
            float halo=aureole(ray,opaque,headlamp()*vec3(side,1,1),.28);
            glow+=vec3(.76,.88,1.)*halo*ray.z*ray.z;
        }
        if(signals.x>0.) {
            vec3 lens=podLamp()*vec3(side,1,1);
            glow+=markerHue(side)*signals.x*aureole(ray,opaque,lens,.155);
        }
    }
    return glow*(1.-exp(-28.*(1.-transmission)))*sqrt(transmission);
}
#endif

#if defined(VIEW_PLANET) || defined(VIEW_CHASE)
// The hardware filter interpolates across each horizontal slice. Mix the
// adjacent levels here, keeping samples half a texel inside the tile.
vec4 dustSample(vec3 uvw) {
    vec2 size=layer.zw/dustTiles;
    vec2 extent=layer.zw+vec2(0,1);
    vec2 xy=uvw.xz*(size-1.)+.5;
    float y=clamp(uvw.y,0.,1.)*11.;
    vec2 level=min(floor(y),10.)+vec2(0,1);
    vec2 u=mod(level,4.)*size.x+xy.x;
    vec2 v=floor(level/4.)*size.y+xy.y;
    vec4 a=textureLod(atmosphere,vec2(u.x,v.x)/extent,0.);
    vec4 b=textureLod(atmosphere,vec2(u.y,v.y)/extent,0.);
    return mix(a,b,y-level.x);
}

// Hash all four corners of one grain patch together in the inner loop.
// Stretch patches along the direction of travel of the spreading sheet.
float streamer(vec3 p,float r) {
    vec2 fan=p.xz/(1.+.22*r);
    vec2 uv=fan*6.4+vec2(.13*(r-weather.x*10.),p.y*1.76);
    vec2 f=fract(uv);
    vec4 corner=fract(dot(floor(uv),vec2(.1031,.11369))+vec4(0.,.1031,.11369,.21679));
    corner=fract(corner*(corner+31.32)*17.);
    vec2 row=mix(corner.xz,corner.yw,f.x);
    return mix(row.x,row.y,f.y);
}

// A lens is smaller than a cell in the lighting pass. Resolve the core
// and the softer spill at each illuminated sample, in ship metres.
float headlightBeam(vec3 pos) {
    vec3 q=vec3(abs(pos.x),pos.yz)-headlamp();
    vec2 miss=(q.xy+beamSlope*q.z)*vec2(1.,1.5);
    float width=max(0.,.33-.051*q.z);
    float w2=width*width;
    float core=w2/(w2+dot(miss,miss)+.0001);
    return core*(core+.15)*clamp(-q.z*3.,0.,1.)/(1.+.058*q.z*q.z);
}

// Stop at the first opaque surface, including the hull in chase view.
vec3 scatterLight(vec3 background,vec3 direction,float opaque) {
    vec3 d=direction*dustFrame();
    vec3 inv=1./(d+1.e-9);
    vec3 a=dustLow.xyz*inv,b=dustHigh.xyz*inv;
    vec3 lo=min(a,b),hi=max(a,b);
    float start=max(0.,max(lo.x,max(lo.y,lo.z)));
    float end=min(opaque,min(hi.x,min(hi.y,hi.z)));
    if(end<=start) return background;
    vec3 scale=1./(dustHigh.xyz-dustLow.xyz);
    vec3 origin=(d*start-dustLow.xyz)*scale;
    vec3 span=d*(end-start)*scale;
    float steps=clamp(ceil((end-start)*1.12),9.,28.);
    float stepSize=(end-start)/steps;
    // Spread adjacent rays across each interval to hide the steps at grazing angles.
    float jitter=.1+.8*fract(52.9829189*fract(dot(floor(gl_FragCoord.xy),vec2(.06711056,.00583715))));
    float transmission=1.;
    vec3 scatter=vec3(0);
    // Resolve narrow streamers below the spacing of the lighting samples.
    // Use a fixed surface frame so a camera pan cannot move them.
    vec3 centre=.5*(dustLow.xyz+dustHigh.xyz);
    vec3 ray=shipDirection(direction);
    vec3 originInShip=console.y>.5?chase.xyz:toShip(cabinEye.xyz);
    float beam=0.;
    for(int i=0;i<int(steps);i++) {
        vec4 fog=dustSample(origin+span*((float(i)+jitter)/steps));
        if(fog.a<.006) continue;
        float t=start+stepSize*(float(i)+jitter);
        vec3 p=d*t-centre;
        float r=length(p.xz);
        float streak=streamer(p,r);
        float opacity=1.-exp(-fog.a*fog.a*stepSize*(.11+4.25*streak*streak));
        float weight=transmission*opacity;
        scatter+=weight*fog.rgb*1.7;
        if(systems.x>.5) beam+=weight*headlightBeam(originInShip+ray*t);
        transmission*=1.-opacity;
        if(transmission<.012) break;
    }
    float phase=max(0.,ray.z);
    scatter+=vec3(.83,.925,1.)*(1.-exp(-(10.+11.*phase*phase+6.*max(0.,-ray.z))*beam));
#ifdef VIEW_CHASE
    if(systems.x+signals.x>0. && transmission<1.) scatter+=lampGlow(ray,opaque,transmission);
#endif
    return background*transmission+scatter;
}
#endif
