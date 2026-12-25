// A hardware filter can round the high byte back to eight bits before
// the two channels are combined. Interpolate in floating point to preserve slopes.
float moonSample(sampler2D field,vec2 uv,bool farMap) {
    // Each gather returns one byte from the same four neighbouring
    // texels. Aim at their common corner, away from gather boundaries.
    vec2 size=vec2(textureSize(field,0));
    vec2 p=clamp(uv*size-.5,vec2(0),size-1.);
    vec2 corner=min(floor(p),size-2.);
    vec2 w=p-corner;
#ifdef WEBGL
    // WebGL 2 lacks textureGather. Keep its component order for the interpolation below.
    ivec2 at=ivec2(corner);
    vec4 a=texelFetch(field,at+ivec2(0,1),0);
    vec4 b=texelFetch(field,at+ivec2(1,1),0);
    vec4 c=texelFetch(field,at+ivec2(1,0),0);
    vec4 d=texelFetch(field,at,0);
    vec4 hi=farMap?vec4(a.b,b.b,c.b,d.b):vec4(a.r,b.r,c.r,d.r);
    vec4 lo=farMap?vec4(a.a,b.a,c.a,d.a):vec4(a.g,b.g,c.g,d.g);
#else
    vec2 centre=(corner+1.)/size;
    vec4 hi=farMap?textureGather(field,centre,2):textureGather(field,centre,0);
    vec4 lo=farMap?textureGather(field,centre,3):textureGather(field,centre,1);
#endif
    vec4 h=(hi*heightScale.x+lo*heightScale.y-1.)*512.;
    return mix(mix(h.w,h.z,w.x),mix(h.x,h.y,w.x),w.y);
}

float moonHeight(vec2 metres,float distance) {
    float fine=0.;
    if(distance<88.) {
        vec2 uv=(metres*.001-detailMap.xy)/detailMap.z+.5;
        fine=moonSample(detailHeights,uv,false);
        if(distance<54.) return fine;
    }
    vec2 q=metres*(.001/mapWidth);
    float edge=max(abs(q.x),abs(q.y));
    if(edge>.49) return moonSample(heights,q*.2+.5,true);
    float h=moonSample(heights,q+.5,false);
    if(edge>.38)
        h=mix(h,moonSample(heights,q*.2+.5,true),smoothstep(.38,.49,edge));
    return mix(fine,h,smoothstep(54.,88.,distance));
}

// A ray can strike a peak above the geometric horizon or descend below
// the datum before it finds the floor of a crater. Keep working in metres.
float moonHit(vec3 d,float sphere) {
    float b=dot(eye.xyz,d), k=eye.w*(2.*viewZ.w+eye.w);
    float disc=b*b-k;
    float outer=disc+320.*(2.*viewZ.w+320.);
    if(outer<0.) return 1.e15;
    float root=sqrt(outer);
    float t=max(0.,-b-root),end=-b+root;
    if(end<=0.) return 1.e15;
    if(eye.y>0.) {
        vec3 local=eye.z<-.5*route.w?atB(eye.xyz):eye.xyz;
        float flatRun=104.-length(local.xz);
        if(sphere>=0. && sphere<flatRun) return sphere;
        t=max(t,flatRun);
    }
    vec2 origin=projectMap(eye.xyz),slope=projectMap(d);
    float last=t,previous=0.;
    for(int i=0;i<64;i++) {
        float square=k+t*(2.*b+t);
        float radius=sqrt(viewZ.w*viewZ.w+square);
        vec2 point=(origin+slope*t)*(viewZ.w/radius);
        float h=t==0.?eyeGround:moonHeight(point,t);
        float gap=square/(radius+viewZ.w)-h;
        if(gap<=.006) {
            if(gap>=0. || last==t) return t;
            for(int j=0;j<5;j++) {
                float mid=.5*(last+t);
                float m=k+mid*(2.*b+mid);
                float r=sqrt(viewZ.w*viewZ.w+m);
                float delta=m/(r+viewZ.w)-moonHeight((origin+slope*mid)*(viewZ.w/r),mid);
                if(delta>0.) { last=mid; previous=delta; }
                else { t=mid; gap=delta; }
            }
            return mix(last,t,previous/(previous-gap));
        }
        if(t>=end) break;
        last=t;
        previous=gap;
        float rising=(b+t)/radius;
        float pitch=t<85.?1.45:.78;
        float stride=max(.18,min(t*.018,85.));
        stride=max(stride,float(max(0,i-22))*min(t*.007,5.));
        t=min(end,t+max(stride,gap/max(.15,pitch-rising)));
    }
    return 1.e15;
}

vec3 moonLight(vec3 hit,float t,vec3 albedo,float day,float shade) {
    vec3 vertical=normalize(hit);
    vec2 xy=projectMap(vertical)*viewZ.w;
    float delta=mix(.42,mapWidth*500./mapSize,smoothstep(50.,92.,t));
    delta*=mix(1.,5.,smoothstep(.38,.49,max(abs(xy.x),abs(xy.y))*.001/mapWidth));
    vec2 x=vec2(delta,0);
    float left=moonHeight(xy-x,t),right=moonHeight(xy+x,t);
    float back=moonHeight(xy-x.yx,t),front=moonHeight(xy+x.yx,t);
    vec2 gradient=vec2(right-left,front-back)/(2.*delta);
    vec3 n=normalize(vertical-gradient.x*mapX-gradient.y*mapY);
    float elevation=dot(vertical,sun);
    float diffuse=max(0.,dot(n,sun));
    // Look for a higher rim on the sunward side. Increase the spacing
    // down the shadow and soften gaps smaller than one terrain texel.
    float h=moonHeight(xy,t);
    if(elevation>0. && elevation<.70 && diffuse>0.) {
        vec2 light=projectMap(sun);
        float stepM=delta*2.1;
        for(int i=0;i<12;i++) {
            float rise=stepM*(elevation+.5*stepM/viewZ.w);
            float block=moonHeight(xy+light*stepM,t+stepM)-h-rise;
            shade=min(shade,mix(.13,1.,smoothstep(-.018,.016,-block/stepM)));
            if(shade<.14) break;
            stepM*=1.72;
        }
    }
    float curve=(left+right+back+front-4.*h)/delta;
    float cavity=1.-.33*smoothstep(.04,.66,curve);
    vec3 bounce=vec3(.051,.063,.093)+day*vec3(.162,.166,.18);
    albedo*=1.+.25*smoothstep(.28,.84,length(gradient));
    vec3 key=vec3(1.,.956,.89)*day*shade*sqrt(diffuse)*1.72;
    return albedo*(bounce+key)*cavity;
}
