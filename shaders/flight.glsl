// Both sides of a flight layer use the same pixel centres and projection.
layout(set=2,binding=1) uniform sampler2D atmosphere;

vec2 viewPlane() {
    vec2 uv=(2.*gl_FragCoord.xy-vec2(viewX.w,viewY.w))/viewY.w;
    return uv*(viewY.w/(720.*console.x));
}

vec3 flightDirection(vec2 uv) {
    return viewZ.xyz+.68*(uv.x*viewX.xyz-uv.y*viewY.xyz);
}

void flightLight() {
    shipLight=schoolWorld==0. && practiceWorld && localDetail>0.?texelFetch(atmosphere,ivec2(0,int(layer.w)),0).rg:vec2(1);
}

// Project thin streaks along local gravity, with a small crosswind.
vec3 fallingRain(vec3 c,vec3 d) {
    vec3 vertical=normalize(eye.xyz);
    vec3 fall=normalize(vertical-towers[0].xyz*.024);
    vec2 slope=vec2(dot(fall,viewX.xyz),dot(fall,viewY.xyz));
    slope-=dot(fall,d)*vec2(dot(d,viewX.xyz),dot(d,viewY.xyz));
    vec2 p=gl_FragCoord.xy/viewY.w;
    float streak=0.;
    for(int i=0;i<2;++i) {
        vec2 q=p*(i==0?vec2(113.,6.):vec2(175.,11.));
        q.x+=p.y*slope.x*148.;
        float seed=hash(vec2(floor(q.x),i));
        q.y+=seed*30.+weather.x*(7.+seed*4.)*sign(slope.y);
        float r=hash(floor(q));
        vec2 off=fract(q)-vec2(.18+.64*r,.5);
        streak+=smoothstep(.58,.92,r)*exp(-abs(off.x)*14.-abs(off.y)*21.);
    }
    return c+vec3(.64,.76,.85)*weather.z*streak*(.22+.23*localUp.w);
}
