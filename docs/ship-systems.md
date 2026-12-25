# Start the ship from cold and dark

The pilot should be able to start with the ship powered down and bring each system online from the cockpit. Keep a ready-to-fly option for short sessions and flight tests. The default for normal play is still open.

**Every switch should have a job.** A pilot who understands the ship should be able to work out why the drive will not start from the instruments. The checklist helps the pilot learn those dependencies.

## Accessory power

**The MF-10 starts with accessory power on.** In Bay 04 the thrusters are isolated. The overhead controls operate the parking brake, orbital latch and thrust enable. The [rear panel](freight.md#disconnect-and-taxi) operates the cargo shutter and loading bridge. LOCKS shows the position of the manual pallet restraint. The [stick selector](flight.md#steering-modes) connects the stick to the wheel motors and steering in TAXI. The airstair controls sit on the outside pillar and the left aisle wall. The flight shortcuts start with thrust enabled. The meter above the [switches](flight.md#cockpit-switches) shows the source, voltage and current on the 28 V accessory bus. CELL means the fuel cell supplies electricity as well as propulsion. BATT means the backup battery supplies accessories after the cell runs dry. The battery cannot power the engines.

With the cabin at its set temperature and the interior lights on, the meter reads 12 A. The headlights add 30 A and the floodlights add 20 A. The gear motor draws another 40 A while moving. The wipers, glovebox motor, exterior signals and climate control also change the reading.

These are prototype load estimates. The bus stays at 28 V. The game does not yet charge accessory use against flight fuel, drain the backup battery or simulate overloads.

## Cargo monitors

**The monitor left of the pilot and the one above the airstair controls have independent selectors.** Use the buttons below either screen. The cab starts on **REAR** and the aisle starts on **BAY**. Both keep their settings when you move.

| Lens | What to look for |
| --- | --- |
| HOLD | Look along the pallet tops towards the cargo shutter. Check the last pallet and watch the hatch move. |
| REAR | Look aft at the reversing marks and bridge. Two lights show buffer contact. White flags move inward with the clamps. The lower bar fills as the seal gap reaches 101 kPa. A solid upper bar means the bridge shutter is fully open. |
| BAY | Look across the bridge at the ship from the warehouse. The picture appears as the dashboard lights **DOCK RDY**. It lasts through retraction. When the contacts separate, **NO LINK** replaces the picture. |

The ship cameras look aft, so port appears on the right. REAR uses a simple horizon beyond the depot. Use the main instrument for [orbital docking](flight.md#orbital-docking).

## Wired dock controls

**The orange DOCK button beside the airstair sends a request through the reversing contacts.** The monitors only select pictures. The warehouse operates the bridge, clamps, seal valves and pressure shutter. The ship operates its own hatch and airstair. The work phone has no connection to either machine.

Stop, set **PARK**, isolate **THRUST** and shut both doors. To release the bridge, lock the hatch from outside and the airstair from inside. Click once to [connect or release](freight.md#disconnect-and-taxi). The line under the **BAY** picture shows the bridge motion or an interlock such as **ROLLING**, **PARK OFF** or **HATCH OPEN**. Clear the cause and press **DOCK** again.

The aisle lamps show the closed and locked positions separately. **SEAL FAULT** records a leak during the last pressure test. The overhead **LOCKS** window still reports only the pallet restraint.

While the contacts touch, the overhead gauge shows pressure in the small gap at the seal. The sign on the warehouse shows the pressure inside the bridge. The overhead **ORBIT** switch operates the separate station latch.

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
