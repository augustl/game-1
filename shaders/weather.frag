#version 450
#extension GL_GOOGLE_include_directive : require
#include "camera.glsl"
layout(set=2,binding=0) uniform sampler2D slices;
#include "surface.glsl"
layout(location=0) out vec4 color;

// Distances in this pass are kilometres. Keep rays in planet space, even
// at the horizon, where one ray can cross a cloud layer twice.
float radius;
vec3 camera,ray;
float b;
vec2 shell(float height) {
    float c=(eye.w*.001-height)*(2.*radius+eye.w*.001+height);
    float det=b*b-c;
    if(det<0.) return vec2(1.e8,-1.e8);
    float root=sqrt(det);
    return vec2(-b-root,-b+root);
}

float field(vec3 p) {
    vec3 i=floor(p),f=fract(p);
    f=f*f*(3.-2.*f);
    vec2 uv=mod(i.xz+vec2(37,17)*i.y+f.xz,256.);
    vec2 pair=textureLod(slices,(uv+1.5)/258.,0.).rg;
    return mix(pair.x,pair.y,f.y);
}

// Approximate the slant column through exponential air. The planet's
// shadow falls across the lower air before it reaches the high clouds.
const vec3 blue=vec3(.010,.024,.055);
vec3 sunlightAt(float h,float elevation) {
    float tangent=sqrt(2.*max(h,0.)/radius);
    float day=smoothstep(-.013,.014,elevation+tangent);
    float path=exp(-h/5.3)/(max(0.,elevation)+.066);
    if(elevation<0.) path*=1.-elevation*10.;
    return day*exp(-blue*5.3*path);
}

vec3 sunDisc(vec3 transmission) {
    float angle=length(ray-sun);
    float glow=.12*exp(-angle*7.)+.64*exp(-angle*50.)+2.4*(1.-smoothstep(.010,.014,angle));
    return transmission*vec3(1.,.89,.65)*glow*(1.-.88*systems.z*(1.-console.y));
}

void air(vec2 span,out vec3 scatter,out vec3 transmission) {
    float mu=dot(ray,sun);
    float phase=.78+.56*mu*mu;
    float glare=.16+.023/pow(max(.04,1.045-mu),1.55);
    // Short air paths near the ground cross little change in density.
    int steps=clamp(int(ceil(span.y-span.x)),2,16);
    float ds=(span.y-span.x)/float(steps);
    transmission=vec3(1);
    scatter=vec3(0);
    for(int i=0;i<steps;i++) {
        vec3 p=camera+ray*(span.x+(float(i)+.5)*ds);
        float h=max(0.,length(p)-radius);
        float elevation=dot(normalize(p),sun);
        vec3 light=sunlightAt(h,elevation);
        vec3 molecules=blue*exp(-h/5.3);
        float haze=.027*exp(-h/1.38);
        vec3 loss=molecules+haze;
        vec3 stepT=exp(-loss*ds);
        vec3 diffuse=vec3(.10,.145,.235)*smoothstep(-.19,.28,elevation);
        vec3 source=(molecules*phase+haze*glare)*light+loss*diffuse;
        scatter+=transmission*(1.-stepT)*source/max(loss,vec3(1.e-8));
        transmission*=stepT;
    }
    scatter=1.-exp(-scatter*2.18);
    scatter=sqrt(scatter);
    // Late light reaches high air after the surface has fallen into shadow.
    float twilight=dot(normalize(camera),sun);
    float grazing=exp(-abs(dot(ray,normalize(camera)))*5.);
    float amber=exp(-abs(twilight)*13.)*grazing*exp(-eye.w/16000.);
    scatter*=mix(vec3(.74,.90,1.08),vec3(1.32,.87,.69),amber);
    scatter+=vec3(.46,.10,.055)*amber*(.42+.58*max(0.,mu));
}

#include "regions.glsl"

