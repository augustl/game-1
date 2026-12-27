#include "canvas.hpp"
#include "hud.hpp"
#include "menu.hpp"
#include "freight.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>

namespace {
using panel::Color;
constexpr Color mint{.42, 1, .84, 1}, paper{.91, .98, .99, 1}, amber{1, .67, .28, 1};
constexpr Color magenta{1, .49, .91, 1};
constexpr Color alarm{1, .32, .24, 1}, dim{.57, .71, .76, 1}, hair{.46, .69, .72, .55};
constexpr Color glass{.017, .047, .068, .86}, black{.01, .023, .036, .98};

using panel::Canvas;
using panel::fmt;
std::string metres(double n) {
    return n >= 1000 ? fmt("%.2f KM", n / 1000) : fmt("%.1f M", n);
}

void radar(Canvas *p, double x, double y, const Instruments &h) {
    circle(p, x, y, 41, hair);
    circle(p, x, y, 22, hair, 1);
    line(p, x - 47, y, x - 36, y, dim);
    line(p, x + 47, y, x + 36, y, dim);
    line(p, x, y - 46, x, y - 38, paper, 2);
    // The scope points directly at the fix. The director shows how to intercept the leg.
    double rightM = h.director ? h.director->fixRight : h.padRight;
    double aheadM = h.director ? h.director->fixAhead : h.padAhead;
    double k = 36 / std::max(48., std::hypot(rightM, aheadM));
    double px = x + rightM * k, py = y - aheadM * k;
    bool pad = !h.director || waypoint(h.director->fix).pad;
    circle(p, px, py, pad ? std::max(4., padRadius * k) : 4., pad ? amber : magenta, 2);
    double dv = 34 / std::max(5., h.speed);
    line(p, x, y, x + h.driftRight * dv, y - h.driftAhead * dv, mint, 2.4);
    line(p, x - 5, y + 4, x, y - 4, paper, 2);
    line(p, x + 5, y + 4, x, y - 4, paper, 2);
}

constexpr Color rubber{.044, .055, .062, 1}, metal{.19, .22, .24, 1}, edge{.36, .4, .41, 1};
constexpr Color lcd{.025, .065, .066, 1}, orange{.97, .46, .12, 1};

void screw(Canvas *p, double x, double y) {
    circle(p, x, y, 3, rubber, 3);
    circle(p, x, y, 2, edge, 2);
    line(p, x - 2, y + 2, x + 2, y - 2, rubber);
}

void bezel(Canvas *p, double x, double y, double w, double h) {
    plate(p, x - 3, y - 2, w + 6, h + 7, 10, black);
    plate(p, x, y, w, h, 8, edge);
    plate(p, x, y + 2, w, h - 2, 8, metal);
    plate(p, x + 6, y + 6, w - 12, h - 11, 4, rubber);
    box(p, x + 11, y + 11, w - 22, h - 22, lcd);
    box(p, x + 12, y + 11, w - 24, 2, hair);
    for (double u : {x + 5, x + w - 5})
        for (double v : {y + 6, y + h - 6})
            screw(p, u, v);
}

void bodyRange(Canvas *p, int y, const char *name, BodyReading body) {
    text(p, 965, y, name, 12, paper);
    auto km = fmt("%.0f",body.altitude*.001);
    text(p, 1091, y, km, std::min(13.,67./km.size()), mint, 1);
    auto speed = fmt("%+.0f",body.closing);
    text(p, 1174, y, speed, std::min(13.,76./speed.size()), mint, 1);
}

void navUnit(Canvas *p, const Scene &s) {
    const auto &a = s.hud;
    plate(p, 949, 289, 240, 110, 8, rubber);
    box(p, 955, 295, 228, 98, lcd);
    if (s.station.display) {
        const auto &v = s.station;
        bool sliding = attached(v.mode);
        double speed = v.relative.velocity.z;
        text(p, 967, 305, fmt("L%02.0f", v.number), 16, paper);
        text(p, 1172, 305, v.status, 16, v.mode == Capture::Free ? amber : mint, 1);
        text(p, 967, 337, sliding ? "SEAL" : "GAP", 13, dim);
        text(p, 1172, 334, fmt("%.2f M", sliding ? length(v.relative.point) : v.gap), 16, paper, 1);
        text(p, 967, 368, "CLOSE", 13, dim);
        text(p, 1172, 365, fmt("%+.2f M/S", std::abs(speed)<.005 ? 0 : speed), 15,
               speed > captureSpeed ? alarm : mint, 1);
        return;
    }
    if (s.system.showRanges) {
        text(p, 965, 305, "KM", 11, dim);
        text(p, 1091, 305, "ALT", 11, dim, 1);
        text(p, 1174, 305, "M/S IN", 11, dim, 1);
        bodyRange(p, 334, "HOME", s.system.planet);
        bodyRange(p, 364, "MOON", s.system.lunar);
        return;
    }
    if (a.taxiDisplay || a.engines.parkingWarning) {
        text(p, 966, 305, s.steering == Steering::Taxi ? "TAXI" : "IDLE", 14, paper);
        if (a.engines.parkingWarning) {
            box(p,1049,298,130,28,amber);
            text(p,1114,305,"PARK SET",14,black,.5);
        } else text(p, 1173, 305, s.ground.parking ? "PARK SET" : "PARK FREE", 12, amber, 1);
        text(p, 966, 334, fmt("%.1f", 3.6 * std::abs(s.ground.gear.speed)), 21, mint);
        text(p, 1066, 341, "KM/H", 12, dim);
        text(p, 1173, 339, s.ground.gear.speed < 0 ? "REV" : s.ground.gear.speed > 0 ? "FWD" : "---", 12, paper, 1);
        if (liveExercise(s.school) && s.school.lesson==Lesson::Taxi) {
            text(p, 966,370,s.school.reached ? "BAY 2" : "GATE",12,dim);
            text(p, 1173,369,fmt("%+.1f M",s.school.gap),13,paper,1);
            return;
        }
        text(p, 966,370,depots[size_t(s.depot)].padLabel,12,dim);
        text(p, 1173,369,fmt("%+.1f M",a.gearPoint.z),13,paper,1);
    } else {
        radar(p, 1007, 344, a);
        const auto &d = a.director;
        Fix id = d ? d->fix : a.targetPad;
        auto fix = waypoint(id);
        double range = d ? d->range : a.padDistance;
        double bearing = d ? std::atan2(d->fixRight, d->fixAhead) : std::atan2(a.padRight, a.padAhead);
        text(p, 1115, 307, fix.pad ? "PAD " + std::string(fix.code) : std::string(fix.name), 13, paper, .5);
        text(p, 1115, 337, metres(range), 13, fix.pad ? amber : magenta, .5);
        text(p, 1115, 366, range <= padRadius ? "ON SITE" : fmt("%+.0f DEG", bearing / rad), 11, mint, .5);
    }
}

void handset(Canvas *p, const Phone &phone);

void phoneDock(Canvas *p, const Phone &phone, bool docked) {
    if (docked) {
        // The very same handset face occupies a smaller area on the instrument sheet.
        float scale = p->scale;
        p->scale *= .435f;
        p->ox = 958 / .435;
        p->oy = 419 / .435;
        handset(p, phone);
        p->scale = scale;
        p->ox = p->oy = 0;
        return;
    }
    // The spring arms and magnetic contact stay behind when the phone comes out.
    plate(p, 950, 474, 164, 246, 12, rubber);
    plate(p, 967, 490, 130, 203, 12, metal);
    circle(p, 1032, 570, 45, rubber, 10);
    circle(p, 1032, 570, 38, edge, 2);
    for (int i = 0; i < 5; i++)
        box(p, 1013 + 8 * i, 569, 5, 7, amber);
    text(p, 1032, 634, "MAG DOCK", 11, paper, .5);
    text(p, 1032, 657, "12 V OUT", 9, dim, .5);
}

double rounded(double n, double step) {
    return std::abs(n) < .5*step ? 0. : n;
}

void scopeRow(Canvas *p, int i, std::string_view label, std::string_view value, Color colour) {
    text(p, 743,538+40*i,label,10,dim,1);
    text(p, 743,553+40*i,value,std::min(14.,80./value.size()),colour,1);
}

void scopeShip(Canvas *p, double x, double y, double yaw, double size) {
    double dx = std::sin(yaw)*size, dy = -std::cos(yaw)*size;
    for (int k : {-1,1}) {
        double u = x-dx*.65+k*dy*.59, v = y-dy*.65-k*dx*.59;
        line(p, x+dx,y+dy,u,v,paper,2);
        line(p, x,y,u,v,paper,2);
    }
}

Vec padMark(double x, double y, double yaw, double u, double v) {
    return Vec{x+u*std::cos(yaw)+v*std::sin(yaw),
               y-u*std::sin(yaw)+v*std::cos(yaw),0};
}

// A fixed scale on the lane lets the pilot see the whole turn. At the
// buffers the reference moves to the sill, where the contact shoes are.
void surfaceScope(Canvas *p, const Scene &s) {
    const auto &h = s.hud;
    const auto &a = s.dock.approach;
    bool landing = h.surface == SurfacePage::Landing;
    bool close = h.surface == SurfacePage::Coupling;
    text(p, 537,512,landing ? "LAND" : close ? "DOCK" : "TAXI",14,mint);
    double yaw = rounded(a.yaw/rad,.1);
    if (landing) text(p, 627,513,fmt("Y%+.1f",yaw),10,dim,.5);
    text(p, 742,512,depots[size_t(s.depot)].padLabel,13,paper,1);
    line(p, 536,532,744,532,hair);
    line(p, 655,537,655,652,hair);
    if (landing) {
        // Nose up. Keep the entire pad in view, and cap the two-second
        // velocity predictor at the edge of the glass.
        double k = 53 / std::max(48., h.padDistance + padRadius);
        double x = 595+h.padRight*k, y = 595-h.padAhead*k;
        line(p, 540,595,650,595,hair);
        line(p, 595,540,595,650,hair);
        circle(p, x,y,padRadius*k,h.onPad ? mint : amber,2);
        circle(p, x,y,2.5,mint,2);
        // The paired bars point from the pad towards the loading lane.
        double r = padRadius*k;
        for (int sign : {-1,1}) {
            double offset = sign * .23 * r;
            Vec near = padMark(x, y, a.yaw, offset, .46 * r);
            Vec far = padMark(x, y, a.yaw, offset, .96 * r);
            line(p, near.x,near.y,far.x,far.y,mint,2);
        }
        double t = std::min(2*k, 51/std::max(.01,h.speed));
        double u = 595+h.driftRight*t, v = 595-h.driftAhead*t;
        line(p, 595,595,u,v,magenta,2);
        circle(p, u,v,3,magenta,2);
        scopeShip(p, 595,595,0,9);
        scopeRow(p, 0,"AGL M",fmt("%.1f",h.clearance),paper);
        scopeRow(p, 1,"V/S M/S",fmt("%+.1f",h.climb),h.climb < -safeSink ? amber : mint);
        scopeRow(p, 2,"DRIFT M/S",fmt("%.1f",h.speed),h.speed > safeDrift ? amber : mint);
        Color tilt = h.bankTilt > safeTilt/rad ? amber : paper;
        text(p, 537,663,fmt("P %+.1f",rounded(h.pitch,.1)),12,tilt);
        text(p, 743,663,fmt("B %+.1f",rounded(h.bank/rad,.1)),12,tilt,1);
        return;
    }
    if (!close) {
        // Pad above, depot below. The triangle points out of the windscreen.
        double k = 109 / (dockStop+padRadius);
        double x = 595, y = 541+padRadius*k;
        circle(p, x,y,padRadius*k,s.atPad ? mint : dim,2);
        for (int side : {-1,1}) {
            double edge = x+side*taxiHalfWidth*k;
            line(p, edge,y+23*k,edge,y+dockStop*k,dim,2);
        }
        line(p, x,y,x,y+dockStop*k,hair);
        line(p, x-7,y+dockStop*k,x+7,y+dockStop*k,amber,3);
        scopeShip(p, x+std::clamp(h.gearPoint.x*k,-47.,47.),std::clamp(y+h.gearPoint.z*k,544.,645.),a.yaw,8);
    } else {
        // Expand lateral and longitudinal scales independently. The box
        // marks the actual contact tolerances, even when the ship is skew.
        double sx = 50 / std::max(2*lateralTolerance,std::abs(a.offset));
        double sy = 49 / std::max(2*contactTravel,std::abs(a.gap));
        double x = 595+a.offset*sx, y = 595-a.gap*sy;
        line(p, 541,595,649,595,hair);
        line(p, 595,541,595,649,hair);
        for (int side : {-1,1}) {
            double u = lateralTolerance*sx, v = contactTravel*sy;
            line(p, 595-u,595+side*v,595+u,595+side*v,mint,2);
            line(p, 595+side*u,595-v,595+side*u,595+v,mint,2);
        }
        circle(p, x,y,4,a.contact ? mint : amber,2);
        scopeShip(p, x,y,a.yaw,9);
    }
    scopeRow(p, 0,"GAP M",fmt(close ? "%.2f" : "%.1f",rounded(a.gap,close ? .01 : .1)),std::abs(a.gap)<=contactTravel ? mint : paper);
    scopeRow(p, 1,close ? "SILL CM" : "SILL M",fmt(close ? "%+.0f" : "%+.1f",close ? rounded(100*a.offset,1) : rounded(a.offset,.1)),
        std::abs(a.offset)<=lateralTolerance ? mint : amber);
    scopeRow(p, 2,"YAW DEG",fmt("%+.1f",yaw),std::abs(a.yaw)<=angleTolerance ? mint : amber);
    if (a.contact) {
        plate(p, 533,656,103,26,4,mint);
        text(p, 584.5,663,s.dock.banner,12,black,.5);
    } else text(p, 537,663,close ? "NO LINK" : "SILL",12,dim);
    text(p, 743,663,fmt("%+.2f M/S",rounded(s.ground.gear.speed,.01)),11,paper,1);
}

void attitude(Canvas *p, const Scene &s) {
    auto &a = s.hud;
    bezel(p, 518, 492, 244, 204);
    if (s.station.display) {
        text(p, 537, 512, "AFT CAM", 12, paper);
        text(p, 742, 512, s.station.status, 12, mint, 1);
        const double speed = s.station.relative.velocity.z;
        text(p, 640, 661, fmt("CLOSE %+.2f M/S", std::abs(speed)<.005 ? 0 : speed),
               13, speed > captureSpeed ? alarm : mint, .5);
        return;
    }
    if (liveExercise(s.school) && s.school.lesson==Lesson::Taxi) return school::yard(p,s.school);
    if (a.surface != SurfacePage::Navigation) return surfaceScope(p,s);
    text(p, 635, 515, fmt("HDG %03.0f", std::fmod(std::round(a.heading) + 360, 360)), 10, paper, .5);
    const Director *fd = !a.taxiDisplay && a.director ? &*a.director : nullptr;
    text(p, 536, 515, s.computer.inertial ? "INERT" : s.body == practice ? "PLANET" : "MOON", 9, dim);
    if (fd) {
        auto &d = *fd;
        auto fix = waypoint(d.fix);
        text(p, 743, 515, fix.name, 9, magenta, 1);
        text(p, 555, 555, "GND", 10, dim, .5);
        text(p, 555, 575, fmt("%.0f", a.speed), 13, paper, .5);
        text(p, 555, 597, fmt("%.0f", d.targetSpeed), 13, magenta, .5);
        text(p, 725, 555, "ALT", 10, dim, .5);
        text(p, 725, 575, fmt("%.0f", a.clearance), a.clearance >= 1000 ? 9 : 13, paper, .5);
        text(p, 725, 597, fmt("%.0f", d.targetHeight), 13, magenta, .5);
        text(p, 555, 631, d.brake ? "BRAKE" : d.landing ? "LAND" : "FD", 9, d.brake ? amber : mint, .5);
        text(p, 725, 631, fix.code, 10, dim, .5);
        text(p, 640, 670, metres(d.range), 8, magenta, .5);
    }
    if (s.system.showRanges && !fd) {
        text(p, 555, 551, "HOME", 9, dim, .5);
        text(p, 725, 551, "MOON", 9, dim, .5);
        for (int i=0;i<2;++i) {
            auto pass = i ? s.system.lunar : s.system.planet;
            double x = i ? 725 : 555;
            text(p, x, 572, "PE KM", 9, paper, .5);
            auto km = fmt("%.1f",pass.periapsis*.001);
            text(p, x, 596, km, std::min(10.,48./km.size()), pass.periapsis<0 ? amber : mint, .5);
        }
    }
    // Clip pitch lines to the round artificial horizon.
    double cx = 640, cy = 600;
    double nx = -std::sin(a.bank), ny = std::cos(a.bank);
    for (int i = -55; i <= 55; i++) {
        double d = std::sqrt(55. * 55 - i * i);
        Color c = i < 2 * a.pitch ? Color{.085, .225, .29, 1} : Color{.28, .18, .11, 1};
        line(p, cx + nx * i - ny * d, cy + ny * i + nx * d, cx + nx * i + ny * d, cy + ny * i - nx * d,
               c, 1.6);
    }
    for (int n = -90; n <= 90; n += 10) {
        double v = (a.pitch - n) * 2;
        if (std::abs(v) > 50) continue;
        double d = n == 0 ? std::sqrt(55. * 55 - v * v) : 14;
        line(p, cx + nx * v - ny * d, cy + ny * v + nx * d, cx + nx * v + ny * d, cy + ny * v - nx * d,
               paper, n ? 1 : 2);
    }
    circle(p, cx, cy, 56, hair, 2);
    for (int k : {-1, 1}) {
        line(p, cx + k * 32, cy, cx + k * 8, cy, amber, 3);
        line(p, cx + k * 8, cy, cx, cy + 6, amber, 3);
    }
    if (fd) {
        double x = cx + 32 * std::clamp(fd->lateralCue, -1., 1.);
        double y = cy - 32 * std::clamp(fd->verticalCue, -1., 1.);
        line(p, x, cy - 35, x, cy + 35, magenta, 2.6);
        line(p, cx - 35, y, cx + 35, y, magenta, 2.6);
    }
    text(p, 535, 670, fmt("P %+.1f", a.pitch), 9, mint);
    text(p, 745, 670, fmt("T %.1f", a.bankTilt), 9, a.bankTilt > 12 ? amber : mint, 1);
}

void liftPlacard(Canvas *p, const Scene &s) {
    // Printed on the instrument hood. Only the gauge below responds to a change of load.
    constexpr Color enamel{.81, .8, .69, 1}, ink{.09, .105, .11, 1}, ochre{.97, .67, .17, 1};
    plate(p, 111, 376, 239, 124, 12, rubber);
    plate(p, 115, 380, 231, 116, 9, edge);
    plate(p, 117, 382, 227, 112, 7, metal);
    plate(p, 126, 388, 209, 100, 4, enamel);
    box(p, 126, 388, 209, 24, ochre);
    text(p, 137, 395, s.ship.type.model, 11, ink);
    text(p, 323, 395, "LEVEL LIFT", 11, ink, 1);
    box(p, 126, 412, 209, 2, ink);
    text(p, 137, 421, "LUNAR", 11, ink);
    text(p, 323, 420, fmt("%.0f %%", 100 * s.hud.lunarLift), 13, ink, 1);
    box(p, 136, 439, 189, 1, edge);
    text(p, 137, 447, "TERRESTRIAL", 11, ink);
    text(p, 323, 446, fmt("%.0f %%", 100 * s.hud.terrestrialLift), 13, ink, 1);
    box(p, 126, 465, 209, 23, ink);
    text(p, 230, 472, fmt("AT %.0f T GROSS", s.ship.type.referenceKg / 1000), 10, enamel, .5);
    for (double x : {121, 340})
        for (double y : {402, 475})
            screw(p, x, y);
}

void oilLamp(Canvas *p, double y, int x, int w, std::string_view label, bool on, Color ink) {
    plate(p, x,y-4,w,19,3,on ? ink : metal);
    text(p, x+w*.5,y+1,label,9,on ? black : dim,.5);
}

// Independent pressure switches and temperature senders in each oil circuit.
void oilMonitor(Canvas *p, const Scene &s) {
    plate(p, 108,292,268,79,5,rubber);
    text(p, 118,300,"OIL",10,paper);
    text(p, 185,300,"BAR",10,dim,1);
    text(p, 228,300,"C",10,dim,1);
    text(p, 297,300,"ENGINE",10,paper,.5);
    for (int i=0; i<2; ++i) {
        const auto &v = s.oil[i];
        double y = 320 + 24*i;
        text(p, 115,y,i ? "LIFT" : "MAIN",9,paper);
        text(p, 186,y,fmt("%.1f",v.bar),10,v.lowPressure ? alarm : mint,1);
        text(p, 228,y,fmt("%.0f",s.maintenance.loops[i].temperature),10,v.hot ? alarm : mint,1);
        oilLamp(p, y, 235,43,v.seized ? "FAIL" : "OIL P",v.lowPressure || v.seized,alarm);
        oilLamp(p, y, 281,41,v.hot ? "HOT" : "FILT",v.hot || v.restriction,v.hot ? alarm : amber);
        oilLamp(p, y, 325,43,"DOOR",v.open,amber);
    }
}

void partTag(Canvas *p, int x, const std::optional<Part> &part) {
    text(p, x,381,part ? fmt("%.2f H",part->hours) : "EMPTY",21,
           !part ? alarm : part->hours >= inspectionHours ? amber : paper,.5);
}

// The lock uses its own sheet for lettering behind the physical parts.
void cabinetLabels(Canvas *p, const Scene &s) {
    const auto &m = s.maintenance;
    constexpr Color enamel{.79,.81,.75,1};
    for (int i=0; i<2; ++i) {
        auto &o = m.loops[i];
        p->ox = 920*i;
        box(p, 0,0,900,500,metal);
        box(p, 18,18,864,66,black);
        text(p, 40,38,i ? "02 LIFT" : "01 MAIN",27,paper);
        text(p, 574,39,fmt("RUN %.2f H",o.hours),24,amber,1);
        text(p, 864,38,o.testTicks ? fmt("%.1f BAR",s.oil[i].bar) : "TEST OFF",29,
               o.testTicks ? (s.oil[i].lowPressure ? alarm : mint) : dim,1);
        box(p, 18,95,864,316,rubber);
        text(p, 136,112,"OIL",25,paper,.5);
        text(p, 405,112,"FILTER",25,paper,.5);
        text(p, 658,112,"PUMP",25,paper,.5);
        text(p, 823,112,"TEST",22,paper,.5);
        text(p, 823,370,"5 S",20,paper,.5);
        text(p, 136,365,"250 ML",21,amber,.5);
        partTag(p, 405,o.filter);
        partTag(p, 658,o.pump);
        text(p, 42,435,fmt("%.2f L  /  2 L",o.litres),22,paper);
        text(p, 863,435,"CHECK  10 H",22,paper,1);
        box(p, 0,510,900,500,enamel);
        box(p, 34,552,832,80,black);
        text(p, 450,571,i ? "02   LIFT DRIVE" : "01   MAIN DRIVE",40,paper,.5);
        text(p, 450,684,"OIL SERVICE",48,black,.5);
        box(p, 73,801,754,78,amber);
        text(p, 450,823,"ISOLATE BEFORE OPENING",32,black,.5);
        text(p, 450,926,"LATCH",24,black,.5);
    }
    p->ox = 0;
    box(p, 0,1015,1000,64,black);
    for (int j=0; j<4; ++j) {
        const auto &part = m.rack[j];
        double x = 140 + j*240;
        text(p, x,1021,j%2 ? "PUMP" : "FILTER",18,paper,.5);
        text(p, x,1051,part ? fmt("%.2f H",part->hours) : "EMPTY",17,amber,.5);
    }
}

void throttleRow(Canvas *p, double localLift, int y, std::string_view label, double level, Color ink) {
    text(p, 175, y, label, 9, ink);
    for (int i = 0; i < 10; ++i) {
        double x = 204 + 4.6 * i;
        box(p, x, y + 1, 3.5, 7, metal);
        box(p, x, y + 1, 3.5 * std::clamp(level * 10 - i, 0., 1.), 7, ink);
    }
    if (localLift <= 1) box(p, 203 + 46 * localLift, y - 1, 2, 11, paper);
    text(p, 287, y, level > 0 && level < .005 ? "<1%" : fmt("%.0f%%", 100 * level), 9, ink, 1);
}

void outputBar(Canvas *p, int y, std::string_view label, double level) {
    Color ink = level > 0 ? amber : dim;
    text(p, 175, y, label, 9, ink);
    for (int i = 0; i < 7; ++i) {
        box(p, 221 + i * 4, y + 1, 3, 7, metal);
        if (level * 7 > i) box(p, 221 + i * 4, y + 1, 3, 7, amber);
    }
    text(p, 287, y, level > 0 && level < .005 ? "<1%" : fmt("%.0f%%", 100 * level), 8.5, ink, 1);
}

void engineMonitor(Canvas *p, const Scene &s) {
    const auto &h = s.hud;
    const auto &e = h.engines;
    bezel(p, 158, 503, 146, 194);
    if (h.fuelFraction == 0 || e.zeroThrottle) {
        bool empty = h.fuelFraction == 0;
        box(p, 174, 518, 114, 15, empty ? alarm : amber);
        text(p, 231, 521, empty ? "FUEL EMPTY" : "THROTTLE 0", 9, black, .5);
    } else {
        throttleRow(p, h.localLift, 521, "SET", s.throttle, amber);
    }
    throttleRow(p, h.localLift, 537, "ACT", s.actualThrottle, mint);
    text(p, 175, 554, "HOVER", 9, dim);
    text(p, 287, 554, fmt("%.1f%%", 100 * h.localLift), 9, h.localLift > 1 ? alarm : mint, 1);
    box(p, 174, 569, 114, 19, e.caution ? amber : metal);
    text(p, 231, 574, e.mode, 9, e.caution ? black : paper, .5);

    outputBar(p, 595, e.output.main < 0 ? "REV" : "MAIN", std::abs(e.output.main));
    outputBar(p, 612, "LIFT", e.output.lift);
    outputBar(p, 629, e.jetLabel, e.jetLevel);
    line(p, 175, 645, 287, 645, hair);
    text(p, 175, 657, fmt("%.2fG", s.load), 9, paper);
    text(p, 225, 658, s.fine ? "FINE" : s.mode == Mouse::Stick ? "STICK" : "PULSE", 8,
           s.fine ? amber : dim);
    circle(p, 278, 662, 10, hair);
    line(p, 267, 662, 289, 662, hair);
    line(p, 278, 651, 278, 673, hair);
    box(p, 276 + s.stickX * 8, 660 + s.stickY * 8, 4, 4, mint);
}

void arrow(Canvas *p, double x, double y, double dx, double dy, double size) {
    if (dx == 0 && dy == 0) return;
    const double u = x + dx * size, v = y + dy * size;
    line(p, x, y, u, v, mint, 2.4);
    for (double k : {-4., 4.})
        line(p, u, v, u - 6 * dx + k * dy, v - 6 * dy - k * dx, mint, 2.4);
}

void alignmentField(Canvas *p, double x, double y, double n, Color color) {
    auto label = fmt("%+.2f", std::abs(n)<.005 ? 0 : n);
    text(p, x, y, label, std::min(11., 67./label.size()), color, 1);
}

void alignment(Canvas *p, const Relative &r) {
    bezel(p, 315, 498, 191, 199);
    text(p, 409, 519, "PORT    M   M/S", 10, dim, .5);
    const Color offset = std::hypot(r.point.x, r.point.y) > captureRadius ? amber : mint;
    const Color drift = std::hypot(r.velocity.x, r.velocity.y) > crossSpeed ? amber : paper;
    text(p, 332, 543, "X", 11, dim);
    text(p, 332, 565, "Y", 11, dim);
    alignmentField(p, 411, 543, r.point.x, offset);
    alignmentField(p, 411, 565, r.point.y, offset);
    alignmentField(p, 489, 543, r.velocity.x, drift);
    alignmentField(p, 489, 565, r.velocity.y, drift);
    line(p, 332, 586, 489, 586, hair);
    const Color angle = length(r.angle)>captureAngle ? amber : mint;
    int y = 598;
    for (auto [axis, value] : std::array<std::pair<const char *, double>, 3>{
             {{"PITCH",r.angle.x}, {"ROLL",-r.angle.z}, {"YAW",-r.angle.y}}}) {
        text(p, 332, y, axis, 10, dim);
        alignmentField(p, 489, y, value/rad, angle);
        y += 22;
    }
    text(p, 410, 665, "ERROR DEG", 9, dim, .5);
}

void motionNumber(Canvas *p, int x, int y, double value, Color ink) {
    double n = std::abs(value);
    auto label = fmt(n < 999.95 ? "%.1f" : "%.0f", n);
    text(p, x, y, label, std::min(14., 56. / label.size()), ink, 1);
}

void motionMonitor(Canvas *p, const Instruments &h) {
    const auto &out = h.engines.output;
    bezel(p, 315, 498, 191, 199);
    text(p, 332, 521, "GND", 9, dim);
    motionNumber(p, 422, 518, h.speed, mint);
    line(p, 332, 538, 423, 538, hair);
    line(p, 429, 518, 429, 615, hair);
    line(p, 332, 622, 489, 622, hair);
    text(p, 436, 520, h.driftAhead < -.05 ? "AFT" : "FWD", 9, dim);
    motionNumber(p, 489, 536, h.driftAhead, mint);
    text(p, 436, 563, h.driftRight < -.05 ? "LEFT" : "RIGHT", 9, dim);
    motionNumber(p, 489, 579, h.driftRight, mint);
    text(p, 489, 603, "M/S", 9, dim, 1);

    // Nose up. Amber marks the firing ports. The arrow follows surface motion.
    const double x = 377, y = 579;
    for (int i = 0; i < 36; ++i) {
        double angle = i * 10 * rad;
        double a = std::cos(angle), b = std::sin(angle);
        double r = i % 9 ? 35 : 31;
        line(p, x + r * a, y + r * b, x + 37 * a, y + 37 * b, hair, 1);
    }
    plate(p, x - 9, y - 19, 18, 34, 6, dim);
    plate(p, x - 6, y - 13, 12, 23, 3, metal);
    box(p, x - 5, y - 12, 10, 5, lcd);
    for (int k : {-1, 1}) {
        double pod = x + k * 16;
        box(p, pod - 9, y - 3, 18, 10, dim);
        plate(p, pod - 5, y - 10, 10, 25, 3, dim);
        box(p, pod - 3, y - 5, 6, 15, metal);
        box(p, pod - 4, y + 15, 8, 4, out.main > 0 ? amber : metal);
        if (out.main < 0) box(p, pod - 4, y - 13, 8, 4, amber);
        if (out.jets.x * k < 0) box(p, pod + k * 9 - 1.5, y - 3, 3, 9, amber);
        if (out.jets.z != 0) box(p, x + k * 6 - 2, y + (out.jets.z > 0 ? -20 : 15), 4, 4, amber);
    }
    arrow(p, x, y, h.motion.x, h.motion.z, 33);
    box(p, x - 2, y - 2, 4, 4, mint);
    if (const auto &d = h.director; d && !h.taxiDisplay && !d->landing) {
        double u = x + 34 * std::sin(d->bearing * rad), v = y - 34 * std::cos(d->bearing * rad);
        circle(p, u, v, 4, magenta, 2.5);
    }

    // Side view. Vertical speed and gear clearance use the local surface as reference.
    bool high = h.clearance >= 100000;
    text(p, 332, 633, high ? "ALT KM" : "ALT M", 9, dim);
    motionNumber(p, 385, 652, high ? h.clearance*.001 : h.clearance, mint);
    plate(p, 393, 643, 34, 10, 3, dim);
    plate(p, 411, 639, 12, 7, 3, dim);
    box(p, 395, 645, 17, 6, metal);
    box(p, 415, 642, 7, 3, lcd);
    for (double foot : {398., 417.}) {
        box(p, foot, 653, 3, 4, dim);
        box(p, foot - 2, 656, 7, 2, dim);
        if (out.lift > 0) box(p, foot - 2, 659, 7, 3, amber);
    }
    if (out.jets.y < 0) box(p, 397, 639, 8, 3, amber);
    arrow(p, 409, 649 - 8 * h.motion.y, 0, -h.motion.y, 14);
    text(p, 436, 633, h.motion.y == 0 ? "LEVEL" : h.motion.y > 0 ? "UP" : "DOWN", 9, dim);
    motionNumber(p, 489, 649, h.climb, h.climb < -safeSink ? amber : mint);
    text(p, 489, 671, "M/S", 9, dim, 1);
}

void fuelGauge(Canvas *p, double fraction) {
    bezel(p, 774, 427, 155, 68);
    const Color ink = fraction <= .05 ? alarm : fraction < .2 ? amber : mint;
    text(p, 792, 446, "FUEL", 10, paper);
    text(p, 911, 444, fraction > 0 && fraction < .001 ? "<0.1%" : fmt("%.1f%%", 100 * fraction),
           12, ink, 1);
    for (int i = 0; i < 20; ++i) {
        box(p, 792 + 6 * i, 464, 5, 11, metal);
        box(p, 792 + 6 * i, 464, 5, 11 * std::clamp(20 * fraction - i, 0., 1.), ink);
    }
}

void dial(Canvas *p, int y, double level) {
    plate(p, 3, y - 20, 84, 40, 4, metal);
    circle(p, 66, y, 15, edge, 7);
    circle(p, 66, y, 9, rubber, 12);
    double angle = (level - .5) * 270 * rad;
    line(p, 66, y, 66 + 14 * std::sin(angle), y - 14 * std::cos(angle), amber, 3);
}

void tintReadout(Canvas *p, int value) {
    // Seven segments per digit, clockwise from the top with the middle last.
    constexpr std::array pattern{63, 6, 91, 79, 102, 109, 125, 7, 127, 111};
    plate(p, 5, 355, 34, 24, 2, rubber);
    box(p, 7, 357, 30, 20, {.09, .038, .01, 1});
    for (int i = 0; i < 3; ++i) {
        int x = 29 - i * 10;
        int mask = value || i == 0 ? pattern[value % 10] : 0;
        value /= 10;
        constexpr std::array<SDL_Rect, 7> segments{{
            {1, 0, 6, 2}, {6, 2, 2, 5}, {6, 9, 2, 5}, {1, 14, 6, 2},
            {0, 9, 2, 5}, {0, 2, 2, 5}, {1, 7, 6, 2}}};
        for (int bit = 0; auto segment : segments) {
            Color tint = mask & (1 << bit) ? amber : Color{.19, .078, .021, 1};
            box(p, x + segment.x, 359 + segment.y, segment.w, segment.h, tint);
            ++bit;
        }
    }
    text(p, 40, 363, "%", 8, paper);
}

constexpr std::array stickModes{"TAXI", "RCS", "GIMBAL"};

// Physical switches on the left edge of the instrument bank.
void cabinButton(Canvas *p, int index, std::string_view label, Color lamp) {
    int y = 150 + 48 * index;
    plate(p, 3, y, 84, 40, 4, edge);
    plate(p, 5, y + 2, 80, 37, 3, metal);
    text(p, 45, y + 8, label, 11, paper, .5);
    box(p, 25, y + 27, 40, 5, lamp);
}

const char *doorPosition(Actuator a) {
    return a.travel == doorTime ? "OPEN" : a.travel ? "MOVE" : "SHUT";
}

void cabinFittings(Canvas *p, const Scene &s) {
    // The wheel grip protrudes from the left slot in the fascia.
    plate(p, 3,150,84,88,5,metal);
    plate(p, 28,156,16,76,4,black);
    text(p, 66,158,"UP",10,paper,.5);
    text(p, 66,219,"DN",10,paper,.5);
    box(p, 52,176,27,32,rubber);
    if (s.bus) {
        Color lamp = s.gear == Gear::Down ? mint : s.gear == Gear::Up ? dim : amber;
        box(p, 56,181,19,6,lamp);
        box(p, 56,196,19,6,lamp);
    }
    cabinButton(p, 2, "WIPE 1X", s.bus && s.blade > 0 ? mint : rubber);
    constexpr std::array modes{"OFF", "AUTO", "MED", "FAST"};
    dial(p, 314, int(s.wiper) / 3.);
    for (int i = 0; i < 4; ++i) {
        double a = (i - 1.5) * 90 * rad;
        box(p, 65 + std::sin(a) * 17, 313 - std::cos(a) * 17, 3, 3, paper);
    }
    box(p, 6, 302, 40, 24, rubber);
    text(p, 26, 309, modes[int(s.wiper)], 10, mint, .5);
    dial(p, 362, s.tint);
    text(p, 8, 345, "TINT", 8, paper);
    tintReadout(p, int(std::round(100 * s.tint)));
    plate(p, 3,390,84,40,4,rubber);
    text(p, 45,396,"GEAR",10,paper,.5);
    if (s.bus) text(p, 45,413,s.gear == Gear::Down ? "DOWN" : s.gear == Gear::Up ? "UP" : "TRANSIT",
                      9,s.gear == Gear::Down ? mint : amber,.5);
    plate(p, 780, 356, 157, 58, 6, rubber);
    box(p, 786, 362, 145, 46, lcd);
    if (s.bus) {
        text(p, 793, 368, s.onBattery ? "BATT" : "CELL", 10, s.onBattery ? amber : dim);
        text(p, 793, 387, "28 V", 10, paper);
        text(p, 925, 375, fmt("%.1f A", s.busAmps), 13, mint, 1);
    } else {
        box(p, 7,357,30,20,rubber);
        box(p, 6,302,40,24,rubber);
    }
    plate(p, 632, 356, 132, 58, 6, edge);
    plate(p, 636, 360, 124, 50, 4, metal);
    text(p, 698, 374, s.gloveboxOpen ? "CLOSE" : "OPEN", 18, paper, .5);
    box(p, 673, 398, 50, 4, !s.bus ? rubber : s.gloveboxOpen ? mint : amber);

    // The moving switch handle points at one of three engraved legends.
    p->ox = selector.x;
    p->oy = selector.y;
    box(p, 0, 0, selector.w, selector.h, metal);
    for (double y : {6., 132.})
        for (double x : {6., 168.}) screw(p, x, y);
    plate(p, 7, 7, 36, 124, 5, rubber);
    box(p, 18, 12, 14, 114, black);
    for (int i = 0; i < 3; ++i) {
        int y = 23 + i * 46;
        box(p, 44, y - 2, 12, 4, paper);
        text(p, 64, y - 9, stickModes[i], 17, paper);
    }

    // Short stencils on the throttle paddles, thumb rocker and trigger.
    constexpr std::array keys{"REV", "MAIN", "UP", "FINE", "L", "AFT", "DN", "R"};
    for (int i=0; i<8; ++i) {
        p->ox = 1866 + 56*(i%2);
        p->oy = 860 + 31*(i/2);
        Color cap = i==0 ? Color{.67,.10,.035,1} : i==1 ? amber : i==3 ? Color{.08,.28,.34,1} : metal;
        Color label = s.pressedKeys[i] || i==1 ? black : paper;
        box(p, 0,0,54,30,s.pressedKeys[i] ? amber : cap);
        text(p, 27,4,keys[i],i==1 || i==3 ? 11 : 14,label,.5);
        for (int y : {22,26}) box(p, 7,y,40,2,label);
    }
    p->ox = 1866;
    p->oy = 984;
    box(p, 0,0,46,94,rubber);
    // Five engraved marks span the 150 mm stroke on the 208 mm rail.
    for (int i = -2; i <= 2; ++i) {
        double y = 47 + i * (94 * throttleTravel / .208) / 4;
        box(p, 12, y - .8, i == 0 ? 30 : 21, 1.6, paper);
    }

    // Cabin light switch, access indicators and single-zone thermostat.
    p->ox = strip.x;
    p->oy = strip.y;
    plate(p, 0, 0, strip.w, strip.h, 7, rubber);
    plate(p, 2, 2, strip.w - 4, strip.h - 4, 5, metal);
    auto r = rocker(0);
    plate(p, r.x,r.y,r.w,r.h,3,black);
    box(p, r.x+2,r.y+(s.cabinLight ? 5 : 2),36,43,metal);
    text(p, r.x+20,17,"CAB",9,paper,.5);
    box(p, r.x+8,34,24,6,s.cabinLight ? mint : rubber);
    const auto &g = s.ground;
    constexpr std::array labels{"LOCKS","HATCH","STAIR"};
    const std::array states{clampedCargo(g) ? "LOCK" : g.clamp.travel ? "MOVE" : "FREE",doorPosition(g.shutter),doorPosition(g.airstair)};
    for (int i=0; i<3; ++i) {
        double x = 76 + i*58;
        text(p, x,13,labels[i],9,paper,.5);
        plate(p, x-27,29,54,25,3,rubber);
        if (s.bus) text(p, x,36,states[i],10,mint,.5);
    }
    for (auto key : {cooler, warmer}) {
        plate(p, key.x, key.y, key.w, key.h, 4, rubber);
        bool heat = key.x == warmer.x;
        text(p, key.x + 16, 25, heat ? "+" : "-", 16, heat ? amber : mint, .5);
    }
    box(p, 264, 6, 107, 54, lcd);
    text(p, 270, 12, "SET", 10, dim);
    text(p, 270, 30, fmt("%.0f", s.setC), 18, mint);
    text(p, 305, 14, "IN", 9, dim);
    text(p, 365, 13, fmt("%.1f", s.insideC), 10, paper, 1);
    text(p, 305, 36, "OUT", 9, dim);
    text(p, 365, 36, fmt("%.0f", s.outsideC), 10, paper, 1);
    if (!s.bus) box(p, 264,6,107,54,rubber);
    p->ox = p->oy = 0;

    // Freight slip on the floor.
    box(p, 14, 40, 64, 90, paper);
    box(p, 18, 45, 56, 12, metal);
    text(p, 46, 48, "FREIGHT", 6, paper, .5);
    for (int i = 0; i < 6; ++i) {
        box(p, 19, 62 + 6 * i, 33 - i % 3 * 4, 2, edge);
        box(p, 61, 62 + 6 * i, 11, 2, metal);
    }
    for (int i = 0; i < 17; ++i) box(p, 19 + i * 3, 109, 1 + i % 2, 12, rubber);

    // Service books and first aid pouch behind the sliding shutter.
    box(p, 1124, 402, 150, 136, black);
    for (int i = 0; i < 3; ++i) {
        int x = 1131 + 19 * i, y = 414 + 9 * i;
        box(p, x, y, 17, 530 - y, i == 1 ? amber : edge);
        box(p, x + 3, y + 6, 11, 20, paper);
        box(p, x + 3, y + 9, 11, 3, rubber);
        box(p, x, 508, 17, 6, rubber);
    }
    plate(p, 1191, 442, 76, 88, 8, {.57, .11, .05, 1});
    box(p, 1195, 451, 68, 4, rubber);
    box(p, 1212, 481, 34, 10, paper);
    box(p, 1224, 469, 10, 34, paper);
    box(p, 1124, 515, 150, 23, metal);

    // Draw only the portion of the shutter still above the sill.
    double height = 136 * (1 - s.cover);
    box(p, 1124, 402, 150, height, metal);
    for (int i = 0; i < 10; ++i) {
        double y = 402 + height - i * 14;
        if (y < 409) break;
        box(p, 1124, y - 7, 150, 2, edge);
        box(p, 1124, y - 5, 150, 4, rubber);
    }
    if (height > 30) {
        plate(p, 1152, 404 + height - 30, 94, 18, 3, rubber);
        box(p, 1158, 406 + height - 30, 82, 5, edge);
    }
}

void computerKey(Canvas *p, TouchArea b, std::string_view name, bool active) {
    plate(p, b.x, b.y, b.w, b.h, 3, active ? mint : Color{.11, .205, .24, 1});
    text(p, b.x + b.w / 2, b.y + b.h / 2 - 5, name, 10, active ? black : paper, .5);
}

void computerItem(Canvas *p, int row, std::string_view name, std::string_view value, Color ink = paper) {
    double y = routeRow(row).y;
    text(p, 23, y + 8, name, 11, dim);
    text(p, 335, y + 8, value, 11, ink, 1);
    box(p, 20, y + 26, 320, 1, hair);
}

void flightComputer(Canvas *p, const Scene &s) {
    const auto &c = s.computer;
    const auto &h = s.hud;
    const auto route = c.draft.value_or(c.active);
    p->ox = tablet.x;
    p->oy = tablet.y;
    bezel(p, 3, 2, tablet.w - 6, tablet.h - 7);
    text(p, 20, 19, "MF-10 / FLIGHT", 10, paper);
    text(p, 340, 19, c.draft ? (connected(route) ? "MOD / EXEC" : "CHECK LEGS")
                            : c.active.count ? "ACTIVE" : "NO ROUTE",
           10, c.draft ? amber : mint, 1);
    constexpr std::array tabs{"NAV", "ROUTE", "LEGS", "PERF", "DATA"};
    for (int i = 0; i < 5; ++i) computerKey(p, navTab(i), tabs[i], int(c.page) == i);
    if (c.page == Page::Nav) {
        computerKey(p, routeRow(0), s.body == practice ? "PLANET / SURFACE" : "MOON / SURFACE", !c.inertial);
        computerKey(p, routeRow(1), "INERTIAL / NO BODY", c.inertial);
        auto v = h.referenceVelocity;
        computerItem(p, 2, c.inertial ? "X / Y / Z" : "RIGHT / UP / FWD", "M/S", mint);
        for (int i = 0; double n : {v.x, v.y, v.z})
            text(p, 70 + 110 * i++, 176, fmt("%+.1f", n), 12, paper, .5);
        computerItem(p, 4, "GROUND SPEED", fmt("%.1f M/S", h.speed));
    } else if (c.page == Page::Perf) {
        if (auto d = h.director) {
            computerItem(p, 0, "TARGET GND", fmt("%.1f M/S", d->targetSpeed), magenta);
            computerItem(p, 1, "TARGET ALT", metres(d->targetHeight), magenta);
            computerItem(p, 2, "FULL REV STOP", d->reverseAvailable ? metres(d->brakeDistance) : "---");
            computerItem(p, 3, "REV FUEL", d->reverseAvailable ? fmt("%.2f KG", d->brakeFuel) : "---");
            computerItem(p, 4, "AT CLOSING SPD", d->seconds ? fmt("%.0f S", *d->seconds) : "---");
        } else computerItem(p, 0, "NO ACTIVE LEG", "----");
    } else if (c.page == Page::Data) {
        for (int i = 0; i < 4; ++i) {
            if (s.body == practice && Fix(i) == Fix::Ridge) continue;
            auto fix = fixes[i];
            computerKey(p, routeRow(i), fix.name, false);
            text(p, 28, routeRow(i).y + 8, fix.code, 11, mint);
            text(p, 331, routeRow(i).y + 8, fix.pad ? "PAD" : "FIX", 10, dim, 1);
        }
        computerItem(p, 4, "TAP TO SET LEG", fmt("%02.0f", c.row + 1), amber);
    } else {
        bool edit = c.page == Page::Route;
        for (int i = 0; i < 4; ++i) {
            auto b = routeRow(i);
            if (i == route.count && edit) computerKey(p, b, "+ ADD WAYPOINT", false);
            if (i >= route.count) break;
            auto fix = waypoint(route.legs[i]);
            bool selected = edit && c.row == i;
            if (selected) plate(p, b.x, b.y, b.w, b.h, 3, {.1, .23, .27, 1});
            text(p, 26, b.y + 8, fmt("%02.0f", i + 1), 10, dim);
            text(p, 62, b.y + 8, fix.name, 11, selected ? mint : paper);
            if (route.legs[i] == Fix::Gap || (i && route.legs[i] == route.legs[i - 1]))
                text(p, 332, b.y + 8, "DISCONTINUITY", 10, amber, 1);
            else {
                text(p, 217, b.y + 8, edit ? fix.code : (fix.pad ? "LAND" : "40 M"), 10, dim, 1);
                text(p, 332, b.y + 8, i && route.legs[i - 1] == Fix::Gap ? "---" : metres(h.legDistance[i]),
                       10, i ? paper : magenta, 1);
            }
        }
        if (edit) {
            constexpr std::array actions{"INS", "DEL", "DIR", "UNDO", "EXEC"};
            for (int i = 0; i < 5; ++i)
                computerKey(p, editKey(i), actions[i], i == 4 && c.draft && connected(route));
        } else computerItem(p, 4, "ALTITUDE", "ABOVE SURFACE");
    }
    p->ox = p->oy = 0;
}

void flightDeck(Canvas *p, const Scene &s) {
    if (s.displays) flightComputer(p, s);
    else box(p, tablet.x,tablet.y,tablet.w,tablet.h,black);
    cabinFittings(p, s);
    auto &a = s.hud;

    // The backplate occupies a separate strip above the individual faces.
    plate(p, 90, 32, 1100, 255, 18, rubber);
    plate(p, 94, 36, 1092, 247, 14, metal);
    for (double x : {132., 1148.}) {
        plate(p, x - 24, 85, 48, 139, 5, rubber);
        for (int n = 0; n < 10; n++)
            box(p, x - 19, 93 + 13 * n, 38, 5, metal);
        for (double y : {65., 247.}) screw(p, x, y);
    }
    // Enamel sign on the aft pressure door.
    box(p, 380, 356, 240, 66, rubber);
    box(p, 383, 359, 234, 60, amber);
    text(p, 500, 364, "CARGO", 26, rubber, .5);
    box(p, 383, 395, 234, 24, rubber);
    text(p, 500, 401, "KEEP CLOSED", 12, paper, .5);
    for (double x : {394., 606.}) screw(p, x, 376);

    liftPlacard(p, s);
    phoneDock(p, s.phone, s.phoneDocked);
    if (s.bus) {
        oilMonitor(p,s);
        if (a.fuelFraction) fuelGauge(p,*a.fuelFraction);
    } else {
        box(p, 108,292,268,79,rubber);
        box(p, 771,425,161,75,rubber);
    }
    if (!s.displays) {
        box(p, 949,289,240,110,rubber);
        box(p, 155,501,152,201,rubber);
        box(p, 312,496,197,206,rubber);
        box(p, 515,490,250,211,rubber);
        box(p, 771,501,161,201,rubber);
        return;
    }
    engineMonitor(p, s);
    if (s.station.display) alignment(p, s.station.relative);
    else motionMonitor(p, a);
    attitude(p, s);
    bezel(p, 774, 503, 155, 194);
    const bool docking = s.station.display;
    const Vec rates = docking ? vec_scale(s.station.relative.spin, (1/rad)) : s.rates;
    text(p, 850, 524, docking ? "FINE STOP M" : "STOP M", 10, dim, .5);
    auto stop = docking ? std::optional<double>(s.station.brake) : a.stop;
    text(p, 850, 544, stop ? fmt(*stop < 10000 ? "%.1f" : "%.0f", *stop) : "---", 14,
           a.warning == Warning::None ? paper : alarm, .5);
    text(p, 850, 572, docking ? "REL DEG/S" : "RATE DEG/S", 9,
           docking && length(s.station.relative.spin)>captureSpin ? amber : dim, .5);
    int i = 0;
    for (auto item : std::array<std::pair<const char *, double>, 3>{
             {{"P", rates.x}, {"R", -rates.z}, {"Y", -rates.y}}}) {
        double y = 591 + i++ * 18;
        text(p, 798, y, item.first, 10, mint);
        text(p, 904, y, fmt("%+.1f", std::abs(item.second) < .05 ? 0 : item.second), 11, paper, 1);
    }
    bool lost = s.phase == Phase::Crashed;
    bool unlocked = s.gear != Gear::Down;
    box(p, 792, 650, 119, 26, lost ? alarm : unlocked ? amber : metal);
    text(p, 851, 658,
           lost                         ? "IMPACT"
           : s.gear == Gear::Raising    ? "GEAR IN"
           : s.gear == Gear::Lowering   ? "GEAR OUT"
           : s.gear == Gear::Up         ? "GEAR UP"
           : s.phase == Phase::Parked   ? "GEAR LOAD"
           : a.warning != Warning::None ? "SINK RATE"
                                        : "GEAR DOWN",
           10,
           lost || unlocked             ? black
           : a.warning != Warning::None ? amber
                                        : mint,
           .5);
    navUnit(p, s);
    if (lost) {
        box(p, 329, 514, 163, 170, rubber);
        text(p, 410, 529, "IMPACT LOG", 12, alarm, .5);
        text(p, 343, 566, fmt("V/S   %.1f", s.sink), 11, paper);
        text(p, 343, 597, fmt("DRIFT %.1f", s.drift), 11, paper);
        text(p, 343, 628, fmt("TILT  %.1f", s.tiltAtImpact), 11, paper);
    }
}

void monitorRim(Canvas *p, int side, int top, int bottom, int cut, Color c) {
    const auto [x, y, w, h] = forkScreen;
    plate(p, x - side, y - top, w + 2 * side, top, cut, c);
    plate(p, x - side, y + h, w + 2 * side, bottom, cut, c);
    for (double left : {x - side, x + w})
        box(p, left, y - cut, side, h + 2 * cut, c);
}

void forkMonitor(Canvas *p) {
    const auto [x, y, w, h] = forkScreen;
    monitorRim(p, 21, 20, 42, 10, black);
    monitorRim(p, 18, 17, 37, 8, edge);
    monitorRim(p, 17, 14, 36, 7, metal);
    monitorRim(p, 7, 7, 8, 3, rubber);
    box(p, x, y + h / 2 - 2, w, 4, black);
    for (int i : {0, 1}) {
        double top = y + i * h / 2;
        box(p, x, top, w, 3, {0, 0, 0, .45});
        box(p, x + 6, top + 7, 58, 17, {0, 0, 0, .7});
        text(p, x + 12, top + 11, i ? "L TIP" : "MAST", 10, paper);
    }
    box(p, x, y + h, w, 1, edge);
    for (double u : {x - 12, x + w + 12})
        for (double v : {y - 7, y + h + 22})
            screw(p, u, v);
    box(p, x + 5, y + h + 12, 95, 18, {.79, .77, .62, 1});
    text(p, x + 53, y + h + 16, "DUAL CAM", 10, rubber, .5);
    for (int i = 0; i < 5; ++i) {
        double u = x + 136 + 25 * i;
        plate(p, u, y + h + 14, 19, 13, 3, rubber);
        box(p, u + 3, y + h + 15, 13, 2, edge);
    }
    circle(p, x + w - 16, y + h + 21, 5, rubber, 3);
    circle(p, x + w - 16, y + h + 21, 2, mint, 3);
}

double speedAngle(double kmh) {
    return (150 + kmh * 20) * rad;
}

void liftCab(Canvas *p, const Scene &s) {
    forkMonitor(p);
    p->ox = 1645 - 907;
    p->oy = 400 - 460;
    plate(p, 907, 460, 284, 208, 18, black);
    plate(p, 910, 463, 278, 200, 16, orange);
    plate(p, 917, 470, 264, 185, 12, rubber);
    for (int x : {926, 1172})
        for (int y : {480, 645})
            screw(p, x, y);

    // Mechanical speedometer. The needle reads road speed in either direction.
    constexpr Color paint{.86, .85, .75, 1}, needle{1, .31, .06, 1};
    constexpr double cx = 1005, cy = 561;
    circle(p, cx, cy, 73, metal, 9);
    circle(p, cx, cy, 76, edge, 2);
    for (int i = 0; i <= 24; ++i) {
        double a = speedAngle(i * .5), dx = std::cos(a), dy = std::sin(a);
        int inner = i % 4 == 0 ? 53 : 60;
        line(p, cx + inner * dx, cy + inner * dy, cx + 65 * dx, cy + 65 * dy,
               i > 20 ? needle : paint, i % 4 == 0 ? 3 : 1.5);
        if (i % 4 == 0)
            text(p, cx + 43 * dx, cy + 43 * dy - 5, fmt("%.0f", i * .5), 10, paint, .5);
    }
    // The green marker follows the loaded speed limit. The five lamps
    // show the setting even at rest, with amber for the inching pedal.
    const auto marker = s.bay.creep ? amber : mint;
    double limit = speedAngle(s.truckLimitKmh);
    line(p, cx+54*std::cos(limit),cy+54*std::sin(limit),
           cx+70*std::cos(limit),cy+70*std::sin(limit),marker,6);
    text(p, cx, cy + 33, "KM/H", 10, paint, .5);
    for (int i=0; i<5; ++i)
        box(p, cx-27+11*i,cy+51,9,7,i+.5 < driveSetting(s.bay) ? marker : edge);
    double a = speedAngle(std::min(12., std::abs(s.bay.truck.speed) * 3.6));
    double dx = std::cos(a), dy = std::sin(a);
    line(p, cx - 11 * dx, cy - 11 * dy, cx + 59 * dx, cy + 59 * dy, needle, 3);
    circle(p, cx, cy, 4, metal, 8);
    circle(p, cx, cy, 4, edge, 2);

    // Lift encoder and a depot sticker with the standard deck height.
    bool docked = s.ground.place == Place::Forklift && s.phoneDocked;
    bool enabled = docked && s.phone.licence.forklift && !connected(s.bay) && s.bay.charge > 0;
    bool tilt = s.bay.tip.angle > 3 * rad;
    box(p, 1085,483,88,27,enabled && !tilt ? metal : amber);
    text(p, 1129,491,connected(s.bay) ? "ON PLUG" : !s.bay.charge ? "EMPTY" : !docked ? "DOCK ID" : !enabled ? "F DENIED" : tilt ? "TILT" :
           fmt("F / %02.0f",s.bay.number),10,enabled && !tilt ? mint : rubber,.5);
    box(p, 1092, 517, 74, 54, metal);
    box(p, 1095, 520, 68, 48, {.62, .68, .49, 1});
    text(p, 1129, 526, fmt("%03.0f", s.bay.lift * 100), 18, rubber, .5);
    text(p, 1129, 552, "FORK CM", 8, rubber, .5);
    box(p, 1094, 588, 70, 39, paint);
    for (int i=0; i<10; ++i)
        box(p, 1094+7*i,577,5,5,i < s.bay.charge*10 ? (i<2 ? amber : mint) : metal);
    text(p, 1129, 594, "DECK", 9, rubber, .5);
    text(p, 1129, 609, fmt("%.0f CM", deck * 100), 10, rubber, .5);
    p->ox = p->oy = 0;
}

// The same printed bars appear on the paper and in the waybill record.
void barcode(Canvas *p, double x, double y, double width, double height, std::string_view code, Color ink) {
    double dx = width / (code.size() * 9 + 4);
    box(p, x, y, dx, height, ink);
    for (auto c : code) {
        x += 2 * dx;
        for (int bit = 0; bit < 7; ++bit, x += dx)
            if (c & (1 << bit)) box(p, x, y, dx, height, ink);
    }
    box(p, x, y, dx * 2, height, ink);
}

namespace mobile {
constexpr Color blue{.055,.19,.35,1}, ink{.045,.105,.14,1}, white{.95,.97,.92,1};
constexpr Color aqua{.04,.48,.46,1}, yellow{1,.69,.13,1}, green{.08,.47,.25,1};
constexpr Color grey{.72,.77,.75,1}, dark{.035,.103,.18,1};
constexpr std::array<Color, 7> tints{blue,green,aqua,{.38,.26,.57,1},{.84,.24,.09,1},{.16,.29,.46,1},{.13,.30,.34,1}};

void icon(Canvas *p, App app, double x, double y) {
    plate(p, x-28,y-26,56,57,9,black);
    plate(p, x-28,y-28,56,56,9,tints[int(app)]);
    line(p, x-18,y-26,x+18,y-26,{1,1,1,.48},1.5);
    switch (app) {
    case App::Wms:
        box(p, x-18,y-15,36,28,yellow);
        box(p, x-4,y-15,8,11,white);
        for (int i : {0,3,7,9,14}) box(p, x-13+i,y+2,2,8,ink);
        line(p, x-20,y+17,x+20,y+17,white,3);
        break;
    case App::Dialler:
        line(p, x-14,y-10,x-8,y+3,white,7);
        line(p, x-8,y+3,x+4,y+12,white,7);
        line(p, x+4,y+12,x+13,y+15,white,7);
        plate(p, x-18,y-17,13,14,3,white);
        plate(p, x+6,y+6,13,14,3,white);
        line(p, x+1,y-8,x+7,y-2,white,3);
        line(p, x+3,y-16,x+10,y-12,white,3);
        line(p, x+10,y-12,x+15,y-4,white,3);
        break;
    case App::Store:
        circle(p, x,y-8,10,white,3);
        plate(p, x-17,y-7,34,25,3,white);
        line(p, x,y-2,x,y+11,aqua,3);
        for (int k : {-1,1}) line(p, x+7*k,y+5,x,y+12,aqua,3);
        break;
    case App::Wallet:
        plate(p, x-16,y-16,30,12,2,yellow);
        plate(p, x-20,y-10,40,26,4,white);
        box(p, x+4,y-4,16,13,ink);
        box(p, x+8,y,5,5,yellow);
        break;
    case App::Rush:
        for (int i : {-9,5}) {
            line(p, x+i-6,y-13,x+i+5,y,white,6);
            line(p, x+i+5,y,x+i-6,y+13,white,6);
        }
        break;
    case App::Axle:
        for (int i : {-12,12}) {
            box(p, x+i-5,y-16,10,32,yellow);
            for (int j : {-9,0,9}) box(p, x+i-5,y+j,10,2,ink);
        }
        line(p, x-7,y,x+7,y,white,3);
        plate(p, x-5,y-6,10,12,3,white);
        break;
    case App::Licence:
        plate(p, x-21,y-15,42,30,4,white);
        circle(p, x-10,y-5,4,blue,4);
        plate(p, x-17,y+2,14,8,3,blue);
        for (int i = -1; i <= 1; ++i) box(p, x+1,y+i*7-1,15,3,i ? aqua : blue);
        break;
    case App::Home: break;
    }
}

void key(Canvas *p, TouchArea b, std::string_view title, Color color) {
    plate(p, b.x,b.y,b.w,b.h,5,ink);
    plate(p, b.x+1,b.y+1,b.w-2,b.h-5,4,color);
    line(p, b.x+6,b.y+2,b.x+b.w-6,b.y+2,{1,1,1,.45});
    text(p, b.x+b.w/2,b.y+b.h/2-8,title,13,white,.5);
}

void boot(Canvas *p, int tick) {
    box(p,21,51,298,552,dark);
    for (int i=0; i<3; ++i)
        line(p,137+i*23,236,157+i*23,198,yellow,12);
    text(p,170,270,"CT-4",36,white,.5);
    text(p,170,325,"FIELD EDITION",11,white,.5);
    const int lit = std::min(24,1 + tick*24/bootTicks);
    for (int i=0; i<24; ++i) box(p,63+i*9,402,7,10,i<lit ? yellow : blue);
    text(p,170,560,"FIELD OS  4.2",10,grey,.5);
}

void home(Canvas *p, const Phone &phone) {
    box(p, 21,75,298,528,dark);
    // Factory wallpaper on the CT-4. The same skyline travels with the phone.
    constexpr Color dawn{.92,.48,.24,1}, sky{.09,.27,.46,1};
    quad(p, point(*p, 21,75,dark),point(*p, 319,75,dark),point(*p, 319,206,dawn),point(*p, 21,206,dawn));
    for (int i = 0; i < 38; ++i) box(p, 25+i*79%286,81+i*i*11%83,2,2,{1,.94,.8,.67});
    for (int y = -47; y < 48; ++y) {
        double w = std::sqrt(48*48-y*y);
        box(p, 244-w,144+y,w*2,1,sky);
        box(p, 244-w,144+y,w*(.55+.007*y),1,white);
    }
    for (int x = 0; x < 298; x += 2) {
        double h = 23 + 13*std::sin(x*.055) + 5*std::sin(x*.14) + (x*7)%5;
        box(p, 21+x,220-h,2,h,blue);
        h = 17 + 13*std::sin(x*.031) + 2*std::sin(x*.23);
        box(p, 21+x,227-h,2,h,dark);
    }
    for (int x : {130,156,169,201}) {
        box(p, x,182+x%13,14,34,dark);
        box(p, x+3,185+x%13,8,3,yellow);
    }
    box(p, 184,151,4,68,dark);
    plate(p, 174,162,24,16,4,dark);
    box(p, 176,166,20,5,yellow);
    box(p, 184,148,4,4,alarm);
    text(p, 40,105,"CT-4",26,white);
    text(p, 41,143,"FIELD EDITION",10,white);
    constexpr std::array labels{"WMS","PHONE","STORE","WALLET","RUSH","AXLE","LICENCE"};
    for (int i = 0; i < int(launch.size()); ++i) {
        if (!installed(phone,App(i))) continue;
        auto b = appTile(i);
        if (App(i) == App::Wms && phone.startup >= wmsTapTick-12 && phone.startup < wmsTapTick)
            plate(p,b.x,b.y-4,b.w,b.h+4,9,blue);
        icon(p,App(i),b.x+44,b.y+30);
        text(p, b.x+44,b.y+70,labels[i],12,white,.5);
        if (App(i) == App::Dialler && phone.call) box(p, b.x+58,b.y+1,13,13,yellow);
    }
    plate(p, 126,451,182,137,8,black);
    text(p, 217,464,phone.timing ? "TIMER RUNNING" : "STOPWATCH",11,phone.timing ? mint : dim,.5);
    int tenths = phone.elapsed/12;
    std::array<char, 16> time{};
    std::snprintf(time.data(), time.size(),"%02d:%02d.%d",tenths/600,tenths/10%60,tenths%10);
    text(p, 217,488,time.data(),21,mint,.5);
    key(p,stopwatch,phone.timing ? "STOP" : "START",phone.timing ? tints[4] : green);
    key(p,clearTime,"RESET",metal);
}

void licenceRow(Canvas *p, int i, const char *code, const char *vehicle, bool valid, bool revoked = false) {
    int y = 300 + i*44;
    box(p, 34,y,272,41,white);
    box(p, 39,y+3,36,35,valid ? aqua : blue);
    text(p, 57,y+14,code,17,white,.5);
    text(p, 83,y+18,vehicle,10,ink);
    text(p, 298,y+18,valid ? "VALID" : revoked ? "REVOKED" : "---",10,
           valid ? green : revoked ? Color{.7,.15,.04,1} : ink,1);
}

void licence(Canvas *p, const Licence &card) {
    plate(p, 33,134,274,128,7,blue);
    text(p, 48,150,"LUNA  /  TRANSPORT OFFICE",10,white);
    text(p, 48,178,card.holder.name,std::min(22.,244./card.holder.name.size()),white);
    text(p, 48,214,"OPERATOR  041-803",12,grey);
    box(p, 48,239,244,4,yellow);
    text(p, 40,282,"CLASS",10,ink);
    text(p, 298,282,"ENDORSEMENTS",10,ink,1);
    licenceRow(p, 0,"A","INTERPLANETARY",card.ship >= ShipRating::A);
    licenceRow(p, 1,"B","ORBITAL",card.ship >= ShipRating::B);
    licenceRow(p, 2,"C","SURFACE FLIGHT",card.ship >= ShipRating::C,card.flightRevoked);
    licenceRow(p, 3,"T","GROUND HANDLING",card.ship >= ShipRating::T);
    licenceRow(p, 4,"F","FORKLIFT",card.forklift);
    barcode(p,47,527,246,36,"041-803",ink);
    text(p, 170,577,card.flightRevoked ? "RETEST / VECTOR SCHOOL PC" :
               "LUNAR REGISTER / 041-803",10,ink,.5);
}

void dialler(Canvas *p, const Phone &phone) {
    if (!phone.call) {
        text(p, 37,139,"SPEED DIAL",12,ink);
        for (int i=0; i<int(contacts.size()); ++i) {
            auto b = callButton(i);
            const auto &c = contacts[i];
            box(p, b.x,b.y,b.w,b.h,white);
            text(p, 46,b.y+14,c.name,13,ink);
            text(p, 46,b.y+40,c.number,12,blue);
            text(p, 46,b.y+65,c.network,10,metal);
            key(p,{226,b.y+19,69,58},"CALL",green);
        }
        text(p, 170,532,"AUTOMATED DESK LINES",11,ink,.5);
        text(p, 170,557,"TEXT RELAY ON",11,green,.5);
        return;
    }
    auto call = *phone.call;
    const auto &line = contacts[call.contact];
    box(p, 21,117,298,486,dark);
    text(p, 170,149,line.network,11,mint,.5);
    text(p, 170,185,line.name,19,white,.5);
    text(p, 170,223,line.number,14,dim,.5);
    text(p, 170,262,ringing(call) ? "CALLING..." : "CONNECTED  00:" +
           fmt("%02.0f",(call.ticks-line.connectTicks)/120),14,mint,.5);
    if (!ringing(call)) {
        box(p, 34,309,272,179,black);
        text(p, 47,325,"TEXT RELAY",11,dim);
        for (int i=0; i<4; ++i) text(p, 47,357+i*31,line.message[i],10,white);
    }
    key(p,hangUp,"END CALL",{.75,.14,.11,1});
}

void wallet(Canvas *p, const Phone &phone) {
    box(p, 21,117,298,105,dark);
    text(p, 39,137,"BALANCE",10,dim);
    text(p, 301,137,std::to_string(phone.deliveries)+" SIGNED",10,mint,1);
    text(p, 39,167,std::to_string(phone.balance)+" CR",24,white);
    text(p, 37,241,"LAST FOUR PAYMENTS",12,ink);
    if (!phone.deliveries) text(p, 170,382,"NO PAYMENTS YET",12,metal,.5);
    for (int i=0; i<int(phone.recent.size()); ++i) {
        const auto &payment = phone.recent[i];
        if (!payment.order) continue;
        auto &job = *payment.order;
        int y = 271 + i*81;
        box(p, 33,y,274,74,white);
        text(p, 44,y+12,job.waybill,11,blue);
        text(p, 296,y+12,"+"+std::to_string(job.credits+payment.bonus)+" CR",11,green,1);
        text(p, 44,y+34,job.cargo,11,ink);
        text(p, 44,y+54,clerk(job.target),10,metal);
        if (payment.bonus) text(p, 296,y+54,"INCL "+std::to_string(payment.bonus)+" CR EXTRA",10,green,1);
    }
}

void store(Canvas *p, const Phone &phone) {
    text(p, 36,136,"FREIGHT / FREE APPS",12,ink);
    for (int i=0; i<int(brokers.size()); ++i) {
        const auto &b = brokers[i];
        int y = 166 + i*201;
        box(p, 32,y,276,185,white);
        icon(p,b.app,72,y+44);
        text(p, 118,y+20,b.name,18,ink);
        text(p, 118,y+51,b.trade,11,blue);
        text(p, 44,y+93,fmt("SIGNUP / %.0f SIGNED JOB",b.required)+(b.required==1 ? "" : "S"),11,metal);
        auto at = storeButton(i);
        int ticks = phone.accounts[i].downloaded;
        if (ticks && ticks < installTicks) {
            box(p, at.x,at.y,at.w,at.h,grey);
            box(p, at.x,at.y,at.w*ticks/installTicks,at.h,mint);
            text(p, 170,at.y+15,fmt("INSTALLING  %.0f%%",100*ticks/installTicks),12,ink,.5);
        } else key(p,at,ticks ? "OPEN" : "DOWNLOAD",ticks ? green : blue);
    }
    text(p, 170,572,"LUNA TEL / APP SERVICE",10,metal,.5);
}

void broker(Canvas *p, const Phone &phone, int i) {
    auto &b = brokers[i];
    const auto &offer = phone.offers[b.offer];
    auto action = brokerAction(phone,i);
    box(p, 21,117,298,486,white);
    icon(p,b.app,73,174);
    text(p, 117,154,b.trade,11,ink);
    text(p, 117,180,fmt("+%.0f CR EXTRA",b.bonus),13,blue);
    box(p, 38,227,264,2,grey);
    if (!phone.accounts[i].member) {
        text(p, 42,251,"DRIVER REGISTRATION",13,ink);
        text(p, 42,291,"SIGNED DELIVERIES",11,metal);
        text(p, 298,289,std::to_string(phone.deliveries)+" / "+std::to_string(b.required),12,ink,1);
        box(p, 42,318,256,10,grey);
        box(p, 42,318,256.*std::min(phone.deliveries,b.required)/b.required,10,green);
        text(p, 42,352,action == PhoneAction::Register ? "REQUIREMENT MET" : "MORE RECEIPTS NEEDED",11,ink);
        text(p, 42,382,"SOURCE / WMS RECEIPTS",10,metal);
    } else if (offer) {
        text(p, 42,250,offer->cargo,15,ink);
        text(p, 42,282,offer->target == Depot::Central ? "N RIDGE 02 > CENTRAL 01" : "CENTRAL 01 > N RIDGE 02",11,blue);
        text(p, 42,319,"PICK "+pickBin(*offer),11,ink);
        text(p, 42,345,"DROP "+std::string(dropBin(*offer)),11,ink);
        text(p, 42,382,fmt("BASE PAY  %.0f CR",offer->credits),12,ink);
    } else text(p, 42,251,"NO OPEN LISTINGS",12,ink);
    box(p, 38,419,264,2,grey);
    text(p, 42,440,"CONFIRM PICKUP IN WMS",11,ink);
    text(p, 42,464,"FOR EXTRA PAY ON DELIVERY",10,metal);
    if (action == PhoneAction::None) {
        box(p, 42,514,256,53,grey);
        text(p, 170,534,phone.accounts[i].member ? "NO JOBS" : "SIGNUP LOCKED",12,metal,.5);
    } else key(p,brokerButton,action == PhoneAction::Register ? "SIGN UP" : "BOOK IN WMS",tints[int(b.app)]);
}
} // namespace mobile

namespace wms {
constexpr Color yellow{.97, .66, .11, 1}, navy{.045, .15, .33, 1}, grey{.71, .74, .72, 1};
constexpr Color ink{.07, .105, .12, 1}, white{.93, .96, .91, 1}, lcdWhite{.84, .87, .82, 1};

std::string loadInfo(const WorkOrder &order) {
    return order.item == Item::Samples ? fmt("CARTON  %.0f KG",cartonKg) : fmt("CRATE  %.0f KG",palletKg);
}

std::string_view ratings(const WorkOrder &order) {
    return order.item == Item::Samples ? "CLASS C" : "CLASS F + C";
}

std::string pay(const WorkOrder &order, int bonus) {
    auto amount = std::to_string(order.credits);
    if (bonus) amount += "+" + std::to_string(bonus);
    return amount + " CR";
}

void button(Canvas *p, TouchArea b, const char *name, bool active) {
    box(p, b.x, b.y, b.w, b.h, active ? ink : white);
    box(p, b.x + 2, b.y + 2, b.w - 2, b.h - 2, active ? white : ink);
    box(p, b.x + 2, b.y + 2, b.w - 4, b.h - 4, active ? yellow : grey);
    text(p, b.x + b.w * .5, b.y + (b.h - 12) * .5, name, 12, ink, .5);
}

void receiptRow(Canvas *p, int i, const char *key, std::string_view value) {
    constexpr int height = 35;
    int y = 207 + i * height;
    box(p, 30, y, 280, height, i % 2 ? lcdWhite : white);
    box(p, 30, y + height - 1, 280, 1, grey);
    box(p, 118, y, 1, height, grey);
    text(p, 40, y + height / 2 - 6, key, 10, navy);
    text(p, 127, y + height / 2 - 6, value, 11, ink);
}

void stroke(Canvas *p, std::initializer_list<std::pair<int,int>> points) {
    auto last = *points.begin();
    for (auto point : points) {
        if (point == last) continue;
        line(p, last.first, last.second, point.first, point.second, navy, 1.8);
        last = point;
    }
}

void task(Canvas *p, TouchArea area, int number, const char *action, std::string_view site, std::string_view bin) {
    const double y = area.y;
    box(p, area.x,y,area.w,area.h,white);
    box(p, area.x,y,area.w,36,navy);
    box(p, area.x,y,36,36,yellow);
    text(p, 48,y+10,std::to_string(number),16,ink,.5);
    text(p, 78,y+11,action,14,white);
    text(p, 42,y+50,site,13,ink);
    text(p, 42,y+79,"BIN",11,navy);
    text(p, 87,y+75,bin,16,ink);
}

void tasks(Canvas *p, const Phone &phone, const WorkOrder &job) {
    const bool carton = job.item == Item::Samples;
    task(p,loadTask,1,carton ? "COLLECT CARTON" : "LOAD CRATE",job.origin,pickBin(job,phone.floorPickup));
    text(p, 42,231,"MF-10 / FLEET 17",11,navy);
    line(p, 42,253,298,253,grey);
    text(p, 42,266,job.cargo,12,ink);
    text(p, 298,267,job.shipment,10,navy,1);
    text(p, 42,289,loadInfo(job),10,navy);
    if (phone.verified) {
        text(p, 298,289,phone.pickedUp ? "REPORTED" : "MATCHED",10,navy,1);
        if (!phone.pickedUp) {
            button(p,rescanButton,"RESCAN",false);
            button(p,pickupButton,"CONFIRM PICKUP",true);
        } else {
            box(p,loadTask.x,loadTask.y,loadTask.w,loadTask.h,{.52,.55,.56,.48});
            box(p,loadScan.x,loadScan.y,loadScan.w,loadScan.h,grey);
            line(p,96,334,102,340,ink,3);
            line(p,102,340,112,328,ink,3);
            text(p,125,329,"COMPLETED",12,ink);
        }
    } else button(p,loadScan,carton ? "SCAN CARTON LABEL" : "SCAN CRATE LABEL",true);

    task(p,deliverTask,2,carton ? "DELIVER CARTON" : "DELIVER CRATE",job.destination,dropBin(job));
    text(p, 42,480,"RECEIVING DESK / "+std::string(clerk(job.target)),10,navy);
    button(p,deliveryScan,"SCAN DESK BADGE",true);
    text(p, 33,575,job.flightOrder,11,navy);
    text(p, 307,575,pay(job,phone.bonus),11,ink,1);
}

} // namespace wms

void handsetCase(Canvas *p) {
    using namespace wms;
    plate(p, 4, 9, 340, 653, 29, {0, 0, 0, .6});
    plate(p, -5, 167, 24, 100, 5, metal);
    plate(p, 326, 202, 18, 56, 5, orange);
    plate(p, 0, 0, 340, 656, 26, black);
    plate(p, 3, 3, 334, 648, 24, edge);
    plate(p, 5, 5, 330, 644, 22, rubber);
    plate(p, 9, 11, 322, 630, 18, yellow);
    plate(p, 16, 15, 308, 619, 14, ink);
    for (int k : {0, 1}) {
        for (double x : {3., 289.}) {
            double y = k ? 601 : 0;
            plate(p, x, y, 48, 55, 14, rubber);
            screw(p, x + 24, y + 24);
        }
    }
    for (int i = 0; i < 11; i++)
        box(p, 127 + 8 * i, 24, 4, 9, black);
    circle(p, 89, 29, 5, metal, 3);
    box(p, 240, 26, 9, 5, mint);
    line(p, 289, 37, 307, 44, edge);
    line(p, 294, 37, 306, 43, edge);
    line(p, 14, 492, 10, 534, rubber, 2);
    // A rubber key in the bezel stays accessible in every app.
    plate(p, homeKey.x,homeKey.y,homeKey.w,homeKey.h,9,black);
    plate(p, 114,608,112,29,7,edge);
    plate(p, 114,609,112,26,7,metal);
    line(p, 132,621,142,613,paper,2);
    line(p, 142,613,152,621,paper,2);
    line(p, 135,621,135,628,paper,2);
    line(p, 149,621,149,628,paper,2);
    line(p, 135,628,149,628,paper,2);
    text(p, 164,617,"HOME",11,paper);
    text(p, 62,616,"CT-4",10,dim);
}

void handsetScreen(Canvas *p, const Phone &phone) {
    using namespace wms;
    if (phone.startup < bootTicks) return mobile::boot(p,phone.startup);
    const bool trial = phone.assignment == Assignment::DockTrial;
    const bool transfer = phone.assignment == Assignment::Transfer;
    box(p, 21, 51, 298, 552, lcdWhite);
    box(p, 21, 51, 298, 24, black);
    text(p, 31, 58, "LUNA TEL / SAT", 10, paper);
    if (phone.call) text(p, 201,58,"CALL",10,mint,.5);
    else if (phone.timing) text(p, 201,58,"TIMER",10,mint,.5);
    text(p, 274, 58, "42%", 10, paper, 1);
    box(p, 283, 58, 25, 10, metal);
    box(p, 285, 60, 10, 6, paper);
    if (phone.app == App::Home) return mobile::home(p,phone);
    if (phone.app != App::Wms) {
        constexpr std::array names{"WMS","PHONE","APP STORE","WALLET","RUSH","AXLE","DRIVER LICENCE"};
        box(p, 21,75,298,42,mobile::tints[int(phone.app)]);
        text(p, 36,88,names[int(phone.app)],15,white);
        text(p, 302,91,"CT-4",10,white,1);
        if (phone.app == App::Licence) return mobile::licence(p,phone.licence);
        if (phone.app == App::Dialler) return mobile::dialler(p,phone);
        if (phone.app == App::Wallet) return mobile::wallet(p,phone);
        if (phone.app == App::Store) return mobile::store(p,phone);
        for (int i=0; i<int(brokers.size()); ++i)
            if (phone.app == brokers[i].app) return mobile::broker(p,phone,i);
    }
    box(p, 21, 75, 298, 42, navy);
    const auto &job = phone.order;
    if (phone.page == PhonePage::Gigs || !job) {
        auto list = gigList(phone);
        text(p, 32,88,"WMS MOBILE",15,white);
        text(p, 307,91,"V3.14",10,white,1);
        box(p, 21,117,298,46,ink);
        text(p, 34,132,"GIGS",15,white);
        text(p, 304,134,std::to_string(list.count)+" OPEN",12,yellow,1);
        if (!list.count) {
            text(p, 170,228,"NO OPEN GIGS",14,navy,.5);
            if (phone.assignment != Assignment::Delivery) {
                text(p, 170,295,trial ? "PORT SERVICES / L01" : "FLIGHT TEST",12,ink,.5);
                text(p, 170,323,trial ? "CLAMP TEST" : transfer ? "LUNAR ORBIT > HOME FLYBY" :
                       "PAD 01 / 1.00 G",11,navy,.5);
            }
        }
        for (int i=0; i<list.count; ++i) {
            auto area = gigRow(i);
            double y = area.y;
            const auto &order = *list.rows[i].order;
            const int bonus = job && job->waybill == order.waybill ? phone.bonus : phone.parked[int(order.item)].bonus;
            box(p, area.x,y,area.w,area.h-2,i%2 ? lcdWhite : white);
            text(p, 35,y+13,order.customer,15,ink);
            text(p, 305,y+13,">",14,navy,1);
            text(p, 35,y+42,order.cargo,11,navy);
            text(p, 305,y+43,order.shipment,10,navy,1);
            auto from = order.origin == loadingBayLabel ? "CENTRAL 04" : order.origin;
            text(p, 35,y+68,std::string(from)+" > "+std::string(order.destination),10,ink);
            text(p, 35,y+91,loadInfo(order),10,navy);
            text(p, 305,y+91,ratings(order),10,navy,1);
            text(p, 35,y+116,"PICK "+pickBin(order,phone.floorPickup),11,ink);
            text(p, 305,y+114,pay(order,bonus),11,ink,1);
        }
        return;
    }
    const bool scan = phone.page == PhonePage::Scanner;
    const bool done = paid(phone);
    text(p, 34,89,scan ? "< GIG" : "< GIGS",13,white);
    text(p, 306,90,job->customer,12,white,1);
    if (!scan && !done) return tasks(p,phone,*job);

    text(p, 40,139,job->cargo,12,ink);
    text(p, 300,140,job->shipment,10,navy,1);
    box(p, 30,174,280,33,ink);
    text(p, 40,185,scan ? "SCANNER / 1D" : job->flightOrder,11,white);
    text(p, 300,185,done ? "PAID" : phone.pickedUp ? "PICKED UP" :
           phone.verified ? "VERIFIED" : "ISSUED",11,yellow,1);
    if (scan) {
        box(p, 30, 218, 280, 220, ink);
        text(p, 170, 444, phone.scanCode.empty() ? "AIM AT LABEL OR BADGE" : phone.scanCode, 10, navy, .5);
        text(p, 170, 465, phone.notice.empty() ? "RIGHT DRAG TO AIM" : phone.notice, 11, ink, .5);
        button(p, readButton, "READ CODE", true);
        if (matchedLabel(phone)) button(p,confirmScan,"CONFIRM PICKUP",true);
        else text(p, 170,560,phone.pickedUp ? "BADGE AT RECEIVING DESK" : "SCAN SHIPMENT LABEL",10,navy,.5);
    } else {
        button(p,receiptScan,"SCAN CODE",true);
        receiptRow(p, 0, "REF", job->waybill);
        receiptRow(p, 1, "CARGO", job->cargo);
        receiptRow(p, 2, "SITE", job->destination);
        receiptRow(p, 3, "SIGNED", clerk(job->target));
        receiptRow(p, 4, "CREDIT", "+" + std::to_string(job->credits + pickupBonus(phone)) + " CR");
        receiptRow(p, 5, "BALANCE", std::to_string(phone.balance) + " CR");
        box(p, 30, 431, 280, 98, white);
        text(p, 43, 443, "PROOF OF DELIVERY", 10, navy);
        line(p, 43, 511, 296, 511, grey);
        if (job->target == Depot::Central) {
            stroke(p, {{104,474},{109,466},{99,464},{75,475},{73,481},{105,492},
                    {102,499},{71,505},{64,500},{123,488}});
            stroke(p, {{147,467},{125,500},{162,485},{164,489},{160,494},{171,492},
                    {193,469},{175,496},{203,485},{191,494},{204,493},{208,486},{254,487}});
            stroke(p, {{122,473},{217,470}});
        } else {
            stroke(p, {{60,501},{82,466},{75,495},{104,469},{96,500},{136,485}});
            stroke(p, {{136,498},{160,465},{126,479},{150,463},{178,465},{181,477},
                    {164,494},{128,502},{171,491},{180,486},{169,498},{184,488},
                    {183,495},{199,472},{190,494},{202,488},{204,493},{226,465},
                    {209,495},{243,489}});
            stroke(p, {{105,506},{266,495}});
        }
    }
}

void handset(Canvas *p, const Phone &phone) {
    handsetCase(p);
    handsetScreen(p,phone);
}

double smooth(double t) {
    t = std::clamp(t,0.,1.);
    return t*t*(3-2*t);
}

// The thumb slides up the left bumper, taps WMS and settles back on the rim.
void phoneGrip(Canvas *p, int tick) {
    const double reach = smooth((tick-wmsTapTick+54)/42.) * smooth((startupTicks-tick)/36.);
    const auto tile = appTile(int(App::Wms));
    const double x = reach*(tile.x+37), y = 438 + reach*(tile.y+40-438);
    const double base = 507-119*reach;
    line(p,-25,base,x,y,black,35);
    line(p,-24,base,x,y,metal,27);
    plate(p,x-16,y-28,31,58,11,rubber);
    for (int i=0; i<3; ++i) line(p,x-11,y-4+i*6,x+9,y-1+i*6,metal,3);
}

namespace print {
constexpr Color ink{.037,.061,.071,1}, sheet{.93,.91,.82,1}, yellow{1,.69,.08,1};

void form(Canvas *p, int i, std::string_view ref, std::string_view title) {
    // Three columns of five sleeves fit above the flight computer.
    p->ox = (1284 + 119 * (i%3)) / .625;
    p->oy = (2 + 71 * (i/3)) / .625;
    const auto scale = p->scale;
    p->scale *= .625;
    box(p, 0,0,170,110,sheet);
    box(p, 0,0,170,19,ink);
    text(p, 8,5,title,9,sheet);
    box(p, 141,0,29,19,yellow);
    text(p, 155,5,"1D",9,ink,.5);
    text(p, 85,28,ref,10,ink,.5);
    barcode(p,10,45,150,45,ref,ink);
    text(p, 9,95,"LM / 086   REV 03",7,ink);
    box(p, 134,95,26,7,ink);
    p->scale = scale;
}

void sign(Canvas *p, int row, std::string_view name, Color ground, Color type) {
    box(p, 0,row*24,348,23,ground);
    text(p, 174,row*24+4,name,15,type,.5);
}

} // namespace print

// Printed stock shares the unused strips above and below the flight computer.
void stationery(Canvas *p, const Scene &s) {
    using namespace print;
    form(p, 0,s.dispatchOrder->waybill,s.dispatchOrder->shipment);
    form(p, 1,s.consignments[0] ? s.consignments[0]->waybill : "STOCK",s.consignments[0] ? s.consignments[0]->shipment : "FREIGHT NOTE");
    form(p, 2,otherCartons[0],"EXPRESS");
    form(p, 3,s.consignments[1] ? s.consignments[1]->waybill : "STOCK",s.consignments[1] ? s.consignments[1]->shipment : "EXPRESS");
    form(p, 4,otherCartons[1],"EXPRESS");
    form(p, 5,clerk(s.depot),"DESK BADGE");
    for (int i=0; i<int(stock.size()); ++i) form(p, 6+i,stock[i].code,stock[i].description);
    // The final sleeve slot above the computer holds the two fleet plates.
    p->ox = 1522;
    p->oy = 286;
    for (int i=0; i<2; ++i) {
        box(p, 0,i*35,106,33,ink);
        text(p, 53,i*35+5,fmt("F %02.0f",i && s.parkedLift ? s.parkedLift->number : s.bay.number),22,paper,.5);
    }
    p->ox = 1284;
    p->oy = 620;
    sign(p, 0,s.depot == Depot::Central ? "CENTRAL / BAY 04" : "NORTH RIDGE / 02",ink,paper);
    sign(p, 1,"RECEIVING",yellow,ink);
    sign(p, 2,"C / EXPRESS",ink,paper);
    sign(p, 3,"IN-01 / RECEIVING",ink,paper);
    sign(p, 4,s.depot == Depot::Central ? "OUT-02 / STAGING" : "OUT-01 / STAGING",yellow,ink);
    sign(p, 5,"FC-12 / CELL",ink,yellow);
    sign(p, 6,"PARCEL TRAY",ink,paper);
    sign(p, 7,"STAFF ENTRY",ink,paper);
    sign(p, 8,"LIFT POOL / CHARGE",ink,yellow);
    sign(p, 9,"LIFT SERVICE",yellow,ink);
    sign(p, 10,"MF-10 / FLEET 17",ink,yellow);
    // Two permanent row signs and sixteen shelf-edge labels, even for empty bins.
    p->oy = 884;
    for (int row=0; row<2; ++row) {
        box(p, row*174,0,172,25,row ? ink : yellow);
        text(p, row*174+86,4,row ? "ROW B" : "ROW A",17,row ? paper : ink,.5);
        for (int level : {1,2}) for (int i=0; i<4; ++i) {
            const Bin bin{row ? 'B' : 'A',level,i+1};
            int y = 28 + (2*row+level-1)*18;
            box(p, i*87,y,85,17,level == 2 ? yellow : paper);
            text(p, i*87+37,y+3,binAddress(bin),11,ink,.5);
            const int x = i*87+77;
            line(p, x-4,y+7,x,y+11,ink,2);
            line(p, x+4,y+7,x,y+11,ink,2);
        }
    }
    p->oy = 986;
    for (int i=0;i<3;++i) {
        box(p, i*116,0,112,37,yellow);
        text(p, i*116+56,12,"C-1-0" + std::to_string(1+i),13,ink,.5);
    }
    for (int i=0;i<3;++i) {
        box(p, i*116,44,112,37,ink);
        const auto &cell = s.counter.rack[i%2];
        double kg = i == 2 ? s.socket ? s.shipFuel : -1 : cell.value_or(-1);
        text(p, i*116+56,56,kg < 0 ? "EMPTY" : fmt("%03.0f KG",kg),13,mint,.5);
    }
    p->ox = p->oy = 0;
}

void concourseSign(Canvas *p, int i,std::string_view label,Color bg,Color fg) {
    p->ox = 320*(i%3);
    p->oy = 720+36*(i/3);
    box(p, 0,0,320,36,bg);
    double size = std::min(23.,294./std::max(1.,double(label.size())));
    text(p, 160,18-size/2,label,size,fg,.5);
}

// Off Duty uses the overhead panel strip for concourse signs.
void concourseSigns(Canvas *p, const Scene &s) {
    const Color ink{.024,.059,.084,1},cream{.99,.91,.71,1},blue{.035,.24,.48,1};
    const auto &d = s.district;
    concourseSign(p, 0,"HOMES    /    HAB 03",blue,paper);
    concourseSign(p, 1,"MARKET    /    LOOP 01",amber,ink);
    concourseSign(p, 2,"3C    /    M. VALE",ink,cream);
    concourseSign(p, 3,d.open ? "CLOSE" : "OPEN",ink,mint);
    concourseSign(p, 4,"LIGHT",ink,cream);
    concourseSign(p, 5,"LOOP 01    /    MARKET",blue,paper);
    concourseSign(p, 6,"LOOP 01    /    HOMES",blue,paper);
    concourseSign(p, 7,"HOT SHIFT    /    24 H",orange,ink);
    concourseSign(p, 8,"PEA SOUP",ink,cream);
    concourseSign(p, 9,"BEAN STEW",ink,cream);
    concourseSign(p, 10,d.heating ? "HEATING ..." : d.meal!=Lunch::None ? "TAKE MEAL" :
         d.mealsLeft ? "CREW MEALS   /   "+std::to_string(d.mealsLeft)+" LEFT" : "EMPTY",ink,mint);
    concourseSign(p, 11,"ORBITAL MOTORS",blue,paper);
    const auto &ad = showroom[d.model];
    concourseSign(p, 12,std::string(ad.model)+"   /   "+ad.role,ink,cream);
    concourseSign(p, 13,ad.capacity,ink,paper);
    concourseSign(p, 14,ad.price,ink,mint);
    concourseSign(p, 15,"NEXT MODEL",amber,ink);
    concourseSign(p, 16,"LOAD BOARD  /  SAMPLE",ink,amber);
    const auto &job = s.posting;
    concourseSign(p, 17,job ? job->cargo : "POSTING CLOSED",cream,ink);
    concourseSign(p, 18,job ? std::string(job->origin)+"  TO  "+std::string(job->destination) : "CHECK BACK LATER",cream,ink);
    concourseSign(p, 19,job ? job->waybill+"   /   "+std::to_string(job->credits)+" CR" : "",cream,ink);
    concourseSign(p, 20,job ? "SAMPLE WAYBILL" : "",ink,mint);
    concourseSign(p, 21,"NEXT LOAD",amber,ink);
    concourseSign(p, 22,"3B    /    K. LEE",ink,cream);
    concourseSign(p, 23,"3D    /    A. IBRAHIM",ink,cream);
    concourseSign(p, 25,"MARKET    /    ON FOOT",amber,ink);
    concourseSign(p, 26,"HAB 03    /    LOCAL",blue,paper);
    concourseSign(p, 27,"MARKET    /    LOCAL",amber,ink);
    concourseSign(p, 28,d.tramTick<halfTrip ? "NEXT   /   MARKET" : "NEXT   /   HOMES",ink,mint);
    p->ox = p->oy = 0;
}

SDL_Vertex visionPoint(const Canvas &p, double w, double h, int i, double distance, double opacity) {
    const double angle = i * 5 * rad;
    return point(p, w * .5 + distance * std::cos(angle), h * .5 + distance * std::sin(angle),
                   {0, 0, 0, float(opacity)});
}

void tunnelVision(Canvas *p, double w, double h, double loss) {
    // Draw over the whole view, including the instrument panel and phone.
    p->ox = p->oy = 0;
    if (loss >= 1) {
        box(p, 0, 0, w, h, {0, 0, 0, 1});
        return;
    }
    const double radius = std::hypot(w, h) * .51;
    const double inner = radius * std::max(0., 1 - loss * 1.4);
    const double outer = radius * (1.4 - loss * 1.2);
    const double dimming = std::max(0., (loss - .72) / .28);
    for (int i = 0; i < 72; ++i) {
        auto a = visionPoint(*p, w, h, i, outer, 1);
        auto b = visionPoint(*p, w, h, i + 1, outer, 1);
        quad(p, visionPoint(*p, w, h, i, inner, dimming), a, b,
             visionPoint(*p, w, h, i + 1, inner, dimming));
        if (outer < radius)
            quad(p, a, visionPoint(*p, w, h, i, radius, 1),
                 visionPoint(*p, w, h, i + 1, radius, 1), b);
    }
}

void devButton(Canvas *p, TouchArea area, std::string_view label, bool active = false) {
    plate(p, area.x, area.y, area.w, area.h, 3, active ? mint : Color{.10, .18, .23, 1});
    text(p, area.x + area.w / 2, area.y + area.h / 2 - 5, label, 10, active ? black : paper, .5);
}

void developerMenu(Canvas *p, const Scene &s, double width) {
    const auto clock = s.solar;
    const bool compact = compactDevMenu(s.wash.active, s.ground.place, s.phone.held, s.phase);
    const auto panel = devPanel(s.body,compact);
    p->ox = devLeft(width);
    p->oy = 0;
    plate(p, panel.x, panel.y, panel.w, panel.h, 6, black);
    text(p, 32, 32, "DEV / SESSION", 12, mint);
    devButton(p, devReset(s.body,compact), s.wash.active ? "RESET WASH BAY" : "RESET SCENARIO");
    if (compact) {
        text(p, 322,33,"F3 TO CLOSE",10,dim,1);
        return;
    }
    int minute = int(clock.hour * 60 + 1e-7) % 1440;
    std::array<char, 8> time{};
    std::snprintf(time.data(), time.size(), "%02d:%02d", minute / 60, minute % 60);
    text(p, 322, 30, time.data(), 18, paper, 1);
    text(p, 32, 60, "RUNNING AT 1X   /   F3 TO CLOSE", 9, dim);
    box(p, solarTrack.x, 90, solarTrack.w, 6, {.12, .24, .45, 1});
    box(p, solarTrack.x + solarTrack.w / 4, 90, solarTrack.w / 2, 6, amber);
    for (int i = 0; i <= 4; ++i)
        box(p, solarTrack.x + i * solarTrack.w / 4 - .5, 86, 1, 14, dim);
    double x = solarTrack.x + solarTrack.w * clock.hour / 24;
    plate(p, x - 4, 81, 8, 24, 2, paper);
    constexpr std::array labels{"DAWN", "NOON", "DUSK", "NIGHT"};
    for (int i = 0; i < 4; ++i)
        devButton(p, solarPreset(i), labels[i], !clock.cycling && clock.hour == presetHours[i]);
    devButton(p, cycleButton, clock.cycling ? "STOP CYCLE" : "CYCLE / 60 SEC", clock.cycling);
    devButton(p, defaultButton, "DEFAULT");
    if (s.body == moon) {
        devButton(p, combinerKey, "SEAT HUD", s.hudActive);
    } else {
        text(p, 32, 209, "WEATHER", 10, mint);
        constexpr std::array weather{"CLEAR", "DYNAMIC", "RAIN", "FOG"};
        for (int i = 0; i <= int(Weather::Fog); ++i) devButton(p, weatherPreset(i), weather[i], s.weather == Weather(i));
        text(p, 32, 277, "WIND", 10, mint);
        std::array<char, 20> speed{};
        std::snprintf(speed.data(), speed.size(), "%.1f M/S", length(s.windVelocity));
        text(p, 322, 277, speed.data(), 10, paper, 1);
        constexpr std::array winds{"CALM", "BREEZE", "WINDY", "GALE"};
        for (int i = 0; i <= int(Wind::Gale); ++i) devButton(p, windPreset(i), winds[i], s.wind == Wind(i));
    }
}

// The warehouse sign uses its own sensors even with the cable disconnected.
static void dockSign(Canvas *p, const Scene &s) {
    const auto &a = s.dock.approach;
    box(p, 970, 992, 304, 84, black);
    box(p, 975, 997, 294, 74, lcd);
    if (s.ground.bridges[size_t(s.depot)].stroke) {
        text(p, 1122, 1004, s.dock.status, 23, mint, .5);
        text(p, 1122, 1043, fmt("BRIDGE %.0f KPA", DockView::bridgeKPa), 19, paper, .5);
    } else if (a.contact) {
        text(p, 1122, 1004, "CONTACT", 23, mint, .5);
        text(p, 1122, 1043, "BRIDGE STOWED", 16, paper, .5);
    } else {
        text(p, 1122, 1004, s.depot == Depot::NorthRidge ? "NORTH RIDGE" : "CENTRAL  04", 20, paper, .5);
        text(p, 1122, 1043, fmt("GAP %+.1f M", a.gap), 18, amber, .5);
    }
}

void switchSection(Canvas *p, int x,int width,const char *name) {
    plate(p, x+2,3,width-4,204,8,metal);
    text(p, x+width/2,14,name,14,paper,.5);
    line(p, x+14,36,x+width-14,36,edge,2);
    for (int dx : {15,width-15}) screw(p,x+dx,18);
}

// Artwork for the inclined overhead and the weatherproof switches by the sill.
static void departurePanels(Canvas *p, const Scene &s) {
    const auto &g = s.ground;
    const auto &dock = s.dock;
    constexpr std::array names{"HATCH","AIRSTAIR","PARK","ORBIT","THRUST"};
    // Screen-printed plates below the forklift instruments on the sheet.
    p->ox = 1648;
    p->oy = 620;
    box(p, 0,0,320,232,rubber);
    text(p, 189,15,"HATCH",14,paper,.5);
    text(p, 276,15,"STAIR",14,paper,.5);
    line(p, 8,44,312,44,metal,3);
    line(p, 233,10,233,221,metal,2);
    text(p, 13,68,"CLOSED",18,paper);
    text(p, 13,126,"LOCKED",18,paper);
    text(p, 13,184,"SEAL FAULT",15,amber);
    p->oy = 860;
    box(p, 0,0,212,212,rubber);
    text(p, 151,12,"LOCK",16,paper,.5);
    text(p, 135,183,"UNLOCK",14,paper,.5);
    for (int i=0; i<=8; ++i) {
        double a = i * 7.5 * rad;
        line(p, 53+129*std::cos(a),53+129*std::sin(a),
               53+138*std::cos(a),53+138*std::sin(a),i%3 ? metal : paper,3);
    }
    p->ox = 0;
    p->oy = 720;
    // Printed legends, independent of the actuator position.
    constexpr std::array actions{"OPEN", "SHUT"};
    for (int i = 1; i < 3; ++i) {
        double y = 90 * i;
        box(p, 980,y,180,90,black);
        text(p, 1070,y+6,names[i-1],18,paper,.5);
        for (int j = 0; j < 2; ++j)
            text(p, 1025+90*j,y+47,actions[j],19,paper,.5);
    }
    box(p, 980,0,180,88,black);
    // The BAY video comes over the connector. The ship still has its own
    // survey measurements and door switches when the cable is out of reach.
    if (!dock.approach.contact) {
        text(p, 1070,8,"BAY / NO LINK",12,paper,.5);
        if (s.hud.surface == SurfacePage::Coupling || s.hud.surface == SurfacePage::Lane) {
            text(p, 1070,28,fmt("GAP  %+.2f M",dock.approach.gap),11,paper,.5);
            text(p, 1070,47,fmt("SILL %+.2f M",dock.approach.offset),11,paper,.5);
            text(p, 1070,66,fmt("YAW  %+.1f DEG",dock.approach.yaw/rad),11,paper,.5);
        }
    } else {
        text(p, 1070,70,dock.monitor,11,paper,.5);
    }
    constexpr std::array keys{"HOLD", "REAR", "BAY", "DOCK"};
    for (int i = 0; i < 4; ++i) {
        double y = 8 + 50*i;
        box(p, 1168,y,104,48,i == 3 ? Color{.62,.22,.035,1} : metal);
        box(p, 1185,y+4,70,5,rubber);
        text(p, 1220,y+18,keys[i],17,paper,.5);
    }
    if (s.warehouseView && !s.bayWithCockpit) {
        p->oy = 0;
        return;
    }

    // Six light switches share a rail with the three guarded service rockers.
    box(p, 0,0,960,210,rubber);
    switchSection(p, 0,300,"01   WORK LIGHTS");
    switchSection(p, 300,300,"02   SIGNALS");
    switchSection(p, 600,360,"03   SERVICES");
    constexpr std::array lamps{"HEAD","FLOOD","HAZ","NAV","BCN","STRB"};
    const std::array lit{s.headlights,s.floods,s.amberFlash,s.nav,s.redFlash,s.whiteFlash};
    constexpr std::array lenses{paper,paper,amber,mint,alarm,paper};
    for (int i=0; i<6; ++i) {
        int x = 50 + 100*i;
        text(p, x,47,lamps[i],14,paper,.5);
        plate(p, x-28,73,56,56,11,rubber);
        plate(p, x-21,80,42,42,10,edge);
        plate(p, x-22,148,44,13,4,black);
        box(p, x-18,151,36,7,lit[i] ? lenses[i] : rubber);
    }
    text(p, 150,179,"LANDING   /   APRON",11,dim,.5);
    text(p, 450,179,"POSITION   /   ANTI COLL",11,dim,.5);
    const std::array<std::string_view, 3> states{g.parking ? "SET" : "FREE",
        s.station.display || s.station.mode == Capture::Armed ? s.station.status : "FREE",
        attached(s.station.mode) ? "INHIBIT" : g.engines ? "ARMED" : "SAFE"};
    for (int i=0; i<3; ++i) {
        double x = overheadX(i+1);
        text(p, x,46,names[i+2],14,paper,.5);
        plate(p, x-36,66,72,66,5,black);
        box(p, x-45,140,90,25,black);
        if (s.bus) {
            auto lock = i==0 ? s.hud.engines.parkLock : i==2 ? s.hud.engines.thrustLock : std::string_view{};
            if (lock.empty()) text(p, x,146,states[i],12,mint,.5);
            else text(p, x,147,lock,10,amber,.5);
        }
    }
    if (s.bus) {
        text(p, 660,179,stickModes[int(s.steering)],12,mint,.5);
        if (s.station.display)
            text(p, 840,179,fmt("L%02.0f  /  ORBIT",s.station.number),12,paper,.5);
        else if (dock.approach.contact)
            text(p, 840,179,fmt("GAP  %.0f KPA",dock.gapKPa),12,amber,.5);
        else text(p, 840,179,fmt("%.1f KM/H",3.6*std::abs(g.gear.speed)),12,mint,.5);
    }
    // The starter and trip button spring back. The other handles latch.
    p->oy = 935;
    plate(p, 0,0,760,142,8,rubber);
    constexpr std::array masters{"BATT","FEED","COOL","HOLD START","STOP","AVION"};
    const auto &e = s.power;
    for (int i=0; i<6; ++i) {
        double x = 380 + (i-2.5)*123;
        plate(p, x-59,3,118,136,5,metal);
        text(p, x,11,masters[i],i==3 ? 11 : 15,i==3 ? amber : paper,.5);
        plate(p, x-51,106,102,26,3,black);
        if (!s.bus) continue;
        std::string label{};
        switch(i) {
        case 0: label = s.onBattery ? "BATT 28V" : "CELL 28V"; break;
        case 1: label = s.fuelAvailable ? fmt("%.1f BAR",4.*e.pressure/primeTicks) : "NO FUEL"; break;
        case 2: label = fmt("%.0f L/M",40.*e.flow/flowTicks); break;
        case 3: label = e.starter == startTicks ? "RUN" : fmt("%.0f %%",100.*e.starter/startTicks); break;
        case 4: label = fmt("%.1f A",s.busAmps); break;
        case 5: label = e.avionics ? "ON" : "OFF"; break;
        }
        bool low = (i==1 && e.pressure<primeTicks*3/4) || (i==2 && e.flow<flowTicks*3/4);
        text(p, x,113,label,12,low || (i==0 && s.onBattery) ? amber : mint,.5);
    }
    for (double x : {9.,751.}) for (double y : {13.,129.}) screw(p,x,y);
    p->oy = 0;
}

void helpColumn(Canvas *p, double x, const HelpColumn &column, bool compact) {
    text(p, x, 197, column.heading, 14, amber);
    double y = 237;
    for (auto row : column.rows) {
        line(p, x, y - 14, x + 439, y - 14, metal, 1);
        text(p, x, y, row.control, 12, mint);
        text(p, x + 172, y, row.action, 13, paper);
        y += compact ? 39 : 43;
    }
}

void help(Canvas *p, const HelpPage &page) {
    box(p, 134, 91, 1012, 538, { .014, .029, .042, 1 });
    box(p, 134, 91, 1012, 4, amber);
    text(p, 174, 126, page.title, 20, paper);
    plate(p, 915, 118, 191, 36, 5, rubber);
    text(p, 1010, 130, "F1 / ESC  CLOSE", 12, mint, .5);
    line(p, 174, 172, 1106, 172, edge);
    bool compact = !page.note.empty();
    line(p, 640, 197, 640, compact ? 493 : 521, metal);
    helpColumn(p, 174, page.left, compact);
    helpColumn(p, 667, page.right, compact);
    if (compact) text(p, 174, page.detail.empty() ? 518 : 502, page.note, 11, amber);
    if (!page.detail.empty()) text(p, 174, 527, page.detail, 11, dim);
    box(p, 134, 554, 1012, 75, rubber);
    int x = 174;
    for (Binding item : {page.utility, {"ESC", "PAUSE"}, {"F3", "DEV MENU"}, {"F5", "NEW RUN"}}) {
        text(p, x, 585, item.control, 13, mint);
        text(p, x + 54, 585, item.action, 13, paper);
        x += 248;
    }
}

Color swatch(Vec rgb, double gain = 1) {
    return {float(rgb.x*gain),float(rgb.y*gain),float(rgb.z*gain),1};
}

// A small printed badge photo with the same hair and uniform as the 3D driver.
void portrait(Canvas *p, TouchArea b, int i, bool chosen) {
    auto u = operatorLooks[i];
    auto skin = swatch(u.skin), shade = swatch(u.skin,.72), cut = swatch(u.hair);
    auto x = b.x+56, y = b.y+55;
    box(p,b.x,b.y,b.w,b.h,chosen ? amber : metal);
    box(p,b.x+2,b.y+2,b.w-4,116,{.108,.182,.212,1});
    for (int n = 0; n < 5; ++n) box(p,b.x+3,b.y+14+n*20,b.w-6,1,hair);
    if (i == 2) plate(p,x-28,y-28,56,70,12,cut);
    plate(p,x-45,y+35,90,28,13,swatch(u.shirt));
    plate(p,x-12,y+18,24,26,6,shade);
    for (int side : {-1,1}) {
        double a = x+side*20;
        line(p,a,y+38,a+side*3,y+58,swatch(u.vest),15);
        box(p,a-8,y+51,16,5,paper);
        plate(p,x+side*21-4,y-2,8,14,3,shade);
    }
    plate(p,x-22,y-29,44,61,13,skin);
    if (i == 0 || i == 3) {
        plate(p,x-20,y+13,40,20,9,i==3 ? cut : swatch(u.skin,.58));
        plate(p,x-12,y+9,24,14,6,skin);
    }
    if (i == 1) {
        for (int n=-2;n<=2;++n) plate(p,x+n*9-8,y-42+n*n*2,16,26,7,cut);
        plate(p,x-24,y-27,48,14,5,cut);
    } else {
        plate(p,x-24,y-35,48,i==3 ? 14 : 21,7,cut);
        if (i==2) line(p,x-5,y-24,x+21,y-8,cut,10);
        if (i==0) line(p,x-19,y-11,x+11,y-24,cut,10);
    }
    for (int side : {-1,1}) {
        double a = x+side*10;
        line(p,a-5,y-5,a+5,y-5,black,2);
        box(p,a-2,y,4,4,black);
    }
    line(p,x,y+3,x-2,y+10,shade,3);
    line(p,x-5,y+17,x+5,y+17,rubber,2);
    text(p,x,y+75,fmt("0%.0f",i+1),12,chosen ? black : paper,.5);
    if (chosen) {
        line(p,x+29,y+80,x+33,y+84,black,2);
        line(p,x+33,y+84,x+41,y+75,black,2);
    }
}

void characterMenu(Canvas *p, const Overlay &ui, double w, double h) {
    auto first = menuButton(Screen::Character,0,w,h);
    double x = first.x, y = first.y;
    Color shade{.012,.028,.046,.97}, clear{.012,.028,.046,0};
    box(p,0,0,x+512,h,shade);
    quad(p,point(*p,x+512,0,shade),point(*p,x+752,0,clear),
           point(*p,x+752,h,clear),point(*p,x+512,h,shade));
    text(p,x,y-122,"CENTRAL FREIGHT   /   OPERATOR ID",12,amber);
    text(p,x,y-85,"CREATE CHARACTER",29,paper);
    text(p,x,y-30,"SELECT PORTRAIT",11,dim);
    text(p,x+490,y-30,"<  >",12,dim,1);
    for (int i=0;i<startShift;++i)
        portrait(p,menuButton(Screen::Character,i,w,h),i,ui.character.look==i);
    text(p,x,y+186,"NAME ON LICENCE",11,dim);
    const auto &name = ui.character.name;
    box(p,x,y+209,490,53,glass);
    box(p,x,y+261,490,2,mint);
    text(p,x+16,y+225,name.empty() ? "M. VALE" : name,20,name.empty() ? dim : paper);
    box(p,x+12+19.6*name.size(),y+222,2,26,mint);
    for (int i : {startShift,cancelCharacter}) {
        auto a=menuButton(Screen::Character,i,w,h);
        bool start=i==startShift;
        box(p,a.x,a.y,a.w,a.h,start ? amber : rubber);
        if (ui.selection==i) box(p,a.x,a.y+a.h-3,a.w,3,paper);
        text(p,a.x+16,a.y+20,start ? "START SHIFT" : "BACK",14,start ? black : paper);
        if (start) text(p,a.x+a.w-16,a.y+22,"ENTER  >",10,black,1);
    }
}

void menus(Canvas *p, const Overlay &ui, double w, double h) {
    p->ox = p->oy = 0;
    if (ui.screen == Screen::Character) return characterMenu(p,ui,w,h);
    const bool demos = ui.screen == Screen::Demos;
    const auto first = menuButton(ui.screen, 0, w, h);
    const double left = first.x;
    if (titleScreen(ui.screen)) {
        Color shade{.012, .028, .046, .96}, clear{.012, .028, .046, 0};
        double x = left + first.w - 45;
        box(p, 0, 0, x, h, shade);
        quad(p, point(*p, x, 0, shade), point(*p, x+260, 0, clear),
               point(*p, x+260, h, clear), point(*p, x, h, shade));
        const double top = first.y - (demos ? 128 : 112);
        text(p, left, top, "DOCK & STOCK", demos ? 36 : 32, paper);
        for (int i = 0; i < 3; ++i)
            line(p, left+3+9*i, top+64, left+8+9*i, top+54, amber, 4);
        text(p, left+40, top+54, "PRE-PRE-PRE-ALPHA", 10, amber);
        line(p, left+224, top+59, left+first.w, top+59, hair, 1);
        if (ui.screen == Screen::Starting) {
            const auto &scenario = scenarios[ui.selection];
            box(p, left, first.y, first.w, 122, black);
            box(p, left, first.y, 4, 122, amber);
            text(p, left+18, first.y+17, "LOADING...", 12, amber);
            text(p, left+18, first.y+49, scenario.name, 15, paper);
            text(p, left+18, first.y+87, scenario.location, 11, dim);
            return;
        }
        if (demos) text(p, left, top+93, "DEMO / TEST", 16, paper);
    } else {
        box(p, 0, 0, w, h, {0, .012, .024, .62});
        box(p, left-36, first.y-88, first.w+72, 264, black);
        box(p, left-36, first.y-88, first.w+72, 3, amber);
        text(p, left, first.y-55, "PAUSED", 22, paper);
        text(p, left+first.w, first.y-49, "ESC / RESUME", 10, dim, 1);
        text(p, w/2, first.y+135, "EXITING DISCARDS THIS SESSION", 10, amber, .5);
    }
    for (int i = 0; i < buttonCount(ui.screen); ++i) {
        auto [x,y,bw,bh] = menuButton(ui.screen, i, w, h);
        const bool selected = ui.selection == i;
        const bool primary = !demos && i == 0;
        const bool scenario = demos && i < backButton;
        const bool shortcut = ui.screen == Screen::Title && i == demoButton;
        const double cy = y + bh/2;
        Color ink = selected ? black : shortcut ? dim : primary ? amber : paper;
        if (selected)
            box(p, x, y, bw, bh, ui.pressed == i ? orange : amber);
        else if (scenario)
            line(p, x, y+bh, x+bw, y+bh, {.37, .48, .53, .45}, 1);
        else if (!shortcut) {
            box(p, x, y, bw, bh, rubber);
            box(p, x, y, 3, bh, primary ? amber : edge);
        }
        if (shortcut) {
            for (int j = 0; j < 4; ++j)
                box(p, x+10+8*(j%2), cy-7+8*(j/2), 6, 6, ink);
            text(p, x+34, cy-5, "DEMO / TEST", 10, ink);
        } else if (scenario) {
            const auto &item = scenarios[i+1];
            text(p, x+15, cy-6, item.name, 12.5, ink);
            text(p, x+bw-38, cy-5, item.location, 10, selected ? black : dim, 1);
        } else if (ui.screen == Screen::Title) {
            text(p, x+18, cy-8, primary ? "NEW GAME" : "EXIT", 16, ink);
        } else {
            const char *label = demos ? "BACK" : primary ? "RESUME" : "EXIT TO MAIN MENU";
            text(p, x+15, cy-6.5, label, 13, ink);
        }
        if (selected || primary) {
            double dx = demos && i == backButton ? -5 : 5;
            line(p, x+bw-19, cy-5, x+bw-19+dx, cy, ink, 2);
            line(p, x+bw-19+dx, cy, x+bw-19, cy+5, ink, 2);
        }
    }
}
} // namespace

