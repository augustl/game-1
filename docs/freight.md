# Freight operations

**The first job is to fly a pump assembly from Central to North Ridge.** The ship starts loaded. A safe landing on Pad 02 counts as delivery. If you crash first, a crew rescues you. Dispatch suspends your flight clearance and assigns you to load another ship at Central. This [rescue](roadmap.md#death-and-saved-games) is unique to the opening job.

## The work phone

**Give each piece of information a source in the game.** Put assignments, changes of duty and receipts on the phone. Put speed and equipment readings on the vehicle. Use numbers on pallets and cargo doors to identify a load. Keep the windscreen clear of mission text, portraits and route markers.

**The player handles the phone.** In the ship, press T to take the phone off the magnetic dock. Press T again to put it back and restore navigation. In the forklift, T takes the phone out or puts it away.

The app accepts taps on **Work Order** and **Waybill**. It has no text entry. The pointer controls the phone while you hold it. The vehicle keeps moving and the keyboard still controls it.

The first prompt introduces T. After that, a small T and phone icon stay in the bottom left when the phone is out of your hands. H opens an optional control reference. The player can read every job without sound.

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

Slide the forks into the pallet pockets and lift. Raise the pallet clear of the sill before driving into the hatch. Lower the pallet fully onto the deck. The restraints engage automatically. The lights inside the hold and along the hatch turn from amber to green. You can back out and leave the pallet aboard. This is the end of the current shift.

The prototype tracks the load on the floor, on the forks or aboard the ship. The forks stay level with the loading deck as the cab pitches and rolls. The pallet cannot tip or slide off the forks yet.

## Ground vehicles

The forklift uses a four-wheel model with rear steering. The drive and suspension functions also accept a front-steering layout. Each tyre follows its own path. Four springs and dampers let the cab settle after braking or rolling over a joint. Raising the load increases the weight transfer in a turn.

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
