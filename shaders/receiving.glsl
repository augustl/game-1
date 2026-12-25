// Screen-printed signs and document sleeves use the same atlas as the phone.
vec3 printAt(vec2 uv,vec4 area) {
    return textureLod(faces,(area.xy+clamp(uv,.005,.995)*area.zw)/sheetSize,0.).rgb;
}
vec4 form(int id) { return vec4(1284+178*(id%2),4+116*(id/2),170,110); }
vec4 legend(int row) { return vec4(1284,620+row*52,348,48); }

void plate(vec3 centre,vec2 size,vec4 art) {
    float last=scene.t;
    box(centre,vec3(size,.015),dark,0);
    if(scene.t<last && scene.n.z>.98) {
        vec2 p=(ro+dir*scene.t-centre).xy;
        scene.c=printAt(p/size*vec2(.5,-.5)+.5,art);
    }
}

vec3 binMark(vec3 paint,vec2 q,int row) {
    vec2 p=abs(q)-vec2(1.84,1.58);
    if(max(p.x,p.y)>.08) return paint;
    vec3 tint=row==3?teal:vec3(.81,.34,.06);
    vec3 c=mix(paint,tint,.56);
    if(abs(max(p.x,p.y))<.052 || (abs(q.x)<.42 && abs(q.y)>1.38)) c=white;
    if(abs(q.x)<1.36 && abs(abs(q.y)-1.13)<.235)
        c=printAt(vec2(sign(q.y)*q.x/2.72,(abs(q.y)-1.13)/.47)+.5,legend(row));
    return mix(c,paint,.13*hash(floor(q*91.)));
}

void aisleSign(vec3 bin,int row) {
    vec3 p=bin+vec3(0,4.85,0);
    if(!inRay(p+vec3(0,3.5,0),vec3(1.52,3.8,.05))) return;
    for(int k=-1;k<=1;k+=2)
        box(p+vec3(1.28*k,3.65,0),vec3(.018,3.50,.018),steel,0);
    float last=scene.t;
    box(p,vec3(1.5,.23,.045),dark,0);
    if(scene.t<last && abs(scene.n.z)>.98) {
        vec2 q=(ro+dir*scene.t-p).xy;
        scene.c=printAt(vec2(q.x*scene.n.z/3.,-q.y/.46)+.5,legend(row));
    }
}

void packageBox(vec3 p,int id) {
    box(p,carton.xyz,vec3(.72,.47,.25),0);
    box(p,vec3(.038,.147,.193),vec3(.45,.32,.19),0);
    plate(p+vec3(0,0,.193),vec2(.184,.117),form(id+2));
}

void cellBay(vec3 p,int index,bool loaded) {
    if(!inRay(p,vec3(.37,.64,.47))) return;
    box(p-vec3(0,0,.12),vec3(.264,.422,.13),steel,6);
    box(p+vec3(0,0,.012),vec3(.223,.38,.016),dark*.44,0);
    for(int k=-1;k<=1;k+=2) {
        box(p+vec3(k*.23,0,.063),vec3(.022,.395,.061),gold,0);
        box(p+vec3(0,k*.375,.063),vec3(.207,.021,.080),steel,0);
    }
    plate(p+vec3(0,-.475,.09),vec2(.199,.065),vec4(1284+116*index,1030,112,37));
    if(!loaded) return;
    box(p+vec3(0,0,.102),vec3(.17,.327,.11),orange,6);
    for(int k=-1;k<=1;k+=2) {
        box(p+vec3(0,k*.26,.116),vec3(.197,.05,.111),dark,6);
        box(p+vec3(0,k*.15,.246),vec3(.053,.039,.071),steel,0);
    }
    box(p+vec3(0,0,.315),vec3(.04,.183,.034),gold,6);
    box(p+vec3(-.11,0,.217),vec3(.023,.163,.009),dark,0);
    box(p+vec3(-.11,0,.228),vec3(.011,.13,.004),green,0);
}

void receiving() {
    // Back counter, badge scanner, outgoing parcels and cartridge rack.
    if(inRay(vec3(-5.85,1.61,-3.36),vec3(1.52,1.67,.93))) {
        vec3 p=shelf.xyz;
        box(p-vec3(0,.09,.67),vec3(1.31,1.06,.15),dark,0);
        for(int i=0;i<4;++i)
            box(p+vec3((i-1.5)*.78,-.05,-.12),vec3(.043,1.09,.41),steel,0);
        for(int i=-1;i<=1;++i)
            box(p+vec3(0,-.2+i*.65,-.11),vec3(1.27,.048,.386),steel,0);
        plate(p+vec3(0,1.21,-.12),vec2(1.28,.178),legend(2));
        for(int i=0;i<3;++i) {
            vec3 b=p+vec3((i-1)*.78,0,0);
            plate(b+vec3(0,-.22,.28),vec2(.27,.09),vec4(1284+116*i,986,112,37));
            int id=int(i==0?inbound.w:i==1?outbound.w:shelf.w);
            if(id>=0) packageBox(b,id);
            box(b+vec3(0,.39,.03),vec3(.29,.016,.052),light,0);
        }
    }
    if(!inRay(vec3(5.35,1.51,-3.35),vec3(1.98,1.51,.98))) return;
    cellBay(rack.xyz,0,badge.w>.5);
    cellBay(rack.xyz+vec3(.55,0,0),1,rack.w>.5);
    box(rack.xyz+vec3(.28,-.82,-.05),vec3(.56,.24,.24),steel,0);
    plate(rack.xyz+vec3(.28,.61,0),vec2(.55,.084),legend(5));
    vec3 desk=vec3(5.98,0,-3.08);
    box(desk+vec3(0,.433,0),vec3(1.13,.43,.31),teal,3);
    box(desk+vec3(0,.874,0),vec3(1.19,.06,.48),white,6);
    box(desk+vec3(0,.103,0),vec3(1.14,.091,.34),dark,0);
    box(desk+vec3(0,2.26,0),vec3(1.24,.225,.49),steel,6);
    box(desk+vec3(0,2.014,0),vec3(.92,.025,.14),light,0);
    plate(desk+vec3(0,2.27,.50),vec2(1.14,.162),legend(1));
    for(int i=-1;i<=1;i+=2) box(desk+vec3(i*1.12,1.44,-.19),vec3(.041,.68,.044),steel,0);
    plate(tray.xyz+vec3(0,-.395,.302),vec2(.46,.077),legend(6));
    box(tray.xyz-vec3(0,.145,0),vec3(.36,.017,.27),gold,0);
    if(tray.w>=0.) packageBox(tray.xyz,int(tray.w));
    box(badge.xyz-vec3(0,.25,.05),vec3(.031,.24,.034),steel,0);
    box(badge.xyz-vec3(0,0,.04),vec3(.308,.21,.036),dark,6);
    plate(badge.xyz,vec2(.28,.182),form(5));
    // The clerk shares the control-room worker's articulated body.
    roomEye=ro-vec3(5.92,0,-3.75);
    roomRay=dir;
    roomDepth=scene.t;
    float t=handling.x;
    dispatcher(vec4(0,.23*sin(t*.93),0,.55+.41*cos(t*1.67)));
    if(roomDepth<scene.t) scene=Hit(roomDepth,roomColor,vec3(0,.32,.947));
}
