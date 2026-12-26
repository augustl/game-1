#include "canvas.hpp"

namespace school {
using namespace panel;

constexpr Color ink{.012,.045,.053,1}, tile{.025,.118,.117,1}, grid{.065,.27,.23,1},
                acid{.63,1,.32,1}, green{.21,1,.69,1}, faint{.32,.72,.62,1},
                white{.87,1,.92,1}, gold{1,.71,.18,1}, red{1,.32,.18,1};

// Project the exercise in metres onto the PC's oscilloscope grid. Sort
// the hull panels back to front so the far ribs disappear behind the cab.
struct Plot {
    Canvas &p;
    Vec centre;
    double scale, x=389, y=320;
    bool overhead{};
    struct Face { Vec a,b,c,d; Color edge; double depth; };
    std::vector<Face> faces{};

    Vec project(Vec point) const {
        Vec v = point-centre;
        if (overhead) return {x+scale*v.x,y+scale*(.94*v.z-.34*v.y),.34*v.z+.94*v.y};
        double depth = .83*v.x+.558*v.z;
        return {x+scale*(.558*v.x-.83*v.z),y+scale*(.34*depth-.94*v.y),depth+.36*v.y};
    }
    void line(Vec a, Vec b, Color color, double width=1.45) {
        auto u=project(a), v=project(b);
        p.line(u.x,u.y,v.x,v.y,color,width);
    }
    void ring(Vec pos, double radius, Color color) {
        auto at = [&](int i) { return pos + Vec{std::sin(i*10*rad),0,std::cos(i*10*rad)}*radius; };
        for (int i=0;i<36;i++) line(at(i),at(i+1),color,2);
    }
    void face(Vec a,Vec b,Vec c,Vec d,Color edge) {
        faces.push_back({a,b,c,d,edge,project((a+b+c+d)*.25).z});
    }
    void draw() {
        std::stable_sort(faces.begin(),faces.end(),[](auto &a,auto &b){return a.depth<b.depth;});
        for (auto &f:faces) {
            Vec n=unit(cross(f.b-f.a,f.d-f.a));
            float light=.08f+.16f*float(std::abs(n.y))+.05f*float(std::abs(n.z));
            Color shade{f.edge.r*light,f.edge.g*light,f.edge.b*light,1};
            auto vertex=[&](Vec a){auto b=project(a); return p.point(b.x,b.y,shade);};
            p.quad(vertex(f.a),vertex(f.b),vertex(f.c),vertex(f.d));
            line(f.a,f.b,f.edge); line(f.b,f.c,f.edge);
            line(f.c,f.d,f.edge); line(f.d,f.a,f.edge);
        }
    }

    void box(Vec base,Rotation q,Vec half,Color edge) {
        auto corner=[&](int i) {
            return base+q.apply({i&1?half.x:-half.x,i&2?half.y:-half.y,i&4?half.z:-half.z});
        };
        for (int axis:{1,2,4}) {
            int i=axis==1?2:1, j=7-axis-i;
            int k=project(corner(axis)).z>project(corner(0)).z?axis:0;
            face(corner(k),corner(k+i),corner(k+i+j),corner(k+j),edge);
        }
    }

