// Central continues behind the warehouse, in the same metre coordinates.
// Test groups first so a view down the street can skip most interiors.
const vec3 ivory=vec3(.81,.77,.64), oak=vec3(.63,.315,.137), navy=vec3(.035,.105,.172);
const vec3 coral=vec3(.88,.24,.094), ice=vec3(.09,.48,.74), leaf=vec3(.25,.57,.22);
const vec3 warmBulb=vec3(1.6,1.24,.78);

// Keep the signed faces separate from the warehouse's corrugated panels.
bool block(vec3 p,vec3 size,vec3 c) {
    vec3 m=(p-ro)*inv,span=size*abs(inv);
    vec3 a=m-span,b=m+span;
    float t=max(a.x,max(a.y,a.z));
    if(t<.001 || t>=scene.t || t>min(b.x,min(b.y,b.z))) return false;
    scene=Hit(t,c,-sign(dir)*step(vec3(t),a));
    return true;
}

void labelAt(vec3 centre,vec3 size,int id) {
    if(!block(centre,size,navy)) return;
    vec3 n=scene.n;
    if((size.z<size.x?abs(n.z):abs(n.x))<.5) return;
    vec3 p=(ro+dir*scene.t-centre)/size;
    vec2 st=.5+.5*vec2(n.z*p.x-n.x*p.z,-p.y);
    vec4 art=vec4(320*(id%3),720+36*(id/3),320,36);
    // Use a narrower crop for key caps than for wide overhead signs.
    if(id==3 || id==4) st.x=.5+(st.x-.5)*.46;
    if(id==8 || id==9 || id==15 || id==21) st.x=.5+(st.x-.5)*.76;
    scene.c=printAt(st,art);
}
void shopLabel(float z,float y,float w,float h,int id) {
    labelAt(vec3(4.76,y,z),vec3(.04,h,w),id);
}

void planter(vec3 p,float size) {
    if(!inRay(p+vec3(0,.5*size,0),vec3(.51,.7,.51)*size)) return;
    block(p+vec3(0,.19,0)*size,vec3(.25,.19,.25)*size,ivory);
    block(p+vec3(0,.37,0)*size,vec3(.27,.041,.27)*size,oak);
    for(int i=0;i<8;i++) {
        float a=2.4*float(i);
        float h=.14+.10*(1.+sin(a*3.));
        vec3 q=p+size*vec3(.21*sin(a),.38+h,.21*cos(a));
        block(q,size*vec3(.067,h,.069),leaf*(.66+.33*sin(a)));
    }
}

void mealTray(vec3 p,float kind) {
    block(p,vec3(.112,.035,.081),ivory);
    block(p+vec3(0,.037,0),vec3(.12,.012,.088),white);
    block(p+vec3(0,.05,0),vec3(.106,.005,.074),kind==1.?leaf:coral);
    block(p+vec3(-.044,.056,0),vec3(.031,.003,.041),ivory);
    block(p+vec3(.041,.056,-.02),vec3(.036,.003,.007),navy);
    block(p+vec3(.041,.056,.009),vec3(.036,.003,.007),navy);
}

