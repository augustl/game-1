# Flight and world design

The pilot controls thrust and rotation independently. In empty space, you can turn the ship around and keep travelling in the same direction. To slow down, apply thrust against your direction of travel.

The fictional drive can run for the whole trip. It has a finite thrust output. The pilot has to allow time to brake, and excessive loads can damage the ship. There is no arbitrary speed limit, automatic braking or hidden damping. All travel stays within one hand-built solar system.

## The first landing

Start on a marked pad on a stationary, airless planet. Try a 10 tonne ship with enough upward thrust to accelerate at 2g in free space. Near the surface, gravity pulls down at 1g. With the ship upright, half thrust roughly balances gravity.

**Half thrust will not stop a descent.** If you are falling at 10 m/s, you will keep falling at about 10 m/s. Apply more thrust to slow down. Reduce it again as you reach the pad.

Measure clearance at the landing gear. At contact, check descent speed, sideways speed and tilt. Test safe and destructive approaches before setting the limits. Measure the g-load the pilot feels from thrust and contact forces. The meter should read zero in free fall.

## Controls

Try these bindings with a keyboard and mouse. All thrust directions are relative to the ship.

| Input | Action |
| --- | --- |
| W / S | Thrust forward / backward |
| A / D | Strafe left / right |
| Space / Left Ctrl | Thrust up / down |
| Mouse vertical / horizontal | Pitch / roll |
| Q / E | Yaw |
| Scroll wheel | Set thrust intensity for the movement keys |
| Hold Shift | Make fine adjustments |
| Hold right mouse button | Look around the cockpit |
| R | Reset the flight test |

Releasing a movement key cuts thrust on that axis. For rotation, try a virtual stick first. Mouse displacement from the centre commands torque. Moving back to the centre cuts torque. The pilot must apply opposite torque to stop the rotation.

Compare that with a second mode where each mouse movement applies a short angular impulse. Try swapping yaw and roll during docking. Map hardware to three translation axes and three rotation axes so that a controller or a hands-on throttle and stick (HOTAS) can use the same simulation.

## Cockpit guidance

Show altitude, vertical and horizontal speed relative to the surface, thrust setting, felt g and angular rates. Draw an artificial horizon and a marker for the direction of travel.

The first warning should tell the pilot when there is too little room to stop. Estimate stopping distance from closing speed and available net braking acceleration. If the ship cannot slow down in its current attitude, say so. Later, show predicted paths and burns. The pilot still flies each manoeuvre.

## The test planet

Use a sphere with a radius of 600 km and surface gravity of 9.81 m/s². That gives the pilot familiar weight and a short climb to orbital speed. The implied density is much higher than Earth's. This is a deliberate compromise.

Use metres, kilograms, seconds and double precision. Let R be the planet radius, g the surface gravity and **r** the displacement from the planet centre.

| Quantity | Calculation |
| --- | --- |
| Gravitational parameter μ | gR² |
| Local up | **r** divided by its length |
| Height of a point above the sphere | length(**r**) − R |
| Gravitational acceleration | −μ **r** / length(**r**)³ |

For the first view, intersect each camera ray with the sphere. A surface grid, sunlight, stars and pad markings let the pilot judge motion. Check the horizon from ground level and orbit. Defer the terrain format until we need hills. The drawn surface, landing gear and altimeter must agree on where the ground is.

## Journey times and gravity

Aim for roughly 10–30 minutes of play on many transfers. Most jobs link the home planet, its moon and stations. A trip to a Mars-like planet should feel like a big contract.

At 1g, a ship that accelerates for 15 minutes and brakes for 15 minutes covers about 7,940 km between stationary endpoints in empty space. Actual routes depend on the motion of both endpoints, gravity and time spent on approach. Fly representative routes before choosing the final distances or adding time acceleration during cruise.

Start with prescribed orbits. Calculate the position and velocity of each body from simulation time. This keeps routes predictable and lets us place planets without mutual perturbations. Try a moon with a radius of 150 km and surface gravity of 0.16g.

For the ship, first try one dominant gravity source per region. Preserve position and velocity when changing reference frames. Account for the motion of a rotating pad. Test for sudden changes in acceleration and check that station orbits remain stable. Compare with gravity from several bodies if the transitions disrupt flight. Full N-body simulation and relativity are outside the first design.