    void ship(Vec pos,Rotation q,double lift) {
        auto at=[&](Vec a){return pos+q.apply(a);};
        // Faceted sections around the windshield, cargo body and
        // two outboard drive units. The bright band marks the nose.
        auto shell=[&](double x,double y,double z,double w,double h,double len) {
            auto vertex=[&](int i,int end) {
                double a=(15+30*i)*rad;
                constexpr double taper[]={.62,.9,1.,1.,.99,.83,.82};
                constexpr double depth[]={-1.,-.8,-.52,.37,.72,.79,1.};
                return at({x+taper[end]*w*std::sin(a),y+taper[end]*h*std::cos(a),z+depth[end]*len});
            };
            for (int j=0;j<6;j++) for (int i=0;i<12;i++) {
                Color edge = j==0?acid:j==4?white:green;
                if (!x && j==1 && (i<2 || i>=9)) edge=white;
                face(vertex(i,j),vertex(i+1,j),vertex(i+1,j+1),vertex(i,j+1),edge);
            }
            for (int k:{0,6}) for (int i=0;i<12;i+=2)
                face(vertex(i,k),vertex(i+1,k),vertex(i+2,k),at({x,y,z+(k?len:-len)}),k?faint:acid);
        };
        shell(0,0,0,2.9,2.3,5.6);
        box(at({0,0,5.73}),q,{1.48,1.21,.13},green);
        for (double k:{-1.,1.}) box(at({k*.68,0,5.93}),q,{.62,1.,.09},faint);
        for (double k:{-1.,1.}) {
            shell(k*3.85,-.36,1.,1.27,1.41,3.7);
            box(at({k*3.85,-.36,4.9}),q,{.65,.8,.15},white);
            for (double z:{-1.5,3.}) {
                box(at({k*3.85,-2.1,z}),q,{.42,.55,.45},faint);
                if (lift>.01) line(at({k*3.85,-2.6,z}),at({k*3.85,-2.6-3*std::sqrt(lift),z}),gold,4);
            }
            box(at({k*1.65,1.4,-3.4}),q,{.35,.29,.63},white);
        }
    }
};

static void taxiRoute(Plot &plot,const TrainingView &v) {
    auto route=[&](double f) {
        double bend=f*f*(3-2*f);
        return Vec{v.reached?taxiBay.x:taxiStart.x+(taxiGate.x-taxiStart.x)*bend,0,
                   taxiStart.z+(taxiGate.z-taxiStart.z)*f};
    };
    for (int i=0;i<20;i+=2) plot.line(route(i*.05),route((i+1)*.05),gold,2);
}

// The cab scope shows the same metre grid as the yard and the debrief.
void yard(Canvas &p,const TrainingView &v) {
    Plot plot{p,{},3.5,640,594,true};
    for (int i=-20;i<=20;i+=5) {
        plot.line({-23,0,double(i)},{23,0,double(i)},grid,1);
        plot.line({double(i),0,-20},{double(i),0,20},grid,1);
    }
    plot.line(taxiGate-right*taxiGateHalfWidth,taxiGate+right*taxiGateHalfWidth,v.reached?faint:gold,4);
    p.text(640,554,v.reached?"CLEAR":"GATE",11,v.reached?faint:gold,1);
    for (auto centre : {taxiStart,taxiBay}) {
        auto c=centre==taxiStart?faint:v.reached?gold:green;
        for (double side : {-7.,7.})
            plot.line(centre+Vec{side,0,-7},centre+Vec{side,0,7},c,2);
        plot.line(centre+Vec{-7,0,7},centre+Vec{7,0,7},c,2);
        plot.ring(centre,1,c);
    }
    taxiRoute(plot,v);
    Vec nose=v.attitude.apply(forward), wing=v.attitude.apply(right);
    plot.line(v.position-nose*3,v.position+nose*3,white,3);
    for (double side : {-1.,1.})
        plot.line(v.position+wing*(side*2),v.position+nose*3,acid,3);
}

static void field(Canvas &p,const TrainingView &v) {
    bool truck=v.lesson==Lesson::Forks, port=v.lesson==Lesson::Dock, burn=v.lesson==Lesson::Burn;
    Plot plot{p,{},18};
    if (v.lesson==Lesson::Taxi) {
        plot.overhead=true;
        plot.y=331;
        plot.scale=9;
    } else if (truck) {
        plot.centre={0,1,7};
        plot.scale=48;
    } else if (port) {
        plot.centre={0,0,-9};
        plot.scale=18;
    } else if (burn) plot.scale=26;
    else {
        plot.centre={0,std::max(7.,v.height*.5+2.),0};
        plot.y=342;
        plot.scale=std::min(17.,280./(plot.centre.y*2+5));
    }
    // The grid stays fixed as the vehicle passes through the test volume.
    double cell=truck?1:2;
    Vec floor{0,port||burn?-5.:0,plot.centre.z};
    for (int i=-10;i<=10;i++) {
        auto color=i%5?Color{.035,.174,.16,1}:grid;
        for (double k:{-1.,1.}) {
            Vec a=k<0?right:forward, b=k<0?forward:right;
            plot.line(floor+a*(i*cell)-b*(10*cell),floor+a*(i*cell)+b*(10*cell),color,1);
        }
    }
    if (v.lesson==Lesson::Taxi) {
        // Look down the lane. The screen and the exam use the same bay centres and gate.
        for (auto centre : {taxiStart,taxiBay}) {
            auto color=centre.x<0 ? faint : v.reached ? gold : green;
            for (double side : {-7.,7.}) {
                Vec edge=centre+right*side;
                plot.line(edge+forward*7,edge-forward*7,color,3);
            }
            plot.line(centre+Vec{-7,0,7},centre+Vec{7,0,7},color,3);
            auto label=plot.project(centre+right*(centre.x<0?-12:12));
            p.text(label.x,label.y-8,centre.x<0?"BAY 1":"BAY 2",16,color,.5);
        }
        auto gateColor=v.reached ? faint : gold;
        plot.line(taxiGate-right*taxiGateHalfWidth,taxiGate+right*taxiGateHalfWidth,gateColor,4);
        for (double side : {-1.,1.}) {
            auto end=taxiGate+right*(side*taxiGateHalfWidth);
            for (double dz : {-1.,1.})
                plot.line(end,end+Vec{side*2,0,dz},gateColor,3);
        }
        auto gate=plot.project(taxiGate);
        p.text(gate.x,gate.y-36,v.reached?"CLEAR":"GATE",14,gateColor,.5);
        taxiRoute(plot,v);
        plot.ship(v.position+up*2.65,v.attitude,0);
        plot.line(v.position,v.position+v.attitude.apply(forward)*9,acid,3);
    } else if (truck) {
        plot.box(inbound,{}, {1.3,.015,1.16},gold);
        auto pallet = [&](Vec offset, Vec half, Color c) {
            plot.box(v.pallet+v.palletYaw.apply(offset),v.palletYaw,half,c);
        };
        pallet({0,.94,0},{1,.66,.73},v.carried?acid:gold);
        pallet({0,.25,0},{1,.04,.73},gold);
        for (double k:{-1.,0.,1.}) {
            pallet({.86*k,.1,0},{.11,.10,.73},gold);
            if (k) pallet({.71*k,.94,0},{.045,.68,.75},white);
        }
        auto part=[&](Vec pt,Vec size, Color c=green) {
            plot.box(v.position+v.attitude.apply(pt),v.attitude,size,c);
        };
        part({0,.75,.2},{.87,.49,1.16});
        part({0,2.64,.1},{.85,.08,1.},acid);
        part({0,1.59,.52},{.39,.42,.09},faint);
        for (double k:{-1.,1.}) {
            for (double z:{-.7,.7}) {
                auto rim=[&](int i,double x){
                    double a=i*30*rad;
                    return v.position+v.attitude.apply({k*x,.38+.38*std::sin(a),z+.38*std::cos(a)});
                };
                for (int i=0;i<12;i++) {
                    plot.face(rim(i,.67),rim(i+1,.67),rim(i+1,.97),rim(i,.97),faint);
                    if (i%2==0) plot.face(rim(i,.97),rim(i+1,.97),rim(i+2,.97),
                        v.position+v.attitude.apply({k*.97,.38,z}),green);
                }
            }
            part({k*.72,1.86,.94},{.05,.72,.05});
            part({k*.68,1.5+v.height*.5,-1.},{.055,1.44+v.height*.5,.075});
            part({k*.46,v.height,-2.1},{.08,.055,1.},acid);
        }
    } else if (port) {
        plot.box({0,0,3},{},{5,4,2},faint);
        for (int i=0;i<4;i++) plot.box({0,0,-i*.7},{},{3.3,2.1,.04},v.armed?gold:grid);
        plot.ship(v.position+v.attitude.apply(forward)*5.5,v.attitude,0);
    } else if (burn) {
        plot.ship({},v.attitude,0);
        for (int i=0;i<32;i++) {
            double z=std::fmod(3.7*i+v.time*16,24.)-12.;
            Vec a{double(i%5)*3-7.,double(i%9)-4.,z};
            plot.line(a,a+forward*1.1,faint);
        }
        if (v.power>.01)
            for(double k:{-1.,1.}) {
                Vec a=v.attitude.apply({k*3.85,0,4.6});
                plot.line(a,a+v.attitude.apply(forward)*(v.reversing?6:-6),gold,6);
            }
    } else {
        plot.ring({},7,green);
        plot.ring({},6.5,grid);
        plot.ring({v.position.x,.05,v.position.z},4.8,faint);
        if (v.lesson!=Lesson::Land) {
            plot.ring(up*10,7,gold);
            for (int i=0;i<8;i++) {
                Vec a{7*std::cos(i*45*rad),0,7*std::sin(i*45*rad)};
                plot.line(a,a+up*10,grid);
            }
        }
        auto pos=v.position+up*2.65;
        plot.ship(pos,v.attitude,v.power);
        plot.line(pos,pos+v.attitude.apply(forward)*9,acid,3);
    }
    plot.draw();
    if (v.session==Session::Failed && v.resultTime<1 && v.result=="IMPACT") {
        // Quantise the burst to the same coarse steps as the PC speaker.
        double t=std::floor(v.resultTime*24)/24;
        Vec origin=plot.project(v.position+(port?forward*4:up*2.5));
        for (int i=0;i<96;++i) {
            double a=2.4*i, r=(36+(i*73)%225)*std::sqrt(t);
            double x=origin.x+std::cos(a)*r, y=origin.y+std::sin(a)*r+110*t*t;
            double size=(1-t)*(5+i%14);
            p.box(x,y,size,size,i%3==0?red:i%3==1?gold:white);
        }
    }
    // Mask the projected lines outside the viewport.
    p.box(-600,-600,2500,717,ink);
    p.box(-600,523,2500,1700,ink);
    p.box(-600,117,630,406,ink);
    p.box(747,117,1300,406,ink);
}

static void key(Canvas &p,TouchArea b,std::string_view name, Color c) {
    p.plate(b.x,b.y,b.w,b.h,6,c);
    p.text(b.x+b.w/2,b.y+b.h/2-8,name,16,ink,.5);
}

// The exercise fills the PC display. Keep the centre clear for the cab controls.
void instruments(Canvas &p, const Scene &s, double w, double h) {
    const auto &v = s.school;
    const auto &course = courses[size_t(v.lesson)];
    const Color glass{.008,.035,.047,.93};
    p.box(0,0,w,41,glass);
    p.box(0,41,w,2,grid);
    p.box(0,41,w*v.progress,2,acid);
    for (int i=0; i<3; ++i) p.line(19+10*i,28,26+10*i,12,i==2?white:acid,4);
    p.text(58,14,"VECTOR SCHOOL",13,green);
    p.text(249,13,course.code,15,acid);
    p.text(291,14,course.title,13,white);
    p.text(w-270,14,v.session==Session::Ready?"READY":fmt("%05.1f S",v.time),13,acid,1);
    p.text(w-18,14,"F1 HELP   ESC MENU",12,white,1);

    std::string status;
    switch (v.lesson) {
    case Lesson::Forks:
        status=fmt("%.0f CM",v.height*100)+fmt("   BAY %+.2f M",v.gap);
        break;
    case Lesson::Taxi:
        status=fmt("X %+.1f",v.position.x-taxiBay.x)+fmt("   Z %+.1f",v.gap)+fmt("   HDG %+.0f",v.degrees);
        break;
    case Lesson::Hover: status=fmt("HOLD %04.1f / 10 S",10*v.progress); break;
    case Lesson::Turn: status=fmt("TURN %03.0f DEG",v.degrees)+fmt("   %+.1f DEG/S",v.spin); break;
    case Lesson::Dock: status=fmt("GAP %.2f M",v.gap)+fmt("   %+.2f M/S",v.speed); break;
    case Lesson::Burn: status=fmt("SPEED LOST %+.1f M/S",v.gap); break;
    case Lesson::Land: status=fmt("ALT %.1f M",v.height)+fmt("   %+.2f M/S",v.speed); break;
    case Lesson::Count: break;
    }
    p.box(0,h-63,w,63,glass);
    p.box(0,h-63,5,63,acid);
    p.text(19,h-51,v.objective,15,acid);
    p.text(19,h-23,v.hint,12,white);
    p.text(w-18,h-51,status,14,gold,1);
}

void display(Canvas &p, const Scene &s) {
    const auto &v=s.school;
    p.box(0,0,1120,630,ink);
    if (v.session==Session::Off) {
        Plot demo{p,{},32,560,305};
        demo.ring({0,-3,0},7,grid);
        demo.ship({},turn(up*(s.baySeconds*.32)),0);
        demo.draw();
        p.text(560,53,"VECTOR SCHOOL",55,acid,.5);
        p.text(560,501,"OPERATOR TRAINING",30,green,.5);
        key(p,{393,552,334,59},"CLICK TO START",acid);
        return;
    }
    bool menu=v.session==Session::Menu;
    if (v.paused) {
        p.text(560,85,"VECTOR SCHOOL",32,acid,.5);
        p.text(560,156,menu?"COURSE SELECT":courses[size_t(v.lesson)].title,19,white,.5);
        key(p,schoolResume,inExercise(v.session)?"RESUME":"BACK",green);
        if (!menu) {
            p.text(560,379,v.objective,18,white,.5);
            p.text(560,422,v.hint,12,green,.5);
            key(p,schoolRetry,"RETRY",gold);
            key(p,schoolMenu,"MODULES",faint);
        }
        key(p,schoolExit,"EXIT PC",white);
        return;
    }
    if (!menu) field(p,v);
    for(int i=0;i<3;i++) {
        int x=32+i*18;
        p.line(x,56,x+12,23,i==2?white:acid,10);
    }
    p.text(113,27,"VECTOR SCHOOL",25,white);
    p.text(1090,30,menu?"LUNA TRANSPORT  /  CBT 2.4":courses[size_t(v.lesson)].title,18,green,1);
    p.box(30,74,1060,2,grid);
    if (menu) {
        p.text(30,92,"SELECT EXERCISE",15,faint);
        for (int i=0;i<int(courses.size());++i) {
            auto b=lessonButton(i);
            auto course=courses[i];
            bool live=unlocked(Lesson(i),s.phone.licence);
            p.plate(b.x,b.y,b.w,b.h,6,live?tile:Color{.03,.08,.09,1});
            p.box(b.x,b.y+4,6,b.h-8,live?acid:grid);
            p.text(55,b.y+17,course.code,22,live?acid:faint);
            p.text(127,b.y+19,course.title,19,live?white:faint);
            p.text(672,b.y+21,v.passed[i]?"PASS":live?"PLAY >":course.needs==ShipRating::C?"NEEDS C":"NEEDS B",
                   15,v.passed[i]?acid:live?green:gold,1);
        }
        p.plate(725,124,365,392,8,tile);
        p.text(750,151,"M. VALE / 041-803",17,white);
        p.text(750,198,"LICENCE REGISTER",14,faint);
        auto card=s.phone.licence;
        for (int i=0;i<5;i++) {
            bool valid=i==0?card.forklift:int(card.ship)>=i;
            p.text(750,230+35*i,std::array{"F  LIFT","T  TAXI","C  SURFACE","B  ORBIT","A  TRANSFER"}[i],16,white);
            p.text(1065,230+35*i,valid?"VALID":"---",16,valid?acid:faint,1);
        }
        p.text(750,414,"PASS ALL MODULES IN A",14,green);
        p.text(750,440,"CLASS TO CERTIFY.",14,green);
        p.text(750,476,"RESULTS SYNC TO CT-4",13,faint);
    } else {
        p.text(30,89,v.hint,15,white);
        auto row=[&](int i,std::string_view name,std::string value, Color color=white){
            double y=133+i*73;
            p.text(784,y,name,13,faint);
            p.text(784,y+24,value,23,color);
        };
        if (v.lesson==Lesson::Forks) {
            row(0,"FORK HEIGHT",fmt("%.0f CM",v.height*100));
            row(1,"SPEED",fmt("%+.1f M/S",v.speed));
            row(2,"BAY OFFSET",fmt("%+.2f M",v.gap),gold);
            row(3,"PALLET",v.carried?"ON FORKS":"ON FLOOR");
        } else if (v.lesson==Lesson::Taxi) {
            row(0,"SPEED",fmt("%+.1f KM/H",3.6*v.speed));
            row(1,"SIDE OFFSET",fmt("%+.1f M",v.position.x-taxiBay.x),gold);
            row(2,v.reached?"BAY DEPTH":"TO GATE",fmt("%+.1f M",v.reached?v.gap:-v.gap),gold);
            row(3,"HEADING",fmt("%+.1f DEG",v.degrees));
        } else if (v.lesson==Lesson::Dock) {
            row(0,"GAP",fmt("%.2f M",v.gap));
            row(1,"CLOSING",fmt("%+.2f M/S",v.speed),gold);
            row(2,"OFFSET",fmt("%.2f M",std::hypot(v.position.x,v.position.y)));
        } else if (v.lesson==Lesson::Burn) {
            row(0,"INERTIAL",fmt("%.0f M/S",v.speed));
            row(1,"SPEED LOST",fmt("%+.1f M/S",v.gap),gold);
            row(2,"REVERSER",v.moving?"IN TRANSIT":v.reversing?"DEPLOYED":"STOWED");
            row(3,"THROTTLE",fmt("%.0f %%",100*v.throttle));
        } else {
            row(0,"HEIGHT",fmt("%.2f M",v.height));
            row(1,"CLIMB",fmt("%+.2f M/S",v.speed),gold);
            row(2,"THROTTLE",fmt("%.1f %%",100*v.throttle));
            if(v.lesson==Lesson::Turn) {
                row(3,"YAW RATE",fmt("%+.1f DEG/S",v.spin));
                row(4,"TURN",fmt("%.0f DEG",v.degrees));
            } else if(v.lesson==Lesson::Hover) row(3,"HOLD",fmt("%.1f / 10 S",10*v.progress),acid);
        }
        p.box(30,117,717,41,tile);
        p.text(44,129,v.objective,17,acid);
        p.text(732,130,fmt("%.1f S",v.time),15,green,1);
        p.box(30,516,717,7,grid);
        p.box(30,516,v.session==Session::Passed?717:717*v.progress,7,v.session==Session::Failed?red:acid);
        p.plate(113,454,551,47,8,v.session==Session::Passed?acid:red);
        p.text(388,469,v.result,18,ink,.5);
        key(p,schoolRetry,"RETRY",gold);
        key(p,schoolMenu,"MODULES",faint);
        p.text(425,573,v.lesson==Lesson::Forks ? "KEEP THE LOAD LOW" :
               v.lesson==Lesson::Taxi ? "AMBER LINE / FOLLOW ROUTE" : "WHEEL OR +/-   SHIFT FINE",14,faint);
    }
    key(p,schoolExit,"EXIT PC",white);
}
} // namespace school