// The private flat has a lower ceiling, warm lamps and a small galley.
void apartment() {
    block(vec3(0,3.26,77),vec3(3.8,.085,4.),ivory);
    block(vec3(0,1.6,81.1),vec3(3.8,1.6,.1),steel);
    for(int k=-1;k<=1;k+=2) {
        block(vec3(3.9*k,1.6,77),vec3(.1,1.6,4.),ivory);
        block(vec3(3.74*k,.09,77),vec3(.07,.09,4.),oak);
        block(vec3(1.9*k,3.14,77),vec3(.06,.04,3.2),transit.w>.5?warmBulb:steel);
    }
    block(vec3(0,.009,77),vec3(1.66,.009,2.27),vec3(.16,.33,.36));
    for(int k=-1;k<=1;k+=2)
        block(vec3(0,.021,77.+1.96*k),vec3(1.66,.005,.048),ivory);
    // Folded duvet, pillow, storage drawers and shelf above the bunk.
    block(vec3(-2.98,.245,76.3),vec3(.8,.245,1.46),oak);
    block(vec3(-2.96,.60,76.3),vec3(.79,.12,1.45),ivory);
    block(vec3(-2.94,.735,76.55),vec3(.78,.11,1.08),teal);
    block(vec3(-2.92,.808,75.5),vec3(.8,.08,.185),ice);
    block(vec3(-3.,.825,75.17),vec3(.55,.116,.25),white);
    for(int i=0;i<3;i++) {
        block(vec3(-2.17,.25,75.36+.94*i),vec3(.023,.185,.44),navy);
        block(vec3(-2.14,.32,75.36+.94*i),vec3(.023,.018,.113),steel);
    }
    block(vec3(-3.51,1.88,76.2),vec3(.29,.057,1.42),oak);
    block(vec3(-3.46,1.81,76.2),vec3(.15,.024,1.16),transit.w>.5?warmBulb:navy);
    for(int i=0;i<8;i++) block(vec3(-3.54,2.08,75.14+.09*i),vec3(.13,.18,.04),i%2==0?teal:coral);
    block(vec3(-3.19,1.22,74.10),vec3(.59,1.22,.75),steel);
    for(int k=-1;k<=1;k+=2) {
        block(vec3(-2.58,1.23,74.10+.36*k),vec3(.04,1.16,.34),navy);
        block(vec3(-2.52,1.34,74.10+.12*k),vec3(.031,.134,.027),ivory);
    }
    planter(vec3(-2.92,0,79.47),1.48);
    block(vec3(3.32,.47,76.91),vec3(.46,.47,2.46),teal);
    block(vec3(3.28,.97,76.91),vec3(.53,.047,2.48),ivory);
    for(int i=0;i<5;++i) {
        float z=75.+.95*i;
        block(vec3(3.45,2.35,z),vec3(.33,.42,.46),oak);
        block(vec3(3.08,2.05,z),vec3(.04,.022,.24),navy);
        block(vec3(2.82,.64,z),vec3(.05,.21,.45),steel);
        block(vec3(2.76,.73,z),vec3(.026,.02,.19),ivory);
    }
    block(vec3(3.20,1.37,75.25),vec3(.34,.36,.48),navy);
    block(vec3(2.84,1.42,75.25),vec3(.025,.22,.32),dark);
    block(vec3(2.80,1.13,75.25),vec3(.022,.022,.13),green);
    block(vec3(3.25,1.032,77.15),vec3(.35,.018,.48),steel);
    block(vec3(3.59,1.19,77.15),vec3(.03,.18,.03),white);
    block(vec3(3.44,1.37,77.15),vec3(.17,.03,.03),white);
    for(int i=0;i<4;i++) block(vec3(3.15,1.18,78.+.24*i),vec3(.1,.17,.09),i%2==0?orange:ice);
    // Writing desk below the pressure window.
    block(vec3(.2,.79,80.65),vec3(1.15,.048,.34),oak);
    block(vec3(.24,.85,80.63),vec3(.32,.01,.19),teal);
    if(shops.w>.5) mealTray(vec3(.24,.895,80.63),shops.w);
    for(int k=-1;k<=1;k+=2) {
        block(vec3(.2+k*.96,.38,80.65),vec3(.04,.38,.31),steel);
        block(vec3(.24,.861,80.63+k*.157),vec3(.32,.002,.009),ivory);
    }
    // A refurbished office PC, with a keyboard and speakers under the screen.
    if(inRay(vec3(-.48,1.18,80.59),vec3(.47,.36,.30))) {
        vec3 shell=vec3(.28,.292,.27);
        block(vec3(-.48,.866,80.67),vec3(.35,.028,.125),navy);
        block(vec3(-.48,.98,80.69),vec3(.073,.15,.055),steel);
        block(vec3(-.48,1.23,80.67),vec3(.43,.273,.058),shell);
        block(vec3(-.48,1.245,80.609),vec3(.413,.238,.006),navy);
        block(vec3(-.48,1.245,80.602),vec3(.40,.225,.002),dark);
        block(vec3(-.84,.983,80.608),vec3(.013,.005,.006),vec3(.3,1.3,.55));
        for(int i=0;i<12;i++)
            block(vec3(-.27+.014*i,.984,80.609),vec3(.003,.011,.005),dark);
        block(vec3(-.48,.856,80.45),vec3(.29,.018,.097),shell);
        for(int j=0;j<5;j++) {
            block(vec3(-.48,.88,80.38+.033*j),vec3(j==0?.12:.267,.009,.013),navy);
        }
        block(vec3(-.73,.892,80.51),vec3(.021,.009,.014),coral);
        block(vec3(-.86,.864,80.45),vec3(.044,.026,.072),ivory);
    }
    planter(vec3(1.,.84,80.66),.56);
    block(vec3(0,1.92,80.96),vec3(2.24,.91,.06),navy);
    block(vec3(0,1.92,80.87),vec3(2.08,.77,.04),vec3(.012,.025,.05));
    block(vec3(0,1.92,80.81),vec3(.043,.77,.04),steel);
    // A few instant prints and a pinboard beside the galley.
    block(vec3(2.76,1.57,73.17),vec3(.66,.48,.046),oak);
    for(int i=0;i<3;i++) {
        float x=2.39+.37*i,h=1.63-.12*float(i%2);
        block(vec3(x,h,73.23),vec3(.15,.207,.017),ivory);
        block(vec3(x,h+.038,73.25),vec3(.132,.124,.007),i==1?teal:navy);
        block(vec3(x,h+.178,73.26),vec3(.024,.025,.02),coral);
        block(vec3(x+.05,h+.08,73.26),vec3(.033,.034,.01),gold);
        block(vec3(x-.03,h-.024,73.26),vec3(.10,.034,.01),steel);
    }
    block(vec3(-1.71,1.4,73.18),vec3(.43,.068,.059),oak);
    for(int i=0;i<3;i++)
        block(vec3(-1.97+.26*i,1.39,73.258),vec3(.028,.062,.061),gold);
    block(vec3(-1.97,1.,73.28),vec3(.094,.397,.055),ice);
    block(vec3(-1.97,.87,73.34),vec3(.095,.027,.015),ivory);
}

