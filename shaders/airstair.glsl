// The door is the stair stringer. All parts pivot about the sill or a
// pin on the stringer. At full travel the six treads are level.
mat3 stairFrame(float angle) {
    float c=cos(angle),s=sin(angle);
    return mat3(1,0,0, 0,c,s, 0,-s,c);
}
void airstair(vec3 sill,float run,float travel) {
    if(!inRay(sill+vec3(0,.54,.88),vec3(.64,1.66,1.47))) return;
    vec3 origin=ro,ray=dir;
    float stroke=smoothstep(0.,1.,travel);
    float angle=atan(run,-sill.y)*stroke;
    float span=length(vec2(run,sill.y));
    mat3 leaf=stairFrame(angle);
    float before=scene.t;
    frame((origin-sill)*leaf,ray*leaf);
    box(vec3(0,span*.5,0),vec3(.523,span*.5,.034),steel,3);
    box(vec3(0,span*.5,.037),vec3(.46,span*.46,.012),white,3);
    box(vec3(0,1.36,.052),vec3(.35,.26,.007),dark,0);
    box(vec3(0,1.36,.061),vec3(.317,.227,.005),teal*.49,6);
    box(vec3(0,.36,.052),vec3(.38,.085,.01),gold,2);
    for(int j=-1;j<=1;j+=2) {
        float x=j*.493;
        box(vec3(x,span*.5,-.041),vec3(.035,span*.5,.064),steel,0);
        box(vec3(x,.064,0),vec3(.056,.064,.066),dark,0);
        // Dragging the extended stair wears the paint off the skid shoes.
        float wear=1.-exp(-rockers[0].w*.12);
        float shoe=scene.t;
        box(vec3(x,span-.074,0),vec3(.046,.072,.062),dark,0);
        if(scene.t<shoe && wear>0.) {
            vec3 p=ro+dir*scene.t;
            float groove=hash(vec2(floor(p.x*570.),0.));
            float edge=span-p.y+.45*(.062-p.z);
            if(edge<wear*(.045+.065*groove)) scene.c=steel*(1.3+groove);
        }
    }
    if(scene.t<before) scene.n=leaf*scene.n;
    mat3 tread=stairFrame(angle-stroke*atan(sill.y,run));
    before=scene.t;
    frame((origin-sill)*tread,ray*tread);
    for(int i=0;i<6;++i) {
        vec3 pin=leaf[1]*(span*float(i)/6.)*tread;
        box(pin+vec3(0,run/12.,.028),vec3(.455,run/12.,.025),dark,3);
        box(pin+vec3(0,run/6.-.022,.018),vec3(.454,.022,.017),gold,0);
    }
    if(scene.t<before) scene.n=tread*scene.n;
    // Four-bar handrails fold along the inside of the door.
    float rise=smoothstep(.35,1.,stroke);
    mat3 post=stairFrame(mix(angle-.08,0.,rise));
    for(int j=-1;j<=1;j+=2) {
        vec3 base=sill+vec3(j*.494,0,0)-leaf[2]*.105;
        before=scene.t;
        frame((origin-base)*post,ray*post);
        for(int i=0;i<3;++i) {
            vec3 pin=leaf[1]*(mix(.51,.89,rise)*span*.5*i)*post;
            box(pin+vec3(0,.439,0),vec3(.023,.439,.023),steel,0);
        }
        if(scene.t<before) scene.n=post*scene.n;
        before=scene.t;
        frame((origin-base-post[1]*.878)*leaf,ray*leaf);
        float halfRail=mix(.26,.46,rise)*span;
        box(vec3(0,halfRail,0),vec3(.032,halfRail,.034),gold,0);
        if(scene.t<before) scene.n=leaf*scene.n;
    }
    frame(origin,ray);
}
