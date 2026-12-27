#include "combiner.glsl"

// From camera space to the instrument bank, then to the level ship frame.
// In ship space the origin is the resting eye. The nose points along -Z.
vec3 toCabin(vec3 v) {
    vec3 q=-cabin.xyz;
    return v+2.*cross(q,cross(q,v)+cabin.w*v);
}

const vec3 gasket=vec3(.031,.041,.051), alloy=vec3(.25,.30,.32);
const vec3 enamel=vec3(.62,.63,.57), safety=vec3(.93,.54,.105);

// Signed distance to a panel with clipped corners. Dimensions are half sizes.
float plate(vec2 p,vec2 size,float cut) {
    vec2 d=abs(p)-size;
    return max(max(d.x,d.y),(d.x+d.y+cut)*.7071);
}
vec3 seam(vec3 c,float d) {
    c*=.48+.52*smoothstep(.002,.021,abs(d));
    c+=.12*stripe(d+.008,.002,.002);
    return mix(c,gasket,stripe(d,.003,.002));
}
vec3 screwHead(vec3 c,vec2 p) {
    float r=length(p);
    if(r<.013) c=gasket;
    if(r<.009) c=alloy+.09+12.*p.y-.26*stripe(p.x+p.y,.001,.002);
    return c;
}
vec3 grille(vec3 c,vec2 p,vec2 size) {
    float d=plate(p,size,.017);
    if(d<0.) c=gasket+alloy*.25;
    if(d<-.02) c=gasket+alloy*.8*smoothstep(.010,.024,mod(p.y,.026));
    return seam(c,d);
}

// Dust, dried wipe marks and scratches stay fixed to the glass. Sunlight
// scattered towards the eye picks them out when flying into the light.
vec3 glazing(vec3 world,vec2 uv,vec3 n,vec3 ray,vec3 light,float edge,float clean) {
    float sunlit=max(0.,dot(n,light));
    float glare=pow(max(0.,dot(ray,light)),22.);
    float rim=exp(-edge*23.);
    float grazing=pow(1.-clamp(dot(n,ray),0.,1.),3.);
    float film=noise(uv*6.)*.55+noise(uv*24.)*.45;
    float arc=length(uv-vec2(-.26,-1.1));
    float wipes=noise(vec2(arc*185.,uv.x*3.))*smoothstep(.38,.78,film);
    vec2 dust=uv*56.;
    vec2 cell=floor(dust);
    vec2 off=fract(dust)-.2-.6*vec2(hash(cell+5.),hash(cell+7.));
    float fleck=exp(-dot(off,off)*75.)*smoothstep(.75,1.,hash(cell));
    float dirt=.028*film+.085*wipes+.47*fleck+.16*rim*film;
    vec3 haze=vec3(1.,.81,.55)*sunlit*(.22+1.6*glare)+vec3(.085,.13,.17);
    vec3 c=world*vec3(.96,.988,.997)+haze*dirt*(1.-.90*clean);
    c+=vec3(.09,.16,.20)*(.06+grazing+.35*rim);
    c*=mix(vec3(1.),vec3(.39,.56,.61)*(1.-.94*glare),systems.z);
    return c;
}

// Steel frame, retaining strip and rubber seal. 'along' follows the rail.
vec3 rail(float edge,float along) {
    vec3 c=alloy*(.54+.3*smoothstep(.011,.036,edge));
    if(edge>.037) c=gasket*1.5;
    c+=vec3(.28,.29,.26)*stripe(edge-.036,.002,.002);
    c+=vec3(.19,.17,.12)*stripe(edge-.051,.0015,.0015);
    c=screwHead(c,vec2(edge-.018,mod(along+.092,.184)-.092));
    return c;
}

// Housings mounted on the deck or facing aft use a different local frame.
// Return their surface normals in the same frame as the other fittings.
const mat3 upright=mat3(1,0,0, 0,0,1, 0,1,0);
const mat3 rear=mat3(1,0,0, 0,1,0, 0,0,-1);
void mounted(inout Panel hit,mat3 basis,vec3 o,vec3 r,vec3 front,vec3 size,vec2 tilt,vec3 paint) {
    float previous=hit.t;
    housing(hit,o*basis,r*basis,front,size,tilt,vec4(0),paint);
    if(hit.t<previous) hit.normal=basis*hit.normal;
}

// Angular bounds for small fittings only hold near the seated eye.
bool atSeat() {return dot(cabinEye.xyz,cabinEye.xyz)<.04;}

// A walk around the seat invalidates the pilot's angular shortcuts.
// Test the bounds of each assembly before tracing individual parts.
bool crosses(vec3 o,vec3 r,vec3 centre,vec3 extent) {
    vec3 invRay=1./(r+1.e-8);
    vec3 mid=(centre-o)*invRay,span=abs(invRay)*extent;
    vec3 near=mid-span,far=mid+span;
    return max(0.,max(near.x,max(near.y,near.z)))<=min(far.x,min(far.y,far.z));
}

// Cap faces come from prepare, including displacement and lever travel.
void gripCap(inout Panel h,vec3 o,vec3 r,int i) {
    vec4 x=gripRight[i],y=gripTop[i],c=gripFace[i];
    mat3 basis=mat3(x.xyz,y.xyz,cross(x.xyz,y.xyz));
    float before=h.t;
    housing(h,(o-c.xyz)*basis,r*basis,vec3(0),vec3(x.w,y.w,c.w),vec2(0),
            vec4(1866+56*(i%2),860+31*(i/2),54,30),i==0?vec3(.59,.09,.03):i==1?safety:alloy);
    if(h.t<before) {
        h.normal=basis*h.normal;
        h.paint=panelColor(h);
    }
}

// Side stick on the right armrest. Rotate the ray into the grip's frame
// around the gimbal so the shaft, thumb rest and hat move together.
void sideStick(inout Panel grip,vec3 o,vec3 r) {
    if(!crosses(o,r,vec3(.36,-.54,-.35),vec3(.17,.25,.30))) return;
    vec3 pivot=armrest.xyz;
    vec3 plastic=vec3(.12,.147,.16);
    mounted(grip,upright,o,r,vec3(.346,-.30,pivot.y-.017),vec3(.222,.412,.139),
            vec2(0),alloy*.66);
    mounted(grip,upright,o,r,pivot.xzy,vec3(.121,.115,.027),vec2(0),gasket);
    // Match the face axes used by cockpitHit.
    mat3 face=mat3(1,0,0, 0,.6,-.8, 0,.8,.6);
    vec3 a=(o-selector.xyz)*face,b=r*face;
    float before=grip.t;
    housing(grip,a,b,vec3(0,0,-.004),vec3(.172,.14,.122),vec2(0),vec4(0),alloy*.72);
    housing(grip,a,b,vec3(0),vec3(.15,.12,.006),vec2(0),vec4(780,935,174,138),gasket);
    vec3 tab=vec3(-.053,(1.-selector.w)*.04,.012);
    housing(grip,a,b,tab,vec3(.038,.028,.015),vec2(0),vec4(0),gasket);
    housing(grip,a,b,tab+vec3(.004,0,.002),vec3(.031,.008,.003),vec2(0),vec4(0),safety);
    if(grip.t<before) {
        grip.normal=face*grip.normal;
        grip.paint=panelColor(grip);
    }
    gripCap(grip,o,r,1);
    mat3 basis=stickFrame();
    float support=grip.t;
    o=(o-pivot)*basis;
    r=r*basis;
    // Ribbed rubber gaiter and handle.
    housing(grip,o,r,vec3(0,.045,.020),vec3(.042,.095,.040),vec2(0),vec4(0),gasket);
    housing(grip,o,r,vec3(0,.108,.025),vec3(.056,.116,.058),vec2(0,.13),vec4(0),plastic);
    for(int i=0;i<4;++i) {
        float size=.108-.014*float(i);
        mounted(grip,upright,o,r,vec3(0,0,.009+.011*float(i)),vec3(size,size,.01),
                vec2(0),plastic);
    }
    // The trigger hooks around the front and projects to the pilot's left.
    vec3 trigger=(gripFace[1].xyz-pivot)*basis;
    housing(grip,o,r,vec3(-.038,.103,trigger.z-.010),vec3(.070,.020,.036),vec2(0),vec4(0),safety);
    housing(grip,o,r,vec3(-.022,.133,-.021),vec3(.060,.022,.037),vec2(0),vec4(0),plastic);
    // Bevelled switch head, amber collar and a guarded red pushbutton.
    housing(grip,o,r,vec3(-.009,.166,.032),vec3(.103,.079,.073),vec2(0,.37),vec4(0),plastic);
    housing(grip,o,r,vec3(-.009,.167,.035),vec3(.094,.071,.009),vec2(0,.37),vec4(0),gasket);
    housing(grip,o,r,vec3(-.011,.123,.032),vec3(.079,.006,.048),vec2(0),vec4(0),safety);
    housing(grip,o,r,vec3(-.029,.166,.043),vec3(.041,.041,.017),vec2(0,.37),vec4(0),alloy);
    housing(grip,o,r,vec3(-.029,.168,.047),vec3(.032,.032,.013),vec2(0,.37),vec4(0),gasket);
    housing(grip,o,r,vec3(.014,.177,.042),vec3(.025,.025,.018),vec2(0,.37),vec4(0),alloy);
    housing(grip,o,r,vec3(.014,.179,.046),vec3(.018,.018,.009),vec2(0,.37),vec4(0),vec3(.95,.21,.07));
    housing(grip,o,r,vec3(-.029,.169,.050),vec3(.025,.007,.006),vec2(0,.37),vec4(0),alloy);
    housing(grip,o,r,vec3(-.029,.169,.050),vec3(.007,.025,.006),vec2(0,.37),vec4(0),alloy);
    housing(grip,o,r,vec3(.015,.150,.040),vec3(.024,.004,.008),vec2(0,.37),vec4(0),safety);
    if(grip.t<support) grip.normal=basis*grip.normal;
}

