#version 450
#extension GL_GOOGLE_include_directive : require
#ifndef VIEW_CHASE
#include "instruments.glsl"
#endif
#include "camera.glsl"
#ifdef VIEW_CHASE
layout(set=2,binding=0) uniform sampler2D atmosphere;
#else
layout(set=2,binding=1) uniform sampler2D atmosphere;
#endif
#include "surface.glsl"
layout(location=0) out vec4 color;
// Direct sunlight and diffuse skylight at the ship, from the weather pass.
vec2 shipLight;

#define cabinLight sunlight.w
const vec3 paint = vec3(.89,.88,.79);
const vec3 amber = vec3(.99,.43,.09);
const vec3 lamp = vec3(.37,.96,1.0);

float hash(vec2 p) {
    vec3 q = fract(p.xyx*vec3(.1031,.1030,.0973));
    q += dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float noise(vec2 p) {
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),
               mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}

vec3 sky(vec3 d) {
    vec3 a=abs(d);
    vec2 p = a.z>max(a.x,a.y) ? d.xy/a.z : (a.x>a.y ? d.zy/a.x : d.xz/a.y);
    float dust = noise(d.xz*12.+d.y)*.55 + noise(d.xy*35.)*.3 + noise(d.xy*130.)*.15;
    float band = exp(-7.*abs(dot(d,vec3(.47,.84,.26))+.08*(dust-.5)));
    vec3 c = vec3(.008,.016,.035) + vec3(.045,.075,.108)*band*dust;
    for (int i=0;i<2;++i) {
        vec2 s=p*(i==0 ? 90. : 220.);
        vec2 id=floor(s);
        float n=hash(id);
        vec2 off=fract(s)-.2-.6*vec2(hash(id+7.),hash(id+8.));
        float star=exp(-dot(off,off)*(i==0 ? 125. : 46.));
        c+=vec3(.85,.92,1.)*star*smoothstep(.95-.04*band,1.,n)*(i==0 ? .94 : .48);
    }
    if(route.w>0.) {
        // The parent planet is a distant backdrop in this local flight.
        vec3 axis=normalize(vec3(-.315,.159,-1.));
        vec3 off=(d-axis)/.102;
        float disc=length(off);
        if(disc<1.) {
            vec3 n=normalize(off-axis*sqrt(1.-disc*disc));
            vec2 p=n.xy*3.4;
            float land=noise(p)+.36*noise(p*4.)+.22*noise(p*11.);
            vec3 globe=mix(vec3(.04,.24,.46),vec3(.37,.44,.31),smoothstep(.82,.91,land));
            vec2 cloud=vec2(p.x,p.y*2.+noise(p*2.));
            float vapor=noise(cloud)+.46*noise(cloud*4.)+.24*noise(cloud*10.);
            globe=mix(globe,vec3(.94),smoothstep(.83,1.25,vapor));
            globe+=vec3(.19,.4,.6)*pow(disc,9.);
            c=globe*(.11+.97*smoothstep(-.04,.75,dot(n,sun)));
        }
        c+=vec3(.14,.36,.59)*exp(-abs(disc-1.)*47.);
    }
    if(localUp.w==0. || practiceWorld) return c;
    vec3 skyBase=c;
    float r=length(d-normalize(sun));
    vec3 axis = normalize(sun);
    float streak = abs(dot(d-axis,viewY.xyz));
    c+=vec3(1.,.72,.42)*(.009/(r+.01)+.55*exp(-r*23.)+.28*exp(-streak*570.-r*5.));
    c+=vec3(1.,.94,.78)*(1.-smoothstep(.012,.014,r));
    return console.y>.5?c:mix(c,skyBase,smoothstep(0.,.86,systems.z));
}

float stripe(float d, float width, float aa) {
    return 1.-smoothstep(max(0.,width-aa),width+aa,abs(d));
}
float grid(vec2 p,float scale,float width,vec2 aa) {
    vec2 dist=abs(fract(p/scale+.5)-.5)*scale;
    vec2 lines=(1.-smoothstep(vec2(width),vec2(width)+aa,dist))*
        (1.-smoothstep(.05*scale,.35*scale,aa));
    return max(lines.x,lines.y);
}

// Painted approach lane and concentric landing marks share the sphere's contact surface.
vec3 deck(vec2 p,vec2 aa,float grain,bool second) {
    float r=length(p), edge=site.w;
    float w=max(.002,length(aa)*.5);
    vec2 q=abs(p);
    float angle=atan(p.y,p.x);
    float panel=hash(floor((p+1.)/2.));
    vec3 c=vec3(.212,.234,.245)+.035*panel;
    c*=1.-.5*grid(p+1.,2.,.008,aa);
    c+=.05*grid(p+1.025,2.,.004,aa);
    c*=1.-.38*stripe(r-17.,.045,w);
    c=mix(c,paint,.86*stripe(r-edge+1.,.16,w));
    c=mix(c,amber,stripe(r-edge+2.1,.5,w)*step(.22,fract(angle*3.82)));
    c=mix(c,paint,.92*stripe(r-10.,.1,w));
    c=mix(c,paint,.8*stripe(r-9.48,.22,w)*step(.88,fract(angle*7.64+.44)));
    if(q.x < 4.6 && q.y < 18.) {
        c=mix(c,paint,stripe(q.x-4.,.075,w));
        c=mix(c,amber,stripe(q.x-4.4,.075,w));
        if(q.y<8.) {
            c=mix(c,paint,stripe(q.x-2.85,.14,w)*stripe(q.y,4.,w));
            c=mix(c,paint,stripe(q.y,.14,w)*stripe(q.x,2.85,w));
            if(q.y>4.8) c=mix(c,amber,stripe(q.y+.43*q.x-7.,.28,w)*stripe(q.x,2.6,w));
        }
        if(q.y>11.) {
            float labelX=p.y<0.?p.x:-p.x;
            float u=abs(labelX+1.05);
            float v=abs(q.y-14.3);
            float zero=stripe(max(u-.78,v-1.65),.22,w);
            float one=max(stripe(labelX-1.3,.24,w)*stripe(v,1.85,w),
                          stripe(labelX-.97,.35,w)*stripe(q.y-15.83,.32,w));
            float two=max(stripe(v-1.65,.22,w),stripe(v,.19,w))*stripe(labelX-1.2,1.,w);
            two=max(two,stripe(labelX-(q.y>14.3?2.:.4),.2,w)*stripe(v,1.65,w));
            c=mix(c,paint,max(zero,second?two:one));
        }
    }
    if(q.y>18. && q.x<5.) c=mix(c,paint,.8*stripe(q.x-3.7,.35,w)*step(.5,fract(q.y*.8)));
    return c*(.85+.24*grain);
}

