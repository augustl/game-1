#include "freight.hpp"
#include "ground.hpp"
#include <algorithm>

namespace {
bool reads(Vec eye, Vec ray, Vec centre, double width, double height, double reach) {
    if (ray.z > -.12 || eye.z <= centre.z) return false;
    const double travel = (centre.z - eye.z) / ray.z;
    Vec hit = vec_sub(vec_add(eye, vec_scale(ray, travel)), centre);
    return travel <= reach && std::abs(hit.x) < width && std::abs(hit.y) < height;
}

bool clipSlab(double *near, double *far, double start, double delta, double radius) {
    if (std::abs(delta) < 1e-7) return std::abs(start) <= radius;
    double lo = (-radius - start) / delta, hi = (radius - start) / delta;
    *near = std::max(*near, std::min(lo, hi));
    *far = std::min(*far, std::max(lo, hi));
    return *near < *far;
}

// Test the sight line to a document in the local frame of each obstruction.
bool obscures(Vec eye, Vec end, Vec centre, Vec half, double angle) {
    auto local = turn(vec_scale(up, angle));
    Vec a = rotate(local, vec_sub(eye, centre)), v = rotate(local, vec_sub(end, eye));
    double near = 0, far = .999;

    return clipSlab(&near, &far, a.x, v.x, half.x) && clipSlab(&near, &far, a.y, v.y, half.y) && clipSlab(&near, &far, a.z, v.z, half.z);
}

bool clearView(const Warehouse &w, Depot site, Vec eye, Vec end) {
    for (double side : {-1.,1.}) {
        constexpr double span = binSpacing*binsPerRow;
        Vec beam{side*rowX,shelfHeight-.07,uprightZ(0)+span*.5};
        if (obscures(eye,end,beam,{.85,.07,span*.5},0)) return false;
        for (int i=0; i<=binsPerRow; ++i)
            if (obscures(eye,end,{side*rowX,2,uprightZ(i)},{.93,2,.08},0)) return false;
    }
    for (auto *lift : {&w.lifts[size_t(site)],parkedLift(w, site)}) {
        if (!lift) continue;
        auto pose = liftPose(*lift);
        if (obscures(inversePoint(pose, eye),inversePoint(pose, end),vec_add(lift->truck.position, vec_scale(up, 1.25)),
                     {.88,1.25,1.14},lift->truck.heading)) return false;
    }
    for (const auto &p : w.pallets) {
        if (!present(p, site)) continue;
        auto pose = p.support == Support::Forks ? liftPose(palletCarrier(w, p)) : LiftPose{};
        if (obscures(inversePoint(pose, eye),inversePoint(pose, end), vec_add(p.position, vec_scale(up, .8)), {.97, .8, .68}, p.angle))
            return false;
    }
    return true;
}

bool reserved(const Shift &shift, std::string_view waybill) {
    if (shift.order && shift.order->waybill == waybill) return true;
    for (const auto &order : shift.offers)
        if (order && order->waybill == waybill) return true;
    return false;
}

// Receiving exchanges the contents and freight slip in place. The next
// contract has its own number. The driver keeps the signed order until
// they choose another job, even if they leave the case behind.
void postExchange(State *s, const WorkOrder &received) {
    const int slot = int(received.item) - 1;
    const Depot from = received.target;
    const Depot to = from == Depot::Central ? Depot::NorthRidge : Depot::Central;
    auto next = *s->content.offers[slot];
    next.origin = depots[size_t(from)].waybillName;
    next.destination = depots[size_t(to)].waybillName;
    next.pad = depots[size_t(to)].padLabel;
    next.target = to;
    if (from == Depot::Central && !next.returnCargo.empty()) next.cargo = next.returnCargo;
    do {
        auto serial = std::to_string(s->nextWaybill++);
        next.waybill = "RT-" + serial;
        next.flightOrder = "FL-RT" + serial;
        next.shipment = "SH-R" + serial;
    } while (reserved(s->content, next.waybill));
    s->consignments[slot] = std::move(next);
    s->phone.offers[slot] = s->consignments[slot];
}

void sign(State *s, Depot site) {
    auto &p = s->phone;
    auto &job = *p.order;
    // The desk shares its listings on contact, even without a delivery.
    if (site == Depot::NorthRidge) p.offers = s->consignments;
    p.scanCode = clerk(site);
    if (paid(p)) p.notice = "ALREADY PAID";
    else if (job.target != site) p.notice = "WRONG DEPOT";
    else if (!p.verified) p.notice = "SCAN FREIGHT FIRST";
    else {
        if (job.item == Item::Samples) {
            const auto &counter = s->bay.counters[size_t(site)];
            if ((site == Depot::Central ? counter.tray : counter.shelf[1]) != 1) {
                p.notice = "CHECK " + std::string(dropBin(job));
                return;
            }
        } else {
            const auto &load = s->bay.pallets[int(job.item)];
            const bool ridgeExchange = job.item == Item::Valve && site == Depot::NorthRidge;
            auto offset = vec_sub(load.position, (ridgeExchange ? outbound : inbound));
            if (load.site != site || load.support != Support::Floor ||
                std::abs(offset.x) > .85 || std::abs(offset.z) > .85) {
                p.notice = "CHECK BIN " + std::string(dropBin(job));
                return;
            }
        }
        if (job.item != Item::Pump) postExchange(s, job);
        else {
            p.dispatch.reset();
            s->job = Job::Arrived;
        }
        p.signedReceipt = true;
        const int bonus = pickupBonus(p);
        p.balance += job.credits + bonus;
        ++p.deliveries;
        std::move_backward(p.recent.begin(), p.recent.end()-1, p.recent.end());
        p.recent[0] = {p.order, bonus};
        p.page = PhonePage::Job;
        p.notice.clear();
    }
}

bool sees(const Warehouse &w, Depot site, Vec eye, Vec ray, Vec centre, double width, double height) {
    return reads(eye, ray, centre, width, height, 3.) && clearView(w, site, eye, centre);
}

void document(State *s, Item item) {
    auto &p = s->phone;
    const auto &order = item == Item::Pump ? s->content.order : s->consignments[int(item) - 1];
    p.scanCode = order ? order->waybill : "STOCK";
    if (!order || order->waybill != p.order->waybill) p.notice = "WRONG CONSIGNMENT";
    else {
        p.notice = "MATCH / " + p.order->cargo;
        p.verified = true;
    }
}

void scan(State *s) {
    auto &p = s->phone;
    p.scanCode.clear();
    p.notice = "NO CODE IN VIEW";
    if (s->ground.place != Place::Foot) {
        p.notice = "SCAN ON FOOT";
        return;
    }
    const auto site = nearestDepot(s->position);
    const auto &w = s->bay;
    Vec eye = vec_add(s->ground.feet, vec_scale(up, 1.65));
    Vec ray = rotate((compose(turn(vec_scale(up, -s->cabLook.x)), turn(vec_scale(right, -s->cabLook.y)))), forward);

    if (sees(w, site, eye, ray, badge, .29, .20)) {
        sign(s, site);
        return;
    }

    for (int i = 0; i < int(w.pallets.size()); ++i) {
        const auto &load = w.pallets[i];
        if (!present(load, site)) continue;
        if (load.support == Support::Ship && s->ground.shutter.travel < doorTime) continue;
        auto pose = load.support == Support::Forks ? liftPose(palletCarrier(w, load)) : LiftPose{};
        auto attitude = compose(pose.turn, turn(vec_scale(up, -load.angle)));
        auto local = Rotation{attitude.w, vec_scale(attitude.v, -1)};
        Vec base = transformPoint(pose, load.position);
        for (double side : {-1., 1.}) {
            Vec centre{0, 1.02, side * .725};
            if (reads(vec_scale(rotate(local, vec_sub(eye, base)), side), vec_scale(rotate(local, ray), side),
                      vec_scale(centre, side), .34, .235, 3.) &&
                clearView(w, site, eye, vec_add(base, rotate(attitude, centre)))) {
                if (load.tag) {
                    p.scanCode = load.tag->code;
                    p.notice = load.tag->description;
                } else document(s, i == 0 ? Item::Pump : Item::Valve);
                return;
            }
        }
    }
    const auto &counter = w.counters[size_t(site)];
    for (int i = 0; i <= 3; ++i) {
        const int id = i == 3 ? counter.tray : counter.shelf[i];
        const Vec pos = i == 3 ? tray : shelf(i);
        if (id < 0 || !sees(w, site, eye, ray, vec_add(pos, Vec{0,0,.20}), .26, .16)) continue;
        if (id == 1) document(s, Item::Samples);
        else {
            p.scanCode = otherCartons[id == 0 ? 0 : 1];
            p.notice = "WRONG CONSIGNMENT";
        }
    }
}
bool withinReach(const Warehouse &w, Depot site, Vec eye, const Controls &c, Switch sw, Vec centre) {
    return c.clicks[size_t(sw)] && eye.z > centre.z && length(vec_sub(eye, centre)) < 2.4 &&
           clearView(w, site, eye, centre);
}

void moveCarton(Warehouse *w, int *slot) {
    if (!w->carriedCell && (*slot < 0 || w->carried < 0)) std::swap(w->carried, *slot);
}

} // namespace

