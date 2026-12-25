// Twelve horizontal slices occupy a 4 by 3 atlas in the sky buffer.
const vec2 dustTiles=vec2(4,3);
mat3 dustFrame() {
    return mat3(dustEast.xyz,dustUp.xyz,cross(dustEast.xyz,dustUp.xyz));
}

#ifndef VIEW_DUST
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
    float steps=clamp(ceil((end-start)*1.5),10.,36.);
    float stepSize=(end-start)/steps;
    float jitter=.35+.3*hash(gl_FragCoord.xy);
    float transmission=1.;
    vec3 scatter=vec3(0);
    // Resolve narrow streamers below the spacing of the lighting samples.
    // Use a fixed surface frame so a camera pan cannot move them.
    vec3 centre=.5*(dustLow.xyz+dustHigh.xyz);
    for(int i=0;i<int(steps);i++) {
        vec4 fog=dustSample(origin+span*((float(i)+jitter)/steps));
        if(fog.a==0.) continue;
        vec3 p=d*(start+stepSize*(float(i)+jitter))-centre;
        float r=length(p.xz);
        vec2 fan=p.xz/(1.+.09*r);
        float streak=noise(fan*1.86+vec2(.22*(r-weather.x*10.),p.y*1.3));
        float opacity=1.-exp(-fog.a*fog.a*stepSize*(.38+5.6*streak*streak));
        scatter+=transmission*opacity*fog.rgb*1.7;
        transmission*=1.-opacity;
        if(transmission<.012) break;
    }
    return background*transmission+scatter;
}
#endif
