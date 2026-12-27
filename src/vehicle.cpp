#include "vehicle.hpp"
#include <algorithm>

Vec wheelCentre(const VehicleSpec &spec, int index) {
    return {(index % 2 ? .5 : -.5) * spec.track, spec.radius, (index < 2 ? -.5 : .5) * spec.wheelbase};
}

Vehicle roll(Vehicle v, const VehicleSpec &spec, double mass, double gravity, double speedLimit,
             double pedal, double steer, bool brake, double seconds) {
    const double step = spec.steeringRate * seconds;
    v.steering += std::clamp(steer * spec.steeringLock - v.steering, -step, step);
    const double curvature = std::tan(v.steering) / spec.wheelbase;

    // The inverter ramps wheel torque. Releasing the pedal requests regenerative
    // braking. The service brake acts directly, even while torque is winding down.
    const double oldSpeed = v.speed;
    const bool reversing = pedal * oldSpeed < 0;
    const bool slowing = brake || !pedal || reversing;
    double request = pedal * spec.motorTorque;
    if (slowing) {
        double retard = reversing ? spec.motorTorque : spec.regenTorque;
        request = oldSpeed == 0 ? 0 : -std::copysign(retard, oldSpeed);
    } else {
        // The speed governor tapers torque in the last part of the speed range.
        request *= std::clamp((speedLimit - std::abs(oldSpeed)) / .32, -1., 1.);
    }
    if (spec.reverseTorque) request = std::max(request, -spec.reverseTorque);
    v.torque += (request - v.torque) * (1 - std::exp(-seconds / spec.motorResponse));
    v.braking = brake || oldSpeed * v.torque < 0;
    double torque = v.torque;
    if (brake) torque = oldSpeed == 0 ? 0 : -std::copysign(spec.brakeTorque, oldSpeed);

    // Longitudinal and lateral tyre forces share the contact patch. On the
    // moon a fast turn goes wide. Braking takes priority over steering.
    const double grip = spec.grip * gravity;
    double accel = std::clamp(torque / (mass * spec.radius), -grip, grip);
    v.speed += accel * seconds;
    if (slowing && v.speed * oldSpeed <= 0) v.speed = v.torque = 0;
    const double distance = .5 * (v.speed + oldSpeed) * seconds;
    double lateral = std::sqrt(std::max(0., grip * grip - accel * accel));
    double bend = lateral / std::max(.0001, v.speed * v.speed);
    double angle = distance * std::clamp(curvature, -bend, bend);

    // Follow the fixed axle. The steering axle swings around it, and
    // the inner and outer tyres trace different circles.
    double fixed = (spec.rearSteer ? -.5 : .5) * spec.wheelbase;
    Rotation before = turn(vec_scale(up, -v.heading));
    Rotation halfway = turn(vec_scale(up, -(v.heading + .5 * angle)));
    v.heading += angle;
    Rotation after = turn(vec_scale(up, -v.heading));
    Vec axle{0, 0, fixed};
    v.position = vec_add(vec_add(v.position, rotate(halfway, vec_scale(forward, distance))), (vec_sub(rotate(before, axle), rotate(after, axle))));
    for (int i = 0; i < 4; ++i) {
        Vec hub = wheelCentre(spec, i);
        auto &wheel = v.wheels[i];
        double arm = fixed - hub.z;
        wheel.angle = std::atan2(arm * curvature, 1 - hub.x * curvature);
        double travel = (distance - angle * hub.x) * std::cos(wheel.angle) +
                        angle * arm * std::sin(wheel.angle);
        wheel.spin = std::remainder(wheel.spin + travel / spec.radius, 360 * rad);
    }
    return v;
}

Vehicle suspend(Vehicle v, const Vehicle &previous, const VehicleSpec &spec, Payload load,
                double gravity, const std::array<double, 4> &ground, double seconds) {
    // Four sprung corners measured from the static, unloaded ride height.
    // Transfer load in proportion to the height of the combined centre of mass.
    double mass = spec.massKg + load.massKg;
    double moment = spec.massKg * spec.centreHeight + load.massKg * load.height;
    double pitch = (v.speed - previous.speed) * moment / (seconds * spec.wheelbase);
    double roll = v.speed * (v.heading - previous.heading) * moment / (seconds * spec.track);
    for (int i = 0; i < 4; ++i) {
        auto &wheel = v.wheels[i];
        double front = i < 2 ? 1. : -1.;
        double side = i % 2 ? 1. : -1.;
        double weight = gravity * load.massKg * (.5 + front * load.ahead / spec.wheelbase);
        double force = .5 * (front * pitch + side * roll - weight);
        double groundSpeed = (ground[i] - wheel.ground) / seconds;
        wheel.ground = ground[i];
        force += spec.spring * (wheel.ground - wheel.rise) + spec.damping * (groundSpeed - wheel.rate);
        wheel.rate += force * seconds / (.25 * mass);
        wheel.rise += wheel.rate * seconds;
        double compression = wheel.ground - wheel.rise;
        if (std::abs(compression) > spec.travel) {
            wheel.rise = wheel.ground - std::copysign(spec.travel, compression);
            wheel.rate = 0;
        }
    }
    return v;
}

Ride ride(const Vehicle &v, const VehicleSpec &spec) {
    const auto &[fl, fr, rl, rr] = v.wheels;
    double front = .5 * (fl.rise + fr.rise), rear = .5 * (rl.rise + rr.rise);
    double rightRise = .5 * (fr.rise + rr.rise - fl.rise - rl.rise);
    return {.heave = .5 * (front + rear),
            .tilt = turn({std::atan2(front - rear, spec.wheelbase), 0, std::atan2(rightRise, spec.track)})};
}