vec3 atB(vec3 p) { return vec3(p.x,dot(p,route.xyz),dot(p.yz,vec2(-route.z,route.y))); }

// The climate axis puts the practice pad in the temperate belt. The
// height field supplies both ocean coasts and enclosed lake shores.
vec3 landscape(vec3 hit,vec3 d,float fine,float rock,float grain,float distance) {
    vec3 vertical=normalize(hit);
    vec3 p=vertical*(viewZ.w*.001);
    float fromPad=length(p-vec3(0,viewZ.w*.001,0));
    float coast=continent(p);
    float h=max(0.,(length(hit)-viewZ.w)*.001);
    float latitude=abs(dot(vertical,vec3(0,.6,-.8)));
    float temperature=1.-latitude*latitude-.29*h+.14*(terrainNoise(p*.073)-.5);
    if(coast<0.) {
        float gloss=pow(max(0.,dot(reflect(d,vertical),sun)),88.);
        vec3 water=mix(vec3(.026,.125,.245),vec3(.075,.48,.53),exp(coast*45.));
        return mix(vec3(.76,.86,.89),water,smoothstep(.015,.13,temperature))+
               vec3(1.,.86,.6)*gloss*(.72+.24*fine);
    }
    vec2 km=p.xz+.36*(p.y-viewZ.w*.001);
    vec2 field=mat2(.93,.37,-.37,.93)*km*vec2(2.9,4.9)+noise(km*.23);
    float crop=hash(floor(field));
    vec3 grass=mix(vec3(.16,.31,.11),vec3(.55,.56,.23),crop);
    grass*=.74+.28*rock+.19*fine+.12*(grain-.5);
    vec2 edge=abs(fract(field)-.5);
    grass*=1.-.32*smoothstep(.486,.5,max(edge.x,edge.y))*(1.-smoothstep(2.e3,10.e3,distance));
    float wood=noise(km*.42)+.6*rock+.23*fine;
    float moisture=terrainNoise(p*.019+vec3(4,6,9))+.26*(wood-.86);
    vec3 forest=mix(vec3(.06,.18,.16),vec3(.13,.32,.09),smoothstep(.38,.87,temperature));
    forest*=.64+.44*rock+.3*noise(km*2.3);
    vec3 scrub=mix(vec3(.63,.48,.27),vec3(.36,.46,.19),smoothstep(.18,.54,moisture));
    float farms=(1.-smoothstep(6.,18.,fromPad))*(1.-smoothstep(.13,.53,h));
    vec3 turf=mix(scrub,grass,farms);
    float trees=mix(smoothstep(.39,.63,moisture),smoothstep(.88,1.16,wood),farms);
    turf=mix(turf,forest,trees);
    turf=mix(vec3(.24,.39,.135)*(.45+fine+grain*.18),turf,smoothstep(70.,240.,length(km)*1000.));
    turf=mix(vec3(.76,.68,.45),turf,smoothstep(0.,.005,coast));
    vec3 stone=vec3(.39,.355,.33)*(.53+.7*rock+.25*fine);
    turf=mix(turf,stone,1.-smoothstep(.17,.35,temperature));
    float snow=1.-smoothstep(.08,.19,temperature+.13*(rock-.5)+.09*(noise(km*3.5)-.5));
    return mix(turf,vec3(.85,.9,.96)*(.89+.18*rock),snow);
}

// Map slopes keep lighting independent of the view. Screen derivatives
// can span a cliff or even cross into the sky at a ridge.
vec3 terrainNormal(vec3 vertical,float t) {
    vec3 p=vertical*(viewZ.w*.001);
    vec2 gradient=vec2(0);
    if(t>400.) {
        vec2 q=projectMap(p)/mapWidth+.5;
        vec2 dx=vec2(.25/mapSize,0.);
        vec2 dh=textureLod(heights,q+dx,0.).rg-textureLod(heights,q-dx,0.).rg;
        vec2 dv=textureLod(heights,q+dx.yx,0.).rg-textureLod(heights,q-dx.yx,0.).rg;
        gradient=vec2(dot(dh,heightScale),dot(dv,heightScale))*(2.*mapSize/mapWidth);
    }
    if(t<700.) {
        vec2 local=nearbyTerrain(p).ba*2.-1.;
        local/=sqrt(max(.01,1.-dot(local,local)));
        gradient=mix(local,gradient,smoothstep(400.,700.,t));
    }
    return normalize(vertical-gradient.x*mapX-gradient.y*mapY);
}