// Intersect the convex pressure hull from inside. Each plane points outwards.
const int front=0, quarter=1, side=2, chin=3, roof=4, floorPan=5, aft=6, corner=7, header=8;
struct Skin { float t; int part; vec3 normal; };
void limitHull(inout Skin h,vec3 origin,vec3 ray,vec3 n,float bound,int part) {
    float slope=dot(ray,n);
    if(slope<=0.) return;
    float t=(bound-dot(origin,n))/slope;
    if(t<h.t) h=Skin(t,part,n);
}
Skin hull(vec3 origin,vec3 ray) {
    Skin h=Skin(1.e5,0,vec3(0));
    limitHull(h,origin,ray,vec3(0,.46,-1),1.60,front);
    limitHull(h,origin,ray,vec3(0,-1.75,-1),2.82,chin);
    limitHull(h,origin,ray,vec3(0,1,0),.61,roof);
    limitHull(h,origin,ray,vec3(0,-1,0),1.49,floorPan);
    limitHull(h,origin,ray,vec3(0,0,1),1.57,aft);
    for(int k=-1;k<=1;k+=2) {
        limitHull(h,origin,ray,vec3(k,.55,-.76),2.24,quarter);
        limitHull(h,origin,ray,vec3(k,.22,0),1.46,side);
        limitHull(h,origin,ray,vec3(k,0,1),2.42,corner);
        limitHull(h,origin,ray,vec3(k,.9,0),1.61,header);
    }
    h.normal=normalize(h.normal);
    return h;
}

vec3 cargoDoor(vec2 uv) {
    vec2 p=uv+vec2(0,.48);
    float d=plate(p,vec2(.52,.90),.145);
    vec3 c=alloy;
    if(d<.104) c=gasket*1.7;
    if(d<.09) c=alloy*(.55+smoothstep(.03,.09,d));
    if(d<.043) c=gasket;
    if(d<.009) c=enamel*.77;
    if(d<-.008) c=enamel;
    if(d<-.025) {
        // Stamped recesses above and below the locking bar.
        vec2 q=vec2(p.x,abs(p.y)-.46);
        float inset=plate(q,vec2(.417,.312),.076);
        c=seam(c,inset);
        if(inset<0.) c*=.76+.17*smoothstep(0.,.10,-inset);
        float rib=plate(vec2(abs(q.x)-.299,q.y),vec2(.039,.225),.027);
        if(rib<0.) c*=.7;
        c=seam(c,rib);
        vec2 signUV=(q*vec2(1,-1))/vec2(.435,.12)+.5;
        if(p.y>0. && all(lessThan(abs(signUV-.5),vec2(.5))))
            c=textureLod(faces,(vec2(380,356)+signUV*vec2(240,66))/sheetSize,0.).rgb;
        if(abs(p.y)<.044) c=fract((p.x+p.y)*9.)<.5?gasket:safety;
        float hub=length(p);
        if(hub<.14) c=gasket;
        if(hub<.123) c=alloy+.10;
        if(hub<.095) c=gasket*2.;
    }
    // Hinge knuckles, hinge pins and latch receivers.
    vec2 hinge=vec2(p.x+.54,abs(p.y)-.48);
    if(plate(hinge,vec2(.105,.084),.016)<0.) c=gasket;
    if(abs(hinge.y)<.09 && abs(hinge.x)<.034)
        c=alloy*(.45+1.5*smoothstep(-.032,.018,hinge.x));
    if(abs(p.x-.55)<.045 && abs(abs(p.y)-.39)<.08) c=gasket;
    if(abs(d-.065)<.02 && abs(p.y)<.72)
        c=screwHead(c,vec2(d-.065,mod(p.y+.09,.18)-.09));
    float lampDist=plate(uv-vec2(0,.548),vec2(.30,.018),.008);
    c+=cabinLight*vec3(1.,.85,.62)*(1.4*exp(-max(lampDist,0.)*85.)+.32*exp(-abs(lampDist)*6.));
    return c;
}

vec3 lining(vec3 p,int part) {
    float x=abs(p.x);
    if(part==aft) return cargoDoor(vec2(-p.x,p.y));
    if(part==corner) {
        vec2 q=vec2((x-1.15)*1.414,p.y);
        vec3 c=seam(alloy*.87,plate(q+vec2(0,.41),vec2(.33,.85),.065));
        c=grille(c,q-vec2(0,.18),vec2(.22,.125));
        c=grille(c,q+vec2(0,1.),vec2(.22,.143));
        return c;
    }
    if(part==roof) {
        vec2 q=vec2(x-.52,mod(p.z+.38,.76)-.38);
        vec3 c=seam(alloy,plate(q,vec2(.48,.35),.05));
        c=screwHead(c,abs(q)-vec2(.41,.29));
        if(x<.15) c=gasket*2.;
        if(x<.114) c=alloy*.55;
        if(x<.091 && abs(q.y)<.277) c=grille(c,vec2(p.x,q.y),vec2(.09,.277));
        return c;
    }
    if(part==header) {
        float y=p.y-.408;
        vec3 c=seam(alloy*.7,abs(y)-.147);
        float strip=plate(vec2(y,mod(p.z+.54,1.08)-.54),vec2(.033,.418),.016);
        return c+cabinLight*vec3(.90,.95,1.)*(exp(-max(0.,strip)*72.)+.22*exp(-abs(strip)*16.));
    }
    if(part==floorPan) {
        vec3 c=alloy*(.43+.12*step(.6,fract((p.x+p.z)*49.)));
        if(abs(x-.58)<.056) c=alloy*.93;
        if(abs(x-.58)<.021) c=gasket;
        return seam(c,abs(p.z-.54)-.68);
    }
    vec2 q=vec2(p.z,p.y+.98);
    vec3 c=seam(alloy,plate(q,vec2(.63,.37),.044));
    return grille(c,q+vec2(0,.19),vec2(.48,.09));
}