std::vector<SDL_Vertex> loadingPanel(LoadStage stage, int width, int height) {
    constexpr std::array labels{
        "DISPLAYS", "TERRAIN AND SKY", "VEHICLES", "WAREHOUSE", "WORLD DATA", "AUDIO", "FIRST FRAME"};
    constexpr int count = int(std::size(labels));
    static_assert(int(LoadStage::FirstFrame) + 1 == count);
    float scale = panelScale(width, height);
    Canvas p{{}, scale, width / (2 * scale), height / (2 * scale)};
    box(&p, -p.ox, -p.oy, width / scale, height / scale, {6.f/255, 15.f/255, 21.f/255, 1});
    text(&p, 0, -69, "DOCK & STOCK", 36, paper, .5);
    for (int i = 0; i < count; ++i) {
        Color colour = i < int(stage) ? mint : i == int(stage) ? amber : Color{.13,.21,.24,1};
        box(&p, -208 + 60*i, 0, 56, 8, colour);
    }
    text(&p, -208, 34, "LOADING", 14, amber);
    text(&p, 208, 34, labels[int(stage)], 14, dim, 1);
    return std::move(p.v);
}

// Draw the printed faces and live readings into one texture in instrument coordinates.
std::vector<SDL_Vertex> instrumentFaces(const Scene &s) {
    Canvas p{{}, faceScale};
    p.v.reserve(46000);
    if (s.wash.active) {
        cabinetLabels(&p,s);
        return std::move(p.v);
    }
    if (schoolDesktop(s.school)) {
        school::display(&p,s);
        return std::move(p.v);
    }
    if (s.district.active) {
        concourseSigns(&p,s);
        if (s.berthEye.z>72) school::display(&p,s);
        return std::move(p.v);
    }
    if (s.liftCameras) {
        liftCab(&p, s);
        if (s.warehouseView && !s.bayWithCockpit) phoneDock(&p, s.phone, s.phoneDocked);
    }
    const bool floorOnly = s.warehouseView && !s.bayWithCockpit;
    if (s.camera == View::Cab && !floorOnly) flightDeck(&p, s);
    if (s.warehouseView || s.camera == View::Cab) departurePanels(&p,s);
    if (s.body == moon && (!floorOnly || s.ground.place == Place::Foot)) dockSign(&p, s);
    if (s.warehouseView || s.lookingIntoBay) stationery(&p, s);
    if (floorOnly) {
        // The idle training terminal uses the unused overhead panel strip.
        box(&p, 0,720,480,270,black);
        text(&p, 240,767,"VECTOR SCHOOL",31,mint,.5);
        text(&p, 240,824,"F   T   C   B   A",19,paper,.5);
        box(&p, 94,888,292,54,mint);
        text(&p, 240,905,"TOUCH TO START",19,black,.5);
        box(&p, 0,996,600,82,amber);
        text(&p, 300,1020,"OPERATOR TRAINING",32,black,.5);
    }
    return std::move(p.v);
}