// A suspended local car. Both stops have sliding platform gates.
void localLine() {
    float z=transit.x;
    block(vec3(-5.68,.001,47),vec3(1.46,.003,26.),dark);
    block(vec3(-5.67,3.5,47),vec3(.23,.26,26.),steel);
    block(vec3(-5.67,3.21,47),vec3(.34,.05,26.),gold);
    block(vec3(-4.2,2.91,47),vec3(.087,.27,26.),navy);
    for(int k=-1;k<=1;k+=2) {
        float stop=47.+19.*k;
        if(inRay(vec3(-4.2,1.84,stop),vec3(.34,1.85,2.51))) {
            float gap=abs(z-stop)<.01?transit.y:0.;
            for(int i=-1;i<=1;i+=2) {
                float gate=stop+i*(.57+1.14*gap);
                block(vec3(-4.2,1.27,stop+1.25*i),vec3(.16,1.27,.11),ice);
                block(vec3(-4.14,.52,gate),vec3(.059,.52,.57),steel);
                block(vec3(-4.14,1.81,gate-.52*i),vec3(.059,.79,.041),gold);
                block(vec3(-4.14,1.21,gate),vec3(.058,.032,.57),gold);
            }
            block(vec3(-4.12,2.6,stop),vec3(.18,.045,1.14),gap>.95?green:red);
            labelAt(vec3(-3.99,2.95,stop),vec3(.059,.232,1.88),k==1?5:6);
        }
    }
    for(int i=0;i<3;i++) {
        float span=i==1?17.84:2.93;
        float centre=47.+(i-1)*23.07;
        block(vec3(-4.2,.54,centre),vec3(.083,.54,span),navy);
        block(vec3(-4.2,1.1,centre),vec3(.09,.045,span),ice);
    }
    if(!inRay(vec3(-5.75,1.62,z),vec3(1.59,1.85,2.98))) return;
    block(vec3(-5.76,3.,z),vec3(.31,.19,.51),steel);
    block(vec3(-5.76,2.69,z),vec3(1.53,.13,2.88),ice);
    block(vec3(-5.76,2.53,z),vec3(.72,.032,2.41),light);
    block(vec3(-5.76,-.066,z),vec3(1.55,.08,2.87),steel);
    block(vec3(-7.21,1.27,z),vec3(.08,1.27,2.79),white);
    block(vec3(-6.9,.245,z),vec3(.272,.245,2.53),ice);
    block(vec3(-7.,.79,z),vec3(.13,.29,2.53),teal);
    for(int k=-1;k<=1;k+=2) {
        block(vec3(-5.76,.52,z+k*2.73),vec3(1.48,.52,.10),ice);
        block(vec3(-5.76,2.32,z+k*2.73),vec3(1.48,.33,.10),navy);
        labelAt(vec3(-5.76,2.29,z+k*2.61),vec3(.94,.135,.02),28);
        block(vec3(-4.39,.53,z+1.94*k),vec3(.09,.53,.8),ice);
        block(vec3(-4.39,1.27,z+2.65*k),vec3(.09,1.27,.09),navy);
        float door=z+k*(.57+1.14*transit.y);
        block(vec3(-4.38,.54,door),vec3(.051,.54,.57),ice);
        block(vec3(-4.38,2.34,door),vec3(.051,.19,.57),ivory);
        block(vec3(-4.38,1.61,door-.52*k),vec3(.051,.54,.05),gold);
        block(vec3(-4.38,1.24,door),vec3(.051,.032,.57),ivory);
        block(vec3(-4.62,1.27,z+1.52*k),vec3(.038,1.27,.038),gold);
        block(vec3(-5.76,2.91,z+1.7*k),vec3(.46,.26,.39),dark);
    }
}

