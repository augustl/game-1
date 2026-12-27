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

void radar(Canvas &p, double x, double y, const Instruments &h) {
    p.circle(x, y, 41, hair);
    p.circle(x, y, 22, hair, 1);
    p.line(x - 47, y, x - 36, y, dim);
    p.line(x + 47, y, x + 36, y, dim);
    p.line(x, y - 46, x, y - 38, paper, 2);
    // The scope points directly at the fix. The director shows how to intercept the leg.
    double rightM = h.director ? h.director->fixRight : h.padRight;
    double aheadM = h.director ? h.director->fixAhead : h.padAhead;
    double k = 36 / std::max(48., std::hypot(rightM, aheadM));
    double px = x + rightM * k, py = y - aheadM * k;
    bool pad = !h.director || waypoint(h.director->fix).pad;
    p.circle(px, py, pad ? std::max(4., padRadius * k) : 4., pad ? amber : magenta, 2);
    double dv = 34 / std::max(5., h.speed);
    p.line(x, y, x + h.driftRight * dv, y - h.driftAhead * dv, mint, 2.4);
    p.line(x - 5, y + 4, x, y - 4, paper, 2);
    p.line(x + 5, y + 4, x, y - 4, paper, 2);
}

constexpr Color rubber{.044, .055, .062, 1}, metal{.19, .22, .24, 1}, edge{.36, .4, .41, 1};
constexpr Color lcd{.025, .065, .066, 1}, orange{.97, .46, .12, 1};

void screw(Canvas &p, double x, double y) {
    p.circle(x, y, 3, rubber, 3);
    p.circle(x, y, 2, edge, 2);
    p.line(x - 2, y + 2, x + 2, y - 2, rubber);
}

void bezel(Canvas &p, double x, double y, double w, double h) {
    p.plate(x - 3, y - 2, w + 6, h + 7, 10, black);
    p.plate(x, y, w, h, 8, edge);
    p.plate(x, y + 2, w, h - 2, 8, metal);
    p.plate(x + 6, y + 6, w - 12, h - 11, 4, rubber);
    p.box(x + 11, y + 11, w - 22, h - 22, lcd);
    p.box(x + 12, y + 11, w - 24, 2, hair);
    for (double u : {x + 5, x + w - 5})
        for (double v : {y + 6, y + h - 6})
            screw(p, u, v);
}

void navUnit(Canvas &p, const Scene &s) {
    const auto &a = s.hud;
    p.plate(949, 289, 240, 110, 8, rubber);
    p.box(955, 295, 228, 98, lcd);
    if (s.station.display) {
        const auto &v = s.station;
        bool sliding = attached(v.mode);
        double speed = v.relative.velocity.z;
        p.text(967, 305, fmt("L%02.0f", v.number), 16, paper);
        p.text(1172, 305, v.status, 16, v.mode == Capture::Free ? amber : mint, 1);
        p.text(967, 337, sliding ? "SEAL" : "GAP", 13, dim);
        p.text(1172, 334, fmt("%.2f M", sliding ? length(v.relative.point) : v.gap), 16, paper, 1);
        p.text(967, 368, "CLOSE", 13, dim);
        p.text(1172, 365, fmt("%+.2f M/S", std::abs(speed)<.005 ? 0 : speed), 15,
               speed > captureSpeed ? alarm : mint, 1);
        return;
    }
    if (s.system.showRanges) {
        p.text(965, 305, "KM", 11, dim);
        p.text(1091, 305, "ALT", 11, dim, 1);
        p.text(1174, 305, "M/S IN", 11, dim, 1);
        auto range = [&](int y, const char *name, BodyReading body) {
            p.text(965, y, name, 12, paper);
            auto km = fmt("%.0f",body.altitude*.001);
            p.text(1091, y, km, std::min(13.,67./km.size()), mint, 1);
            auto speed = fmt("%+.0f",body.closing);
            p.text(1174, y, speed, std::min(13.,76./speed.size()), mint, 1);
        };
        range(334, "HOME", s.system.planet);
        range(364, "MOON", s.system.lunar);
        return;
    }
    if (a.taxiDisplay) {
        p.text(966, 305, s.steering == Steering::Taxi ? "TAXI" : "IDLE", 14, paper);
        p.text(1173, 305, s.ground.parking ? "PARK SET" : "PARK FREE", 12, amber, 1);
        p.text(966, 334, fmt("%.1f", 3.6 * std::abs(s.ground.gear.speed)), 21, mint);
        p.text(1066, 341, "KM/H", 12, dim);
        p.text(1173, 339, s.ground.gear.speed < 0 ? "REV" : s.ground.gear.speed > 0 ? "FWD" : "---", 12, paper, 1);
        if (s.school.live() && s.school.lesson==Lesson::Taxi) {
            p.text(966,370,s.school.reached ? "BAY 2" : "GATE",12,dim);
            p.text(1173,369,fmt("%+.1f M",s.school.gap),13,paper,1);
            return;
        }
        p.text(966,370,depots[s.depot].padLabel,12,dim);
        p.text(1173,369,fmt("%+.1f M",a.gearPoint.z),13,paper,1);
    } else {
        radar(p, 1007, 344, a);
        const auto &d = a.director;
        Fix id = d ? d->fix : a.targetPad;
        auto fix = waypoint(id);
        double range = d ? d->range : a.padDistance;
        double bearing = d ? std::atan2(d->fixRight, d->fixAhead) : std::atan2(a.padRight, a.padAhead);
        p.text(1115, 307, fix.pad ? "PAD " + std::string(fix.code) : std::string(fix.name), 13, paper, .5);
        p.text(1115, 337, metres(range), 13, fix.pad ? amber : magenta, .5);
        p.text(1115, 366, range <= padRadius ? "ON SITE" : fmt("%+.0f DEG", bearing / rad), 11, mint, .5);
    }
}

void handset(Canvas &p, const Phone &phone);

void phoneDock(Canvas &p, const Phone &phone, bool docked) {
    if (docked) {
        // The very same handset face occupies a smaller area on the instrument sheet.
        float scale = p.scale;
        p.scale *= .435f;
        p.ox = 958 / .435;
        p.oy = 419 / .435;
        handset(p, phone);
        p.scale = scale;
        p.ox = p.oy = 0;
        return;
    }
    // The spring arms and magnetic contact stay behind when the phone comes out.
    p.plate(950, 474, 164, 246, 12, rubber);
    p.plate(967, 490, 130, 203, 12, metal);
    p.circle(1032, 570, 45, rubber, 10);
    p.circle(1032, 570, 38, edge, 2);
    for (int i = 0; i < 5; i++)
        p.box(1013 + 8 * i, 569, 5, 7, amber);
    p.text(1032, 634, "MAG DOCK", 11, paper, .5);
    p.text(1032, 657, "12 V OUT", 9, dim, .5);
}

// A fixed scale on the lane lets the pilot see the whole turn. At the
// buffers the reference moves to the sill, where the contact shoes are.
void surfaceScope(Canvas &p, const Scene &s) {
    const auto &h = s.hud;
    const auto &a = s.dock.approach;
    bool landing = h.surface == SurfacePage::Landing;
    bool close = h.surface == SurfacePage::Coupling;
    p.text(537,512,landing ? "LAND" : close ? "DOCK" : "TAXI",14,mint);
    auto rounded = [](double n, double step) { return std::abs(n) < .5*step ? 0. : n; };
    double yaw = rounded(a.yaw/rad,.1);
    if (landing) p.text(627,513,fmt("Y%+.1f",yaw),10,dim,.5);
    p.text(742,512,depots[s.depot].padLabel,13,paper,1);
    p.line(536,532,744,532,hair);
    p.line(655,537,655,652,hair);
    auto row = [&](int i, const char *label, std::string value, Color colour) {
        p.text(743,538+40*i,label,10,dim,1);
        p.text(743,553+40*i,value,std::min(14.,80./value.size()),colour,1);
    };
    auto ship = [&](double x, double y, double yaw, double size) {
        double dx = std::sin(yaw)*size, dy = -std::cos(yaw)*size;
        for (int k : {-1,1}) {
            double u = x-dx*.65+k*dy*.59, v = y-dy*.65-k*dx*.59;
            p.line(x+dx,y+dy,u,v,paper,2);
            p.line(x,y,u,v,paper,2);
        }
    };
    if (landing) {
        // Nose up. Keep the entire pad in view, and cap the two-second
        // velocity predictor at the edge of the glass.
        double k = 53 / std::max(48., h.padDistance + padRadius);
        double x = 595+h.padRight*k, y = 595-h.padAhead*k;
        p.line(540,595,650,595,hair);
        p.line(595,540,595,650,hair);
        p.circle(x,y,padRadius*k,h.onPad ? mint : amber,2);
        p.circle(x,y,2.5,mint,2);
        // The paired bars point from the pad towards the loading lane.
        double r = padRadius*k;
        for (int sign : {-1,1}) {
            auto mark = [&](double f) {
                double u = sign*.23*r, v = f*r;
                return Vec{x+u*std::cos(a.yaw)+v*std::sin(a.yaw),
                           y-u*std::sin(a.yaw)+v*std::cos(a.yaw),0};
            };
            Vec near = mark(.46), far = mark(.96);
            p.line(near.x,near.y,far.x,far.y,mint,2);
        }
        double t = std::min(2*k, 51/std::max(.01,h.speed));
        double u = 595+h.driftRight*t, v = 595-h.driftAhead*t;
        p.line(595,595,u,v,magenta,2);
        p.circle(u,v,3,magenta,2);
        ship(595,595,0,9);
        row(0,"AGL M",fmt("%.1f",h.clearance),paper);
        row(1,"V/S M/S",fmt("%+.1f",h.climb),h.climb < -safeSink ? amber : mint);
        row(2,"DRIFT M/S",fmt("%.1f",h.speed),h.speed > safeDrift ? amber : mint);
        Color tilt = h.bankTilt > safeTilt/rad ? amber : paper;
        p.text(537,663,fmt("P %+.1f",rounded(h.pitch,.1)),12,tilt);
        p.text(743,663,fmt("B %+.1f",rounded(h.bank/rad,.1)),12,tilt,1);
        return;
    }
    if (!close) {
        // Pad above, depot below. The triangle points out of the windscreen.
        double k = 109 / (dockStop+padRadius);
        double x = 595, y = 541+padRadius*k;
        p.circle(x,y,padRadius*k,s.atPad ? mint : dim,2);
        for (int side : {-1,1}) {
            double edge = x+side*taxiHalfWidth*k;
            p.line(edge,y+23*k,edge,y+dockStop*k,dim,2);
        }
        p.line(x,y,x,y+dockStop*k,hair);
        p.line(x-7,y+dockStop*k,x+7,y+dockStop*k,amber,3);
        ship(x+std::clamp(h.gearPoint.x*k,-47.,47.),std::clamp(y+h.gearPoint.z*k,544.,645.),a.yaw,8);
    } else {
        // Expand lateral and longitudinal scales independently. The box
        // marks the actual contact tolerances, even when the ship is skew.
        double sx = 50 / std::max(2*lateralTolerance,std::abs(a.offset));
        double sy = 49 / std::max(2*contactTravel,std::abs(a.gap));
        double x = 595+a.offset*sx, y = 595-a.gap*sy;
        p.line(541,595,649,595,hair);
        p.line(595,541,595,649,hair);
        for (int side : {-1,1}) {
            double u = lateralTolerance*sx, v = contactTravel*sy;
            p.line(595-u,595+side*v,595+u,595+side*v,mint,2);
            p.line(595+side*u,595-v,595+side*u,595+v,mint,2);
        }
        p.circle(x,y,4,a.contact ? mint : amber,2);
        ship(x,y,a.yaw,9);
    }
    row(0,"GAP M",fmt(close ? "%.2f" : "%.1f",rounded(a.gap,close ? .01 : .1)),std::abs(a.gap)<=contactTravel ? mint : paper);
    row(1,close ? "SILL CM" : "SILL M",fmt(close ? "%+.0f" : "%+.1f",close ? rounded(100*a.offset,1) : rounded(a.offset,.1)),
        std::abs(a.offset)<=lateralTolerance ? mint : amber);
    row(2,"YAW DEG",fmt("%+.1f",yaw),std::abs(a.yaw)<=angleTolerance ? mint : amber);
    if (a.contact) {
        p.plate(533,656,103,26,4,mint);
        p.text(584.5,663,s.dock.banner,12,black,.5);
    } else p.text(537,663,close ? "NO LINK" : "SILL",12,dim);
    p.text(743,663,fmt("%+.2f M/S",rounded(s.ground.gear.speed,.01)),11,paper,1);
}