// Both sight lines and incoming light use the same pane openings and seals.
float paneEdge(vec3 p,int part,out vec2 uv,out float along) {
    float x=abs(p.x);
    float top=.61-p.y;
    float bow=1.60+p.z-.46*p.y;
    float cheek=2.24-x+.76*p.z-.55*p.y;
    float wall=1.46-x-.22*p.y;
    float lower=2.82+p.z+1.75*p.y;
    float e;
    if(part==front) {
        uv=p.xy;
        e=min(min(cheek,top),lower*.5);
        along=e==cheek?p.y:p.x;
    } else if(part==quarter) {
        uv=vec2(1.25*p.z,p.y);
        e=min(min(bow,wall),min(min(top,lower*.5),1.61-x-.9*p.y));
        along=(e==bow || e==wall)?p.y:p.z;
    } else if(part==side) {
        uv=p.zy;
        float sill=min(p.y+.64,.73-p.z);
        e=min(min(cheek,(1.61-x-.9*p.y)*1.45),sill);
        along=(e==cheek || e==.73-p.z)?p.y:p.z;
    } else {
        uv=p.xz;
        e=min(min(x-.388,1.49-x),min(bow,1.75*(1.49+p.y)));
        along=(e==x-.388 || e==1.49-x)?p.z:p.x;
    }
    return e;
}

float bladeDistance(vec2 p,out vec2 arm) {
    arm=vec2(abs(p.x)-.07,(p.y+.49)*length(vec2(1.,.46)));
    float turn=1.50*fittings.y;
    vec2 blade=mat2(cos(turn),-sin(turn),sin(turn),cos(turn))*arm;
    float link=max(abs(blade.x-.21)-.25,abs(blade.y+.018)-.012);
    float rubber=max(abs(blade.x-.54)-.375,abs(blade.y)-.016);
    return min(length(arm)-.042,min(link,rubber));
}

float waterAt(float angle) {
    float pos=clamp(angle/1.50*32.-.5,0.,31.);
    int i=int(pos),j=min(i+1,31);
    return mix(wetArc[i/4][i%4],wetArc[j/4][j%4],fract(pos));
}

// Each bead grows on the pane, catches a highlight and lenses the distant
// sky. Large drops run down between the smaller beads and leave a trail.
vec3 beads(vec3 c,vec2 uv,float water,float scale,bool running) {
    float time=weather.x;
    vec2 cells=uv*scale;
    if(running) cells.y*=.19;
    float column=hash(vec2(floor(cells.x),scale));
    cells.y+=column*7.;
    if(running) cells.y+=time*(.63+column*.8);
    vec2 id=floor(cells);
    float seed=hash(id+41.);
    float age=fract(time*(.28+.4*seed)+hash(id-31.));
    vec2 off=fract(cells)-.24-.52*vec2(hash(id+3.),hash(id-5.));
    float size=(.10+.14*seed)*smoothstep(0.,.23,age)*(1.-smoothstep(.84,1.,age));
    float strength=smoothstep(seed*.86,seed*.86+.14,water);
    if(running) {
        off.y*=3.2;
        off.x+=.045*sin(uv.y*73.+column*43.);
        float trail=smoothstep(.1,.27,off.y)*(1.-smoothstep(.33,.67,off.y));
        c+=strength*trail*.12*exp(-abs(off.x)*22.);
    }
    float edge=length(off)-size;
    if(edge>.05 || size<.012 || strength==0.) return c;
    vec2 normal=off/size;
    float lens=1.-smoothstep(-.026,.025,edge);
    float rim=exp(-abs(edge)*36.);
    float glint=exp(-dot(normal-vec2(-.32,.50),normal-vec2(-.32,.50))*12.);
#ifdef VIEW_WAREHOUSE
    vec3 sky=c;
#else
    vec2 screen=gl_FragCoord.xy/vec2(viewX.w,viewY.w);
    vec3 sky=textureLod(atmosphere,screen+vec2(.074,-.15)*normal,0.).rgb;
#endif
    vec3 drop=c*(.44-.15*normal.y)+sky*.48+vec3(.12,.16,.21)*max(0.,-normal.y);
    float daylight=.22+.78*smoothstep(-.14,.22,dot(normalize(eye.xyz),sun));
    return mix(c,drop,lens*strength)+strength*(glint*daylight*.93-c*.42*rim);
}

vec3 canopy(vec3 p,Skin h,vec3 ray,vec3 light,out bool glass) {
    glass=false;
    vec2 uv;
    float along;
    float e=paneEdge(p,h.part,uv,along);
    if(e<0.) return h.part==side?lining(p,h.part):alloy*.58;
    if(e<.059) return rail(e,along);
    float clean=0.;
    float water=weather.w;
    if(h.part==front) {
        vec2 arm;
        float blade=bladeDistance(p.xy,arm);
        float radius=length(arm);
        if(radius<.042) return radius<.021?alloy:gasket;
        if(blade<0.) return blade<-.008?gasket:alloy*.55;
        float angle=atan(arm.y,arm.x);
        if(radius>.165 && radius<.915 && angle>0. && angle<1.50*fittings.z) clean=1.;
        if(clean>0. && water>0.) water=waterAt(angle);
    }
    glass=true;
#if defined(VIEW_CABIN) || defined(VIEW_INTERIOR)
    return vec3(0);
#else
#ifdef VIEW_WAREHOUSE
    // Trace beyond the cabin only through unobstructed panes.
    vec3 q=-worldToShip.xyz;
    vec3 d=ray+2.*cross(q,cross(q,ray)+worldToShip.w*ray);
    float t=surfaceDistance(d);
    float land=t<1.e15?1.:0.;
    vec3 world=schoolWorld>0.?testRange(d,t):exterior(d,toShip(cabinEye.xyz),t,vec3(0),land,1.-land);
#else
    vec3 d;
    float t;
    vec3 world=flightView(toShip(cabinEye.xyz),d,t);
#endif
    vec3 c=glazing(world,uv,h.normal,ray,light,e-.059,clean);
    if(water>0. && h.part!=chin) {
        c=mix(c,vec3(.47,.58,.67),.15*water);
        c=beads(c,uv,water,51.,false);
        c=beads(c,uv,water,22.,false);
        c=beads(c,uv,water,16.,true);
    }
    if(console.z>.5) {
        if(h.part==front) {
            vec2 g=(uv-vec2(.60,-.06))*330.;
            float crack=abs(sin(atan(g.y,g.x)*5.+.17*sin(length(g)*.13)))*length(g);
            c+=vec3(.65)*exp(-.009*length(g))*step(crack,1.1);
        }
        c*=vec3(.72,.55,.5);
    }
#ifndef VIEW_WAREHOUSE
    if(combiner.x==1. && hasGuidance()) c=guidance(c,d,t,ray);
#endif
    return coffeeMarks(c,p);
#endif
}

// Retained paperwork beside the seat. The strap runs over both sheets.
vec3 floorSlips(vec3 c,vec2 p) {
    vec2 q=p-vec2(1.27,.01);
    if(any(greaterThan(abs(q),vec2(.26)))) return c;
    vec2 a=mat2(.94,.342,-.342,.94)*q+vec2(.03,-.028);
    if(plate(a,vec2(.116,.16),.002)<0.) c=safety;
    vec2 b=mat2(.985,-.174,.174,.985)*q;
    if(plate(b,vec2(.106,.149),.002)<0.)
        c=textureLod(faces,(vec2(14,40)+(b+vec2(.106,.149))*300.)/sheetSize,0.).rgb;
    if(abs(q.y)<.024 && abs(q.x)<.212) c=gasket*2.+.03*step(.5,fract(q.x*185.));
    if(abs(abs(q.x)-.2)<.017 && abs(q.y)<.033) c=alloy;
    return c;
}

