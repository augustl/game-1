#include "player.hpp"
#include <algorithm>

static double ease(double t) {
    t = std::clamp(t, 0., 1.);
    return t * t * (3 - 2 * t);
}

static Vec blend(Vec a, Vec b, double t) {
    return a + (b - a) * t;
}

// Approach the open side before crossing the seat. A pilot coming from
// behind the backrest must first pass around one of its shoulders.
static Vec climb(Vec from, Vec to, double t, bool truck, Rotation yaw) {
    Vec local = Rotation{yaw.w, yaw.v * -1}.apply(from - to);
    double side = local.x > 0 ? 1 : -1;
    Vec step = truck ? Vec{side * 1.08, -.03, -.15} : Vec{side * .81, .17, -.17};
    Vec around = to + yaw.apply(step);
    if (!truck && local.z > .42) {
        Vec behind = to + Vec{side * .84, .16, .89};
        from = blend(from, behind, ease(t / .25));
        t = std::max(0., (t - .22) / .78);
    }
    Vec p = blend(from, around, ease(t / .48));
    p = blend(p, to, ease((t - .32) / .68));
    // Duck past the overhead guard, lean forward and settle onto the cushion.
    return p + yaw.apply({0, truck ? .14 : .055, -.12}) * std::pow(std::sin(t * 180 * rad), 2);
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
    Vec standing = (walking ? s.ground.feet : move.feet) + up * 1.65;
    double heading = truck ? lift.truck.heading : 0;
    Rotation yaw = turn(up * -heading);
    auto pose = liftPose(lift);
    Rotation vehicle = truck ? pose.turn * yaw * chassis.tilt : Rotation{};
    Rotation torso = turn(s.rider.lean);
    Rotation head = turn(s.rider.lean * .24);
    Vec sway = (torso.apply(up) - up) * .58 + (head.apply(up) - up) * .18 - up * s.rider.compression;
    Vec seat = truck ? pose.apply(lift.truck.position + up * chassis.heave) + vehicle.apply({0,2.15,.35}) : pilotEye;
    Vec eye = t == 0 ? standing : t == 1 ? seat : climb(standing, seat, t, truck, yaw);
    eye = eye + vehicle.apply(sway) * seated;
    auto angle = [&](double a, double b) { return a + std::remainder(b - a, 360 * rad) * seated; };
    const double pitch = (truck ? 18 : 12) * rad;
    double dip = .26 * std::sin(180 * rad * t);
    Rotation gaze = turn(up * -angle(foot.x, heading + cab.x)) *
                    turn(right * -(foot.y + (cab.y + pitch - foot.y) * seated + dip));
    if (t == 1)
        gaze = vehicle * head * turn(up * -cab.x) * turn(right * -cab.y) * turn(right * -pitch);
    double zoom = foot.zoom + (cab.zoom - foot.zoom) * seated;
    Rotation body = t == 1 ? vehicle : turn(up * -angle(foot.x, heading));
    if (truck && t < 1 && lift.tip.angle) {
        Vec axis = lift.tip.side ? forward * lift.tip.side : right * -1;
        Rotation tilt = turn(yaw.apply(axis) * (lift.tip.angle * seated));
        gaze = tilt * gaze;
        body = tilt * body;
    }
    PlayerPose p{};
    // The empty chair stays turned towards the left aisle. Only the
    // pilot's body and gaze stop following it as they step away.
    p.seatYaw = chairAngle(s);
    if (!truck && move.remaining) {
        double riderYaw = p.seatYaw * ease(t/.44);
        body = turn(up * riderYaw) * turn(up * (-foot.x*(1-ease(t/.48))));
        gaze = turn(up * (riderYaw * .7)) * gaze;
    }
    p.harness = truck ? 0 : ease((t-.85)/.15);
    Vec lean = vehicle.apply(sway) * seated;
    if (!truck) lean = lean + up * (std::min(0.,s.rider.compression) * seated);
    p.hips = body.apply({0, -.74 + seated * .10, .185 - .07 * seated}) - lean;
    p.chest = p.hips + body.apply(torso.apply({0, .385, .03}));
    p.head = body.apply({0,-.025,.08});
    p.facing = (vehicle * head * turn(up * -cab.x) * turn(right * -cab.y)).apply(forward);
    p.phoneRaise = ease(double(s.player.phoneLift) / phoneTicks);
    double stride = s.player.stride;
    double speed = length(s.player.step);
    double stepSide = dot(standing - seat, yaw.apply(right)) > 0 ? 1 : -1;
    for (int side : {-1,1}) {
        Limb &a = side < 0 ? p.left : p.right;
        double swing = side * std::sin(stride);
        double raise = speed * std::max(0., side * std::cos(stride));
        Vec ankle = body.apply({side * .128,-1.565,.075}) + s.player.step * (.275 * swing) + up * (.105 * raise);
        Vec knee = body.apply({side * .14,-1.14,-.003}) + s.player.step * (.133 * swing) + up * (.07 * raise);
        double pedal = pedalTravel(s, side);
        Vec boot = truck ? Vec{side * .17,-1.11,-.54} : Vec{side * .125,-1.105,-.486 - .047 * pedal};
        a.ankle = blend(ankle,body.apply(boot) - lean,seated);
        if (truck && move.remaining) {
            // Transfer weight to the outside tread before swinging the
            // other leg across the sill. The step rotates with the truck.
            Vec step = pose.apply(lift.truck.position + up * chassis.heave) +
                       vehicle.apply({stepSide * .935, .516, .09}) - eye;
            if (side == stepSide) {
                double plant = ease(t / .28) * (1 - ease((t - .44) / .32));
                a.ankle = blend(a.ankle, step, plant);
            }
            double swingTime = side == stepSide ? .65 : .49;
            double liftFoot = std::max(0., 1 - std::abs(t - swingTime) * 4);
            a.ankle.y += .23 * ease(liftFoot);
        }
        a.toe = a.ankle + body.apply({0,.075 * seated,-.14});
        // The pilot's knees line up with the pedals inside the armrests.
        Vec bent = truck ? Vec{side * .18,-.61,-.342} : Vec{side * .16,-.68,-.287};
        a.knee = blend(knee,body.apply(bent) - lean,seated);
        a.shoulder = p.chest + body.apply(torso.apply({side * .202,.059,0}));
        Vec hand = body.apply({side * .298,-.79,-.031}) - s.player.step * (.19 * swing);
        Vec grip;
        if (truck) {
            // Left hand on the wheel rim, right hand on the lift lever.
            double wheel = lift.truck.steering * 2.1;
            grip = side < 0 ? Vec{-.168 - .175 * std::cos(wheel), -.52 + .14 * std::sin(wheel),
                                  -.55 - .105 * std::sin(wheel)}
                            : Vec{.343, -.53, -.41 - .09 * lift.liftSpeed};
        } else {
            double fore = s.cockpit.steering == Steering::Taxi ? stick.y : -stick.y;
            // Match the gimbal and handle in sideStick, even with the controls centred.
            Vec axis = unit({.31 * stick.x,1,.27 * fore});
            Vec across = unit(cross(axis,{-.56,0,.83}));
            grip = side < 0 ? throttleGrip(s.throttle) + Vec{-.027,.019,.023}
                            : stickPivot + axis * .098 + cross(across,axis) * .025;
        }
        a.hand = blend(hand,body.apply(grip) - lean,ease((t - .24) / .76));
        if (side > 0 && walking && (s.bay.carried >= 0 || s.bay.carriedCell))
            a.hand = gaze.apply({.442,-.343,-.542});
        if (side > 0 && walking && s.district.carried!=Lunch::None)
            a.hand = gaze.apply(lunchPosition + Vec{.076,-.049,.076});
        if (side < 0 && p.phoneRaise > 0) {
            double f = std::lerp(360. / .62, focalLength * cockpitScale, truck ? 0. : seated) * zoom;
            Vec centre = handsetOffset(p.phoneRaise);
            Vec hold = gaze.apply({.255 * (centre.x - 164) / f,-.255 * (centre.y + 140) / f,-.255});
            a.hand = blend(a.hand, hold,ease(p.phoneRaise * 3));
        }
        Vec reach = a.hand - a.shoulder;
        Vec bend = body.apply({side * .35,-1,.55});
        bend = bend - reach * (dot(bend, reach) / std::max(.001,dot(reach, reach)));
        double fold = std::sqrt(std::max(.001,.30 * .30 - .25 * dot(reach,reach)));
        a.elbow = a.shoulder + reach * .5 + bend * (fold / std::max(.001, length(bend)));
        if (!truck) {
            // Settle the sleeve on the pad. Let the elbow slide with the wrist.
            Vec rest{side * .332, armPadTop + .077, grip.z + .307};
            double support = side < 0 ? 1 - ease(p.phoneRaise * 3) : 1.;
            a.elbow = blend(a.elbow, body.apply(rest) - lean, support * ease((t - .60) / .40));
        }
    }
    return {eye,gaze,zoom,truck ? 0. : seated,p};
}
