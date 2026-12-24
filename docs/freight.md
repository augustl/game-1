# Freight operations

**The first job is to fly a pump assembly from Central to North Ridge.** Three pallets are aboard. You start in the forklift facing the fourth. A safe landing on Pad 02 with the fourth pallet aboard counts as delivery. If you crash first, a crew rescues you. Dispatch suspends your flight clearance and assigns you to load another ship at Central. This [rescue](roadmap.md#death-and-saved-games) is unique to the opening job.

## The work phone

**Give each piece of information a source in the game.** Put assignments, changes of duty and receipts on the phone. Put speed and equipment readings on the vehicle. Use numbers on pallets and cargo doors to identify a load. Keep the windscreen clear of mission text, portraits and route markers.

**The player handles the phone.** In the ship, press T to take the phone off the magnetic dock. Press T again to put it back. The same tab stays open. In the forklift and on foot, T takes the phone out or puts it away.

The app accepts taps on **Work Order** and **Waybill**. It has no text entry. The pointer controls the phone while you hold it. The vehicle keeps moving and the keyboard still controls it.

A small T and phone icon stay in the bottom left when the phone is out of your hands. H opens an optional control reference. The player can read every job without sound.

**The phone has no data connection to the ship or the loading bridge.** Dispatch issues a work order. The app shows the assigned quantity, even if a pallet stays behind. The operator checks the load, doors and locks in person. Job completion stays in the simulation until a future receipt reaches the phone.

The current warehouse management system (WMS) has one job at a time. Later, try scanning labels with the phone and signing up with several dispatch services. Each service could offer different jobs.

## Bay 04

Load the marked pallet into Ship 17. Match the number on the crate to the number above the cargo door. Run `./run --forklift` to try the shift directly.

The left monitor shows two live monochrome views. **MAST** looks over the crate. **L TIP** looks straight ahead from the tip of the left fork through a fisheye lens. Use it to line up with the left pallet pocket and check the sill as you approach the ship.

**Slow down before the turn.** The rear wheels take time to steer and the counterweight swings out. The tyres share their grip between steering and braking. A fast turn runs wide in lunar gravity.

Tap W or S for a small movement. The electric motor builds torque over a fraction of a second. Release the key to brake through the motor or hold Space for a harder stop. Hold the opposite direction to stop and then reverse. The loaded truck accelerates more slowly.

The speedometer reads km/h in either direction. The small display beside it shows fork height in centimetres. The sticker below it gives the deck height. Allow extra height for the pallet under the forks.

Release the lift lever a few centimetres before the target height. The hydraulic carriage takes time to start and stop. The forks rise more slowly with a pallet. Tap E or Q for a small correction.

| Input | Action |
| --- | --- |
| W / S | Drive forward / reverse |
| A / D | Steer with the rear wheels |
| Space | Apply the service brake |
| E / Q | Raise / lower forks |
| Right-drag | Look around the cab or orbit the forklift in chase view. Release to keep the angle |
| Hold right mouse button and scroll | Zoom in or out |
| Tap right mouse button | Reset the viewing angle and zoom |
| V | Switch between the cab and chase views |
| T | Check the work order and waybill |
| H / P | Show controls / pause |
| R / F5 | Reset the bay / restart the lunar flight |

Slide the forks into the pallet pockets. Lift until the bottom of the skid clears the 105 cm sill. A fork reading of about 140 cm gives some margin. Drive straight into the hold and lower the load until it rests on the deck. Back out with the forks low enough to clear the pockets. Back up until both fork tips clear the striped threshold at the warehouse end of the bridge. Lower the forks and brake to a stop.

**Press F in the cab to stand beside the forklift.** Use WASD to walk, hold Shift to slow down and right-drag to look. Press F beside the seat to get back in. The forklift, pallet and phone keep their state when you change seats.

Find the yellow pushbuttons on the left pillar of the cargo opening. Release the right mouse button to click. Press **LOCK** in the top pair. Look for green restraint flags on the ship. If they stay amber, check that the pallet is on the deck and the forks are clear. Press **SHUT** under **HATCH** and watch the shutter roll down. This completes the ground crew shift. On Dispatch 17 you still have to fly the load.

**The hatch and cargo locks work independently.** SHUT closes a clear hatch even if the last pallet is outside or unsecured. OPEN raises it again. You can operate the restraints with the hatch closed. Keep the forks and pallet clear of the shutter path.

## Board the MF-10

**The crew door folds down to form the airstair.** Stand just to the right of the buttons, clear of the door. Press **OPEN** under **AIRSTAIR**. The door swings out past horizontal. Wait for the handrails to rise and the six treads to level before walking up. The deck is 1.05 m above the floor.

**Step about a metre into the aisle and look back at the door.** Press **SHUT** on the yellow panel to the left of the opening. The door stays open while someone stands on the steps. The cockpit indicator shows the door position.

The four pallets run along the centreline. The aisles meet behind the pilot seat. Cross over to inspect the right side of the load. The restraint flags sit below the rails. The three forward pallets are fixed in this prototype. The fourth adds 720 kg to the ship when it settles on the deck.

Stand beside the pilot seat and press **F**. To get back up, connect the bridge at Central with **PARK** set and **THRUST** isolated. Walk back along the same aisle and press **OPEN** on the inside door frame. Wait for the steps to unfold.

## Disconnect and taxi

**The bridge stays at warehouse pressure, 101 kPa, even when stowed.** Its pressure shutter travels with the ship end of the bridge. Only the narrow gap between that shutter and the ship's rear doors changes pressure. The rest of the ship is already outside in vacuum.

1. Look up at the overhead. Check **HATCH** and **AIRSTAIR**. Both must read **SHUT** before the bridge can disconnect. Use the **HATCH** rocker for the cargo shutter. Walk back to the stair controls if the steps are down.
2. Leave **PARK** set and click **DOCK** once. If it reads **BLOCKED**, return to the warehouse and move the forklift or pallet off the bridge. The cargo restraints are independent. An empty ship can leave.
3. Watch for **CLOSING**, **RELEASE** and **RETRACT**. The shutter closes at the ship. The clamps hold while the depot empties the gap, then release so the bridge can retract. The whole sequence takes six seconds. **V** shows the exterior. Right-drag to look along the side of the ship.
4. When **DOCK** reads **STOWED**, select **TAXI** beside the stick and release **PARK**. Hold the left mouse button away from the switches. Push forward to drive, pull back to reverse and move sideways to steer. WASD and the arrows move the same stick. Release it for regenerative braking. Hold Space for the service brake.
5. Follow the yellow line to Pad 01. The centre instrument shows ground speed and distance along the lane. At 20 km/h allow at least 15 m to brake. Stop near the centre, set **PARK**, select **RCS** and arm **THRUST**. Space now commands lift. Check the [flight controls](flight.md#controls) before departure.

**The clamps hold the ship even with the wheel motors running.** Once the clamps release, the ship can move while the bridge is still retracting. The prototype allows half a second for the pressure in the gap to change. It uses a timer and rigid stops. It does not simulate seal leaks, damaged clamps or impact damage from reversing into the buffers.

## Back into a dock

**At North Ridge the warehouse stands east of Pad 02.** Point the nose west, stop, isolate **THRUST** and select **TAXI**. Release **PARK** and reverse along the yellow line. Slow down before the last few metres.

Near the dock the taxi instrument shows the gap to the buffers, the sideways offset of the sill in centimetres and the heading error in degrees. Aim for zero on all three. The bridge can take up 12 cm of gap, 16 cm of lateral offset and 2 degrees of yaw. The ship stays where you park it. If the contacts miss, pull forward and try again.

Once **LINK** appears, stop, set **PARK** and click **DOCK**. The bridge extends with its shutter closed. The clamps engage and the depot brings the gap up to 101 kPa before opening the shutter. The ship's own hatch stays shut until you operate it. **NO LINK** means there is no wired connection to the depot.

Landing on Pad 02 with the fourth pallet aboard still completes Dispatch 17. Leaving the seat and unloading at North Ridge are future work.

## Standard docking ports

**The first port fits the MF-10 at both depots.** Its clear opening is 5.9 m wide and 4.35 m high. The 3.6 m bridge carries the forklift at warehouse floor level and leaves room for the airstair to unfold beside the load. The MF-10 cargo deck remains 1.05 m above the floor.

**Mark the warehouse threshold and keep the bridge floor clear.** Ships can share a port even if one has a central stair and another uses the full width for cargo. Any markings for a particular door or stair belong on the ship.

Later, offer several standard port sizes across manufacturers. Match the flange, seals, clamp locations and electrical contacts for each size. A small courier and a large truck can carry the same pallet even if they need different berths. The current compatibility check compares the opening dimensions.

## Ground vehicles

The MF-10 uses four dual-wheel assemblies. The electric wheel motors taper off at 20 km/h. Steering, grip, braking and suspension use the same model as the forklift.

The forklift uses a four-wheel model with rear steering. The drive and suspension functions also accept a front-steering layout. Each tyre follows its own path. A spring and damper at each wheel model the small amount of give in the solid tyres. The cab pitches as the truck accelerates, brakes or crosses a 4 mm floor joint. Raising the load increases weight transfer during braking and turns.

The current tuning assumes a 3,200 kg truck, a 720 kg pallet and a dry concrete floor. The speed governor targets 2.8 m/s empty and 1.8 m/s loaded. The model limits tyre forces using local gravity and assumes continuous ground contact. It does not simulate tipping, wheel lift or a battery charge cycle.

**Later, try a moon buggy between warehouses too far apart to walk and too close for a flight.** Start with front steering, longer suspension travel and a lower grip setting for loose dust. Test the same trip with a load and check the stopping distance before setting a speed limit.

## One cargo standard across the fleet

**Design the ships like a family of commercial road vehicles.** A delivery van, a box truck and a semi can all collect the same pallet at the same depot. Keep the pilot, forklift and cargo hardware at the same scale across the fleet. The MF-10 is the first playable model. The other sizes are design ideas.

Use the Bay 04 pallet as the common unit. Keep the fork pockets, deck guides, restraint points and label positions consistent. A small depot should be able to transfer a pallet between two makes of ship without unpacking it. Standardize the cargo interface and leave room for different cabs, engines and loading equipment.

Try a compact local courier, a longer box body, a tractor with a detachable cargo module and a two-module combination. Add rows of pallet positions while keeping the cab and loading door familiar. Test the turning clearance at the depot, time spent loading, available thrust at gross mass and room to brake. A small ship should still win some jobs because it fits the pad or costs less to run.

For the first compatibility test, unload one marked pallet from the smallest ship and secure it in the largest with the same forklift. Try a crane later to move the complete module with its contents still secured.

## A complete lunar delivery

**The [first complete job](roadmap.md#3-complete-a-lunar-freight-job) ends when the right person signs for the cargo.** The pilot should be able to point to the pallet at every step. Start with one routine lunar delivery. Keep the preloaded Dispatch 17 opening separate.

1. **Find the shipment.** Report to dispatch and check the pallet markings against the manifest. A worker may bring the pallet to the apron. At a self-service depot, collect it from the warehouse.
2. **Load the ship.** Leave the cockpit and get into the forklift. Line up the forks, lift the pallet and drive it to the ship. Load through a cargo door or lower the pallet onto a lift that raises it to deck height.
3. **Secure the load.** Move the pallet along rollers into a standard position. Engage the restraints, check the load against the manifest and stow the equipment.
4. **Fly the route.** The same thrust gives a loaded ship less acceleration. Allow more room to brake. Later, test whether the pilot should also have to balance the load.
5. **Clear the shipment.** If border control selects the load for inspection, present the manifest or open the hold before unloading.
6. **Get a receipt.** Release the restraints, unload the pallet and move it to the receiving area. Find the designated recipient and get a signature. A pallet can be in the right building while the job is still open.

## Cleaning and inspection ideas

**Some customers could pay less or refuse a dirty ship.** Put the cleanliness terms in the work order before the pilot accepts. A customer might inspect the cab, cargo bay or exterior. Other customers might only care that the freight arrives intact.

Let the pilot wipe down the dashboard, vacuum the cab and pressure-wash the exterior in a pressurized wash bay. Keep cleaning optional. The current cockpit has visible dirt and working wipers. It does not accumulate dirt between jobs yet.

For a future atmospheric braking run, try a preflight inspection of the heat shield. Lunar dust might hide a damaged seal. Washing the ship could reveal a split that needs repair before entry. Give the pilot a way to spot and fix the defect. Research how abrasive dust affects the chosen shield and seals before assigning a failure risk.

## What a saved game must remember

Give each shipment a stable identity. Track its location and what supports or restrains it. If the pilot saves with a pallet on the forks, it should still be there when play resumes.

Track custody, inspection status and proof of delivery separately. The depot may have taken custody while the pilot still needs a signature.

## Equipment to try

A depot forklift gives each stop its own routine. A compact lift carried on the ship lets the pilot serve remote sites at the cost of payload capacity. Try both with the same pallet. Air freight rollers and locking rails are useful models for a standard cargo deck.

For larger loads, try a gantry crane that moves whole shipping containers between the apron and the hold.

In orbit, a forklift needs traction and a floating pallet keeps its momentum. Try guide rails, tethers and mechanical catches when we add freight handling in free fall.