// Left armrest. A mechanical index travels with SET, even with the bus off.
void quadrant(inout Panel h,vec3 o,vec3 r) {
    if(!crosses(o,r,vec3(-.34,-.57,-.32),vec3(.18,.15,.27))) return;
    float x=powerGrip.x,z=powerGrip.z;
    vec3 track=vec3(x+.030,powerGrip.w,-.553);
    mounted(h,upright,o,r,track,vec3(.223,.308,.12),vec2(0),alloy*.71);
    mounted(h,upright,o,r,track+vec3(-.026,0,.004),vec3(.066,.209,.007),vec2(0),gasket);
    mounted(h,upright,o,r,track+vec3(-.026,0,.006),vec3(.025,.195,.007),vec2(0),gasket*.3);
    for(int i=-1;i<=1;i+=2)
        mounted(h,upright,o,r,track+vec3(-.026+.035*i,0,.009),vec3(.006,.215,.011),vec2(0),alloy*1.34);
    // The printed scale is inboard, clear of the left glove.
    float before=h.t;
    mat3 top=mat3(1,0,0, 0,0,-1, 0,1,0);
    housing(h,o*top,r*top,vec3(x+.090,-track.y,-.548),vec3(.086,.208,.008),
            vec2(0),vec4(1866,984,46,94),gasket);
    if(h.t<before) {
        h.normal=top*h.normal;
        h.paint=panelColor(h);
    }
    // Drop the tip close to the scale to limit parallax from the pilot's seat.
    mounted(h,upright,o,r,vec3(x+.008,z,-.531),vec3(.072,.024,.016),vec2(0),gasket);
    mounted(h,upright,o,r,vec3(x+.042,z,-.535),vec3(.088,.006,.003),vec2(.22,0),safety);
    mounted(h,upright,o,r,vec3(x,z,-.478),vec3(.031,.04,.073),vec2(0),alloy);
    if(!crosses(o,r,powerGrip.xyz,vec3(.124,.092,.105))) return;
    // Palm saddle with a ribbed orange grip, four spring keys over the front
    // edge and a two-way rocker on the inboard cheek.
    vec3 a=o-powerGrip.xyz;
    mounted(h,upright,a,r,vec3(-.009,0,.013),vec3(.161,.089,.048),vec2(0),gasket*2.);
    mounted(h,upright,a,r,vec3(-.024,-.052,.025),vec3(.135,.059,.051),vec2(0),alloy*.52);
    mounted(h,upright,a,r,vec3(.055,-.020,.030),vec3(.038,.078,.027),vec2(0),safety);
    for(int i=-2;i<=2;i++)
        mounted(h,upright,a,r,vec3(.055,-.028+.011*i,.032),vec3(.027,.003,.004),vec2(0),alloy*.46);
    mounted(h,upright,a,r,vec3(.082,0,.009),vec3(.063,.095,.047),vec2(.75,0),gasket*2.);
    // A pull-up reverse latch travels between the guard cheeks.
    for(int side=-1; side<=1; side+=2)
        mounted(h,upright,a,r,vec3(.060+.029*side,.058,.033),vec3(.007,.041,.057),vec2(0),alloy);
    vec3 latch=gripFace[0].xyz-powerGrip.xyz;
    mounted(h,upright,a,r,vec3(.060,latch.z-.004,latch.y-.006),vec3(.031,.018,latch.y+.008),
            vec2(0),alloy*1.45);
    mounted(h,upright,a,r,vec3(.060,.049,-.007),vec3(.066,.053,.024),vec2(0),gasket);
    for(int i=0;i<8;i++) if(i!=1) gripCap(h,o,r,i);
}

void cupTray(inout Panel hit,vec3 o,vec3 r) {
    vec3 tray=vec3(-.555,-.62,-.065);
    if(!crosses(o,r,tray+vec3(.05,.06,0),vec3(.15,.18,.20))) return;
    mounted(hit,upright,o,r,tray.xzy,vec3(.193,.393,.105),vec2(0),alloy);
    // Two short brackets tie the tray to the outside of the left arm.
    for(int k=-1;k<=1;k+=2)
        mounted(hit,upright,o,r,vec3(-.437,tray.z+.094*k,-.649),vec3(.145,.054,.049),vec2(0),gasket);
    vec3 a=o-tray;
    float t=-a.y/r.y;
    vec2 q=a.xz+t*r.xz;
    if(t>.001 && t<hit.t+.001 && plate(q,vec2(.096,.196),.015)<0.) {
        vec3 c=seam(alloy*.83,plate(q,vec2(.087,.184),.019));
        float d=length(vec2(q.x,abs(q.y)-.092));
        if(d<.073) c=gasket;
        if(d<.065) c=alloy*.79;
        if(d<.058) c=gasket*.45;
        vec2 grip=abs(vec2(q.x,abs(q.y)-.092));
        if(min(grip.x,grip.y)<.013 && d>.037 && d<.064)
            c=gasket*(1.5+.52*step(.5,fract(d*260.)));
        hit=Panel(t,vec2(-1),c,vec3(0,1,0));
    }
}

// Seat pan and backrest face the pilot. Both have a stitched centre pad,
// raised bolsters and a pair of orange webbing straps.
vec3 upholstery(vec2 p,vec2 size,bool back) {
    float edge=plate(p,size,.048);
    vec3 c=vec3(.134,.18,.19);
    float stitch=abs(abs(p.x)-.183);
    c+=.044*noise(p*290.);
    c*=.51+.49*smoothstep(0.,.03,-edge);
    c=seam(c,stitch);
    if(stitch<.015 && stitch>.010 && fract(p.y*72.)<.55) c+=.19;
    if(abs(p.x)<.18) c*=.74+.26*smoothstep(0.,.018,abs(mod(p.y,.077)-.038));
    float belt=back?abs(p.x)-.139:p.y-.08*abs(p.x);
    if(abs(belt)<.034) c=gasket;
    if(abs(belt)<.026) c=vec3(.59,.225,.07)*(.8+.2*fract(belt*560.));
    if(!back) {
        if(plate(p,vec2(.068,.047),.008)<0.) c=alloy+.14;
        if(plate(p,vec2(.055,.041),.006)<0.) c=gasket;
        if(plate(p,vec2(.033,.026),.004)<0.) c=vec3(.82,.155,.04);
    }
    return c;
}

// Trace everything above the pedestal in the same swivelling frame.
mat2 chairFrame(inout vec3 o,inout vec3 r) {
    float c=cos(chairYaw),s=sin(chairYaw);
    mat2 swivel=mat2(c,-s,s,c);
    vec2 pivot=vec2(0,facing.w);
    o.xz=pivot+(o.xz-pivot)*swivel;
    r.xz=r.xz*swivel;
    return swivel;
}

// A steel boom runs from the seat back to the projector on the right.
// The hinge is fixed to the boom. Only the glass and its clamp turn.
#if defined(VIEW_CABIN) || defined(VIEW_DECK)
void projector(inout Panel hit,vec3 o,vec3 r) {
    mat3 axes=paneAxes();
    vec3 a=(o-hudPivot())*axes,b=r*axes;
    if(crosses(a,b,vec3(-.026,0,0),vec3(.03,.019,.012))) {
        float t=hit.t;
        housing(hit,a,b,vec3(-.027,0,.01),vec3(.054,.035,.020),vec2(0),vec4(0),alloy*.52);
        if(hit.t<t) {
            vec3 p=a+hit.t*b;
            if(abs(p.z)>.009) {
                hit.paint=screwHead(hit.paint,(p.xy+vec2(.044,0))*2.4);
                if(abs(p.x+.032)<.0016) hit.paint=safety;
            }
            hit.normal=axes*hit.normal;
        }
    }
    mat2 swivel=chairFrame(o,r);
    if(!crosses(o,r,vec3(.286,-.06,.043),vec3(.055,.17,.33))) return;
    float t=hit.t;
    housing(hit,o,r,vec3(.267,-.075,.354),vec3(.066,.322,.072),vec2(0),vec4(0),alloy*.6);
    housing(hit,o,r,vec3(.284,.067,.342),vec3(.071,.055,.058),vec2(0),vec4(0),gasket);
    housing(hit,o,r,vec3(.302,.067,.307),vec3(.029,.022,.548),vec2(0),vec4(0),alloy);
    housing(hit,o,r,vec3(.302,.067,-.187),vec3(.052,.064,.078),vec2(0),vec4(0),gasket);
    if(hit.t<t) {
        vec3 p=o+hit.t*r-vec3(.302,.067,-.245);
        if(p.z<.058) {
            if(abs(p.y)>.022) hit.paint=alloy*(.58+.2*step(.5,fract(p.z*260.)));
            if(abs(p.x)>.025 && abs(p.y)<.012) {
                if(p.z>.032) hit.paint=alloy*.65;
                if(abs(p.z-.028)<.0018) hit.paint=safety;
                if(abs(p.y)<.003 && abs(p.z-.009)<.012 && fract(p.z*125.+.4)<.66)
                    hit.paint=combiner.x==1. && hasGuidance() ? vec3(1.5,.65,.11) : vec3(.14,.08,.03);
            }
        }
        hit.normal.xz=swivel*hit.normal.xz;
    }
}
#endif