Switch freightHit(Vec eye, Vec ray) {
    for (int i = 0; i < 3; ++i)
        if (reads(eye, ray, vec_add(shelf(i), Vec{0,0,.19}), .35, .25, 2.1)) return Switch(int(Switch::ShelfLeft) + i);
    if (reads(eye, ray, vec_add(tray, Vec{0,0,.19}), .36, .18, 2.1)) return Switch::Tray;
    if (ray.y < 0 && eye.z > tray.z) {
        const double t = (tray.y - cartonHalf.y - eye.y) / ray.y;
        Vec hit = vec_sub(vec_add(eye, vec_scale(ray, t)), tray);
        if (t > 0 && t <= 2.1 && std::abs(hit.x) < .36 && std::abs(hit.z) < .27) return Switch::Tray;
    }
    if (reads(eye, ray, cellSocket, .30, .39, 2.1)) return Switch::Socket;
    for (int i = 0; i < 2; ++i)
        if (reads(eye, ray, rack(i), .25, .43, 2.1)) return i ? Switch::RackRight : Switch::RackLeft;
    return Switch::None;
}

// The reel pays out to its stop. If the operator walks off or climbs
// into the cab, the plug falls from its last reachable point.
static void moveLeadsAt(State *s, Depot site) {
    auto &leads = s->bay.pools[size_t(site)].leads;
    for (int i : {0,1}) {
        if (!leads.loose[i]) continue;
        auto &end = *leads.loose[i];
        if (leads.hand == i) {
            Rotation gaze = compose(turn(vec_scale(up,-s->cabLook.x)),turn(vec_scale(right,-s->cabLook.y)));
            Vec grip = vec_add(vec_add(s->ground.feet,vec_scale(up,1.65)),rotate(gaze,plugGrip));
            if (s->ground.place == Place::Foot && site == nearestDepot(s->position) && length(vec_sub(grip,chargingPost(i))) <= cableReach) {
                end = grip;
                continue;
            }
            leads.hand = -1;
        }
        if (end.y <= plugFloor) continue;
        // Keep a dropped handle outside the pedestal foot and service
        // bench, including when the operator is leaning over the return socket.
        Vec offset = vec_sub(end,chargingPost(i));
        if (std::abs(offset.x)<.53 && std::abs(offset.z)<.55) {
            if (std::abs(offset.x)>std::abs(offset.z)) end.x = chargingPost(i).x + std::copysign(.53,offset.x);
            else end.z = chargingPost(i).z + std::copysign(.55,offset.z);
        }
        if (end.x > 5.4) end.z = std::min(end.z,19.26);
        leads.fallSpeed[i] += moon.surfaceG*dt;
        end.y = std::max(plugFloor,end.y-leads.fallSpeed[i]*dt);
        if (end.y == plugFloor) leads.fallSpeed[i] = 0;
        Vec cable = vec_sub(end,chargingPost(i));
        if (length(cable)>cableReach) {
            double scale = std::sqrt((cableReach*cableReach-cable.y*cable.y)/(cable.x*cable.x+cable.z*cable.z));
            end = vec_add(chargingPost(i),{cable.x*scale,cable.y,cable.z*scale});
        }
    }
}

