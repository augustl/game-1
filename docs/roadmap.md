# Playable milestones

**Next, unload the same pallet at North Ridge and obtain a signed receipt.** The [opening shift](../README.md#from-bay-04-to-pad-01) now connects loading, boarding, taxi and flight. Keep the work phone, markings and instruments as the player's sources of information. Build orbital flight when a delivery needs it.

## Opening shift

Dispatch 17 starts on the forklift with one pallet left to load. A pilot who lands on Pad 02 keeps flight clearance. If the pilot crashes before the first delivery, a rescue crew saves them. The new work order in [Bay 04](freight.md#bay-04) records the rescue and suspended flight clearance. The shift ends when the player secures the last pallet on another ship and shuts the hatch. Both outcomes are possible with the normal controls.

Later, give the ground crew a short route back to flying. Try a supervisor who can redirect a worker who wanders off shift or takes too long. Keep instructions in the workplace and make any spoken information available as text. The base should feel like a large, inhabited hometown even if the player can only visit a few work areas.

Try the route with a first-time pilot and no coaching. Watch how they find the destination, judge when to brake and work out what to do after a crash. Revisit traffic and other approach hazards after that playtest.

## 1. Flight playground

**Playable with `./run --practice`.** Fly a few kilometres and land back on the pad. A hard impact can destroy the ship. The pilot can reset immediately and try again.

1. Simulate one ship and one sphere without a window. Test gravity, free fall, coasting, rotation, touchdown and impact.
2. Draw the sphere, grid, pad and cockpit instruments from a single snapshot. Check altitude and the horizon at several points on the sphere.
3. Try the [flight controls](flight.md#controls). Compare two ways to control rotation with the mouse. Test a short hop, a sideways approach and a long braking manoeuvre.
4. Run the [two-loop experiment](architecture.md#the-two-loop-experiment). Check that physics continues during a slow frame and measure how long a control input takes to appear on screen.

The ship starts ready to fly. A later experiment can add a separate [cold and dark start](ship-systems.md). Keep quick resets for flight tests.

## 2. Walk between vehicles

**Playable in Bay 04.** Load the last pallet, withdraw the forks, walk to the rear switch box and secure the cargo. Lower the airstair and inspect the cargo from either aisle. The pilot can return to the forklift before departure without changing jobs. The [ground controls](freight.md#disconnect-and-taxi) release the sealed bridge for taxi to Pad 01. Both depots accept the first [standard docking port](freight.md#standard-docking-ports).

The first MF-10 is a local day cab. Keep the service controls within reach and leave the centreline for standard freight. Try a bunk, compact washroom and galley on a future long-haul variant.

For longer trips around a base, try a [moon buggy](freight.md#ground-vehicles) between warehouses. Keep the first walk short enough to test on foot.

## 3. Complete a lunar freight job

**Deliver one marked pallet from Central to North Ridge and get paid.** Use a routine work order so the opening challenge can still start in flight-ready condition. Keep both depots small and reuse the existing route.

1. Match the pallet to the waybill. Load the MF-10, secure the pallet and park the forklift.
2. Board the ship. Check the change in loaded mass on the hover gauge and allow for it when braking.
3. Land at North Ridge, reverse to the buffers and connect the bridge. The work order stays open while the pallet is aboard.
4. Release the restraints. Use the receiving depot's forklift to unload the same pallet. Find the recipient, get a signature and check the payment on the phone.

Verify that the wrong pallet cannot complete the job and that the same receipt cannot pay twice. Save and resume with the pallet on the forks and again with it secured. Try [other freight procedures](freight.md#a-complete-lunar-delivery) after the routine job works.

## 4. Orbital flight

**Reach lunar orbit, complete a revolution and land.** Start this work when preparing the first station delivery. The existing flight test already checks a circular orbit around the practice planet. Keep it passing during surface work.

Give the pilot enough fuel for the return burn. Show the predicted flight path, highest and lowest points and expected surface impact on a cockpit instrument. Add surface rotation and test landing on a moving pad. Measure orbit drift over many revolutions. Compare the prediction with the path the ship follows with its engines off.

## 5. Station rendezvous and docking

**Take a shipment to a station in low lunar orbit, dock and undock by hand.** Show relative velocity, when to brake and how to line up with the port. The pilot must bring the docking hardware into contact.

## 6. Solar system

**Carry freight between the moon and home orbit and fly back.** Give the moon a prescribed orbit around the home planet and the planet an orbit around the star. Check that the ship keeps its motion as it moves between reference frames. Fly several routes at different orbital positions before choosing distances and cruise time controls.

## Death and saved games

**The opening rescue is a one-time story exception.** In the planned career, a fatal accident ends that pilot’s run. The player can load an earlier save or start a new career. There is no automatic respawn, replacement ship or routine rescue after death.

A [blackout](flight.md#pilot-blackout) is temporary. The ship can still be in flight when the pilot wakes up. Test resuming a save during a burn and check that velocity, rotation, fuel, pilot strain and any remaining blackout time survive the load. Preserve the shipment, work order and whether the opening job has ended. Loading a later save must never enable the opening rescue again.

The prototype has no save files yet. R and F5 are playtest controls. The test planet and flights after a successful delivery do not trigger the warehouse rescue.

## From company pilot to ship owner

**Central Freight supplies the [MF-10](flight.md#the-company-freighter) for the first job.** A crash costs the pilot the keys and leads to a forklift shift. The prototype ends before the pilot can earn money or buy a ship.

Try [cleaning and inspection jobs](freight.md#cleaning-and-inspection-ideas) once the pilot can walk around a parked ship.

Try company shifts with assigned routes, a fuel allowance and a rack of empty cells to return. Give the pilot a chance to buy a modest used ship, even one with less capacity than the company vehicle.

Buying a first ship could open up independent contracts on the work phone. The pilot chooses the load, pays for fuel and maintenance, and decides which trips are worth the risk. Keep the [cargo standard](freight.md#one-cargo-standard-across-the-fleet) familiar across the fleet. Check whether choosing the work makes ownership worthwhile on its own.

Keep the [flight computer](flight.md#flight-computer) standard on the MF-10. Try AR glasses as personal equipment the pilot can take between vehicles. They are available for testing in the lunar developer menu. Keep every route flyable with the panel alone.

## Fuel and range

**Dispatch 17 uses a partly spent [fuel cell](fuel-cells.md).** The next step is a manual cartridge change at a single socket. Check that the player can diagnose a stuck latch with sound off. Later, compare two journeys to the home planet with different braking reserves. Keep the destination reachable even when the pilot risks running dry on arrival.

## Later experiment with a real phone

**Let players use their own phone as the work phone.** Try a local web app first. A native app is another option if camera access or mounting the phone in a simulator cockpit calls for it. Keep every job playable with the [in-game phone](freight.md#the-work-phone) alone.

1. Pair the phone with a running game. Show the same work order, waybill and selected tab on both phones. Keep the ship’s instruments separate.
2. Send taps back through the same actions as the in-game phone. The simulation owns the job. A second display reads only the phone data it needs from the latest [snapshot](architecture.md#one-owner-for-game-state).
3. Test a landing and a change of duty with both screens visible. Disconnect during loading and reconnect after the pallet is aboard. The phone should show the current receipt without replaying a tap or interrupting the game.
4. Try scanning a pallet label on the monitor with the real phone camera.
