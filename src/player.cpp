#include "player.hpp"
#include <algorithm>

static double ease(double t) {
    t = std::clamp(t, 0., 1.);
    return t * t * (3 - 2 * t);
}

static Vec blend(Vec a, Vec b, double t) {
    return vec_add(a, vec_scale(vec_sub(b, a), t));
}

static double blendAngle(double a, double b, double t) {
    return a + std::remainder(b - a, 360 * rad) * t;
}

// Approach the open side before crossing the seat. A pilot coming from
// behind the backrest must first pass around one of its shoulders.
static Vec climb(Vec from, Vec to, double t, bool truck, Rotation yaw) {
    Vec local = rotate(Rotation{yaw.w, vec_scale(yaw.v, -1)}, vec_sub(from, to));
    double side = local.x > 0 ? 1 : -1;
    Vec step = truck ? Vec{side * 1.08, -.03, -.15} : Vec{side * .81, .17, -.17};
    Vec around = vec_add(to, rotate(yaw, step));
    if (!truck && local.z > .42) {
        Vec behind = vec_add(to, Vec{side * .84, .16, .89});
        from = blend(from, behind, ease(t / .25));
        t = std::max(0., (t - .22) / .78);
    }
    Vec p = blend(from, around, ease(t / .48));
    p = blend(p, to, ease((t - .32) / .68));
    // Duck past the overhead guard, lean forward and settle onto the cushion.
    return vec_add(p, vec_scale(rotate(yaw, {0, truck ? .14 : .055, -.12}), std::pow(std::sin(t * 180 * rad), 2)));
}

