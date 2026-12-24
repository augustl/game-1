// From camera space to the instrument bank, then to the level ship frame.
// In ship space the origin is the resting eye. The nose points along -Z.
vec3 toCabin(vec3 v) {
    vec3 q=-cabin.xyz;
    return v+2.*cross(q,cross(q,v)+cabin.w*v);
}
vec3 toShip(vec3 v) {
    return vec3(v.x,mat2(restUp.y,restUp.z,-restUp.z,restUp.y)*v.yz);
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

// Side stick on the right armrest. Rotate the ray into the grip's frame
// around the gimbal so the shaft, thumb rest and hat move together.
bool sideStick(vec3 v,inout Panel grip) {
    if(v.x<.22 || v.y>-.16 || v.z>-.08) return false;
    vec3 o=toShip(cabinEye.xyz),r=toShip(v);
    vec3 pivot=vec3(.423,-.547,-.381);
    vec3 plastic=vec3(.12,.147,.16);
    mounted(grip,upright,o,r,vec3(.407,-.304,-.552),vec3(.168,.302,.171),
            vec2(0),alloy*.66);
    mounted(grip,upright,o,r,pivot.xzy,vec3(.121,.115,.018),vec2(0),gasket);
    vec3 y=normalize(vec3(.31*stick.x,1.,-.27*stick.y));
    vec3 x=normalize(cross(y,vec3(-.56,0,.83)));
    mat3 basis=mat3(x,y,cross(x,y));
    float armrest=grip.t;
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
    if(grip.t>1.) { grip=noPanel(); return false; }
    if(grip.t<armrest) grip.normal=basis*grip.normal;
    return true;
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
        e=min(min(x,1.21-x),min(bow,1.75*(1.49+p.y)));
        along=(e==x || e==1.21-x)?p.z:p.x;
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
    vec2 screen=gl_FragCoord.xy/vec2(viewX.w,viewY.w);
    vec3 sky=textureLod(atmosphere,screen+vec2(.074,-.15)*normal,0.).rgb;
    vec3 drop=c*(.44-.15*normal.y)+sky*.48+vec3(.12,.16,.21)*max(0.,-normal.y);
    float daylight=.22+.78*smoothstep(-.14,.22,dot(normalize(eye.xyz),sun));
    return mix(c,drop,lens*strength)+strength*(glint*daylight*.93-c*.42*rim);
}

vec3 canopy(vec3 world,vec3 p,Skin h,vec3 ray,vec3 light,out bool glass) {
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
    return c;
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

// Pair of recessed cup wells in the left armrest.
void cupTray(inout Panel hit,vec3 o,vec3 r) {
    if(r.y>=0. || r.x>=0.) return;
    float t=(-.52-o.y)/r.y;
    if(t>hit.t+.001) return;
    vec3 p=o+r*t;
    vec2 q=p.xz-vec2(-.445,-.035);
    if(plate(q,vec2(.099,.265),.026)>0.) return;
    vec3 c=seam(alloy*.83,plate(q,vec2(.086,.248),.022));
    vec2 cup=vec2(q.x,abs(q.y+.057)-.078);
    float d=length(cup);
    c=mix(c,vec3(.29,.19,.108),.43*stripe(d-.073,.002,.003)*noise(q*138.));
    if(d<.067) c=gasket;
    if(d<.061) c=alloy+.15-3.*cup.x;
    if(d<.054) c=gasket*(1.8-14.*cup.x);
    if(d<.048 && length(cup-r.xz*.032)<.043) c=gasket*.42;
    hit=Panel(t,vec2(-1),c,vec3(0,1,0));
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

void seat(inout Panel seatHit,vec3 o,vec3 r) {
    if(r.y>-.35 || r.z<.63*r.y) return;
    float previous=seatHit.t;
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
    mounted(seatHit,upright,o,r,vec3(.365,.01,-.52),vec3(.106,.412,.23),
            vec2(0),alloy*.47);
    if(seatHit.t==previous) return;
    vec3 hit=o+r*seatHit.t;
    vec3 c=seatHit.paint;
    if(abs(hit.y+.72)<.0001) c=upholstery(hit.xz-vec2(0,.054),vec2(.295,.216),false);
    if(abs(hit.z-.242-.16*(hit.y+.51))<.0001)
        c=upholstery(hit.xy+vec2(0,.51),vec2(.30,.29),true);
    seatHit.paint=c;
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
    if(blocksLight(p,d,vec3(0,-.5,.29),vec3(.31,.29,.06))) return 0.;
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
    float distance=eye.w/slope;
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
        outside*=mix(vec3(1.,.51,.32),vec3(1.),smoothstep(-.03,.29,elevation));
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
    if(eye.w<65. && systems.x+systems.y+dot(signals,vec4(1))>0.) {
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
    bool screen=uv.y>500. && uv.x<1110.;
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
    return lit;
}

vec3 cockpit(vec3 world,vec3 v) {
    vec3 o=toShip(cabinEye.xyz),r=toShip(v);
    vec3 light=shipDirection(normalize(sun))*localUp.w*shipLight.x;
    Skin h=hull(o,r);
    vec3 p=o+h.t*r;
    vec3 c;
    bool glass=false;
    if(h.part<=chin) c=canopy(world,p,h,r,light,glass);
    else {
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
    Panel hit=Panel(h.t,vec2(-1),c,glass?vec3(0):-h.normal);
    if(r.z>0.) {
        float previous=hit.t;
        vec3 flip=vec3(-1,1,-1);
        housing(hit,o*flip,r*flip,vec3(0,-.48,-1.51),vec3(.108,.108,.06),vec2(0),vec4(0),alloy);
        housing(hit,o*flip,r*flip,vec3(0,-.48,-1.46),vec3(.066,.315,.051),vec2(0),vec4(0),safety);
        if(hit.t<previous) hit.normal*=flip;
    }
    if(r.y<-.30) {
        // The armrest and dashboard supports are level with the deck.
        housing(hit,o,r,vec3(-.445,-.65,.23),vec3(.198,.26,.53),vec2(0),vec4(0),alloy*.64);
        housing(hit,o,r,vec3(-.445,-1.11,.11),vec3(.12,.82,.24),vec2(0),vec4(0),gasket*2.);
        for(int k=-1;k<=1;k+=2)
            housing(hit,o,r,vec3(1.22*k,-1.04,-.74),vec3(.48,.16,.34),vec2(0),vec4(0),alloy*.78);
        cupTray(hit,o,r);
        seat(hit,o,r);
    }
    return shadeCabin(hit,r);
}

// The panel bank is fixed to the hull. Coordinates are metres from the
// pilot's eye in the resting view, before the pilot turns their head.
bool flightDeck(vec3 v,inout Panel hit) {
    if(v.z>=0. || v.y>.04 || v.y<1.02*v.z) return false;
    vec3 eyeLocal=cabinEye.xyz;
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
    // Hood placard, fuel gauge and phone cradle.
    housing(hit,eyeLocal,v,vec3(-.612,-.104,-.803),vec3(.326,.179,.143),vec2(.21,.05),
            vec4(111,376,239,124),shell);
    if(cabinEye.w>.5)
        housing(hit,eyeLocal,v,vec3(.34,-.148,-.86),vec3(.241,.113,.12),vec2(-.12,.04),
                vec4(771,425,161,75),rubber);
    if(v.x>-.28*v.z) {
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
    if(v.x>-.52*v.z) {
        housing(hit,eyeLocal,v,vec3(1.027,-.416,-.937),vec3(.348,.422,.27),vec2(0),vec4(0),shell);
        housing(hit,eyeLocal,v,vec3(1.027,-.461,-.932),vec3(.315,.298,.03),vec2(0),vec4(0),rubber);
        housing(hit,eyeLocal,v,vec3(1.027,-.461,-.928),vec3(.293,.274,.02),vec2(0),
                vec4(1124,402,150,136),shell);
    }
    vec3 size=vec3(gloveButton.w,firstButton.w,.025);
    if(v.x>0.) {
        housing(hit,eyeLocal,v,gloveButton.xyz,size,vec2(0),vec4(632,356,132,58),rubber);
    }
    if(v.x<.62*v.z) {
        housing(hit,eyeLocal,v,firstButton.xyz+vec3(0,-2.5*restUp.w,-.006),
                vec3(.148,.36,.035),vec2(0),vec4(0),rubber);
        for(int i=0;i<6;++i)
            housing(hit,eyeLocal,v,firstButton.xyz-vec3(0,float(i)*restUp.w,0),
                    size,vec2(0),vec4(3,150+i*48,84,40),rubber);
    }
    housing(hit,eyeLocal,v,vec3(-.235,-.058,-.90),vec3(.262,.074,.13),
            vec2(0),vec4(780,356,157,58),rubber);
    housing(hit,eyeLocal,v,selector.xyz-vec3(0,0,.011),vec3(.18,.082,.13),
            vec2(0),vec4(0),rubber);
    housing(hit,eyeLocal,v,selector.xyz,vec3(vec2(112,48)*stripCentre.w,.022),
            vec2(selector.w,0),vec4(3,440,112,48),shell);
    housing(hit,eyeLocal,v,stripCentre.xyz,vec3(stripArt.zw*stripCentre.w,.115),
            vec2(0),stripArt,rubber);
    if(hit.t>=1.e6) return false;
    vec3 face=panelColor(hit);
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