// Fade each octave towards its mean as its features get smaller
// than a pixel. Distant rays can skip the noise lookup entirely.
float filteredNoise(vec2 p,float frequency,float footprint) {
    float span=footprint*frequency;
    if(span>=1.) return .5;
    return mix(noise(p*frequency),.5,smoothstep(.35,1.,span));
}

vec3 ground(vec3 d,float t) {
    vec3 hit=eye.xyz+d*t;
    bool second = route.w>0. && hit.z < -.5*route.w;
    vec3 local=second?atB(hit):hit;
    vec2 p=local.xz;
    vec2 aa=max(vec2(.0001),fwidth(p)*.65);
    float r=length(p);
    float footprint=practiceWorld?t*.68/(360.*console.x):0.;
    float grain=mix(hash(floor(p*140.)),.5,smoothstep(.01,.10,footprint));
    float fine=filteredNoise(p,4.,footprint)*.27+filteredNoise(p,.93,footprint)*.33
              +filteredNoise(p,.16,footprint)*.4;
    float rock=filteredNoise(p,.033,footprint)*.4+filteredNoise(p,.01,footprint)*.35
              +filteredNoise(p,.002,footprint)*.25;
    vec3 c=mix(vec3(.25,.238,.236),vec3(.56,.54,.51),rock);
    c+=.16*(fine-.5)+.08*(grain-.5);
    c+=vec3(.115,.13,.145)*(grid(p,10.,.035,aa)+grid(p,100.,.13,aa)+grid(p,1000.,1.,aa));
    if(practiceWorld) c=landscape(hit,d,fine,rock,grain,t);
    if(local.y>0. && r<site.w) c=deck(p,aa,grain,second);
    if(local.y>0. && r>=site.w && abs(p.x)<5. && abs(p.y)<450.) {
        float lane=stripe(abs(p.x)-3.,.09,aa.x);
        c=mix(c,paint,.75*lane);
        c=mix(c,amber,.85*stripe(p.x,.14,aa.x)*step(.4,fract(p.y*.12)));
    }
    // Cast shadows toward the current sun in this pad's tangent frame.
    // Guard the horizontal and vertical directions at noon and the horizon.
    float elevation=dot(normalize(hit),sun);
    float day=smoothstep(-.006,.14,elevation);
    float shade=1.;
    vec3 lightDir=second?atB(sun):sun;
    if(local.y>0. && lightDir.y>0. && r<(second?900.:230.)) {
        if(r<80.) {
            vec2 toTop=lightDir.xz*site.z/max(.0001,lightDir.y);
            for(int k=0;k<4;++k) {
                vec2 delta=vec2(k<2?-site.x:site.x,k%2==0?-site.y:site.y)-p;
                float u=clamp(dot(delta,toTop)/max(.0001,dot(toTop,toTop)),0.,1.);
                shade=min(shade,1.-.70*stripe(length(delta-u*toTop),.36,.05+aa.x));
            }
        }
        if(route.w>0.) {
            vec3 foot=vec3(p.x,0.,p.y);
            vec3 inv=1./(lightDir+1.e-8);
            for(int i=0;i<(second?4:3);i++) {
                vec3 q=(buildings[i*2].xyz-foot)*inv;
                vec3 size=buildings[i*2+1].xyz*abs(inv);
                vec3 a=q-size,b=q+size;
                if(max(max(a.x,a.y),max(0.,a.z))<min(min(b.x,b.y),b.z)) shade=min(shade,i==3?.58:.32);
            }
        }
    }
    vec3 lit=c*(vec3(.055,.073,.105)+.92*day*shade);
    if(practiceWorld) {
        vec3 tint=mix(vec3(1.,.47,.23),vec3(1.,.99,.95),smoothstep(0.,.36,elevation));
        float daylight=smoothstep(-.14,.24,elevation);
        float facing=elevation;
        if(t<55000. && length(hit-vec3(0,viewZ.w,0))>3900.)
            facing=mix(dot(terrainNormal(normalize(hit),t),sun),elevation,smoothstep(24000.,55000.,t));
        float direct=day*clamp(.38+.99*facing,0.,1.3);
        lit=c*(vec3(.036,.055,.09)+daylight*vec3(.26,.34,.45)+tint*shade*direct*.72);
        float weight=padWeight(hit);
        if(weight>0.) {
            vec3 pad=texelFetch(atmosphere,ivec2(1,int(layer.w)),0).rgb;
            lit*=pow(groundLight(pad.xy,elevation),weight);
            if(r<site.w) {
                vec3 reflection=reflect(d,normalize(hit));
                lit+=pad.z*vec3(.12,.16,.21)*daylight*pow(1.-abs(dot(d,normalize(hit))),3.)*(.65+fine);
            }
        }
    }
    if(local.y>0. && r<240.) {
        vec2 q=abs(p);
        // Keep the inset lamps visible after sunset. The four perimeter
        // masts cast overlapping pools of cool light onto the landing marks.
        if(r<site.w) {
            vec2 l=vec2(q.x-5.6,mod(p.y+2.,4.)-2.);
            lit+=lamp*(1.7*exp(-length(l)*10.)+.15*exp(-length(l)*1.9));
            float edge=abs(r-site.w+1.);
            float angle=atan(p.y,p.x);
            float arc=r*abs(fract(angle*(36./6.2831853)+.5)-.5)*(6.2831853/36.);
            lit+=vec3(.32,.72,1.)*exp(-3.5*length(vec2(edge,arc)));
            lit+=vec3(.14,.38,.55)*exp(-edge*1.8)*(1.-day);
        }
        if(r<48.) {
            vec2 offset=q-site.xy;
            float dist2=dot(offset,offset);
            float apron=1.-smoothstep(31.,48.,r);
            lit+=c*vec3(.65,.88,1.)*apron*(.15+.35*(1.-day)+1.34/(1.+dist2*.023));
            lit+=lamp*.16*exp(-dist2*.12);
        }
        if(route.w>0. && q.x<14. && r>site.w && q.y<225.) {
            float dist=length(vec2(q.x-8.,mod(p.y+6.,12.)-6.));
            lit+=lamp*(1.5*exp(-dist*4.)+.16*exp(-dist*.7));
        }
        // Downlights above the hangar doors illuminate the apron below.
        if(route.w>0. && r<130.) {
            for(int i=0;i<2;++i) {
                vec2 delta=p-buildings[2*i].xz;
                vec2 gap=abs(delta)-buildings[2*i+1].xz;
                bool front=gap.y>gap.x;
                float along=front?delta.x:delta.y;
                float outwards=max(gap.x,gap.y);
                vec2 v=vec2(along-clamp(round(along/10.),-1.,1.)*10.,outwards-3.);
                if(outwards>0.) lit+=c*vec3(1.,.77,.48)*1.72*exp(-dot(v,v)*.032);
            }
        }
    }
    return practiceWorld?lit:mix(lit,vec3(.38,.398,.43),.27*smoothstep(70.,2200.,t)*day);
}

