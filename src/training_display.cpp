#include "canvas.hpp"

namespace school {
using namespace panel;

constexpr Color ink{.012,.045,.053,1}, tile{.025,.118,.117,1}, grid{.065,.27,.23,1},
                acid{.63,1,.32,1}, green{.21,1,.69,1}, faint{.32,.72,.62,1},
                white{.87,1,.92,1}, gold{1,.71,.18,1}, red{1,.32,.18,1};

// Project the exercise in metres onto the PC's oscilloscope grid. Sort
// the hull panels back to front so the far ribs disappear behind the cab.
struct Face {
    Vec a, b, c, d;
    Color edge;
    double depth;
};

struct Plot {
    Canvas *canvas;
    Vec centre;
    double scale, x = 389, y = 320;
    bool overhead{};
    std::vector<Face> faces{};
};

static Vec project(const Plot &plot, Vec point) {
    Vec v = vec_sub(point, plot.centre);
    if (plot.overhead)
        return {plot.x + plot.scale * v.x, plot.y + plot.scale * (.94*v.z - .34*v.y),
                .34*v.z + .94*v.y};
    double depth = .83*v.x + .558*v.z;
    return {plot.x + plot.scale * (.558*v.x - .83*v.z),
            plot.y + plot.scale * (.34*depth - .94*v.y), depth + .36*v.y};
}

static void plotLine(Plot *plot, Vec a, Vec b, Color color, double width = 1.45) {
    auto u = project(*plot, a), v = project(*plot, b);
    line(plot->canvas, u.x, u.y, v.x, v.y, color, width);
}

static void plotRing(Plot *plot, Vec pos, double radius, Color color) {
    Vec previous = vec_add(pos, vec_scale(Vec{0, 0, 1}, radius));
    for (int i = 1; i <= 36; ++i) {
        Vec next = vec_add(pos, vec_scale(Vec{std::sin(i*10*rad), 0, std::cos(i*10*rad)}, radius));
        plotLine(plot, previous, next, color, 2);
        previous = next;
    }
}

static void addFace(Plot *plot, Vec a, Vec b, Vec c, Vec d, Color edge) {
    plot->faces.push_back({a, b, c, d, edge, project(*plot, vec_scale((vec_add(vec_add(vec_add(a, b), c), d)), .25)).z});
}

static bool byDepth(const Face &a, const Face &b) {
    return a.depth < b.depth;
}

static SDL_Vertex faceVertex(const Plot &plot, Vec a, Color shade) {
    auto b = project(plot, a);
    return point(*plot.canvas, b.x, b.y, shade);
}

static void drawFaces(Plot *plot) {
    std::stable_sort(plot->faces.begin(), plot->faces.end(), byDepth);
    for (const auto &f : plot->faces) {
        Vec n = unit(cross(vec_sub(f.b, f.a), vec_sub(f.d, f.a)));
        float light = .08f + .16f*float(std::abs(n.y)) + .05f*float(std::abs(n.z));
        Color shade{f.edge.r*light, f.edge.g*light, f.edge.b*light, 1};
        quad(plot->canvas, faceVertex(*plot, f.a, shade), faceVertex(*plot, f.b, shade),
             faceVertex(*plot, f.c, shade), faceVertex(*plot, f.d, shade));
        plotLine(plot, f.a, f.b, f.edge);
        plotLine(plot, f.b, f.c, f.edge);
        plotLine(plot, f.c, f.d, f.edge);
        plotLine(plot, f.d, f.a, f.edge);
    }
}

static void plotBox(Plot *plot, Vec base, Rotation q, Vec half, Color edge) {
    std::array<Vec, 8> corners{};
    for (int i = 0; i < 8; ++i)
        corners[i] = vec_add(base, rotate(q, {i&1 ? half.x : -half.x, i&2 ? half.y : -half.y,
                                     i&4 ? half.z : -half.z}));
    for (int axis : {1, 2, 4}) {
        int i = axis == 1 ? 2 : 1, j = 7 - axis - i;
        int k = project(*plot, corners[axis]).z > project(*plot, corners[0]).z ? axis : 0;
        addFace(plot, corners[k], corners[k+i], corners[k+i+j], corners[k+j], edge);
    }
}

struct Model {
    Vec position;
    Rotation attitude;
};

static Vec modelPoint(const Model &model, Vec offset) {
    return vec_add(model.position, rotate(model.attitude, offset));
}

static void part(Plot *plot, const Model &model, Vec offset, Vec half, Color color = green) {
    plotBox(plot, modelPoint(model, offset), model.attitude, half, color);
}

// Faceted sections around the windshield, cargo body and two outboard
// drive units. The bright band marks the nose.
static void shell(Plot *plot, const Model &ship, Vec centre, Vec half) {
    constexpr std::array taper{.62, .9, 1., 1., .99, .83, .82};
    constexpr std::array depth{-1., -.8, -.52, .37, .72, .79, 1.};
    std::array<std::array<Vec, 13>, 7> vertices{};
    for (int j = 0; j <= 6; ++j) {
        for (int i = 0; i <= 12; ++i) {
            double a = (15 + 30*i) * rad;
            vertices[j][i] = modelPoint(ship, {centre.x + taper[j]*half.x*std::sin(a),
                                               centre.y + taper[j]*half.y*std::cos(a),
                                               centre.z + depth[j]*half.z});
        }
    }
    for (int j = 0; j < 6; ++j) {
        const auto &a = vertices[j], &b = vertices[j+1];
        for (int i = 0; i < 12; ++i) {
            Color edge = j == 0 ? acid : j == 4 ? white : green;
            if (!centre.x && j == 1 && (i < 2 || i >= 9)) edge = white;
            addFace(plot, a[i], a[i+1], b[i+1], b[i], edge);
        }
    }
    for (int k : {0, 6}) {
        const auto &end = vertices[k];
        Vec cap = modelPoint(ship, {centre.x, centre.y, centre.z + (k ? half.z : -half.z)});
        for (int i = 0; i < 12; i += 2)
            addFace(plot, end[i], end[i+1], end[i+2], cap, k ? faint : acid);
    }
}

static void plotShip(Plot *plot, Vec pos, Rotation q, double lift) {
    const Model ship{pos, q};
    shell(plot, ship, {}, {2.9, 2.3, 5.6});
    part(plot, ship, {0, 0, 5.73}, {1.48, 1.21, .13});
    for (double k : {-1., 1.})
        part(plot, ship, {k*.68, 0, 5.93}, {.62, 1., .09}, faint);
    for (double k : {-1., 1.}) {
        shell(plot, ship, {k*3.85, -.36, 1.}, {1.27, 1.41, 3.7});
        part(plot, ship, {k*3.85, -.36, 4.9}, {.65, .8, .15}, white);
        for (double z : {-1.5, 3.}) {
            part(plot, ship, {k*3.85, -2.1, z}, {.42, .55, .45}, faint);
            if (lift > .01)
                plotLine(plot, modelPoint(ship, {k*3.85, -2.6, z}),
                         modelPoint(ship, {k*3.85, -2.6 - 3*std::sqrt(lift), z}), gold, 4);
        }
        part(plot, ship, {k*1.65, 1.4, -3.4}, {.35, .29, .63}, white);
    }
}

static void plotWheel(Plot *plot, const Model &truck, double side, double z) {
    std::array<Vec, 13> inner{}, outer{};
    for (int i = 0; i <= 12; ++i) {
        double a = i * 30 * rad;
        double y = .38 + .38*std::sin(a), depth = z + .38*std::cos(a);
        inner[i] = modelPoint(truck, {side*.67, y, depth});
        outer[i] = modelPoint(truck, {side*.97, y, depth});
    }
    Vec hub = modelPoint(truck, {side*.97, .38, z});
    for (int i = 0; i < 12; ++i) {
        addFace(plot, inner[i], inner[i+1], outer[i+1], outer[i], faint);
        if (i % 2 == 0) addFace(plot, outer[i], outer[i+1], outer[i+2], hub, green);
    }
}

static Vec routePoint(bool reached, double f) {
    double bend = f*f*(3 - 2*f);
    return {reached ? taxiBay.x : taxiStart.x + (taxiGate.x - taxiStart.x)*bend,
            0, taxiStart.z + (taxiGate.z - taxiStart.z)*f};
}

static void taxiRoute(Plot *plot,const TrainingView &v) {
    for (int i = 0; i < 20; i += 2)
        plotLine(plot, routePoint(v.reached, i*.05), routePoint(v.reached, (i+1)*.05), gold, 2);
}

// The cab scope shows the same metre grid as the yard and the debrief.
void yard(Canvas *p,const TrainingView &v) {
    Plot plot{p,{},3.5,640,594,true};
    for (int i=-20;i<=20;i+=5) {
        plotLine(&plot, {-23,0,double(i)},{23,0,double(i)},grid,1);
        plotLine(&plot, {double(i),0,-20},{double(i),0,20},grid,1);
    }
    plotLine(&plot, vec_sub(taxiGate, vec_scale(right, taxiGateHalfWidth)),vec_add(taxiGate, vec_scale(right, taxiGateHalfWidth)),v.reached?faint:gold,4);
    text(p, 640,554,v.reached?"CLEAR":"GATE",11,v.reached?faint:gold,1);
    for (auto centre : {taxiStart,taxiBay}) {
        auto c=centre==taxiStart?faint:v.reached?gold:green;
        for (double side : {-7.,7.})
            plotLine(&plot, vec_add(centre, Vec{side,0,-7}),vec_add(centre, Vec{side,0,7}),c,2);
        plotLine(&plot, vec_add(centre, Vec{-7,0,7}),vec_add(centre, Vec{7,0,7}),c,2);
        plotRing(&plot, centre,1,c);
    }
    taxiRoute(&plot,v);
    Vec nose=rotate(v.attitude, forward), wing=rotate(v.attitude, right);
    plotLine(&plot, vec_sub(v.position, vec_scale(nose, 3)),vec_add(v.position, vec_scale(nose, 3)),white,3);
    for (double side : {-1.,1.})
        plotLine(&plot, vec_add(v.position, vec_scale(wing, (side*2))),vec_add(v.position, vec_scale(nose, 3)),acid,3);
}

static void field(Canvas *p,const TrainingView &v) {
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
            Vec centre = vec_add(floor, vec_scale(a, i * cell));
            Vec extent = vec_scale(b, 10 * cell);
            plotLine(&plot, vec_sub(centre, extent), vec_add(centre, extent), color, 1);
        }
    }
    if (v.lesson==Lesson::Taxi) {
        // Look down the lane. The screen and the exam use the same bay centres and gate.
        for (auto centre : {taxiStart,taxiBay}) {
            auto color=centre.x<0 ? faint : v.reached ? gold : green;
            for (double side : {-7.,7.}) {
                Vec edge=vec_add(centre, vec_scale(right, side));
                plotLine(&plot, vec_add(edge, vec_scale(forward, 7)),vec_sub(edge, vec_scale(forward, 7)),color,3);
            }
            plotLine(&plot, vec_add(centre, Vec{-7,0,7}),vec_add(centre, Vec{7,0,7}),color,3);
            auto label=project(plot, vec_add(centre, vec_scale(right, (centre.x<0?-12:12))));
            text(p, label.x,label.y-8,centre.x<0?"BAY 1":"BAY 2",16,color,.5);
        }
        auto gateColor=v.reached ? faint : gold;
        plotLine(&plot, vec_sub(taxiGate, vec_scale(right, taxiGateHalfWidth)),vec_add(taxiGate, vec_scale(right, taxiGateHalfWidth)),gateColor,4);
        for (double side : {-1.,1.}) {
            auto end=vec_add(taxiGate, vec_scale(right, (side*taxiGateHalfWidth)));
            for (double dz : {-1.,1.})
                plotLine(&plot, end,vec_add(end, Vec{side*2,0,dz}),gateColor,3);
        }
        auto gate=project(plot, taxiGate);
        text(p, gate.x,gate.y-36,v.reached?"CLEAR":"GATE",14,gateColor,.5);
        taxiRoute(&plot,v);
        plotShip(&plot, vec_add(v.position, vec_scale(up, 2.65)),v.attitude,0);
        plotLine(&plot, v.position,vec_add(v.position, vec_scale(rotate(v.attitude, forward), 9)),acid,3);
    } else if (truck) {
        plotBox(&plot, inbound,{}, {1.3,.015,1.16},gold);
        const Model pallet{v.pallet, v.palletYaw};
        part(&plot, pallet, {0, .94, 0}, {1, .66, .73}, v.carried ? acid : gold);
        part(&plot, pallet, {0, .25, 0}, {1, .04, .73}, gold);
        for (double k : {-1., 0., 1.}) {
            part(&plot, pallet, {.86*k, .1, 0}, {.11, .10, .73}, gold);
            if (k) part(&plot, pallet, {.71*k, .94, 0}, {.045, .68, .75}, white);
        }
        const Model forklift{v.position, v.attitude};
        part(&plot, forklift, {0, .75, .2}, {.87, .49, 1.16});
        part(&plot, forklift, {0, 2.64, .1}, {.85, .08, 1.}, acid);
        part(&plot, forklift, {0, 1.59, .52}, {.39, .42, .09}, faint);
        for (double k : {-1., 1.}) {
            for (double z : {-.7, .7}) plotWheel(&plot, forklift, k, z);
            part(&plot, forklift, {k*.72, 1.86, .94}, {.05, .72, .05});
            part(&plot, forklift, {k*.68, 1.5 + v.height*.5, -1.}, {.055, 1.44 + v.height*.5, .075});
            part(&plot, forklift, {k*.46, v.height, -2.1}, {.08, .055, 1.}, acid);
        }
    } else if (port) {
        plotBox(&plot, {0,0,3},{},{5,4,2},faint);
        for (int i=0;i<4;i++) plotBox(&plot, {0,0,-i*.7},{},{3.3,2.1,.04},v.armed?gold:grid);
        plotShip(&plot, vec_add(v.position, vec_scale(rotate(v.attitude, forward), 5.5)),v.attitude,0);
    } else if (burn) {
        plotShip(&plot, {},v.attitude,0);
        for (int i=0;i<32;i++) {
            double z=std::fmod(3.7*i+v.time*16,24.)-12.;
            Vec a{double(i%5)*3-7.,double(i%9)-4.,z};
            plotLine(&plot, a,vec_add(a, vec_scale(forward, 1.1)),faint);
        }
        if (v.power>.01)
            for(double k:{-1.,1.}) {
                Vec a=rotate(v.attitude, {k*3.85,0,4.6});
                plotLine(&plot, a,vec_add(a, vec_scale(rotate(v.attitude, forward), (v.reversing?6:-6))),gold,6);
            }
    } else {
        plotRing(&plot, {},7,green);
        plotRing(&plot, {},6.5,grid);
        plotRing(&plot, {v.position.x,.05,v.position.z},4.8,faint);
        if (v.lesson!=Lesson::Land) {
            plotRing(&plot, vec_scale(up, 10),7,gold);
            for (int i=0;i<8;i++) {
                Vec a{7*std::cos(i*45*rad),0,7*std::sin(i*45*rad)};
                plotLine(&plot, a,vec_add(a, vec_scale(up, 10)),grid);
            }
        }
        auto pos=vec_add(v.position, vec_scale(up, 2.65));
        plotShip(&plot, pos,v.attitude,v.power);
        plotLine(&plot, pos,vec_add(pos, vec_scale(rotate(v.attitude, forward), 9)),acid,3);
    }
    drawFaces(&plot);
    if (v.session==Session::Failed && v.resultTime<1 && v.result=="IMPACT") {
        // Quantise the burst to the same coarse steps as the PC speaker.
        double t=std::floor(v.resultTime*24)/24;
        Vec origin=project(plot, vec_add(v.position, (port?vec_scale(forward, 4):vec_scale(up, 2.5))));
        for (int i=0;i<96;++i) {
            double a=2.4*i, r=(36+(i*73)%225)*std::sqrt(t);
            double x=origin.x+std::cos(a)*r, y=origin.y+std::sin(a)*r+110*t*t;
            double size=(1-t)*(5+i%14);
            box(p, x,y,size,size,i%3==0?red:i%3==1?gold:white);
        }
    }
    // Mask the projected lines outside the viewport.
    box(p, -600,-600,2500,717,ink);
    box(p, -600,523,2500,1700,ink);
    box(p, -600,117,630,406,ink);
    box(p, 747,117,1300,406,ink);
}

