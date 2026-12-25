# Start the ship from cold and dark

The pilot should be able to start with the ship powered down and bring each system online from the cockpit. Keep a ready-to-fly option for short sessions and flight tests. The default for normal play is still open.

**Every switch should have a job.** A pilot who understands the ship should be able to work out why the drive will not start from the instruments. The checklist helps the pilot learn those dependencies.

## Accessory power

**The MF-10 starts with accessory power on.** In Bay 04 the thrusters are isolated. The [overhead controls](freight.md#disconnect-and-taxi) operate the shutter, parking brake, loading bridge connection and thrust enable. LOCKS shows the position of the manual pallet restraint. The [stick selector](flight.md#steering-modes) connects the stick to the wheel motors and steering in TAXI. The airstair controls sit on the outside pillar and the left aisle wall. The flight shortcuts start with thrust enabled. The meter above the [switches](flight.md#cockpit-switches) shows the source, voltage and current on the 28 V accessory bus. CELL means the fuel cell supplies electricity as well as propulsion. BATT means the backup battery supplies accessories after the cell runs dry. The battery cannot power the engines.

With the cabin at its set temperature and the interior lights on, the meter reads 12 A. The headlights add 30 A and the floodlights add 20 A. The gear motor draws another 40 A while moving. The wipers, glovebox motor, exterior signals and climate control also change the reading.

These are prototype load estimates. The bus stays at 28 V. The game does not yet charge accessory use against flight fuel, drain the backup battery or simulate overloads.

## Wired dock controls

**The DOCK rocker sends a request through physical contacts on the reversing buffers.** The warehouse operates the bridge, clamps, seal valves and pressure shutter at the ship end of the bridge. The ship controls its own hatch and airstair. The work phone has no connection to either machine.

With the ship stopped, **PARK** set and **THRUST** isolated, click once to [connect or release](freight.md#disconnect-and-taxi). While the contacts touch, the overhead shows the bridge operation and its steady 101 kPa pressure. The strips on the moving shutter guides show pressure in the gap between the shutter and the ship. The warehouse sign uses the depot's own sensors. The taxi instrument measures alignment against the surveyed berth even before contact.

## Dock camera proposal

**Try a small left dash monitor with two physical camera selectors.** HOLD looks along the load deck towards the shutter. REAR looks past the sill at the buffers, alignment marks and bridge. Put the hatch rocker beside the monitor where the pilot can watch the shutter move.

Keep a physical DOCK control to request a connection or release. Use the existing lamps on the dock to show contact, movement and a fully open bridge. Keep the pressure gauge in frame. Show a mechanical flag as well as colour so a driver can read the result in monochrome. Check that a driver reversing at night can distinguish a missed contact, a moving shutter and a clear bridge without a text prompt.

Start with the forklift camera resolution and render only the selected feed when the screen is visible. Keep the monitor independent of the work phone.

## A possible departure

The first design to try uses a battery, an auxiliary power unit (APU) and a cooling loop. The [fuel cells](fuel-cells.md) supply the drive once it is running. A battery or ground connection powers the first controls. Check that a cell is seated and locked before pressurizing the feed line.

| Pilot action | Expected response |
| --- | --- |
| Connect the battery or ground power | The electrical panel lights up. The pilot can check voltage. |
| Start the APU | The auxiliary supply comes online and can carry the pumps. |
| Switch on the coolant pumps | The flow gauge rises. The drive can start once flow is sufficient. |
| Check the cell lock and start the main power supply | The main bus takes the load. The pilot can disconnect external power. |
| Power the flight instruments and check the controls | The pilot can verify the instruments and confirm that thrust demand is zero. |
| Arm the thrusters | The ship accepts thrust commands. |

These components are proposals. Choose pumps and startup checks that serve the final drive design. A ship with adequate ground power might skip the APU entirely.

## What happens if the pilot skips a step?

Suppose the pilot tries to start the drive with the pumps off. The drive stays off. The panel shows low coolant flow. The pilot can start the pumps, check the gauge and try again without restarting the whole procedure.

The simulation checks actual power, coolant flow and control positions. The display reads those same facts. A ready-to-fly start supplies a valid initial state with the same systems running. A saved flight preserves the actual switch positions and system state.

## First test

Start from a dark panel, recover from a missed pump check and reach the same flight-ready state as a quick start. After landing, disarm the thrusters and shut down safely. This test comes after the [first flight](roadmap.md#1-flight-playground).
