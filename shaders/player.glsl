// The same joints drive the view down into the lap and the view through
// the cab glass. Intersect round sleeves and trouser legs in camera space.
void segment(inout Panel hit,vec3 ray,vec3 a,vec3 b,float radius,vec3 cloth,int band) {
    vec3 axis=b-a;
    float len2=max(dot(axis,axis),1.e-7);
    vec3 v=ray-axis*(dot(ray,axis)/len2),p=a-axis*(dot(a,axis)/len2);
    float k=dot(v,v),m=dot(p,v);
    float disc=m*m-k*(dot(p,p)-radius*radius);
    if(disc<0.) return;
    float t=(m-sqrt(disc))/max(k,1.e-7);
    float u=dot(ray*t-a,axis)/len2;
    if(u<0. || u>1.) {
        vec3 cap=u<0.?a:b;
        float h=dot(cap,ray);
        disc=h*h-dot(cap,cap)+radius*radius;
        if(disc<0.) return;
        t=h-sqrt(disc);
        u=dot(ray*t-a,axis)/len2;
    }
    if(t<.065 || t>=hit.t) return;
    vec3 n=normalize(ray*t-a-axis*clamp(u,0.,1.));
    vec3 c=cloth;
    if(band>0) {
        float stripe=abs(u-.53);
        if(stripe<.102) c=stripe<.075?vec3(.8,.84,.77):cloth*.42;
    }
    hit=Panel(t,vec2(-1),c,n);
}

// The union of the four padded joint bounds contains every segment
// between them. All joints are relative to the eye.
bool limbVisible(vec3 invRay,vec3 a,vec3 b,vec3 c,vec3 d,float radius) {
    vec3 v=(min(min(a,b),min(c,d))-radius)*invRay;
    vec3 w=(max(max(a,b),max(c,d))+radius)*invRay;
    vec3 lo=min(v,w),hi=max(v,w);
    return max(0.,max(lo.x,max(lo.y,lo.z)))<=min(hi.x,min(hi.y,hi.z));
}

// The exterior camera sees the same driver through either cab. Keep
// the features broad enough to read at a few dozen pixels across.
void driverHead(inout Panel h,vec3 ray,vec3 centre) {
    if(length(cross(ray,centre))>.36) return;
    vec3 front=facing.xyz;
    vec3 side=cross(front,vec3(0,1,0));
    side=dot(side,side)>.0001?normalize(side):vec3(1,0,0);
    vec3 top=cross(side,front);
    vec3 hair=hairTone.xyz,workerSkin=skinTone.xyz;
    int style=int(skinTone.w);
    segment(h,ray,centre-top*.031,centre+top*.029,.093,workerSkin,0);
    if(h.t<1.e6) {
        vec3 q=(ray*h.t-centre)*mat3(side,top,front);
        float x=abs(q.x);
        float fringe=style==3?.069:.047-.012*sin(q.x*37.);
        if(style==2) fringe=.054-.43*q.x;
        if(q.y>fringe || (q.z<.037 && q.y>(style==2?-.085:-.046+q.z*.84)))
            h.paint=hair;
        else if(q.z>.039) {
            if((style==0 || style==3) && q.y<-.084+.52*x) h.paint=mix(workerSkin,hair,style==3?.9:.51);
            if(abs(x-.034)<.016 && abs(q.y-.032)<.005) h.paint=hair;
            if(length(vec2(x-.034,q.y-.014))<.009) h.paint=vec3(.038,.026,.02);
            if(x<.025 && abs(q.y+.052)<.004) h.paint=vec3(.27,.09,.045);
        }
    }
    if(style==1) segment(h,ray,centre+top*.086-side*.033,centre+top*.086+side*.033,.069,hair,0);
    if(style==2) segment(h,ray,centre-front*.055,centre-front*.067-top*.088,.087,hair,0);
    segment(h,ray,centre+front*.076+top*.012,centre+front*.099-top*.015,.017,workerSkin,0);
    for(int i=-1;i<=1;i+=2) {
        vec3 ear=centre+side*(.091*i);
        segment(h,ray,ear-top*.018,ear+top*.005,.017,workerSkin*.92,0);
    }
    segment(h,ray,chest.xyz+vec3(0,.037,0),centre-top*.052,.062,workerSkin*.85,0);
}