PlayerView playerView(const State &s, const Lift &lift, Ride chassis, Stick stick) {
    const auto &move = s.player.move;
    const bool walking = s.ground.place == Place::Foot;
    const bool truck = move.remaining ? move.seat == Place::Forklift : driving(s);
    double left = double(move.remaining) / seatTicks;
    double t = walking ? left : 1 - left;
    double seated = ease(t);
    Look foot = walking ? s.cabLook : move.standing;
    Look cab = walking ? move.seated : s.cabLook;
    Vec standing = vec_add((walking ? s.ground.feet : move.feet), vec_scale(up, 1.65));
    double heading = truck ? lift.truck.heading : 0;
    Rotation yaw = turn(vec_scale(up, -heading));
    auto pose = liftPose(lift);
    Rotation vehicle = truck ? compose(compose(pose.turn, yaw), chassis.tilt) : Rotation{};
    Rotation torso = turn(s.rider.lean);
    Rotation head = turn(vec_scale(s.rider.lean, .24));
    Vec sway = vec_sub(vec_add(vec_scale((vec_sub(rotate(torso, up), up)), .58), vec_scale((vec_sub(rotate(head, up), up)), .18)), vec_scale(up, s.rider.compression));
    Vec seat = truck ? vec_add(transformPoint(pose, vec_add(lift.truck.position, vec_scale(up, chassis.heave))), rotate(vehicle, {0,2.15,.35})) : pilotEye;
    Vec eye = t == 0 ? standing : t == 1 ? seat : climb(standing, seat, t, truck, yaw);
    eye = vec_add(eye, vec_scale(rotate(vehicle, sway), seated));
    const double pitch = (truck ? 18 : 12) * rad;
    double dip = .26 * std::sin(180 * rad * t);
    Rotation gaze = compose(turn(vec_scale(up, -blendAngle(foot.x, heading + cab.x, seated))),
                    turn(vec_scale(right, -(foot.y + (cab.y + pitch - foot.y) * seated + dip))));
    if (t == 1)
        gaze = compose(compose(compose(compose(vehicle, head), turn(vec_scale(up, -cab.x))), turn(vec_scale(right, -cab.y))), turn(vec_scale(right, -pitch)));
    double zoom = foot.zoom + (cab.zoom - foot.zoom) * seated;
    Rotation body = t == 1 ? vehicle : turn(vec_scale(up, -blendAngle(foot.x, heading, seated)));
    if (truck && t < 1 && lift.tip.angle) {
        Vec axis = lift.tip.side ? vec_scale(forward, lift.tip.side) : vec_scale(right, -1);
        Rotation tilt = turn(vec_scale(rotate(yaw, axis), (lift.tip.angle * seated)));
        gaze = compose(tilt, gaze);
        body = compose(tilt, body);
    }
    PlayerPose p{};
    // The empty chair stays turned towards the left aisle. Only the
    // pilot's body and gaze stop following it as they step away.
    p.seatYaw = chairAngle(s);
    if (!truck && move.remaining) {
        double riderYaw = p.seatYaw * ease(t/.44);
        body = compose(turn(vec_scale(up, riderYaw)), turn(vec_scale(up, (-foot.x*(1-ease(t/.48))))));
        gaze = compose(turn(vec_scale(up, (riderYaw * .7))), gaze);
    }
    p.harness = truck ? 0 : ease((t-.85)/.15);
    Vec lean = vec_scale(rotate(vehicle, sway), seated);
    if (!truck) lean = vec_add(lean, vec_scale(up, (std::min(0.,s.rider.compression) * seated)));
    p.hips = vec_sub(rotate(body, {0, -.74 + seated * .10, .185 - .07 * seated}), lean);
    p.chest = vec_add(p.hips, rotate(body, rotate(torso, {0, .385, .03})));
    p.head = rotate(body, {0,-.025,.08});
    p.facing = rotate((compose(compose(compose(vehicle, head), turn(vec_scale(up, -cab.x))), turn(vec_scale(right, -cab.y)))), forward);
    p.phoneRaise = ease(double(s.player.phoneLift) / phoneTicks);
    p.phoneAside = ease(double(s.player.phoneAside) / glanceTicks);
    double stride = s.player.stride;
    double speed = length(s.player.step);
    double stepSide = dot(vec_sub(standing, seat), rotate(yaw, right)) > 0 ? 1 : -1;
    for (int side : {-1,1}) {
        Limb &a = side < 0 ? p.left : p.right;
        double swing = side * std::sin(stride);
        double raise = speed * std::max(0., side * std::cos(stride));
        Vec ankle = vec_add(vec_add(rotate(body, {side * .128,-1.565,.075}), vec_scale(s.player.step, (.275 * swing))), vec_scale(up, (.105 * raise)));
        Vec knee = vec_add(vec_add(rotate(body, {side * .14,-1.14,-.003}), vec_scale(s.player.step, (.133 * swing))), vec_scale(up, (.07 * raise)));
        double pedal = pedalTravel(s, side);
        Vec boot = truck ? Vec{side * .17,-1.11,-.54} : Vec{side * .125,-1.105,-.486 - .047 * pedal};
        a.ankle = blend(ankle,vec_sub(rotate(body, boot), lean),seated);
        if (truck && move.remaining) {
            // Transfer weight to the outside tread before swinging the
            // other leg across the sill. The step rotates with the truck.
            Vec step = vec_sub(vec_add(transformPoint(pose, vec_add(lift.truck.position, vec_scale(up, chassis.heave))),
                       rotate(vehicle, {stepSide * .935, .516, .09})), eye);
            if (side == stepSide) {
                double plant = ease(t / .28) * (1 - ease((t - .44) / .32));
                a.ankle = blend(a.ankle, step, plant);
            }
            double swingTime = side == stepSide ? .65 : .49;
            double liftFoot = std::max(0., 1 - std::abs(t - swingTime) * 4);
            a.ankle.y += .23 * ease(liftFoot);
        }
        a.toe = vec_add(a.ankle, rotate(body, {0,.075 * seated,-.14}));
        // The pilot's knees line up with the pedals inside the armrests.
        Vec bent = truck ? Vec{side * .18,-.61,-.342} : Vec{side * .16,-.68,-.287};
        a.knee = blend(knee,vec_sub(rotate(body, bent), lean),seated);
        a.shoulder = vec_add(p.chest, rotate(body, rotate(torso, {side * .202,.059,0})));
        Vec hand = vec_sub(rotate(body, {side * .298,-.79,-.031}), vec_scale(s.player.step, (.19 * swing)));
        Vec grip{};
        if (truck) {
            // Left hand on the wheel rim, right hand on the lift lever.
            double wheel = lift.truck.steering * 2.1;
            grip = side < 0 ? Vec{-.168 - .175 * std::cos(wheel), -.52 + .14 * std::sin(wheel),
                                  -.55 - .105 * std::sin(wheel)}
                            : Vec{.343, -.53, -.41 - .09 * lift.liftSpeed};
        } else {
            grip = side < 0 ? vec_add(throttleGrip(s.throttle), Vec{-.027,.019,.023})
                            : stickPoint(stickFrame(stick,s.cockpit.steering), {0,.098,.025});
        }
        a.hand = blend(hand,vec_sub(rotate(body, grip), lean),ease((t - .24) / .76));
        if (side > 0 && walking && fullHands(s.bay))
            a.hand = rotate(gaze, s.bay.leads.hand >= 0 ? plugGrip : Vec{.442,-.343,-.542});
        if (side > 0 && walking && s.district.carried!=Lunch::None)
            a.hand = rotate(gaze, vec_add(lunchPosition, Vec{.076,-.049,.076}));
        if (side < 0 && p.phoneRaise > 0) {
            double f = std::lerp(360. / .62, focalLength * cockpitScale, truck ? 0. : seated) * zoom;
            Vec centre = handsetOffset(p.phoneRaise, p.phoneAside);
            Vec hold = rotate(gaze, {.255 * (centre.x - 164) / f,-.255 * (centre.y + 140) / f,-.255});
            a.hand = blend(a.hand, hold,ease(p.phoneRaise * 3));
        }
        Vec reach = vec_sub(a.hand, a.shoulder);
        Vec bend = rotate(body, {side * .35,-1,.55});
        bend = vec_sub(bend, vec_scale(reach, (dot(bend, reach) / std::max(.001,dot(reach, reach)))));
        double fold = std::sqrt(std::max(.001,.30 * .30 - .25 * dot(reach,reach)));
        a.elbow = vec_add(vec_add(a.shoulder, vec_scale(reach, .5)), vec_scale(bend, (fold / std::max(.001, length(bend)))));
        if (!truck) {
            // Settle the sleeve on the pad. Let the elbow slide with the wrist.
            Vec rest{side * .332, armPadTop + .077, grip.z + .307};
            double support = side < 0 ? 1 - ease(p.phoneRaise * 3) : 1.;
            a.elbow = blend(a.elbow, vec_sub(rotate(body, rest), lean), support * ease((t - .60) / .40));
        }
    }
    return {eye,gaze,zoom,truck ? 0. : seated,p};
}
