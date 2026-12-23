# Start the ship from cold and dark

The pilot should be able to start with the ship powered down and bring each system online from the cockpit. Keep a ready-to-fly option for short sessions and flight tests. The default for normal play is still open.

**Every switch should have a job.** A pilot who understands the ship should be able to work out why the drive will not start from the instruments. The checklist helps the pilot learn those dependencies.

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