std::vector<SDL_Vertex> prepareHud(const Scene &s, Overlay ui, int width, int height) {
    if (ui.hideHud || (schoolDesktop(s.school) && ui.screen == Screen::Play)) return {};
    const float scale = panelScale(width, height);
    const double w = width / scale, h = height / scale;
    Canvas p{{}, scale, w * .5 - 640, h * .5 - 360};
    if (titleScreen(ui.screen)) {
        menus(&p, ui, w, h);
        return std::move(p.v);
    }
    if (liveExercise(s.school) && ui.screen == Screen::Play) {
        p.ox = p.oy = 0;
        school::instruments(&p, s, w, h);
        return std::move(p.v);
    }
    if (s.player.phoneRaise > 0) {
        auto centre = handsetOffset(s.player.phoneRaise, s.player.phoneAside);
        box(&p, -p.ox, -p.oy, w, h, {0, 0, 0, float((.18 - .15 * s.player.phoneAside) * s.player.phoneRaise)});
        p.ox += 470 + centre.x;
        p.oy += 32 + centre.y;
        // Fade the hand, housing and surroundings together behind the lit LCD.
        handsetCase(&p);
        const int tick = s.phone.startup;
        const double reveal = smooth(double(tick-bootTicks)/revealTicks);
        if (reveal < 1) {
            phoneGrip(&p,tick);
            box(&p,-p.ox,-p.oy,w,h,{0,0,0,float(1-reveal)});
        }
        handsetScreen(&p,s.phone);
        if (reveal == 1) phoneGrip(&p,tick);
    }
    const bool hints = ui.screen == Screen::Play && s.phone.startup >= startupTicks;
    if (!s.wash.active && hints) {
        p.ox = 0;
        p.oy = h - 53;
        if (s.phone.held) {
            plate(&p, 16,-6,201,43,6,black);
            plate(&p, 23,0,31,31,4,amber);
            text(&p, 39,8,"T",15,black,.5);
            text(&p, 66,9,s.ground.place == Place::Foot ? "HIDE PHONE" : "DOCK PHONE",14,paper);
        } else {
            plate(&p, 16, 0, 62, 37, 6, glass);
            text(&p, 27, 13, "T", 12, paper);
            plate(&p, 50, 7, 15, 24, 2, paper);
            box(&p, 52, 10, 11, 16, black);
            box(&p, 56, 27, 3, 2, black);
        }
    }
    if (hints) {
        p.ox = s.wash.active ? 16 : s.phone.held ? 223 : 84;
        p.oy = h - 53;
        plate(&p, 0, 0, 98, 37, 6, glass);
        text(&p, 12, 13, "F1", 11, paper);
        text(&p, 43, 13, "HELP", 11, dim);
        if (!s.actionHint.empty()) {
            p.ox += 105;
            plate(&p,0,0,48+12*s.actionHint.size(),37,6,glass);
            plate(&p,6,5,27,27,4,amber);
            text(&p,19,12,"F",13,black,.5);
            text(&p,41,13,s.actionHint,12,paper);
        }
    }
    if (s.visionLoss > 0) tunnelVision(&p, w, h, s.visionLoss);
    if (s.crashFade > 0) {
        p.ox = p.oy = 0;
        box(&p, 0, 0, w, h, {0, 0, 0, float(s.crashFade)});
    }
    if (ui.dev && ui.screen == Screen::Play) developerMenu(&p, s, w);
    p.ox = w * .5 - 640;
    p.oy = h * .5 - 360;
    if (ui.screen == Screen::Help) help(&p, helpPage(s));
    else if (ui.screen == Screen::Pause) menus(&p, ui, w, h);
    return std::move(p.v);
}
