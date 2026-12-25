// Office windows use a shallow recess with a desk plane in front of a
// partition. Only the control room needs a shared volume around corners.
const vec3 tungsten=vec3(1.,.76,.45), displayBlue=vec3(.24,.81,1.);
const vec3 graphite=vec3(.067,.082,.102);

vec3 office(vec2 uv,vec2 slope,float id,float time) {
    float seed=hash(vec2(id,7.));
    vec3 bulb=mix(tungsten,vec3(.71,.87,1.),step(.72,seed));
    vec2 wall=uv+slope*2.6;
    float lampOn=seed<.13?.17:.91;
    vec3 c=bulb*(.65+.28*wall.y);
    if(abs(wall.x)>1.48) c=bulb*.39;
    if(wall.y>.91) c=bulb*(.69+.71*step(.46,fract(wall.x*.9)));
    if(wall.y<-.62) c=graphite;
    if(wall.x<-.31 && wall.x>-1.14 && wall.y<.52) {
        c=bulb*(.32+.24*hash(vec2(floor(wall.x*11.),seed)));
        if(fract(wall.y*3.)<.107) c=graphite;
    }
    if(abs(wall.x-.56)<.37 && abs(wall.y-.23)<.28) c=displayBlue*.59;
    vec2 desk=uv+slope*.77;
    float offset=seed-.46+.074*sin(time*1.7+seed*53.);
    if(seed>.22 && seed<.71) {
        vec2 head=desk-vec2(offset,.03);
        if(length(head*vec2(1.,.87))<.125 || length((head+vec2(0,.36))*vec2(1.,.64))<.24)
            c=graphite;
    }
    vec2 monitor=uv+slope*.45;
    monitor.x+=seed-.27;
    if(seed>.16 && abs(monitor.x)<.31 && abs(monitor.y+.21)<.195) {
        c=graphite;
        if(length(monitor-vec2(.19,-.33))<.021) c=displayBlue;
    }
    if(monitor.y<-.43) c=graphite;
    return c*lampOn;
}

// Local metres from the floor centre. Trace only the rays that passed
// through a pane. Each window sees the same desks, people and walls.
vec3 roomEye,roomRay,roomInv,roomColor;
float roomDepth;
void roomBox(vec3 centre,vec3 extent,vec3 finish) {
    vec3 mid=(centre-roomEye)*roomInv,span=abs(roomInv)*extent;
    vec3 a=mid-span,b=mid+span;
    float t=max(a.x,max(a.y,a.z));
    if(t<=0. || t>=roomDepth || t>min(b.x,min(b.y,b.z))) return;
    roomDepth=t;
    roomColor=finish*(t==a.y?(roomRay.y<0.?1.22:.48):t==a.x?.76:1.);
}

// Rounded body parts. The long axis follows the segment between the joints.
void limb(vec3 a,vec3 b,float radius,vec3 finish) {
    vec3 axis=b-a;
    float size=length(axis);
    axis/=size;
    vec3 o=roomEye-.5*(a+b);
    float k=radius/(.5*size+radius)-1.;
    vec3 p=o+axis*(k*dot(o,axis));
    vec3 v=roomRay+axis*(k*dot(roomRay,axis));
    float invLen=1./dot(v,v);
    float t=-dot(p,v)*invLen;
    vec3 closest=p+v*t;
    float inside=radius*radius-dot(closest,closest);
    if(inside<=0.) return;
    t-=sqrt(inside*invLen);
    if(t<=0. || t>=roomDepth) return;
    vec3 n=p+v*t;
    n=normalize(n+axis*(k*dot(n,axis)));
    roomDepth=t;
    float rim=pow(1.-clamp(-dot(n,roomRay),0.,1.),3.);
    roomColor=finish*(.69+.41*n.y+.14*n.z)+tungsten*(.27*rim);
}

void headset(vec3 head,vec3 face,vec3 skin) {
    vec3 ears=vec3(face.z,0,-face.x);
    limb(head-vec3(0,.055,0),head+vec3(0,.042,0),.116,skin);
    limb(head+vec3(0,.084,0),head-face*.053+vec3(0,.035,0),.119,graphite*.56);
    limb(head+face*.10,head+face*.127-vec3(0,.018,0),.024,skin);
#ifdef VIEW_WAREHOUSE
    // Wraparound safety glasses are visible at the receiving counter.
    vec3 brow=head+face*.105+vec3(0,.019,0);
    limb(brow-ears*.075,brow+ears*.075,.034,graphite);
    limb(brow-ears*.072+face*.031,brow+ears*.072+face*.031,.007,vec3(.33,.55,.61));
#endif
    for(int i=-1;i<=1;i+=2) {
        vec3 ear=head+ears*(.112*i);
        limb(ear,ear+vec3(0,.036,0),.052,graphite);
        limb(ear+vec3(0,.035,0),head+vec3(0,.186,0),.02,graphite);
    }
    limb(head+ears*.144,head+face*.157-vec3(0,.071,0),.011,graphite);
}