vec3 blastWall(vec3 hit,vec3 extent) {
    vec2 p=vec2(hit.x,hit.y+extent.y);
    float x=abs(p.x);
    float rib=abs(mod(p.x+10.,20.)-10.);
    float seam=abs(mod(p.y+3.,6.)-3.);
    vec3 c=mix(vec3(.19,.22,.24),vec3(.34,.36,.36),hash(floor(p/vec2(20.,6.))));
    if(seam<.17 || rib<1.) c*=.36;
    if(rib<.55) c=vec3(.13,.15,.17);
    if(p.y<6. || hit.y>extent.y-7.)
        c=fract((x+p.y)/12.)<.5?amber:vec3(.065,.074,.08);
    if(abs(x-26.)<2.) c=paint;
    if(abs(x-26.)<1. && fract(p.y/12.)<.42) c=amber;
    // Pad number painted between the two vertical approach stripes.
    vec2 q=vec2(x-10.,hit.y);
    if(abs(q.x)<8. && abs(q.y)<16.) {
        bool stroke=abs(q.y)>12. || abs(q.x)>4.;
        if(p.x>0.) stroke=abs(q.y)>12. || abs(q.y)<2. || (q.y>0.?q.x:-q.x)>4.;
        if(stroke) c=paint;
    }

    return c;
}

#include "depot.glsl"

vec3 markers(vec3 ro,vec3 d,inout float maxT,vec3 c,bool second) {
    ro.y-=viewZ.w;
    vec3 lightDir=second?atB(sun):sun;
    float day=smoothstep(-.006,.14,lightDir.y);
    vec3 inv=1./(d+vec3(1.e-9));
    for(int i=0;i<4;++i) {
        vec3 base=vec3((i<2?-1.:1.)*site.x,0.,(i%2==0?-1.:1.)*site.y);
        vec3 centre=base+vec3(0.,site.z*.5,0.);
        vec3 extent=vec3(.28,site.z*.5,.28);
        vec3 t1=(centre-ro-extent)*inv, t2=(centre-ro+extent)*inv;
        vec3 a=min(t1,t2), b=max(t1,t2);
        float t=max(max(a.x,a.y),a.z);
        if(t>0. && t<maxT && t<min(min(b.x,b.y),b.z)) {
            maxT=t;
            float h=ro.y+d.y*t;
            vec3 col=vec3(.105,.13,.16);
            if(h<1.65) col=fract(h*1.7)>.5?amber:col;
            if(h>2.2 && h<3.45) col=paint;
            c=col*(.25+.75*day)*(a.x>a.z?.63:.95);
            if(h>site.z-.44) c=lamp*1.5;
        }
        vec3 delta=base+vec3(0.,site.z-.22,0.)-ro;
        float f=length(normalize(delta)-d);
        if(dot(delta,d)<maxT+.65) c+=lamp*.62*exp(-f*length(delta)*1.9);
    }
    if(route.w>0.) {
        for(int i=0;i<(second?4:3);i++) {
            bool tower=i==2;
            vec3 centre=buildings[2*i].xyz;
            vec3 extent=buildings[2*i+1].xyz;
            vec3 a=(centre-ro)*inv-extent*abs(inv);
            vec3 b=(centre-ro)*inv+extent*abs(inv);
            float t=max(max(a.x,a.y),a.z);
            if(t<=0. || t>=maxT || t>min(min(b.x,b.y),b.z)) continue;
            maxT=t;
            vec3 hit=ro+t*d-centre;
            vec3 n=-sign(d)*step(vec3(t),a);
            float direct=day*(.41+.77*max(0.,dot(n,lightDir)));
            vec3 ambient=vec3(.085,.106,.14);
            if(i==3) {
                vec3 wall=t==a.z?blastWall(hit,extent):vec3(.21,.23,.24);
                float rib=abs(mod(hit.x+10.,20.)-10.);
                float top=extent.y-hit.y;
                // Flood the painted 02 and mark the top of the blast wall.
                float wash=exp(-dot(hit.xy,hit.xy)*.00073);
                c=wall*(ambient+direct+vec3(.5,.59,.68)*wash);
                if(top<2. && rib<2.) c=vec3(1.55,.10,.035);
                c+=vec3(.88,.035,.012)*exp(-.32*length(vec2(rib,top)));
                continue;
            }
            if(t==a.y) {
                c=vec3(.26,.30,.32)*(ambient+direct);
                if(tower) c+=vec3(1.5,.065,.018)*drive.w*exp(-length(abs(hit.xz)-extent.xz));
                continue;
            }
            float x=t==a.z?hit.x:hit.z;
            float y=hit.y;
            vec3 beyond=c;
            vec3 wall=mix(vec3(.34,.32,.29),vec3(.14,.16,.17),step(.9,fract(x*.4)));
            if(y<1. && fract((x+4.)/10.)<.8 && !tower) wall=vec3(.085,.097,.11)+.07*fract(y*2.);
            if(abs(y-2.)<.5) wall=amber;
            if(tower && y>7.36) {
                wall=vec3(.11,.17,.21);
                if(abs(y-7.62)<.088 || abs(y-10.86)<.073) wall=amber;
                if(abs(y-7.84)<.06 || abs(y-10.59)<.055) wall=vec3(.56,.58,.58);
            }
            c=wall*(ambient+direct);
            if(abs(y-3.41)<.78 || (tower && abs(y-9.2)<1.36))
                c=depotWindow(hit,d,n,t,tower,second,c,beyond,day);
            if(!tower) {
                float gap=x-10.*clamp(round(x/10.),-1.,1.);
                float down=1.31-y;
                if(down>0.) {
                    float width=.8+.53*down;
                    float wash=exp(-gap*gap/(width*width)-.21*down);
                    c+=vec3(1.,.79,.52)*wash*(.43+wall);
                }
                c+=vec3(1.,.76,.45)*exp(-1.8*length(vec2(max(0.,abs(gap)-.95),down)));
                if(abs(gap)<1.14 && abs(down)<.15) c=vec3(1.7,1.48,1.1);
            } else if(y>11.35 && abs(x)>3.38) c=vec3(.53,.02,.009)+vec3(1.1,.08,.015)*drive.w;
        }
        // A subpixel warning lamp must still be visible on final approach.
        vec3 tower=buildings[4].xyz;
        vec3 halfSize=buildings[5].xyz;
        vec3 top=tower+vec3(0,halfSize.y+.15,0);
        // Only test the four roof corners for rays close to the tower.
        vec3 offset=top-ro;
        if(length(cross(offset,d))<8.+length(offset)*.006) {
            for(int i=0;i<4;i++) {
                vec3 delta=offset+halfSize*vec3(i<2?-1.:1.,0.,i%2==0?-1.:1.);
                float along=dot(delta,d);
                if(along>0. && along<maxT+.55) {
                    float spot=length(delta-d*along)/max(.38,along*.0012);
                    c+=vec3(1.,.053,.018)*(.24+drive.w*3.6)*exp(-spot*.77);
                }
            }
        }
    }
    return c;
}