// Close-up work gloves. Trace the articulated fingers only inside the
// hand bounds. Knuckles follow the palm, fingertips follow each moving cap.
const vec3 leather=vec3(.065,.082,.092), padding=vec3(.16,.19,.205);
void finger(inout Panel h,vec3 ray,vec3 root,vec3 knuckle,vec3 tip,float radius) {
    segment(h,ray,root,knuckle,radius,leather,0);
    segment(h,ray,mix(root,knuckle,.28),mix(root,knuckle,.74),radius*1.10,padding,0);
    segment(h,ray,knuckle,tip,radius*.93,leather*.80,0);
    segment(h,ray,mix(knuckle,tip,.42),tip,radius*.95,padding*.83,0);
}

void throttleHand(inout Panel h,vec3 ray,vec3 hand) {
    vec3 grip=hand-vec3(-.027,.019,.023);
    segment(h,ray,hand+vec3(-.020,.008,.001),hand+vec3(.016,.010,-.002),.036,leather,0);
    segment(h,ray,hand+vec3(-.024,.031,.000),hand+vec3(.017,.031,-.006),.018,padding,0);
    const int paddles[4]=int[4](3,5,4,7);
    for(int j=0;j<4;j++) {
        int key=paddles[j];
        vec3 cap=grip+gripFace[key].xyz-powerGrip.xyz;
        float x=.022*(float(j)-1.5);
        vec3 base=hand+vec3(x,.016,-.011);
        vec3 joint=vec3(grip.x+x*1.16-.026,cap.y+.012,grip.z-.011);
        finger(h,ray,base,joint,cap+vec3(0,.009,.019),j==0?.010:.0115);
    }
    // Roll the thumb from the centre detent towards the lower end of the rocker.
    vec3 hinge=(gripFace[2].xyz+gripFace[6].xyz)*.5-powerGrip.xyz;
    vec3 thumb=grip+hinge+vec3(-.011,.018,gripTop[2].y*.047);
    finger(h,ray,hand+vec3(.019,.006,.012),grip+vec3(.036,.045,.033),thumb,.012);
}

void stickHand(inout Panel h,vec3 ray,vec3 hand) {
    mat3 basis=stickFrame();
    vec3 pivot=hand-basis*vec3(0,.098,.025);
    vec3 palm=pivot+basis*vec3(.036,.087,.023);
    segment(h,ray,palm-.020*basis[1],palm+.015*basis[1],.030,leather,0);
    for(int j=0;j<4;j++) {
        float y=.114-float(j)*.022;
        float z=j==0 ? ((gripFace[1].xyz-armrest.xyz)*basis).z-.043 : -.041;
        vec3 root=pivot+basis*vec3(.044,y,.013);
        vec3 joint=pivot+basis*vec3(.037,y,z+.014);
        vec3 tip=pivot+basis*vec3(j==0?-.035:-.017,y,z);
        finger(h,ray,root,joint,tip,.0105);
    }
    finger(h,ray,hand+basis*vec3(.018,.011,.021),
           hand+basis*vec3(-.014,.041,.044),hand+basis*vec3(-.035,.061,.039),.015);
}

