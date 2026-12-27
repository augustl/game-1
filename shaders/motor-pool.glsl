// Central's staff entrance, truck parking and workshop share the rear wall.
vec3 parkedTilt(vec3 v,float signW) {
    vec3 q=parkedTip.xyz;
    return v+2.*cross(q,cross(q,v)+signW*parkedTip.w*v);
}

void rearLabel(vec3 pos,vec2 size,int row) {
    float before=scene.t;
    box(pos,vec3(size,.015),dark,0);
    if(scene.t<before && scene.n.z<-.98)
        scene.c=printAt(.5-(ro+dir*scene.t-pos).xy/(2.*size),legend(row));
}

// Reeling cable. Project each short run onto the ray and shade its round section.
void cable(vec3 a,vec3 b) {
    vec3 v=b-a,w=ro-a;
    float k=dot(dir,v);
    float u=clamp((dot(w,v)-dot(w,dir)*k)/max(.00001,dot(v,v)-k*k),0.,1.);
    vec3 delta=w-u*v;
    float t=-dot(dir,delta);
    vec3 n=delta+t*dir;
    float h=.00078-dot(n,n);
    if(h>0. && t>.04 && t<scene.t) {
        float depth=sqrt(h);
        scene=Hit(t-depth,vec3(.94,.21,.04),normalize(n-depth*dir));
    }
}

// The same portable pack clips to the rear socket or sits in its cradle.
void booster(vec3 p,float level) {
    box(p,vec3(.19,.136,.105),orange,6);
    box(p+vec3(0,.132,0),vec3(.20,.025,.116),dark,0);
    box(p+vec3(0,.197,0),vec3(.123,.022,.035),gold,6);
    for(int i=-1;i<=1;i+=2) {
        box(p+vec3(.1*i,.17,0),vec3(.021,.04,.027),dark,0);
        box(p+vec3(0,.045,.105*i),vec3(.123,.034,.012),dark,0);
        for(int j=0;j<5;j++)
            box(p+vec3((j-2)*.044,.045,.118*i),vec3(.016,.019,.008),float(j)<5.*level?green:steel,0);
    }
}

void motorPool() {
    if(!inRay(vec3(0,2.7,16.),vec3(10.,2.8,5.))) return;
    if(inRay(vec3(-2.1,1.5,20.88),vec3(.91,1.55,.16))) {
        box(vec3(-2.1,1.26,20.96),vec3(.87,1.26,.04),dark,0);
        box(vec3(-2.1,1.19,20.88),vec3(.74,1.19,.057),teal,1);
        box(vec3(-2.1,1.12,20.8),vec3(.62,.065,.036),steel,6);
        box(vec3(-2.1,.23,20.81),vec3(.71,.18,.014),steel,0);
        box(vec3(-2.1,2.46,20.82),vec3(.63,.025,.062),light,0);
        rearLabel(vec3(-2.1,2.76,20.91),vec2(.86,.143),7);
    }
    for(int i=0;i<2;i++) {
        vec3 p=post[i].xyz;
        if(!inRay(p,vec3(2.84,1.45,2.84))) continue;
        box(p+vec3(0,-.99,0),vec3(.39,.09,.4),gold,2);
        box(p+vec3(0,-.54,0),vec3(.22,.5,.18),steel,0);
        box(p+vec3(0,.18,0),vec3(.33,.6,.27),teal,6);
        for(int j=0;j<4;j++)
            box(p+vec3(0,-.27+.053*j,.275),vec3(.21,.014,.01),dark,0);
        box(p+vec3(0,.42,.27),vec3(.24,.15,.034),dark,0);
        vec3 status=plug[i].w>.5?green:gold;
        box(p+vec3(0,.42,.31),vec3(.17,.039,.01),status,0);
        box(p+vec3(0,.81,0),vec3(.18,.055,.16),status,6);
        // Rubber-lined return socket, still visible when the lead is out.
        box(p+vec3(0,0,.294),vec3(.16,.13,.028),gold,6);
        box(p+vec3(0,0,.322),vec3(.118,.094,.01),dark,0);
        vec3 end=plug[i].xyz;

        float heading=plug[i].w>1.5?parkedBase.w:plug[i].w>.5?truck.w:0.;
        bool held=plug[i].w== -1.;
        mat3 basis=held?mat3(viewX.xyz,viewY.xyz,-viewZ.xyz):
                        mat3(cos(heading),0,sin(heading),0,1,0,-sin(heading),0,cos(heading));
        vec3 origin=ro,ray=dir;
        // In hand the grip touches the glove. The nose points away.
        if(held) end-=basis[2]*.155;
        frame((ro-end)*basis,dir*basis);
        float previous=scene.t;
        box(vec3(0),vec3(.128,.106,.083),orange,6);
        box(vec3(0,0,.095),vec3(.063,.073,.094),dark,6);
        box(vec3(0,0,.18),vec3(.113,.052,.044),gold,6);
        if(plug[i].w<0.) box(vec3(0,0,-.11),vec3(.075,.06,.04),steel,0);
        if(scene.t<previous) scene.n=basis*scene.n;
        frame(origin,ray);
        vec3 a=p+vec3(-sign(p.x)*.34,-.19,.09),b=end+basis[2]*.13;
        vec3 last=a;
        float slack=clamp(1.-length(b-a)/2.9,0.,1.);
        for(int k=1;k<=6;k++) {
            float f=float(k)/6.;
            vec3 q=mix(a,b,f)+vec3(.20,-.84,.26)*(4.*f*(1.-f)*sqrt(slack));
            q.y=max(.029,q.y);
            cable(last,q);
            last=q;
        }
    }
    // The rail carries the parking sign and the two charging drops.
    if(inRay(vec3(0,4.14,16.32),vec3(5.4,1.28,2.1))) {
        box(vec3(0,4.78,16.32),vec3(5.3,.09,.09),dark,0);
        for(int i=-1;i<=1;i+=2) {
            box(vec3(4.55*i,3.23,18.25),vec3(.035,1.55,.035),steel,0);
            box(vec3(4.55*i,4.78,17.27),vec3(.075,.09,1.03),dark,0);
            box(vec3(i*3.,4.62,16.32),vec3(.72,.054,.095),light,0);
        }
        plate(vec3(0,4.49,16.32),vec2(1.83,.21),legend(8));
        rearLabel(vec3(0,4.49,16.28),vec2(1.83,.21),8);
    }
    if(!inRay(vec3(7.37,1.72,20.),vec3(1.9,1.72,.92))) return;
    // Tool drawers, peg board, bench vice and charger.
    box(vec3(7.37,.94,20.03),vec3(1.78,.065,.54),steel,0);
    box(vec3(7.37,1.95,20.54),vec3(1.79,1.04,.09),dark,9);
    rearLabel(vec3(7.37,2.73,20.38),vec2(1.6,.18),9);
    box(vec3(7.37,2.43,20.25),vec3(1.74,.032,.19),light,0);
    for(int i=0;i<3;i++) {
        float x=6.21+1.16*i;
        box(vec3(x,.44,20.02),vec3(.55,.44,.48),i==1?teal:orange,6);
        for(int j=0;j<4;j++) {
            box(vec3(x,.2+j*.18,19.51),vec3(.49,.082,.022),dark,0);
            box(vec3(x,.25+j*.18,19.47),vec3(.39,.022,.019),steel,0);
        }
        if(i==1) continue;
        for(int j=-2;j<=2;j++) {
            vec3 pin=vec3(x+.21*j,2.19,20.42);
            box(pin,vec3(.046,.06,.03),white,6);
            box(pin-vec3(0,.19,0),vec3(.021,.18+.04*j,.024),steel,0);
            if(i==0) box(pin-vec3(0,.31+.04*j,0),vec3(.035,.082,.03),orange,6);
        }
    }
    vec3 vice=vec3(8.38,1.09,19.87);
    box(vice,vec3(.24,.085,.21),teal,6);
    for(int i=-1;i<=1;i+=2)
        box(vice+vec3(.145*i,.14,0),vec3(.059,.14,.18),steel,0);
    box(vice+vec3(.29,.06,0),vec3(.21,.036,.04),dark,6);
    box(vice+vec3(.46,.06,0),vec3(.02,.16,.022),steel,6);
    box(vec3(6.95,1.045,19.92),vec3(.27,.04,.17),dark,6);
    box(vec3(6.95,1.16,20.066),vec3(.22,.16,.036),teal,6);
    if(boost.x>=0.) booster(vec3(6.95,1.22,19.92),boost.x);
}

