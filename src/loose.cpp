#include "ground.hpp"
#include <algorithm>

double chairAngle(const State &s) {
    if (s.wash.active) return emptySeatYaw;
    const auto &move = s.player.move;
    if (move.seat != Place::Pilot || !move.remaining)
        return s.ground.place == Place::Pilot ? 0 : emptySeatYaw;
    double remaining = double(move.remaining) / seatTicks;
    double t = s.ground.place == Place::Pilot ? remaining : 1 - remaining;
    t = std::clamp(t / .38, 0., 1.);
    return emptySeatYaw * t * t * (3 - 2 * t);
}

namespace {
// Each shape is a short chain of spheres along the local Y axis. Inertia
// is per unit mass. Only body-to-body impacts need the mass ratio.
struct Sphere { double height, radius; };
struct Shape {
    double depth, centreHeight, slotZ, inertia, kg;
    std::array<Sphere,4> points;
};
constexpr Shape shapes[] = {
    {.062,.064,-.092,.0065,.65, {{{-.082,.044},{-.012,.044},{.060,.044},{.146,.022}}}},
    {.046,.039, .092,.0029,.31, {{{-.049,.036},{-.017,.040},{.010,.044},{.034,.049}}}}
};

ItemPose inTray(const Shape &shape, double rise, Rotation chair) {
    Vec centre = vec_add(cupTray, Vec{0,shape.centreHeight + rise,shape.slotZ});
    return {vec_add(seatPivot, rotate(chair, vec_sub(centre, seatPivot))), chair};
}

struct FrameMotion {
    Vec acceleration, rate, angularAcceleration;
};

Vec relativeAcceleration(const FrameMotion &frame, Vec position, Vec velocity) {
    Vec arm = vec_add(position, Vec{0,0,pilotEye.z - berth});
    return vec_sub(vec_sub(vec_sub(Vec{}, frame.acceleration), cross(frame.angularAcceleration, arm)), cross(frame.rate, vec_add(cross(frame.rate, arm), vec_scale(velocity, 2))));
}

// Suppress tiny alternating impulses at the two ends of a resting
// cylinder. A turn, lateral load or another object can set it rolling.
bool settled(LooseBody *body, const Shape &shape, const FrameMotion &frame) {
    if (body->pose.centre.y > -1.3 || frame.acceleration.y <= 0 ||
        frame.acceleration.x != 0 || frame.acceleration.z != 0 ||
        frame.rate != Vec{} || frame.angularAcceleration != Vec{} ||
        length(body->velocity) > .004 || length(body->spin) > .055) return false;
    double slope = rotate(body->pose.attitude, up).y;
    int contacts = 0;
    for (auto p : shape.points) {
        double bottom = body->pose.centre.y + p.height*slope - p.radius;
        if (std::abs(bottom + 1.49) < .0006) ++contacts;
    }
    if (contacts < 2) return false;
    body->velocity = body->spin = {};
    return true;
}

void advance(LooseBody *body, const FrameMotion &frame, double step) {
    body->velocity = vec_add(body->velocity, vec_scale(relativeAcceleration(frame, body->pose.centre, body->velocity), step));
    body->pose.centre = vec_add(body->pose.centre, vec_scale(body->velocity, step));
    body->spin = vec_sub(body->spin, vec_scale((vec_add(frame.angularAcceleration, cross(frame.rate,body->spin))), step));
    body->pose.attitude = compose(turn(vec_scale(body->spin, step)), body->pose.attitude);
}

double impulseResponse(Vec arm, Vec axis, double inertia) {
    Vec torque = cross(arm,axis);
    return 1 + dot(torque,torque) / inertia;
}

void push(LooseBody *body, Vec arm, double inertia, Vec impulse) {
    body->velocity = vec_add(body->velocity, impulse);
    body->spin = vec_add(body->spin, vec_scale(cross(arm,impulse), (1 / inertia)));
}

// Resolve motion at the point of contact. A glancing blow turns the body,
// and friction converts sliding into rolling without damping free flight.
void contact(LooseBody *body, double inertia, Vec arm, Vec normal, double depth, Vec wall = {}) {
    if (depth <= 0) return;
    body->pose.centre = vec_add(body->pose.centre, vec_scale(normal, depth));
    Vec speed = vec_sub(vec_add(body->velocity, cross(body->spin,arm)), wall);
    double closing = -dot(speed,normal);
    if (closing <= 0) return;
    double impulse = closing * (closing > .28 ? 1.32 : 1.) / impulseResponse(arm,normal,inertia);
    push(body, arm, inertia, vec_scale(normal, impulse));
    speed = vec_sub(vec_add(body->velocity, cross(body->spin,arm)), wall);
    Vec slip = vec_sub(speed, vec_scale(normal, dot(speed,normal)));
    double v = length(slip);
    if (v > 1e-8) {
        Vec tangent = vec_scale(slip, (1 / v));
        double friction = std::min(.38 * impulse, v / impulseResponse(arm,tangent,inertia));
        push(body, arm, inertia, vec_scale(tangent, -friction));
    }
    // Rolling resistance acts only while the surface carries load.
    body->spin = vec_scale(body->spin, std::max(0., 1 - .42 * impulse));
}

// Keep the sampling position fixed while successive impacts move the body.
// Each point belongs to one solid body or one drop for this contact pass.
struct ContactPoint {
    Vec centre;
    double radius;
    Rotation chair;
    LooseBody *body{};
    Vec offset{};
    double inertia{}, swivel{};
    Drop *drop{};
};

// Drops stick at the first contact. Solid objects bounce at the same surfaces.
void touch(const ContactPoint &point, Vec n, double depth, bool moving) {
    double r = point.radius;
    if (point.drop) {
        auto &drop = *point.drop;
        if (drop.surface!=Vec{}) return;
        drop.centre = vec_add(drop.centre, vec_scale(n, (depth-r)));
        drop.surface = n;
        drop.velocity = {};
        if (moving) {
            Rotation local{point.chair.w,vec_scale(point.chair.v, -1)};
            drop.onChair = true;
            drop.centre = vec_add(seatPivot, rotate(local, vec_sub(drop.centre, seatPivot)));
            drop.surface = rotate(local, n);
        }
        return;
    }
    Vec wall = moving ? cross(vec_scale(up, point.swivel),vec_sub(vec_sub(point.centre, vec_scale(n, r)), seatPivot)) : Vec{};
    contact(point.body,point.inertia,vec_sub(point.offset, vec_scale(n, r)),n,depth,wall);
}

void plane(const ContactPoint &point, Vec n, double gap, bool moving = false) {
    if (gap < point.radius) touch(point,n,point.radius-gap,moving);
}

void skin(const ContactPoint &point, Vec outward, double bound) {
    double scale = 1 / length(outward);
    plane(point,vec_scale(outward, -scale),(bound-dot(outward,point.centre))*scale);
}

void box(const ContactPoint &point, Vec centre, Vec half, bool moving = false) {
    Rotation chair = point.chair;
    Rotation local{chair.w,vec_scale(chair.v, -1)};
    double r = point.radius;
    Vec q = moving ? vec_add(seatPivot, rotate(local, vec_sub(point.centre, seatPivot))) : point.centre;
    Vec d = vec_sub(q, centre);
    Vec nearest{std::clamp(d.x,-half.x,half.x),std::clamp(d.y,-half.y,half.y),
                std::clamp(d.z,-half.z,half.z)};
    Vec delta = vec_sub(d, nearest);
    if (dot(delta,delta) >= r*r) return;
    double distance = length(delta);
    if (distance < 1e-9) {
        // A moving armrest can sweep across a small item in one step.
        Vec gap{half.x-std::abs(d.x),half.y-std::abs(d.y),half.z-std::abs(d.z)};
        distance = -std::min({gap.x,gap.y,gap.z});
        delta = gap.x == -distance ? vec_scale(right, std::copysign(1.,d.x)) :
                gap.y == -distance ? vec_scale(up, std::copysign(1.,d.y)) : vec_scale(forward, std::copysign(1.,-d.z));
    } else delta = vec_scale(delta, (1 / distance));
    Vec n = moving ? rotate(chair, delta) : delta;
    touch(point,n,r-distance,moving);
}

void contacts(const ContactPoint &point, bool seated) {
    Vec p = point.centre;
    double r = point.radius;
    Rotation chair = point.chair;
    Rotation local{chair.w,vec_scale(chair.v, -1)};
    plane(point, up,p.y+1.49);
    constexpr double door = doorwayZ - pilotEye.z;
    if (p.z < door) {
        plane(point, vec_scale(up, -1),.61-p.y);
        skin(point, {0,.46,-1},1.60);
        skin(point, {0,-1.75,-1},2.82);
        double side = std::copysign(1.,p.x);
        skin(point, {side,.22,0},1.46);
        skin(point, {side,.55,-.76},2.24);
        skin(point, {side,.9,0},1.61);
        if (seated) {
            box(point, {0,-.37,.14},{.20,.30,.13},true);
            box(point, {0,-.63,-.15},{.23,.08,.24},true);
        }
        box(point, {0,-.56,-1.01},{1.01,.30,.24}); // instruments
        box(point, {0,-1.36,-.42},{.40,.14,.57}); // pedal platform
        box(point, {0,-1.12,.02},{.17,.37,.185});
        box(point, {0,-.79,.05},{.31,.08,.22},true);
        box(point, {0,-.48,.30},{.31,.33,.09},true);
        box(point, {.35,-.66,-.15},{.11,.11,.35},true);
        box(point, {-.35,-.66,.01},{.08,.11,.20},true);
        box(point, {.382,-.48,-.24},{.05,.11,.05},true);
        box(point, {0,.49,-.35},{.55,.13,.23});
        // The two wells stay open. A drink falling straight back down
        // can land inside one without attaching itself to the chair.
        Vec tray = vec_sub(vec_add(seatPivot, rotate(local, vec_sub(p, seatPivot))), cupTray);
        const Shape &well = shapes[tray.z < 0 ? 0 : 1];
        Vec radial{tray.x,0,tray.z-well.slotZ};
        double distance = length(radial);
        if (distance < .058 && tray.y > -well.depth) {
            plane(point, up,tray.y+well.depth,true);
            if (distance > 1e-8) {
                Vec edge = vec_sub(vec_scale(up, std::max(0.,tray.y)), vec_scale(radial, ((.058-distance)/distance)));
                Vec n = rotate(chair, unit(edge));
                if (length(edge)<r) touch(point, n,r-length(edge),true);
            }
        } else {
            box(point, vec_sub(cupTray, vec_scale(up, .0525)),{.0965,.0525,.1965},true);
        }
        box(point, {-.82,-.29,-.21},{.10,.15,.20});
        box(point, {-.92,-.90,-.24},{.03,.55,.035});
    } else {
        plane(point, vec_scale(up, -1),3.75-pilotEye.y-p.y);
        plane(point, vec_scale(right, -std::copysign(1.,p.x)),2.70-std::abs(p.x));
        plane(point, forward,hatch-pilotEye.z-p.z);
        // A full-width cross aisle leads to the two inspection aisles.
        double front = bulkheadZ - pilotEye.z - .06;
        double rear = hatch - pilotEye.z;
        box(point, {0,0,(front+rear)*.5},{bulkheadHalfWidth,1.55,(rear-front)*.5});
    }
    double side = std::copysign(1.,p.x);
    box(point, {side*(doorwayHalfWidth+1),0,door},{1,1.55,.07});
    box(point, {0,.92,door},{doorwayHalfWidth,.31,.07});
}

void collidePoint(LooseBody *body, Vec offset, double r, double inertia,
                  Rotation chair, double swivel, bool seated) {
    contacts({.centre = vec_add(body->pose.centre, offset), .radius = r, .chair = chair,
              .body = body, .offset = offset, .inertia = inertia, .swivel = swivel}, seated);
}

void collide(LooseBody *body, const Shape &shape, Rotation chair, double swivel, bool seated) {
    Vec axis = rotate(body->pose.attitude, up);
    for (auto point : shape.points)
        collidePoint(body,vec_scale(axis, point.height),point.radius,shape.inertia,chair,swivel,seated);
}

// Resolve the deepest overlapping pair once. A drink still supported by
// the holder can deflect a loose one without moving sideways itself.
void bump(LooseBody *a, const Shape &sa, LooseBody *b, const Shape &sb, bool held) {
    Vec gap = vec_sub(a->pose.centre, b->pose.centre);
    if (dot(gap,gap) > .30*.30) return;
    Vec normal{}, armA{}, armB{};
    double depth = 0;
    Vec ya = rotate(a->pose.attitude, up), yb = rotate(b->pose.attitude, up);
    for (auto pa : sa.points) for (auto pb : sb.points) {
        Vec offsetA = vec_scale(ya, pa.height), offsetB = vec_scale(yb, pb.height);
        Vec d = vec_sub(vec_add(gap, offsetA), offsetB);
        double distance = length(d);
        double overlap = pa.radius + pb.radius - distance;
        if (overlap <= depth || distance < 1e-9) continue;
        depth = overlap;
        normal = vec_scale(d, (1/distance));
        armA = vec_sub(offsetA, vec_scale(normal, pa.radius));
        armB = vec_add(offsetB, vec_scale(normal, pb.radius));
    }
    if (depth == 0) return;
    Vec other = vec_add(b->velocity, cross(b->spin,armB));
    if (held) {
        contact(a,sa.inertia,armA,normal,depth,other);
        return;
    }
    double share = sb.kg / (sa.kg + sb.kg);
    a->pose.centre = vec_add(a->pose.centre, vec_scale(normal, (depth*share)));
    b->pose.centre = vec_sub(b->pose.centre, vec_scale(normal, (depth*(1-share))));
    double approach = dot(vec_sub(vec_sub(other, a->velocity), cross(a->spin,armA)),normal);
    if (approach <= 0) return;
    Vec ta = cross(armA,normal), tb = cross(armB,normal);
    double response = (1+dot(ta,ta)/sa.inertia)/sa.kg + (1+dot(tb,tb)/sb.inertia)/sb.kg;
    double impulse = 1.25 * approach / response;
    a->velocity = vec_add(a->velocity, vec_scale(normal, (impulse/sa.kg)));
    b->velocity = vec_sub(b->velocity, vec_scale(normal, (impulse/sb.kg)));
    a->spin = vec_add(a->spin, vec_scale(ta, (impulse/(sa.kg*sa.inertia))));
    b->spin = vec_sub(b->spin, vec_scale(tb, (impulse/(sb.kg*sb.inertia))));
}

// A damped wave tilts the water surface towards the load carried by
// the bottle. In free fall the surface keeps its direction in space.
void slosh(Water *water, Vec support, Vec rate) {
    Rotation drift = turn(vec_scale(rate, -dt));
    Vec n = rotate(drift, water->normal);
    Vec torque = cross(n,support);
    // An exactly inverted surface needs a small disturbance to tip over.
    if (dot(n,support)<0 && length(torque)<1e-6)
        torque = cross(n,Vec{.03,.02,.01});
    water->spin = vec_add(vec_scale(rotate(drift, water->spin), .963), vec_scale(torque, (dt*16)));
    double speed = length(water->spin);
    if (speed>14) water->spin = vec_scale(water->spin, (14/speed));
    if (speed<.0001 && length(torque)<.0001) water->spin = {};
    water->normal = rotate(turn(vec_scale(water->spin, dt)), n);
}

void spill(Coffee *coffee, const LooseBody &cup, Vec load) {
    auto pose = cup.pose;
    Vec axis = rotate(pose.attitude, up);
    Vec rim = vec_scale(axis, .074);
    Vec velocity = vec_add(cup.velocity, cross(cup.spin,rim));
    Vec sideways = vec_sub(load, vec_scale(axis, dot(load,axis)));
    Vec kick = vec_scale(sideways, (.85/std::max(length(sideways),1.)));
    pose.centre = vec_add(pose.centre, rim);
    coffee->lid = LooseBody{pose,vec_add(vec_add(velocity, vec_scale(axis, 1.84)), kick),vec_add(cup.spin, rotate(pose.attitude, {9,3,-6}))};
    // One finite splash. Spread the jets around the rim at different speeds.
    int i = 0;
    for (auto &drop : coffee->drops) {
        double angle = i*2.4;
        Vec out = rotate(pose.attitude, {std::cos(angle),0,std::sin(angle)});
        drop.centre = vec_sub(vec_add(pose.centre, vec_scale(out, .032)), vec_scale(axis, .006));
        drop.velocity = vec_add(vec_add(vec_add(velocity, kick), vec_scale(out, (.33+.048*(i%5)))), vec_scale(axis, (.26+.095*((i*7)%12))));
        ++i;
    }
}

void moveSpill(Coffee *coffee, const FrameMotion &frame, Rotation chair, double swivel, bool seated) {
    auto &lid = *coffee->lid;
    // Four contacts on the thin rim let the lid come to rest flat.
    int steps = std::clamp(int(std::ceil(length(lid.velocity)*dt/.009)),1,32);
    if (frame.acceleration.y>0 && frame.acceleration.x==0 && frame.acceleration.z==0 &&
        frame.rate==Vec{} && frame.angularAcceleration==Vec{} &&
        std::abs(lid.pose.centre.y+1.481)<.0006 && length(lid.velocity)<.01 && length(lid.spin)<.25) {
        lid.velocity = lid.spin = {};
        steps = 0;
    }
    for (int j=0; j<steps; ++j) {
        advance(&lid,frame,dt/steps);
        for (Vec arm : {right, forward, vec_scale(right, -1), vec_scale(forward, -1)})
            collidePoint(&lid,rotate(lid.pose.attitude, vec_scale(arm, .044)),.009,.0007,chair,swivel,seated);
    }
    for (auto &drop : coffee->drops) {
        if (drop.surface!=Vec{}) continue;
        drop.velocity = vec_add(drop.velocity, vec_scale(relativeAcceleration(frame, drop.centre,drop.velocity), dt));
        int count = std::clamp(int(std::ceil(length(drop.velocity)*dt/.02)),1,32);
        for (int j=0; j<count; ++j) {
            drop.centre = vec_add(drop.centre, vec_scale(drop.velocity, (dt/count)));
            contacts({.centre = drop.centre, .radius = .009, .chair = chair, .drop = &drop}, seated);
            if (drop.surface!=Vec{}) break;
        }
    }
}

Vec drinkVelocity(const Drink &drink) {
    return drink.loose ? drink.loose->velocity : vec_scale(up, drink.speed);
}

// Subtract free motion. A loose drink feels a collision, but no
// engine load while the ship accelerates around it.
Vec drinkSupport(const Drink &drink, Vec centre, Vec before, const FrameMotion &frame) {
    return vec_sub(vec_scale((vec_sub(drinkVelocity(drink), before)), (1/dt)), relativeAcceleration(frame, centre, before));
}
} // namespace

