// Integrate only the visible part of each plume. Clip the camera ray
// against the bounding cylinder, both ends and the first opaque surface.
vec3 plume(vec3 origin,vec3 axis,float power,float throat,float reach,bool cold) {
    if(power<=0.) return vec3(0);
    float level=sqrt(power);
    reach*=.22+.78*level;
    vec3 o=ro-origin;
    float z=dot(o,axis),dz=dot(dir,axis);
    vec3 radial=o-axis*z,slope=dir-axis*dz;
    float spread=cold?.29:.115;
    float radius=1.65*(throat+spread*reach);
    float a=dot(slope,slope);
    float start=0.,stop=scene.t;
    if(a>1.e-7) {
        float mid=-dot(radial,slope)/a;
        vec3 nearest=radial+mid*slope;
        float span=radius*radius-dot(nearest,nearest);
        if(span<=0.) return vec3(0);
        span=sqrt(span/a);
        start=max(start,mid-span);
        stop=min(stop,mid+span);
    } else if(length(radial)>radius) return vec3(0);
    if(abs(dz)>1.e-6) {
        float t0=-z/dz,t1=(reach-z)/dz;
        start=max(start,min(t0,t1));
        stop=min(stop,max(t0,t1));
    } else if(z<0. || z>reach) return vec3(0);
    if(stop<=start) return vec3(0);

    float stepSize=(stop-start)/12.;
    float flow=vents[1].w*(cold?9.:17.)+origin.x*3.+origin.z;
    vec2 density=vec2(0);
    for(int i=0;i<12;i++) {
        float t=start+(float(i)+.5)*stepSize;
        float axial=z+t*dz;
        float u=axial/reach;
        vec3 off=radial+t*slope;
        float width=throat+axial*spread;
        float r2=dot(off,off)/(width*width);
        float grain=noise(vec2(axial/throat-flow,dot(off,vec3(3,5,7))));
        float fade=(1.-u)*(1.-u)*(.68+.64*grain);
        density+=fade*exp(-r2*vec2(2.4,8.))*(stepSize/width);
    }
    // Cold gas spreads quickly and only scatters light. The main and
    // lift drives have a luminous core and a wider blue fringe.
    if(cold) return vec3(.78,.88,.94)*density.x*level*(.21+.48*localUp.w);
    return level*(density.x*vec3(.07,.34,.88)+density.y*vec3(1.36,1.32,1.02));
}

vec3 exhaust() {
    vec3 glow=vec3(0);
    for(int i=0;i<2;i++) {
        float side=i==0?-1.:1.;
        vec3 pivot=mainPivot(engineAxis(side,0.));
        mat3 bell=bellFrame(side,false);
        if(drive.x>0.)
            glow+=plume(pivot,bell[2],drive.x,.73,12.,false);
        if(drive.x<0.) {
            for(int j=-1;j<=1;j+=2) {
                float k=float(j);
                glow+=plume(pivot+bell*vec3(0,k*1.51,1.73),bell*vec3(0,k*.8,-.6),-drive.x,.48,5.5,false);
            }
        }
        if(drive.y>0.) {
            vec3 down=bellFrame(side,true)[2];
            glow+=plume(liftPivot(side,0.)+down,down,drive.y,.52,6.5,false);
        }
        for(int j=0;j<2;j++) {
            vec3 duty=vents[i*2+j].xyz;
            float end=j==0?-1.:1.;
            vec3 port=jetBlock(side,end,0.);
            vec3 x=vec3(side,0,0),y=vec3(0,sign(duty.y),0),z=vec3(0,0,end);
            if(duty.x>0.) glow+=plume(port+.32*x,x,duty.x,.134,3.3,true);
            if(duty.y!=0.) glow+=plume(port+.32*y,y,abs(duty.y),.134,3.3,true);
            if(duty.z>0.) glow+=plume(port+.32*z,z,duty.z,.134,3.3,true);
        }
    }
    return glow;
}
