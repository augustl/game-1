#include "terrain.glsl"

// Return distance in metres. Start at the outer bound of the mountains
// and stop at sea level, even if the far side of the planet is visible.
float terrainHit(vec3 d,float sea) {
    const float ceiling=3700.;
    float b=dot(eye.xyz,d);
    float k=eye.w*(2.*viewZ.w+eye.w);
    float disc=b*b-k+ceiling*(2.*viewZ.w+ceiling);
    if(disc<0.) return sea;
    float root=sqrt(disc);
    float t=max(0.,-b-root),end=min(sea,-b+root);
    // Skip the level approach. This also preserves the analytic pad hit.
    float levelDistance=4000.-length(eye.xyz-vec3(0,viewZ.w,0));
    t=max(t,levelDistance);
    if(t>=end) return sea;
    float last=t,previous=0.;
    for(int i=0;i<48;i++) {
        vec3 p=eye.xyz+d*t;
        float radius=length(p);
        float altitude=(k+t*(2.*b+t))/(radius+viewZ.w);
        float terrain=1000.*max(0.,relief(p*(viewZ.w*.001/radius)));
        float gap=altitude-terrain;
        if(gap<=.01) {
            if(gap>=0. || last==t) return t;
            // Refine the first crossing, including the near side of a ridge.
            for(int j=0;j<6;j++) {
                float mid=(last+t)*.5;
                vec3 m=eye.xyz+d*mid;
                float h=(k+mid*(2.*b+mid))/(length(m)+viewZ.w);
                float delta=h-1000.*max(0.,relief(normalize(m)*(viewZ.w*.001)));
                if(delta>0.) { last=mid; previous=delta; }
                else { t=mid; gap=delta; }
            }
            return mix(last,t,previous/(previous-gap));
        }
        if(t>=end) break;
        previous=gap;
        last=t;
        // Approach a ridge cautiously. A long step past its crest would
        // leave holes in the silhouette, especially on rising sight lines.
        float slope=mix(.34,1.24,smoothstep(150.,850.,terrain));
        float stepSize=gap/max(.28,slope-(b+t)/radius);
        t=min(end,t+clamp(stepSize,clamp(t*.012,1.,240.),2100.));
    }
    return sea;
}
