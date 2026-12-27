#ifdef VIEW_PLANET
layout(set=2,binding=5) uniform sampler2D slices;
#else
layout(set=2,binding=4) uniform sampler2D slices;
#endif
#include "cloud-banks.glsl"

// Intersect the ray with a cloud layer, then project back to sea level.
// Sampling at the ground hit would slide the banks sideways near the limb.
vec3 layerSurface(vec3 p,vec3 d,float radius,float h) {
    float b=dot(p,d);
    float distance=b+sqrt(b*b+h*(2.*radius+h));
    return (p-d*distance)*(radius/(radius+h));
}

// Approximate opacity from above. Resolve individual cells only when
// their kilometre-scale shapes cover several pixels.
float cloudCover(vec3 p,vec3 d,float footprint,out float shade) {
    float radius=homeSphere.w*.001;
    float detail=1.-smoothstep(.35,2.,footprint);
    float rows=.49*upperCloud(layerSurface(p,d,radius,5.),5.,true,detail);
    float ice=.85*upperCloud(layerSurface(p,d,radius,12.35),12.35,false,detail);
    float through=(1.-rows)*(1.-ice);
    shade=1.;
    if(forceFog) return 1.-.28*through;

    vec3 surface=layerSurface(p,d,radius,1.5);
    Bank bank=cloudBank(surface,1.5);
    vec3 low=windPosition(surface,weather.x);
    float sheet=stratus(bank.moisture,field(low*.104+7.));
    float humid=smoothstep(.37,.70,bank.moisture);
    float cells=cumulusBias(bank.cover,humid);
    float strength=bank.strength;
    if(detail>0.) {
        vec3 pos=low*(1.+1.5/radius);
        vec3 cell=(pos+vec3(2.1,0,0))*.69;
        cells+=detail*(.58*(field(cell)-.5)+.29*(field(cell*2.09)-.5));
        float mass=towerMass(pos);
        // One sunward sample brings out folds before the local shadow pass.
        float ahead=towerMass(pos+windPosition(sun,weather.x));
        shade-=detail*through*clamp(.08+.38*(ahead-mass),0.,.38);
        strength+=detail*.135*(mass-.73);
    }
    float cumulus=humid*smoothstep(-.19,.18,cells);
    float tower=smoothstep(.57,.74,strength);
    return 1.-(1.-sheet)*(1.-cumulus)*(1.-tower)*through;
}

vec3 homeSurface(vec3 p,vec3 n,vec3 d,float day,float footprint) {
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

    if(weather.y>.5) {
        float shade;
        float vapor=cloudCover(p,d,footprint,shade);
        // Sunlight catches high cloud tops past the surface terminator.
        float dusk=1.-smoothstep(0.,.32,abs(dot(n,sun)));
        day+=.16*dusk*vapor;
        c=mix(c,vec3(.88,.93,1.)*shade,vapor);
    }
    float edge=1.-max(0.,-dot(d,n));
    c=c*(vec3(.025,.047,.086)+day*vec3(1.,.94,.89));
    return mix(c,vec3(.16,.46,.82)*(.08+.92*day),.1+.77*pow(edge,3.));
}

// Both spheres use camera-relative centres on either side of an origin change.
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
        // Project one pixel onto the surface, in kilometres.
        float distance=(along+dot(d,n))*sphere.w*.001;
        float footprint=distance/(fittings.w*console.x*max(.15,-dot(d,n)));
        surface=homeSurface(n*(sphere.w*.001),n,d,day,footprint);
        surface+=air;
    } else {
        float rock=.53*terrainNoise(n*12.)+.31*terrainNoise(n*46.)+.16*terrainNoise(n*160.);
        surface=vec3(.42,.409,.393)*(.5+rock)*(.064+day);
    }
    return mix(surface,c,smoothstep(1.-aa,1.+aa,r));
}
