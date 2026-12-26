// The gear, pressure sensors and walls use the same pad-local frame.
// The bridge is open to the warehouse. The pressure shutter and its tracks
// ride on the outer collar, just behind the ship's buttons and buffer shoes.
const int bridgeSections=6;
// The warehouse and forklift share a straight lane once the seal closes.
float bridgeSpan() { return mix(.60,portSize.z,terminal.w); }
float shutterCentre(float wall) { return wall-bridgeSpan()+.46; }
float shutterDrop() { return portSize.y*(1.-bridge.z); }
const float shutterHalfDepth=.07;

// Both faces use the same panels. Measure from the moving bottom rail.
vec3 shutterPaint(vec2 point) {
    vec2 halfSize=vec2(portSize.x,portSize.y*.5);
    vec2 uv=point-vec2(0,portSize.y-shutterDrop()+halfSize.y);
    vec3 ink=vec3(.041,.065,.091);
    if(abs(uv.y)>halfSize.y-.57 || abs(uv.x)>halfSize.x-.48)
        return mix(ink,vec3(1.,.61,.07),step(.5,fract(.48*(uv.x+uv.y))));
    vec2 seam=abs(fract(uv/vec2(4.,.59))-.5);
    vec3 c=vec3(.59,.63,.61)*(.61+.34*smoothstep(.0,.085,min(seam.x,seam.y)));
    if(abs(uv.x)<.095 || abs(abs(uv.x)-2.5)<.1) c=ink;
    if(abs(abs(uv.x)-1.4)<.86 && abs(uv.y)<.43)
        c=abs(uv.y)<.27?vec3(.98,.17,.045):ink;
    return c;
}

void structure(vec3 o,vec3 reciprocal,vec3 centre,vec3 extent,vec3 paint,int material,
               inout float best,inout vec3 colour) {
    vec3 m=(centre-o)*reciprocal,r=extent*abs(reciprocal),a=m-r,b=m+r;
    float t=max(a.x,max(a.y,a.z));
    if(t<.001 || t>=best || t>min(b.x,min(b.y,b.z))) return;
    best=t;
    vec3 p=o+t/reciprocal;
    vec3 n=-sign(reciprocal)*step(vec3(t),a);
    float u=t==a.x?p.z:p.x;
    vec3 ink=vec3(.041,.065,.091),yellow=vec3(1.,.61,.07);
    vec3 c=paint;
    if(material==1) {
        // Opaque corrugated cladding with bolted horizontal lap seams.
        float rib=abs(fract(u*2.)-.5);
        c*=.74+.22*smoothstep(.02,.13,rib);
        float seam=fract(p.y/2.94);
        if(seam<.025) c*=.46;
        if(seam>.975) c*=1.18;
        if(p.y<1.5) c=ink*1.9;
        if(abs(p.y-1.5)<.10 || abs(p.y-6.7)<.09) c=yellow;
        c*=.61+.39*smoothstep(0.,.74,min(p.y,12.-p.y));
    }
    // Hab 03 shares the warehouse shell aft of the cargo racks.
    if(material==1 && p.z>99.5 && abs(n.y)<.5) {
        vec2 cell=vec2(u/4.,p.y/3.);
        vec2 q=fract(cell);
        c=mix(c,vec3(.19,.32,.45),.44);
        if(q.x<.06 || q.y<.08) c*=.41;
        if(q.x>.13 && q.x<.87 && q.y>.32 && q.y<.82) {
            colour=ink;
            if(abs(q.x-.5)>.019 && q.y>.35 && q.y<.78 && hash(floor(cell))>.37) {
                float lamp=hash(floor(cell)+8.);
                colour=mix(vec3(.63,.81,1.),vec3(1.28,.88,.44),lamp);
                if(q.y>.56+.26*lamp || fract(q.x*8.)<.08) colour*=.42;
            }
            return;
        }
    }
    if(material==2) c=shutterPaint(p.xy);
    if(material==3) {
        float x=abs(p.x);
        c*=.88+.12*step(.018,min(fract(x*.5),fract(p.z*.25)));
        if(x<.105 || abs(x-7.3)<.12) c=yellow;
        if(abs(x-6.9)<.064 || (abs(x-4.34)<.083 && fract(p.z*.33)<.54)) c=vec3(.88,.88,.77);
        if(abs(fract(p.z/5.)-.5)<.079 && abs(x-7.65)<.076) c=vec3(.16,.81,1.8);
        if(x<3. && abs(mod(p.z,7.)-2.-x*.56)<.24) c=yellow;
        if(abs(p.z-terminalX.w+portSize.w)<.15 && x>3.6)
            c=mix(ink,yellow,step(.5,fract(p.x*1.7)));
        if(x>2. && x<6. && abs(p.z-terminalX.w)<.16) c=yellow;
        if(p.z>terminalX.w-16. && x>3.6 && x<4.9 && fract(p.z)<.075) c=vec3(.88);
        c*=.55+.45*smoothstep(0.,5.,terminalZ.w-p.z);
    }
    if(material==5 && abs(n.z)>.5) {
        vec2 uv=vec2(n.z,-1.)*(p.xy-centre.xy)/extent.xy;
        colour=textureLod(faces,(vec2(1122,1034)+uv*vec2(152,42))/sheetSize,0.).rgb;
        return;
    }
    if(material==6) {
        // Rubber bellows compress into the collar as the deck retracts.
        float pitch=2.*extent.z/float(bridgeSections);
        float rib=abs(fract((p.z-centre.z+extent.z)/pitch+.5)-.5);
        c*=.42+.58*smoothstep(.02,.42,rib);
        if(rib*pitch<.045) c=vec3(.52,.58,.61);
        if(abs(p.y-1.26)<.08) c=yellow;
    }
    if(material==4) {
        colour=paint;
        return;
    }
    vec3 localSun=vec3(dot(sun,terminalX.xyz),sun.y,dot(sun,terminalZ.xyz));
    float sunlit=max(0.,dot(localSun,n))*localUp.w;
    colour=c*(vec3(.25,.29,.36)+vec3(.81,.77,.64)*sunlit);
    if(material==3) {
        vec3 left=toFixture(p,-1.),right=toFixture(p,1.);
        colour+=c*laneBlue*(laneBeam(left)+laneBeam(right))*.92;
    }
    // Paired floodlights illuminate the bellows, rails and reversing marks.
    if(p.z>terminalZ.w-18. && p.y<8.) {
        float lampX=4.37+5.53*clamp(round((abs(p.x)-4.37)/5.53),0.,2.);
        vec3 light=vec3(sign(p.x)*lampX,8.02,terminalZ.w-.96)-p;
        float spot=max(0.,dot(normalize(light),vec3(0,.84,.54)));
        colour+=c*vec3(.79,.91,1.)*(.24+max(0.,dot(n,normalize(light))))*
                pow(spot,5.)*1.52/(1.+.019*dot(light,light));
    }
    if(max(c.r,max(c.g,c.b))>1.) colour=c;
}