void seat(inout Panel seatHit,vec3 o,vec3 r) {
    if(crosses(o,r,vec3(0,-1.12,.02),vec3(.17,.37,.185)))
        housing(seatHit,o,r,vec3(0,-1.12,.205),vec3(.34,.74,.37),vec2(0),vec4(0),alloy*.62);
    mat2 swivel=chairFrame(o,r);
    if(!crosses(o,r,vec3(-.06,-.5,-.11),vec3(.60,.41,.63))) return;
    float base=seatHit.t;
    housing(seatHit,o,r,vec3(0,-.48,.375),vec3(.56,.65,.109),vec2(0,-.16),vec4(0),alloy*.76);
    for(int j=-1;j<=1;j+=2)
        housing(seatHit,o,r,vec3(.196*j,-.49,.4),vec3(.044,.54,.048),vec2(0,-.16),vec4(0),safety);
    // Rotate the cushion's front face upwards and the backrest towards -Z.
    mounted(seatHit,upright,o,r,vec3(0,.054,-.72),vec3(.59,.432,.15),vec2(0),gasket);
    mounted(seatHit,rear,o,r,vec3(0,-.51,-.242),vec3(.60,.58,.115),
            vec2(0,.16),gasket);
    for(int k=-1;k<=1;k+=2) {
        mounted(seatHit,upright,o,r,vec3(.282*k,.055,-.662),vec3(.09,.436,.16),
                vec2(0),alloy*.64);
        mounted(seatHit,rear,o,r,vec3(.264*k,-.49,-.164),vec3(.113,.47,.153),
                vec2(-.29*k,.16),alloy*.7);
    }
    if(seatHit.t<base) {
        vec3 hit=o+r*seatHit.t;
        if(abs(hit.y+.72)<.0001)
            seatHit.paint=upholstery(hit.xz-vec2(0,.054),vec2(.295,.216),false);
        if(abs(hit.z-.242-.16*(hit.y+.51))<.0001)
            seatHit.paint=upholstery(hit.xy+vec2(0,.51),vec2(.30,.29),true);
    }
    for(int k=-1;k<=1;k+=2) {
        mounted(seatHit,upright,o,r,vec3(.35*k,.01,armrest.w-.046),vec3(.126,.412,.17),
                vec2(0),alloy*.47);
        mounted(seatHit,upright,o,r,vec3(.344*k,.025,armrest.w),vec3(.16,.326,.048),
                vec2(0),gasket);
    }
    quadrant(seatHit,o,r);
    cupTray(seatHit,o,r);
    sideStick(seatHit,o,r);
    if(seatHit.t<base) seatHit.normal.xz=swivel*seatHit.normal.xz;
}

// Trace a light ray from a fitting to the pressure hull. A narrow penumbra
// keeps the shadows of the window frames and moving wipers stable in flight.
float throughWindow(vec3 p,vec3 d) {
    Skin h=hull(p,d);
    if(h.part>chin || h.t<.001) return 0.;
    vec3 q=p+h.t*d;
    vec2 uv;
    float along;
    float gap=paneEdge(q,h.part,uv,along)-.059;
    if(h.part==front) {
        vec2 arm;
        gap=min(gap,bladeDistance(q.xy,arm));
    }
    float width=.003+.0046*h.t;
    return smoothstep(-width,width,gap);
}

// The dashboard and seat cast broad shadows. Use their main volumes
// rather than intersecting every switch and seam a second time.
float sunThroughCabin(vec3 p,vec3 d) {
    if(localUp.w==0.) return 0.;
    mat2 level=mat2(restUp.y,-restUp.z,restUp.z,restUp.y);
    if(blocksLight(vec3(p.x,level*p.yz),vec3(d.x,level*d.yz),
                   vec3(0,-.427,-1.098),vec3(.995,.24,.16))) return 0.;
    vec3 seatPoint=p,seatRay=d;
    chairFrame(seatPoint,seatRay);
    if(blocksLight(seatPoint,seatRay,vec3(0,-.5,.29),vec3(.31,.29,.06))) return 0.;
    // Test the same sheds and blast wall as the exterior. Subtract the
    // radius first to preserve small differences at the window.
    if(route.w>0. && eye.w<130. && eye.y>0. && abs(eye.x)<850.) {
        bool second=eye.z<-.5*route.w;
        vec3 base=second?atB(eye.xyz):eye.xyz;
        if(abs(base.z)<900.) {
            vec3 q=-worldToShip.xyz;
            vec3 offset=p-toShip(cabinEye.xyz);
            offset+=2.*cross(q,cross(q,offset)+worldToShip.w*offset);
            base.y-=viewZ.w;
            base+=second?atB(offset):offset;
            for(int i=0;i<(second?4:3);++i)
                if(blocksLight(base,second?atB(sun):sun,buildings[2*i].xyz,buildings[2*i+1].xyz))
                    return 0.;
        }
    }
    return throughWindow(p,d);
}

// Sample a patch of ground seen through a lower or side window. The lamps
// face outwards, so only reflected light returns to the cabin in vacuum.
vec3 groundReturn(vec3 d,vec3 n) {
    float slope=-dot(d,localUp.xyz);
    if(slope<=.01) return vec3(0);
    float distance=max(0.,eye.w-eyeGround)/slope;
    vec3 reflected=exteriorLights(d*distance);
    return reflected*(.10+.38*max(0.,dot(n,d)))*(1.-smoothstep(10.,65.,distance));
}

vec3 shadeCabin(Panel hit,vec3 ray) {
    vec3 n=hit.normal;
    if(dot(n,n)<.5) return hit.paint; // Clear pane, already shaded.
    vec3 p=toShip(cabinEye.xyz)+ray*hit.t;
    vec3 d=shipDirection(normalize(sun));
    float incidence=max(0.,dot(n,d));
    float direct=incidence>0.?shipLight.x*sunThroughCabin(p,d):0.;
    // Some sunlight scatters from the lit side of the cabin onto shaded faces.
    float sky=shipLight.y*localUp.w*max(0.,max(-d.z,abs(d.x)*.72)-.42*abs(d.y));
    vec3 outside=vec3(1.,.87,.66)*(direct*incidence*1.72+sky*(.14+.075*dot(n,d)));
    if(practiceWorld) {
        float elevation=dot(normalize(eye.xyz),sun);
        float air=1.-smoothstep(8500.,31000.,eye.w);
        outside*=mix(vec3(1.,.51,.32),vec3(1.),max(1.-air,smoothstep(-.03,.29,elevation)));
        outside+=shipLight.y*vec3(.14,.18,.23)*smoothstep(-.12,.22,elevation)*(1.-smoothstep(8500.,31000.,eye.w));
    }
    if(dot(padLamps[0].xyz,padLamps[0].xyz)>0.) {
        for(int i=0;i<4;++i) {
            vec3 delta=padLamps[i].xyz-p;
            float dist2=dot(delta,delta);
            vec3 l=delta*inversesqrt(max(.001,dist2));
            float facing=dot(n,l);
            if(facing>0. && dist2<3600.)
                outside+=lamp*throughWindow(p,l)*facing*(1.-smoothstep(1600.,3600.,dist2))
                         *28./(16.+dist2);
        }
    }
    if(!practiceWorld && length(terminal.xyz-vec3(0,0,taxiLamp.z))<38.) {
        mat3 lane=terminalToShip();
        vec3 point=terminal.xyz+(p-toShip(cabinEye.xyz))*lane;
        for(int side=-1;side<=1;side+=2) {
            vec3 v=toFixture(point,float(side));
            float strength=laneBeam(v);
            vec3 l=lane*v*inversesqrt(max(.001,dot(v,v)));
            float facing=dot(n,l);
            if(strength>0. && facing>0.)
                outside+=laneBlue*strength*throughWindow(p,l)*facing*1.75;
        }
    }
    if(eye.w-eyeGround<65. && systems.x+systems.y+dot(signals,vec4(1))>0.) {
        outside+=groundReturn(normalize(vec3(0,-.25,-1)),n);
        for(int k=-1;k<=1;k+=2)
            outside+=groundReturn(normalize(vec3(k,-.65,-.52)),n);
    }
    vec3 transmission=mix(vec3(1.),vec3(.084,.15,.18),systems.z);
    vec3 ambient=vec3(.17,.21,.26)+cabinLight*vec3(.49,.54,.56);
    vec3 lit=hit.paint*(ambient+transmission*outside);
    // The glass over a display catches a tighter highlight than painted steel.
    // Backlit legends must stay readable when the cases fall into shadow.
    vec2 uv=hit.pixel;
    bool placard=uv.x>100. && uv.x<351. && uv.y>375. && uv.y<501.;
    bool screen=(uv.y>500. && uv.y<720. && uv.x<1110.) || uv.x>=tabletArt.x;
    vec3 reflected=reflect(ray,n);
    float alignment=max(0.,dot(reflected,d));
    float gloss=screen?.32*pow(alignment,120.):.26*pow(alignment,22.);
    lit+=transmission*vec3(1.,.85,.65)*gloss*direct;
    // Broad reflection of the two strips above the side windows.
    float strip=smoothstep(.82,.998,abs(reflected.x)*.86+reflected.y*.51);
    float grazing=pow(1.-clamp(-dot(ray,n),0.,1.),4.);
    lit+=vec3(.77,.86,1.)*(.04+.19*grazing)*strip*cabinLight;
    if(screen) {
        float window=smoothstep(.27,.73,abs(reflected.x))*(1.-smoothstep(.1,.58,abs(reflected.y)));
        lit+=vec3(.54,.73,.85)*transmission*sky*window*(.045+.12*grazing);
    }
    if(uv.x>=0. && !placard) {
        float backlight=smoothstep(.26,.64,max(hit.paint.r,max(hit.paint.g,hit.paint.b)));
        lit=mix(lit,hit.paint,backlight);
    }
#if defined(VIEW_WAREHOUSE) || defined(VIEW_CABIN)
    if(p.y< -1.47 && n.y>.95) lit*=drinkShadow(p);
#endif
    return coffeeMarks(lit,p);
}