void moveLeads(State *s) {
    for (Depot site : {Depot::Central,Depot::NorthRidge}) moveLeadsAt(s,site);
}

static void useLead(Warehouse *w, Depot site, Vec eye, const Clicks &clicks) {
    auto &pool = w->pools[size_t(site)];
    auto &leads = pool.leads;
    auto &a = w->lifts[size_t(site)], &b = *pool.spare;
    const int held = leads.hand;
    if (held >= 0) {
        if (clicks[size_t(Switch::DropPlug)]) {
            leads.hand = -1;
            return;
        }
        if (clicks[size_t(held ? Switch::ChargeRight : Switch::ChargeLeft)]) {
            if (length(vec_sub(eye,holster(held)))>2.25) return;
        } else {
            bool spare = clicks[size_t(Switch::SparePort)];
            if (!spare && !clicks[size_t(Switch::TruckPort)]) return;
            auto &lift = spare ? b : a;
            Vec port = chargePort(lift);
            Vec cable = vec_sub(chargingPost(held),port);
            if (connected(lift) || lift.truck.speed || lift.tip.angle || length(cable)>cableReach ||
                dot(cable,rearward(lift))<=0 || length(vec_sub(eye,port))>2.25 ||
                !clearView(*w,site,eye,port)) return;
            lift.charger = held;
        }
        leads.hand = -1;
        leads.loose[held].reset();
        return;
    }
    if (fullHands(*w)) return;
    for (int i : {0,1}) {
        if (!clicks[size_t(i ? Switch::ChargeRight : Switch::ChargeLeft)]) continue;
        Vec plug = plugPosition(i,leads,a,b);
        if (length(vec_sub(eye,plug))>2.25 || !clearView(*w,site,eye,plug)) return;
        if (a.charger == i) a.charger = -1;
        if (b.charger == i) b.charger = -1;
        leads.loose[i] = plug;
        leads.hand = i;
        leads.fallSpeed[i] = 0;
        return;
    }
}