void dispatcher(vec4 pose) {
    vec3 root=vec3(pose.x,.91+.037*pose.z*pose.z,-.12);
    vec3 face=vec3(pose.y,0,sqrt(max(0.,1.-pose.y*pose.y)));
    vec3 across=vec3(face.z,0,-face.x);
    vec3 vest=vec3(.99,.48,.054);
    vec3 suit=vec3(.078,.14,.185);
    vec3 skin=vec3(.69,.39,.24);
    vec3 chest=root+vec3(0,.42,0)+face*(pose.w*.072);
    for(int i=-1;i<=1;i+=2) {
        float side=float(i),swing=side*pose.z;
        vec3 hip=root+across*(side*.092);
        vec3 knee=hip+vec3(swing*.166,-.41,0)+face*.065;
        vec3 shoe=vec3(root.x+.30*swing,.073+.093*max(0.,swing*pose.y),root.z)+across*(side*.102);
        limb(hip,knee,.099,suit);
        limb(knee,shoe,.079,suit);
        limb(shoe,shoe+face*.137,.074,graphite);
        vec3 shoulder=chest+across*(side*.19);
        float reach=i==1?pose.w:0.;
        vec3 elbow=shoulder+vec3(-swing*.14,-.27+.12*reach,0)+face*(.26*reach);
        vec3 hand=elbow+face*(.12+.082*reach)+vec3(-swing*.147,-.24+.35*reach,0);
        limb(shoulder,elbow,.081,suit);
        limb(elbow,hand,.064,suit);
        limb(hand,hand+face*.043,.049,skin);
    }
    float previous=roomDepth;
    limb(root,chest,.192,vest);
    limb(root+vec3(0,.19,0),chest-vec3(0,.09,0),.202,vest);
    if(roomDepth<previous && abs(roomEye.y+roomDepth*roomRay.y-root.y-.164)<.038)
        roomColor=vec3(.84,.84,.71);
    limb(chest,chest+vec3(0,.193,0),.074,suit);
    headset(chest+vec3(0,.259,0)+face*.044,face,skin);
}

// The wall scope follows the ship in pad coordinates.
vec3 scope(vec2 uv,vec3 contact,float seconds) {
    vec2 p=uv*vec2(1.7,1.);
    float r=length(p);
    vec3 c=vec3(.025,.135,.17);
    if(r<.89) {
        if(abs(fract(r*3.4)-.5)<.038 || min(abs(p.x),abs(p.y))<.009) c=displayBlue*.51;
        float sweep=seconds*1.36;
        vec2 direction=vec2(cos(sweep),sin(sweep));
        c+=vec3(.1,.55,.39)*pow(max(0.,dot(p,direction)/max(.001,r)),50.);
        if(length(p-contact.xz*.007)<.063) c=vec3(1.5,.81,.15);
    } else if(abs(p.x)>1.05 && abs(p.y)<.84) {
        float line=floor(p.y*8.);
        if(fract(p.y*8.)<.41 && abs(p.x)<1.2+.41*hash(vec2(line,8.)))
            c=line==1.?amber:displayBlue;
    }
    return c;
}

