# Starting Dispatch 17

**New Game starts inside the staff door at Central Freight.** Only the CT-4 screen is lit while the phone boots. The warehouse fades in behind the home screen. The operator taps [WMS Mobile](freight.md#the-work-phone) and leaves the first gig for the player to open. The player can put the phone away immediately or choose another app on the home screen. Resets skip the boot sequence. The game leaves the journey to work unspecified.

## Shared forklifts

Central parks two trucks beside the entrance. Either can take the [first load](freight.md#bay-04). Drivers choose a truck by looking at the seat, plug and charge lamps. The order assigns a ship. It says nothing about which forklift to take or where the last driver left it.

Plan enough serviceable trucks for the workers on duty. Keep the charging posts and service bench together, with space behind the counterweights for people to reach the plugs. Leave the centre lane clear for turning and keep the staff crossing behind the parked trucks. The bench currently supports battery recovery. Try inspection and repair work here later.

## Follow the work order

| Work order | Where to look |
| --- | --- |
| Central / Bay 04 | Sign over the loading bridge |
| MF-10 / Fleet 17 | Assignment plate above the bay number |
| A-2-03 | Row A, upper level, third position from the left as you face the row |
| SH-41001 | Shipment ID on the pump’s sleeve and waybill |
| North Ridge 02 | Flight computer and destination signs |

Test the opening with first-time players. Watch for the first place they lose their bearings and improve the sight line or wording there. Keep the job off the HUD. Try swapping trucks, scanning the wrong pallet and leaving empty. The machinery should keep working.

Use `./run --forklift` for quick loading tests. Keep [Off Duty](../README.md#off-duty-demo) separate.

## Deferred idea for the commute

Try a longer opening under Demo / Test if we revisit the journey to work. Start on the bunk in a windowless version of Flat 3C. Create the [freight job](../src/dispatch.cpp) once at wake-up. Walking through the staff door must preserve the order, licence, ship, trucks and cargo.

## Leave the building

Give every flat the same numbered door, reader and open button. Try a short-range key on the phone that works from the hallway with the phone in a pocket. The reader at 3C recognises the tenant. Pressing the button opens the door. Other readers show a closed padlock and give a short denial tone. The inside handle always lets the tenant out.

The hall leads to one elevator. Call it, step inside and press **MAIN**. Make MAIN the only working destination in the first build. Fit blank covers over the unused positions. Show the floor and direction above the doors. At the bottom, the doors open facing the **Central Freight** platform.

## Let the tram show the job

**Try a 45-second ride with one detail worth recognising later.** Just before the stop, the player sees the number 17 on a dirty MF-10 backed into Bay 04. A minute later they can walk up to the same ship from the other side of the loading bridge.

| Time to try | What happens outside |
| --- | --- |
| 0–10 s | The car leaves the lit platform. Reflections fade as the tunnel opens onto the lunar surface. |
| 10–25 s | A loaded freighter climbs across the cutting. Its landing lights catch a sheet of dust below the tram windows. |
| 25–35 s | A second ship waits at a crossing. Blue taxi lights pass across the carriage as the tram curves into the depot. |
| 35–45 s | The car slows beside the loading bays. The fleet numbers come into view, then the **Central Freight** signs. |

Time the background traffic to the tram’s position. Use simple paths for the passing ships. Show the actual berth and its occupant on the final bend. Keep the player free to walk, look away or spend the whole ride reading the phone. A missed tram comes back. Put the stop name inside the car and on the platform so the trip works with sound off.