// The dealer keeps a rotating sales model on a powered turntable.
void demonstrator() {
    vec3 origin=ro,ray=dir;
    vec3 p=ro-vec3(5.76,1.88,47.76);
    mat2 spin=yaw(handling.x*.39);
    p.xz=spin*p.xz;
    vec3 d=dir;
    d.xz=spin*d.xz;
    frame(p,d);
    float last=scene.t;
    float len=shops.x==1.?.45:shops.x==2.?.85:.65;
    vec3 trim=shops.x==1.?coral:shops.x==2.?teal:gold;
    box(vec3(0,0,.12),vec3(.32,.26,len),white*.77,6);
    for(int i=0;i<4;i++)
        block(vec3(0,0,(float(i)*.4-.4)*len+.12),vec3(.323,.265,.016),steel);
    block(vec3(0,.192,-len-.09),vec3(.31,.02,.07),navy);
    block(vec3(0,.018,-len+.055),vec3(.345,.22,.21),trim);
    block(vec3(0,.07,-len-.10),vec3(.33,.104,.076),navy);
    if(shops.x>1.5) block(vec3(0,.29,-.29),vec3(.322,.089,.3),teal);
    for(int i=-1;i<=1;i+=2) {
        float x=float(i);
        block(vec3(.34*x,.015,.15),vec3(.02,.065,len-.07),trim);
        block(vec3(.49*x,-.07,.076),vec3(.16,.14,.43),trim);
        block(vec3(.49*x,-.06,.514),vec3(.122,.099,.075),dark);
        block(vec3(.49*x,-.06,.59),vec3(.083,.066,.011),ice);
        for(int k=-1;k<=1;k+=2)
            block(vec3(.26*x,-.275,len*.57*k),vec3(.053,.074,.083),dark);
    }
    if(scene.t<last) scene.n.xz=scene.n.xz*spin;
    frame(origin,ray);
}

