#include "prepare.hpp"
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"Maintenance line %d: %s\n",__LINE__,#x); std::exit(1); } } while (false)

namespace {
void run(State *s, int ticks, Controls c = {}) {
    while (ticks-- > 0) *s = update(*s, c);
}

Touch pick(const State &s, Vec point) {
    auto view = prepare(s);
    auto delta = vec_sub(point, view.eye);
    double scale = .64 * dot(delta, view.viewForward);
    double x = dot(delta, view.viewRight)/scale;
    double y = dot(delta, view.viewUp)/scale;
    CHECK(std::abs(x)<1.77 && std::abs(y)<1.);
    return serviceHit(s,x,y);
}

void click(State *s, Vec point, Tool expected, int i = 0) {
    auto hit = pick(*s,point);
    CHECK(hit.tool == expected && hit.index == i);
    *s = update(*s, {.serviceTouches = {hit}});
}

void serviceVisit() {
    auto s = maintenanceStart();
    auto before = s;
    auto panel = prepare(s);
    CHECK(panel.oil[0].lowPressure && panel.oil[0].restriction && !panel.oil[1].lowPressure);
    s = update(s,{.serviceBay = true});
    CHECK(s.wash.hands && s.wash.active);
    Vec p = cabinet(0);
    Vec latch = vec_add(p, Vec{0,-.278,.151}), refill = vec_add(p, Vec{-.313,-.015,.10});
    Vec filter = vec_add(p, Vec{-.045,-.015,.093}), test = vec_add(p, Vec{.373,-.015,.09});
    auto old = s.maintenance.loops[0].filter;
    CHECK(pick(s,filter).tool == Tool::None);
    click(&s,latch,Tool::Cover);
    run(&s,coverTicks);
    click(&s,test,Tool::Test);
    CHECK(prepare(s).oil[0].bar == panel.oil[0].bar);
    run(&s,600);
    CHECK(prepare(s).oil[0].bar == 0);
    click(&s,filter,Tool::Filter);
    CHECK(s.maintenance.hand == old && !s.maintenance.loops[0].filter);
    click(&s,test,Tool::Test);
    run(&s,120);
    CHECK(s.maintenance.loops[0].litres < .4);
    CHECK(prepare(s).oil[0].lowPressure);
    s = update(s,{.panY = 282});
    Vec tray = vec_add(s.wash.platform, Vec{0,1.001,trayZ+.04});
    click(&s,vec_sub(tray, vec_scale(right, .12)),Tool::RackPump);
    CHECK(s.maintenance.hand == old); // A pump socket cannot take a filter.
    click(&s,vec_sub(tray, vec_scale(right, .36)),Tool::RackFilter);
    CHECK(s.maintenance.rack[0] == old && s.maintenance.hand->hours == 0);
    s = update(s,{.panY = -282});
    click(&s,filter,Tool::Filter);
    CHECK(!s.maintenance.hand && s.maintenance.loops[0].filter->hours == 0);
    CHECK(!prepare(s).oil[0].restriction);
    for (int j=0; j<8; ++j) {
        click(&s,refill,Tool::Fill);
        run(&s,24);
    }
    CHECK(s.maintenance.loops[0].litres == sumpLitres);
    click(&s,test,Tool::Test);
    CHECK(prepare(s).oil[0].bar > 3.9);
    click(&s,latch,Tool::Cover);
    s = update(s,{.serviceBay = true});
    CHECK(prepare(s).oil[0].open);
    run(&s,coverTicks);
    CHECK(!prepare(s).oil[0].open && !prepare(s).oil[0].lowPressure);
    CHECK(s.maintenance.loops[0].hours == before.maintenance.loops[0].hours);
    CHECK(s.maintenance.loops[0].pump == before.maintenance.loops[0].pump);
    CHECK(s.ship == before.ship && s.phone == before.phone && s.fuelKg == before.fuelKg);
    CHECK(prepare(before) == panel);
    s = update(s,{.serviceBay = true});
    CHECK(s.maintenance.rack[0] == old);
    run(&s,123,{.thrustAxes = right});
    run(&s,100);
    CHECK(std::abs(s.wash.platform.x-cabinet(1).x)<.2);
    click(&s,vec_add(cabinet(1), Vec{0,-.278,.151}),Tool::Cover,1);
    run(&s,coverTicks);
    click(&s,vec_add(cabinet(1), Vec{.208,-.015,.093}),Tool::Pump,1);
    CHECK(!s.maintenance.loops[1].pump);
    s = update(s,{.serviceBay = true});
    CHECK(prepare(s).oil[1].open && prepare(s).oil[1].lowPressure);
    CHECK(!prepare(s).oil[0].lowPressure);
}

void wear() {
    OilLoop gentle{}, hard{};
    for (int i=0; i<36001; ++i) {
        circulate(&gentle,.18,true,1.);
        circulate(&hard,powerLimit(hard),true,1.);
    }
    std::printf("Light duty %.3f h, sustained full request %.3f h, pump wear %.3f, pressure %.2f bar\n",
                gentle.hours, hard.hours, hard.pump->wear, readOil(hard,true).bar);
    CHECK(gentle.hours > inspectionHours && hard.hours > 0 && hard.hours <= gentle.hours);
    CHECK(gentle.filter->wear < hard.filter->wear && gentle.litres > hard.litres);
    CHECK(powerLimit(gentle) == 1 && !readOil(gentle,true).seized);
    CHECK(powerLimit(hard) < 1);
    CHECK(hard.hours == gentle.hours || readOil(hard,true).seized);
    // The clock is a maintenance record, not a failure trigger.
    OilLoop fresh{};
    fresh.hours = fresh.filter->hours = fresh.pump->hours = inspectionHours;
    CHECK(powerLimit(fresh) == 1 && !readOil(fresh,true).lowPressure);
    OilLoop hot{};
    hot.litres = .22;
    for (int i=0; i<120*45; ++i) circulate(&hot,powerLimit(hot),true,dt);
    CHECK(readOil(hot,true).hot);
    double damage = hot.pump->wear;
    circulate(&hot,0,false,300);
    CHECK(!readOil(hot,false).hot && hot.pump->wear == damage);
    hot.litres = 0;
    for (int i=0; i<120*200; ++i) circulate(&hot,powerLimit(hot),true,dt);
    CHECK(readOil(hot,true).seized && powerLimit(hot) == 0);
    hot.litres = sumpLitres;
    CHECK(powerLimit(hot) == 0);
}

void deliveredThrust() {
    auto normal = dispatch();
    normal.phase = Phase::Flying;
    normal.position.y += 1000;
    normal.throttle = normal.actualThrottle = 1;
    auto broken = normal;
    broken.maintenance.loops[0].pump.reset();
    run(&broken,120,{forward});
    run(&normal,120,{forward});
    CHECK(broken.output.main == 0 && broken.fuelKg > normal.fuelKg);
    CHECK(!prepare(broken).hud.director->reverseAvailable);
    CHECK(normal.maintenance.loops[0].hours > 0 && broken.maintenance.loops[0].hours == 0);
    CHECK(normal.maintenance.loops[1].hours == 0);
    broken.velocity = vec_scale(up, -2);
    CHECK(prepare(broken).hud.stop && prepare(broken).hud.canLift);
    broken.maintenance.loops[1].pump.reset();
    CHECK(!prepare(broken).hud.stop && !prepare(broken).hud.canLift);
    run(&broken,120,{right});
    CHECK(broken.output.jets.x == 1 && broken.output.lift == 0);
}
} // namespace

int main() {
    serviceVisit();
    wear();
    deliveredThrust();
}
