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
        if(band==2 && u>.77) c=vec3(.065,.081,.09);
    } else if(band<0 && dot(n,facing.xyz)>.53 && abs(n.y)<.43) c=vec3(.052,.10,.13);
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

Panel playerHit(vec3 ray) {
    Panel h=noPanel();
    if(console.y>.5) {
        vec3 v=helmet.xyz;
        if(length(cross(ray,v))>2.1) return h;
        segment(h,ray,v,v+vec3(0,.046,0),.147,vec3(.85,.88,.82),-1);
    } else if(ray.y>.03 && hips.w==0.) {
        // Only the phone hand can rise above the first-person eye.
        return h;
    }

    vec3 jacket=vec3(.94,.295,.065),pants=vec3(.148,.219,.263),rubber=vec3(.065,.079,.094);
    vec3 across=normalize(joints[6].xyz-joints[0].xyz);
    // A single padded jacket across the shoulders. The zipper and belt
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
            vec3 c=jacket*(.91+.085*cos(37.*q.y+4.*q.x));
            if(abs(q.y-.28)<.085) c=vec3(.82,.86,.8);
            if(abs(q.x)<.057 && q.z>0.) c=abs(q.x)<.018?vec3(.6):rubber;
            if(abs(q.y+.55)<.105) c=abs(q.x)<.165?vec3(.36,.39,.4):rubber;
            if(helmet.w>.5 && q.z>0.) {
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
        if(limbVisible(invRay,shoulder-side*.106,shoulder,elbow,glove,.08)) {
            segment(h,ray,shoulder-side*.106,shoulder,.074,jacket,0);
            segment(h,ray,shoulder,elbow,.077,jacket,1);
            segment(h,ray,elbow,glove,.061,jacket,2);
            segment(h,ray,mix(elbow,glove,.92),glove,.066,rubber*1.8,0);
        }
    }
    return h;
}