void promenade() {
    if(inRay(vec3(6.4,1.8,63),vec3(1.8,1.9,2.84))) {
        block(vec3(6.52,1.43,63),vec3(1.53,1.43,2.79),coral);
        block(vec3(4.88,1.43,63),vec3(.08,1.43,1.43),navy);
        block(vec3(4.91,3.,63),vec3(.34,.21,2.81),coral);
        block(vec3(4.68,2.75,63),vec3(.072,.05,2.66),warmBulb);
        shopLabel(63.,2.25,1.30,.199,7);
        shopLabel(63.,1.76,1.1,.139,10);
        shopLabel(62.56,1.34,.37,.16,8);
        shopLabel(63.44,1.34,.37,.16,9);
        block(vec3(4.78,.87,63),vec3(.041,.26,.6),dark*.35);
        block(vec3(4.68,.65,63),vec3(.16,.036,.64),steel);
        if(shops.y>0. && shops.z<=0.) {
            block(vec3(4.67,.8,63),vec3(.135,.102,.26),shops.y==1.?leaf:coral);
            block(vec3(4.67,.93,63),vec3(.14,.029,.28),ivory);
        }
        if(shops.z>0.) block(vec3(4.711,1.54,62.+1.-shops.z),vec3(.038,.023,1.-shops.z),gold);
        for(int k=-1;k<=1;k+=2) {
            block(vec3(5.03,1.5,63.+2.12*k),vec3(.09,.96,.57),dark);
            for(int j=0;j<4;j++) {
                float y=.57+.47*j;
                block(vec3(4.86,y,63.+2.12*k),vec3(.123,.035,.57),ivory);
                for(int i=-1;i<=1;i++)
                    block(vec3(4.91,y+.19,63.+2.12*k+.31*i),vec3(.114,.15,.117),j%2==0?gold:teal);
            }
        }
    }
    if(inRay(vec3(6.4,1.85,48),vec3(1.85,2.,3.22))) {
        block(vec3(6.4,.66,48),vec3(1.6,.66,3.2),navy);
        block(vec3(6.42,1.35,48),vec3(1.6,.06,3.2),steel);
        block(vec3(6.54,1.95,48),vec3(.13,1.72,3.16),navy);
        block(vec3(5.69,3.1,48),vec3(1.026,.32,3.2),ice);
        block(vec3(5.69,2.75,48),vec3(.76,.042,2.94),light);
        labelAt(vec3(4.644,3.08,48),vec3(.033,.232,2.04),11);
        block(vec3(5.76,1.475,47.76),vec3(.42,.064,.42),teal);
        block(vec3(5.76,1.567,47.76),vec3(.1,.035,.1),steel);
        shopLabel(48.,1.16,.55,.14,15);
        labelAt(vec3(6.37,2.22,49.98),vec3(.036,.16,.99),12);
        labelAt(vec3(6.37,1.90,49.98),vec3(.036,.12,.99),13);
        labelAt(vec3(6.37,1.63,49.98),vec3(.036,.12,.99),14);
        demonstrator();
    }
    if(inRay(vec3(6.4,1.8,31),vec3(1.8,1.9,2.65))) {
        block(vec3(6.52,1.6,31),vec3(1.64,1.6,2.6),navy);
        block(vec3(4.85,2.07,31),vec3(.05,.79,1.76),steel);
        shopLabel(31.,2.64,1.62,.19,16);
        for(int i=0;i<4;i++) shopLabel(31.,2.32-.268*i,1.57,.13,17+i);
        shopLabel(31.,1.12,.55,.14,21);
        for(int k=-1;k<=1;k+=2)
            block(vec3(4.85,1.68,31.+2.24*k),vec3(.075,1.37,.043),warmBulb);
    }
    for(int k=-1;k<=1;k+=2) {
        float z=46.5+8.5*k;
        if(!inRay(vec3(4.55,1.34,z),vec3(1.69,1.44,1.4))) continue;
        block(vec3(4.55,.82,z),vec3(1.34,.072,.53),oak);
        block(vec3(4.55,.4,z),vec3(.35,.4,.24),steel);
        for(int j=-1;j<=1;j+=2) {
            block(vec3(4.55,.26,z+1.026*j),vec3(1.44,.26,.293),teal);
            block(vec3(4.55,.74,z+1.29*j),vec3(1.44,.31,.061),navy);
            block(vec3(4.55+.57*j,.99,z+.26*j),vec3(.08,.12,.08),ivory);
        }
        planter(vec3(4.5,.9,z),.53);
    }
}

