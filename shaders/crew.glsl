// Matching two-row stations inside and outside. Only the printed legends use the atlas.
// The cap faces are the same discs the player picks in prepare.
void serviceBox(vec3 top,vec4 depths) {
    float dx=boarding.z,rad=boarding.w;
    float span=service.w*.5;
    if(!inRay(top-vec3(0,span,.08),vec3(.21,span+.19,.13))) return;
    box(top-vec3(0,span,.124),vec3(.17,span+.14,.065),dark,0);
    box(top+vec3(0,.158,-.054),vec3(.177,.016,.091),steel,0);
    box(top+vec3(0,.141,-.003),vec3(.115,.006,.023),light,0);
    box(top-vec3(0,.385,.113),vec3(.034,.086,.026),dark,0);
    for(int i=1;i<3;i++) {
        vec3 p=top-vec3(0,service.w*(i-1),0);
        box(p-vec3(0,-.018,.066),vec3(.157,.103,.028),gold,6);
        float before=scene.t;
        box(p+vec3(0,.087,-.035),vec3(.109,.029,.005),dark,0);
        if(scene.t<before && scene.n.z>.99) {
            vec2 uv=(ro+dir*scene.t-p-vec3(0,.087,0)).xy/vec2(.218,-.058)+.5;
            vec2 px=vec2(980,720+90*i)+uv*vec2(180,30);
            scene.c=textureLod(faces,px/sheetSize,0.).rgb;
        }
        for(int j=0;j<2;++j) {
            float signX=j==0?-1.:1.;
            vec3 cap=p+vec3(signX*dx,0,0);
            tube(cap-vec3(0,0,.014),rad+.013,0.,.027,dark);
            float travel=depths[2*(i-1)+j];
            cap.z-=travel;
            before=scene.t;
            tube(cap,rad,0.,.025,j==0?white:dark);
            if(scene.t<before && scene.n.z>.1) {
                // Flat engraved cap, rounded only at the rubber lip.
                vec2 face=(ro+dir*scene.t-cap).xy;
                if(length(face)<rad-.005) {
                    scene.n=vec3(0,0,1);
                    scene.c=j==0?white:dark;
                }
                vec2 uv=face/vec2(.112,-.061)+.5;
                vec2 px=vec2(980+j*90,720+90*i+40)+clamp(uv,0.,1.)*vec2(90,34);
                float ink=textureLod(faces,px/sheetSize,0.).r;
                scene.c=mix(scene.c,j==0?dark:white,smoothstep(.05,.71,ink));
                // As the face sinks, the fixed rubber surround shades its upper edge.
                scene.c*=1.-.48*smoothstep(rad-.005,rad+.004,length(face+vec2(0,travel*1.6)));
            }
            for(int k=-1;k<=1;k+=2)
                tube(p+vec3(signX*.135,.017+.081*k,-.033),.008,0.,.01,steel);
        }
    }
}

// The lever turns in the plane of its own leaf. The grip rises out of
// the pocket during travel and seats under the rim at either detent.
void lockHandle(vec3 pivot,mat3 face,float angle,float depth,bool stair) {
    if(!inRay(pivot,vec3(.31))) return;
    vec3 origin=ro,ray=dir;
    frame((origin-pivot)*face,ray*face);
    float start=scene.t;
    vec3 centre=vec3(.09,-.09,0);
    box(centre,vec3(.188,.188,.019),steel,0);
    float plate=scene.t;
    box(centre+vec3(0,0,.02),vec3(.18,.18,.003),dark,0);
    if(scene.t<plate && scene.n.z>.99) {
        vec2 uv=(ro+dir*scene.t-centre).xy/vec2(.36,-.36)+.5;
        scene.c=textureLod(faces,(vec2(1648,860)+212.*uv)/sheetSize,0.).rgb;
    }
    for(int j=-1;j<=1;j+=2) {
        box(centre+vec3(.182*j,0,.029),vec3(.009,.19,.031),steel,0);
        box(centre+vec3(0,.182*j,.029),vec3(.18,.009,.031),steel,0);
    }
    tube(vec3(0,0,depth),.049,0.,depth,steel);
    if(scene.t<start) scene.n=face*scene.n;
    float c=cos(angle),s=sin(angle);
    mat3 arm=face*mat3(c,s,0,-s,c,0,0,0,1);
    frame((origin-pivot)*arm,ray*arm);
    start=scene.t;
    float len=gripSize.z;
    box(vec3(0,-len*.5,depth),vec3(.022,len*.5,.016),steel,0);
    tube(vec3(0,0,depth+.022),.038,0.,.043,dark);
    tube(vec3(0,0,depth+.026),.016,0.,.006,white);
    if(stair) {
        box(vec3(0,-len+.054,depth),vec3(.026,.082,.023),white,0);
        box(vec3(0,-len-.016,depth),vec3(.031,.019,.025),orange,0);
    } else {
        box(vec3(0,-len+.044,depth),vec3(.033,.079,.024),gold,0);
        for(int i=0;i<5;++i)
            box(vec3(0,-len+.014*i,depth+.024),vec3(.029,.002,.002),dark,0);
    }
    if(scene.t<start) scene.n=arm*scene.n;
    frame(origin,ray);
}