void attitude(Canvas &p, const Scene &s) {
    auto &a = s.hud;
    bezel(p, 518, 492, 244, 204);
    if (s.station.display) {
        p.text(537, 512, "AFT CAM", 12, paper);
        p.text(742, 512, s.station.status, 12, mint, 1);
        const double speed = s.station.relative.velocity.z;
        p.text(640, 661, fmt("CLOSE %+.2f M/S", std::abs(speed)<.005 ? 0 : speed),
               13, speed > captureSpeed ? alarm : mint, .5);
        return;
    }
    if (s.school.live() && s.school.lesson==Lesson::Taxi) return school::yard(p,s.school);
    if (a.surface != SurfacePage::Navigation) return surfaceScope(p,s);
    p.text(635, 515, fmt("HDG %03.0f", std::fmod(std::round(a.heading) + 360, 360)), 10, paper, .5);
    const Director *fd = !a.taxiDisplay && a.director ? &*a.director : nullptr;
    p.text(536, 515, s.computer.inertial ? "INERT" : s.body == practice ? "PLANET" : "MOON", 9, dim);
    if (fd) {
        auto &d = *fd;
        auto fix = waypoint(d.fix);
        p.text(743, 515, fix.name, 9, magenta, 1);
        p.text(555, 555, "GND", 10, dim, .5);
        p.text(555, 575, fmt("%.0f", a.speed), 13, paper, .5);
        p.text(555, 597, fmt("%.0f", d.targetSpeed), 13, magenta, .5);
        p.text(725, 555, "ALT", 10, dim, .5);
        p.text(725, 575, fmt("%.0f", a.clearance), a.clearance >= 1000 ? 9 : 13, paper, .5);
        p.text(725, 597, fmt("%.0f", d.targetHeight), 13, magenta, .5);
        p.text(555, 631, d.brake ? "BRAKE" : d.landing ? "LAND" : "FD", 9, d.brake ? amber : mint, .5);
        p.text(725, 631, fix.code, 10, dim, .5);
        p.text(640, 670, metres(d.range), 8, magenta, .5);
    }
    if (s.system.showRanges && !fd) {
        p.text(555, 551, "HOME", 9, dim, .5);
        p.text(725, 551, "MOON", 9, dim, .5);
        for (int i=0;i<2;++i) {
            auto pass = i ? s.system.lunar : s.system.planet;
            double x = i ? 725 : 555;
            p.text(x, 572, "PE KM", 9, paper, .5);
            auto km = fmt("%.1f",pass.periapsis*.001);
            p.text(x, 596, km, std::min(10.,48./km.size()), pass.periapsis<0 ? amber : mint, .5);
        }
    }
    // Clip pitch lines to the round artificial horizon.
    double cx = 640, cy = 600;
    double nx = -std::sin(a.bank), ny = std::cos(a.bank);
    for (int i = -55; i <= 55; i++) {
        double d = std::sqrt(55. * 55 - i * i);
        Color c = i < 2 * a.pitch ? Color{.085, .225, .29, 1} : Color{.28, .18, .11, 1};
        p.line(cx + nx * i - ny * d, cy + ny * i + nx * d, cx + nx * i + ny * d, cy + ny * i - nx * d,
               c, 1.6);
    }
    for (int n = -90; n <= 90; n += 10) {
        double v = (a.pitch - n) * 2;
        if (std::abs(v) > 50) continue;
        double d = n == 0 ? std::sqrt(55. * 55 - v * v) : 14;
        p.line(cx + nx * v - ny * d, cy + ny * v + nx * d, cx + nx * v + ny * d, cy + ny * v - nx * d,
               paper, n ? 1 : 2);
    }
    p.circle(cx, cy, 56, hair, 2);
    for (int k : {-1, 1}) {
        p.line(cx + k * 32, cy, cx + k * 8, cy, amber, 3);
        p.line(cx + k * 8, cy, cx, cy + 6, amber, 3);
    }
    if (fd) {
        double x = cx + 32 * std::clamp(fd->lateralCue, -1., 1.);
        double y = cy - 32 * std::clamp(fd->verticalCue, -1., 1.);
        p.line(x, cy - 35, x, cy + 35, magenta, 2.6);
        p.line(cx - 35, y, cx + 35, y, magenta, 2.6);
    }
    p.text(535, 670, fmt("P %+.1f", a.pitch), 9, mint);
    p.text(745, 670, fmt("T %.1f", a.bankTilt), 9, a.bankTilt > 12 ? amber : mint, 1);
}

void liftPlacard(Canvas &p, const Scene &s) {
    // Printed on the instrument hood. Only the gauge below responds to a change of load.
    constexpr Color enamel{.81, .8, .69, 1}, ink{.09, .105, .11, 1}, ochre{.97, .67, .17, 1};
    p.plate(111, 376, 239, 124, 12, rubber);
    p.plate(115, 380, 231, 116, 9, edge);
    p.plate(117, 382, 227, 112, 7, metal);
    p.plate(126, 388, 209, 100, 4, enamel);
    p.box(126, 388, 209, 24, ochre);
    p.text(137, 395, s.ship.type.model, 11, ink);
    p.text(323, 395, "LEVEL LIFT", 11, ink, 1);
    p.box(126, 412, 209, 2, ink);
    p.text(137, 421, "LUNAR", 11, ink);
    p.text(323, 420, fmt("%.0f %%", 100 * s.hud.lunarLift), 13, ink, 1);
    p.box(136, 439, 189, 1, edge);
    p.text(137, 447, "TERRESTRIAL", 11, ink);
    p.text(323, 446, fmt("%.0f %%", 100 * s.hud.terrestrialLift), 13, ink, 1);
    p.box(126, 465, 209, 23, ink);
    p.text(230, 472, fmt("AT %.0f T GROSS", s.ship.type.referenceKg / 1000), 10, enamel, .5);
    for (double x : {121, 340})
        for (double y : {402, 475})
            screw(p, x, y);
}

// Independent pressure switches and temperature senders in each oil circuit.
void oilMonitor(Canvas &p, const Scene &s) {
    p.plate(108,292,268,79,5,rubber);
    p.text(118,300,"OIL",10,paper);
    p.text(185,300,"BAR",10,dim,1);
    p.text(228,300,"C",10,dim,1);
    p.text(297,300,"ENGINE",10,paper,.5);
    for (int i=0; i<2; ++i) {
        const auto &v = s.oil[i];
        double y = 320 + 24*i;
        p.text(115,y,i ? "LIFT" : "MAIN",9,paper);
        p.text(186,y,fmt("%.1f",v.bar),10,v.lowPressure ? alarm : mint,1);
        p.text(228,y,fmt("%.0f",s.maintenance.loops[i].temperature),10,v.hot ? alarm : mint,1);
        auto lamp = [&](int x, int w, std::string_view label, bool on, Color ink) {
            p.plate(x,y-4,w,19,3,on ? ink : metal);
            p.text(x+w*.5,y+1,label,9,on ? black : dim,.5);
        };
        lamp(235,43,v.seized ? "FAIL" : "OIL P",v.lowPressure || v.seized,alarm);
        lamp(281,41,v.hot ? "HOT" : "FILT",v.hot || v.restriction,v.hot ? alarm : amber);
        lamp(325,43,"DOOR",v.open,amber);
    }
}

// The lock uses its own sheet for lettering behind the physical parts.
void cabinetLabels(Canvas &p, const Scene &s) {
    const auto &m = s.maintenance;
    constexpr Color enamel{.79,.81,.75,1};
    for (int i=0; i<2; ++i) {
        auto &o = m.loops[i];
        p.ox = 920*i;
        p.box(0,0,900,500,metal);
        p.box(18,18,864,66,black);
        p.text(40,38,i ? "02 LIFT" : "01 MAIN",27,paper);
        p.text(574,39,fmt("RUN %.2f H",o.hours),24,amber,1);
        p.text(864,38,o.testTicks ? fmt("%.1f BAR",s.oil[i].bar) : "TEST OFF",29,
               o.testTicks ? (s.oil[i].lowPressure ? alarm : mint) : dim,1);
        p.box(18,95,864,316,rubber);
        p.text(136,112,"OIL",25,paper,.5);
        p.text(405,112,"FILTER",25,paper,.5);
        p.text(658,112,"PUMP",25,paper,.5);
        p.text(823,112,"TEST",22,paper,.5);
        p.text(823,370,"5 S",20,paper,.5);
        p.text(136,365,"250 ML",21,amber,.5);
        auto tag = [&](int x, const std::optional<Part> &part) {
            p.text(x,381,part ? fmt("%.2f H",part->hours) : "EMPTY",21,
                   !part ? alarm : part->hours >= inspectionHours ? amber : paper,.5);
        };
        tag(405,o.filter);
        tag(658,o.pump);
        p.text(42,435,fmt("%.2f L  /  2 L",o.litres),22,paper);
        p.text(863,435,"CHECK  10 H",22,paper,1);
        p.box(0,510,900,500,enamel);
        p.box(34,552,832,80,black);
        p.text(450,571,i ? "02   LIFT DRIVE" : "01   MAIN DRIVE",40,paper,.5);
        p.text(450,684,"OIL SERVICE",48,black,.5);
        p.box(73,801,754,78,amber);
        p.text(450,823,"ISOLATE BEFORE OPENING",32,black,.5);
        p.text(450,926,"LATCH",24,black,.5);
    }
    p.ox = 0;
    p.box(0,1015,1000,64,black);
    for (int j=0; j<4; ++j) {
        const auto &part = m.rack[j];
        double x = 140 + j*240;
        p.text(x,1021,j%2 ? "PUMP" : "FILTER",18,paper,.5);
        p.text(x,1051,part ? fmt("%.2f H",part->hours) : "EMPTY",17,amber,.5);
    }
}

void engineMonitor(Canvas &p, const Scene &s) {
    const auto &h = s.hud;
    const auto &e = h.engines;
    bezel(p, 158, 503, 146, 194);
    auto throttleRow = [&](int y, std::string_view label, double level, Color ink) {
        p.text(175, y, label, 9, ink);
        for (int i = 0; i < 10; ++i) {
            double x = 204 + 4.6 * i;
            p.box(x, y + 1, 3.5, 7, metal);
            p.box(x, y + 1, 3.5 * std::clamp(level * 10 - i, 0., 1.), 7, ink);
        }
        if (h.localLift <= 1) p.box(203 + 46 * h.localLift, y - 1, 2, 11, paper);
        p.text(287, y, level > 0 && level < .005 ? "<1%" : fmt("%.0f%%", 100 * level), 9, ink, 1);
    };
    if (h.fuelFraction == 0 || e.zeroThrottle) {
        bool empty = h.fuelFraction == 0;
        p.box(174, 518, 114, 15, empty ? alarm : amber);
        p.text(231, 521, empty ? "FUEL EMPTY" : "THROTTLE 0", 9, black, .5);
    } else {
        throttleRow(521, "SET", s.throttle, amber);
    }
    throttleRow(537, "ACT", s.actualThrottle, mint);
    p.text(175, 554, "HOVER", 9, dim);
    p.text(287, 554, fmt("%.1f%%", 100 * h.localLift), 9, h.localLift > 1 ? alarm : mint, 1);
    p.box(174, 569, 114, 19, e.caution ? amber : metal);
    p.text(231, 574, e.mode, 9, e.caution ? black : paper, .5);

    auto bar = [&](int y, std::string_view label, double level) {
        Color ink = level > 0 ? amber : dim;
        p.text(175, y, label, 9, ink);
        for (int i = 0; i < 7; ++i) {
            p.box(221 + i * 4, y + 1, 3, 7, metal);
            if (level * 7 > i) p.box(221 + i * 4, y + 1, 3, 7, amber);
        }
        p.text(287, y, level > 0 && level < .005 ? "<1%" : fmt("%.0f%%", 100 * level), 8.5, ink, 1);
    };
    bar(595, e.output.main < 0 ? "REV" : "MAIN", std::abs(e.output.main));
    bar(612, "LIFT", e.output.lift);
    bar(629, e.jetLabel, e.jetLevel);
    p.line(175, 645, 287, 645, hair);
    p.text(175, 657, fmt("%.2fG", s.load), 9, paper);
    p.text(225, 658, s.fine ? "FINE" : s.mode == Mouse::Stick ? "STICK" : "PULSE", 8,
           s.fine ? amber : dim);
    p.circle(278, 662, 10, hair);
    p.line(267, 662, 289, 662, hair);
    p.line(278, 651, 278, 673, hair);
    p.box(276 + s.stickX * 8, 660 + s.stickY * 8, 4, 4, mint);
}

void arrow(Canvas &p, double x, double y, double dx, double dy, double size) {
    if (dx == 0 && dy == 0) return;
    const double u = x + dx * size, v = y + dy * size;
    p.line(x, y, u, v, mint, 2.4);
    for (double k : {-4., 4.})
        p.line(u, v, u - 6 * dx + k * dy, v - 6 * dy - k * dx, mint, 2.4);
}

void alignment(Canvas &p, const Relative &r) {
    bezel(p, 315, 498, 191, 199);
    p.text(409, 519, "PORT    M   M/S", 10, dim, .5);
    const Color offset = std::hypot(r.point.x, r.point.y) > captureRadius ? amber : mint;
    const Color drift = std::hypot(r.velocity.x, r.velocity.y) > crossSpeed ? amber : paper;
    auto field = [&](double x, double y, double n, Color color) {
        auto text = fmt("%+.2f", std::abs(n)<.005 ? 0 : n);
        p.text(x, y, text, std::min(11., 67./text.size()), color, 1);
    };
    p.text(332, 543, "X", 11, dim);
    p.text(332, 565, "Y", 11, dim);
    field(411, 543, r.point.x, offset);
    field(411, 565, r.point.y, offset);
    field(489, 543, r.velocity.x, drift);
    field(489, 565, r.velocity.y, drift);
    p.line(332, 586, 489, 586, hair);
    const Color angle = length(r.angle)>captureAngle ? amber : mint;
    int y = 598;
    for (auto [axis, value] : std::array<std::pair<const char *, double>, 3>{
             {{"PITCH",r.angle.x}, {"ROLL",-r.angle.z}, {"YAW",-r.angle.y}}}) {
        p.text(332, y, axis, 10, dim);
        field(489, y, value/rad, angle);
        y += 22;
    }
    p.text(410, 665, "ERROR DEG", 9, dim, .5);
}

