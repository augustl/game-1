#include "flight.hpp"
#include <algorithm>
#include <utility>

namespace {
constexpr int width = Coating::width, rows = Coating::rows;

// Keep these coordinates in sync with grime.glsl. Project the curved
// shoulder and the wall onto one strip so runoff crosses their join.
int cell(Vec p) {
    double x = std::abs(p.x);
    bool pod = x > 3.07;
    bool rear = p.z > (pod ? -1.38 : -.32);
    bool front = p.z < (pod ? -8.83 : p.y > 4.48 ? -7.49 + .82*(p.y-4.42) : -9.42);
    int panel = rear ? 0 : front ? 1 : (pod ? 4 : 2) + (p.x > 0);
    double u = panel < 2 ? 7.2 + p.x : 1 - p.z;
    double v = p.y;
    if (panel >= 2)
        v += pod ? .8 * std::max(0.,6.1-x) * std::clamp(p.y-3.,0.,1.)
                 : .8 * std::max(0.,2.86-x) * std::clamp(p.y-3.4,0.,1.);
    return (panel*rows + std::clamp(int(v*10),0,rows-1))*width + std::clamp(int(u*10),0,width-1);
}

void clip(double *enter, double *leave, double a, double b) {
    if (b > 0) *leave = std::min(*leave,-a/b);
    else if (b < 0) *enter = std::max(*enter,-a/b);
    else if (a > 0) *leave = -1;
}

double section(Vec origin, Vec d, double hit, Vec centre, Vec size, bool round, double bottom) {
    Vec p = vec_sub(origin, centre);
    double enter = 0, leave = hit;
    clip(&enter, &leave, p.z-size.z,d.z);
    clip(&enter, &leave, -p.z-size.z,-d.z);
    clip(&enter, &leave, bottom-origin.y,-d.y);
    if (round) {
        double x=p.x/size.x, y=p.y/size.y, dx=d.x/size.x, dy=d.y/size.y;
        double a=dx*dx+dy*dy, b=x*dx+y*dy, c=x*x+y*y-1;
        double disc=b*b-a*c;
        if (disc<0 || (a==0 && c>0)) return hit;
        if (a>0) {
            enter=std::max(enter,(-b-std::sqrt(disc))/a);
            leave=std::min(leave,(-b+std::sqrt(disc))/a);
        }
        if (centre.x == 0) clip(&enter, &leave, .82*p.y-p.z-size.z,.82*d.y-d.z);
    } else {
        clip(&enter, &leave, p.x-size.x,d.x);
        clip(&enter, &leave, -p.x-size.x,-d.x);
        clip(&enter, &leave, p.y-size.y,d.y);
        if (centre.z < -8.) {
            clip(&enter, &leave, .46*p.y-p.z-size.z,.46*d.y-d.z);
            clip(&enter, &leave, -.68*p.y-p.z-size.z,-.68*d.y-d.z);
        }
    }
    return enter <= leave ? enter : hit;
}

// First impact on the pressure envelope. The small lamps, tyres and
// trim share their backing panel. Hollow exhausts stop the spray too.
double reach(Vec origin, Vec d) {
    double hit = 10.;
    hit = section(origin, d, hit, {0,2.7,-3.76},{2.86,1.8,3.82},false,.43);
    hit = section(origin, d, hit, {0,4.42,-3.88},{3.05,1.67,3.7},true,4.42);
    hit = section(origin, d, hit, {0,2.58,-9.16},{2.47,1.87,1.79},false,1.05);
    for (double side : {-1.,1.}) {
        hit = section(origin, d, hit, {4.46*side,3.18,-5.25},{1.63,1.63,4.1},true,0);
        for (double y : {1.82,4.54})
            hit = section(origin, d, hit, {4.46*side,y,.74},{1.12,.105,.86},false,y-.105);
        hit = section(origin, d, hit, {6.25*side,2.91,-5.31},{.54,.54,2.72},true,0);
    }
    return hit;
}

void spray(Coating *f, const Wash &w) {
    Lance gun = lance(w);
    auto vertical = cross(gun.lateral, gun.aim);
    // Rotate a sunflower pattern between pump strokes to break up
    // tracks at grazing incidence. Wider, softer fan on the foam lance.
    for (int i=0; i<900; ++i) {
        double a = i*2.39996323 + w.ticks*.19;
        double radius = std::sqrt((i+.5)/900.) * (w.rinse ? .105 : .158);
        Vec d = unit(vec_add(gun.aim, vec_scale((vec_add(vec_scale(gun.lateral, std::cos(a)), vec_scale(vertical, std::sin(a)))), radius)));
        double distance = reach(gun.tip, d);
        if (distance >= 10) continue;
        Film &t = f->cells[cell(vec_add(gun.tip, vec_scale(d, distance)))];
        if (w.rinse) {
            float lifted = t.soil * (.0016f + .038f*t.softened);
            t.soil -= lifted;
            t.mud += lifted;
            t.water += .044f;
            t.foam *= .93f;
        } else {
            t.foam = std::min(1.f,t.foam+.045f);
            t.water += .007f;
        }
    }
}

void pour(Film *below, float out, float mud, float soap, float fraction) {
    // Some grit sticks as the stream crosses each 10 cm of paint.
    // Foam keeps more in suspension. Clear water carries no grit.
    float incoming = mud * fraction;
    float exposed = std::max(0.f, 1.f - below->soil);
    float deposit = incoming * .065f * exposed / (1 + 3 * below->foam);
    below->soil += deposit;
    below->water += out*fraction;
    below->mud += incoming - deposit;
    below->foam += soap*fraction;
}

bool runoff(Coating *f) {
    bool flowing = false;
    // Visit the bottom first. A parcel can move at most one row this
    // step. Water carries suspended soil and a little detergent with it.
    for (int i=0; i<int(f->cells.size()); ++i) {
        Film &t = f->cells[i];
        if (t.water+t.foam+t.softened+t.mud <= 0) continue;
        flowing = true;
        t.softened += .047f*t.foam*(1-t.softened);
        t.softened = std::max(0.f,t.softened-.00055f);
        t.foam = std::max(0.f,t.foam*.998f-.00024f);
        t.water = std::max(0.f,t.water-.0008f);
        if (t.water==0) {
            t.soil += t.mud;
            t.mud = 0;
            continue;
        }
        float mobile = std::max(0.f,t.water-.035f-.13f*t.foam);
        if (!mobile) continue;
        // Fixed variations in flow resistance form narrow rivulets.
        unsigned seed = unsigned(i)*2654435761u;
        float out = mobile*(.28f+.35f*(seed >> 24)/255.f)/(1+2*t.foam);
        float mud = t.mud*(out/t.water);
        float soap = t.foam*.32f*(out/t.water);
        t.water -= out;
        t.mud -= mud;
        t.foam -= soap;
        if (i/width%rows == 0) {
            f->drainedMud += mud;
            f->drainedWater += out;
            continue;
        }
        int offset = (seed & 256) ? 1 : -1;
        if (i%width==0 || i%width==width-1) offset = 0;
        pour(&f->cells[i-width], out, mud, soap, .85f);
        pour(&f->cells[i-width+offset], out, mud, soap, .15f);
    }
    return flowing;
}

void moveLift(Wash *w, const Controls &c) {
    Vec lateral{std::cos(w->yaw),0,std::sin(w->yaw)};
    Vec travel = vec_add(vec_scale(lateral, c.thrustAxes.x), vec_scale(cross(lateral,up), c.thrustAxes.z));
    double speed = c.fine ? .5 : 2.9-.23*w->platform.y;
    Vec request = vec_sub(vec_scale(travel, (speed/std::max(1.,length(travel)))), vec_scale(up, (1.55*c.rotation.y)));
    w->velocity = vec_add(w->velocity, vec_scale(vec_sub(request, w->velocity), (dt*6.)));
    auto &p = w->platform;
    auto &v = w->velocity;
    auto move = [](double *x, double *rate, double low, double high) {
        *x += *rate*dt;
        if (*x<low || *x>high) *rate=0;
        *x = std::clamp(*x,low,high);
    };
    // Keep the chassis outside the hull and both exhaust assemblies.
    bool alongside = p.z > -12.25 && p.z < 2.96;
    // The basket fits between the two reversers behind the cargo doors.
    if (alongside && p.z > 0 && std::abs(p.x)<2.)
        move(&p.x,&v.x,-1.92,1.92);
    else
        move(&p.x,&v.x,alongside && p.x>0 ? 8.15 : -13.,alongside && p.x<0 ? -8.15 : 13.);
    bool across = std::abs(p.x)<8.15;
    double aft = std::abs(p.x)<=1.92 ? 1.24 : 2.96;
    move(&p.z,&v.z,across && p.z>0 ? aft : -17.,across && p.z<0 ? -12.25 : 7.);
    move(&p.y,&v.y,.69,7.65);
}
} // namespace