static void key(Canvas *p,TouchArea b,std::string_view name, Color c) {
    plate(p, b.x,b.y,b.w,b.h,6,c);
    text(p, b.x+b.w/2,b.y+b.h/2-8,name,16,ink,.5);
}

// The exercise fills the PC display. Keep the centre clear for the cab controls.
void instruments(Canvas *p, const Scene &s, double w, double h) {
    const auto &v = s.school;
    const auto &course = courses[size_t(v.lesson)];
    const Color glass{.008,.035,.047,.93};
    box(p, 0,0,w,41,glass);
    box(p, 0,41,w,2,grid);
    box(p, 0,41,w*v.progress,2,acid);
    for (int i=0; i<3; ++i) line(p, 19+10*i,28,26+10*i,12,i==2?white:acid,4);
    text(p, 58,14,"VECTOR SCHOOL",13,green);
    text(p, 249,13,course.code,15,acid);
    text(p, 291,14,course.title,13,white);
    text(p, w-270,14,v.session==Session::Ready?"READY":fmt("%05.1f S",v.time),13,acid,1);
    text(p, w-18,14,"F1 HELP   ESC MENU",12,white,1);

    std::string status{};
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
    box(p, 0,h-63,w,63,glass);
    box(p, 0,h-63,5,63,acid);
    text(p, 19,h-51,v.objective,15,acid);
    text(p, 19,h-23,v.hint,12,white);
    text(p, w-18,h-51,status,14,gold,1);
}