void motionMonitor(Canvas &p, const Instruments &h) {
    const auto &out = h.engines.output;
    bezel(p, 315, 498, 191, 199);
    auto number = [&](int x, int y, double value, Color ink) {
        double n = std::abs(value);
        auto text = fmt(n < 999.95 ? "%.1f" : "%.0f", n);
        p.text(x, y, text, std::min(14., 56. / text.size()), ink, 1);
    };
    p.text(332, 521, "GND", 9, dim);
    number(422, 518, h.speed, mint);
    p.line(332, 538, 423, 538, hair);
    p.line(429, 518, 429, 615, hair);
    p.line(332, 622, 489, 622, hair);
    p.text(436, 520, h.driftAhead < -.05 ? "AFT" : "FWD", 9, dim);
    number(489, 536, h.driftAhead, mint);
    p.text(436, 563, h.driftRight < -.05 ? "LEFT" : "RIGHT", 9, dim);
    number(489, 579, h.driftRight, mint);
    p.text(489, 603, "M/S", 9, dim, 1);

    // Nose up. Amber marks the firing ports. The arrow follows surface motion.
    const double x = 377, y = 579;
    for (int i = 0; i < 36; ++i) {
        double angle = i * 10 * rad;
        double a = std::cos(angle), b = std::sin(angle);
        double r = i % 9 ? 35 : 31;
        p.line(x + r * a, y + r * b, x + 37 * a, y + 37 * b, hair, 1);
    }
    p.plate(x - 9, y - 19, 18, 34, 6, dim);
    p.plate(x - 6, y - 13, 12, 23, 3, metal);
    p.box(x - 5, y - 12, 10, 5, lcd);
    for (int k : {-1, 1}) {
        double pod = x + k * 16;
        p.box(pod - 9, y - 3, 18, 10, dim);
        p.plate(pod - 5, y - 10, 10, 25, 3, dim);
        p.box(pod - 3, y - 5, 6, 15, metal);
        p.box(pod - 4, y + 15, 8, 4, out.main > 0 ? amber : metal);
        if (out.main < 0) p.box(pod - 4, y - 13, 8, 4, amber);
        if (out.jets.x * k < 0) p.box(pod + k * 9 - 1.5, y - 3, 3, 9, amber);
        if (out.jets.z != 0) p.box(x + k * 6 - 2, y + (out.jets.z > 0 ? -20 : 15), 4, 4, amber);
    }
    arrow(p, x, y, h.motion.x, h.motion.z, 33);
    p.box(x - 2, y - 2, 4, 4, mint);
    if (const auto &d = h.director; d && !h.taxiDisplay && !d->landing) {
        double u = x + 34 * std::sin(d->bearing * rad), v = y - 34 * std::cos(d->bearing * rad);
        p.circle(u, v, 4, magenta, 2.5);
    }

    // Side view. Vertical speed and gear clearance use the local surface as reference.
    bool high = h.clearance >= 100000;
    p.text(332, 633, high ? "ALT KM" : "ALT M", 9, dim);
    number(385, 652, high ? h.clearance*.001 : h.clearance, mint);
    p.plate(393, 643, 34, 10, 3, dim);
    p.plate(411, 639, 12, 7, 3, dim);
    p.box(395, 645, 17, 6, metal);
    p.box(415, 642, 7, 3, lcd);
    for (double foot : {398., 417.}) {
        p.box(foot, 653, 3, 4, dim);
        p.box(foot - 2, 656, 7, 2, dim);
        if (out.lift > 0) p.box(foot - 2, 659, 7, 3, amber);
    }
    if (out.jets.y < 0) p.box(397, 639, 8, 3, amber);
    arrow(p, 409, 649 - 8 * h.motion.y, 0, -h.motion.y, 14);
    p.text(436, 633, h.motion.y == 0 ? "LEVEL" : h.motion.y > 0 ? "UP" : "DOWN", 9, dim);
    number(489, 649, h.climb, h.climb < -safeSink ? amber : mint);
    p.text(489, 671, "M/S", 9, dim, 1);
}

void fuelGauge(Canvas &p, double fraction) {
    bezel(p, 774, 427, 155, 68);
    const Color ink = fraction <= .05 ? alarm : fraction < .2 ? amber : mint;
    p.text(792, 446, "FUEL", 10, paper);
    p.text(911, 444, fraction > 0 && fraction < .001 ? "<0.1%" : fmt("%.1f%%", 100 * fraction),
           12, ink, 1);
    for (int i = 0; i < 20; ++i) {
        p.box(792 + 6 * i, 464, 5, 11, metal);
        p.box(792 + 6 * i, 464, 5, 11 * std::clamp(20 * fraction - i, 0., 1.), ink);
    }
}

void dial(Canvas &p, int y, double level) {
    p.plate(3, y - 20, 84, 40, 4, metal);
    p.circle(66, y, 15, edge, 7);
    p.circle(66, y, 9, rubber, 12);
    double angle = (level - .5) * 270 * rad;
    p.line(66, y, 66 + 14 * std::sin(angle), y - 14 * std::cos(angle), amber, 3);
}

void tintReadout(Canvas &p, int value) {
    // Seven segments per digit, clockwise from the top with the middle last.
    constexpr int pattern[] = {63, 6, 91, 79, 102, 109, 125, 7, 127, 111};
    p.plate(5, 355, 34, 24, 2, rubber);
    p.box(7, 357, 30, 20, {.09, .038, .01, 1});
    for (int i = 0; i < 3; ++i) {
        int x = 29 - i * 10;
        int mask = value || i == 0 ? pattern[value % 10] : 0;
        value /= 10;
        auto segment = [&](int bit, int u, int v, int w, int h) {
            p.box(x + u, 359 + v, w, h, mask & (1 << bit) ? amber : Color{.19, .078, .021, 1});
        };
        segment(0, 1, 0, 6, 2);
        segment(1, 6, 2, 2, 5);
        segment(2, 6, 9, 2, 5);
        segment(3, 1, 14, 6, 2);
        segment(4, 0, 9, 2, 5);
        segment(5, 0, 2, 2, 5);
        segment(6, 1, 7, 6, 2);
    }
    p.text(40, 363, "%", 8, paper);
}

constexpr const char *stickModes[] = {"TAXI", "RCS", "GIMBAL"};

void cabinFittings(Canvas &p, const Scene &s) {
    // Physical switches on the left edge of the instrument bank.
    auto button = [&](int index, std::string_view label, Color lamp) {
        int y = 150 + 48 * index;
        p.plate(3, y, 84, 40, 4, edge);
        p.plate(5, y + 2, 80, 37, 3, metal);
        p.text(45, y + 8, label, 11, paper, .5);
        p.box(25, y + 27, 40, 5, lamp);
    };
    // The wheel grip protrudes from the left slot in the fascia.
    p.plate(3,150,84,88,5,metal);
    p.plate(28,156,16,76,4,black);
    p.text(66,158,"UP",10,paper,.5);
    p.text(66,219,"DN",10,paper,.5);
    p.box(52,176,27,32,rubber);
    if (s.bus) {
        Color lamp = s.gear == Gear::Down ? mint : s.gear == Gear::Up ? dim : amber;
        p.box(56,181,19,6,lamp);
        p.box(56,196,19,6,lamp);
    }
    button(2, "WIPE 1X", s.bus && s.blade > 0 ? mint : rubber);
    constexpr std::string_view modes[] = {"OFF", "AUTO", "MED", "FAST"};
    dial(p, 314, int(s.wiper) / 3.);
    for (int i = 0; i < 4; ++i) {
        double a = (i - 1.5) * 90 * rad;
        p.box(65 + std::sin(a) * 17, 313 - std::cos(a) * 17, 3, 3, paper);
    }
    p.box(6, 302, 40, 24, rubber);
    p.text(26, 309, modes[int(s.wiper)], 10, mint, .5);
    dial(p, 362, s.tint);
    p.text(8, 345, "TINT", 8, paper);
    tintReadout(p, int(std::round(100 * s.tint)));
    p.plate(3,390,84,40,4,rubber);
    p.text(45,396,"GEAR",10,paper,.5);
    if (s.bus) p.text(45,413,s.gear == Gear::Down ? "DOWN" : s.gear == Gear::Up ? "UP" : "TRANSIT",
                      9,s.gear == Gear::Down ? mint : amber,.5);
    p.plate(780, 356, 157, 58, 6, rubber);
    p.box(786, 362, 145, 46, lcd);
    if (s.bus) {
        p.text(793, 368, s.onBattery ? "BATT" : "CELL", 10, s.onBattery ? amber : dim);
        p.text(793, 387, "28 V", 10, paper);
        p.text(925, 375, fmt("%.1f A", s.busAmps), 13, mint, 1);
    } else {
        p.box(7,357,30,20,rubber);
        p.box(6,302,40,24,rubber);
    }
    p.plate(632, 356, 132, 58, 6, edge);
    p.plate(636, 360, 124, 50, 4, metal);
    p.text(698, 374, s.gloveboxOpen ? "CLOSE" : "OPEN", 18, paper, .5);
    p.box(673, 398, 50, 4, !s.bus ? rubber : s.gloveboxOpen ? mint : amber);

    // The moving switch handle points at one of three engraved legends.
    p.ox = selector.x;
    p.oy = selector.y;
    p.box(0, 0, selector.w, selector.h, metal);
    for (double y : {6., 132.})
        for (double x : {6., 168.}) screw(p, x, y);
    p.plate(7, 7, 36, 124, 5, rubber);
    p.box(18, 12, 14, 114, black);
    for (int i = 0; i < 3; ++i) {
        int y = 23 + i * 46;
        p.box(44, y - 2, 12, 4, paper);
        p.text(64, y - 9, stickModes[i], 17, paper);
    }

    // Short stencils on the throttle paddles, thumb rocker and trigger.
    const char *keys[] = {"REV", "MAIN", "UP", "FINE", "L", "AFT", "DN", "R"};
    for (int i=0; i<8; ++i) {
        p.ox = 1866 + 56*(i%2);
        p.oy = 860 + 31*(i/2);
        Color cap = i==0 ? Color{.67,.10,.035,1} : i==1 ? amber : i==3 ? Color{.08,.28,.34,1} : metal;
        Color label = s.pressedKeys[i] || i==1 ? black : paper;
        p.box(0,0,54,30,s.pressedKeys[i] ? amber : cap);
        p.text(27,4,keys[i],i==1 || i==3 ? 11 : 14,label,.5);
        for (int y : {22,26}) p.box(7,y,40,2,label);
    }
    p.ox = 1866;
    p.oy = 984;
    p.box(0,0,46,94,rubber);
    // Five engraved marks span the 150 mm stroke on the 208 mm rail.
    for (int i = -2; i <= 2; ++i) {
        double y = 47 + i * (94 * throttleTravel / .208) / 4;
        p.box(12, y - .8, i == 0 ? 30 : 21, 1.6, paper);
    }

    // Cabin light switch, access indicators and single-zone thermostat.
    p.ox = strip.x;
    p.oy = strip.y;
    p.plate(0, 0, strip.w, strip.h, 7, rubber);
    p.plate(2, 2, strip.w - 4, strip.h - 4, 5, metal);
    auto r = rocker(0);
    p.plate(r.x,r.y,r.w,r.h,3,black);
    p.box(r.x+2,r.y+(s.cabinLight ? 5 : 2),36,43,metal);
    p.text(r.x+20,17,"CAB",9,paper,.5);
    p.box(r.x+8,34,24,6,s.cabinLight ? mint : rubber);
    const auto &g = s.ground;
    auto position = [](Actuator a) {
        return a.travel == doorTime ? "OPEN" : a.travel ? "MOVE" : "SHUT";
    };
    const char *labels[] = {"LOCKS","HATCH","STAIR"};
    const char *states[] = {g.secured ? "LOCK" : "FREE",position(g.shutter),position(g.airstair)};
    for (int i=0; i<3; ++i) {
        double x = 76 + i*58;
        p.text(x,13,labels[i],9,paper,.5);
        p.plate(x-27,29,54,25,3,rubber);
        if (s.bus) p.text(x,36,states[i],10,mint,.5);
    }
    for (auto key : {cooler, warmer}) {
        p.plate(key.x, key.y, key.w, key.h, 4, rubber);
        bool heat = key.x == warmer.x;
        p.text(key.x + 16, 25, heat ? "+" : "-", 16, heat ? amber : mint, .5);
    }
    p.box(264, 6, 107, 54, lcd);
    p.text(270, 12, "SET", 10, dim);
    p.text(270, 30, fmt("%.0f", s.setC), 18, mint);
    p.text(305, 14, "IN", 9, dim);
    p.text(365, 13, fmt("%.1f", s.insideC), 10, paper, 1);
    p.text(305, 36, "OUT", 9, dim);
    p.text(365, 36, fmt("%.0f", s.outsideC), 10, paper, 1);
    if (!s.bus) p.box(264,6,107,54,rubber);
    p.ox = p.oy = 0;

    // Freight slip on the floor.
    p.box(14, 40, 64, 90, paper);
    p.box(18, 45, 56, 12, metal);
    p.text(46, 48, "FREIGHT", 6, paper, .5);
    for (int i = 0; i < 6; ++i) {
        p.box(19, 62 + 6 * i, 33 - i % 3 * 4, 2, edge);
        p.box(61, 62 + 6 * i, 11, 2, metal);
    }
    for (int i = 0; i < 17; ++i) p.box(19 + i * 3, 109, 1 + i % 2, 12, rubber);

    // Service books and first aid pouch behind the sliding shutter.
    p.box(1124, 402, 150, 136, black);
    for (int i = 0; i < 3; ++i) {
        int x = 1131 + 19 * i, y = 414 + 9 * i;
        p.box(x, y, 17, 530 - y, i == 1 ? amber : edge);
        p.box(x + 3, y + 6, 11, 20, paper);
        p.box(x + 3, y + 9, 11, 3, rubber);
        p.box(x, 508, 17, 6, rubber);
    }
    p.plate(1191, 442, 76, 88, 8, {.57, .11, .05, 1});
    p.box(1195, 451, 68, 4, rubber);
    p.box(1212, 481, 34, 10, paper);
    p.box(1224, 469, 10, 34, paper);
    p.box(1124, 515, 150, 23, metal);

    // Draw only the portion of the shutter still above the sill.
    double height = 136 * (1 - s.cover);
    p.box(1124, 402, 150, height, metal);
    for (int i = 0; i < 10; ++i) {
        double y = 402 + height - i * 14;
        if (y < 409) break;
        p.box(1124, y - 7, 150, 2, edge);
        p.box(1124, y - 5, 150, 4, rubber);
    }
    if (height > 30) {
        p.plate(1152, 404 + height - 30, 94, 18, 3, rubber);
        p.box(1158, 406 + height - 30, 82, 5, edge);
    }
}

