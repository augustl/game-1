# Flight and world design

The pilot controls thrust and rotation independently. In empty space, you can turn the ship around and keep travelling in the same direction. To slow down, apply thrust against your direction of travel.

The fictional drive can run for the whole trip. It has a finite thrust output. The pilot has to allow time to brake, and excessive loads can damage the ship. There is no arbitrary speed limit, automatic braking or hidden damping. All travel stays within one hand-built solar system.

## Engine ratings

**Use the main engine to build speed and to brake after turning around.** At full thrust one second on W adds about 54 m/s. Cancelling that change with S alone takes 55 seconds. These figures assume a fixed heading and ignore gravity along the flight path.

| Input | Engine | Force at 100% | Acceleration on the 10 tonne ship |
| --- | --- | ---: | ---: |
| W | Main | 539.55 kN | 5.5g |
| Space | Lift | 122.625 kN | 1.25g |
| S, A, D or Left Ctrl | Manoeuvring jet | 9.81 kN per axis | 0.1g |
| Shift and W, A, S or D | Fine control | 1.962 kN per axis | 0.02g |

The wheel scales each engine from zero to its rated force. Independent engines can fire together. The small jets model a control function only. The prototype does not simulate gas tanks or propellant consumption.

For a level turn from rest, hold Q for five seconds and then E for five seconds. The first burn builds yaw rate and the second cancels it. At 7.2 degrees per second squared, that turns the ship 180 degrees. Keep enough lift during the turn to stay clear of the ground.

## The first landing

Start on a marked pad on a stationary, airless planet. Full lift gives about 0.25g of upward acceleration after gravity. With the ship upright near the pad, hold Space at 80% thrust to roughly balance gravity. The white mark on the gauge shows that setting.

**Balancing gravity will not stop a descent.** If you are falling at 10 m/s, you will keep falling at about 10 m/s. Apply more thrust to slow down. Reduce it again as you reach the pad.

Measure clearance at the landing gear. At contact, check descent speed, sideways speed and tilt. The test limits are 3 m/s down, 2 m/s sideways and 12 degrees of tilt. Hitting a beacon destroys the ship. The gear uses a simple contact envelope. The prototype does not simulate individual struts or structural damage from sustained thrust. Measure the g-load the pilot feels from thrust and contact forces. The meter should read zero in free fall.

## Controls

Press H for help. Help pauses the simulation. The ship also pauses when the window loses focus. Press P to resume. All thrust directions are relative to the ship.

| Input | Action |
| --- | --- |
| W / S | Thrust forward / backward |
| A / D | Strafe left / right |
| Space / Left Ctrl | Thrust up / down |
| Click / Esc | Capture / release the mouse |
| Mouse vertical / horizontal | Pitch / roll |
| Arrow keys | Pitch / roll without the mouse |
| M / C | Switch mouse mode / centre the virtual stick |
| Q / E | Yaw |
| Scroll wheel or minus / plus | Change thrust by 5 percentage points per step |
| Hold Shift | Use fine horizontal jets and 20% rotation input. Change thrust in 1 point steps |
| Hold right mouse button | Look around the cockpit |
| V | Toggle the downward gear camera |
| P / H | Pause / show controls |
| R | Reset the flight test |

**Release W before releasing Shift.** While you hold Shift, the gauge reads FINE JETS and W uses a small forward jet. Releasing Shift with W held fires the main engine. Lift stays available at the selected throttle in both modes.

Releasing a movement key cuts thrust on that axis. The mouse starts in virtual stick mode. Mouse displacement from the centre commands torque. Moving back to the centre cuts torque. The pilot must apply opposite torque to stop the rotation.

Press M for impulse mode. Each mouse movement applies a short angular impulse. Move the mouse back to cancel the rotation. C centres the virtual stick without stopping rotation. Try swapping yaw and roll during docking. Map hardware to three translation axes and three rotation axes so that a controller or a hands-on throttle and stick (HOTAS) can use the same simulation.

## Cockpit guidance

The cockpit shows altitude, vertical and horizontal speed relative to the surface, thrust setting, felt g and angular rates. The pitch ladder marks the local horizon. A green circle with wings marks the direction of travel when it is in view.

STOP DIST estimates how much height the ship needs to arrest its descent with upward thrust at the current setting and attitude. It assumes constant braking acceleration and an immediate burn. A red warning means the available distance or thrust is insufficient. Later, show predicted paths and burns. The pilot still flies each manoeuvre.

## The test planet

Use a sphere with a radius of 600 km and surface gravity of 9.81 m/s². That gives the pilot familiar weight and a short climb to orbital speed. The implied density is much higher than Earth's. This is a deliberate compromise.

Use metres, kilograms, seconds and double precision. Let R be the planet radius, g the surface gravity and **r** the displacement from the planet centre.

| Quantity | Calculation |
| --- | --- |
| Gravitational parameter μ | gR² |
| Local up | **r** divided by its length |
| Height of a point above the sphere | length(**r**) − R |
| Gravitational acceleration | −μ **r** / length(**r**)³ |

The fragment shader intersects each camera ray with the sphere. A surface grid, sunlight, stars and pad markings let the pilot judge motion. Check the horizon from ground level and orbit. Defer the terrain format until we need hills. The drawn surface, landing gear and altimeter must agree on where the ground is.

## Journey times and gravity

Aim for roughly 10–30 minutes of play on many transfers. Most jobs link the home planet, its moon and stations. A trip to a Mars-like planet should feel like a big contract.

At 1g, a ship that accelerates for 15 minutes and brakes for 15 minutes covers about 7,940 km between stationary endpoints in empty space. Actual routes depend on the motion of both endpoints, gravity and time spent on approach. Fly representative routes before choosing the final distances or adding time acceleration during cruise.

Start with prescribed orbits. Calculate the position and velocity of each body from simulation time. This keeps routes predictable and lets us place planets without mutual perturbations. Try a moon with a radius of 150 km and surface gravity of 0.16g.

For the ship, first try one dominant gravity source per region. Preserve position and velocity when changing reference frames. Account for the motion of a rotating pad. Test for sudden changes in acceleration and check that station orbits remain stable. Compare with gravity from several bodies if the transitions disrupt flight. Full N-body simulation and relativity are outside the first design.