// Rounded lobes on the edges of towers. Bound each feature point's jitter
// so cells beyond the eight adjacent lattice points cannot reach the lobe.
float billows(vec3 p) {
    vec3 base=floor(p),f=fract(p);
    float nearest=.49;
    for(int i=0;i<8;i++) {
        vec3 corner=vec3(i&1,(i>>1)&1,i>>2);
        vec3 a=fract((base+corner)*vec3(.1031,.1030,.0973));
        a+=dot(a,a.yxz+33.33);
        vec3 centre=fract((a.xxy+a.yxx)*a.zyx)-.5;
        vec3 d=corner+.58*centre-f;
        nearest=min(nearest,dot(d,d));
    }
    return 1.-smoothstep(.16,.70,sqrt(nearest));
}

// A shadow probe only travels a few kilometres. Share the weather
// region with its starting point, then sample the actual folds in 3D.
struct Bank {
    float strength, moisture, cover;
};

float belt(vec3 p) {
    vec2 q=projectMap(p)/mapWidth;
    if(max(abs(q.x),abs(q.y))>.499 || dot(p,mapNormal)<0.) return mountainBelt(p);
    return textureLod(heights,q+.5,0.).b;
}

Bank sampleBank(vec3 p,float h) {
    if(forceFog || h<.25) return Bank(0.,0.,0.);
    vec3 surface=normalize(p)*radius;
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

// Extinction per kilometre in coordinates moving with the low banks.
float cloud(vec3 pos,float h,Bank region,float detail) {
    if(h<.25 || h>12.5 || forceFog) return 0.;
    float strength=region.strength;
    float density=0.;
    if(h<layer.y*.001) {
        float moisture=region.moisture;
        float humid=smoothstep(.37,.70,moisture);
        // Low, almost level stratus breaks into banks at the dry edge.
        if(h<1.5 && moisture>.56) {
            float bank=field(normalize(pos)*(radius*.104)+7.);
            float q=(h-.28-.28*bank)/(.48+.45*bank);
            density=5.*smoothstep(.64,.81,moisture+.21*(bank-.5))
                    *smoothstep(0.,.18,q)*(1.-smoothstep(.58,1.,q+.24*(field(pos*2.)-.5)));
        }
        if(h>layer.x*.001 && humid>0.) {
            vec3 cell=(pos+vec3(2.1,0,0))*.69;
            float cover=region.cover;
            float q=(h-layer.x*.001)/((layer.y-layer.x)*.001);
            float shape=.58*field(cell)+.29*field(cell*2.09)+.13*field(cell*4.25)
                       +.56*(cover-.5)+.57*(humid-.78)-.50-.45*q*q-.19*(1.-smoothstep(0.,.17,q));
            if(detail>0. && shape>-.08) shape+=detail*(.18*(field(cell*8.51)-.56)+.09*(field(cell*17.26)-.5));
            density+=6.5*smoothstep(0.,.3,shape)*smoothstep(0.,.08,q)*(1.-smoothstep(.88,1.,q));
        }
    }

    // A broad, dark base feeds narrower towers. Wind spreads the anvil
    // downwind just below the tropopause.
    if(h>.78 && h<12.5 && strength>.52) {
        float anvil=smoothstep(8.7,10.8,h)*(1.-smoothstep(11.,12.5,h));
        pos+=vec3(1.6,0,-3.2)*anvil;
        float mass=field(pos*.38)+.46*field(pos*.81);
        float shape=(strength-.64)*3.4+.46*(mass-.73)-.047*h
                   +anvil*.39-.64*smoothstep(10.9,12.5,h);
        if(detail>0. && shape>-.24 && shape<.56)
            shape+=detail*(.24*(billows(pos*.75)-.42)+.20*(field(pos*2.2)-.52)+.10*(field(pos*6.)-.5));
        density+=5.8*smoothstep(0.,.31,shape)*smoothstep(.52,.63,strength)
                *smoothstep(.88,1.21,h+.19*(mass-.73));
    }
    return density;
}

// Independent upper winds carry short rows of altocumulus and longer
// translucent ice streaks. Use a different scale along the wind direction.
float highCloud(vec3 p,float h) {
    bool middle=h>4.5 && h<5.65;
    if(!middle && (h<11.7 || h>13.)) return 0.;
    vec3 q=windPosition(normalize(p)*radius,weather.x*(middle?1.41:2.24));
    float bank=field(q*.023+(middle?vec3(8,1,3):vec3(4,7,11)));
    if(bank<.53) return 0.;
    float warp=field(q*.26);
    vec3 axis=normalize(middle?vec3(.45,.25,1):vec3(-.7,.3,1));
    vec3 cell=q-axis*dot(q,axis)*(middle?.57:.915)+warp*2.;
    if(middle) {
        float row=field(cell*1.75)+.36*field(cell*4.8);
        float profile=1.-smoothstep(.03,.55,abs(h-5.-.21*(warp-.5)));
        return 1.85*profile*smoothstep(.56,.84,bank)*smoothstep(.55,.90,row);
    }
    float ice=.68*field(cell*.92)+.32*field(cell*3.7);
    return .51*smoothstep(.54,.84,bank)*smoothstep(.35,.77,ice)
            *(1.-smoothstep(.05,.65,abs(h-12.35)));
}

// Surface fog and rain occupy real volumes. The long streaks in a shaft
// come from sampling the same wind-sheared column at successive heights.
vec2 precipitation(vec3 p,float h) {
    if(h>1.5) return vec2(0);
    vec3 surface=normalize(p)*radius;
    vec3 low=windPosition(surface,weather.x);
    float fog=0.;
    if(h<.48) {
        vec3 slow=windPosition(surface,weather.x*.36);
        float bank=forceFog?1.:smoothstep(.78,.94,field(slow*.033+vec3(7,3,17)));
        float top=.11+.31*field(slow*.17);
        fog=bank*(1.-smoothstep(.0,top,h))*9.;
    }
    float rain=forceFog?0.:(forceRain?1.:shower(low,weather.x));
    if(rain>0.) {
        vec3 column=low+vec3(.13,0,-.22)*h;
        float streak=field(column*2.7)+.57*field(column*11.)+.32*field(column*32.);
        float curtains=.06+1.62*smoothstep(.69,1.32,streak);
        rain*=curtains*clamp((1.5-h)/.45,0.,1.)*.87;
    }
    return vec2(fog,rain);
}

// Trace to the actual spherical layer boundaries, including at low sun.
// The coarser density omits edge erosion. Stop once the column is opaque.
vec2 illumination(vec3 p) {
    if(weather.y<.5 || length(p)>radius+13.) return vec2(1);
    float bSun=dot(p,sun);
    float h=length(p)-radius;
    float depth=0.,distance=0.;
    const float edges[11]=float[]( .35,.95,1.45,1.95,2.6,3.45,6.65,8.6,10.,11.7,13. );
    for(int i=0;i<11;i++) {
        float height=edges[i];
        if(height<=h) continue;
        float next=sqrt(bSun*bSun+(height-h)*(2.*radius+height+h))-bSun;
        vec3 probe=p+sun*(.5*(distance+next));
        float altitude=length(probe)-radius;
        Bank region=sampleBank(probe,altitude);
        float k=cloud(windPosition(probe,weather.x),altitude,region,0.);
        k+=highCloud(probe,altitude)*(1.-smoothstep(.61,.81,region.strength));
        if(i==0) k+=precipitation(probe,altitude).x;
        depth+=k*(next-distance);
        if(depth>7.) break;
        distance=next;
    }
    float overhead=forceRain?1.:smoothstep(.61,.8,convection(windPosition(normalize(p)*radius,weather.x),weather.x));
    float diffuse=1.-.69*overhead*(1.-smoothstep(1.,11.,h));
    if(forceFog) diffuse=mix(.68,1.,smoothstep(.0,.3,h));
    return vec2(exp(-depth),diffuse);
}

// Three intervals grow away from the lit edge. The sun and position
// are already in the same rotating coordinates as the cloud density.
float selfShadow(vec3 pos,vec3 light,Bank region,float distance) {
    float ds=mix(.16,.34,smoothstep(12.,70.,distance));
    float depth=0.,start=0.;
    for(int j=0;j<3;j++) {
        vec3 probe=pos+light*(start+.5*ds);
        depth+=ds*cloud(probe,length(probe)-radius,region,0.);
        if(depth>6.) break;
        start+=ds;
        ds*=3.;
    }
    return depth;
}

void clouds(vec2 span,bool lower,inout vec3 radiance,inout float through) {
    float len=span.y-span.x;
    if(len<=0. || through<.012) return;
    float farView=smoothstep(18.,85.,span.x);
    // Shorten the last step instead of moving all the samples when
    // the path grows long enough to include another step.
    float n=lower?clamp(len*mix(10.,5.,farView),2.,mix(64.,34.,farView)):
                  clamp(len*mix(2.7,1.6,farView),4.,mix(52.,32.,farView));
    float bias=.93*smoothstep(6.,32.,len);
    // Spread neighbouring rays across each step, then break up the regular
    // pattern that would otherwise show through thin clouds.
    float jitter=fract(52.9829189*fract(dot(floor(gl_FragCoord.xy),vec2(.06711056,.00583715))));
    jitter+=.32*textureLod(slices,(mod(floor(gl_FragCoord.xy),256.)+1.5)/258.,0.).r;
    vec3 lightDir=windPosition(sun,weather.x);
    float mu=max(0.,dot(ray,sun));
    float forwardLight=.22*pow(mu,8.)+1.8*pow(mu,80.);
    for(float i=0.;i<n;i++) {
        float u=i/n;
        float next=min((i+1.)/n,1.);
        float ds=len*(next-u)*(1.-bias+bias*(u+next));
        float sampleOffset=.5+mix(.18,1.,smoothstep(.09,.32,ds))*(fract(jitter+.618*i)-.5);
        float t=span.x+len*mix(u,u*u,bias)+ds*sampleOffset;
        vec3 p=camera+ray*t;
        float h=max(0.,length(p)-radius);
        Bank region=sampleBank(p,h);
        float tower=smoothstep(.61,.81,region.strength);
        vec3 pos=windPosition(p,weather.x);
        float detail=1.-smoothstep(.24,1.12,max(ds,t*.02));
        float dense=cloud(pos,h,region,detail);
        float high=0.;
        if(!lower) {
            // Resolve thin decks along grazing rays even when a tower step
            // spans several cloudlets. No extra lighting trace is needed.
            if(ds>.55 && t<40.) {
                vec3 other=p+ray*ds*(sampleOffset<.5?.5:-.5);
                high=.5*(highCloud(p,h)+highCloud(other,length(other)-radius));
            } else high=highCloud(p,h);
            high*=1.-tower;
        }
        vec2 wet=lower?precipitation(p,h):vec2(0);
        float density=dense+high+wet.x+wet.y;
        if(density<=0.) continue;
        float v=dot(normalize(p),sun);
        float shadow=dense>0. && v>-.013-sqrt(2.*h/radius)?selfShadow(pos,lightDir,region,t):0.;
        float q=clamp((h-.85)/mix(2.6,10.7,tower),0.,1.);
        vec3 light=sunlightAt(h,v)*mix(vec3(1.,.43,.23),vec3(1.,.99,.98),smoothstep(-.07,.22,v));
        float day=smoothstep(-.19,.15,v);
        vec3 ambient=mix(vec3(.26,.32,.43),vec3(.53,.62,.75),sqrt(q));
        ambient*=(.08+.92*day)*(1.-.58*tower*(1.-q));
        ambient+=vec3(.24,.084,.12)*exp(-abs(v)*11.);
        float silver=exp(-shadow)*(.57+forwardLight)+.26*exp(-shadow*.23);
        vec3 lit=ambient+light*silver;
        vec3 bright=max(lit-.68,vec3(0));
        lit=min(lit,vec3(.68))+.36*(1.-exp(-bright*2.7));
        float rainLight=.49+.57*wet.y+.32*(1.-smoothstep(0.,.97,h));
        vec3 mist=(.07+.93*day)*(wet.x*vec3(.68,.73,.79)+wet.y*vec3(.23,.29,.36)*rainLight);
        lit=(lit*(dense+high)+mist)/density;
        // Haze to this sample, so a nearby curtain can obscure a distant tower.
        float height=max(0.,length(camera+ray*(.5*t))-radius);
        float haze=exp(-.034*t*exp(-height/6.));
        vec3 veil=vec3(.53,.66,.81)*(.12+.88*smoothstep(-.18,.05,v));
        float opacity=1.-exp(-density*ds);
        radiance+=through*opacity*mix(veil,lit,haze);
        through*=1.-opacity;
        if(through<.012) break;
    }
}

void main() {
    vec2 uv=(2.*gl_FragCoord.xy/layer.zw-1.)*vec2(viewX.w,viewY.w)/(720.*console.x);
    ray=normalize(viewZ.xyz+.68*(uv.x*viewX.xyz-uv.y*viewY.xyz));
    radius=viewZ.w*.001;
    camera=eye.xyz*.001;
    // The first two pixels in the extra row carry the ship and pad lighting.
    if(gl_FragCoord.y>=layer.w) {
        if(gl_FragCoord.x>2.) color=vec4(0);
        else if(gl_FragCoord.x>1.) {
            vec3 pad=vec3(0,radius,0);
            float rain=weather.y==1.?shower(windPosition(pad,weather.x),weather.x):float(forceRain);
            color=vec4(illumination(pad),rain,1.);
        } else color=vec4(illumination(camera),0,1);
        return;
    }
    b=dot(camera,ray);
    vec2 ground=shell(0.);
    if(b>=0.) ground.x=1.e8;
    // Test the miss sentinel in metres before converting back to km.
    float hit=terrainHit(ray,ground.x*1000.);
    bool surface=hit<1.e11;
    ground.x=hit*.001;
    vec2 span=shell(52.);
    span.x=max(0.,span.x);
    span.y=min(ground.x,span.y);
    if(span.y<=span.x) {
        color=vec4(sunDisc(vec3(1)),1.);
        return;
    }
    vec3 scatter,transmission;
    air(span,scatter,transmission);
    float visibility=transmission.g;
    if(surface) {
        // Low paths pick up more blue skylight. Use the integrated air
        // column so distant layers separate even on a clear day.
        float depth=1.-transmission.g;
        float day=smoothstep(-.06,.24,dot(normalize(camera+ray*ground.x),sun));
        float veil=smoothstep(.02,.85,depth);
        scatter*=mix(.30,.91,smoothstep(.08,.90,depth));
        scatter+=vec3(.13,.19,.25)*day*veil*(1.-.55*veil);
        visibility*=1.-.19*veil;
        visibility*=.62+.38*transmission.g;
    } else {
        scatter+=sunDisc(transmission);
        float day=smoothstep(-.16,.08,dot(normalize(camera),sun));
        visibility*=1.-day*(1.-smoothstep(2.,26.,eye.w*.001));
    }
    vec3 cloud=vec3(0);
    float through=1.;
    if(weather.y>.5) {
        // Split at the top of the low banks, visiting both sides of the
        // sphere in depth order. Use fewer steps in the upper atmosphere.
        vec2 top=shell(13.),low=shell(layer.y*.001);
        vec2 range=vec2(max(span.x,top.x),min(span.y,top.y));
        if(low.x>low.y) low=range.yy;
        for(int part=0;part<3;part++) {
            vec2 interval=part==0?vec2(range.x,min(low.x,range.y)):
                          part==1?vec2(max(range.x,low.x),min(range.y,low.y)):
                                  vec2(max(range.x,low.y),range.y);
            clouds(interval,part==1,cloud,through);
        }
        if(surface && through>.012 && dot(camera+ray*ground.x,sun)>0.) {
            vec3 point=camera+ray*ground.x;
            // The ground pass lights the pad before adding lamps.
            float weight=padWeight(point*1000.);
            if(weight<1.) visibility*=pow(groundLight(illumination(point),dot(normalize(point),sun)),1.-weight);
        }
    }
    // The top alpha bit distinguishes open sky from a terrain hit.
    float alpha=(surface?0.:128.)+round(127.*through*visibility);
    color=vec4(scatter*through+cloud,alpha/255.);
}