void flightComputer(Canvas &p, const Scene &s) {
    const auto &c = s.computer;
    const auto &h = s.hud;
    const auto route = c.draft.value_or(c.active);
    p.ox = tablet.x;
    p.oy = tablet.y;
    bezel(p, 3, 2, tablet.w - 6, tablet.h - 7);
    p.text(20, 19, "MF-10 / FLIGHT", 10, paper);
    p.text(340, 19, c.draft ? (connected(route) ? "MOD / EXEC" : "CHECK LEGS")
                            : c.active.count ? "ACTIVE" : "NO ROUTE",
           10, c.draft ? amber : mint, 1);
    auto key = [&](TouchArea b, std::string_view name, bool active) {
        p.plate(b.x, b.y, b.w, b.h, 3, active ? mint : Color{.11, .205, .24, 1});
        p.text(b.x + b.w / 2, b.y + b.h / 2 - 5, name, 10, active ? black : paper, .5);
    };
    constexpr std::string_view tabs[]{"NAV", "ROUTE", "LEGS", "PERF", "DATA"};
    for (int i = 0; i < 5; ++i) key(navTab(i), tabs[i], int(c.page) == i);
    auto item = [&](int row, std::string_view name, std::string_view value, Color ink = paper) {
        double y = routeRow(row).y;
        p.text(23, y + 8, name, 11, dim);
        p.text(335, y + 8, value, 11, ink, 1);
        p.box(20, y + 26, 320, 1, hair);
    };
    if (c.page == Page::Nav) {
        key(routeRow(0), s.body == practice ? "PLANET / SURFACE" : "MOON / SURFACE", !c.inertial);
        key(routeRow(1), "INERTIAL / NO BODY", c.inertial);
        auto v = h.referenceVelocity;
        item(2, c.inertial ? "X / Y / Z" : "RIGHT / UP / FWD", "M/S", mint);
        for (int i = 0; double n : {v.x, v.y, v.z})
            p.text(70 + 110 * i++, 176, fmt("%+.1f", n), 12, paper, .5);
        item(4, "GROUND SPEED", fmt("%.1f M/S", h.speed));
    } else if (c.page == Page::Perf) {
        if (auto d = h.director) {
            item(0, "TARGET GND", fmt("%.1f M/S", d->targetSpeed), magenta);
            item(1, "TARGET ALT", metres(d->targetHeight), magenta);
            item(2, "FULL REV STOP", d->reverseAvailable ? metres(d->brakeDistance) : "---");
            item(3, "REV FUEL", d->reverseAvailable ? fmt("%.2f KG", d->brakeFuel) : "---");
            item(4, "AT CLOSING SPD", d->seconds ? fmt("%.0f S", *d->seconds) : "---");
        } else item(0, "NO ACTIVE LEG", "----");
    } else if (c.page == Page::Data) {
        for (int i = 0; i < 4; ++i) {
            if (s.body == practice && Fix(i) == Fix::Ridge) continue;
            auto fix = fixes[i];
            key(routeRow(i), fix.name, false);
            p.text(28, routeRow(i).y + 8, fix.code, 11, mint);
            p.text(331, routeRow(i).y + 8, fix.pad ? "PAD" : "FIX", 10, dim, 1);
        }
        item(4, "TAP TO SET LEG", fmt("%02.0f", c.row + 1), amber);
    } else {
        bool edit = c.page == Page::Route;
        for (int i = 0; i < 4; ++i) {
            auto b = routeRow(i);
            if (i == route.count && edit) key(b, "+ ADD WAYPOINT", false);
            if (i >= route.count) break;
            auto fix = waypoint(route.legs[i]);
            bool selected = edit && c.row == i;
            if (selected) p.plate(b.x, b.y, b.w, b.h, 3, {.1, .23, .27, 1});
            p.text(26, b.y + 8, fmt("%02.0f", i + 1), 10, dim);
            p.text(62, b.y + 8, fix.name, 11, selected ? mint : paper);
            if (route.legs[i] == Fix::Gap || (i && route.legs[i] == route.legs[i - 1]))
                p.text(332, b.y + 8, "DISCONTINUITY", 10, amber, 1);
            else {
                p.text(217, b.y + 8, edit ? fix.code : (fix.pad ? "LAND" : "40 M"), 10, dim, 1);
                p.text(332, b.y + 8, i && route.legs[i - 1] == Fix::Gap ? "---" : metres(h.legDistance[i]),
                       10, i ? paper : magenta, 1);
            }
        }
        if (edit) {
            constexpr std::string_view actions[]{"INS", "DEL", "DIR", "UNDO", "EXEC"};
            for (int i = 0; i < 5; ++i)
                key(editKey(i), actions[i], i == 4 && c.draft && connected(route));
        } else item(4, "ALTITUDE", "ABOVE SURFACE");
    }
    p.ox = p.oy = 0;
}

void flightDeck(Canvas &p, const Scene &s) {
    if (s.displays) flightComputer(p, s);
    else p.box(tablet.x,tablet.y,tablet.w,tablet.h,black);
    cabinFittings(p, s);
    auto &a = s.hud;

    // The backplate occupies a separate strip above the individual faces.
    p.plate(90, 32, 1100, 255, 18, rubber);
    p.plate(94, 36, 1092, 247, 14, metal);
    for (double x : {132., 1148.}) {
        p.plate(x - 24, 85, 48, 139, 5, rubber);
        for (int n = 0; n < 10; n++)
            p.box(x - 19, 93 + 13 * n, 38, 5, metal);
        for (double y : {65., 247.}) screw(p, x, y);
    }
    // Enamel sign on the aft pressure door.
    p.box(380, 356, 240, 66, rubber);
    p.box(383, 359, 234, 60, amber);
    p.text(500, 364, "CARGO", 26, rubber, .5);
    p.box(383, 395, 234, 24, rubber);
    p.text(500, 401, "KEEP CLOSED", 12, paper, .5);
    for (double x : {394., 606.}) screw(p, x, 376);

    liftPlacard(p, s);
    phoneDock(p, s.phone, s.phoneDocked);
    if (s.bus) {
        oilMonitor(p,s);
        if (a.fuelFraction) fuelGauge(p,*a.fuelFraction);
    } else {
        p.box(108,292,268,79,rubber);
        p.box(771,425,161,75,rubber);
    }
    if (!s.displays) {
        p.box(949,289,240,110,rubber);
        p.box(155,501,152,201,rubber);
        p.box(312,496,197,206,rubber);
        p.box(515,490,250,211,rubber);
        p.box(771,501,161,201,rubber);
        return;
    }
    engineMonitor(p, s);
    if (s.station.display) alignment(p, s.station.relative);
    else motionMonitor(p, a);
    attitude(p, s);
    bezel(p, 774, 503, 155, 194);
    const bool docking = s.station.display;
    const Vec rates = docking ? s.station.relative.spin * (1/rad) : s.rates;
    p.text(850, 524, docking ? "FINE STOP M" : "STOP M", 10, dim, .5);
    auto stop = docking ? std::optional<double>(s.station.brake) : a.stop;
    p.text(850, 544, stop ? fmt(*stop < 10000 ? "%.1f" : "%.0f", *stop) : "---", 14,
           a.warning == Warning::None ? paper : alarm, .5);
    p.text(850, 572, docking ? "REL DEG/S" : "RATE DEG/S", 9,
           docking && length(s.station.relative.spin)>captureSpin ? amber : dim, .5);
    int i = 0;
    for (auto item : std::array<std::pair<const char *, double>, 3>{
             {{"P", rates.x}, {"R", -rates.z}, {"Y", -rates.y}}}) {
        double y = 591 + i++ * 18;
        p.text(798, y, item.first, 10, mint);
        p.text(904, y, fmt("%+.1f", std::abs(item.second) < .05 ? 0 : item.second), 11, paper, 1);
    }
    bool lost = s.phase == Phase::Crashed;
    bool unlocked = s.gear != Gear::Down;
    p.box(792, 650, 119, 26, lost ? alarm : unlocked ? amber : metal);
    p.text(851, 658,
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
        p.box(329, 514, 163, 170, rubber);
        p.text(410, 529, "IMPACT LOG", 12, alarm, .5);
        p.text(343, 566, fmt("V/S   %.1f", s.sink), 11, paper);
        p.text(343, 597, fmt("DRIFT %.1f", s.drift), 11, paper);
        p.text(343, 628, fmt("TILT  %.1f", s.tiltAtImpact), 11, paper);
    }
}

void forkMonitor(Canvas &p) {
    const auto [x, y, w, h] = forkScreen;
    auto rim = [&](int side, int top, int bottom, int cut, Color c) {
        p.plate(x - side, y - top, w + 2 * side, top, cut, c);
        p.plate(x - side, y + h, w + 2 * side, bottom, cut, c);
        for (double left : {x - side, x + w})
            p.box(left, y - cut, side, h + 2 * cut, c);
    };
    rim(21, 20, 42, 10, black);
    rim(18, 17, 37, 8, edge);
    rim(17, 14, 36, 7, metal);
    rim(7, 7, 8, 3, rubber);
    p.box(x, y + h / 2 - 2, w, 4, black);
    for (int i : {0, 1}) {
        double top = y + i * h / 2;
        p.box(x, top, w, 3, {0, 0, 0, .45});
        p.box(x + 6, top + 7, 58, 17, {0, 0, 0, .7});
        p.text(x + 12, top + 11, i ? "L TIP" : "MAST", 10, paper);
    }
    p.box(x, y + h, w, 1, edge);
    for (double u : {x - 12, x + w + 12})
        for (double v : {y - 7, y + h + 22})
            screw(p, u, v);
    p.box(x + 5, y + h + 12, 95, 18, {.79, .77, .62, 1});
    p.text(x + 53, y + h + 16, "DUAL CAM", 10, rubber, .5);
    for (int i = 0; i < 5; ++i) {
        double u = x + 136 + 25 * i;
        p.plate(u, y + h + 14, 19, 13, 3, rubber);
        p.box(u + 3, y + h + 15, 13, 2, edge);
    }
    p.circle(x + w - 16, y + h + 21, 5, rubber, 3);
    p.circle(x + w - 16, y + h + 21, 2, mint, 3);
}

void liftCab(Canvas &p, const Scene &s) {
    forkMonitor(p);
    p.ox = 1645 - 907;
    p.oy = 400 - 460;
    p.plate(907, 460, 284, 208, 18, black);
    p.plate(910, 463, 278, 200, 16, orange);
    p.plate(917, 470, 264, 185, 12, rubber);
    for (int x : {926, 1172})
        for (int y : {480, 645})
            screw(p, x, y);

    // Mechanical speedometer. The needle reads road speed in either direction.
    constexpr Color paint{.86, .85, .75, 1}, needle{1, .31, .06, 1};
    constexpr double cx = 1005, cy = 561;
    p.circle(cx, cy, 73, metal, 9);
    p.circle(cx, cy, 76, edge, 2);
    auto angle = [](double kmh) { return (150 + kmh * 20) * rad; };
    for (int i = 0; i <= 24; ++i) {
        double a = angle(i * .5), dx = std::cos(a), dy = std::sin(a);
        int inner = i % 4 == 0 ? 53 : 60;
        p.line(cx + inner * dx, cy + inner * dy, cx + 65 * dx, cy + 65 * dy,
               i > 20 ? needle : paint, i % 4 == 0 ? 3 : 1.5);
        if (i % 4 == 0)
            p.text(cx + 43 * dx, cy + 43 * dy - 5, fmt("%.0f", i * .5), 10, paint, .5);
    }
    // The green marker follows the loaded speed limit. The five lamps
    // show the setting even at rest, with amber for the inching pedal.
    const auto marker = s.bay.creep ? amber : mint;
    double limit = angle(s.truckLimitKmh);
    p.line(cx+54*std::cos(limit),cy+54*std::sin(limit),
           cx+70*std::cos(limit),cy+70*std::sin(limit),marker,6);
    p.text(cx, cy + 33, "KM/H", 10, paint, .5);
    for (int i=0; i<5; ++i)
        p.box(cx-27+11*i,cy+51,9,7,i+.5 < s.bay.driveSetting() ? marker : edge);
    double a = angle(std::min(12., std::abs(s.bay.truck.speed) * 3.6));
    double dx = std::cos(a), dy = std::sin(a);
    p.line(cx - 11 * dx, cy - 11 * dy, cx + 59 * dx, cy + 59 * dy, needle, 3);
    p.circle(cx, cy, 4, metal, 8);
    p.circle(cx, cy, 4, edge, 2);

    // Lift encoder and a depot sticker with the standard deck height.
    bool docked = s.ground.place == Place::Forklift && s.phoneDocked;
    bool enabled = docked && s.phone.licence.forklift && !s.bay.connected() && s.bay.charge > 0;
    bool tilt = s.bay.tip.angle > 3 * rad;
    p.box(1085,483,88,27,enabled && !tilt ? metal : amber);
    p.text(1129,491,s.bay.connected() ? "ON PLUG" : !s.bay.charge ? "EMPTY" : !docked ? "DOCK ID" : !enabled ? "F DENIED" : tilt ? "TILT" :
           s.depot == Central ? (s.bay.number==7 ? "F / 07" : "F / 08") : "F / 12",10,enabled && !tilt ? mint : rubber,.5);
    p.box(1092, 517, 74, 54, metal);
    p.box(1095, 520, 68, 48, {.62, .68, .49, 1});
    p.text(1129, 526, fmt("%03.0f", s.bay.lift * 100), 18, rubber, .5);
    p.text(1129, 552, "FORK CM", 8, rubber, .5);
    p.box(1094, 588, 70, 39, paint);
    for (int i=0; i<10; ++i)
        p.box(1094+7*i,577,5,5,i < s.bay.charge*10 ? (i<2 ? amber : mint) : metal);
    p.text(1129, 594, "DECK", 9, rubber, .5);
    p.text(1129, 609, fmt("%.0f CM", deck * 100), 10, rubber, .5);
    p.ox = p.oy = 0;
}

// The same printed bars appear on the paper and in the waybill record.
void barcode(Canvas &p, double x, double y, double width, double height, std::string_view code, Color ink) {
    double dx = width / (code.size() * 9 + 4);
    p.box(x, y, dx, height, ink);
    for (auto c : code) {
        x += 2 * dx;
        for (int bit = 0; bit < 7; ++bit, x += dx)
            if (c & (1 << bit)) p.box(x, y, dx, height, ink);
    }
    p.box(x, y, dx * 2, height, ink);
}

