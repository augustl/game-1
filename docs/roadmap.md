# Playable milestones

**The [opening lunar flight](../README.md#first-flight) and its warehouse shift are playable.** Try the route without coaching. Check whether the [work phone](freight.md#the-work-phone), pad markings and instruments give a new pilot enough information to make an attempt.

## Opening shift

A pilot who lands at North Ridge keeps flying. If the pilot crashes before the first delivery, a rescue crew saves them. The new work order in [Bay 04](freight.md#bay-04) records the rescue and suspended flight clearance. The first shift ends when the player loads one pallet onto another ship. Both outcomes are possible with the normal controls.

Later, give the ground crew a short route back to flying. Try a supervisor who can redirect a worker who wanders off shift or takes too long. Keep instructions in the workplace and make any spoken information available as text. The base should feel like a large, inhabited hometown even if the player can only visit a few work areas.

The flight playground below is still available with `./run --practice`. Milestones 2–5 are planned.

## Death and saved games

**The opening rescue is a one-time story exception.** In the planned career, a fatal accident ends that pilot’s run. The player can load an earlier save or start a new career. There is no automatic respawn, replacement ship or routine rescue after death.

A [blackout](flight.md#pilot-blackout) is temporary. The ship can still be in flight when the pilot wakes up. Test resuming a save during a burn and check that velocity, rotation, fuel, pilot strain and any remaining blackout time survive the load. Preserve the shipment, work order and whether the opening job has ended. Loading a later save must never enable the opening rescue again.

The prototype has no save files yet. R and F5 are playtest controls. The test planet and flights after a successful delivery do not trigger the warehouse rescue.

## 1. Flight playground

**Fly a few kilometres and land back on the pad.** A hard impact can destroy the ship. The pilot can reset immediately and try again.

1. Simulate one ship and one sphere without a window. Test gravity, free fall, coasting, rotation, touchdown and impact.
2. Draw the sphere, grid, pad and cockpit instruments from a single snapshot. Check altitude and the horizon at several points on the sphere.
3. Try the [flight controls](flight.md#controls). Compare two ways to control rotation with the mouse. Test a short hop, a sideways approach and a long braking manoeuvre.
4. Run the [two-loop experiment](architecture.md#the-two-loop-experiment). Check that physics continues during a slow frame and measure how long a control input takes to appear on screen.

The ship starts ready to fly. A later experiment can add a separate [cold and dark start](ship-systems.md). Keep quick resets for flight tests.

## 2. Orbital flight

**Reach orbit, complete a revolution and land.** Add planetary rotation and show the predicted flight path. Mark the highest and lowest points and any expected surface impact. Measure orbit drift over many revolutions. Compare the prediction with the path the ship follows with its engines off.

## 3. Station rendezvous and docking

**Launch, meet a moving station, dock and undock by hand.** Start with a station in low lunar orbit. Show relative velocity, when to brake and how to line up with the port. The pilot must bring the docking hardware into contact.

## 4. Solar system

**Fly from home orbit to the moon and back.** Give the moon a prescribed orbit around the home planet and the planet an orbit around the star. Check that the ship keeps its motion as it moves between reference frames. Fly several routes at different orbital positions before choosing distances and cruise time controls.

## 5. One complete freight job

**Deliver one pallet and get paid.** Leave the cockpit, load and secure the pallet, fly it to another depot, unload it and get a signed receipt. Save and resume during loading to check that the pallet stays in place.

Connect the forklift shift and the flight into one job with one recipient. Try the [other freight procedures](freight.md) once the routine job works.

## From company pilot to ship owner

**Central Freight supplies the [MF-10](flight.md#the-company-freighter) for the first job.** A crash costs the pilot the keys and leads to a forklift shift. The prototype ends before the pilot can earn money or buy a ship.

Try company shifts with assigned routes, a fuel allowance and a rack of empty cells to return. Give the pilot a chance to buy a modest used ship, even one with less capacity than the company vehicle.

Buying a first ship could open up independent contracts on the work phone. The pilot chooses the load, pays for fuel and maintenance, and decides which trips are worth the risk. Keep the [cargo standard](freight.md#one-cargo-standard-across-the-fleet) familiar across the fleet. Check whether choosing the work makes ownership worthwhile on its own.

## Fuel and range

**Give the pilot a finite supply of [dense fuel cells](fuel-cells.md).** First, try a manual cartridge change at a single socket. Check that the player can diagnose a stuck latch with sound off. Then connect fuel use to thrust and ship mass. Compare two journeys to the home planet with different braking reserves. Keep the destination reachable even when the pilot risks running dry on arrival.

## Later experiment with a real phone

**Let players use their own phone as the work phone.** Try a local web app first. A native app is another option if camera access or mounting the phone in a simulator cockpit calls for it. Keep every job playable with the [in-game phone](freight.md#the-work-phone) alone.

1. Pair the phone with a running game. Show the same work order, waybill and live navigation readings on both screens.
2. Send taps back through the same actions as the in-game phone. The simulation owns the job. A second display reads only the phone data it needs from the latest [snapshot](architecture.md#one-owner-for-game-state).
3. Test a landing and a change of duty with both screens visible. Disconnect during loading and reconnect after the pallet is aboard. The phone should show the current receipt without replaying a tap or interrupting the game.
4. Try scanning a pallet label on the monitor with the real phone camera.
