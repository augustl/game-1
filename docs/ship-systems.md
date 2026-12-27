# Start the ship from cold and dark

**Choose Demo / Test → Cold and Dark or run `./run --cold` to start the MF-10 by hand on Pad 01.** The parking brake is set and the fuel cell is in its socket. Stay in the pilot seat. The work phone runs on its own battery. For a quick flight, choose **Demo / Test → Lunar Departure** or run `./run --pad`.

1. Press **2** to look up. Click **BATT**. Check for **BATT 28V** under the switch.
2. Switch on **FEED** and **COOL**. Watch the pressure and flow rise. You need at least **3 bar** and **30 L/M**. The numbers turn green when each pump reaches its minimum.
3. Hold the green **START** button with the left mouse button until the display reads **RUN**. This takes about 1.5 seconds once both pumps are ready. Check for **CELL 28V**.
4. Switch on **AVION** for the flight displays and computer. Set the work lights and signals for departure.
5. With the ship stopped on the pad, dock a phone with the [required flight rating](freight.md#driver-licence) and arm **THRUST**. Press **1** to look forward. Check the oil pressure for both engines. Set 15% throttle and hold **Space** for a [lunar takeoff](flight.md#controls).

Press **F1** for the electrical reference while the ship is on battery power or the displays are dark. **Reset Scenario** in F3 returns you to the powered flight shortcut. To repeat the cold start, shut down or choose Cold and Dark again.

## Recover a failed start

**Check the pump readings and the source under BATT.** The switches keep their positions without power. You can turn the pumps on first and then connect the battery. Releasing START early lets the starter wind down. Hold it again to continue.

**NO FUEL** means the socket is empty or the cartridge is spent. After a [cell change](fuel-cells.md#exchange-a-cartridge), check both pumps and hold **START** again. The new cell stays off until you start it.

If pressure or flow falls below its minimum, the cell stops and thrust disconnects. A connected battery keeps the instruments and gear motor running. Restore the supply, hold **START** until **RUN**, then arm **THRUST** again. You can do this in flight. The ship keeps moving throughout.

## Shut down

**Stop, set PARK and isolate THRUST.** Leave BATT on for a powered shutdown. Press the guarded red **STOP** button and check for **BATT 28V**. Turn off FEED, COOL, the lights and AVION. Disconnect BATT last. Opening the battery switch alone leaves a running cell online.

## Accessory power

**The battery can run the pumps and wheel motors. Only the cell can supply thrust.** AVION controls the flight displays and computer. You can fly manually with AVION off. With both sources disconnected, the gear, wipers and glovebox motor stop in place. The rear door controls remain available.

The [cockpit meters](flight.md#cockpit-switches) show the source and current on the 28 V bus. With the cabin at its set temperature, both pumps, avionics and cabin lights draw 12 A together. The starter adds 35 A, headlights 30 A, floodlights 20 A and gear motor 40 A while moving.

The prototype uses a battery for startup and has no separate auxiliary power unit. Voltage stays at 28 V. The game does not yet charge accessory use against flight fuel, drain the battery or simulate overloads.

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

The aisle lamps show the closed and locked positions separately. **SEAL FAULT** records a leak during the last pressure test. The **LOCKS** window beside the cabin light switch still reports only the pallet restraint.

While the contacts touch, the overhead gauge shows pressure in the small gap at the seal. The sign on the warehouse shows the pressure inside the bridge. The overhead **ORBIT** switch operates the separate station latch.