vec3 shipDirection(vec3 d) {
    vec3 q=worldToShip.xyz;
    return d+2.*cross(q,cross(q,d)+worldToShip.w*d);
}

// Illuminate the nearest visible surface in metres relative to the ship.
// In vacuum there is no visible cone between a lamp and the surface.
vec3 exteriorLights(vec3 p) {
    float dist2=dot(p,p);
    vec3 light=vec3(0.);
    if(drive.y>0. && p.y<-2.) {
        vec3 exhaustOffset=vec3(abs(p.x)-3.12,p.y+2.13,p.z);
        light+=drive.y*vec3(.34,.87,1.76)/(1.+dot(exhaustOffset,exhaustOffset)*.42);
    }
    if(systems.x>.5 && p.z<-1.6) {
        vec3 beam=p-vec3(sign(p.x)*2.1,-1.,-1.6);
        float axis=dot(normalize(beam),normalize(vec3(.08*sign(p.x),-.135,-1)));
        float spot=smoothstep(.93,.996,axis)+.36*smoothstep(.85,.976,axis);
        light+=vec3(.69,.77,.81)*spot/(1.+dist2/1740.);
    }
    if(systems.y>.5 && p.y<-.8) {
        // Four broad pools overlap under the load deck.
        vec3 q=vec3(abs(p.x)-3.,p.y+.8,abs(p.z)-2.);
        float pool=smoothstep(.06,.72,-normalize(q).y);
        light+=vec3(.85,.82,.69)*pool/(1.+dot(q,q)/175.);
    }
    vec3 side=p.x<0.?vec3(.82,.025,.01):vec3(.015,.71,.32);
    float edge=smoothstep(1.,4.,abs(p.x));
    vec3 nav=p.z>abs(p.x)?vec3(.84):side*edge;
    vec3 flash=signals.x*nav*.62+signals.y*vec3(1.,.42,.035)*edge;
    flash+=signals.z*vec3(.68,.025,.018)+signals.w*vec3(.65,.75,.9)*edge;
    return light+flash/(1.+dist2/58.);
}

bool blocksLight(vec3 p,vec3 d,vec3 centre,vec3 halfSize) {
    vec3 inv=1./(d+1.e-8);
    vec3 mid=(centre-p)*inv,span=halfSize*abs(inv);
    vec3 a=mid-span,b=mid+span;
    float start=max(a.x,max(a.y,a.z));
    return start>.002 && start<min(b.x,min(b.y,b.z));
}

#ifndef VIEW_CHASE
#include "cockpit.glsl"

