// The walking and seated cameras share one view of the sky, ground and depots.
// Distances and directions here are planet-relative. Ship lights use local metres.
#include "terminal.glsl"
#include "moon.glsl"

#include "globes.glsl"

// Approximate the visible fraction of the solar disc for glare. The globe
// itself clips the disc per ray. Keep direct lighting on the ship separate.
float sunExposure(vec4 sphere,vec3 axis) {
    float along=dot(sphere.xyz,axis);
    if(along<=0.) return 1.;
    float clearance=length(sphere.xyz-along*axis)-sphere.w;
    return smoothstep(-.014*along,.014*along,clearance);
}

vec3 sky(vec3 d,bool cruise) {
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
        float radius2=dot(off,off);
        float star=exp(-radius2*(i==0 ? 112. : 42.));
        float brightness=smoothstep(.95-.04*band,1.,n);
        // Spread a little of the brightest stars' light beyond their cores.
        // Reuse the same cell and fade before reaching its boundary.
        if(i==0) {
            float halo=max(0.,1.-25.*radius2);
            star=1.55*star+.19*halo*halo*brightness;
        } else star*=.68;
        c+=vec3(.85,.92,1.)*star*brightness;
    }
    if(!cruise && practiceWorld) return globe(c,d,lunarSphere,false);
    vec3 axis=normalize(sun);
    float r=length(d-axis);
    float exposure=sunExposure(homeSphere,axis)*sunExposure(lunarSphere,axis);
    float tint=console.y>.5?1.:1.-smoothstep(0.,.86,systems.z);
    if(exposure>0.) c+=vec3(1.,.94,.78)*(1.-smoothstep(.012,.014,r))*tint;
    if(cruise) {
        bool homeFirst=length(homeSphere.xyz)>length(lunarSphere.xyz);
        if(homeFirst) c=globe(c,d,homeSphere,true);
        c=globe(c,d,lunarSphere,false);
        if(!homeFirst) c=globe(c,d,homeSphere,true);
    } else c=globe(c,d,homeSphere,true);
    if(exposure==0.) return c;
#ifdef VIEW_WAREHOUSE
    float streak=abs(dot(shipDirection(d-axis),viewY.xyz));
#else
    float streak=abs(dot(d-axis,viewY.xyz));
#endif
    float glare=.009/(r+.01)+.55*exp(-r*23.)+.28*exp(-streak*570.-r*5.);
    return c+vec3(1.,.72,.42)*glare*exposure*tint;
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

// Fade each octave towards its mean as its features get smaller
// than a pixel. Distant rays can skip the noise lookup entirely.
float filteredNoise(vec2 p,float frequency,float footprint) {
    float span=footprint*frequency;
    if(span>=1.) return .5;
    return mix(noise(p*frequency),.5,smoothstep(.35,1.,span));
}

float fineGrain(vec2 p,float footprint) {
    return filteredNoise(p,4.,footprint)*.27+filteredNoise(p,.93,footprint)*.33
          +filteredNoise(p,.16,footprint)*.4;
}

