# Playable milestones

**Playtest [the staff entrance at Central](opening.md).** Watch whether a new driver can find a free forklift, collect the right pallet and load the assigned ship using the work order and depot signs. Keep [save and resume](#3-complete-a-lunar-freight-job) as the next freight milestone.

## Opening shift

**[A scenario sets the starting conditions in an open world.](game-design.md)** Dispatch 17 starts on foot with the work order open. Pick either forklift from the charging area and collect the pump from the shelf. You can change vehicles, leave freight behind or fly elsewhere. A crash before landing the pump on Pad 02 costs the pilot [Class C](freight.md#driver-licence) and returns them to Bay 04. The work order stays open until the receiver signs.

Let the player report events to dispatch. Pickup confirmation is optional today. Later, a contract may ask the pilot to report departure by phone. A missing report can affect the paperwork or the fee. The ship still works.

Extend the route computer to let a pilot near a station select Home, choose a landing site and plan the burns. The pilot can already leave the station and fly between worlds manually. Test a diversion with the original order still open.

Try the route with a first-time pilot and no coaching. Watch how they find the destination, judge when to brake and work out what to do after a crash. Revisit traffic and other approach hazards after that playtest.

## 1. Flight playground

**Playable with `./run --practice`.** Fly a few kilometres and land back on the pad. A hard impact can destroy the ship. The pilot can reset immediately and try again.

1. Simulate one ship and one sphere without a window. Test gravity, free fall, coasting, rotation, touchdown and impact.
2. Draw the sphere, grid, pad and cockpit instruments from a single snapshot. Check altitude and the horizon at several points on the sphere.
3. Try the [flight controls](flight.md#controls). Compare two ways to control rotation with the mouse. Test a short hop, a sideways approach and a long braking manoeuvre.
4. Run the [two-loop experiment](architecture.md#the-two-loop-experiment). Check that physics continues during a slow frame and measure how long a control input takes to appear on screen.

Choose **Demo / Test** then [Cold and Dark](ship-systems.md) to start the ship from the overhead panel. Lunar Departure and quick resets still start ready to fly.

## 2. Walk between vehicles

**Playable in Bay 04.** Load the last pallet, withdraw the forks, secure the cargo with the lever beside the pallet. Lower the airstair and inspect the cargo from either aisle. The pilot can return to the forklift before departure without changing jobs. The [ground controls](freight.md#disconnect-and-taxi) release the sealed bridge for taxi to Pad 01. Both depots accept the first [standard docking port](freight.md#standard-docking-ports).

The [cargo monitors](ship-systems.md#cargo-monitors) and [landing display](flight.md#landing-display) work at both depots. Next, try [independent deck catches](freight.md#pallet-restraint-proposal) and [powered pallet handling](freight.md#move-a-pallet-through-the-hold) in two adjacent positions.

The first MF-10 is a local day cab. Keep the service controls within reach and leave the centreline for standard freight. Try a bunk, compact washroom and galley on a future long-haul variant.

**[Off Duty](../README.md#off-duty-demo) is a separate experiment.** Walk or ride the shuttle from Flat 3C to Market. The concourse has a meal dispenser, a sample freight board and a ship showroom. Residents walk between the stops. The residential district has no entrance in either warehouse.

The [commute proposal](opening.md) is on hold. A commuter line would connect the residential station to a staff entrance at Central Freight.

For longer trips around a base, try a [moon buggy](freight.md#ground-vehicles) between warehouses. Keep the first walk short enough to test on foot.

## 3. Complete a lunar freight job

**Playable on both legs.** Scan the pump’s paperwork, load it and fly to North Ridge. Dock, unload with the local forklift and scan the receiver’s ID for a signed receipt. Try the [return jobs](freight.md#choose-a-return-load) with a pallet, a hand-carried carton or both. Use `./run --receiving` to skip to the first unloading.

The phone keeps a separate scan, pickup report and [broker bonus](freight.md#premium-gig-apps) for each open job. Include installed apps, broker accounts and payment history in a saved shift. Drivers can also move [unassigned stock](freight.md#side-lane-stock) between depots. Each signed exchange posts a fresh waybill for the trip back. Depots replace spent cells left in the rack when the bridge stows. Stock, fuel and credits last until reset or exit.

The driver currently collects packed shipments. Later, try a separate packing job that builds the shipment from stock and issues its waybill. Keep the shipment ID independent of the product code and storage bin.

**Next, save with the pallet on the forks, again with it secured and once more after payment.** Verify that resuming preserves both depots, the carried item, fuel, scan history and completed jobs. Try moving a carton to the wrong shelf, closing the app mid-transfer and collecting an old receipt twice.

## 4. Orbital flight

**Reach lunar orbit, complete a revolution and land.** Start this work when preparing the first station delivery. The existing flight test already checks a circular orbit around the practice planet. Keep it passing during surface work.

Give the pilot enough fuel for the return burn. Show the predicted flight path, highest and lowest points and expected surface impact on a cockpit instrument. Add surface rotation and test landing on a moving pad. Measure orbit drift over many revolutions. Compare the prediction with the path the ship follows with its engines off.

## 5. Station rendezvous and docking

**The final approach and release are playable with `./run --orbit`.** The pilot backs into a moving station using the aft camera and relative motion instruments. At contact a short slide can take up the remaining alignment error. Both lunar stations accept the MF-10.

Next, start on the surface, match the station’s orbit and reach the port with fuel left for the return. Test the seal and pressure interlocks before opening the shutters. Add a way to move and restrain freight in free fall, then try a delivery and a return load.

## 6. Solar system

**Travel between the moon and Home is playable.** Try the [transfer and low pass](flight.md#fly-between-worlds). The moon and its stations move around Home. The ship crosses both ways without a loading screen.

Next, plan a departure from the surface, brake into home orbit and deliver freight with a finite supply of fuel. Test routes at different lunar positions before choosing cruise controls. An orbit around the star and travel to another planet come later.

## Death and saved games

**The opening rescue is a one-time story exception.** In the planned career, a fatal accident ends that pilot’s run. The player can load an earlier save or start a new career. There is no automatic respawn, replacement ship or routine rescue after death.

A [blackout](flight.md#pilot-blackout) is temporary. The ship can still be in flight when the pilot wakes up. Test resuming a save during a burn and check that velocity, rotation, fuel, pilot strain and any remaining blackout time survive the load. Preserve the shipment, work order and whether the opening job has ended. Loading a later save must never enable the opening rescue again.

The prototype has no save files yet. Reset Scenario in F3 and New Run on F5 are playtest controls. The test planet and flights after a successful delivery do not trigger the warehouse rescue.

## From company pilot to ship owner

**Central Freight supplies the [MF-10](flight.md#the-company-freighter) for the first job.** After the opening rescue, the driver keeps Class T, Class F and the original order. The [warehouse training terminal](freight.md#vector-school) offers the two exercises needed to regain Class C. It also certifies ground handling, forklift, orbital and interplanetary operators. Buying a ship is still planned.

**Idea for maintenance jobs.** A mechanic with Class T could move other people’s ships between inspection, wash and repair bays. Owners could be NPCs or other players in a shared world. The job would require no flight rating.

The [service lock](freight.md#service-the-main-and-lift-drives) has a lift, a wash lance and replaceable drive parts. Keep the service record and the spare parts with the ship and depot when saving a shift. Next, let the pilot drive into the service lock, close the pressure doors and bring the bay up to pressure before getting out. Try [inspection jobs](freight.md#cleaning-and-inspection-ideas) later.

When we model the drives in more detail, add engine readings that help the pilot diagnose a loss of thrust. Keep [SET and ACT](flight.md#left-armrest) together on the forward panel so the pilot can compare them with the hover mark during landing.

**Keep exterior repairs in the pressurized service lock for now.** The driver wears ordinary work clothes. Later, consider whether a long-haul ship should carry a suit and airlock for emergency repairs in space. A small freighter like the MF-10 might have to call for a tow. This remains an open design question.

Try company shifts with assigned routes, a fuel allowance and a rack of empty cells to return. Give the pilot a chance to buy a modest used ship, even one with less capacity than the company vehicle.

Buying a first ship could open up independent contracts on the work phone. The pilot chooses the load, pays for fuel and maintenance, and decides which trips are worth the risk. Keep the [cargo standard](freight.md#one-cargo-standard-across-the-fleet) familiar across the fleet. Check whether choosing the work makes ownership worthwhile on its own.

Keep the [flight computer](flight.md#flight-computer) standard on the MF-10. Try AR glasses as personal equipment the pilot can take between vehicles. They are available for testing in the lunar developer menu. Keep every route flyable with the panel alone.

## Fuel and range

**Dispatch 17 uses a partly spent [fuel cell](fuel-cells.md).** Both warehouses have a spare for the rear socket. Next, try a mechanical latch and check that the player can diagnose a fault with sound off. Later, compare two journeys to the home planet with different braking reserves. Keep the destination reachable even when the pilot risks running dry on arrival.

## Later experiment with a real phone

**Let players use their own phone as the work phone.** Try a local web app first. A native app is another option if camera access or mounting the phone in a simulator cockpit calls for it. Keep every job playable with the [in-game phone](freight.md#the-work-phone) alone.

1. Pair the phone with a running game. Show the same work order, waybill and selected tab on both phones. Keep the ship’s instruments separate.
2. Send taps back through the same actions as the in-game phone. The simulation owns the job. A second display reads only the phone data it needs from the latest [snapshot](architecture.md#one-owner-for-game-state).
3. Test a landing and a change of duty with both screens visible. Disconnect during loading and reconnect after the pallet is aboard. The phone should show the current receipt without replaying a tap or interrupting the game.
4. Try scanning a pallet label on the monitor with the real phone camera.