// The panel bank is fixed to the hull. Coordinates are metres from the
// pilot's eye in the resting view, before the pilot turns their head.
bool flightDeck(vec3 v,inout Panel hit) {
    if(v.z>=0. || v.y>.04 || v.y<1.02*v.z) return false;
    vec3 eyeLocal=cabinEye.xyz;
    vec3 shell=vec3(.19,.23,.25), rubber=vec3(.057,.071,.078);
    housing(hit,eyeLocal,v,vec3(0,-.427,-.938),vec3(1.99,.48,.32),vec2(0),
            vec4(90,32,1100,255),shell);
    housing(hit,eyeLocal,v,vec3(0,-.186,-.91),vec3(2.02,.038,.37),vec2(0),vec4(0),rubber);
    // Left to right: engines, motion, attitude and braking.
    housing(hit,eyeLocal,v,vec3(-.60,-.352,-.789),vec3(.195,.284,.19),vec2(.21,.14),
            vec4(155,501,152,201),shell);
    housing(hit,eyeLocal,v,vec3(-.365,-.376,-.833),vec3(.28,.295,.16),vec2(.12,.14),
            vec4(312,496,197,206),shell);
    housing(hit,eyeLocal,v,vec3(0,-.385,-.865),vec3(.403,.322,.115),vec2(0,.14),
            vec4(515,490,250,211),shell);
    housing(hit,eyeLocal,v,vec3(.333,-.376,-.836),vec3(.233,.292,.165),vec2(-.12,.14),
            vec4(771,501,161,201),shell);
    // Hood placard, fuel gauge and phone cradle.
    housing(hit,eyeLocal,v,vec3(-.612,-.104,-.803),vec3(.326,.179,.143),vec2(.21,.05),
            vec4(111,376,239,124),shell);
    if(cabinEye.w>.5)
        housing(hit,eyeLocal,v,vec3(.34,-.148,-.86),vec3(.241,.113,.12),vec2(-.12,.04),
                vec4(771,425,161,75),rubber);
    if(v.x>-.28*v.z) {
        housing(hit,eyeLocal,v,vec3(.554,-.256,-.756),vec3(.207,.303,.22),vec2(-.30,.18),
                console.w>.5?vec4(0):vec4(950,474,164,246),rubber);
        if(console.w>.5)
            housing(hit,eyeLocal,v,vec3(.518,-.187,-.695),vec3(.187,.348,.055),vec2(-.30,.18),
                    vec4(955,417,154,291),rubber);
        for(int side=-1;side<=1;side+=2) {
            float k=float(side);
            housing(hit,eyeLocal,v,vec3(.512+.102*k,-.194,-.675+.031*k),
                    vec3(.022,.094,.092),vec2(-.30,.18),vec4(0),shell);
        }
    }
    // Glovebox and switch bezels.
    if(v.x>-.52*v.z) {
        housing(hit,eyeLocal,v,vec3(1.027,-.416,-.937),vec3(.348,.422,.27),vec2(0),vec4(0),shell);
        housing(hit,eyeLocal,v,vec3(1.027,-.461,-.932),vec3(.315,.298,.03),vec2(0),vec4(0),rubber);
        housing(hit,eyeLocal,v,vec3(1.027,-.461,-.928),vec3(.293,.274,.02),vec2(0),
                vec4(1124,402,150,136),shell);
    }
    vec3 size=vec3(gloveButton.w,firstButton.w,.025);
    if(v.x>0.) {
        housing(hit,eyeLocal,v,gloveButton.xyz,size,vec2(0),vec4(632,356,132,58),rubber);
    }
    if(v.x<.62*v.z) {
        housing(hit,eyeLocal,v,firstButton.xyz+vec3(0,-2.5*restUp.w,-.006),
                vec3(.148,.36,.035),vec2(0),vec4(0),rubber);
        for(int i=0;i<6;++i)
            housing(hit,eyeLocal,v,firstButton.xyz-vec3(0,float(i)*restUp.w,0),
                    size,vec2(0),vec4(3,150+i*48,84,40),rubber);
    }
    housing(hit,eyeLocal,v,vec3(-.235,-.058,-.90),vec3(.262,.074,.13),
            vec2(0),vec4(780,356,157,58),rubber);
    housing(hit,eyeLocal,v,selector.xyz-vec3(0,0,.011),vec3(.18,.082,.13),
            vec2(0),vec4(0),rubber);
    housing(hit,eyeLocal,v,selector.xyz,vec3(vec2(112,48)*stripCentre.w,.022),
            vec2(selector.w,0),vec4(3,440,112,48),shell);
    housing(hit,eyeLocal,v,stripCentre.xyz,vec3(stripArt.zw*stripCentre.w,.115),
            vec2(0),stripArt,rubber);
    if(hit.t>=1.e6) return false;
    vec3 face=panelColor(hit);
    // The atlas coordinates follow each face as the pilot looks around.
    // Warm dust gathers on paint and leaves the bright legends readable.
    if(hit.pixel.x>=0.) {
        vec2 p=hit.pixel;
        float smear=noise(p*.047)*.65+noise(p*.21)*.35;
        float speck=hash(floor(p*1.8));
        float dirt=smoothstep(.34,.81,smear)*(.09+.12*speck)+.12*step(.985,speck);
        if(p.y<287. && p.x>90.) dirt+=.13*smoothstep(85.,125.,abs(p.y-159.));
        else dirt*=.48;
        float surface=1.-smoothstep(.26,.65,max(face.r,max(face.g,face.b)));
        face=mix(face,vec3(.48,.374,.255),dirt*surface);
    }
    // The cases stand proud of the backplate. Shade the narrow gaps
    // behind their edges, even under diffuse cabin light.
    if(hit.pixel.y>=32. && hit.pixel.y<287. && hit.pixel.x>=90.) {
        vec2 p=(eyeLocal+v*hit.t).xy;
        float gap=plate(p-vec2(-.60,-.352),vec2(.096,.14),.015);
        gap=min(gap,plate(p-vec2(-.365,-.376),vec2(.139,.146),.015));
        gap=min(gap,plate(p-vec2(0,-.385),vec2(.2,.16),.015));
        gap=min(gap,plate(p-vec2(.333,-.376),vec2(.116,.145),.015));
        gap=min(gap,plate(p-vec2(.554,-.256),vec2(.101,.15),.015));
        face*=.48+.52*smoothstep(-.008,.042,gap);
    }
    hit.paint=face;
    hit.normal=toShip(hit.normal);
    return true;
}