vec3 ground(vec3 d,float t) {
    vec3 hit=eye.xyz+d*t;
    bool second = route.w>0. && hit.z < -.5*route.w;
    vec3 local=second?atB(hit):hit;
    vec2 p=local.xz;
    vec2 aa=max(vec2(.0001),fwidth(p)*.65);
    float r=length(p);
    float footprint=t*.68/(360.*console.x);
    float grain=mix(hash(floor(p*140.)),.5,smoothstep(.01,.10,footprint));
    vec3 c;
#ifndef VIEW_WAREHOUSE
    float field=practiceWorld?fineGrain(p,footprint):0.;
#endif
    if(local.y>0. && r<site.w) c=deck(p,aa,grain,second);
    // The marked landing area sits inside a wider ring of sealed slabs.
    // Dust collectors run around the outside edge, clear of the gear.
    else if(!practiceWorld && local.y>0. && r<paving.x) {
        float w=length(aa)*.65;
        float joint=grid(p+1.,4.,.022,aa);
        float panel=hash(floor((p+1.)/4.));
        c=vec3(.28,.29,.295)*(.86+.19*panel+.14*grain);
        c*=1.-.43*joint;
        float rim=paving.x-r;
        if(rim<1.6) {
            float rib=abs(fract(atan(p.y,p.x)*96./6.2831853)-.5);
            c*=.31+.65*smoothstep(.385,.47,rib);
            c+=vec3(.18)*stripe(fract(rim*5.)-.5,.15,w*5.);
        }
        c=mix(c,amber,.76*stripe(rim-1.93,.11,w));
    }
#ifndef VIEW_WAREHOUSE
    else if(practiceWorld) {
        float rock=filteredNoise(p,.033,footprint)*.4+filteredNoise(p,.01,footprint)*.35
                  +filteredNoise(p,.002,footprint)*.25;
        c=landscape(hit,d,field,rock,grain,t);
    }
#endif
    // Use a continuous dust pattern across the boundary between the two depots.
    else {
        vec2 q=hit.xz+.43*(hit.y-viewZ.w);
        float dust=filteredNoise(q,.005,footprint)*.42+filteredNoise(q,.054,footprint)*.31
                  +filteredNoise(q,.6,footprint)*.27;
        float grit=filteredNoise(q,6.,footprint);
        c=mix(vec3(.238,.226,.224),vec3(.66,.641,.61),dust);
        c+=.12*(grit-.5)+.092*(grain-.5);
        // Compacted fines on the apron, rough spoil at the cut edge.
        if(local.y>0. && r<140.) {
            float fine=fineGrain(p,footprint);
            float edge=r+3.*(fine-.5);
            c=mix(c,vec3(.329,.335,.346)+.061*(grit-.5)+.12*(fine-.5),1.-smoothstep(97.,111.,edge));
        }
    }
    if(local.y>0. && r>=site.w && abs(p.x)<5. && abs(p.y)<(practiceWorld?450.:100.)) {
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
    if(!practiceWorld && (local.y<0. || r>84.)) {
        float blend=local.y<0.?1.:smoothstep(84.,110.,r);
        lit=mix(lit,moonLight(hit,t,c,day,shade),blend);
    }
#ifndef VIEW_WAREHOUSE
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
                lit+=pad.z*vec3(.12,.16,.21)*daylight*pow(1.-abs(dot(d,normalize(hit))),3.)*(.65+field);
            }
        }
    }
#endif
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
        if(route.w>0. && q.x<14. && r>site.w && q.y<100.) {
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
    return lit;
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
    // Enclose the sheds, masts and control tower. Allow for the warning
    // lights growing with distance and the long blast wall at North Ridge.
    if(!practiceWorld) {
        vec3 extent=vec3(96,40,65)+.006*length(ro);
        if(second) extent=max(extent,abs(buildings[6].xyz-vec3(0,10,-30))+buildings[7].xyz+1.);
        vec3 invRay=1./(d+1.e-8);
        vec3 mid=(vec3(0,10,-30)-ro)*invRay,span=extent*abs(invRay);
        vec3 a=mid-span,b=mid+span;
        if(max(0.,max(a.x,max(a.y,a.z)))>min(maxT,min(b.x,min(b.y,b.z)))) return c;
    }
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
            // Sink the foot of the foundation into the curved graded terrace.
            centre.y-=.2;
            extent.y+=.2;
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

float surfaceDistance(vec3 d) {
    // Factoring |eye|^2-R^2 preserves centimetres at pad level.
    float b=dot(eye.xyz,d),k=eye.w*(2.*viewZ.w+eye.w);
    float disc=b*b-k;
    return b<0. && disc>=0. ? k/(-b+sqrt(max(0.,disc))) : 1.e15;
}

vec3 exterior(vec3 d,vec3 offset,inout float t,vec3 c,float landLight,float skyLight) {
    if(!practiceWorld) {
        t=moonHit(d,t);
        landLight=t<1.e15?1.:0.;
        skyLight=1.-landLight;
    }
    if(landLight>0. && t<1.e15) c+=landLight*ground(d,t);
    if(skyLight>0.) c+=skyLight*sky(d,false);
    if(eye.w<5000. && eye.y>0. && length(eye.xz)<5000.) {
        bool nearB=route.w>0. && eye.z<-.5*route.w;
        // Draw the farther depot first so the view through a window
        // includes it. Keep one copy of the room code in the shader.
        for(int i=practiceWorld?1:0;i<2;i++) {
            bool second=i==0?!nearB:nearB;
            c=markers(second?atB(eye.xyz):eye.xyz,second?atB(d):d,t,c,second);
        }
    }
    if(!practiceWorld) freightDepot(d,t,c);
    vec3 localRay=shipDirection(d);
    if(t<500. && (systems.x+systems.y+drive.y+dot(signals,vec4(1.)))>0.) {
        vec3 p=localRay*t+offset;
        c+=exteriorLights(p)*(.3+min(c,vec3(.7)))*(1.-smoothstep(360.,500.,t));
    }
    return c;
}