// Solid keel between the two lower panes. Heel plates run forward from
// the seat rails. Leave the sight lines outside the pilot's knees clear.
void footwell(inout Panel h,vec3 o,vec3 r) {
    if(atSeat() && (r.y>-.37 || r.z>.14)) return;
    if(!crosses(o,r,vec3(0,-1.2,-.43),vec3(.42,.37,.59))) return;
    mounted(h,upright,o,r,vec3(0,-.42,-1.23),vec3(.79,1.14,.27),vec2(0),alloy*.57);
    mounted(h,upright,o,r,vec3(0,-.43,-1.218),vec3(.705,1.08,.02),vec2(0),gasket*1.6);
    for(int i=-1;i<=1;i+=2) {
        float x=.125*i;
        mounted(h,upright,o,r,vec3(.38*i,-.43,-1.176),vec3(.036,1.12,.083),vec2(0),alloy);
        mounted(h,upright,o,r,vec3(x,-.55,-1.206),vec3(.188,.57,.029),vec2(0),alloy*.88);
        housing(h,o,r,vec3(x,-1.089,-.757),vec3(.067,.245,.065),vec2(0,-.39),vec4(0),alloy);
        float push=i<0 ? tyres.w : tyres.z;
        vec3 cap=vec3(x,-1.012,-.674-.047*push);
        float t=h.t;
        housing(h,o,r,cap,vec3(.183,.232,.048),vec2(0,.55-.23*push),vec4(0),alloy*1.44);
        if(h.t<t) {
            vec3 p=o+r*h.t-cap;
            if(abs(p.x)<.075 && abs(p.y)<.092) {
                h.paint=gasket*1.7;
                if(fract(p.y*56.)>.76) h.paint=alloy*.61;
                if(p.y>.072) h.paint=i<0?safety:enamel;
            }
        }
    }
}

Panel cabinShell(vec3 v,float limit) {
    vec3 o=toShip(cabinEye.xyz),r=toShip(v);
    vec3 light=shipDirection(normalize(sun))*localUp.w*shipLight.x;
    Skin h=hull(o,r);
    vec3 p=o+h.t*r;
    vec3 c=vec3(0);
    if(h.part>chin) {
        c=lining(p,h.part);
        if(h.part==floorPan) c=floorSlips(c,p.xz);
        c*=.65+.35*smoothstep(0.,.33,min(1.57-p.z,1.49+p.y)+
                (h.part==aft || h.part==floorPan?.33:0.));
        c*=.68+.32*smoothstep(-1.5,.3,p.y);
        vec2 uv=h.part==corner?p.zy:p.xy+vec2(p.z,p.z*.71);
        float grime=noise(uv*11.)+.37*noise(uv*41.);
        c=mix(c,vec3(.22,.158,.09),.22*smoothstep(.55,1.16,grime));
        c+=.034*(hash(floor(uv*480.))-.5);
    }
    Panel hit=Panel(h.t,vec2(-1),c,-h.normal);
#ifdef VIEW_WAREHOUSE
    // The aft opening joins the cross aisle. Rays through it continue
    // into the warehouse, unless they hit the seat or another fitting.
    if(r.z>0. && berthEye.z<passage.w && h.t>(passage.w-berthEye.z)/r.z) hit=noPanel();
#else
    if(r.z>0.) {
        float previous=hit.t;
        vec3 flip=vec3(-1,1,-1);
        housing(hit,o*flip,r*flip,vec3(0,-.48,-1.51),vec3(.108,.108,.06),vec2(0),vec4(0),alloy);
        housing(hit,o*flip,r*flip,vec3(0,-.48,-1.46),vec3(.066,.315,.051),vec2(0),vec4(0),safety);
        if(hit.t<previous) hit.normal*=flip;
    }
#endif
    if((!atSeat() || r.y<-.30) && r.y<0.) {
        for(int k=-1;k<=1;k+=2)
            housing(hit,o,r,vec3(1.22*k,-1.04,-.74),vec3(.48,.16,.34),vec2(0),vec4(0),alloy*.78);
        footwell(hit,o,r);
    }
    if(h.part<=chin && hit.t==h.t && h.t<limit) {
        bool glass;
        hit.paint=canopy(p,h,r,light,glass);
        if(glass) hit.normal=vec3(0);
    }
    return hit;
}

// Round stainless guards protect the switch paddles. Use the nearest
// cylindrical surface or the rounded cap where a tube turns the corner.
void guardRail(inout Panel h,vec3 o,vec3 r,vec3 a,vec3 b) {
    vec3 axis=normalize(b-a),v=o-a;
    vec3 d=r-axis*dot(axis,r),p=v-axis*dot(axis,v);
    float u=dot(d,d),w=dot(d,p),radius=.0045;
    float disc=w*w-u*(dot(p,p)-radius*radius);
    if(disc<0. || u<1.e-8) return;
    float t=(-w-sqrt(disc))/u;
    float y=dot(v+t*r,axis);
    vec3 centre=a+axis*clamp(y,0.,length(b-a));
    if(y<0. || y>length(b-a)) {
        vec3 to=o-centre;
        float along=dot(to,r);
        disc=along*along-dot(to,to)+radius*radius;
        if(disc<0.) return;
        t=-along-sqrt(disc);
    }
    if(t>0. && t<h.t) {
        vec3 n=normalize(o+t*r-centre);
        float glint=pow(abs(dot(n,normalize(vec3(.18,.6,1.)))),7.);
        h=Panel(t,vec2(-1),vec3(.34,.38,.4)+glint*.61,n);
    }
}