#else
#include "freighter.glsl"
#include "exhaust.glsl"

vec3 shadeExterior(vec3 background,vec3 ray,float distance,vec3 l,vec3 p) {
    if(scene.t>=distance) {
        if(distance<160. && localUp.w>0.) {
            bool shade=blocksLight(p,l,vec3(0,3.,-5.3),vec3(2.9,2.58,5.3));
            for(int i=-1;i<=1;i+=2)
                shade=shade || blocksLight(p,l,vec3(i*4.46,3.18,-5.25),vec3(1.56,1.49,4.));
            if(shade) background*=.36;
        }
        return background;
    }
    vec3 c=scene.c,n=scene.n;
    if(max(c.r,max(c.g,c.b))>1.) return c;
    float key=max(0.,dot(n,l))*localUp.w;
    float reflected=pow(max(0.,dot(reflect(ray,n),l)),26.)*localUp.w;
    vec3 ambient=vec3(.15,.20,.27)+vec3(.20,.21,.22)*localUp.w;
    vec3 direct=vec3(1.,.89,.72);
    if(practiceWorld) {
        float altitude=dot(normalize(eye.xyz),sun);
        float fill=smoothstep(-.135,.24,altitude)*(1.-smoothstep(9000.,32000.,eye.w));
        ambient+=vec3(.19,.23,.28)*fill*(.77+.23*n.y);
        direct=mix(vec3(1.,.37,.18),vec3(1.,.94,.84),smoothstep(-.02,.26,altitude));
        key*=shipLight.x;
        reflected*=shipLight.x;
        ambient*=shipLight.y;
    }
    vec3 result=c*(ambient+direct*key)+reflected*vec3(.33,.29,.24);
    for(int i=0;i<4;i++) {
        vec3 delta=padLamps[i].xyz-(p-vec3(0,gear.z,-4.9));
        if(dot(padLamps[i].xyz,padLamps[i].xyz)>0.)
            result+=c*lamp*max(0.,dot(n,normalize(delta)))*32./(18.+dot(delta,delta));
    }
    vec2 nozzle=vec2(abs(p.x)-4.46,p.y-3.18);
    if(p.z<-.80 && p.z>-2.6)
        result+=vec3(.27,.56,.84)*max(0.,drive.x)*exp(-dot(nozzle,nozzle)*1.55);
    if(drive.x<0.) {
        vec3 vent=vec3(nozzle.x,abs(nozzle.y)-1.51,p.z+.46);
        result+=vec3(.24,.53,.95)*(-drive.x)*exp(-dot(vent,vent)*1.24);
    }
    float lift=drive.y*exp(-.72*abs(p.y-1.34)-.65*abs(abs(p.x)-3.2));
    result+=vec3(.12,.33,.58)*lift;
    return result;
}

vec3 chaseView(vec3 background,vec3 ray,float distance) {
    // Align the four landing feet with the contact points in the simulation.
    vec3 camera=chase.xyz+vec3(0,gear.z,-4.9);
    frame(camera,ray);
    scene=Hit(distance,background,vec3(0));
    pane=scene;
    paneExit=0.;
    ship(0.,drive.z,false,true,gear.w*(1.-systems.w),drive.x,signals,systems.x,vents[0].w);
    vec3 l=shipDirection(normalize(sun));
    vec3 p=camera+ray*scene.t;
    vec3 result=shadeExterior(background,ray,distance,l,p);
    vec3 glow=exhaust();
    if(pane.t>=scene.t) return result+glow;

    // Light the simplified interior separately. If the ray leaves through
    // a second pane, the scenery or engine beyond it remains visible.
    vec3 transmission=mix(vec3(.84,.92,.95),vec3(.084,.15,.18),systems.z);
    if(scene.t<=paneExit) {
        vec3 fill=vec3(.075,.10,.14)+cabinLight*vec3(.42,.39,.33);
        fill*=.8+.2*scene.n.y;
        result=scene.c*fill+result*(.27-.22*systems.z);
    } else result*=transmission;
    vec3 reflection=reflect(ray,pane.n);
    float horizon=dot(reflection,localUp.xyz);
    float fresnel=.11+.78*pow(clamp(1.+dot(ray,pane.n),0.,1.),3.);
    vec3 sheen=mix(vec3(.46,.55,.60),vec3(.055,.13,.21),smoothstep(-.4,.6,horizon));
    sheen+=vec3(.36,.54,.67)*exp(-abs(horizon)*20.);
    float height=camera.y+ray.y*pane.t;
    sheen+=vec3(.12,.29,.39)*smoothstep(2.6,4.2,height);
    sheen*=.17+.83*localUp.w;
    float glint=pow(max(0.,dot(reflection,l)),140.)*localUp.w;
    return mix((result+glow)*transmission,sheen,fresnel)+vec3(1.,.91,.72)*glint;
}

#endif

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