// Floor bins under one continuous upper deck. A faces west and B faces east.
// Only intersect the detailed steelwork for rays entering a storage row.
void storageRows() {
    for(int row=0;row<2;++row) {
        float k=row==0?1.:-1.;
        vec3 p=vec3(k*7.55,0,0);
        // Cantilever the row marker over the aisle, clear of the parked trucks.
        if(inRay(vec3(k*5.9,4.65,8.75),vec3(1.9,.78,.09))) {
            box(vec3(k*6.71,4.67,8.75),vec3(.07,.69,.07),teal,0);
            box(vec3(k*5.46,5.34,8.75),vec3(1.32,.06,.064),steel,0);
            plate(vec3(k*5.41,4.96,8.75),vec2(1.26,.32),vec4(1284+174*row,884,172,25));
        }
        if(!inRay(p+vec3(0,2.,5.25),vec3(1.,2.05,7.14))) continue;
        box(p+vec3(0,1.9,5.25),vec3(.85,.07,7),steel,0);
        box(p+vec3(-k*.84,1.9,5.25),vec3(.024,.07,7),orange,0);
        box(p+vec3(-k*.8,3.92,5.25),vec3(.06,.09,7),orange,0);
        box(p+vec3(k*.84,3.92,5.25),vec3(.06,.09,7),steel,0);
        for(int i=0;i<=4;i++) {
            vec3 end=p+vec3(0,0,3.5*i-1.75);
            if(!inRay(end+vec3(0,2,0),vec3(.98,2.04,.1))) continue;
            for(int j=-1;j<=1;j+=2)
                box(end+vec3(.84*j,2,0),vec3(.07,2,.07),teal,0);
            box(end+vec3(-k*.84,.32,0),vec3(.12,.32,.095),gold,2);
            for(int j=0;j<3;j++)
                box(end+vec3(0,.08+1.91*j,0),vec3(.85,.052,.049),dark,0);
        }
        for(int i=0;i<4;i++) {
            vec3 bay=p+vec3(0,0,3.5*i);
            if(!inRay(bay+vec3(0,2,0),vec3(1.,2.1,1.73))) continue;
            for(int level=0;level<2;level++) {
                // Label each pocket on the beam immediately above its opening.
                vec3 tag=bay+vec3(-k*.91,level==0?1.88:3.92,0);
                float last=scene.t;
                float height=level==0?.09:.119;
                box(tag,vec3(.046,height,.64),dark,0);
                if(scene.t<last && scene.n.x*k<-.98) {
                    vec3 q=ro+dir*scene.t-tag;
                    int col=row==0?i:3-i;
                    scene.c=printAt(vec2(.5+k*q.z/1.28,.5-q.y/(2.*height)),
                                    vec4(1284+87*col,912+18*(row*2+level),85,17));
                }
            }
            box(bay+vec3(-k*.85,3.78,0),vec3(.05,.026,.85),light,0);
        }
    }
}