// Six separate lenses on the aisle wall. Closed and locked are limit
// switches. Only the gap pressure test can light a fault lamp.
void sealPanel() {
    vec3 centre=vec3(-.422,-.076,-.034);
    box(centre-vec3(0,0,.061),vec3(.211,.158,.06),steel,0);
    float before=scene.t;
    box(centre,vec3(.20,.145,.004),dark,0);
    if(scene.t<before && scene.n.z>.99) {
        vec2 uv=(ro+dir*scene.t-centre).xy/vec2(.4,-.29)+.5;
        scene.c=textureLod(faces,(vec2(1648,620)+vec2(320,232)*uv)/sheetSize,0.).rgb;
    }
    for(int i=0;i<2;++i) for(int row=0;row<3;++row) {
        vec3 lamp=centre+vec3(.03625+.10875*i,.049-.0725*row,.014);
        bool on=row==0?accessState[i]==0.:doorLamps[2*(row-1)+i]>.5;
        tube(lamp,.03,0.,.012,steel);
        vec3 lens=row==2?vec3(2.5,1.22,.045):vec3(.09,1.7,.46);
        tube(lamp+vec3(0,0,.006),.022,0.,.008,on?lens:dark*.36);
    }
}

// Ball transfers sit just proud of the deck plate. Shade the single
// socket under this ray rather than intersecting the entire grid.
void ballMat(float h,float y) {
    float last=scene.t;
    box(vec3(0,y-.009,h-.9),vec3(1.29,.012,.895),steel,0);
    if(scene.t>=last || scene.n.y<.99) return;
    vec2 q=(ro+dir*scene.t).xz-vec2(0,h-.9);
    vec2 pitch=vec2(.16,.15);
    vec2 cell=mod(q,pitch)-.5*pitch;
    float r=length(cell);
    scene.c=vec3(.22,.26,.29);
    if(abs(cell.x)>.076) scene.c=dark;
    if(r<.053) scene.c=steel;
    if(r<.043) scene.c=dark;
    if(r<.035) {
        vec2 n=cell/.038;
        scene.n=vec3(n.x,sqrt(1.-dot(n,n)),n.y);
        scene.c=vec3(.52,.59,.63)+vec3(.5)*pow(max(0.,dot(scene.n,normalize(vec3(.4,.8,.2)))),12.);
    }
    if(abs(q.x)<.025 || abs(abs(q.x)-1.02)<.016) scene.c=gold;
}

void crateClamps(float h,float y,vec3 flag) {
    if(!inRay(vec3(0,y+.18,h-.90),vec3(1.56,.21,.93))) return;
    ballMat(h,y);
    float slide=min(1.,accessState.z/.85);
    float seat=clamp((accessState.z-.35)/.5,0.,1.);
    float bite=clamp((accessState.z-.85)/.15,0.,1.);
    float jaw=mix(1.29,1.02,slide);
    for(int i=-1;i<=1;i+=2) {
        float side=float(i);
        if(!inRay(vec3(side*1.18,y+.16,h-.90),vec3(.4,.21,.93))) continue;
        // Two piston rods drive each long shoe. An upper lip slides over
        // the flange only in the last part of the stroke.
        for(int j=-1;j<=1;j+=2) {
            float z=h-.9+.48*float(j);
            box(vec3(side*1.415,y+.13,z),vec3(.106,.108,.135),dark,6);
            box(vec3(side*(1.35+jaw)*.5,y+.13,z),vec3((1.35-jaw)*.5,.052,.067),white,0);
            float stop=h-.9+float(j)*mix(.88,.745,seat);
            float rise=clamp(accessState.z/.3,0.,1.);
            if(rise>0.) box(vec3(side*(jaw-.096),y+.17*rise-.085,stop),vec3(.106,.085,.025),gold,6);
        }
        box(vec3(side*(jaw+.044),y+.103,h-.90),vec3(.044,.10,.75),steel,6);
        box(vec3(side*(jaw-.046*bite),y+.065,h-.90),vec3(.012+.045*bite,.017,.63),gold,0);
        box(vec3(side*(jaw+.045),y+.111,h-.135),vec3(.042,.07,.018),dark,0);
        box(vec3(side*(jaw+.045),y+.111,h-.114),vec3(.028,.052,.006),flag,0);
    }
}