void consoleDesk(float side,float seconds) {
    vec3 centre=vec3(side*1.5,0,1.76);
    vec3 q=(centre+vec3(0,.86,.34)-roomEye)*roomInv;
    vec3 span=vec3(1.24,1.,1.39)*abs(roomInv);
    vec3 a=q-span,b=q+span;
    if(max(a.x,max(a.y,a.z))>min(roomDepth,min(b.x,min(b.y,b.z)))) return;
    vec3 seat=centre+vec3(0,.60,-.24);
    roomBox(seat,vec3(.31,.093,.33),graphite);
    roomBox(seat-vec3(0,-.29,.31),vec3(.31,.39,.063),graphite);
    roomBox(seat-vec3(0,.31,0),vec3(.08,.28,.08),graphite);
    roomBox(seat-vec3(0,.56,0),vec3(.29,.04,.28),graphite);
    roomBox(centre+vec3(0,.77,.77),vec3(1.16,.061,.46),vec3(.48,.38,.28));
    roomBox(centre+vec3(0,.37,.93),vec3(1.10,.37,.16),vec3(.15,.20,.23));
    float nod=sin(seconds*1.17+side)*.034;
    vec3 chest=seat+vec3(.04*side,.47,.14+nod);
    vec3 suit=side<0.?vec3(.15,.32,.39):vec3(.47,.22,.115);
    limb(seat+vec3(0,.14,0),chest,.206,suit);
    vec3 skin=side<0.?vec3(.82,.53,.33):vec3(.46,.26,.16);
    limb(chest,chest+vec3(0,.20,.04),.084,skin);
    float glance=.68*sin(seconds*.92+side*1.8);
    headset(chest+vec3(0,.31+nod*.51,.064),vec3(sin(glance),0,cos(glance)),skin);
    for(int i=-1;i<=1;i+=2) {
        float k=float(i);
        vec3 hip=seat+vec3(k*.12,.15,.08);
        vec3 knee=hip+vec3(k*.035,-.139,.393);
        vec3 shoe=knee+vec3(0,-.52,.092);
        limb(hip,knee,.096,graphite);
        limb(knee,shoe,.079,graphite);
        limb(shoe,shoe+vec3(0,0,.143),.082,graphite*.62);
        vec3 elbow=chest+vec3(k*.24,-.18,.16);
        vec3 hand=elbow+vec3(-k*.062,.06+.014*sin(seconds*5.+k),.29);
        limb(chest+vec3(k*.175,.052,0),elbow,.089,suit);
        limb(elbow,hand,.063,suit);
        limb(hand,hand+vec3(0,0,.053),.047,skin);
        vec3 monitor=centre+vec3(.455*k,1.065,.89);
        roomBox(monitor,vec3(.398,.17,.042),graphite);
        roomBox(monitor-vec3(0,.19,0),vec3(.068,.19,.052),graphite);
        roomBox(monitor-vec3(0,0,.045),vec3(.374,.15,.007),displayBlue);
        roomBox(monitor+vec3(.19,-.125,.044),vec3(.12,.012,.005),displayBlue*.74);
        roomBox(monitor+vec3(-.24,.094,.043),vec3(.082,.023,.005),vec3(.45,.51,.51));
    }
    roomBox(centre+vec3(side*.974,.927,.80),vec3(.068,.096,.07),tungsten);
    roomBox(centre+vec3(side*.974,1.02,.80),vec3(.075,.022,.077),graphite);
}

