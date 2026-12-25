// Two drive service lockers above the aft roller door. Each cover
// swings up on a piano hinge. The latch stays on the fixed sill.
#ifdef VIEW_WASH
void enamel(vec3 pos,vec2 extent,vec4 art) {
    float last=scene.t;
    box(pos-vec3(0,0,.007),vec3(extent*.5,.007),white,0);
    if(scene.t<last && scene.n.z>.98) {
        vec2 p=(ro+dir*scene.t-pos).xy;
        vec2 pixel=art.xy+art.zw*(.5+p*vec2(1,-1)/extent);
        scene.c=textureLod(labels,pixel/vec2(1980,1080),0.).rgb;
    }
}

void cartridge(vec3 front,bool pump,float wear,float radius) {
    vec3 paint=pump?teal:vec3(.78,.72,.54);
    if(wear<0.) return;
    float before=scene.t;
    tube(front,radius,0.,radius*.92,paint);
    tube(front+vec3(0,0,.004),radius*.86,0.,.01,steel*1.65);
    tube(front+vec3(0,0,.008),radius*.73,0.,.01,pump?dark:paint);
    if(pump) {
        tube(front+vec3(0,0,.017),radius*.41,0.,.018,steel);
        box(front+vec3(0,0,.024),vec3(radius*.23,radius*.23,.008),teal,6);
    } else {
        for(int i=-2;i<=2;++i)
            box(front+vec3(.18*radius*i,0,.012),vec3(.051*radius,.54*radius,.005),paint*.63,0);
    }
    if(scene.t<before) {
        vec3 p=ro+scene.t*dir;
        float dirt=wear*(.32+.62*noise(p.xy*70.)+.14*noise(p.yz*115.));
        scene.c=mix(scene.c,vec3(.17,.089,.046),dirt);
    }
}

void partsTray(vec3 base) {
    vec3 centre=base+vec3(0,1.036,tools.w);
    box(centre-vec3(0,0,.057),vec3(.514,.111,.051),teal,6);
    enamel(centre+vec3(0,.066,.008),vec2(1.,.064),vec4(0,1015,1000,64));
    for(int j=0;j<4;++j) {
        vec3 socket=centre+vec3((float(j)-1.5)*.24,-.035,0);
        tube(socket,.07,0.,.02,dark);
        cartridge(socket+vec3(0,0,.039),j%2==1,rack[j],.055);
    }
    if(tools.y>=0. && viewZ.w<.5) {
        vec3 o=ro,d=dir;
        mat3 hand=mat3(viewX.xyz,viewY.xyz,-viewZ.xyz);
        float before=scene.t;
        frame(vec3(0),d*hand);
        vec3 grip=vec3(.315,-.176,-.51);
        box(grip-vec3(0,.086,.047),vec3(.079,.072,.069),dark,6);
        box(grip-vec3(-.034,.17,.025),vec3(.076,.105,.09),orange,6);
        cartridge(grip,tools.z>.5,tools.y,.076);
        if(scene.t<before) scene.n=hand*scene.n;
        frame(o,d);
    }
}

void innards(vec3 p,int i) {
    vec4 state=oil[i];
    enamel(p,vec2(.90,.5),vec4(920*i,0,900,500));
    for(int j=0;j<2;++j) {
        vec3 socket=p+vec3(j==0?-.045:.208,-.015,.017);
        tube(socket,.103,0.,.021,steel);
        tube(socket+vec3(0,0,.004),.089,0.,.008,dark*.42);
        tube(socket+vec3(0,0,.008),.033,.021,.008,gold);
        cartridge(socket+vec3(0,0,.076),j==1,state[j+1],.084);
        for(int k=-1;k<=1;k+=2)
            tube(socket+vec3(.083*k,.078,.002),.009,0.,.024,white);
    }
    // Graduated sight glass, captive metering plunger and pump test button.
    vec3 gauge=p+vec3(-.194,-.015,.02);
    box(gauge,vec3(.026,.111,.024),steel,0);
    box(gauge+vec3(0,0,.026),vec3(.017,.103,.005),dark,0);
    if(state.w>0.) box(gauge+vec3(0,.10*(state.w-1.),.033),vec3(.016,.10*state.w,.004),gold,0);
    for(int n=0;n<=8;++n)
        box(gauge+vec3(.015,.025*n-.1,.039),vec3(.008,.0015,.002),white,0);
    vec3 fill=p+vec3(-.313,-.015,.055);
    tube(fill,.078,0.,.059,steel);
    tube(fill+vec3(0,0,.008),.071,0.,.01,dark);
    tube(fill+vec3(0,0,.046-.029*strokes[i]),.056,0.,.048,orange);
    box(fill+vec3(0,0,.047-.029*strokes[i]),vec3(.03,.005,.001),white,0);
    box(fill+vec3(0,0,.047-.029*strokes[i]),vec3(.005,.03,.001),white,0);
    vec3 test=p+vec3(.373,-.015,.07);
    tube(test,.053,0.,.077,steel);
    tube(test+vec3(0,0,.006),.046,0.,.008,dark);
    tube(test+vec3(0,0,.02),.038,0.,.02,testing[i]>.5?green:teal);
}
#endif

void serviceDoors(float h) {
    if(!inRay(vec3(0,5.46,h+.25),vec3(1.62,.58,.73))) return;
    for(int i=0;i<2;++i) {
#ifdef VIEW_WASH
        vec3 p=vec3((2*i-1)*strokes.z,strokes.w,h+.095);
        float travel=oil[i].x;
#else
        vec3 p=vec3((2*i-1)*1.04,5.41,h+.095);
        float travel=i==0?stick.w:paving.w;
#endif
        if(!inRay(p+vec3(0,0,.19),vec3(.53,.5,.64))) continue;
        box(p-vec3(0,0,.175),vec3(.48,.306,.167),dark,0);
        for(int k=-1;k<=1;k+=2) {
            box(p+vec3(.466*k,0,.037),vec3(.016,.306,.085),steel,0);
            box(p+vec3(0,.275*k,.037),vec3(.461,.026,.085),steel,0);
            box(p+vec3(.29*k,.273,.135),vec3(.098,.02,.026),dark,0);
        }
#ifdef VIEW_WASH
        if(travel>0.) innards(p,i);
#endif
        box(p+vec3(0,-.278,.13),vec3(.14,.032,.017),dark,0);
        box(p+vec3(0,-.278,.151),vec3(.104,.021,.014),gold,2);
        vec3 o=ro,d=dir;
        float last=scene.t;
        mat3 hinge=stairFrame(-1.84*smoothstep(0.,1.,travel));
        frame((o-p-vec3(0,.252,.134))*hinge,d*hinge);
        box(vec3(0,-.248,0),vec3(.453,.248,.012),white,0);
#ifdef VIEW_WASH
        enamel(vec3(0,-.248,.013),vec2(.90,.493),vec4(920*i,510,900,500));
#endif
        for(int j=-1;j<=1;j+=2)
            box(vec3(j*.418,-.248,-.021),vec3(.015,.217,.009),steel,0);
        if(scene.t<last) scene.n=hinge*scene.n;
        frame(o,d);
    }
}