namespace mobile {
constexpr Color blue{.055,.19,.35,1}, ink{.045,.105,.14,1}, white{.95,.97,.92,1};
constexpr Color aqua{.04,.48,.46,1}, yellow{1,.69,.13,1}, green{.08,.47,.25,1};
constexpr Color grey{.72,.77,.75,1}, dark{.035,.103,.18,1};
constexpr Color tints[]{blue,green,aqua,{.38,.26,.57,1},{.84,.24,.09,1},{.16,.29,.46,1},{.13,.30,.34,1}};

void icon(Canvas &p, App app, double x, double y) {
    p.plate(x-28,y-26,56,57,9,black);
    p.plate(x-28,y-28,56,56,9,tints[int(app)]);
    p.line(x-18,y-26,x+18,y-26,{1,1,1,.48},1.5);
    auto line = [&](int a,int b,int c,int d) { p.line(x+a,y+b,x+c,y+d,white,3); };
    switch (app) {
    case App::Wms:
        p.box(x-18,y-15,36,28,yellow);
        p.box(x-4,y-15,8,11,white);
        for (int i : {0,3,7,9,14}) p.box(x-13+i,y+2,2,8,ink);
        line(-20,17,20,17);
        break;
    case App::Dialler:
        p.line(x-14,y-10,x-8,y+3,white,7);
        p.line(x-8,y+3,x+4,y+12,white,7);
        p.line(x+4,y+12,x+13,y+15,white,7);
        p.plate(x-18,y-17,13,14,3,white);
        p.plate(x+6,y+6,13,14,3,white);
        line(1,-8,7,-2);
        line(3,-16,10,-12);
        line(10,-12,15,-4);
        break;
    case App::Store:
        p.circle(x,y-8,10,white,3);
        p.plate(x-17,y-7,34,25,3,white);
        p.line(x,y-2,x,y+11,aqua,3);
        for (int k : {-1,1}) p.line(x+7*k,y+5,x,y+12,aqua,3);
        break;
    case App::Wallet:
        p.plate(x-16,y-16,30,12,2,yellow);
        p.plate(x-20,y-10,40,26,4,white);
        p.box(x+4,y-4,16,13,ink);
        p.box(x+8,y,5,5,yellow);
        break;
    case App::Rush:
        for (int i : {-9,5}) {
            p.line(x+i-6,y-13,x+i+5,y,white,6);
            p.line(x+i+5,y,x+i-6,y+13,white,6);
        }
        break;
    case App::Axle:
        for (int i : {-12,12}) {
            p.box(x+i-5,y-16,10,32,yellow);
            for (int j : {-9,0,9}) p.box(x+i-5,y+j,10,2,ink);
        }
        line(-7,0,7,0);
        p.plate(x-5,y-6,10,12,3,white);
        break;
    case App::Licence:
        p.plate(x-21,y-15,42,30,4,white);
        p.circle(x-10,y-5,4,blue,4);
        p.plate(x-17,y+2,14,8,3,blue);
        for (int i = -1; i <= 1; ++i) p.box(x+1,y+i*7-1,15,3,i ? aqua : blue);
        break;
    case App::Home: break;
    }
}

void key(Canvas &p, TouchArea b, std::string_view title, Color color) {
    p.plate(b.x,b.y,b.w,b.h,5,ink);
    p.plate(b.x+1,b.y+1,b.w-2,b.h-5,4,color);
    p.line(b.x+6,b.y+2,b.x+b.w-6,b.y+2,{1,1,1,.45});
    p.text(b.x+b.w/2,b.y+b.h/2-8,title,13,white,.5);
}

void home(Canvas &p, const Phone &phone) {
    p.box(21,75,298,528,dark);
    // Factory wallpaper on the CT-4. The same skyline travels with the phone.
    constexpr Color dawn{.92,.48,.24,1}, sky{.09,.27,.46,1};
    p.quad(p.point(21,75,dark),p.point(319,75,dark),p.point(319,206,dawn),p.point(21,206,dawn));
    for (int i = 0; i < 38; ++i) p.box(25+i*79%286,81+i*i*11%83,2,2,{1,.94,.8,.67});
    for (int y = -47; y < 48; ++y) {
        double w = std::sqrt(48*48-y*y);
        p.box(244-w,144+y,w*2,1,sky);
        p.box(244-w,144+y,w*(.55+.007*y),1,white);
    }
    for (int x = 0; x < 298; x += 2) {
        double h = 23 + 13*std::sin(x*.055) + 5*std::sin(x*.14) + (x*7)%5;
        p.box(21+x,220-h,2,h,blue);
        h = 17 + 13*std::sin(x*.031) + 2*std::sin(x*.23);
        p.box(21+x,227-h,2,h,dark);
    }
    for (int x : {130,156,169,201}) {
        p.box(x,182+x%13,14,34,dark);
        p.box(x+3,185+x%13,8,3,yellow);
    }
    p.box(184,151,4,68,dark);
    p.plate(174,162,24,16,4,dark);
    p.box(176,166,20,5,yellow);
    p.box(184,148,4,4,alarm);
    p.text(40,105,"CT-4",26,white);
    p.text(41,143,"FIELD EDITION",10,white);
    const char *labels[]{"WMS","PHONE","STORE","WALLET","RUSH","AXLE","LICENCE"};
    for (int i = 0; i < int(launch.size()); ++i) {
        if (!installed(phone,App(i))) continue;
        auto b = appTile(i);
        icon(p,App(i),b.x+44,b.y+30);
        p.text(b.x+44,b.y+70,labels[i],12,white,.5);
        if (App(i) == App::Dialler && phone.call) p.box(b.x+58,b.y+1,13,13,yellow);
    }
    p.plate(126,451,182,137,8,black);
    p.text(217,464,phone.timing ? "TIMER RUNNING" : "STOPWATCH",11,phone.timing ? mint : dim,.5);
    int tenths = phone.elapsed/12;
    char time[16];
    std::snprintf(time,sizeof time,"%02d:%02d.%d",tenths/600,tenths/10%60,tenths%10);
    p.text(217,488,time,21,mint,.5);
    key(p,stopwatch,phone.timing ? "STOP" : "START",phone.timing ? tints[4] : green);
    key(p,clearTime,"RESET",metal);
}

void licence(Canvas &p, Licence card) {
    p.plate(33,134,274,128,7,blue);
    p.text(48,150,"LUNA  /  TRANSPORT OFFICE",10,white);
    p.text(48,178,"M. VALE",22,white);
    p.text(48,214,"OPERATOR  041-803",12,grey);
    p.box(48,239,244,4,yellow);
    p.text(40,282,"CLASS",10,ink);
    p.text(298,282,"ENDORSEMENTS",10,ink,1);
    auto row = [&](int i, const char *code, const char *vehicle, bool valid, bool revoked = false) {
        int y = 300 + i*44;
        p.box(34,y,272,41,white);
        p.box(39,y+3,36,35,valid ? aqua : blue);
        p.text(57,y+14,code,17,white,.5);
        p.text(83,y+18,vehicle,10,ink);
        p.text(298,y+18,valid ? "VALID" : revoked ? "REVOKED" : "---",10,
               valid ? green : revoked ? Color{.7,.15,.04,1} : ink,1);
    };
    row(0,"A","INTERPLANETARY",card.ship >= ShipRating::A);
    row(1,"B","ORBITAL",card.ship >= ShipRating::B);
    row(2,"C","SURFACE FLIGHT",card.ship >= ShipRating::C,card.flightRevoked);
    row(3,"T","GROUND HANDLING",card.ship >= ShipRating::T);
    row(4,"F","FORKLIFT",card.forklift);
    barcode(p,47,527,246,36,"041-803",ink);
    p.text(170,577,card.flightRevoked ? "RETEST / VECTOR SCHOOL PC" :
               "LUNAR REGISTER / 041-803",10,ink,.5);
}

void dialler(Canvas &p, const Phone &phone) {
    if (!phone.call) {
        p.text(37,139,"SPEED DIAL",12,ink);
        for (int i=0; i<int(contacts.size()); ++i) {
            auto b = callButton(i);
            const auto &c = contacts[i];
            p.box(b.x,b.y,b.w,b.h,white);
            p.text(46,b.y+14,c.name,13,ink);
            p.text(46,b.y+40,c.number,12,blue);
            p.text(46,b.y+65,c.network,10,metal);
            key(p,{226,b.y+19,69,58},"CALL",green);
        }
        p.text(170,532,"AUTOMATED DESK LINES",11,ink,.5);
        p.text(170,557,"TEXT RELAY ON",11,green,.5);
        return;
    }
    auto call = *phone.call;
    const auto &line = contacts[call.contact];
    p.box(21,117,298,486,dark);
    p.text(170,149,line.network,11,mint,.5);
    p.text(170,185,line.name,19,white,.5);
    p.text(170,223,line.number,14,dim,.5);
    p.text(170,262,call.ringing() ? "CALLING..." : "CONNECTED  00:" +
           fmt("%02.0f",(call.ticks-line.connectTicks)/120),14,mint,.5);
    if (!call.ringing()) {
        p.box(34,309,272,179,black);
        p.text(47,325,"TEXT RELAY",11,dim);
        for (int i=0; i<4; ++i) p.text(47,357+i*31,line.message[i],10,white);
    }
    key(p,hangUp,"END CALL",{.75,.14,.11,1});
}

void wallet(Canvas &p, const Phone &phone) {
    p.box(21,117,298,105,dark);
    p.text(39,137,"BALANCE",10,dim);
    p.text(301,137,std::to_string(phone.deliveries)+" SIGNED",10,mint,1);
    p.text(39,167,std::to_string(phone.balance)+" CR",24,white);
    p.text(37,241,"LAST FOUR PAYMENTS",12,ink);
    if (!phone.deliveries) p.text(170,382,"NO PAYMENTS YET",12,metal,.5);
    for (int i=0; i<int(phone.recent.size()); ++i) {
        const auto &payment = phone.recent[i];
        if (!payment.order) continue;
        auto &job = *payment.order;
        int y = 271 + i*81;
        p.box(33,y,274,74,white);
        p.text(44,y+12,job.waybill,11,blue);
        p.text(296,y+12,"+"+std::to_string(job.credits+payment.bonus)+" CR",11,green,1);
        p.text(44,y+34,job.cargo,11,ink);
        p.text(44,y+54,clerk(job.target),10,metal);
        if (payment.bonus) p.text(296,y+54,"INCL "+std::to_string(payment.bonus)+" CR EXTRA",10,green,1);
    }
}

void store(Canvas &p, const Phone &phone) {
    p.text(36,136,"FREIGHT / FREE APPS",12,ink);
    for (int i=0; i<int(brokers.size()); ++i) {
        const auto &b = brokers[i];
        int y = 166 + i*201;
        p.box(32,y,276,185,white);
        icon(p,b.app,72,y+44);
        p.text(118,y+20,b.name,18,ink);
        p.text(118,y+51,b.trade,11,blue);
        p.text(44,y+93,fmt("SIGNUP / %.0f SIGNED JOB",b.required)+(b.required==1 ? "" : "S"),11,metal);
        auto at = storeButton(i);
        int ticks = phone.accounts[i].downloaded;
        if (ticks && ticks < installTicks) {
            p.box(at.x,at.y,at.w,at.h,grey);
            p.box(at.x,at.y,at.w*ticks/installTicks,at.h,mint);
            p.text(170,at.y+15,fmt("INSTALLING  %.0f%%",100*ticks/installTicks),12,ink,.5);
        } else key(p,at,ticks ? "OPEN" : "DOWNLOAD",ticks ? green : blue);
    }
    p.text(170,572,"LUNA TEL / APP SERVICE",10,metal,.5);
}

void broker(Canvas &p, const Phone &phone, int i) {
    auto &b = brokers[i];
    const auto &offer = phone.offers[b.offer];
    auto action = brokerAction(phone,i);
    p.box(21,117,298,486,white);
    icon(p,b.app,73,174);
    p.text(117,154,b.trade,11,ink);
    p.text(117,180,fmt("+%.0f CR EXTRA",b.bonus),13,blue);
    p.box(38,227,264,2,grey);
    if (!phone.accounts[i].member) {
        p.text(42,251,"DRIVER REGISTRATION",13,ink);
        p.text(42,291,"SIGNED DELIVERIES",11,metal);
        p.text(298,289,std::to_string(phone.deliveries)+" / "+std::to_string(b.required),12,ink,1);
        p.box(42,318,256,10,grey);
        p.box(42,318,256.*std::min(phone.deliveries,b.required)/b.required,10,green);
        p.text(42,352,action == PhoneAction::Register ? "REQUIREMENT MET" : "MORE RECEIPTS NEEDED",11,ink);
        p.text(42,382,"SOURCE / WMS RECEIPTS",10,metal);
    } else if (offer) {
        p.text(42,250,offer->cargo,15,ink);
        p.text(42,282,offer->target == Central ? "N RIDGE 02 > CENTRAL 01" : "CENTRAL 01 > N RIDGE 02",11,blue);
        p.text(42,319,"PICK "+pickBin(*offer),11,ink);
        p.text(42,345,"DROP "+std::string(dropBin(*offer)),11,ink);
        p.text(42,382,fmt("BASE PAY  %.0f CR",offer->credits),12,ink);
    } else p.text(42,251,"NO OPEN LISTINGS",12,ink);
    p.box(38,419,264,2,grey);
    p.text(42,440,"CONFIRM PICKUP IN WMS",11,ink);
    p.text(42,464,"FOR EXTRA PAY ON DELIVERY",10,metal);
    if (action == PhoneAction::None) {
        p.box(42,514,256,53,grey);
        p.text(170,534,phone.accounts[i].member ? "NO JOBS" : "SIGNUP LOCKED",12,metal,.5);
    } else key(p,brokerButton,action == PhoneAction::Register ? "SIGN UP" : "BOOK IN WMS",tints[int(b.app)]);
}
} // namespace mobile