vec3 controlRoom(vec3 hit,vec3 d,bool second,float seconds,vec3 beyond) {
    roomEye=hit-vec3(0,7.48,0);
    roomRay=d;
    roomInv=1./(d+vec3(1.e-8));
    vec3 leave=(vec3(0,1.78,0)-roomEye)*roomInv+vec3(4.,1.78,4.)*abs(roomInv);
    roomDepth=min(leave.x,min(leave.y,leave.z));
    vec3 p=roomEye+roomDepth*d;
    if(roomDepth==leave.y) {
        vec2 tile=abs(fract(p.xz)-.5);
        float edge=max(tile.x,tile.y);
        bool ceiling=d.y>0.;
        roomColor=ceiling?vec3(.71,.61,.47):vec3(.22,.24,.24);
        if(edge>.48) roomColor*=.63;
        if(ceiling) {
            float strip=abs(mod(p.z+1.,2.)-1.);
            if(strip<.16 && abs(p.x)<3.56) roomColor=tungsten*(strip<.127?1.68:.49);
            if(abs(p.x)>3.77) roomColor*=.27;
        } else {
            if(abs(abs(p.z-.05)-.78)<.028) roomColor=amber;
            roomColor*=1.-.65*exp(-abs(p.z-2.2)*1.25);
        }
    } else {
        float across=roomDepth==leave.x?p.z:p.x;
        float post=abs(fract(across/1.88+.5)-.5);
        roomColor=tungsten*(.67+.33*smoothstep(1.,3.5,p.y));
        if(p.y<.86) roomColor=vec3(.22,.21,.19);
        if(abs(p.y-.9)<.05) roomColor=amber;
        if(post<.04) roomColor*=.34;
        if(abs(p.y-3.18)<.062) roomColor=tungsten*1.43;
        if(abs(p.y-2.76)<.16 && abs(across)<2.6)
            roomColor=fract(across*7.)>.33?graphite:vec3(.34,.32,.30);
        // The three glazed faces share an opening on both sides. The
        // fourth face carries the lift and the traffic displays.
        if(p.z> -3.999 && abs(p.y-1.72)<1.26 && abs(across)<3.76 && post>.048) {
            float bounce=.25+.24*pow(abs(p.y-1.72)*.79,3.);
            roomColor=beyond*vec3(.45,.53,.62)+tungsten*bounce+vec3(.04,.083,.126);
        }
        if(roomDepth==leave.z && p.z<0.) {
            if(abs(p.x)<.86 && p.y<2.49) {
                roomColor=abs(p.x)<.76 && p.y<2.4?vec3(.31,.36,.39):graphite;
                if(abs(p.x)<.035 || abs(p.y-1.71)<.275 && abs(p.x)<.51) roomColor=graphite;
            }
            if(abs(p.x)<.36 && abs(p.y-2.67)<.094) roomColor=vec3(.27,1.25,.74);
            if(abs(abs(p.x)-2.28)<1.19 && abs(p.y-1.88)<.73)
                roomColor=scope(vec2(abs(p.x)-2.28,p.y-1.88)/vec2(1.19,.73),towers[second?3:1].xyz,seconds);
        }
    }
    for(int i=-1;i<=1;i+=2) {
        float side=float(i);
        consoleDesk(side,seconds);
        // Side terminals, equipment racks and the lit cable channel overhead.
        roomBox(vec3(side*3.26,.94,-.12),vec3(.186,.94,.42),vec3(.22,.26,.28));
        roomBox(vec3(side*3.067,1.49,-.12),vec3(.026,.36,.32),displayBlue);
        roomBox(vec3(side*3.25,.50,-2.32),vec3(.46,.5,1.26),vec3(.37,.32,.27));
        roomBox(vec3(side*3.25,1.,-2.32),vec3(.49,.046,1.30),graphite);
        roomBox(vec3(side*3.51,3.19,0),vec3(.14,.11,3.98),tungsten);
    }
    if(towers[second?3:1].w>.5) dispatcher(towers[second?2:0]);
    // Warm spill from the overhead strips and cool light at the consoles.
    vec3 point=roomEye+d*roomDepth;
    vec3 screenGap=vec3(abs(point.x)-1.5,point.y-1.16,point.z-2.51);
    float glow=exp(-2.7*dot(screenGap,screenGap));
    roomColor+=vec3(.034,.17,.24)*glow;
    return roomColor*(.83+.17*smoothstep(.4,2.8,point.y));
}

vec3 depotWindow(vec3 hit,vec3 d,vec3 normal,float distance,bool tower,bool second,vec3 casing,vec3 beyond,float day) {
    float x=normal.z!=0.?hit.x:hit.z;
    float y=hit.y;
    float facing=abs(dot(d,normal));
    float seconds=weather.x+(second?5.29:0.);
    bool control=tower && y>7.7;
    if(control && normal.z<0.) {
        vec2 grille=abs(vec2(abs(x)-2.26,y-9.20));
        if(grille.x<1.14 && grille.y<.74) return graphite*(.45+day)*(.54+fract(y*9.));
        return casing;
    }
    float pitch=control?1.88:2.48;
    vec2 uv=vec2(mod(x,pitch)-.5*pitch,y-(control?9.20:3.41));
    vec2 opening=control?vec2(.85,1.26):vec2(.95,.68);
    vec2 border=opening-abs(uv);
    float gap=min(border.x,border.y);
    if(gap<-.09 || tower && abs(x)>3.78) return casing;
    if(gap<.0) return graphite*(.54+day)+.06*step(-.035,gap);
    float detail=1.-smoothstep(125.,220.,distance/max(.9,console.x*720./viewY.w));
    float id=floor(x/pitch)+17.*float(second)+normal.x*41.+normal.z*12.;
    vec3 glow=tungsten*(control?.76:.36+.39*hash(vec2(id,2.)));
    if(detail>0.) {
        vec3 room;
        if(control) room=controlRoom(hit,d,second,seconds,beyond);
        else {
            vec2 slope=vec2(normal.z!=0.?d.x:d.z,d.y)/max(.02,facing);
            room=office(uv,slope,id,seconds);
        }
        glow=mix(glow,room,detail);
    }
    float fresnel=.09+.78*pow(1.-facing,4.);
    vec3 reflection=mix(vec3(.028,.062,.11),vec3(.27,.34,.44),day*(1.-smoothstep(-.28,.1,d.y)));
    float rim=exp(-gap*16.);
    if(control && abs(uv.y-.19)<.028 && abs(uv.x)<.74 && fract(uv.x*5.)<.31)
        glow=mix(glow,vec3(.61,.73,.75),.42);
    return mix(glow*vec3(.94,.97,1.),reflection,fresnel)+vec3(.09,.14,.17)*rim;
}