void cargoHold(float h,float y) {
    float x=boarding.x;
    float gate=accessState.x;
    vec3 ok=accessState.w>.5?green:vec3(1.6,.57,.07);
    for(int k=-1;k<=1;k+=2) {
        box(vec3(1.46*k,1.22,h-3.13),vec3(.075,.19,3.13),steel,3);
        box(vec3(1.46*k,3.21,h-3.13),vec3(.075,.54,3.13),steel,3);
        box(vec3(1.46*k,1.57,h-3.14),vec3(.036,.033,3.14),gold,0);
    }
    box(vec3(2.16,2.4,h-.12),vec3(.61,1.38,.12),white,3);
    box(vec3(1.46,2.4,h-.12),vec3(.12,1.38,.12),orange,0);
    box(vec3(0,2.35,passage.y),vec3(passage.x,1.31,.06),steel,3);
    box(vec3(0,2.87,passage.y+.09),vec3(1.21,.057,.032),ok,0);
    box(vec3(-1.46,2.33,h+.03),vec3(.16,1.32,.12),orange,0);
    box(vec3(-2.77,2.33,h+.03),vec3(.105,1.32,.12),orange,0);
    box(vec3(x,3.42,h+.075),vec3(.58,.31,.08),dark,3);
    box(vec3(x,3.25,h+.168),vec3(.41,.045,.02),light,0);
    airstair(vec3(x,y,h),boarding.y,accessState.y);
    vec3 sill=vec3(x,y,h);
    mat3 leaf=stairFrame(atan(boarding.y,-y)*smoothstep(0.,1.,accessState.y));
    // A cam retracts the lever behind the treads as the door starts down.
    if(accessState.y<.22) {
        float recess=.079*smoothstep(0.,.22,accessState.y);
        lockHandle(sill+leaf*(stairLock.xyz-sill+vec3(0,0,recess)),
                   leaf*mat3(-1,0,0,0,1,0,0,0,-1),stairLock.w,gripSize.y,true);
    }
    serviceBox(service.xyz,outsideButtons);
    // Local +Z faces across the aisle. Local +X points towards the cockpit.
    if(inRay(stairPanel.xyz+vec3(0,-service.w*.5,.22),vec3(.21,.19+service.w*.5,.44))) {
        vec3 origin=ro,ray=dir;
        mat3 wall=mat3(vec3(0,0,-1),vec3(0,1,0),vec3(1,0,0));
        float before=scene.t;
        frame((origin-stairPanel.xyz)*wall,ray*wall);
        serviceBox(vec3(0),insideButtons);
        sealPanel();
        if(scene.t<before) scene.n=wall*scene.n;
        frame(origin,ray);
    }
    crateClamps(h,y,ok);
    // One folding handle drives the linked shoes at the last crate.
    vec3 hub=lever.xyz;
    if(inRay(hub-vec3(0,0,.27),vec3(.14,.3,.29))) {
        float lift=lever.w;
        box(hub-vec3(0,0,.31),vec3(.068,.076,.27),steel,3);
        box(hub-vec3(0,0,.095),vec3(.113,.267,.033),dark,3);
        box(hub+vec3(0,-lift,-.055),vec3(.084,.036,.01),ok,0);
        tube(hub-vec3(0,0,.022),.064,0.,.05,steel);
        box(hub+vec3(0,lift*.5,-.035),vec3(.024,abs(lift)*.5,.021),white,3);
        tube(hub-vec3(0,0,.009),.028,0.,.023,dark);
        box(hub+vec3(0,lift,-.029),vec3(.105,.05,.029),gold,3);
        for(int i=-2;i<=2;++i)
            box(hub+vec3(.034*i,lift,-.001),vec3(.005,.039,.002),dark,0);
    }
    if(gate<1.) {
        float a=1.31*(1.-gate);
        vec3 spindle=hatchLock.xyz+vec3(0,2.62*gate,0);
        if(spindle.y<3.86) lockHandle(spindle,mat3(1),hatchLock.w,gripSize.x,false);
        // Side bolts enter the jambs as the cargo handle turns.
        for(int side=-1;side<=1;side+=2) for(int j=0;j<3;++j) {
            float level=1.42+.92*j+2.62*gate;
            if(level>3.65) continue;
            float pin=1.20+.11*sin(hatchLock.w);
            box(vec3(side*pin,level,h+.039),vec3(.118,.022,.02),steel*1.5,0);
            box(vec3(side*1.171,level,h+.036),vec3(.067,.048,.036),dark,0);
        }
        box(vec3(0,3.67-a,h-.04),vec3(1.34,a,.043),white,10);
        box(vec3(0,3.67-2.*a,h+.02),vec3(1.34,.047,.035),gold,2);
    }
    // Preloaded pumps behind the last pallet.
    for(int j=0;j<3;j++) {
        float z=h-2.54-1.49*float(j);
        if(!inRay(vec3(0,1.89,z),vec3(1.05,.87,.74))) continue;
        box(vec3(0,1.9,z),vec3(.99,.78,.71),teal,1);
        box(vec3(0,2.66,z),vec3(1.02,.043,.715),white,0);
        for(int i=-1;i<=1;i+=2)
            box(vec3(.73*i,1.9,z),vec3(.055,.8,.73),gold,0);
    }
    for(int k=-1;k<=1;k+=2) {
        float side=float(k);
        if(!inRay(vec3(2.11*side,2.4,h-3.3),vec3(.79,1.48,3.34))) continue;
        for(int j=0;j<4;j++) {
            float z=h-.80-1.56*j;
            if(!inRay(vec3(1.93*side,2.4,z),vec3(.87,1.42,.81))) continue;
            box(vec3(1.49*side,2.4,z+.72),vec3(.05,1.31,.049),dark,0);
            box(vec3(2.68*side,2.4,z),vec3(.05,1.31,.049),dark,0);
            box(vec3(2.15*side,3.68,z),vec3(.13,.043,.53),light,0);
            box(vec3(2.15*side,1.055,z),vec3(.4,.005,.62),dark,3);
            box(vec3(2.60*side,1.86,z),vec3(.042,.038,.79),gold,0);
            box(vec3(1.61*side,1.26,z),vec3(.032,.031,.23),light,0);
            // Moving shoes replace the fixed pair in the aft position.
            if(j==0) continue;
            box(vec3(1.28*side,1.48,z),vec3(.21,.27,.132),steel,3);
            box(vec3(1.48*side,1.62,z),vec3(.027,.071,.11),j==0?ok:green,0);
        }
    }
}

