# The commute to Central

**Proposal for New Game. Wake up in Flat 3C with Dispatch 17 already on the phone.** Take the elevator to the main level, catch a tram to Central Freight and walk into work. Find a free forklift, collect the pump and load the assigned MF-10. From there the [existing flight and delivery](freight.md) continue.

Try the opening under Demo / Test first. Keep [Off Duty](../README.md#off-duty-demo) separate and retain `./run --forklift` for quick loading tests.

## Give the player an address

Start on the bunk in a windowless version of Flat 3C. Let the player look around and get up. Try starting with the phone in hand, open to [WMS Mobile](freight.md#the-work-phone). The player can read the order or put it away immediately.

Use the same names on the order and in the world. For the [default shift](../data/shift.toml), try these fields.

| Work order | Where the player sees it again |
| --- | --- |
| Central Freight | Platform sign and tram destination |
| Bay 04 | Staff entrance and loading bridge |
| A-12-2 | Aisle A, rack 12, shelf 2 |
| Pump assembly · CENTRAL-000017 | Document sleeve on the pallet |
| MF-10 · Fleet 17 | Dock assignment board and ship hull |
| North Ridge · Pad 02 | Flight computer and destination signs |

The order records the assignment. It cannot tell which forklift is free, where someone left a pallet or what went into the hold.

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

## Walk into the existing freight game

Enter through a staff passage beside the parking area. Try two usable forklifts in marked spaces, with one left on charge. Make the plug and the empty seats visible. Either truck can do the job once unplugged and operated with a docked [Class F licence](freight.md#driver-licence).

Put the pump on a reachable shelf among other movable loads. Leave room to approach squarely, lift clear, back out and turn. Let the driver check the sleeve with the scanner, take the wrong pallet or drive away empty. The dock board lists fleet numbers beside bay numbers. Other working bays can be visible across the yard while Bay 04 remains the first playable berth.

**Create the freight job once, at wake-up.** Walking through the staff entrance or sitting in a forklift must preserve the phone, licence, ship, trucks and cargo. The [current start](../src/dispatch.cpp) creates a fresh bay with a seated driver and the pump directly ahead. Reuse its freight setup at the start of the session. Never run it again on arrival.

## Build and playtest in this order

1. **Start on foot at the staff entrance.** Test the parking area, shelf and berth first. Drive either truck, swap halfway through and finish a delivery and return job. Check that a wrong scan leaves the equipment usable.
2. **Add the station and tram.** Test the route with a plain carriage before staging traffic. Miss a departure, stand in the doorway and ride past the stop. Check that the order survives each detour.
3. **Add the flat, hallway and elevator.** Try every door with the phone put away. Test the whole trip without sound or coaching. Record the first wrong turn and which sign or phone field the player looked for.
4. **Test New Game with first-time players.** If they lose the route, change the wording, sight lines or layout at that decision. Keep the job off the HUD. Check that the existing rescue and warehouse retest still work without repeating the commute.
