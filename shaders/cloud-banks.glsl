// Both views sample the same moving weather at a point on Home's
// reference sphere, in kilometres. Only the local view has a terrain map.
float field(vec3 p) {
    vec3 i=floor(p),f=fract(p);
    f=f*f*(3.-2.*f);
    vec2 uv=mod(i.xz+vec2(37,17)*i.y+f.xz,256.);
    vec2 pair=textureLod(slices,(uv+1.5)/258.,0.).rg;
    return mix(pair.x,pair.y,f.y);
}

#include "regions.glsl"

struct Bank {
    float strength, moisture, cover;
};

float belt(vec3 p) {
#ifdef VIEW_WEATHER
    vec2 q=projectMap(p)/mapWidth;
    if(max(abs(q.x),abs(q.y))>.499 || dot(p,mapNormal)<0.) return mountainBelt(p);
    return textureLod(heights,q+.5,0.).b;
#else
    return mountainBelt(p);
#endif
}

Bank cloudBank(vec3 surface,float h) {
    vec3 low=windPosition(surface,weather.x);
    float strength=forceRain?.79:convection(low,weather.x);
    if(h>=layer.y*.001) return Bank(strength,0.,0.);
    float moisture=field(windPosition(surface,weather.x*.67)*.02+vec3(0,10,0));
    // Moist air rises on the windward side of mountain belts. Sample
    // the same broad relief as the ground, skipping individual crags.
    if(moisture>.28) {
        float a=weather.x*spinZ;
        vec3 wind=cross(vec3(spinX*cos(a),spinX*sin(a),spinZ),surface);
        float rise=belt(surface)-belt(surface-wind*330.);
        moisture+=.46*rise*smoothstep(.28,.48,moisture);
    }
    float cover=moisture>.37?field(low*.18+vec3(.38,0,0)):0.;
    return Bank(strength,moisture,cover);
}

float stratus(float moisture,float bank) {
    return smoothstep(.64,.81,moisture+.21*(bank-.5));
}

float cumulusBias(float cover,float humid) {
    return .56*(cover-.5)+.57*(humid-.78);
}

float towerMass(vec3 pos) {
    return field(pos*.38)+.46*field(pos*.81);
}

// Independent upper winds carry short rows of altocumulus and longer
// translucent ice streaks. Use a different scale along the wind direction.
float upperCloud(vec3 surface,float h,bool middle,float detail) {
    vec3 q=windPosition(surface,weather.x*(middle?1.41:2.24));
    float bank=field(q*.023+(middle?vec3(8,1,3):vec3(4,7,11)));
    if(bank<.53) return 0.;
    // At a distance use the mean opacity across the rows or streaks.
    float cover=middle?smoothstep(.56,.84,bank):smoothstep(.54,.84,bank);
    float average=middle?.74:.21;
    if(detail==0.) return cover*average;
    float warp=field(q*.26);
    vec3 axis=normalize(middle?vec3(.45,.25,1):vec3(-.7,.3,1));
    vec3 cell=q-axis*dot(q,axis)*(middle?.57:.915)+warp*2.;
    if(middle) {
        float row=field(cell*1.75)+.36*field(cell*4.8);
        float profile=1.-smoothstep(.03,.55,abs(h-5.-.21*(warp-.5)));
        return cover*mix(average,1.85*profile*smoothstep(.55,.90,row),detail);
    }
    float ice=.68*field(cell*.92)+.32*field(cell*3.7);
    float profile=1.-smoothstep(.05,.65,abs(h-12.35));
    return cover*mix(average,.51*smoothstep(.35,.77,ice)*profile,detail);
}