void handset(Canvas &p, const Phone &phone) {
    const bool trial = phone.assignment == Assignment::DockTrial;
    const bool transfer = phone.assignment == Assignment::Transfer;
    constexpr Color yellow{.97, .66, .11, 1}, navy{.045, .15, .33, 1}, grey{.71, .74, .72, 1};
    constexpr Color ink{.07, .105, .12, 1}, white{.93, .96, .91, 1}, lcdWhite{.84, .87, .82, 1};
    p.plate(4, 9, 340, 653, 29, {0, 0, 0, .6});
    p.plate(-5, 167, 24, 100, 5, metal);
    p.plate(326, 202, 18, 56, 5, orange);
    p.plate(0, 0, 340, 656, 26, black);
    p.plate(3, 3, 334, 648, 24, edge);
    p.plate(5, 5, 330, 644, 22, rubber);
    p.plate(9, 11, 322, 630, 18, yellow);
    p.plate(16, 15, 308, 619, 14, ink);
    for (int k : {0, 1}) {
        for (double x : {3., 289.}) {
            double y = k ? 601 : 0;
            p.plate(x, y, 48, 55, 14, rubber);
            screw(p, x + 24, y + 24);
        }
    }
    for (int i = 0; i < 11; i++)
        p.box(127 + 8 * i, 24, 4, 9, black);
    p.circle(89, 29, 5, metal, 3);
    p.box(240, 26, 9, 5, mint);
    p.box(21, 51, 298, 552, lcdWhite);
    p.box(21, 51, 298, 24, black);
    p.text(31, 58, "LUNA TEL / SAT", 10, paper);
    if (phone.call) p.text(201,58,"CALL",10,mint,.5);
    else if (phone.timing) p.text(201,58,"TIMER",10,mint,.5);
    p.text(274, 58, "42%", 10, paper, 1);
    p.box(283, 58, 25, 10, metal);
    p.box(285, 60, 10, 6, paper);
    p.line(289, 37, 307, 44, edge);
    p.line(294, 37, 306, 43, edge);
    p.line(14, 492, 10, 534, rubber, 2);
    // A rubber key in the bezel stays accessible in every app.
    p.plate(homeKey.x,homeKey.y,homeKey.w,homeKey.h,9,black);
    p.plate(114,608,112,29,7,edge);
    p.plate(114,609,112,26,7,metal);
    p.line(132,621,142,613,paper,2);
    p.line(142,613,152,621,paper,2);
    p.line(135,621,135,628,paper,2);
    p.line(149,621,149,628,paper,2);
    p.line(135,628,149,628,paper,2);
    p.text(164,617,"HOME",11,paper);
    p.text(62,616,"CT-4",10,dim);
    if (phone.app == App::Home) return mobile::home(p,phone);
    if (phone.app != App::Wms) {
        const char *names[]{"WMS","PHONE","APP STORE","WALLET","RUSH","AXLE","DRIVER LICENCE"};
        p.box(21,75,298,42,mobile::tints[int(phone.app)]);
        p.text(36,88,names[int(phone.app)],15,white);
        p.text(302,91,"CT-4",10,white,1);
        if (phone.app == App::Licence) return mobile::licence(p,phone.licence);
        if (phone.app == App::Dialler) return mobile::dialler(p,phone);
        if (phone.app == App::Wallet) return mobile::wallet(p,phone);
        if (phone.app == App::Store) return mobile::store(p,phone);
        for (int i=0; i<int(brokers.size()); ++i)
            if (phone.app == brokers[i].app) return mobile::broker(p,phone,i);
    }
    p.box(21, 75, 298, 42, navy);
    auto loadInfo = [](const WorkOrder &order) {
        return order.item == Item::Samples ? fmt("CARTON  %.0f KG",cartonKg) : fmt("PALLET  %.0f KG",palletKg);
    };
    auto ratings = [](const WorkOrder &order) {
        return order.item == Item::Samples ? "CLASS C" : "CLASS F + C";
    };
    auto pay = [](const WorkOrder &order, int bonus) {
        auto amount = std::to_string(order.credits);
        if (bonus) amount += "+" + std::to_string(bonus);
        return amount + " CR";
    };
    const auto *job = phone.order.get();
    if (phone.page == PhonePage::Gigs || !job) {
        auto list = gigList(phone);
        p.text(32,88,"WMS MOBILE",15,white);
        p.text(307,91,"V3.14",10,white,1);
        p.box(21,117,298,46,ink);
        p.text(34,132,"GIGS",15,white);
        p.text(304,134,std::to_string(list.count)+" OPEN",12,yellow,1);
        if (!list.count) {
            p.text(170,228,"NO OPEN GIGS",14,navy,.5);
            if (phone.assignment != Assignment::Delivery) {
                p.text(170,295,trial ? "PORT SERVICES / L01" : "FLIGHT TEST",12,ink,.5);
                p.text(170,323,trial ? "CLAMP TEST" : transfer ? "LUNAR ORBIT > HOME FLYBY" :
                       "PAD 01 / 1.00 G",11,navy,.5);
            }
        }
        for (int i=0; i<list.count; ++i) {
            auto area = gigRow(i);
            double y = area.y;
            const auto &order = *list.rows[i].order;
            const auto &saved = phone.parked[int(order.item)];
            bool current = job == &order;
            auto status = current ? "CURRENT" : saved.accepted ? "IN PROGRESS" : "AVAILABLE";
            p.box(area.x,y,area.w,area.h-2,i%2 ? lcdWhite : white);
            if (current) p.box(area.x,y,5,area.h-2,yellow);
            p.text(35,y+13,order.flightOrder,11,navy);
            p.text(305,y+13,status,11,navy,1);
            p.text(35,y+39,order.cargo,15,ink);
            p.text(305,y+40,">",14,navy,1);
            auto from = order.origin == loadingBayLabel ? "CENTRAL 04" : order.origin;
            p.text(35,y+68,std::string(from)+" > "+std::string(order.destination),10,ink);
            p.text(35,y+91,loadInfo(order),10,navy);
            p.text(305,y+91,ratings(order),10,navy,1);
            p.text(35,y+116,"PICK "+pickBin(order,phone.floorPickup),11,ink);
            p.text(305,y+114,pay(order,current ? phone.bonus : saved.bonus),11,ink,1);
        }
        return;
    }
    // Every detail view has the same path back to its parent list.
    p.text(34,88,"< GIGS",15,white);
    p.box(131,81,1,30,grey);
    p.text(306,90,job->flightOrder,12,white,1);
    auto button = [&](TouchArea b, const char *name, bool active) {
        p.box(b.x, b.y, b.w, b.h, active ? ink : white);
        p.box(b.x + 2, b.y + 2, b.w - 2, b.h - 2, active ? white : ink);
        p.box(b.x + 2, b.y + 2, b.w - 4, b.h - 4, active ? yellow : grey);
        p.text(b.x + b.w * .5, b.y + (b.h - 12) * .5, name, 12, ink, .5);
    };
    const bool bill = phone.page == PhonePage::Waybill;
    const bool scan = phone.page == PhonePage::Scanner;
    const bool done = paid(phone);
    button(jobTab, done ? "RECEIPT" : "TASKS", phone.page == PhonePage::Job);
    button(billTab, "WAYBILL", bill);
    if (!scan) button(scanTab, done ? "SCAN CODE" : phone.verified ? "SCAN STAFF ID" : "SCAN DOCUMENT", true);
    if (bill || scan || done) {
        p.box(30,174,280,33,ink);
        p.text(40,185,scan ? "SCANNER / 1D" : job->flightOrder,11,white);
        p.text(300,185,done ? "PAID" : phone.pickedUp ? "PICKED UP" :
               phone.verified ? "VERIFIED" : "ISSUED",11,yellow,1);
    }
    auto row = [&](int i, const char *key, std::string_view value) {
        int height = bill ? 42 : 35;
        int y = 207 + i * height;
        p.box(30, y, 280, height, i % 2 ? lcdWhite : white);
        p.box(30, y + height - 1, 280, 1, grey);
        p.box(118, y, 1, height, grey);
        p.text(40, y + height / 2 - 6, key, 10, navy);
        p.text(127, y + height / 2 - 6, value, 11, ink);
    };
    if (scan) {
        p.box(30, 218, 280, 220, ink);
        p.text(170, 444, phone.scanCode.empty() ? "AIM AT LABEL OR STAFF ID" : phone.scanCode, 10, navy, .5);
        p.text(170, 465, phone.notice.empty() ? "RIGHT DRAG TO AIM" : phone.notice, 11, ink, .5);
        button(readButton, "READ CODE", true);
        p.text(170,560,"CARGO OR STAFF ID",11,navy,.5);
    } else if (bill) {
        row(0, "SHIPMENT", job->shipment);
        row(1, "GOODS", job->cargo);
        row(2, "QTY", job->item == Item::Samples ? "1 CARTON" : "1 PALLET");
        row(3, "GROSS", fmt("%.0f KG",job->item == Item::Samples ? cartonKg : palletKg));
        p.box(30, 385, 280, 147, white);
        barcode(p, 46, 398, 248, 58, job->waybill, ink);
        p.text(170, 472, job->waybill, 12, ink, .5);
        p.text(170, 507, phone.verified ? "DOCUMENT MATCHED" : "SCAN SHIPPING DOCUMENT", 10, navy, .5);
    } else if (done) {
        row(0, "REF", job->waybill);
        row(1, "CARGO", job->cargo);
        row(2, "SITE", job->destination);
        row(3, "SIGNED", clerk(job->target));
        row(4, "CREDIT", "+" + std::to_string(job->credits + pickupBonus(phone)) + " CR");
        row(5, "BALANCE", std::to_string(phone.balance) + " CR");
        p.box(30, 431, 280, 98, white);
        p.text(43, 443, "PROOF OF DELIVERY", 10, navy);
        p.line(43, 511, 296, 511, grey);
        auto stroke = [&](std::initializer_list<std::pair<int,int>> points) {
            auto last = *points.begin();
            for (auto point : points) {
                if (point == last) continue;
                p.line(last.first, last.second, point.first, point.second, navy, 1.8);
                last = point;
            }
        };
        if (job->target == Central) {
            stroke({{104,474},{109,466},{99,464},{75,475},{73,481},{105,492},
                    {102,499},{71,505},{64,500},{123,488}});
            stroke({{147,467},{125,500},{162,485},{164,489},{160,494},{171,492},
                    {193,469},{175,496},{203,485},{191,494},{204,493},{208,486},{254,487}});
            stroke({{122,473},{217,470}});
        } else {
            stroke({{60,501},{82,466},{75,495},{104,469},{96,500},{136,485}});
            stroke({{136,498},{160,465},{126,479},{150,463},{178,465},{181,477},
                    {164,494},{128,502},{171,491},{180,486},{169,498},{184,488},
                    {183,495},{199,472},{190,494},{202,488},{204,493},{226,465},
                    {209,495},{243,489}});
            stroke({{105,506},{266,495}});
        }
    } else {
        p.box(30,170,280,88,white);
        p.text(40,181,job->cargo,13,ink);
        p.text(300,183,job->shipment,10,navy,1);
        p.text(40,210,job->owner,11,navy);
        p.text(300,209,pay(*job,0),12,ink,1);
        p.text(40,235,loadInfo(*job),10,ink);
        p.text(300,235,ratings(*job),10,ink,1);

        const bool carton = job->item == Item::Samples;
        auto task = [&](int number, const char *action, std::string_view site,
                        std::string_view bin, std::string_view detail) {
            int y = 266 + (number-1)*115;
            p.box(30,y,280,107,white);
            p.box(30,y,280,31,navy);
            p.box(30,y,31,31,yellow);
            p.text(46,y+9,std::to_string(number),13,ink,.5);
            p.text(71,y+9,action,13,white);
            p.text(40,y+42,site,12,ink);
            p.text(40,y+63,"BIN",11,navy);
            p.text(90,y+61,bin,14,ink);
            p.text(40,y+86,detail,11,navy);
        };
        task(1,carton ? "COLLECT CARTON" : "LOAD PALLET",job->origin,pickBin(*job,phone.floorPickup),"MF-10 / FLEET 17");
        task(2,carton ? "DELIVER CARTON" : "DELIVER PALLET",job->destination,dropBin(*job),
             "RECEIVER  "+std::string(clerk(job->target)));
        if (phone.verified && !phone.pickedUp) button(pickupButton, "CONFIRM PICKUP", false);
        else {
            std::string report = phone.pickedUp ? "PICKUP REPORTED" : "CONFIRM PICKUP";
            if (phone.bonus) report += " +" + std::to_string(phone.bonus) + " CR";
            else if (!phone.pickedUp) report = "SCAN FREIGHT THEN STAFF ID";
            p.text(170,512,report,10,navy,.5);
        }
    }

}

// Printed stock shares the unused strips above and below the flight computer.
void stationery(Canvas &p, const Scene &s) {
    const Color ink{.037,.061,.071,1}, sheet{.93,.91,.82,1}, yellow{1,.69,.08,1};
    auto form = [&](int i, std::string_view ref, std::string_view title) {
        // Three columns of five sleeves fit above the flight computer.
        p.ox = (1284 + 119 * (i%3)) / .625;
        p.oy = (2 + 71 * (i/3)) / .625;
        const auto scale = p.scale;
        p.scale *= .625;
        p.box(0,0,170,110,sheet);
        p.box(0,0,170,19,ink);
        p.text(8,5,title,9,sheet);
        p.box(141,0,29,19,yellow);
        p.text(155,5,"1D",9,ink,.5);
        p.text(85,28,ref,10,ink,.5);
        barcode(p,10,45,150,45,ref,ink);
        p.text(9,95,"LM / 086   REV 03",7,ink);
        p.box(134,95,26,7,ink);
        p.scale = scale;
    };
    form(0,s.dispatchOrder->waybill,s.dispatchOrder->shipment);
    form(1,s.consignments[0] ? s.consignments[0]->waybill : "STOCK",s.consignments[0] ? s.consignments[0]->shipment : "FREIGHT NOTE");
    form(2,otherCartons[0],"EXPRESS");
    form(3,s.consignments[1] ? s.consignments[1]->waybill : "STOCK",s.consignments[1] ? s.consignments[1]->shipment : "EXPRESS");
    form(4,otherCartons[1],"EXPRESS");
    form(5,clerk(s.depot),"STAFF ID");
    for (int i=0; i<int(stock.size()); ++i) form(6+i,stock[i].code,stock[i].description);
    // The final sleeve slot above the computer holds the two fleet plates.
    p.ox = 1522;
    p.oy = 286;
    for (int i=0; i<2; ++i) {
        p.box(0,i*35,106,33,ink);
        p.text(53,i*35+5,i ? "F 08" : "F 07",22,paper,.5);
    }
    p.ox = 1284;
    p.oy = 620;
    auto sign = [&](int row, std::string_view name, Color ground, Color type) {
        p.box(0,row*24,348,23,ground);
        p.text(174,row*24+4,name,15,type,.5);
    };
    sign(0,s.depot == Central ? "CENTRAL / BAY 04" : "NORTH RIDGE / 02",ink,paper);
    sign(1,"RECEIVING",yellow,ink);
    sign(2,"C / EXPRESS",ink,paper);
    sign(3,"IN-01 / RECEIVING",ink,paper);
    sign(4,s.depot == Central ? "OUT-02 / STAGING" : "OUT-01 / STAGING",yellow,ink);
    sign(5,"FC-12 / CELL",ink,yellow);
    sign(6,"PARCEL TRAY",ink,paper);
    sign(7,"STAFF ENTRY",ink,paper);
    sign(8,"LIFT POOL / CHARGE",ink,yellow);
    sign(9,"LIFT SERVICE",yellow,ink);
    sign(10,"MF-10 / FLEET 17",ink,yellow);
    // Two permanent row signs and sixteen shelf-edge labels, even for empty bins.
    p.oy = 884;
    for (int row=0; row<2; ++row) {
        p.box(row*174,0,172,25,row ? ink : yellow);
        p.text(row*174+86,4,row ? "ROW B" : "ROW A",17,row ? paper : ink,.5);
        for (int level : {1,2}) for (int i=0; i<4; ++i) {
            const Bin bin{row ? 'B' : 'A',level,i+1};
            int y = 28 + (2*row+level-1)*18;
            p.box(i*87,y,85,17,level == 2 ? yellow : paper);
            p.text(i*87+37,y+3,bin.address(),11,ink,.5);
            const int x = i*87+77;
            p.line(x-4,y+7,x,y+11,ink,2);
            p.line(x+4,y+7,x,y+11,ink,2);
        }
    }
    p.oy = 986;
    for (int i=0;i<3;++i) {
        p.box(i*116,0,112,37,yellow);
        p.text(i*116+56,12,"C-1-0" + std::to_string(1+i),13,ink,.5);
    }
    for (int i=0;i<3;++i) {
        p.box(i*116,44,112,37,ink);
        const auto &cell = s.counter.rack[i%2];
        double kg = i == 2 ? s.socket ? s.shipFuel : -1 : cell.value_or(-1);
        p.text(i*116+56,56,kg < 0 ? "EMPTY" : fmt("%03.0f KG",kg),13,mint,.5);
    }
    p.ox = p.oy = 0;
}