// Residents walk a return route between the stops. The vendor stays
// behind the model counter. Use the same limbs at either distance.
void resident(vec3 feet,float heading,float stepSize,vec3 shirt) {
    if(!inRay(feet+vec3(0,.92,0),vec3(.52,.98,.52))) return;
    const vec3 upAxis=vec3(0,1,0);
    roomEye=ro-feet;
    roomRay=dir;
    roomDepth=scene.t;
    vec3 face=vec3(sin(heading),0,-cos(heading));
    vec3 across=vec3(-face.z,0,face.x);
    vec3 skin=vec3(.76,.421,.262);
    vec3 root=vec3(0,.92+.029*stepSize*stepSize,0);
    vec3 chest=root+vec3(0,.38,0);
    limb(root,chest,.196,shirt);
    limb(chest,chest+vec3(0,.225,0),.074,skin);
    vec3 head=chest+vec3(0,.292,0);
    limb(head-upAxis*.064,head+upAxis*.047,.115,skin);
    limb(head+upAxis*.095,head+upAxis*.065-face*.058,.119,graphite);
    limb(head+face*.11,head+face*.132-upAxis*.02,.023,skin);
    for(int k=-1;k<=1;k+=2) {
        float u=stepSize*float(k);
        vec3 hip=root+across*(.095*k);
        vec3 knee=hip-upAxis*.417+face*(.127*u+.069);
        vec3 shoe=vec3(0,.093+.082*max(0.,u),0)+across*(.11*k)+face*(.28*u);
        limb(hip,knee,.098,steel);
        limb(knee,shoe,.085,navy);
        limb(shoe,shoe+face*.127,.082,dark);
        vec3 shoulder=chest+across*(.183*k);
        vec3 elbow=shoulder-upAxis*.259+across*(.055*k)-face*(.09*u);
        vec3 hand=elbow-upAxis*.242+face*(.071-.165*u);
        limb(shoulder,elbow,.08,shirt);
        limb(elbow,hand,.063,steel);
        limb(hand,hand-upAxis*.055,.052,skin);
    }
    if(roomDepth<scene.t) scene=Hit(roomDepth,roomColor,vec3(0,.42,.83));
}