// The operator lifts the white end of each toggle towards the engraved label.
void toggleBat(inout Panel h,vec3 o,vec3 r,vec3 pivot,bool on,vec3 cap) {
    float angle=on?-.57:.57;
    mat3 hinge=mat3(vec3(1,0,0),vec3(0,cos(angle),sin(angle)),vec3(0,-sin(angle),cos(angle)));
    vec3 a=(o-pivot)*hinge,b=r*hinge;
    housing(h,o,r,pivot,vec3(.038,.038,.012),vec2(0),vec4(0),alloy*1.6);
    guardRail(h,o,r,pivot,pivot+hinge*vec3(0,0,.036));
    float t=h.t;
    housing(h,a,b,vec3(0,0,.046),vec3(.034,.017,.023),vec2(0),vec4(0),cap);
    housing(h,a,b,vec3(0,0,.047),vec3(.021,.003,.002),vec2(0),vec4(0),gasket);
    if(h.t<t) h.normal=hinge*h.normal;
}

bool roofConsole(vec3 o,vec3 r,out vec3 result,out float distance) {
    if(atSeat() && (r.y<.4)) return false;
    // The flat section continues aft from the switch bank into the headliner.
    mat3 base=mat3(vec3(1,0,0),vec3(0,0,1),vec3(0,-1,0));
    vec3 a=(o-vec3(0,.563,-.169))*base,b=r*base;
    Panel h=noPanel();
    housing(h,a,b,vec3(0,0,0),vec3(1.146,.397,.065),vec2(0),vec4(0),alloy);
    if(h.t>1.e5) return false;
    housing(h,a,b,vec3(0,.014,.006),vec3(.716,.217,.012),vec2(0),vec4(0,935,760,142),gasket);
    vec3 projected=a-b*((a.z-.035)/(b.z+1.e-8));
    int column=clamp(int(floor(projected.x/.116+3.)),0,5);
    for(int i=max(0,column-1);i<=min(5,column+1);++i) {
        float x=(float(i)-2.5)*.116;
        vec3 pivot=vec3(x,.014,.017);
        if(i==3 || i==4) {
            bool start=i==3;
            bool down=contactors[i-3]>.5;
            housing(h,a,b,pivot,vec3(.074,.071,.014),vec2(0),vec4(0),gasket);
            housing(h,a,b,pivot+vec3(0,0,down?.003:.015),vec3(.052,.048,.019),
                    vec2(0),vec4(0),start?vec3(.09,.56,.39):vec3(.71,.08,.04));
            if(!start) {
                for(int k=-1;k<=1;k+=2)
                    housing(h,a,b,pivot+vec3(.033*k,0,.023),vec3(.007,.067,.025),vec2(0),vec4(0),alloy);
            }
        } else toggleBat(h,a,b,pivot,masters[min(i,3)]>.5,i==0?safety:vec3(.85,.82,.72));
    }
    for(int k=-1;k<=1;k+=2) {
        float x=k*.46;
        housing(h,a,b,vec3(x,0,.005),vec3(.184,.377,.012),vec2(0),vec4(0),gasket);
        housing(h,a,b,vec3(x,-.078,.016),vec3(.143,.094,.012),vec2(0),vec4(0),alloy);
        housing(h,a,b,vec3(x,-.078,.022),vec3(.128,.074,.009),vec2(0),vec4(0),
                mix(vec3(.4),vec3(1.45,1.38,1.19),cabinLight));
    }
    vec2 p=(a+h.t*b).xy;
    h.paint=panelColor(h);
    if(abs(abs(p.x)-.46)<.064 && abs(p.y-.07)<.057)
        h.paint=mix(alloy*.7,gasket,1.-smoothstep(.20,.35,length(fract(p*110.)-.5)));
    if(abs(abs(p.x)-.46)<.061 && abs(p.y+.078)<.034) h.paint*=.88+.12*fract(p.x*318.);
    h.normal=base*h.normal;
    distance=h.t;
    result=shadeCabin(h,r);
    if(h.pixel.x<0. && abs(p.x)<.35 && abs(p.y-.014)<.06)
        result+=h.paint*(.11+.26*max(0.,dot(h.normal,normalize(vec3(-.37,-1.,.48)))));
    return true;
}

// Tilt the light switches and service rockers down towards the pilot.
bool switchBank(vec3 o,vec3 r,out vec3 result,out float distance) {
    if(atSeat() && (r.y<.23 || r.z>-.16)) return roofConsole(o,r,result,distance);
    mat3 basis=mat3(vec3(1,0,0),normalize(vec3(0,1,1)),normalize(vec3(0,-1,1)));
    vec3 origin=(o-overhead.xyz)*basis,ray=r*basis;
    Panel h=noPanel();
    vec3 metal=vec3(.31,.36,.38),dark=vec3(.048,.055,.062);
    // Carry the bank into the roof liner with an extruded channel and end cheeks.
    housing(h,origin,ray,vec3(0,0,-.008),vec3(1.19,.285,.17),vec2(0),vec4(0),dark);
    for(int i=-1;i<=1;i+=2) {
        housing(h,origin,ray,vec3(i*.576,0,.016),vec3(.046,.30,.16),vec2(0),vec4(0),metal);
        housing(h,origin,ray,vec3(0,.131*i,.012),vec3(1.15,.019,.07),vec2(0),vec4(0),metal);
        housing(h,origin,ray,vec3(0,.13*i,.015),vec3(1.05,.004,.006),vec2(0),vec4(0),dark);
    }
    if(h.t>1.e5) return roofConsole(o,r,result,distance);
    float w=overhead.w;
    housing(h,origin,ray,vec3(0),vec3(960.*w,210.*w,.023),
            vec2(0),vec4(0,720,960,210),metal);
    vec3 p=origin-ray*(origin.z-.030)/(ray.z+1.e-8);
    float u=p.x/w+480.;
    int column=clamp(int(floor(u/100.)),0,5);
    if(u<680.) for(int i=max(0,column-1);i<=min(5,column+1);++i) {
        float x=(float(i)*100.-430.)*w;
        bool on=rockers[i/3][i%3]>.5;
        toggleBat(h,origin,ray,vec3(x,.005,.012),on,i==2?vec3(.96,.22,.07):enamel);
    }
    if(u>520.) for(int i=5;i<8;++i) {
        float x=(float(i)*120.-420.)*w;
        vec3 pivot=vec3(x,.006,.012);
        housing(h,origin,ray,vec3(x,.006,.009),vec3(.083,.081,.017),vec2(0),vec4(0),dark);
        if(i!=6) {
            for(int side=-1;side<=1;side+=2) {
                float dx=x+.047*side;
                vec3 top=vec3(dx,.033,.043),bottom=vec3(dx,-.024,.043);
                guardRail(h,origin,ray,vec3(dx,.047,.001),top);
                guardRail(h,origin,ray,top,bottom);
                guardRail(h,origin,ray,bottom,vec3(dx,-.038,.001));
            }
        }
        bool on=rockers[2][i-4]>.5;
        float angle=on?.36:-.36;
        mat3 hinge=mat3(vec3(1,0,0),vec3(0,cos(angle),sin(angle)),vec3(0,-sin(angle),cos(angle)));
        vec3 a=(origin-pivot)*hinge,b=ray*hinge;
        float t=h.t;
        // Recessed pivot, protruding paddle and three raised thumb ridges.
        vec3 cap=i==7?vec3(.74,.155,.039):vec3(.25,.285,.30);
        housing(h,a,b,vec3(0,0,.018),vec3(.061,.067,.029),vec2(0),vec4(0),cap);
        for(int k=-1;k<=1;++k)
            housing(h,a,b,vec3(0,.006*k,.020),vec3(.043,.0023,.003),vec2(0),vec4(0),dark);
        housing(h,a,b,vec3(0,-.022,.019),vec3(.032,.006,.002),vec2(0),vec4(0),
                on && contactors.z>.5?vec3(.14,1.,.68):dark);
        if(h.t<t) h.normal=hinge*h.normal;
    }
    h.paint=panelColor(h);
    h.normal=basis*h.normal;
    distance=h.t;
    result=shadeCabin(h,r);
    vec3 q=origin+h.t*ray;
    if(h.pixel.x>=0.) {
        vec2 pos=vec2(mod(h.pixel.x,120.)-60.,h.pixel.y-820.);
        if(h.pixel.x<600.) {
            pos.x=mod(h.pixel.x,100.)-50.;
            result*=.58+.42*smoothstep(15.,39.,length(pos-vec2(2.,5.)));
            return true;
        }
        float shade=length(max(abs(pos-vec2(5.,7.))-vec2(36.,34.),0.));
        result*=.48+.52*smoothstep(0.,13.,shade);
    } else {
        result+=vec3(.23,.24,.25)*max(0.,dot(h.normal,normalize(vec3(-.37,.23,1.))));
        result+=.017*hash(floor(q.xy*1600.));
    }
    return true;
}

