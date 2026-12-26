# Core game design rules

**A scenario sets the starting conditions. The player decides what happens next.** Dock & Stock is an open world. The work comes from operating the equipment, moving freight and dealing with the consequences of your choices.

## Start anywhere in the same world

Set the location, vehicle, fuel, cargo, route and phone records needed for the start. From then on, use the same rules as if the player had arrived there through play. A command-line option can put the pilot on final approach. The pilot can still turn away.

For example, a pilot who starts near a station should be able to leave for Home with the original delivery outstanding. Changing the route changes the guidance. Only an agreement with dispatch changes the destination on the waybill.

**Keep test shortcuts explicit.** The prototype has unlimited fuel in some flight tests and a shortcut into the wash bay. Keep these exceptions separate from the rules for a freight job. The [roadmap](roadmap.md) tracks what still needs to connect, including route planning to Home and driving into the service lock.

## Let the machine do what its controls say

**SHUT closes a clear hatch.** The driver can close it with an empty hold, a loose pallet or missing paperwork. Forks in its path can stop it. Closing the hatch leaves the pallet lever where the driver put it.

**The pilot can leave the seat at any time.** The ship keeps rolling, falling or flying. Contact permits a wired request to the dock. It has no bearing on whether the pilot can stand up. Apply the same test to every proposed restriction on the player.

Give every restriction a cause the player can discover, such as a physical obstruction, a pressure interlock or a locked staff door. Give the player a way to investigate and recover when the equipment allows it. Keep mistakes possible.

## Keep the freight, the paperwork and the route separate

**A scan records a document.** The driver still has to move the pallet. A pickup report records what the driver told dispatch. The receiver checks the actual delivery before signing. If a contract requires a departure report, a missed report can affect payment. It cannot disable the wheel motors.

Changing seats leaves the forklift, ship, cargo and order where the player left them. Getting out of the forklift never ends a shift or starts a new job. Keep the same distinction when adding [save and resume](roadmap.md#3-complete-a-lunar-freight-job).

## Separate game controls from the work

**Game UI helps the player run the game. The character uses equipment to do the job.** The main menu, pause, accessibility settings and control references belong outside the simulation. They can use screen space and pause time. A small hint such as **F1 Help** can tell the player how to open them.

Use the same help layout for every activity. Select the controls from the current seat, tool and control mode. The starting scenario and camera direction have no say in that choice. Help can explain how to use the forklift or where to find a switch. Leave the pickup bin on the waybill and the actual fork height on the truck. The player reads them and decides what to do next.

## Let the player see what happened

**Keep job instructions and feedback in the world.** The [work phone](freight.md#the-work-phone) holds offers, scans and receipts. Ship instruments show measurements. A warehouse lamp shows what the warehouse detected. Avoid floating mission text, portraits and generic readiness lights. Keep important cues readable without sound or colour alone.

The [cargo monitors](ship-systems.md#cargo-monitors) let the driver watch the shutter and the clamp flags move. A generic mission prompt would hide the difference between pressing the switch and getting a connection.

## Keep retries inside the training game

**The training PC can restart an exercise.** Its targets, scores and crash effects belong on its monitor. Keep the operator at the desk and the depot running. Only a passed qualification changes the licence. Retrying an exercise cannot repair the real ship or replace lost freight.

## Test the detour

For each new job, try the intended trip and a plausible change of mind. Leave the pump behind, return for it, or dock at another depot first. Check what physically moved, what each instrument can measure and what each party knows. If a control behaves differently solely because of the selected scenario, fix that dependency.