// Off Duty uses the overhead panel strip for concourse signs.
void concourseSigns(Canvas &p, const Scene &s) {
    const Color ink{.024,.059,.084,1},cream{.99,.91,.71,1},blue{.035,.24,.48,1};
    auto sign = [&](int i,std::string_view text,Color bg,Color fg) {
        p.ox = 320*(i%3);
        p.oy = 720+36*(i/3);
        p.box(0,0,320,36,bg);
        double size = std::min(23.,294./std::max(1.,double(text.size())));
        p.text(160,18-size/2,text,size,fg,.5);
    };
    const auto &d = s.district;
    sign(0,"HOMES    /    HAB 03",blue,paper);
    sign(1,"MARKET    /    LOOP 01",amber,ink);
    sign(2,"3C    /    M. VALE",ink,cream);
    sign(3,d.open ? "CLOSE" : "OPEN",ink,mint);
    sign(4,"LIGHT",ink,cream);
    sign(5,"LOOP 01    /    MARKET",blue,paper);
    sign(6,"LOOP 01    /    HOMES",blue,paper);
    sign(7,"HOT SHIFT    /    24 H",orange,ink);
    sign(8,"PEA SOUP",ink,cream);
    sign(9,"BEAN STEW",ink,cream);
    sign(10,d.heating ? "HEATING ..." : d.meal!=Lunch::None ? "TAKE MEAL" :
         d.mealsLeft ? "CREW MEALS   /   "+std::to_string(d.mealsLeft)+" LEFT" : "EMPTY",ink,mint);
    sign(11,"ORBITAL MOTORS",blue,paper);
    const auto &ad = showroom[d.model];
    sign(12,std::string(ad.model)+"   /   "+ad.role,ink,cream);
    sign(13,ad.capacity,ink,paper);
    sign(14,ad.price,ink,mint);
    sign(15,"NEXT MODEL",amber,ink);
    sign(16,"LOAD BOARD  /  SAMPLE",ink,amber);
    const auto &job = s.posting;
    sign(17,job ? job->cargo : "POSTING CLOSED",cream,ink);
    sign(18,job ? std::string(job->origin)+"  TO  "+std::string(job->destination) : "CHECK BACK LATER",cream,ink);
    sign(19,job ? job->waybill+"   /   "+std::to_string(job->credits)+" CR" : "",cream,ink);
    sign(20,job ? "SAMPLE WAYBILL" : "",ink,mint);
    sign(21,"NEXT LOAD",amber,ink);
    sign(22,"3B    /    K. LEE",ink,cream);
    sign(23,"3D    /    A. IBRAHIM",ink,cream);
    sign(25,"MARKET    /    ON FOOT",amber,ink);
    sign(26,"HAB 03    /    LOCAL",blue,paper);
    sign(27,"MARKET    /    LOCAL",amber,ink);
    sign(28,d.tramTick<halfTrip ? "NEXT   /   MARKET" : "NEXT   /   HOMES",ink,mint);
    p.ox = p.oy = 0;
}

void tunnelVision(Canvas &p, double w, double h, double loss) {
    // Draw over the whole view, including the instrument panel and phone.
    p.ox = p.oy = 0;
    if (loss >= 1) {
        p.box(0, 0, w, h, {0, 0, 0, 1});
        return;
    }
    const double radius = std::hypot(w, h) * .51;
    const double inner = radius * std::max(0., 1 - loss * 1.4);
    const double outer = radius * (1.4 - loss * 1.2);
    auto point = [&](int i, double distance, double opacity) {
        const double angle = i * 5 * rad;
        return p.point(w * .5 + distance * std::cos(angle), h * .5 + distance * std::sin(angle),
                       {0, 0, 0, float(opacity)});
    };
    const double dimming = std::max(0., (loss - .72) / .28);
    for (int i = 0; i < 72; ++i) {
        p.quad(point(i, inner, dimming), point(i, outer, 1), point(i + 1, outer, 1),
               point(i + 1, inner, dimming));
        if (outer < radius)
            p.quad(point(i, outer, 1), point(i, radius, 1), point(i + 1, radius, 1),
                   point(i + 1, outer, 1));
    }
}

void developerMenu(Canvas &p, const Scene &s, double width) {
    const auto clock = s.solar;
    const bool compact = compactDevMenu(s);
    const auto panel = devPanel(s.body,compact);
    p.ox = devLeft(width);
    p.oy = 0;
    p.plate(panel.x, panel.y, panel.w, panel.h, 6, black);
    auto button = [&](TouchArea area, std::string_view label, bool active = false) {
        p.plate(area.x, area.y, area.w, area.h, 3, active ? mint : Color{.10, .18, .23, 1});
        p.text(area.x + area.w / 2, area.y + area.h / 2 - 5, label, 10, active ? black : paper, .5);
    };
    p.text(32, 32, "DEV / SESSION", 12, mint);
    button(devReset(s.body,compact), s.wash.active ? "RESET WASH BAY" : "RESET SCENARIO");
    if (compact) {
        p.text(322,33,"F3 TO CLOSE",10,dim,1);
        return;
    }
    int minute = int(clock.hour * 60 + 1e-7) % 1440;
    char time[8];
    std::snprintf(time, sizeof time, "%02d:%02d", minute / 60, minute % 60);
    p.text(322, 30, time, 18, paper, 1);
    p.text(32, 60, "RUNNING AT 1X   /   F3 TO CLOSE", 9, dim);
    p.box(solarTrack.x, 90, solarTrack.w, 6, {.12, .24, .45, 1});
    p.box(solarTrack.x + solarTrack.w / 4, 90, solarTrack.w / 2, 6, amber);
    for (int i = 0; i <= 4; ++i)
        p.box(solarTrack.x + i * solarTrack.w / 4 - .5, 86, 1, 14, dim);
    double x = solarTrack.x + solarTrack.w * clock.hour / 24;
    p.plate(x - 4, 81, 8, 24, 2, paper);
    constexpr const char *labels[] = {"DAWN", "NOON", "DUSK", "NIGHT"};
    for (int i = 0; i < 4; ++i)
        button(solarPreset(i), labels[i], !clock.cycling && clock.hour == presetHours[i]);
    button(cycleButton, clock.cycling ? "STOP CYCLE" : "CYCLE / 60 SEC", clock.cycling);
    button(defaultButton, "DEFAULT");
    if (s.body == moon) {
        button(glassesKey, "AR GLASSES", s.glasses);
    } else {
        p.text(32, 209, "WEATHER", 10, mint);
        constexpr const char *weather[] = {"CLEAR", "DYNAMIC", "RAIN", "FOG"};
        for (int i = 0; i <= int(Weather::Fog); ++i) button(weatherPreset(i), weather[i], s.weather == Weather(i));
        p.text(32, 277, "WIND", 10, mint);
        char speed[20];
        std::snprintf(speed, sizeof speed, "%.1f M/S", length(s.windVelocity));
        p.text(322, 277, speed, 10, paper, 1);
        constexpr const char *winds[] = {"CALM", "BREEZE", "WINDY", "GALE"};
        for (int i = 0; i <= int(Wind::Gale); ++i) button(windPreset(i), winds[i], s.wind == Wind(i));
    }
}

// The warehouse sign uses its own sensors even with the cable disconnected.
static void dockSign(Canvas &p, const Scene &s) {
    const auto &a = s.dock.approach;
    p.box(970, 992, 304, 84, black);
    p.box(975, 997, 294, 74, lcd);
    if (s.ground.bridges[s.depot].stroke) {
        p.text(1122, 1004, s.dock.status, 23, mint, .5);
        p.text(1122, 1043, fmt("BRIDGE %.0f KPA", DockView::bridgeKPa), 19, paper, .5);
    } else if (a.contact) {
        p.text(1122, 1004, "CONTACT", 23, mint, .5);
        p.text(1122, 1043, "BRIDGE STOWED", 16, paper, .5);
    } else {
        p.text(1122, 1004, s.depot == NorthRidge ? "NORTH RIDGE" : "CENTRAL  04", 20, paper, .5);
        p.text(1122, 1043, fmt("GAP %+.1f M", a.gap), 18, amber, .5);
    }
}

// Artwork for the inclined overhead and the weatherproof switches by the sill.
static void departurePanels(Canvas &p, const Scene &s) {
    const auto &g = s.ground;
    const auto &dock = s.dock;
    const char *names[] = {"HATCH","AIRSTAIR","PARK","ORBIT","THRUST"};
    // Screen-printed plates below the forklift instruments on the sheet.
    p.ox = 1648;
    p.oy = 620;
    p.box(0,0,320,232,rubber);
    p.text(189,15,"HATCH",14,paper,.5);
    p.text(276,15,"STAIR",14,paper,.5);
    p.line(8,44,312,44,metal,3);
    p.line(233,10,233,221,metal,2);
    p.text(13,68,"CLOSED",18,paper);
    p.text(13,126,"LOCKED",18,paper);
    p.text(13,184,"SEAL FAULT",15,amber);
    p.oy = 860;
    p.box(0,0,212,212,rubber);
    p.text(151,12,"LOCK",16,paper,.5);
    p.text(135,183,"UNLOCK",14,paper,.5);
    for (int i=0; i<=8; ++i) {
        double a = i * 7.5 * rad;
        p.line(53+129*std::cos(a),53+129*std::sin(a),
               53+138*std::cos(a),53+138*std::sin(a),i%3 ? metal : paper,3);
    }
    p.ox = 0;
    p.oy = 720;
    // Printed legends, independent of the actuator position.
    const char *actions[] = {"OPEN", "SHUT"};
    for (int i = 1; i < 3; ++i) {
        double y = 90 * i;
        p.box(980,y,180,90,black);
        p.text(1070,y+6,names[i-1],18,paper,.5);
        for (int j = 0; j < 2; ++j)
            p.text(1025+90*j,y+47,actions[j],19,paper,.5);
    }
    p.box(980,0,180,88,black);
    // The BAY video comes over the connector. The ship still has its own
    // survey measurements and door switches when the cable is out of reach.
    if (!dock.approach.contact) {
        p.text(1070,8,"BAY / NO LINK",12,paper,.5);
        if (s.hud.surface == SurfacePage::Coupling || s.hud.surface == SurfacePage::Lane) {
            p.text(1070,28,fmt("GAP  %+.2f M",dock.approach.gap),11,paper,.5);
            p.text(1070,47,fmt("SILL %+.2f M",dock.approach.offset),11,paper,.5);
            p.text(1070,66,fmt("YAW  %+.1f DEG",dock.approach.yaw/rad),11,paper,.5);
        }
    } else {
        p.text(1070,70,dock.monitor,11,paper,.5);
    }
    const char *keys[] = {"HOLD", "REAR", "BAY", "DOCK"};
    for (int i = 0; i < 4; ++i) {
        double y = 8 + 50*i;
        p.box(1168,y,104,48,i == 3 ? Color{.62,.22,.035,1} : metal);
        p.box(1185,y+4,70,5,rubber);
        p.text(1220,y+18,keys[i],17,paper,.5);
    }
    if (s.warehouseView && !s.bayWithCockpit) {
        p.oy = 0;
        return;
    }

    // Six light switches share a rail with the three guarded service rockers.
    p.box(0,0,960,210,rubber);
    auto section = [&](int x,int width,const char *name) {
        p.plate(x+2,3,width-4,204,8,metal);
        p.text(x+width/2,14,name,14,paper,.5);
        p.line(x+14,36,x+width-14,36,edge,2);
        for (int dx : {15,width-15}) screw(p,x+dx,18);
    };
    section(0,300,"01   WORK LIGHTS");
    section(300,300,"02   SIGNALS");
    section(600,360,"03   SERVICES");
    const char *lamps[] = {"HEAD","FLOOD","HAZ","NAV","BCN","STRB"};
    bool lit[] = {s.headlights,s.floods,s.amberFlash,s.nav,s.redFlash,s.whiteFlash};
    const Color lenses[] = {paper,paper,amber,mint,alarm,paper};
    for (int i=0; i<6; ++i) {
        int x = 50 + 100*i;
        p.text(x,47,lamps[i],14,paper,.5);
        p.plate(x-28,73,56,56,11,rubber);
        p.plate(x-21,80,42,42,10,edge);
        p.plate(x-22,148,44,13,4,black);
        p.box(x-18,151,36,7,lit[i] ? lenses[i] : rubber);
    }
    p.text(150,179,"LANDING   /   APRON",11,dim,.5);
    p.text(450,179,"POSITION   /   ANTI COLL",11,dim,.5);
    const std::string_view states[] = {g.parking ? "SET" : "FREE",
        s.station.display || s.station.mode == Capture::Armed ? s.station.status : "FREE",
        attached(s.station.mode) ? "INHIBIT" : g.engines ? "ARMED" : "SAFE"};
    for (int i=0; i<3; ++i) {
        double x = overheadX(i+1);
        p.text(x,46,names[i+2],14,paper,.5);
        p.plate(x-36,66,72,66,5,black);
        p.box(x-45,140,90,25,black);
        if (s.bus) {
            auto lock = i==0 ? s.hud.engines.parkLock : i==2 ? s.hud.engines.thrustLock : std::string_view{};
            if (lock.empty()) p.text(x,146,states[i],12,mint,.5);
            else p.text(x,147,lock,10,amber,.5);
        }
    }
    if (s.bus) {
        p.text(660,179,stickModes[int(s.steering)],12,mint,.5);
        if (s.station.display)
            p.text(840,179,fmt("L%02.0f  /  ORBIT",s.station.number),12,paper,.5);
        else if (dock.approach.contact)
            p.text(840,179,fmt("GAP  %.0f KPA",dock.gapKPa),12,amber,.5);
        else p.text(840,179,fmt("%.1f KM/H",3.6*std::abs(g.gear.speed)),12,mint,.5);
    }
    // The starter and trip button spring back. The other handles latch.
    p.oy = 935;
    p.plate(0,0,760,142,8,rubber);
    const char *masters[] = {"BATT","FEED","COOL","HOLD START","STOP","AVION"};
    const auto &e = s.power;
    for (int i=0; i<6; ++i) {
        double x = 380 + (i-2.5)*123;
        p.plate(x-59,3,118,136,5,metal);
        p.text(x,11,masters[i],i==3 ? 11 : 15,i==3 ? amber : paper,.5);
        p.plate(x-51,106,102,26,3,black);
        if (!s.bus) continue;
        std::string label;
        switch(i) {
        case 0: label = s.onBattery ? "BATT 28V" : "CELL 28V"; break;
        case 1: label = s.fuelAvailable ? fmt("%.1f BAR",4.*e.pressure/primeTicks) : "NO FUEL"; break;
        case 2: label = fmt("%.0f L/M",40.*e.flow/flowTicks); break;
        case 3: label = e.starter == startTicks ? "RUN" : fmt("%.0f %%",100.*e.starter/startTicks); break;
        case 4: label = fmt("%.1f A",s.busAmps); break;
        case 5: label = e.avionics ? "ON" : "OFF"; break;
        }
        bool low = (i==1 && e.pressure<primeTicks*3/4) || (i==2 && e.flow<flowTicks*3/4);
        p.text(x,113,label,12,low || (i==0 && s.onBattery) ? amber : mint,.5);
    }
    for (double x : {9.,751.}) for (double y : {13.,129.}) screw(p,x,y);
    p.oy = 0;
}