// A tyre-shaped gear selector, with a through axle and two bright hubs.
void gearSelector(inout Panel h,vec3 o,vec3 r) {
    vec3 pivot=firstButton.xyz-vec3(0,.5*restUp.w,0);
    housing(h,o,r,pivot,vec3(.128,.112,.025),vec2(0),vec4(3,150,84,88),gasket);
    vec3 centre=pivot+vec3(.015,rockers[1].w>.5?.043:-.013,.048);
    for(int k=-1;k<=1;k+=2)
        guardRail(h,o,r,pivot+vec3(-.014+.004*k,0,0),centre+vec3(.004*k,0,0));
    vec3 d=o-centre;
    float a=max(1.e-8,dot(r.yz,r.yz)),b=dot(d.yz,r.yz);
    float disc=b*b-a*(dot(d.yz,d.yz)-.000529);
    if(disc<0.) return;
    float t=(-b-sqrt(disc))/a;
    vec3 q=d+t*r;
    if(t>0. && t<h.t && abs(q.x)<.023) {
        float rib=smoothstep(.001,.002,abs(mod(q.x+.0045,.009)-.0045));
        h=Panel(t,vec2(-1),mix(gasket,enamel,rib),normalize(vec3(0,q.yz)));
    }
    t=(-sign(r.x)*.023-d.x)/(r.x+1.e-8);
    float dist=length(d.yz+t*r.yz);
    if(t>0. && t<h.t && dist<.023) {
        vec3 paint=dist<.006?gasket:dist<.016?alloy*1.8:dist<.018?gasket:enamel;
        h=Panel(t,vec2(-1),paint,vec3(-sign(r.x),0,0));
    }
}

// The panel bank is fixed to the hull. Coordinates are metres from the
// pilot's eye in the resting view, before the pilot turns their head.
bool flightDeck(vec3 v,inout Panel hit) {
    if(atSeat() && (v.z>=0. || v.y>.18 || v.y<1.02*v.z)) return false;
    vec3 eyeLocal=cabinEye.xyz;
    if(!crosses(eyeLocal,v,vec3(.09,-.31,-.93),vec3(1.15,.45,.40))) return false;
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
    housing(hit,eyeLocal,v,vec3(-.612,.038,-.803),vec3(.326,.102,.126),vec2(.21,.05),
            vec4(108,292,268,79),rubber);
    // Hood placard, fuel gauge and phone cradle.
    housing(hit,eyeLocal,v,vec3(-.612,-.104,-.803),vec3(.326,.179,.143),vec2(.21,.05),
            vec4(111,376,239,124),shell);
    if(cabinEye.w>.5)
        housing(hit,eyeLocal,v,vec3(.34,-.148,-.86),vec3(.241,.113,.12),vec2(-.12,.04),
                vec4(771,425,161,75),rubber);
    if(!atSeat() || v.x>-.28*v.z) {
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
    if(!atSeat() || v.x>-.52*v.z) {
        housing(hit,eyeLocal,v,vec3(1.027,-.416,-.937),vec3(.348,.422,.27),vec2(0),vec4(0),shell);
        housing(hit,eyeLocal,v,vec3(1.027,-.461,-.932),vec3(.315,.298,.03),vec2(0),vec4(0),rubber);
        housing(hit,eyeLocal,v,vec3(1.027,-.461,-.928),vec3(.293,.274,.02),vec2(0),
                vec4(1124,402,150,136),shell);
    }
    vec3 size=vec3(gloveButton.w,firstButton.w,.025);
    if(!atSeat() || v.x>0.) {
        housing(hit,eyeLocal,v,gloveButton.xyz,size,vec2(0),vec4(632,356,132,58),rubber);
    }
    if(!atSeat() || v.x<.62*v.z) {
        housing(hit,eyeLocal,v,firstButton.xyz+vec3(0,-2.5*restUp.w,-.006),
                vec3(.148,.36,.035),vec2(0),vec4(0),rubber);
        gearSelector(hit,eyeLocal,v);
        for(int i=2;i<6;++i)
            housing(hit,eyeLocal,v,firstButton.xyz-vec3(0,float(i)*restUp.w,0),
                    size,vec2(0),vec4(3,150+i*48,84,40),rubber);
    }
    housing(hit,eyeLocal,v,vec3(-.235,-.058,-.90),vec3(.262,.074,.13),
            vec2(0),vec4(780,356,157,58),rubber);
    // Ship navigation and taxi display, bolted above the switch strip.
    housing(hit,eyeLocal,v,vec3(.053,-.025,-.885),vec3(.306,.136,.16),
            vec2(0),vec4(949,289,240,110),rubber);
    housing(hit,eyeLocal,v,stripCentre.xyz,vec3(stripArt.zw*stripCentre.w,.115),
            vec2(0),stripArt,rubber);
    if(hit.t>=1.e6) return false;
    vec3 face=panelColor(hit);
#ifdef VIEW_CABIN
    if(contactors.w>.5 && rearLens.w>.5 && all(lessThan(abs(hit.pixel-vec2(640,592)),vec2(104,57))))
        face=sternMonitor(hit.pixel);
#endif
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


#if defined(VIEW_CABIN) || defined(VIEW_DECK)
#ifdef VIEW_CABIN
layout(set=2,binding=2) uniform sampler2D freightCam;
#else
layout(set=2,binding=3) uniform sampler2D freightCam;
#endif

void freightMonitor(inout Panel hit,vec3 o,vec3 r) {
    vec3 c=freightScreen.xyz;
    if(!crosses(o,r,c-vec3(0,.46,0),vec3(.26,.69,.27))) return;
    Panel h=noPanel();
    housing(h,o,r,c-vec3(.092,.10,.027),vec3(.093,.14,.098),vec2(0),vec4(0),alloy);
    housing(h,o,r,c-vec3(.10,.63,0),vec3(.06,1.09,.07),vec2(0),vec4(0),gasket);
    cameraMonitor(h,o,r,c,c.xy/c.z,freightCam,freightScreen.w,bridge.w>.5,alloy,gasket);
    if(h.t>=hit.t) return;
    hit=h;
}

// Resolve the same instrument faces and moving controls from any point.
// The seat can hide a display when viewed from the cargo aisle.
bool cabinFittings(vec3 v,out vec3 colour,out float distance) {
    vec3 r=toShip(v);
    vec3 upper;
    float t;
    vec3 o=toShip(cabinEye.xyz);
    bool bank=crosses(o,r,vec3(0,.52,-.35),vec3(.62,.24,.42)) && switchBank(o,r,upper,t);
    Panel hit=noPanel();
    flightDeck(v,hit);
    projector(hit,o,r);
    freightMonitor(hit,o,r);
    vec3 centre=tabletCentre.xyz;
    if(crosses(o,r,centre-vec3(0,.46,0),vec3(.24,.69,.24))) {
        float previous=hit.t;
        vec2 tilt=centre.xy/centre.z;
        housing(hit,o,r,centre,vec3(tabletArt.zw*tabletCentre.w,.045),tilt,tabletArt,gasket);
        housing(hit,o,r,centre+vec3(.09,-.06,0),vec3(.14,.15,.10),tilt,vec4(0),alloy);
        housing(hit,o,r,centre+vec3(.10,-.60,.045),vec3(.09,1.1,.09),vec2(0),vec4(0),alloy);
        if(hit.t<previous) hit.paint=panelColor(hit);
    }
    if(r.y<0. && (!atSeat() || r.y<-.30)) seat(hit,o,r);
#ifdef VIEW_CABIN
    cabinDrinks(hit,o,r);
#endif
    if(bank && t<hit.t) {
        colour=upper;
        distance=t;
        return true;
    }
    distance=hit.t;
    if(hit.t>=1.e6) return false;
    colour=shadeCabin(hit,r);
    return true;
}
#endif