void crewBay(float h,float y) {
    box(vec3(0,y-.19,h-5.1),vec3(2.79,.19,5.1),steel,3);
    box(vec3(0,3.94,h-5.1),vec3(2.77,.19,5.1),white,3);
    for(int k=-1;k<=1;k+=2)
        box(vec3(2.8*k,2.4,h-4.3),vec3(.095,1.38,4.27),white,3);

    // The walls, deck and ceiling span both aisles. Check the hold and
    // the fittings around the cockpit entrance separately at the turn.
    if(inRay(vec3(0,2.4,h-2.05),vec3(3.,2.5,4.5))) cargoHold(h,y);
    if(!inRay(vec3(0,2.4,h-7.8),vec3(3.,2.,.75))) return;

    // Open passage into the narrower flight deck. The cockpit shader
    // traces the actual seat, controls, windows and the view outside.
    float jamb=passage.z,door=passage.w;
    float panel=.5*(2.77-jamb);
    for(int j=-1;j<=1;j+=2) {
        box(vec3((jamb+panel)*j,2.39,door),vec3(panel,1.39,.07),steel,3);
        box(vec3((jamb+.08)*j,2.11,door+.08),vec3(.08,1.06,.049),orange,0);
        box(vec3(1.64*j,2.22,door+.10),vec3(.114,.41,.045),dark,9);
    }
    box(vec3(0,3.49,door),vec3(jamb+.05,.34,.07),steel,3);
    box(vec3(0,3.18,door+.08),vec3(jamb+.01,.033,.046),gold,2);
    // Step light and extinguisher bracket.
    box(vec3(-2.13,3.68,h-7.69),vec3(.13,.05,.57),light,0);
    box(vec3(-2.46,1.76,h-7.56),vec3(.12,.35,.12),orange,6);
    box(vec3(-2.46,2.14,h-7.56),vec3(.14,.05,.08),dark,0);
}