std::array<ItemPose,2> drinkPoses(const State &s) {
    Rotation chair = turn(vec_scale(up, chairAngle(s)));
    std::array<ItemPose,2> poses{};
    for (size_t i=0; i<poses.size(); ++i) {
        const auto &drink = s.drinks[i];
        poses[i] = drink.loose ? drink.loose->pose : inTray(shapes[i],drink.rise,chair);
    }
    return poses;
}

void moveDrinks(State *s, Vec properAcceleration, Vec previousRate, double previousChair) {
    double yaw = chairAngle(*s);
    Rotation chair = turn(vec_scale(up, yaw));
    double swivel = (yaw-previousChair)/dt;
    FrameMotion frame{properAcceleration,vec_scale(vec_add(previousRate, s->rate), .5),vec_scale(vec_sub(s->rate, previousRate), (1/dt))};
    Vec before[] = {drinkVelocity(s->drinks[0]),drinkVelocity(s->drinks[1])};
    int steps = 0;
    for (auto &drink : s->drinks) {
        if (!drink.loose) continue;
        auto &body = *drink.loose;
        double speed = length(body.velocity) + .17 * length(body.spin);
        steps = std::max(steps,std::clamp(int(std::ceil(speed*dt/.018)),1,32));
    }
    // Keep travel below a contact radius, even during a hard burn.
    for (int j=0; j<steps; ++j) {
        for (size_t i=0; i<s->drinks.size(); ++i) {
            auto &drink = s->drinks[i];
            if (!drink.loose || settled(&*drink.loose,shapes[i],frame)) continue;
            advance(&*drink.loose,frame,dt/steps);
            collide(&*drink.loose,shapes[i],chair,swivel,s->ground.place == Place::Pilot);
        }
        size_t i = s->drinks[0].loose ? 0 : 1;
        auto &other = s->drinks[1-i];
        if (other.loose) {
            bump(&*s->drinks[i].loose,shapes[i],&*other.loose,shapes[1-i],false);
        } else {
            auto pose = inTray(shapes[1-i],other.rise,chair);
            LooseBody held{pose,vec_add(cross(vec_scale(up, swivel),vec_sub(pose.centre, seatPivot)), vec_scale(up, other.speed)),vec_scale(up, swivel)};
            bump(&*s->drinks[i].loose,shapes[i],&held,shapes[1-i],true);
        }
    }
    for (size_t i=0; i<s->drinks.size(); ++i) {
        auto &drink = s->drinks[i];
        if (drink.loose) continue;
        const auto &shape = shapes[i];
        ItemPose pose = inTray(shape,drink.rise,chair);
        Vec carry = cross(vec_scale(up, swivel),vec_sub(pose.centre, seatPivot));
        double a = relativeAcceleration(frame, pose.centre,carry).y;
        // The rubber fingers grip hardest until the drink starts to slip.
        // Limit friction to the available speed so it cannot reverse travel.
        double grip = (i==0 ? .38 : .21) * (drink.speed==0 ? 1. : .55);
        double drag = grip * (1-drink.rise/shape.depth) / shape.kg;
        double speed = drink.speed + a*dt;
        drink.speed = std::copysign(std::max(0.,std::abs(speed)-drag*dt),speed);
        drink.rise += drink.speed * dt;
        if (drink.rise <= 0) drink.rise = drink.speed = 0;
        if (drink.rise < shape.depth) continue;
        pose.centre.y = cupTray.y + shape.centreHeight + drink.rise;
        drink.loose = LooseBody{pose,vec_add(carry, vec_scale(up, drink.speed)),vec_scale(up, swivel)};
    }

    auto poses = drinkPoses(*s);
    slosh(&s->water, drinkSupport(s->drinks[0], poses[0].centre, before[0], frame), frame.rate);
    auto &coffee = s->coffee;
    if (coffee.lid) {
        moveSpill(&coffee,frame,chair,swivel,s->ground.place==Place::Pilot);
        return;
    }
    Vec load = vec_scale(drinkSupport(s->drinks[1], poses[1].centre, before[1], frame), -1);
    Vec axis = rotate(poses[1].attitude, up);
    // Only load towards the rim or across it can pry the lid off.
    Vec surge = vec_sub(load, vec_scale(axis, std::min(0.,dot(load,axis))));
    coffee.surge = std::max(0.,coffee.surge + (length(surge)-9.5)*dt);
    if (coffee.surge>.33) {
        LooseBody cup{poses[1],vec_add(vec_scale(up, s->drinks[1].speed), cross(vec_scale(up, swivel),vec_sub(poses[1].centre, seatPivot))),vec_scale(up, swivel)};
        spill(&coffee,s->drinks[1].loose.value_or(cup),surge);
    }
}