static void reading(Canvas *p, int i, std::string_view name, std::string_view value, Color color = white) {
    double y = 133 + i*73;
    text(p, 784, y, name, 13, faint);
    text(p, 784, y + 24, value, 23, color);
}

void display(Canvas *p, const Scene &s) {
    const auto &v=s.school;
    box(p, 0,0,1120,630,ink);
    if (v.session==Session::Off) {
        Plot demo{p,{},32,560,305};
        plotRing(&demo, {0,-3,0},7,grid);
        plotShip(&demo, {},turn(vec_scale(up, (s.baySeconds*.32))),0);
        drawFaces(&demo);
        text(p, 560,53,"VECTOR SCHOOL",55,acid,.5);
        text(p, 560,501,"OPERATOR TRAINING",30,green,.5);
        key(p,{393,552,334,59},"CLICK TO START",acid);
        return;
    }
    bool menu=v.session==Session::Menu;
    if (v.paused) {
        text(p, 560,85,"VECTOR SCHOOL",32,acid,.5);
        text(p, 560,156,menu?"COURSE SELECT":courses[size_t(v.lesson)].title,19,white,.5);
        key(p,schoolResume,inExercise(v.session)?"RESUME":"BACK",green);
        if (!menu) {
            text(p, 560,379,v.objective,18,white,.5);
            text(p, 560,422,v.hint,12,green,.5);
            key(p,schoolRetry,"RETRY",gold);
            key(p,schoolMenu,"MODULES",faint);
        }
        key(p,schoolExit,"EXIT PC",white);
        return;
    }
    if (!menu) field(p,v);
    for(int i=0;i<3;i++) {
        int x=32+i*18;
        line(p, x,56,x+12,23,i==2?white:acid,10);
    }
    text(p, 113,27,"VECTOR SCHOOL",25,white);
    text(p, 1090,30,menu?"LUNA TRANSPORT  /  CBT 2.4":courses[size_t(v.lesson)].title,18,green,1);
    box(p, 30,74,1060,2,grid);
    if (menu) {
        text(p, 30,92,"SELECT EXERCISE",15,faint);
        for (int i=0;i<int(courses.size());++i) {
            auto b=lessonButton(i);
            auto course=courses[i];
            bool live=unlocked(Lesson(i),s.phone.licence);
            plate(p, b.x,b.y,b.w,b.h,6,live?tile:Color{.03,.08,.09,1});
            box(p, b.x,b.y+4,6,b.h-8,live?acid:grid);
            text(p, 55,b.y+17,course.code,22,live?acid:faint);
            text(p, 127,b.y+19,course.title,19,live?white:faint);
            text(p, 672,b.y+21,v.passed[i]?"PASS":live?"PLAY >":course.needs==ShipRating::C?"NEEDS C":"NEEDS B",
                   15,v.passed[i]?acid:live?green:gold,1);
        }
        plate(p, 725,124,365,392,8,tile);
        text(p, 750,151,s.phone.licence.holder.name + " / 041-803",12,white);
        text(p, 750,198,"LICENCE REGISTER",14,faint);
        auto card=s.phone.licence;
        for (int i=0;i<5;i++) {
            bool valid=i==0?card.forklift:int(card.ship)>=i;
            text(p, 750,230+35*i,std::array{"F  LIFT","T  TAXI","C  SURFACE","B  ORBIT","A  TRANSFER"}[i],16,white);
            text(p, 1065,230+35*i,valid?"VALID":"---",16,valid?acid:faint,1);
        }
        text(p, 750,414,"PASS ALL MODULES IN A",14,green);
        text(p, 750,440,"CLASS TO CERTIFY.",14,green);
        text(p, 750,476,"RESULTS SYNC TO CT-4",13,faint);
    } else {
        text(p, 30,89,v.hint,15,white);
        if (v.lesson==Lesson::Forks) {
            reading(p, 0,"FORK HEIGHT",fmt("%.0f CM",v.height*100));
            reading(p, 1,"SPEED",fmt("%+.1f M/S",v.speed));
            reading(p, 2,"BAY OFFSET",fmt("%+.2f M",v.gap),gold);
            reading(p, 3,"PALLET",v.carried?"ON FORKS":"ON FLOOR");
        } else if (v.lesson==Lesson::Taxi) {
            reading(p, 0,"SPEED",fmt("%+.1f KM/H",3.6*v.speed));
            reading(p, 1,"SIDE OFFSET",fmt("%+.1f M",v.position.x-taxiBay.x),gold);
            reading(p, 2,v.reached?"BAY DEPTH":"TO GATE",fmt("%+.1f M",v.reached?v.gap:-v.gap),gold);
            reading(p, 3,"HEADING",fmt("%+.1f DEG",v.degrees));
        } else if (v.lesson==Lesson::Dock) {
            reading(p, 0,"GAP",fmt("%.2f M",v.gap));
            reading(p, 1,"CLOSING",fmt("%+.2f M/S",v.speed),gold);
            reading(p, 2,"OFFSET",fmt("%.2f M",std::hypot(v.position.x,v.position.y)));
        } else if (v.lesson==Lesson::Burn) {
            reading(p, 0,"INERTIAL",fmt("%.0f M/S",v.speed));
            reading(p, 1,"SPEED LOST",fmt("%+.1f M/S",v.gap),gold);
            reading(p, 2,"REVERSER",v.moving?"IN TRANSIT":v.reversing?"DEPLOYED":"STOWED");
            reading(p, 3,"THROTTLE",fmt("%.0f %%",100*v.throttle));
        } else {
            reading(p, 0,"HEIGHT",fmt("%.2f M",v.height));
            reading(p, 1,"CLIMB",fmt("%+.2f M/S",v.speed),gold);
            reading(p, 2,"THROTTLE",fmt("%.1f %%",100*v.throttle));
            if(v.lesson==Lesson::Turn) {
                reading(p, 3,"YAW RATE",fmt("%+.1f DEG/S",v.spin));
                reading(p, 4,"TURN",fmt("%.0f DEG",v.degrees));
            } else if(v.lesson==Lesson::Hover) reading(p, 3,"HOLD",fmt("%.1f / 10 S",10*v.progress),acid);
        }
        box(p, 30,117,717,41,tile);
        text(p, 44,129,v.objective,17,acid);
        text(p, 732,130,fmt("%.1f S",v.time),15,green,1);
        box(p, 30,516,717,7,grid);
        box(p, 30,516,v.session==Session::Passed?717:717*v.progress,7,v.session==Session::Failed?red:acid);
        plate(p, 113,454,551,47,8,v.session==Session::Passed?acid:red);
        text(p, 388,469,v.result,18,ink,.5);
        key(p,schoolRetry,"RETRY",gold);
        key(p,schoolMenu,"MODULES",faint);
        text(p, 425,573,v.lesson==Lesson::Forks ? "KEEP THE LOAD LOW" :
               v.lesson==Lesson::Taxi ? "AMBER LINE / FOLLOW ROUTE" : "WHEEL OR +/-   SHIFT FINE",14,faint);
    }
    key(p,schoolExit,"EXIT PC",white);
}
} // namespace school
