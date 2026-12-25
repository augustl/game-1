# Fuel cells and refuelling

**The only fictional propulsion technology is an extremely dense fuel cell.** A small cartridge holds enough energy and propellant for a useful freight run. The engine consumes its contents and expels exhaust to produce thrust. The pilot has to carry enough for the arrival burn.

## Dispatch 17

**The [MF-10](flight.md#the-company-freighter) starts with 54 kg in a 300 kg cell.** The cockpit reads 18%. Both tested approaches use about half that allowance. A full main burn alone can empty the cell in about ten seconds, before a rested pilot blacks out. The practice flight keeps unlimited fuel.

The loaded mass of 10 tonnes includes the remaining fuel and the last 720 kg pallet. Each burn reduces the ship’s mass. The prototype counts the thrust each engine delivers during startup, steady operation and shutdown. A jet firing against a fading main burn still uses fuel. The simulation divides the sum of the engine impulses by an effective exhaust speed of 100 km/s to get the fuel used. In [RCS](flight.md#steering-modes), a full steering command on one axis costs as much fuel as one manoeuvring jet. In GIMBAL, the nozzles redirect the main and lift thrust without using extra fuel. Holding a turn rate with the controls centred costs nothing. Cancelling that rotation costs fuel.

The last fuel goes to all active thrusters in proportion to their demand. When the cell is empty, gravity and inertia still govern the flight. Resetting the flight restores the starting allowance. A docked pilot can replace the cartridge by hand.

## Exchange a cartridge

**Each depot has one spare FC-12 with 54 kg left.** Check the reading under each socket. A spare is only 18% of a full cell. Compare it with the ship’s remaining fuel before you swap.

1. Connect the [loading bridge](freight.md#back-into-a-dock) and leave the engines isolated. Walk down the airstair with your hands empty.
2. Face the ship and click the orange cell to the right of the cargo opening. Walk to the two-slot rack beside **RECEIVING**. Click the empty slot to put the old cell there.
3. Click the spare. Take it back to the ship and click the empty socket. Check the new reading.
4. Back in the pilot seat, press **2**. Check **BATT 28V** and both pump readings. Hold **START** until **RUN** and check for **CELL 28V**. See [startup and troubleshooting](ship-systems.md) if the cell stays off.

A cell keeps its remaining contents through every transfer. An empty socket supplies no thrust. When the bridge finishes retracting, the depot replaces each cartridge below 54 kg in the rack with a 54 kg spare. The cell in the ship and any cell you carry keep their fuel.

The current model counts the fuel mass and ignores the casing. The handle, valves and latch below are plans for a later pass.

## Planned range and refuelling

Track the mass remaining in each cell separately. Include the casing, fuel, cargo and equipment in the ship's mass.

Keep thrust ratings fixed. A lighter ship accelerates faster as it burns fuel. A heavier load needs more fuel for the same change in velocity. Extra cells take up space and count against payload limits.

**The route stays open even when the pilot cannot afford to stop.** Show remaining delta-v on the flight computer alongside the estimated change in velocity needed for arrival and landing. A negative reserve is information the pilot can act on. When the last usable cell runs dry, the ship continues on its trajectory.

Try a full cell that covers several lunar deliveries. Test two departures for the home planet with the same cells and freight. A fast transfer could leave too little for braking. A slower transfer with a longer coast might leave enough to land. Check both against the actual orbits before choosing capacities. Later, consider routes that use gravity assists or atmospheric braking where the ship can survive the heat and loads.

## Planned workbench experiment

Try a mechanical latch on the current single socket. Test whether a player can change a cell by watching and listening to the mechanism. Keep the same task possible with the sound off.

Use **FC-12** as a working name. Try a stout cylinder with a folding handle large enough for a gloved hand, a protective cage, a colour band and a narrow illuminated inspection window. Put the pressure indicator and mechanical lock flag on the socket where the operator can see them with the handle extended. Give each cell a serial number, inspection sticker and scannable return label.

### Change a cell

Start with the ship parked and the drive shut down.

1. Open the compartment and pull the handle out of its recess. The handle clicks into position.
2. Turn it a quarter turn against the resistance of the isolation valves. A short hiss accompanies the release of trapped line pressure. Watch the pressure indicator drop.
3. Wait for the lock flag to move. The latch releases with a clunk and a spring pushes the cell out about 15 cm. The rails still support its weight.
4. Pull the cell along the rails and set it in the return rack. Carry a replacement back to the ship.
5. Align the key and slide the new cell home. Turn the handle back. The clamps draw the coupling tight, the valves open and the line pressurizes.
6. Check the gauge, lock flag and green lamp. Fold the handle down and close the hatch.

Residual pressure blocks the latch. A cell that sits short of its stop prevents the handle from locking. A dented casing could bind on a rail. Let the operator find the fault by inspecting the parts and trying the mechanism.

### Let the hardware make the sound

Tie each sound to a physical event. The handle clicks, the valves hiss, the slide runs along its guides and the clamps seat with a low knock. In a pressurized hangar the operator can hear the vent. In vacuum, vibrations can reach the suit through gloves and tools. A distant release makes no sound through empty space. Match each audible change with visible movement or an indicator.

## Make cells ordinary freight

Try several suppliers using the same coupling. Mark compatible sizes on the socket and cell. Wear, repairs and faded depot labels should tell the history of a cartridge. Make a pallet of full cells and a rack of empties valid consignments for the [same fleet](freight.md#one-cargo-standard-across-the-fleet).

A company driver might have a fuel allowance and owe the depot every empty cell at the end of a shift. An owner might pay a deposit, scan returns with the work phone and choose whether to buy expensive replacements at a remote station. Try that routine before adding a wider fuel economy.