void concourse() {
    // The flat door slides into a pocket between the two wall skins.
    block(vec3(0,-.11,51),vec3(8,.11,30),vec3(.49,.55,.55));
    block(vec3(0,6.14,47),vec3(8,.14,26),steel);
    for(int k=-1;k<=1;k+=2) {
        block(vec3(8.1*k,3.,47),vec3(.1,3.,26),ivory);
        block(vec3(4.55*k,3.,73),vec3(3.45,3.,.132),ivory);
        block(vec3(4.925*k,3.,21),vec3(3.075,3.,.14),steel);
        block(vec3(1.9*k,1.61,21),vec3(.103,1.61,.21),gold);
        block(vec3(1.14*k,1.25,73),vec3(.056,1.25,.145),navy);
        block(vec3(2.92*k,5.92,47),vec3(.12,.07,25.8),light);
        block(vec3(6.15*k,5.7,47),vec3(.25,.19,25.88),navy);
        block(vec3(5.6*k,1.21,72.8),vec3(.95,1.21,.08),teal);
        labelAt(vec3(5.6*k,1.68,72.69),vec3(.62,.12,.03),k<0?22:23);
    }
    block(vec3(0,4.6,21),vec3(1.86,1.4,.14),navy);
    block(vec3(0,4.24,73),vec3(1.14,1.76,.132),ivory);
    block(vec3(-2.2*transit.z,1.24,73),vec3(1.1,1.24,.06),teal);
    labelAt(vec3(0,2.71,73.15),vec3(1.09,.156,.034),2);
    labelAt(vec3(0,2.71,72.85),vec3(1.09,.156,.034),2);
    for(int k=-1;k<=1;k+=2)
        labelAt(vec3(1.54,1.32,73.+.16*k),vec3(.29,.15,.03),3);
    labelAt(vec3(1.54,1.71,73.16),vec3(.29,.14,.03),4);
    block(vec3(-2.2*transit.z,1.34,73.077),vec3(.96,1.04,.016),navy);
    block(vec3(-2.2*transit.z,1.34,73.096),vec3(.94,1.02,.011),teal);
    block(vec3(-2.2*transit.z,.172,73.086),vec3(.96,.103,.018),steel);
    labelAt(vec3(0,3.61,21.17),vec3(1.83,.225,.031),1);
    for(int i=0;i<6;i++) {
        float z=25.+8.7*i;
        if(!inRay(vec3(0,4.85,z),vec3(8,1.22,.22))) continue;
        block(vec3(0,5.7,z),vec3(8,.20,.12),navy);
        block(vec3(0,5.46,z),vec3(3.42,.04,.10),warmBulb);
        if(i==0 || i==5) {
            for(int k=-1;k<=1;k+=2)
                block(vec3(k*1.58,4.93,z),vec3(.024,.58,.025),dark);
            labelAt(vec3(0,4.12,z+.06),vec3(1.97,.24,.05),25);
            labelAt(vec3(0,4.12,z-.06),vec3(1.97,.24,.05),0);
        }
    }
    for(int i=0;i<2;i++) {
        float z=i==0?60.:34.;
        block(vec3(-1.08,4.97,z),vec3(.019,.99,.018),dark);
        block(vec3(1.08,4.97,z),vec3(.019,.99,.018),dark);
        labelAt(vec3(0,3.81,z+.041),vec3(1.59,.208,.039),27);
        labelAt(vec3(0,3.81,z-.041),vec3(1.59,.208,.039),26);
    }
    if(inRay(vec3(0,1.6,77),vec3(3.81,1.62,4.))) apartment();
    if(inRay(vec3(-6.,1.9,47),vec3(2.44,2.,26.))) localLine();
    if(inRay(vec3(5.4,1.89,47),vec3(2.65,1.9,26.))) promenade();
    for(int i=0;i<4;i++) {
        float u=mod(handling.x*1.16+20.5*i,82.);
        float z=26.+min(u,82.-u);
        float lane=1.81*clamp(min(u,41.-u)*1.6,-1.,1.);
        if(u>80.) lane=1.81*clamp((u-82.)*1.6,-1.,1.);
        // Step aside to pass a pedestrian in this lane.
        vec2 offset=berthEye.xz-vec2(lane,z);
        if(handling.y>.5 && abs(lane)>1.7) {
            float passBy=1.-smoothstep(.16,1.6,abs(offset.y));
            lane+=(offset.x>0.?-1.:1.)*passBy*(1.-smoothstep(.53,1.25,abs(offset.x)))*.88;
        }
        vec3 feet=vec3(lane,0,z);
        resident(feet,u<41.?3.14159:0.,sin(u*4.7),i<2?ice:coral);
        if(scene.n.y>.9) {
            vec3 q=ro+scene.t*dir;
            if(q.y<.03) scene.c*=.51+.49*smoothstep(.08,.59,length(q.xz-feet.xz));
        }
    }
    resident(vec3(5.44,.19,46.23),-1.57,0.,teal);
}

