// Both spheres use camera-relative centres. In cruise the same rays hit the
// same coastlines on either side of a change of physics origin.
vec3 highClouds(vec3 p,vec3 n,vec3 d,float day) {
    float coast=continent(p);
    float lat=abs(dot(n,vec3(0,.6,-.8)));
    float ice=smoothstep(.88,.99,lat+.11*(terrainNoise(p*.056)-.4));
    float wet=terrainNoise(p*.019+vec3(4,6,9));
    vec3 land=mix(vec3(.49,.38,.22),vec3(.105,.29,.16),smoothstep(.25,.7,wet));
    vec3 water=mix(vec3(.022,.092,.225),vec3(.075,.43,.51),exp(min(0.,coast)*39.));
    float reflection=pow(max(0.,dot(reflect(d,n),sun)),64.);
    water+=vec3(.75,.66,.52)*reflection;
    vec3 c=mix(water,land,smoothstep(-.005,.005,coast));
    c=mix(c,vec3(.82,.89,.94),ice);

    // Static storm bands on the distant disc. No volume integration,
    // terrain maps or wind updates are needed at this distance.
    if(weather.y>.5) {
        vec3 q=p*vec3(.021,.041,.021);
        q+=2.3*terrainNoise(p*.013);
        float belt=.58*terrainNoise(q)+.26*terrainNoise(3.*q)+.16*terrainNoise(9.*q);
        float vapor=smoothstep(.43,.68,belt);
        // Sunlight catches high cloud tops past the surface terminator.
        float dusk=1.-smoothstep(0.,.32,abs(dot(n,sun)));
        if(dusk>0. && belt>.32) {
            float wisps=terrainNoise(q*28.)-.5;
            vapor=smoothstep(.43,.68,belt+.19*wisps*dusk);
            day+=.16*dusk*vapor*(1.+wisps);
        }
        if(forceRain || forceFog) vapor=.7+.3*vapor;
        c=mix(c,vec3(.88,.93,1.),vapor);
    }
    float edge=1.-max(0.,-dot(d,n));
    c=c*(vec3(.025,.047,.086)+day*vec3(1.,.94,.89));
    return mix(c,vec3(.16,.46,.82)*(.08+.92*day),.1+.77*pow(edge,3.));
}

vec3 globe(vec3 c,vec3 d,vec4 sphere,bool home) {
    // Measure the ray's miss distance in radii, without subtracting two
    // large squared distances at the limb.
    vec3 centre=sphere.xyz/sphere.w;
    float along=dot(d,centre);
    if(along<=0.) return c;
    vec3 perpendicular=along*d-centre;
    float r=length(perpendicular);
    float aa=max(.00015,along*.001/console.x);
    if(r>1.+aa+(home?.067:0.)) return c;
    vec3 n=normalize(perpendicular-d*sqrt(max(0.,1.-r*r)));
    float elevation=dot(n,sun);
    float day=smoothstep(-.12,.20,elevation)*(.33+.75*max(0.,elevation));
    vec3 surface;
    if(home) {
        // A narrow scattering layer sits inside a broader blue halo.
        // Tangent rays can still see lit air when the ground hides the sun.
        float height=abs(r-1.);
        float light=smoothstep(-.35,.05,dot(perpendicular,sun));
        float rim=exp(-height*350.);
        float halo=exp(-height*65.);
        float sunset=exp(-length(d-sun)*6.);
        vec3 air=light*(vec3(.36,.61,.83)*rim+vec3(.045,.23,.48)*halo)
                 +vec3(1.,.49,.16)*sunset*(rim+.66*halo);
        c+=air;
        // Beyond the antialiased limb only the atmospheric glow survives.
        if(r>=1.+aa) return c;
        surface=highClouds(n*(sphere.w*.001),n,d,day);
        surface+=air;
    } else {
        float rock=.53*terrainNoise(n*12.)+.31*terrainNoise(n*46.)+.16*terrainNoise(n*160.);
        surface=vec3(.42,.409,.393)*(.5+rock)*(.064+day);
    }
    return mix(surface,c,smoothstep(1.-aa,1.+aa,r));
}