// Reconstruct the weather on each side of a skyline independently.
// A quadratic kernel keeps the weights continuous as the view moves.
void sampleAir(vec2 pixel,out vec4 land,out vec4 skyAir,out float coverage) {
    ivec2 centre=ivec2(pixel);
    vec2 f=fract(pixel)-.5;
    vec2 w[3]=vec2[](.5*(.5-f)*(.5-f),.75-f*f,.5*(.5+f)*(.5+f));
    land=skyAir=vec4(0);
    coverage=0.;
    for(int y=0;y<3;y++) for(int x=0;x<3;x++) {
        ivec2 index=clamp(centre+ivec2(x,y)-1,ivec2(0),ivec2(layer.zw)-1);
        vec4 a=texelFetch(atmosphere,index,0);
        float weight=w[x].x*w[y].y;
        float skyBit=step(.5,a.a);
        a.a=(round(a.a*255.)-skyBit*128.)/127.;
        float terrain=weight*(1.-skyBit);
        land+=a*terrain;
        skyAir+=a*(weight-terrain);
        coverage+=terrain;
    }
    coverage=clamp(coverage,0.,1.);
    land/=max(.00001,coverage);
    skyAir/=max(.00001,1.-coverage);
}

float surfaceDistance(vec3 d) {
    // Factoring |eye|^2-R^2 preserves centimetres at pad level.
    float b=dot(eye.xyz,d),k=eye.w*(2.*viewZ.w+eye.w);
    float disc=b*b-k;
    return b<0. && disc>=0. ? k/(-b+sqrt(max(0.,disc))) : 1.e15;
}

// Limit subpixel tracing to the narrow strip where the weather rays
// disagree. Shade the nearest hit once and mix the sky by coverage.
float traceSurface(vec3 direction,bool edge,out float coverage) {
    const vec2 offsets[4]=vec2[](
        vec2(-.375,-.125),vec2(.125,-.375),vec2(.375,.125),vec2(-.125,.375));
    int count=edge?4:1;
    float closest=1.e15;
    coverage=0.;
    for(int i=0;i<count;i++) {
        vec2 off=edge?offsets[i]*(.68/(360.*console.x)):vec2(0);
        vec3 r=normalize(direction+off.x*viewX.xyz+off.y*viewY.xyz);
        float t=terrainHit(r,surfaceDistance(r));
        if(t<1.e15) coverage+=1./float(count);
        closest=min(t,closest);
    }
    return closest;
}

void main() {
    shipLight=practiceWorld?texelFetch(atmosphere,ivec2(0,int(layer.w)),0).rg:vec2(1);
    vec2 uv=(2.*gl_FragCoord.xy-vec2(viewX.w,viewY.w))/viewY.w;
    uv*=viewY.w/(720.*console.x);
#ifdef VIEW_CHASE
    vec3 offset=chase.xyz;
#else
    vec3 offset=toShip(cabinEye.xyz);
    vec3 ray=normalize(vec3(uv.x,-uv.y,-fittings.w/360.));
    vec3 v=toCabin(ray);
    // Skip the glass, cabin and exterior for rays stopped by an instrument.
    Panel hit=noPanel();
    if(sideStick(v,hit) || flightDeck(v,hit)) {
        color=vec4(shadeCabin(hit,toShip(v)),1.);
        return;
    }
#endif
    vec3 direction=viewZ.xyz+.68*(uv.x*viewX.xyz-uv.y*viewY.xyz);
    vec3 d=normalize(direction);
    float t=surfaceDistance(d);
    vec3 c=vec3(0);
    float landLight=t<1.e15?1.:0.,skyLight=1.-landLight;
    if(practiceWorld) {
        vec2 pixel=gl_FragCoord.xy/vec2(viewX.w,viewY.w)*layer.zw;
        vec4 land,skyAir;
        float fraction;
        sampleAir(pixel,land,skyAir,fraction);
        // Even a fully obscured hill can block the ship or its lights.
        bool close=eye.w<4200. && length(eye.xyz-vec3(0,viewZ.w,0))>3500.;
        bool mixed=fraction>.08 && fraction<.92;
        bool edge=mixed && max(land.a,skyAir.a)>.01;
        float coverage=fraction;
        if(edge || (fraction>.08 && land.a>0.) || close)
            t=traceSurface(direction,edge,coverage);
        if(!edge) coverage=mixed?fraction:step(.5,fraction);
        c=mix(skyAir.rgb,land.rgb,coverage);
        landLight=land.a*coverage;
        skyLight=skyAir.a*(1.-coverage);
    }
    if(landLight>0. && t<1.e15) c+=landLight*ground(d,t);
    if(skyLight>0.) c+=skyLight*sky(d);
    if(eye.w<5000. && eye.y>0. && length(eye.xz)<5000.) {
        bool nearB=route.w>0. && eye.z<-.5*route.w;
        // Draw the farther depot first so the view through a window
        // includes it. Keep one copy of the room code in the shader.
        for(int i=practiceWorld?1:0;i<2;i++) {
            bool second=i==0?!nearB:nearB;
            c=markers(second?atB(eye.xyz):eye.xyz,second?atB(d):d,t,c,second);
        }
    }
    vec3 localRay=shipDirection(d);
    if(t<500. && (systems.x+systems.y+drive.y+dot(signals,vec4(1.)))>0.) {
        vec3 p=localRay*t+offset;
        c+=exteriorLights(p)*(.3+min(c,vec3(.7)))*(1.-smoothstep(360.,500.,t));
    }
    c*=max(.4,1.-.08*dot(uv,uv));
#ifdef VIEW_CHASE
    c=chaseView(c,localRay,t);
#endif
    if(weather.z>0.) c=fallingRain(c,d);
#ifndef VIEW_CHASE
    c=cockpit(c,v);
#endif
    color=vec4(c,1.);
}