void handleFreight(State *s, const Controls &c) {
    if (s->ground.place != Place::Foot || s->phone.held || !c.clicks.any() ||
        s->district.carried != Lunch::None) return;
    auto &w = s->bay;
    Depot site = nearestDepot(s->position);
    Vec eye = vec_add(s->ground.feet, vec_scale(up, 1.65));
    auto &pool = w.pools[size_t(site)];
    if (pool.spare && (pool.leads.hand >= 0 || c.clicks[size_t(Switch::ChargeLeft)] ||
                                c.clicks[size_t(Switch::ChargeRight)]))
        return useLead(&w,site,eye,c.clicks);
    if (parkedLift(w, site) && c.clicks[size_t(Switch::BoostCradle)]) {
        if (length(vec_sub(eye, boostCradle)) <= 2.25 && (w.carriedPack || !fullHands(w)))
            std::swap(pool.benchPack, w.carriedPack);
        return;
    }
    const bool spare = parkedLift(w, site) && c.clicks[size_t(Switch::SparePort)];
    if (spare || c.clicks[size_t(Switch::TruckPort)]) {
        auto &lift = spare ? *pool.spare : w.lifts[size_t(site)];
        Vec port = chargePort(lift);
        if (!lift.truck.speed && !lift.tip.angle && lift.charger < 0 &&
            length(vec_sub(eye, port)) <= 2.25 && clearView(w,site,eye,port) &&
            (w.carriedPack || !fullHands(w)))
            std::swap(lift.booster, w.carriedPack);
        return;
    }
    if (w.carriedPack) return;
    auto &counter = w.counters[size_t(site)];


    for (int i = 0; i < 3; ++i)
        if (withinReach(w, site, eye, c, Switch(int(Switch::ShelfLeft) + i), shelf(i))) return moveCarton(&w, &counter.shelf[i]);
    if (withinReach(w, site, eye, c, Switch::Tray, tray)) return moveCarton(&w, &counter.tray);
    if (w.carried >= 0) return;
    for (int i = 0; i < 2; ++i) {
        if (!withinReach(w, site, eye, c, i ? Switch::RackRight : Switch::RackLeft, rack(i))) continue;
        if (!counter.rack[i] || !w.carriedCell) std::swap(counter.rack[i], w.carriedCell);
        return;
    }
    if (withinReach(w, site, eye, c, Switch::Socket, cellSocket) && !s->ground.engines && atBerth(*s)) {
        if (w.socket && !w.carriedCell) {
            w.carriedCell = s->fuelKg;
            w.socket = false;
            s->power.starter = 0;
            s->ship.massKg -= s->fuelKg;
            s->fuelKg = 0;
        } else if (!w.socket && w.carriedCell) {
            s->fuelKg = *w.carriedCell;
            s->ship.massKg += s->fuelKg;
            w.carriedCell.reset();
            w.socket = true;
        }
    }
}