vec3 districtLight(vec3 p,vec3 n,vec3 c,vec3 d) {
    if(max(c.r,max(c.g,c.b))>1.) return c;
    bool home=p.z>=73.;
    if(home && abs(p.z-80.60)<.0005 && n.z<-.9 && abs(p.x+.48)<.401 && abs(p.y-1.245)<.226) {
        vec2 st=.5-vec2((p.x+.48)/.8,(p.y-1.245)/.45);
        vec3 pixels=printAt(st,vec4(0,0,1120,630));
        float scan=.955+.045*cos(st.y*630.*3.14159);
        return pixels*scan*(1.-.14*dot(st-.5,st-.5))+.013;
    }
    if(home && abs(p.z-80.83)<.003 && abs(n.z)>.9) {
        // The small rear window looks over the next row of blocks.
        vec2 q=d.xy/max(.01,d.z);
        float stars=step(.997,hash(floor(q*320.)));
        vec3 night=vec3(.008,.022,.048)+stars*.7;
        float ridge=-.05+.038*sin(11.*q.x)+.021*sin(q.x*37.)+.008*sin(99.*q.x);
        if(q.y<ridge) night=vec3(.26,.29,.33)*(.76+ridge*2.);
        vec2 city=vec2(p.x+q.x*33.,p.y+q.y*33.);
        float tower=floor(city.x/5.);
        if(city.y<2.+hash(vec2(tower,4.))*7.) {
            night=vec3(.077,.103,.148);
            vec2 grid=city*vec2(1.,.58);
            if(fract(grid.x)>.36 && fract(grid.y)>.63 && hash(floor(grid))>.35)
                night=mix(vec3(.48,.83,1.),warmBulb,hash(floor(grid)));
        }
        return night;
    }
    vec3 bulb=home?vec3(sign(p.x)*1.9,3.08,77.):vec3(sign(p.x)*2.92,5.75,25.+8.7*round((p.z-25.)/8.7));
    vec3 l=bulb-p;
    float diffuse=max(0.,dot(n,normalize(l)));
    float reach=1./(1.+dot(l,l)*(home?.10:.031));
    vec3 ambient=vec3(.39,.44,.5)+.12*n.y;
    vec3 fill=vec3(1.,.88,.73)*reach*(.42+diffuse);
    if(home) {
        ambient=vec3(.27,.26,.28)+vec3(.27,.17,.08)*transit.w;
        fill=vec3(1.13,.79,.47)*transit.w*reach*(.3+diffuse);
        fill+=vec3(.22,.27,.35)*smoothstep(77.,81.,p.z);
    }
    if(!home && p.x>6.31 && p.x<6.40 && abs(p.z-50.)<1.) fill+=vec3(.56);
    if(home && n.y>.95 && p.y<.03) {
        c*=.54+.46*smoothstep(0.,.52,min(min(abs(p.x+2.12),abs(p.x-2.72)),min(p.z-73.,81.-p.z)));
        if(abs(p.x)>1.66 || abs(p.z-77.)>2.27) {
            vec2 boards=fract(vec2(p.x*3.,p.z*.56+floor(p.x*3.)*.35));
            c= mix(c,c*vec3(.8,.61,.46),.73);
            if(min(boards.x,boards.y)<.012) c*=.68;
        } else c*=.92+.08*hash(floor(p.xz*105.));
    }
    if(n.y>.95 && p.y<.029 && !home) {
        vec2 tile=abs(fract(p.xz*.62)-.5);
        c*=.78+.22*smoothstep(.004,.022,min(tile.x,tile.y));
        if(abs(p.x+3.71)<.116) c=gold;
        if(abs(abs(p.x)-1.22)<.063) c=teal;
        if(abs(p.x)<.54 && abs(mod(p.z-abs(p.x)*.63,5.)-.22)<.094) c=ivory;
        float contact=min(4.8-p.x,p.x+4.2);
        if(abs(p.z-38.)<1.52 || abs(p.z-55.)<1.52)
            c*=.57+.43*smoothstep(0.,.85,abs(p.x-4.55)-1.35);
        c*=.55+.45*smoothstep(0.,.78,abs(contact));
        c+=.37*pow(max(0.,dot(reflect(d,n),normalize(l))),23.);
    }
    if(!home && abs(n.x)>.95 && abs(p.x)>7.97) {
        vec2 g=vec2(mod(p.z,4.),mod(p.y,3.));
        if(g.x<.083 || g.y<.078) c=steel;
        if(g.y>1. && g.y<2.52 && g.x>.41 && g.x<3.62) {
            c=navy;
            if(abs(g.x-2.)>.065 && g.y>1.11 && g.y<2.4) {
                float panel=hash(floor(vec2(p.z/4.,p.y/3.)));
                c=mix(vec3(.043,.079,.11),vec3(1.22,.86,.53),panel);
                if(mod(g.x,.3)<.021 || g.y>2.05+.31*panel) c*=.48;
            }
        }
    }
    if(!home && p.x>3. && p.y<3.4) {
        float shop=min(min(abs(p.z-63.),abs(p.z-48.)),abs(p.z-31.));
        if(p.x>5. && p.y>1.41 && abs(p.z-48.)<3.2) fill*=.73;
        fill+=vec3(.43,.41,.37)*smoothstep(3.,4.8,p.x)*(1.-.93*smoothstep(4.88,5.15,p.x))*(1.-smoothstep(1.8,3.1,shop));
    }
    c*=ambient+fill;
    return mix(c,vec3(.28,.37,.46),smoothstep(8.,74.,scene.t)*.55);
}