void freightDepotLocal(vec3 o,vec3 r,inout float distance,inout vec3 c) {
    if(length(o)>800.) return;
    vec3 v=1./(r+1.e-8);
    float endWall=collarTarget.w;
    vec3 mid=(vec3(0,5,(endWall+11.)*.5)-o)*v,span=abs(v)*vec3(16.5,10.,(endWall-9.)*.5);
    vec3 near=mid-span,far=mid+span;
    if(max(0.,max(near.x,max(near.y,near.z)))>min(distance,min(far.x,min(far.y,far.z)))) return;
    float stop=terminalX.w,wall=terminalZ.w,w=portSize.x,h=portSize.y;
    vec3 shell=vec3(.59,.63,.61),rail=vec3(.97,.47,.035),steelGrey=vec3(.22,.27,.30);
    vec3 rubber=vec3(.065,.083,.099),lamp=vec3(1.7,1.88,2.);
    structure(o,v,vec3(0,.003,42.),vec3(paving.y,.025,31.),steelGrey,3,distance,c);
    float depth=(endWall-wall)*.5;
    // The fixed contact shoes project below the retractable floor.
    float lengthZ=.5*(bridgeSpan()+terminal.w*collarTarget.x);
    float face=wall-2.*lengthZ;
    float collar=face+.17;
    float z=wall-lengthZ;
    float gate=face+.46,leaf=.5*shutterDrop();
    vec3 signalColor=bridge.z==1.?vec3(.08,1.5,.62):
        terminal.w>0.?vec3(1.8,.69,.035)*(.42+.58*step(.5,fract(weather.x*2.))):
        bridge.w>.5?vec3(.22,1.37,1.56):vec3(1.44,.14,.04);
    // Trace the bellows in a frame that shears from the wall towards
    // the sill. The collar follows the ship's yaw, the buffers stay put.
    float shift=terminal.w*collarTarget.y;
    float slope=shift/(2.*lengthZ);
    float skew=tan(terminal.w*collarTarget.z);
    vec3 bo=o,bv=r;
    bo.z-=(o.x-shift)*skew;
    bv.z-=r.x*skew;
    bo.x+=(bo.z-wall)*slope;
    bv.x+=bv.z*slope;
    bv=1./(bv+1.e-8);
    bool berth=max(o.z,o.z+r.z*distance)>=min(stop,face)-1.;
    if(berth) {
        structure(o,v,vec3(0,12.,wall+depth),vec3(16.,.27,depth),steelGrey,0,distance,c);
        structure(o,v,vec3(0,6.,endWall),vec3(16.,6.,.24),shell,1,distance,c);
        if(endWall>100. && max(o.y,o.y+r.y*distance)>12.) {
            for(int i=0;i<5;i++) {
                float panel=105.+12.*i;
                structure(o,v,vec3(0,12.36,panel),vec3(15.9,.21,.32),shell,0,distance,c);
                for(int j=-1;j<=1;j+=2) {
                    structure(o,v,vec3(9.*j,12.7,panel),vec3(3.,.48,4.),steelGrey,0,distance,c);
                    structure(o,v,vec3(9.*j,13.2,panel),vec3(2.7,.06,3.76),rubber,0,distance,c);
                    structure(o,v,vec3(14.*j,12.58,panel),vec3(.15,.14,.15),laneBlue,4,distance,c);
                }
            }
        }
        structure(o,v,vec3(0,6.+h*.5,wall+.2),vec3(w,6.-h*.5,.2),shell,1,distance,c);
        structure(o,v,vec3(0,h+2.04,wall-.29),vec3(3.52,1.08,.36),rubber,0,distance,c);
        structure(o,v,vec3(0,h+2.04,wall-.67),vec3(3.31,.91,.03),rubber,5,distance,c);
        structure(o,v,vec3(0,h+3.25,wall-.44),vec3(3.83,.10,.69),rail,0,distance,c);
        if(leaf>0.) structure(bo,bv,vec3(0,h-leaf,gate),vec3(w,leaf,shutterHalfDepth),shell,2,distance,c);
        // The roll housing, bottom seal and side guides travel together.
        structure(bo,bv,vec3(0,h+.46,gate),vec3(w+.16,.31,.32),steelGrey,0,distance,c);
        structure(bo,bv,vec3(0,h+.47,gate-.32),vec3(w-.2,.067,.015),rail,0,distance,c);
        structure(bo,bv,vec3(0,.073,gate),vec3(w,.018,.104),rubber,0,distance,c);
        // A header strip above the seal stays visible to a reversing driver.
        // The centre gauge measures gap pressure. Two white flags follow the jaws.
        structure(bo,bv,vec3(0,h+.46,gate-.36),vec3(1.28,.25,.05),rubber,0,distance,c);
        if(bridge.y>0.) structure(bo,bv,vec3(0,h+.36,gate-.42),vec3(.65*bridge.y,.047,.02),lamp,4,distance,c);
        for(int k=-1;k<=1;k+=2) {
            float side=float(k);
            structure(bo,bv,vec3(side*(1.12-.35*bridge.x),h+.46,gate-.43),vec3(.07,.19,.03),shell*1.5,0,distance,c);
            if(bridge.w>.5)
                structure(bo,bv,vec3(side*.23,h+.56,gate-.42),vec3(.12,.06,.02),signalColor,4,distance,c);
        }
        if(bridge.z==1.) structure(bo,bv,vec3(0,h+.56,gate-.42),vec3(.57,.06,.02),lamp,4,distance,c);
        structure(bo,bv,vec3(0,h+.10,z),vec3(w+.18,.10,lengthZ),steelGrey,6,distance,c);
        structure(bo,bv,vec3(0,.04,z),vec3(w,.04,lengthZ),steelGrey,0,distance,c);
        structure(bo,bv,vec3(0,h+.13,collar),vec3(w+.26,.13,.12),rail,0,distance,c);
        structure(bo,bv,vec3(0,h+.08,face+.05),vec3(w+.15,.08,.045),rubber,0,distance,c);
    }
    for(int k=-1;k<=1;k+=2) {
        float side=float(k);
        if(berth) {
            structure(o,v,vec3(side*15.79,6.,wall+depth),vec3(.21,6.,depth),shell,1,distance,c);
            structure(o,v,vec3(side*(8.+w*.5),6.,wall+.19),vec3(8.-w*.5,6.,.19),shell,1,distance,c);
        }
        structure(o,v,vec3(side*7.98,.25,38.),vec3(.084,.26,27.),rail,0,distance,c);
        for(int i=-1;i<=1;++i) {
            vec3 head=fixture(side,float(i));
            float x=side*paving.y,arm=.5*(paving.y-taxiLamp.x);
            vec3 centre=vec3(x-side*arm,head.y*.5,head.z);
            vec3 m=(centre-o)*v,e=abs(v)*vec3(arm+.84,head.y*.5+.58,.51);
            vec3 a=m-e,b=m+e;
            if(max(0.,max(a.x,max(a.y,a.z)))>min(distance,min(b.x,min(b.y,b.z)))) continue;
            structure(o,v,vec3(x,head.y*.5,head.z),vec3(.13,head.y*.5+.35,.16),steelGrey,0,distance,c);
            structure(o,v,vec3(x,.61,head.z),vec3(.28,.64,.32),rail,0,distance,c);
            structure(o,v,vec3(x,1.,head.z),vec3(.29,.095,.33),rubber,0,distance,c);
            structure(o,v,vec3(centre.x,head.y+.25,head.z),vec3(arm+.13,.10,.12),shell,0,distance,c);
            structure(o,v,head+vec3(0,.16,0),vec3(.81,.14,.39),rubber,0,distance,c);
            structure(o,v,head,vec3(.72,.084,.35),laneBlue*2.6,4,distance,c);
            structure(o,v,head,vec3(.043,.09,.36),steelGrey,0,distance,c);
            vec3 light=head-o;
            float along=dot(light,r);
            if(along>0. && along<distance+.85)
                c+=laneBlue*.68*exp(-2.5*length(light-r*along));
        }
        if(!berth) continue;
        // A pair of supply and return lines lead to a valve cabinet on each side.
        structure(o,v,vec3(side*8.1,3.28,wall-.26),vec3(.67,.92,.29),steelGrey,0,distance,c);
        structure(o,v,vec3(side*8.1,3.28,wall-.56),vec3(.56,.80,.032),shell,0,distance,c);
        structure(o,v,vec3(side*8.48,3.28,wall-.61),vec3(.04,.18,.04),rubber,0,distance,c);
        for(int j=0;j<2;j++) {
            float y=3.14+.35*j;
            structure(o,v,vec3(side*5.64,y,wall-.22),vec3(1.92,.106,.11),j==0?rail:steelGrey,0,distance,c);
            structure(o,v,vec3(side*(7.9+.35*j),1.2,wall-.24),vec3(.106,1.2,.11),steelGrey,0,distance,c);
        }
        for(int j=0;j<3;j++) {
            float x=side*(4.37+5.53*j);
            structure(o,v,vec3(x,6.,wall-.16),vec3(.27,6.,.35),steelGrey,0,distance,c);
            structure(o,v,vec3(x,1.22,wall-.39),vec3(.32,1.22,.27),rail,0,distance,c);
            structure(o,v,vec3(x,8.11,wall-.47),vec3(1.11,.21,.51),rubber,0,distance,c);
            structure(o,v,vec3(x,8.02,wall-.96),vec3(.94,.095,.04),lamp,4,distance,c);
        }
        structure(o,v,vec3(side*(w-.52),.04,stop+portSize.z*.5),vec3(.24,.04,portSize.z*.5),steelGrey,0,distance,c);
        structure(o,v,vec3(side*(w-.52),.29,stop+.19),vec3(.31,.27,.19),rubber,0,distance,c);
        structure(o,v,vec3(side*(w-.52),.33,stop),vec3(.17,.06,.02),rail,0,distance,c);
        structure(bo,bv,vec3(side*(w+.10),h*.5,z),vec3(.1,h*.5,lengthZ),steelGrey,6,distance,c);
        structure(bo,bv,vec3(side*(w+.13),h*.5,collar),vec3(.13,h*.5,.12),rail,0,distance,c);
        structure(bo,bv,vec3(side*(w+.08),h*.5,face+.05),vec3(.08,h*.5,.045),rubber,0,distance,c);
        structure(o,v,vec3(side*(w+.39),h*.5,wall-.27),vec3(.13,h*.5,.32),steelGrey,0,distance,c);
        structure(o,v,vec3(side*(w+.39),h*.5,wall-.60),vec3(.079,h*.42,.024),signalColor,4,distance,c);
        structure(bo,bv,vec3(side*(w+.248),h+.18,collar),vec3(.12,.057,.14),signalColor,4,distance,c);
        structure(bo,bv,vec3(side*(w+.12),h*.5,gate),vec3(.12,h*.5,.102),steelGrey,0,distance,c);
        // The gauge on each moving guide measures the gap at the seal.
        if(bridge.y>0.) structure(bo,bv,vec3(side*(w+.25),1.42+.76*bridge.y,gate),
            vec3(.018,.76*bridge.y,.048),vec3(.31,1.3,1.62),4,distance,c);
        for(int j=0;j<2;j++) {
            float y=.83+2.86*j;
            structure(bo,bv,vec3(side*(w+.27),y,z),vec3(.095,.1,lengthZ),shell,0,distance,c);
            structure(bo,bv,vec3(side*(w+.28),y,collar),vec3(.12,.19,.23),rubber,0,distance,c);
            structure(bo,bv,vec3(side*(w+.33-.22*bridge.x),y,collar-.22),vec3(.18,.125,.068),rail,0,distance,c);
        }
    }
}

void freightDepot(vec3 d,inout float distance,inout vec3 c) {
    vec3 r=vec3(dot(d,terminalX.xyz),dot(d,cross(terminalZ.xyz,terminalX.xyz)),dot(d,terminalZ.xyz));
    freightDepotLocal(terminal.xyz,r,distance,c);
}