void helpColumn(Canvas &p, double x, const HelpColumn &column, bool compact) {
    p.text(x, 197, column.heading, 14, amber);
    double y = 237;
    for (auto row : column.rows) {
        p.line(x, y - 14, x + 439, y - 14, metal, 1);
        p.text(x, y, row.control, 12, mint);
        p.text(x + 172, y, row.action, 13, paper);
        y += compact ? 39 : 43;
    }
}

void help(Canvas &p, const HelpPage &page) {
    p.box(134, 91, 1012, 538, { .014, .029, .042, 1 });
    p.box(134, 91, 1012, 4, amber);
    p.text(174, 126, page.title, 20, paper);
    p.plate(915, 118, 191, 36, 5, rubber);
    p.text(1010, 130, "F1 / ESC  CLOSE", 12, mint, .5);
    p.line(174, 172, 1106, 172, edge);
    bool compact = !page.note.empty();
    p.line(640, 197, 640, compact ? 493 : 521, metal);
    helpColumn(p, 174, page.left, compact);
    helpColumn(p, 667, page.right, compact);
    if (compact) p.text(174, page.detail.empty() ? 518 : 502, page.note, 11, amber);
    if (!page.detail.empty()) p.text(174, 527, page.detail, 11, dim);
    p.box(134, 554, 1012, 75, rubber);
    int x = 174;
    for (Binding item : {page.utility, {"ESC", "PAUSE"}, {"F3", "DEV MENU"}, {"F5", "NEW RUN"}}) {
        p.text(x, 585, item.control, 13, mint);
        p.text(x + 54, 585, item.action, 13, paper);
        x += 248;
    }
}

void menus(Canvas &p, const Overlay &ui, double w, double h) {
    p.ox = p.oy = 0;
    const bool demos = ui.screen == Screen::Demos;
    const auto first = menuButton(ui.screen, 0, w, h);
    const double left = first.x;
    if (titleScreen(ui.screen)) {
        Color shade{.012, .028, .046, .96}, clear{.012, .028, .046, 0};
        double x = left + first.w - 45;
        p.box(0, 0, x, h, shade);
        p.quad(p.point(x, 0, shade), p.point(x+260, 0, clear),
               p.point(x+260, h, clear), p.point(x, h, shade));
        const double top = first.y - (demos ? 128 : 112);
        p.text(left, top, "DOCK & STOCK", demos ? 36 : 32, paper);
        for (int i = 0; i < 3; ++i)
            p.line(left+3+9*i, top+64, left+8+9*i, top+54, amber, 4);
        p.text(left+40, top+54, "PRE-PRE-PRE-ALPHA", 10, amber);
        p.line(left+224, top+59, left+first.w, top+59, hair, 1);
        if (ui.screen == Screen::Starting) {
            const auto &scenario = scenarios[ui.selection];
            p.box(left, first.y, first.w, 122, black);
            p.box(left, first.y, 4, 122, amber);
            p.text(left+18, first.y+17, "LOADING...", 12, amber);
            p.text(left+18, first.y+49, scenario.name, 15, paper);
            p.text(left+18, first.y+87, scenario.location, 11, dim);
            return;
        }
        if (demos) p.text(left, top+93, "DEMO / TEST", 16, paper);
    } else {
        p.box(0, 0, w, h, {0, .012, .024, .62});
        p.box(left-36, first.y-88, first.w+72, 264, black);
        p.box(left-36, first.y-88, first.w+72, 3, amber);
        p.text(left, first.y-55, "PAUSED", 22, paper);
        p.text(left+first.w, first.y-49, "ESC / RESUME", 10, dim, 1);
        p.text(w/2, first.y+135, "EXITING DISCARDS THIS SESSION", 10, amber, .5);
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
            p.box(x, y, bw, bh, ui.pressed == i ? orange : amber);
        else if (scenario)
            p.line(x, y+bh, x+bw, y+bh, {.37, .48, .53, .45}, 1);
        else if (!shortcut) {
            p.box(x, y, bw, bh, rubber);
            p.box(x, y, 3, bh, primary ? amber : edge);
        }
        if (shortcut) {
            for (int j = 0; j < 4; ++j)
                p.box(x+10+8*(j%2), cy-7+8*(j/2), 6, 6, ink);
            p.text(x+34, cy-5, "DEMO / TEST", 10, ink);
        } else if (scenario) {
            const auto &item = scenarios[i+1];
            p.text(x+15, cy-6, item.name, 12.5, ink);
            p.text(x+bw-38, cy-5, item.location, 10, selected ? black : dim, 1);
        } else if (ui.screen == Screen::Title) {
            p.text(x+18, cy-8, primary ? "NEW GAME" : "EXIT", 16, ink);
        } else {
            const char *label = demos ? "BACK" : primary ? "RESUME" : "EXIT TO MAIN MENU";
            p.text(x+15, cy-6.5, label, 13, ink);
        }
        if (selected || primary) {
            double dx = demos && i == backButton ? -5 : 5;
            p.line(x+bw-19, cy-5, x+bw-19+dx, cy, ink, 2);
            p.line(x+bw-19+dx, cy, x+bw-19, cy+5, ink, 2);
        }
    }
}
} // namespace

std::vector<SDL_Vertex> loadingPanel(LoadStage stage, int width, int height) {
    constexpr std::string_view labels[] = {
        "DISPLAYS", "TERRAIN AND SKY", "VEHICLES", "WAREHOUSE", "WORLD DATA", "AUDIO", "FIRST FRAME"};
    constexpr int count = int(std::size(labels));
    static_assert(int(LoadStage::FirstFrame) + 1 == count);
    float scale = panelScale(width, height);
    Canvas p{{}, scale, width / (2 * scale), height / (2 * scale)};
    p.box(-p.ox, -p.oy, width / scale, height / scale, {6.f/255, 15.f/255, 21.f/255, 1});
    p.text(0, -69, "DOCK & STOCK", 36, paper, .5);
    for (int i = 0; i < count; ++i) {
        Color colour = i < int(stage) ? mint : i == int(stage) ? amber : Color{.13,.21,.24,1};
        p.box(-208 + 60*i, 0, 56, 8, colour);
    }
    p.text(-208, 34, "LOADING", 14, amber);
    p.text(208, 34, labels[int(stage)], 14, dim, 1);
    return std::move(p.v);
}

// Draw the printed faces and live readings into one texture in instrument coordinates.
std::vector<SDL_Vertex> instrumentFaces(const Scene &s) {
    Canvas p{{}, faceScale};
    p.v.reserve(46000);
    if (s.wash.active) {
        cabinetLabels(p,s);
        return std::move(p.v);
    }
    if (s.school.desktop()) {
        school::display(p,s);
        return std::move(p.v);
    }
    if (s.district.active) {
        concourseSigns(p,s);
        if (s.berthEye.z>72) school::display(p,s);
        return std::move(p.v);
    }
    if (s.liftCameras) {
        liftCab(p, s);
        if (s.warehouseView && !s.bayWithCockpit) phoneDock(p, s.phone, s.phoneDocked);
    }
    const bool floorOnly = s.warehouseView && !s.bayWithCockpit;
    if (s.camera == View::Cab && !floorOnly) flightDeck(p, s);
    if (s.warehouseView || s.camera == View::Cab) departurePanels(p,s);
    if (s.body == moon && (!floorOnly || s.ground.place == Place::Foot)) dockSign(p, s);
    if (s.warehouseView || s.lookingIntoBay) stationery(p, s);
    if (floorOnly) {
        // The idle training terminal uses the unused overhead panel strip.
        p.box(0,720,480,270,black);
        p.text(240,767,"VECTOR SCHOOL",31,mint,.5);
        p.text(240,824,"F   T   C   B   A",19,paper,.5);
        p.box(94,888,292,54,mint);
        p.text(240,905,"TOUCH TO START",19,black,.5);
        p.box(0,996,600,82,amber);
        p.text(300,1020,"OPERATOR TRAINING",32,black,.5);
    }
    return std::move(p.v);
}

std::vector<SDL_Vertex> prepareHud(const Scene &s, Overlay ui, int width, int height) {
    if (ui.hideHud || (s.school.desktop() && ui.screen == Screen::Play)) return {};
    const float scale = panelScale(width, height);
    const double w = width / scale, h = height / scale;
    Canvas p{{}, scale, w * .5 - 640, h * .5 - 360};
    if (titleScreen(ui.screen)) {
        menus(p, ui, w, h);
        return std::move(p.v);
    }
    if (s.school.live() && ui.screen == Screen::Play) {
        p.ox = p.oy = 0;
        school::instruments(p, s, w, h);
        return std::move(p.v);
    }
    if (s.player.phoneRaise > 0) {
        auto centre = handsetOffset(s.player.phoneRaise, s.player.phoneAside);
        p.box(-p.ox, -p.oy, w, h, {0, 0, 0, float((.18 - .15 * s.player.phoneAside) * s.player.phoneRaise)});
        p.ox += 470 + centre.x;
        p.oy += 32 + centre.y;
        handset(p, s.phone);
        // Only the gloved thumb wraps over the protective rim.
        p.line(-24, 507, 1, 438, black, 35);
        p.line(-24, 506, 0, 438, metal, 27);
        p.plate(-16, 410, 31, 58, 11, rubber);
        for (int i=0; i<3; ++i) p.line(-11, 434 + i*6, 9, 437 + i*6, metal, 3);
    }
    if (!s.wash.active && ui.screen == Screen::Play) {
        p.ox = 0;
        p.oy = h - 53;
        if (s.phone.held) {
            p.plate(16,-6,201,43,6,black);
            p.plate(23,0,31,31,4,amber);
            p.text(39,8,"T",15,black,.5);
            p.text(66,9,s.ground.place == Place::Foot ? "HIDE PHONE" : "DOCK PHONE",14,paper);
        } else {
            p.plate(16, 0, 62, 37, 6, glass);
            p.text(27, 13, "T", 12, paper);
            p.plate(50, 7, 15, 24, 2, paper);
            p.box(52, 10, 11, 16, black);
            p.box(56, 27, 3, 2, black);
        }
    }
    if (ui.screen == Screen::Play) {
        p.ox = s.wash.active ? 16 : s.phone.held ? 223 : 84;
        p.oy = h - 53;
        p.plate(0, 0, 98, 37, 6, glass);
        p.text(12, 13, "F1", 11, paper);
        p.text(43, 13, "HELP", 11, dim);
    }
    if (s.visionLoss > 0) tunnelVision(p, w, h, s.visionLoss);
    if (s.crashFade > 0) {
        p.ox = p.oy = 0;
        p.box(0, 0, w, h, {0, 0, 0, float(s.crashFade)});
    }
    if (ui.dev && ui.screen == Screen::Play) developerMenu(p, s, w);
    p.ox = w * .5 - 640;
    p.oy = h * .5 - 360;
    if (ui.screen == Screen::Help) help(p, helpPage(s));
    else if (ui.screen == Screen::Pause) menus(p, ui, w, h);
    return std::move(p.v);
}