static void selectOrder(Phone *p, const std::optional<WorkOrder> &next, int bonus = 0) {
    if (!next) return;
    // Each exchange replaces its listing on signature. A fresh waybill
    // must never inherit a matched document from the previous run.
    if (p->order && !paid(*p)) p->parked[int(p->order->item)] = {p->verified, p->pickedUp, p->bonus};
    auto &progress = p->parked[int(next->item)];
    p->order = next;
    p->signedReceipt = false;
    p->verified = progress.verified;
    p->pickedUp = progress.pickedUp;
    p->bonus = bonus ? bonus : progress.bonus;
    progress = {};
    p->app = App::Wms;
    p->page = PhonePage::Job;
    p->notice.clear();
    p->scanCode.clear();
}

void usePhone(State *s, PhoneAction action) {
    auto &p = s->phone;
    if (p.startup < startupTicks) {
        if (action != PhoneAction::None || !p.held) p.startup = startupTicks;
        else if (++p.startup == wmsTapTick) action = PhoneAction::Wms;
    }
    // Installs, the clock and the network keep running with the phone put away.
    for (auto &account : p.accounts)
        if (account.downloaded && account.downloaded < installTicks) ++account.downloaded;
    if (p.timing) p.elapsed = (p.elapsed + 1) % (100 * 60 * 120);
    if (p.call && ++p.call->ticks >= contacts[p.call->contact].connectTicks + 30 * 120)
        p.call.reset();
    if (action == PhoneAction::Toggle) {
        p.held = !p.held;
        if (!p.held && p.page == PhonePage::Scanner) p.page = PhonePage::Job;
        return;
    }
    if (!p.held || action == PhoneAction::None) return;
    if (action == PhoneAction::Home) {
        if (scanning(p)) p.page = PhonePage::Job;
        p.app = App::Home;
        return;
    }
    if (p.app == App::Home) {
        if (action == PhoneAction::Stopwatch) p.timing = !p.timing;
        if (action == PhoneAction::ClearTime) p.elapsed = 0;
        if (action == PhoneAction::Wms) p.page = PhonePage::Gigs;
        for (size_t i = 0; i < launch.size(); ++i)
            if (action == launch[i] && installed(p, App(i))) p.app = App(i);
        return;
    }
    if (p.app == App::Dialler) {
        if (action == PhoneAction::HangUp) p.call.reset();
        for (int i = 0; i < int(contacts.size()); ++i)
            if (!p.call && action == contacts[i].dial) p.call = Call{i};
        return;
    }
    if (p.app == App::Store) {
        for (size_t i = 0; i < brokers.size(); ++i) {
            const auto &b = brokers[i];
            if (action == b.download && !p.accounts[i].downloaded) p.accounts[i].downloaded = 1;
            if (action == launch[size_t(b.app)] && installed(p,b.app)) p.app = b.app;
        }
        return;
    }
    for (size_t i = 0; i < brokers.size(); ++i) {
        const auto &b = brokers[i];
        if (p.app != b.app) continue;
        if (action != brokerAction(p,i)) return;
        if (action == PhoneAction::Register) p.accounts[i].member = true;
        if (action == PhoneAction::Book) selectOrder(&p, p.offers[b.offer], b.bonus);
        return;
    }
    if (p.app != App::Wms) return;
    if (action == PhoneAction::Gigs) p.page = PhonePage::Gigs;
    if (p.page == PhonePage::Gigs) {
        if (action == PhoneAction::ResumeDispatch) selectOrder(&p, p.dispatch);
        if (action == PhoneAction::AcceptPallet) selectOrder(&p, p.offers[0]);
        if (action == PhoneAction::AcceptParcel) selectOrder(&p, p.offers[1]);
        return;
    }
    if (action == PhoneAction::Job) p.page = PhonePage::Job;
    if (!p.order) return;
    if (action == PhoneAction::Scanner) {
        p.page = PhonePage::Scanner;
        p.notice = s->ground.place == Place::Foot ? "" : "SCAN ON FOOT";
        p.scanCode.clear();
    }
    if (action == PhoneAction::Read && p.page == PhonePage::Scanner) scan(s);
    if (action == PhoneAction::Pickup && p.verified && !paid(p) &&
        (p.page == PhonePage::Job || matchedLabel(p))) {
        p.pickedUp = true;
        p.page = PhonePage::Job;
    }
}
