# Engine architecture

The simulation publishes a complete, immutable game state after each tick. The display reads the latest state once per frame. On native builds a worker continues the simulation during a draw. The [browser demo](#browser-rendering) runs fixed ticks before drawing each frame.

**A slow display can skip snapshots. It must never lose a pilot action.** If the pilot releases a cargo latch during a slow frame, the simulation must release it once. The next frame shows the new latch position even if the display missed the moment it changed.

## One owner for game state

Use plain C++20 data and free functions. One simulation loop owns the current state. Each update returns a new value. Readers may retain earlier values for as long as they need. Local changes while building a result are fine if they cannot affect a published value.

Start with a full copy of the changing state per tick. Keep fixed data such as body radii and orbital parameters in an immutable world definition. Refer to large assets by stable ID. Keep windows, devices, GPU resources and pointers to mutable platform data outside snapshots.

Use contiguous arrays for data processed together. Use C++ resource ownership to release platform resources automatically. Keep the main loop easy to follow. The first design needs no class hierarchy, global service registry or entity component system.

## Run the training PC

**[Vector School](freight.md#vector-school) runs an isolated vehicle simulation inside the current session.** An exercise owns a nested game state with its own equipment and an inactive PC. The training record holds zero or one world in a vector so that a copy of the outer state also copies the exercise. [Training](../src/training.cpp) forwards the vehicle controls to the same fixed-step update as the main game. The outer update consumes those inputs at the terminal and keeps the surrounding world running. Only the course record and the resulting licence pass back to the operator.

`controlledVehicle` selects the snapshot for input, picking and presentation. During an exercise, `prepare` builds only the virtual vehicle view. The cab uses its normal instruments and cameras. The [training shader](../shaders/school.glsl) draws the flight range and gives the warehouse, station and cargo hold a grid finish. The flight range skips terrain and weather generation.

`trainingView` supplies the [course displays](../src/training_display.cpp) with readings and targets. Escape freezes the exercise and returns the view to the physical monitor for the school menu. The monitor also shows course selection and results. The listener stays at the PC for the generated 8-bit effects at 8 kHz.

## World and content

**[Off Duty](../README.md#off-duty-demo) has its own world.** Only [`quarters()`](../src/central.cpp) activates the residential district. Its shuttle, shops and residents run separately from the vehicles and cargo at the depots. The demo reads sample waybills from the shift file without assigning a delivery. Both worlds use the same walking controls and training software.

**Give places stable names in the physical world. Use those names to assign work in [the shift file](../data/shift.toml).** Moving a tower changes where the dispatcher appears. Changing the roster leaves the building, instruments and collision checks alone.

| Responsibility | Examples in the opening shift |
| --- | --- |
| Engine | [Gravity and surface distance](../src/physics.hpp), [wheel and suspension physics](../src/vehicle.cpp) |
| Game systems | [Starting a shift](../src/dispatch.cpp), [scanning and signing](../src/freight.cpp), [operating a forklift](../src/warehouse.cpp) |
| Physical world | [Bodies, pads, buildings and named locations](../src/world.hpp), [practice terrain](../shaders/terrain.glsl), [lunar terrain](../shaders/lunar.glsl), [control room geometry](../shaders/depot.glsl) |
| Content | [The delivery, return jobs and dispatcher roster](../data/shift.toml) |

The [loader](../src/content.cpp) reads the file once at startup. It resolves names and rejects unknown fields, invalid labels and duplicate tower assignments. The simulation keeps the resolved settings through resets and rescue. The phone retains the issued order. The flight computer starts with a direct route to the assigned pad. The landing instruments follow the first pad on the active route or the nearest depot if no pad is selected. Editing the route leaves the waybill and delivery destination unchanged. Taxi controls and dock sensors use the ship's physical location.

### Change a shift

Edit the file and relaunch the native executable. It reads the file from the checkout. Rebuild the browser demo to package the new shift.

- The opening shift starts at `central.bay04`. Set `destination` to `north-ridge.pad02` or `central.pad01`. The second option lets you test a local transfer. The MF-10 keeps fleet number 17. The document on the pump pallet uses the order’s waybill.
- Set `customer` on the delivery and each exchange for the name shown in WMS. Older files default to the fleet owner.
- Set `credits` from 1 to 9999 for each job. Add up to one `[[gigs]]` table per exchange item, `ridge.pallet` or `ridge.parcel`. Each table also needs `cargo`, `waybill` and `flight_order`. Both first pickups are at North Ridge for delivery to Central. Set `return_cargo` to change the contents for the trip from Central. Otherwise both directions use `cargo`. Removing a listing leaves its stock in place.
- Give each order a distinct waybill. The other cartons use `NR-120658` and `NR-120659`. The side lanes use `CT-441` through `CT-444` and `NR-381` through `NR-384`. Reserve these codes and `STOCK` for inventory.
- Use up to 15 characters for each phone label. The phone accepts uppercase English letters, digits, spaces, hyphens, full stops and slashes.
- Set `fuel_kg` to a whole number from 0 to 300. Changing the allowance changes the loaded mass. Dispatch makes no range check.
- Add up to one `[[dispatchers]]` entry per workplace, either `central.tower` or `north-ridge.tower`. Remove an entry to leave that tower unstaffed. Set `offset_ticks` from 0 to 1679 to choose the starting point in the 14-second walk.

The [content tests](../tests/content.cpp) run a second order in memory and move a dispatcher between towers. A future save will need to preserve progress on all open orders separately from these starting conditions.

## Walking and cargo

**Keep one world when the player changes seats.** The player's place selects the controls and camera. The work order tracks delivery separately from stick position, parking brake and thrust. `update` preserves the phone, parked vehicles and load when the player stands up. `prepare` projects the same switch positions used by the renderer for mouse picking.

**Draw one operator across views.** On a seat change, controls switch immediately. The simulation records the seat, standing position, view angles and ticks left in the move. [Player preparation](../src/player.cpp) derives the eye and joints together over 0.85 seconds. Distance walked drives the stride. Wheel angle, lift speed and stick position set the grips. The [player shader](../shaders/player.glsl) tests those joints against the same surfaces as the instruments and seat. Only an outside view draws the driver’s head and neck. The driver wears the same work clothes in the forklift and the MF-10.

The left hand and phone use the same lift progress. The handset face and thumb use screen coordinates so the text stays sharp. Mouse picking follows the handset during the move. The scanner shows its live feed once the phone reaches eye level. Hover and click use the same `pointerHit` projection. SDL draws the [arrow or glove](../src/cursor.cpp) independently of the scene.

[Ground operations](../src/ground.cpp) use metres in the loading bay. The centre of the gear starts 65.1 m behind Pad 01, with the sill 4.9 m aft of the centre. Taxi motion advances the ship in the local tangent plane and projects it back onto the body. The flight state retains position, orientation and velocity throughout. The receiving bay faces west so it clears the inbound flight path.

**Render one live cockpit at the berth.** The interior view and [planet](../shaders/planet.frag) pass trace the [same cockpit](../shaders/cockpit.glsl) and [lunar exterior](../shaders/exterior.glsl). On foot, `prepare` keeps the eye position in both planet and loading lane coordinates. This lets the player see the apron through the windows while using controls in the aisle. Looking aft while connected shows the live cargo aisle. On foot the seat can block part of the instrument bank. The wipers, lights and glovebox keep operating when the pilot stands up.

**The connector powers BAY and DOCK RDY at the same instant.** Both use `approach(s).contact`. A DOCK request records the gap, lateral offset and yaw for the moving collar. The exterior follows that pose even if the pilot pulls away before the clamps engage. Inside, the forklift and crew use a straight lane across the sealed bridge.

The [airstair](../shaders/airstair.glsl) uses one actuator. Its travel sets the angle of the door, treads and handrails. The exterior panel and the left aisle wall each have an OPEN and SHUT pair. The pressure interlock permits OPEN only while the bridge holds the seal with the pressure shutter fully open. The STAIR indicator beside CAB reads actuator travel. The pilot can walk on the steps only at full travel.

**Each pressure door has independent motor and bolt travel.** The hatch handle faces the warehouse. The airstair handle faces the aisle. The handles can turn only on shut doors with the bridge fully open. The bridge checks both bolt positions before it closes its shutter. At the end of pump-down, a simulated leak leaves 20% of warehouse pressure in the gap. The clamps hold and the bridge reverses. The fault lamps retain the last test result. Gasket wear and continuous gas flow remain future work.

The [departure replay](../tests/departure.cpp) clicks the same projections as the player and checks the journey from forklift to takeoff.

**Each depot owns its trucks, shelves, tray and cell rack.** Central and North Ridge each keep two trucks, two leads and a portable booster. Boarding the spare swaps the trucks at that depot. Plugged trucks and boosters on their cradles recharge even when the operator is away. Each truck keeps its number, pose and battery. A pallet on the forks records the truck number so it stays with the right vehicle.

Each movable pallet has one position, angle and support. On the floor, shelf or forks it belongs to a depot. On the ship the integral base can roll on the aft ball mat until the two jaws close. The clamp stroke narrows the available space for the corners of the base. The display uses that same stroke for the rods, end stops and locking lips. The aligned bridge puts both in a common frame at the berth. The difference in deck mass before and after a forklift movement determines how much weight transfers to the ship.

The gas rack uses a simple impact model. A sudden stop above 1.25 m/s ruptures the disc. The landing model passes 32% of the impact speed to a secured rack and the full change in velocity to a loose one. A damaged rack loses 100 kg over five seconds. The model assumes the gas escapes even in a closed hold. It does not model cabin pressure or fire.

The scanner tests the centre ray against a document within three metres, with the racks, pallets and trucks as obstructions. It reads the identity of the document in the simulation. The renderer copies a crop of the current frame to the phone. No image decoding or GPU readback is needed to verify a shipment.

A scan records a match against the current waybill. Switching orders preserves the scan and pickup report for each unfinished item. A new exchange starts with a blank record. The receiving clerk checks the physical item, destination and support when the pilot scans the desk badge. Each order pays once. For exchanges, receiving issues a new shipment ID and waybill in the opposite direction and replaces the slip on the case in place. The phone keeps the signed receipt until the pilot opens another job. Switching leaves the flight computer alone. The [receiving replay](../tests/receiving.cpp) checks both kinds of freight, repeat trips and payment.

Keep flight in double precision relative to the current body. A local floor can be flat while the route between depots follows the sphere. Use each depot's local vertical to place its floor. Try the same loading operation at both pads to catch accidental assumptions about which way is up.

A parked lunar ship has zero velocity relative to the moon. Its inertial velocity includes the moon’s orbital motion. Both stations and depots travel with the moon. The warehouse and work order need no orbital calculations.

## Drive maintenance

**Use the same [oil circuits](../src/maintenance.cpp) for flight, instrument readings and the service lock.** Apply the pressure and temperature limits to the throttle target before computing spool response, fuel use and force. Accumulate wear on delivered thrust after the fuel limit. The shop test runs only the electric pump. A missing filter can leak even with the drive idle.

Each cartridge owns its hours and wear. Exchanges move the cartridge between a socket, one hand and a rack slot. The [maintenance tests](../tests/maintenance.cpp) project the controls through the lift camera, exchange parts and check what changes in the cockpit. They also run the oil model across the inspection interval without stepping the whole solar system.

## Dirt and runoff

**The simulation owns the dirt on the ship.** In flight, [exhaust strikes](../src/dust.cpp) add a single amount of new dust. The chase view adds it to the dry deposits from the last wash. Opening the [service lock](freight.md#wash-the-mf-10) folds that amount into the surface cells.

The [wash simulation](../src/wash.cpp) traces the spray fan against a simplified hull. Six strips of 10 cm cells cover the ends, sides and engine pods. Each cell stores bonded dirt, water, detergent, suspended grit and the softened fraction. The roof and side share a strip.

Runoff carries grit towards the sill, with a little sideways flow. Some grit sticks to exposed paint as the water passes. Foam keeps more grit in suspension. Evaporation deposits the rest. Process the bottom row first so water can travel at most one row per step. Only flow out of the bottom row takes dirt off the ship.

While the surface changes, the simulation copies the film at 30 Hz. The content module takes ownership of each completed buffer. Other ticks share the last immutable image. The renderer uploads a new texture when the array changes. Keep the surface coordinates in [the material shader](../shaders/grime.glsl) in sync with the spray model. The [wash tests](../tests/wash.cpp) check dirt conservation, soaking, roof access and the return to flight.

## Flight between worlds

**Keep the same ship and timeline through a change of origin.** The [transfer model](../src/transfer.cpp) prescribes a circular lunar orbit around Home. The two local frames have parallel, non-rotating axes. At 600 km from the lunar centre the simulation adds or subtracts the moon’s position and velocity. Both gravity fields contribute on either side. The lunar frame also subtracts the acceleration of its origin.

Near each surface and in low orbit the simulation uses the local inverse-square field alone. Farther out it smoothly introduces the other field. This approximation keeps the existing pad and station tests repeatable. The [transfer tests](../tests/transfer.cpp) check both directions, a full coast, a mirrored return, the loaded ship and the atmospheric approach.

**Trace cloud volumes only near Home.** The [distant view](../shaders/globes.glsl) intersects both spheres in camera coordinates. Home shares its coastline and [cloud banks](../shaders/cloud-banks.glsl) with the detailed view. The globe estimates cloud cover at a few heights along each ray. It fades in individual cells as they grow large enough to see. Both views sample the same winds and simulation clock, so there is no weather history to replay.

The renderer fades from the distant view to local terrain between 80 and 30 km above the moon and between 160 and 65 km above Home. During cruise it skips both height maps and the volumetric weather pass. The nearest detail map updates only below 600 m on the moon or 5 km on Home. The two view distances are independent of the physics origin.

## Orbital docking

**Calculate contact and display readings in the same rotating port frame.** `stationAt` derives the station pose and velocity from the simulation tick and lunar gravity. `relativeMotion` measures the centre of the rear flange. It includes the motion of the stern as the ship turns and subtracts the motion of the rotating station at that point.

The pilot flies until the flange reaches the extended carriage. On capture, the snapshot records the initial translation, rotation and rates. A cubic curve carries the ship to the seal and matches the port velocity. Release starts from the current motion and ends with a small outward velocity. The ship resumes free flight on the next tick. The station follows a prescribed orbit throughout.

`prepare` gives the cockpit and chase view the same carriage position and clamp travel. The station model and collision sweep share module bounds. The sweep approximates the hull and engine pods with several overlapping boxes.

## From input to image

| Operation | Inputs | Result |
| --- | --- | --- |
| Poll devices | SDL events and device state | Held axes, motion deltas and discrete actions |
| `update` | World definition, state, controls, fixed time step | Next game state |
| Publish | Completed state and timing | Read-only snapshot with a tick number |
| `prepare` | One snapshot, viewport and view settings | Complete scene description |
| `render` | Scene and GPU resources | Displayed frame |

The worker runs physics in fixed steps of 1/120 second. If a frame takes several ticks, the next frame uses the latest state. The headless tests can run the same functions on one thread.

## Test display decisions without drawing

**The simulation decides what happens. The display decides how to explain it.** A crash must happen even if nobody draws a frame. The crash warning belongs in `prepare`. Both stages can use the same pure function to calculate speed relative to the pad.

At the start of each frame, the display takes one snapshot of the game state itself. Every instrument, the camera and the view outside use that version. The simulation never has to prepare a scene that nobody will see.

**Share only the [driver licence](freight.md#driver-licence) with vehicles.** The dock reads the rating without checking the active app or job. Its drawing function takes only the [phone record](../src/phone.hpp). The handheld and docked views draw the same app. Downloads, calls and the stopwatch advance on simulation ticks. A signed delivery increments the account total and copies the waybill into the four-payment history. The phone identifies the active gig by its unique waybill number. A broker bonus follows the same order as the pickup report. Dispatch issues an assignment at the start of a shift. The phone records a matching document scan and a separate manual pickup report. Only a signed receipt closes the order. Neither the hatch nor the restraint sends data to the phone. The cockpit owns navigation. The depot measures alignment at the rear sill, independent of the camera. Each depot owns a separate bridge stroke. The [ground simulation](../src/ground.cpp) advances the sequence and restrains the wheels while the clamps engage. The [display](../src/prepare.cpp) derives extension, clamp travel, pressure in the seal gap and shutter position from that same stroke. The bridge shares the warehouse atmosphere throughout. Both views place the shutter on the moving collar.

Test `prepare` with small states. Picking up the phone frees the pointer and leaves the mount empty. SDL translates window coordinates into phone coordinates and sends the selected action to the simulation.

Check the decision before turning it into text, colours and lines. Moving a gauge should not invalidate a braking test.

| Given | Expected display decision |
| --- | --- |
| Descent at 10 m/s with constant net braking of 2 m/s² | Minimum stopping distance of 25 m |
| Same descent with 20 m of clearance | Warn that there is too little room to stop |
| Same descent with no net braking available | Indicate that the ship cannot stop the descent |
| Ship and pad moving together at orbital speed | Show zero closing speed |
| Ship rolls 90 degrees in place | Rotate the horizon and keep altitude unchanged |
| Drive startup blocked by insufficient coolant flow | Identify low flow on the powered panel |
| Pallet aboard with a restraint open | Identify the unsecured load |
| Pallet unloaded without a signature | Show that the job awaits receipt |

Keep a few real graphics tests for projection, clipping and legibility. A correct warning in the scene can still be invisible on screen.

## Browser rendering

**The [browser demo](../README.md#browser-demo) shares its game code, shader sources and pass order with the native build.** Emscripten compiles the game to WebAssembly. SDL handles the window and input. SPIRV-Cross translates the fragment shaders to GLSL ES 3.00. The [WebGL 2 renderer](../src/webgl.cpp) binds samplers by name in the same order as the [SDL GPU renderer](../src/sdl_gpu.cpp). It keeps row zero at the top of each intermediate image and flips the scene when copying it to the canvas. The scene uses up to 1280 × 720 pixels. The phone and help panel draw at canvas resolution.

The browser returns to the event loop between [loading stages](../src/main.cpp) so it can present the [loading panel](../src/hud.cpp) before each batch. The game data package holds shaders and the shift. The browser creates the instrument and terrain textures locally. During the audio stage it fetches each available FLAC separately and decodes it at 48 kHz. The [SDL playback path](../src/playback.cpp) uses the same stereo mixer as the native game. A missing clip leaves that effect silent. The simulation clock starts after the first scene draw.

The browser calls [`simulateFrame`](../src/simulation.cpp) once per animation frame. It carries fractional ticks forward and consumes one-time input on the first tick that runs. A pause clears fractional time. A gap over 250 ms advances one tick so a suspended tab cannot replay a long burn. This single-threaded build works on static hosts without cross-origin isolation.

## What the renderer retains

Each prepared scene describes the whole frame. The renderer must be able to jump straight from tick 100 to tick 150. It can draw a cockpit, an orbital map or a forklift view without replaying changes to a second copy of the game.

The renderer draws live instrument faces into one texture when the view includes instruments. Both vehicles use the same shader code to place those faces on solid housings. Moving the driver's head changes the angle of the forklift monitor while the lenses stay on the truck.

**Split the work at windows and doorways.** The [renderer](../src/render.cpp) reuses one intermediate image at scene resolution. Each pair of passes reads the same snapshot and agrees on the ray through each pixel. The first pass leaves a mask or a distance in alpha. The second pass finishes the view.

- **Pilot seat.** The [cabin pass](../shaders/cabin.frag) draws the pilot, controls and shell. It leaves clear panes transparent. The [planet pass](../shaders/planet.frag) traces the world through those pixels and adds tint, reflections and guidance.
- **Cargo aisle.** The [flight deck pass](../shaders/warehouse.frag) draws the view through the doorway. It stores the distance in metres to the nearest visible surface, or zero outside the opening. The interior pass compares that distance with the pilot and hold, so the door frame can hide the seat. It gives the cabin floor and the doorway header priority where the two rooms meet.
- **Chase view.** The planet pass draws the background, including the depot and station. The [chase pass](../shaders/chase.frag) uses its distance to place the ship, engine plumes and dust. Only rays through the cab windows test the simplified interior. A ray that crosses two windows can reach the scenery beyond the ship.

**Reuse a seated lunar cabin while its inputs match.** The renderer compares the camera uniforms and the vertices for the instrument sheet. A new reading, warning, hand position or head angle redraws the cabin on the same frame. The tower crews, weather clock and distant Earth can change independently behind the glass. Switching views, entering dust, approaching a station or looking at the live cargo monitor invalidates the cache. Practice weather always updates the lighting.

In the aisles, `prepare` checks the sight lines from the eye to both edges of the flight deck doorway. If the cargo bulkhead hides the entire opening or the player faces away with the whole doorway behind them, the floor view skips the deck pass and terrain maps. The [bulkhead and doorway dimensions](../src/ground.hpp) drive both the test and the [visible geometry](../shaders/crew.glsl).

The floor view and camera feeds use the same list of pallets on deck and at the visible depot. The renderer tests nearby loads first to skip work behind them. The warehouse and ship chase view share the MF-10 docking frame, sill and airstair. The shutter and airstair keep their positions through takeoff.

The renderer draws the forklift lenses and the selected [cargo monitor](ship-systems.md#cargo-monitors) feeds from the same snapshot as the main view. Each lens traces 192 × 108 pixels. The BAY camera uses the warehouse frame and loses signal when the connector separates. It shares the outer hull and engine mounts with the chase view. HOLD and REAR travel with the ship. The renderer skips this pass when the monitor faces away or lies outside the view. When the driver looks back, the monitor shows the current frame. Zooming in enlarges the sensor pixels and leaves the printed labels sharp.

The bay and local lunar flight views share a pixel budget of 1920 × 1080. On larger displays the renderer keeps the window’s aspect ratio and scales the scene up to the display. The help panel and handheld phone stay at display resolution. The docked phone and gauges are part of the scene.

Practice flights draw air, clouds, fog and rain at 576 × 324. The renderer limits the ground, ship and cockpit to the pixel count of a 1600 × 900 frame, preserving the window aspect ratio. It draws the HUD at the display resolution.

The ground shader filters sky and terrain samples separately. The high bit of the weather texture’s alpha channel records which rays hit terrain. The other seven bits carry the fraction of background light that reaches the camera. Where nearby samples disagree and the skyline is visible, four subpixel rays measure how much ground covers the pixel. The shader lights the ground once using the nearest hit.

The shader integrates cloud density along the view and towards the sun. Short shadow rays take three samples that share the local weather. Sunlight reaching the ground can cross several weather regions. Two samples in an extra texture row carry the light at the ship and pad. The ground pass adds the electric lamps after applying the cloud shadow.

Weather uses the direction from the planet centre to sample 3D noise on a sphere. Rotating the sampling point moves each layer without a longitude seam. The simulation and shader share the shower calculation and noise lattice. The simulation samples rain at the ship once per tick and stores water along the wiper arc. Skipping a frame cannot undo a sweep.

**Both worlds use fixed seeds.** The [simulation](../src/terrain.cpp) and the [height pass](../shaders/height.frag) evaluate the same terrain functions for a direction from the body centre. Flight uses the full detail at contact. Gravity and cloud layers still use the reference sphere.

The [lunar surface](../shaders/lunar.glsl) combines ridges, five sizes of impact and nearby rocks. The depot footprints and blast wall stay at zero elevation. A graded slope joins each cut or embankment to the surrounding ground. The [lunar view](../shaders/moon.glsl) searches for the first surface crossing even when the camera is below zero elevation. The cockpit, chase view and view through the windscreen from the aisle share this search.

Near the moon, the main texture covers squares 8.192 km and 40.96 km wide. The renderer widens these maps above 650 m and again above 12 km. A 256 m detail map follows the camera in 32 m steps. Each texel spans 50 cm. The shader blends out this detail between 54 and 88 m from the camera. It interpolates the packed height bytes in floating point because some hardware filters round the high byte and turn slopes into steps.

On the practice planet, both view passes search for the first surface crossing between the highest possible peak and sea level.

The GPU [bakes terrain](../shaders/height.frag) into one 2048 × 2048 texture when practice starts and after each 32 km of travel from the map centre. The texture stores heights over a 128 km square and a coarser 640 km square, plus the mountain belts that affect cloud formation. A separate 512 × 512 texture covers the nearest 2 km square and stores slopes for lighting. It follows the camera in steps of 256 m. The [surface search](../shaders/surface.glsl) blends between scales and evaluates the original terrain within 10 m of the camera and beyond the maps. Collision checks always use the original terrain.

The height maps supply slopes for lighting. The renderer fades fine surface texture as the view widens or the ground recedes. Blue haze increases with the amount of sunlit air along the path. Thin air at high altitude has less effect.

### Lunar dust

**The simulation records exhaust strikes on the surface.** The [dust model](../src/dust.cpp) groups each bell’s strikes into quarter-second intervals and retains four seconds of history. It weights each position and time by the amount of material lifted. The flight controls and fuel model run before this step. No render history is needed.

Preparation expands each group into a ring. The centre of the sheet rises at an initial 2.65 m/s and falls under lunar gravity. The ring spreads at 10 m/s and thickens to represent a range of launch speeds. These speeds and the relative dust yield of paving are tuning values. The model approximates nearby ground with a tangent plane after launch. It does not track individual impacts, depletion or deposits on the ship.

The [lighting pass](../shaders/dust.frag) reuses the practice sky texture for twelve horizontal slices of the plume. It samples dust toward the sun, tests shadows from the hull and depot buildings, and adds light from the floods, engine exhaust, signal lights and pad lamps. With no airborne dust the renderer skips the pass.

The headlights start narrower than a cell in this volume. The [flight views](../shaders/dust.glsl) evaluate the nearest beam at each dust sample along the ray, up to the nearest visible surface. The light scatters most strongly toward an observer facing the ship. Chase view also estimates the glow around each visible lens from the amount of dust along the sight line. Both effects use the same samples as the rest of the plume.

### Rendering costs

See the [renderer notes](rendering.md) for the shader variants, lunar measurements and checks to run when changing visibility or caching.

Reuse textures, fonts, meshes, pipelines and buffers. Release them when the GPU and all readers have finished with them. If a visual effect needs earlier frames, define when to clear that history, such as after a reset.

Drawing a new image and uploading all its assets have different costs. Start by rebuilding the small scene description each frame. Measure preparation time, uploads and GPU time separately before adding caches or comparing consecutive scenes.

**Measure the first frame separately from steady flight.** SDL can compile a pipeline on its first draw. At dispatch the renderer prepares both doorway pipelines with triangles of zero area before the pilot walks through the hatch. The [smoke test](../src/main.cpp) times the opening forklift view after warming up and waits for the GPU at both ends of the measurement. Compare the same scene size and presentation settings. A hidden 1280 × 720 window traces fewer rays than a 1920 × 1080 bay on a high-density display.

### Experiment for larger environments

**Try one rack row before choosing how to draw a city.** Today each pixel traces a ray against groups of [solids](../shaders/freighter.glsl). The shader finds the nearest surface, then lights it. Adding more shelves or people increases the number of candidates a ray can meet. First measure the cost of finding the surface separately from shadows and haze.

For a comparison, describe the rack once as local boxes with dimensions and material IDs. Draw the same row with the current ray tests and with repeated copies of a cube mesh using the GPU depth buffer. Keep the camera, lighting, seams and edge highlights the same. Increase the number of rows and check both frame time and the view past a moving load. A mixed renderer needs a common measure of depth so a fork can hide a rack and a rack can hide a person.

Keep layouts and asset IDs in the world definition. Derive visible objects, poses and transforms from one snapshot in `prepare`. The renderer can reuse geometry and choose how to draw it without changing simulation ownership or replaying skipped ticks.

## Interiors seen from outside

**Use one 3D layout when the pilot can see a room from several sides.** The control towers at Central and North Ridge each have a room behind three glazed walls. Only rays through the windows test the desks, crew and fittings. The rear wall holds the lift door and traffic displays. The displays plot the ship relative to the local pad.

The crew follows a repeating animation. `prepare` takes the walking pose and ship contact from one snapshot. There is no crew AI or collision inside the tower. Before opening a room to the player, move its layout into shared data so the inside view, outside view and collision checks agree on where the walls and furniture are.

Use simpler interior mapping for the rows of offices. Each pane projects the view onto a desk and a partition behind the glass. These rooms only work from outside. Both types of window fade to lit panes at a distance. Zooming in keeps the detail visible for longer.

## Game UI and sessions

**The main thread owns the menus. Only a playable session starts a simulation worker.** The [title view](../src/menu.cpp) prepares a parked MF-10 with a slow camera pan. Its clock animates the lights and tower crew independently of any freight job. Each [scenario](../src/menu.hpp) has one starting function shared by its menu button and command-line flag.

When the player chooses a start, show **Loading** with the scenario name and location before creating the session. The first draw can stall while the driver compiles shaders. The native game presents the message immediately. The web game returns to the browser so it can paint the message, then draws the opening scene on the next animation frame.

Pause and help suspend simulation ticks and mute game audio. The display uses the current scene to choose the controls for the shared F1 panel. Exiting to the title screen stops the worker and discards its snapshots and pending input. The window, GPU resources and sound samples stay loaded.

## The two-loop experiment

The prototype keeps SDL events, window operations, preparation and presentation on the main thread. A worker owns the simulation. A monotonic clock schedules updates. Tick numbers measure simulation time.

1. Publish each completed state in one replaceable slot. A short mutex protects the exchange of a shared pointer to a const snapshot and the pending input.
2. At the start of a frame, take a shared reference to the latest snapshot. Keep it alive while preparing the scene. The simulation can replace the slot immediately.
3. If the display falls behind, read the newest value on the next frame. Never queue old frames for display.
4. If the display runs faster than physics, reuse the current snapshot. Try interpolation only if repeated poses look rough.

The lock is released before drawing or running physics. The simulation never waits for a whole draw or for vertical sync. A simple swap between two fixed buffers is unsafe if the writer can reach a buffer that the display still reads.

### Preserve input

Use the latest sampled value for a held axis. Preserve button presses and accumulated mouse or wheel motion until the simulation consumes each once. A display stall can still delay SDL event polling. Measure that delay. Clear held controls when the window loses focus and choose a pause policy for long stalls.

Keep one-time effects such as sounds separate from replaceable visual snapshots when every occurrence matters.

**Keep a switch click at the switch.** The [audio mixer](../src/audio.cpp) receives the source in ship or loading lane coordinates with the cue. It uses the latest ear position and head direction to set the level, stereo balance and high-frequency loss as the listener moves. The rear buttons click even when an interlock prevents motor travel. Each door motor runs only while its door moves. The stop sounds when the door reaches the end of its travel.

**The dashboard speaker follows the instruments.** The mixer compares the current amber warning lamps with the previous set and plays four tones when a new one lights. It times the lower proximity tone in audio samples. Pad clearance during descent and sill gap in reverse set the interval. A warning takes priority over proximity tones.

**The forklift sounds follow the machine.** Wheel speed sets the motor pitch. Torque changes its level. Carriage speed drives the hydraulic pump on the way up and the return valve on the way down. A change in pallet support triggers a single impact at the pallet. The last lift speed sets its strength. Scraping uses the estimated overlap of moving tines with the deck or pallet runners. It does not apply friction to the truck.

[Warehouse sounds](../src/warehouse_sounds.cpp) are generated once at startup. The mixer plays them through the same positional audio path as the optional ship recordings. Floor joints use the wheel contact heights from the suspension. Footsteps follow the walking stride.

The bridge carries sound into the warehouse while its pressure shutter is open. The cargo hatch and airstair openings control how much of the ship's hum gets through. The mixer approximates the cabin and warehouse with two sets of reflection delays. The delays stay fixed as the listener moves.

### Add interpolation only if needed

Publish the last two completed poses and their times together. Interpolate them on one presentation clock. This adds about one tick of delay. Keep the camera, attached objects and guidance on that clock. Reset immediately on a new flight. Never feed interpolated poses back into physics.

### Check the result

- Hold one snapshot across hundreds of updates. Preparing it twice with the same view inputs should produce the same scene.
- Stall the display for 250 ms during a recorded flight. At 120 Hz the simulation should advance about 30 ticks. Check that the first frame after recovery uses the newest available snapshot.
- Replay the same controls at the same ticks with different display rates. Compare touchdown time, velocity and outcome. Check that a single mouse impulse applies once.
- Measure snapshot age, input age, missed tick deadlines, copy time and allocations. Use a thread sanitizer where supported.
- Test with representative station and freight data before replacing full copies. Consider persistent collections such as [immer](https://github.com/arximboldi/immer) if copying becomes expensive.

## Design references

- [Truly concurrent user interfaces](https://www.augustl.com/blog/2013/truly_concurrent_user_interfaces/) explains how a renderer can read a consistent snapshot. A single writer lets us try this without software transactional memory.
- [En enkel frontendarkitektur som funker](https://www.kodemaker.no/blogg/2020-01-enkel-arkitektur/) separates display decisions from drawing and passes actions as data.
- [Bevy](https://docs.rs/bevy/latest/bevy/render/pipelined_rendering/struct.PipelinedRenderingPlugin.html) extracts a render world. The two schedules overlap and meet again before the next extraction.
- [Unreal Engine](https://dev.epicgames.com/documentation/en-us/unreal-engine/threaded-rendering-in-unreal-engine) gives the render thread its own copies of the data it needs.
- [Quake III Arena](https://github.com/id-Software/Quake-III-Arena/blob/master/code/renderer/tr_cmds.c) can pass command buffers to a [render thread](https://github.com/id-Software/Quake-III-Arena/blob/master/code/renderer/tr_backend.c). The producer can still wait for that thread.