Lance lance(const Wash &w) {
    Vec eye = vec_add(w.platform, vec_scale(up, 1.61));
    Vec side{std::cos(w.yaw),0,std::sin(w.yaw)};
    Vec aim = vec_add(vec_scale(cross(up,side), std::cos(w.pitch)), vec_scale(up, std::sin(w.pitch)));
    Vec tip = vec_sub(vec_add(vec_add(eye, vec_scale(aim, .85)), vec_scale(side, .19)), vec_scale(cross(side,aim), .16));
    return {eye, aim, side, tip, reach(tip, aim)};
}

State washStart() {
    auto s = dispatch();
    s.wash.finish.dust = .93;
    service(&s, {.serviceBay = true});
    return s;
}

bool canService(const State &s) {
    if (inBay(s) || s.phase != Phase::Parked || length(s.velocity) > .01 ||
        s.ground.shutter.travel || s.ground.airstair.travel ||
        s.phone.held || s.player.move.remaining) return false;
    for (const auto &bridge : s.ground.bridges)
        if (bridge.stroke) return false;
    return true;
}

void service(State *s, const Controls &c) {
    Wash &w = s->wash;
    if (c.serviceBay || c.reset) {
        bool reset = w.active && c.reset;
        for (auto &o : s->maintenance.loops) o.testTicks = 0;
        Coating film = w.finish.film && !reset ? *w.finish.film : Coating{};
        // The shortcut skips the drying cycle. Only the mud that reached
        // the drain leaves the ship. Wet streaks settle back on the paint.
        for (Film &t : film.cells) {
            float soil = t.soil + t.mud + std::min(float(w.finish.dust), std::max(0.f, 1.f - t.soil));
            t = {.soil = reset ? .93f : soil};
        }
        if (reset) {
            w = {.finish = hullFinish(std::move(film)), .active = true};
        } else {
            w.finish = hullFinish(std::move(film));
            w.active = !w.active;
            w.flowing = w.spraying = false;
            w.velocity = {};
        }
        return;
    }
    ++w.ticks;
    if (c.seat) w.hands = !w.hands;
    maintain(s,c);
    w.yaw += c.panX*.0026;
    w.pitch = std::clamp(w.pitch-c.panY*.0026,-1.42,1.45);
    moveLift(&w,c);
    w.rinse = c.rinse;
    w.spraying = !w.hands && (c.rinse || c.foam);
    if (w.ticks % 4 || (!w.spraying && !w.flowing)) return;
    Coating film = *w.finish.film;
    if (w.spraying) spray(&film, w);
    w.flowing = runoff(&film);
    w.finish = hullFinish(std::move(film), w.finish.dust);
}