Panel playerHit(vec3 ray) {
    Panel h=noPanel();
    if(console.y>.5) {
        vec3 v=operatorHead.xyz;
        if(length(cross(ray,v))>2.1) return h;
        driverHead(h,ray,v);
    } else if(ray.y>.03 && hips.w==0.) {
        // Only the phone hand can rise above the first-person eye.
        return h;
    }

    vec3 workShirt=shirtTone.xyz,workerSkin=skinTone.xyz;
    vec3 vest=vestTone.xyz,pants=vec3(.148,.219,.263),rubber=vec3(.065,.079,.094);
    vec3 across=normalize(joints[6].xyz-joints[0].xyz);
    // A high-visibility vest across the shoulders. The zipper and belt
    // follow the torso even when the driver leans into a turn.
    vec3 spine=normalize(chest.xyz-hips.xyz);
    vec3 front=cross(spine,across);
    mat3 basis=mat3(across,spine,front);
    vec3 centre=mix(hips.xyz,chest.xyz,.53);
    vec3 radii=vec3(.211,.307,.134);
    vec3 o=(-centre*basis)/radii, d=(ray*basis)/radii;
    float b=dot(o,d), k=dot(d,d), disc=b*b-k*(dot(o,o)-1.);
    if(disc>0.) {
        float t=(-b-sqrt(disc))/k;
        if(t>.065 && t<h.t) {
            vec3 q=o+d*t;
            vec3 c=vest*(.94+.05*cos(37.*q.y+4.*q.x));
            if(q.y>.60+abs(q.x)*.72) c=workShirt;
            if(abs(q.y-.28)<.085) c=vec3(.82,.86,.8);
            if(abs(q.x)<.057 && q.z>0.) c=abs(q.x)<.018?vec3(.6):rubber;
            if(abs(q.y+.55)<.105) c=abs(q.x)<.165?vec3(.36,.39,.4):rubber;
            if(operatorHead.w>.5 && q.z>0.) {
                // Two shoulder straps, a lap pair and an anti-submarine
                // strap converge on the rotary release at the waist.
                vec2 uv=q.xy*vec2(.211,.307);
                uv.y+=.123;
                float strap=abs(uv.y+.19*abs(uv.x));
                if(uv.y>0.) strap=min(strap,abs(abs(uv.x)-.33*uv.y));
                else strap=min(strap,abs(uv.x));
                if(strap<.027) c=strap<.021?vec3(.085,.124,.145):vec3(.72,.54,.22);
                if(length(uv)<.048) c=length(uv)<.032?vec3(.85,.12,.035):vec3(.44,.46,.43);
            }
            h=Panel(t,vec2(-1),c,basis*normalize(q/radii));
        }
    }
    vec3 invRay=1./(ray+1.e-8);
    for(int i=0;i<12;i+=6) {
        vec3 side=across*(i==0?-1.:1.);
        vec3 hip=hips.xyz+side*.097;
        vec3 shoulder=joints[i].xyz,elbow=joints[i+1].xyz,glove=joints[i+2].xyz;
        vec3 knee=joints[i+3].xyz,boot=joints[i+4].xyz,toe=joints[i+5].xyz;
        // Leave room for the knee pad above the joint and the glove
        // around the wrist before testing individual caps and cylinders.
        if(limbVisible(invRay,hip,knee,boot,toe,.13)) {
            segment(h,ray,hip,knee,.098,pants,0);
            segment(h,ray,knee,boot,.081,pants,1);
            segment(h,ray,boot,toe,.081,rubber,0);
            segment(h,ray,knee,knee+vec3(0,.025,0),.102,pants*.53,0);
        }
        bool gripping=operatorHead.w>.98 && (i!=0 || hips.w<.01);
        if(limbVisible(invRay,shoulder-side*.106,shoulder,elbow,glove,.08)) {
            // The rolled sleeve rests on the arm pad at the elbow.
            segment(h,ray,shoulder-side*.106,shoulder,.071,workShirt,0);
            segment(h,ray,shoulder,elbow,.077,workShirt,0);
            if(gripping) {
                vec3 arm=normalize(elbow-glove);
                vec3 wrist=glove+arm*.041;
                segment(h,ray,elbow,wrist,.047,workerSkin,0);
                segment(h,ray,wrist+arm*.032,wrist,.050,rubber,0);
                segment(h,ray,wrist,glove,.038,leather,0);
                // Reflective stitch on the cuff.
                float seam=dot(ray*h.t-wrist,arm);
                if(h.t<1.e6 && abs(seam-.021)<.002 && length(ray*h.t-wrist)<.06)
                    h.paint=vec3(.57,.45,.25);
            } else {
                segment(h,ray,elbow,glove,.047,workerSkin,0);
                segment(h,ray,mix(elbow,glove,.78),glove,.059,rubber*1.8,0);
            }
        }
        if(gripping && limbVisible(invRay,glove,glove,glove,glove,.135)) {
            if(i==0) throttleHand(h,ray,glove);
            else stickHand(h,ray,glove);
        }
    }
    return h;
}
