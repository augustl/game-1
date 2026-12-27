# Flight and world design

Select **RCS** ahead of the stick before leaving Pad 01. The manoeuvring jets let you control thrust and rotation independently. In empty space, you can turn the ship around and keep travelling in the same direction. To slow down, apply thrust against your direction of travel.

The pilot has to allow time to brake, and a hard landing can destroy the ship. In flight there is no arbitrary speed limit, automatic braking or hidden damping. All travel stays within one hand-built solar system.

## Fly between worlds

**The moon orbits Home, the Earth-like practice planet. You can fly between them in either direction from any flight start.** You keep the ship, cargo, work order and fuel rules you started with. Each world has its own surface route on the flight computer.

- Run `./run --transfer` for a 17½-minute coast. You start 35 km above the moon after the departure burn. Press **V** and right-drag around to the nose to watch the moon recede.
- Run `./run --approach` for the same flight 180 km above Home. Leave the controls alone for about two minutes to pass 9.1 km above sea level. Keep coasting to leave the atmosphere again.
- Both tests start at zero throttle with unlimited fuel. You can steer or change the trajectory at any time. Choose **Reset Scenario** in F3 to repeat your chosen start.

Above 24 km the top instrument shows **ALT** in kilometres above each reference sphere and **M/S IN** for closing speed. Positive means approaching. **PE KM** beside the horizon estimates the lowest altitude on the current orbit or flyby. It considers each body alone, so expect the estimate to change as the other body pulls on the ship. A negative value means the calculated path intersects the sphere. The closest point may already be behind you. Peaks can rise above zero.

The horizon and ground-speed gauge change reference at 450 km above the moon. Watch the two closing speeds or select **INERTIAL** on the flight computer to follow the same measurement throughout the trip. The ship keeps its motion during the change.

Try a small correction at the start of `--transfer`. Hold **Left Ctrl** for six seconds, then coast. In the test flight this lowered the pass from 9.1 km to 2.9 km. Eight seconds put the ship into terrain even though the predicted path cleared sea level.

**Plan your own braking.** On the test pass you reach about 4.6 km/s. Wind can push the ship at low altitude. The prototype has no aerodynamic drag, heating or automatic capture into orbit. A normal freight cell may run out before you can stop.

## Landing display

**LAND replaces the horizon within 160 m of the active lunar pad at up to 90 m above the surface.** Both limits must hold. Flying past at altitude or editing a route leaves the normal display in place. The flight computer follows the first active leg. Fly clear of either limit to return to navigation.

The white triangle is the ship, nose up. Bring the pad ring around it. The circle changes from amber to green over the pad. The magenta vector shows two seconds of horizontal drift at the current velocity, clipped at the edge. Shorten it before touchdown. Watch height above ground, vertical speed and drift on the right. Pitch and bank are in degrees along the bottom.

**Listen for a low beep below 20 m while descending over a pad.** The closer the gear gets to the ground, the shorter the gap between beeps. They stop when you level off, climb, leave the pad or touch down. The sensor works over either lunar pad and the practice pad with avionics on, even without a route.

The two bars in the pad point towards the loading lane. Turn until they point down and the yaw error **Y** reads zero to land facing away from the warehouse. The [ground display](freight.md#back-into-a-dock) uses the local survey after touchdown, even after the computer removes the pad from the route. These instruments give no steering or braking input.

## Orbital docking

**Run `./run --orbit` to start 16 m from the extended carriage at L01.** The MF-10 has a full fuel cell, a test load and its gear up. You start slightly high and to the right, moving with the station at about 467 m/s. The aft camera looks straight back at the target. The instruments measure the motion of the rear flange relative to the rotating port.

1. Press **2** to see **SERVICES** overhead. Click **ORBIT** and check for **ARMED**. Tap the right button to look forward. Arming the latch leaves the ship in free flight.
2. Leave the throttle at zero. Hold **S** for about 0.6 seconds to back in. Aim for **CLOSE +0.55 m/s**. Release S and coast for about 29 seconds. Use **Shift+W** to slow down or **Shift+S** to speed up. **FINE STOP M** estimates the distance needed to stop with Shift+W while aligned.
3. Watch **GAP** count down. **X** and **Y** give the offset in metres and drift in m/s. Positive means right and up. The first approach starts high because backing in also changes your orbit and brings the stern lower. If needed, pulse **Shift+A/D** sideways, **Left Ctrl** down or **Space** up at low throttle. Counter each correction to stop drifting.
4. At contact, **DRAW** means the shoes have caught the flange. Press **V** to watch the 2.5 m slide centre the ship over five seconds. **LOCKED** holds the ship in the moving port. A contact interlock cuts thrust while the jaws hold the ship.
5. From the cab, click **ORBIT** again to release. This also works partway through the draw. The slide pushes out and lets go at 0.32 m/s. You retain orbital velocity. **Reset Scenario** in F3 resets the approach at L01’s current position.

The carriage fits the [same freight port](freight.md#standard-docking-ports) as the warehouses. The jaws can catch a radial offset of up to 1.25 m and an angular error of up to 6°. Approach at no more than 0.8 m/s with at most 0.24 m/s of transverse drift and 2°/s of relative rotation. A gentle unarmed or off-centre contact can bounce off the shoes. A hard strike can destroy the ship.

L01 and L02 orbit 12 km above the lunar reference sphere, half an orbit apart. One revolution takes about 36 minutes. Both stations are present on lunar flights. Within 500 m the docking instruments take over the main displays. This experiment covers mechanical docking and release. The shutters stay closed. Station interiors, freight transfer and guidance from the surface are future work.

## The company freighter

**The MF-10 starts at 0% throttle on both worlds.** New Game starts on Pad 01 with the engines armed. In the Warehouse demo, [taxi to the pad](freight.md#disconnect-and-taxi) and arm the engines first. Scroll up past the white hover mark and hold Space to lift off. If you command the main or lift engines at zero, the amber **THROTTLE 0** light stays on until you release the control or increase the setting. Landing preserves the throttle setting.

**Four short, higher beeps announce an amber warning.** Check **THROTTLE 0** if you asked for thrust, **PARK SET** if you tried to taxi against the brake, and **SINK RATE** if you are descending with the gear down. The oil panel also sounds the warning for **FILT** and **DOOR**. A steady warning stays quiet after the first burst. Setting the parking brake alone is silent.

Central Freight assigns the pilot the same 10 tonne multi-planet freighter for Dispatch 17 on the moon and the practice flight at Earth gravity. The work order on the phone identifies the model and owner.

The pilot sets thrust manually. The engines deliver the same force on both worlds. A placard above the engine monitor gives the approximate lift settings for a level ship at its reference mass. The **HOVER** reading and the white marks on the **SET** and **ACT** bars use the current mass and local gravity. The marks disappear if the ship needs more than full lift. Divide weight by maximum lift force to get the required fraction of full lift.

| World | Surface gravity | Printed setting at 10 tonnes | Level lift near the pad |
| --- | ---: | ---: | ---: |
| Moon | 0.16g | 13% | 12.8% |
| Practice planet | 1g | 80% | 80.0% |

For example, a ship with a gross mass of 11 tonnes would need 88% lift at 1g. The plate stays the same. Above 100% required lift, the ship cannot hover upright on its lift engines. On Dispatch 17, the ship gets lighter as it burns [fuel](fuel-cells.md). Practice flights have unlimited fuel and fixed mass.

## Engine ratings

**Use the main engine for acceleration and braking.** One second at full forward thrust adds about 54 m/s. Cancelling that change takes 4.4 seconds of full reverse thrust or 55 seconds on S alone. These figures assume steady thrust and exclude reverser travel and gravity along the flight path.

| Input | Engine | Force at 100% | Acceleration on the 10 tonne ship |
| --- | --- | ---: | ---: |
| W with reversers stowed | Main forward | 539.55 kN | 5.5g |
| W with reversers deployed | Main reverse | 122.625 kN | 1.25g |
| Space | Lift | 122.625 kN | 1.25g |
| S, A, D or Left Ctrl | Manoeuvring jet | 9.81 kN per axis | 0.1g |
| Shift and W, A, S or D | Pulsed jet | 1.962 kN average per axis | 0.02g average |

### Left armrest

**Press 4 and drag the orange grip up to increase throttle or down to reduce it.** The lever sets power for both main and lift engines. The wheel and minus / plus keys move the same lever. The orange pointer travels past five marks from idle to full power in 25% steps. The longer mark is halfway. With the power off, you can still read the pointer.

**Hold the trigger on the right stick to fire the main engine.** The other thrust controls travel with the left grip. The pilot’s fingers follow the controls when you use the keyboard. You can combine inputs, for example to keep lifting while you drag the throttle.

| Control | Keyboard | Action |
| --- | --- | --- |
| Right index trigger, MAIN | W | Fire the main engine in the selected direction |
| Thumb rocker, UP / DN | Space / Left Ctrl | Fire the lift engines or the downward jet |
| Index paddle, R | D | Strafe right |
| Middle paddle, L | A | Strafe left |
| Ring paddle, AFT | S | Fire the small aft jet |
| Pinky switch, FINE | Hold Shift | Pulse the horizontal jets, reduce steering input and slow the lever |
| Guarded red lever, REV | X | Drag up to deploy the [reversers](#braking-with-the-reversers) or down to stow them |

Release a trigger, paddle or rocker to stop the command. Click **FINE** once to keep fine control on. Click again to release it. Holding Shift also enables fine control for as long as you hold the key. While either is active, the trigger fires the small forward jet.

**Press 1 to look forward and watch ACT catch up to SET.** On the left dashboard display, amber **SET** follows the lever immediately. Green **ACT** shows the throttle mechanism’s position. The white line across each bar marks the power needed to hover with the ship level. The mechanism needs a running cell to advance.

**Set power early.** From idle at 10 tonnes, move the lever to 15% and hold lift on the moon. Expect liftoff after about 2.2 seconds. On Earth at 85%, allow about 3.2 seconds. To cut thrust quickly, release the trigger or rocker. Pulling the lever back while you hold either control leaves the engine pushing for several seconds.

In the cab, the compressor whirr rises with **ACT** even before you fire an engine. Listen for a second rise in pitch as thrust builds. Moving the throttle alone uses no fuel.

**Allow time for thrust to build and fade.** With the throttle settled, hold W or Space and watch **MAIN**, **REV** or **LIFT**. The engine keeps pushing briefly after release. Scrolling down with the key held takes longer because the throttle also has to move.

| Action | Time to complete 90% of the change |
| --- | ---: |
| Turn the throttle up | 2.53 s |
| Turn the throttle down | 2.08 s |
| Press W in forward or reverse | 0.56 s |
| Press Space | 0.23 s |
| Release W | 0.12 s |
| Release Space | 0.08 s |

The manoeuvring jets switch on or off within one simulation tick (8.3 ms), even at zero throttle. Hold Shift to pulse the horizontal jets at full power for one fifth of each tick. The gauge shows their average output. The downward jet stays at full power. RCS steering also works at zero throttle.

Independent engines can fire together. Each firing engine draws from the same fuel cell.

**Try the taxiway at night.** Choose Night with F3 at either lunar depot. The staggered blue lamps light the hull and shine through the windows as you taxi. Turn the cabin light off to see the shadows of the window frames move across the dash. Keep the ship clear of the posts and arms.

**Press V to watch the engines in flight.** Right-drag to see the ship from the side. The main and lift plumes grow and fade with delivered thrust. The small white jets vent opposite the force they apply. Strafe right to see both port jets fire. In RCS, yaw fires a pair at opposite corners. When you release the controls, the jets stop and the ship keeps turning.

## Oil warnings

**Check the MAIN and LIFT rows above the lift placard.** Each drive has its own electric pump, filter and two-litre reservoir. The instruments show oil pressure in bar and temperature in degrees Celsius. Arming THRUST powers the pumps before a burn. Isolating thrust removes pressure and extinguishes the pressure warnings.

| Lamp | What the instrument detected |
| --- | --- |
| OIL P | Pressure below 1.6 bar with the pump powered |
| FILT | More than 1.2 bar lost across the filter |
| HOT | Oil above 120 °C. This takes priority over FILT. |
| FAIL | Seized pump |
| DOOR | The service cover is off its seat |

**Investigate low pressure before a long burn.** Low oil level, a blocked filter, a worn pump and hot oil can all reduce pressure. A clean filter can clear FILT while the pressure remains low. A missing filter gives zero pressure and leaks oil. Low pressure or excess heat limits output. A seized or missing pump stops that drive. Main drive trouble affects both forward and reverse thrust. The small jets remain independent.

**Inspect the parts every ten hours of operation.** The [service hatches](freight.md#service-the-main-and-lift-drives) show total drive hours and the time each part has run. The clock counts delivered thrust, including reverse and spool-down. A hard burn uses more oil and loads the filter faster than a gentle burn. Hot, poorly lubricated pumps wear faster. Cooling restores viscosity but leaves the damage in place. Replacing a part leaves the drive hour meter alone.

The landing and reverse stop estimates use the power available now. A prolonged burn can worsen the fault during braking. The intervals, pressures and temperatures are prototype values for the MF-10.

## Lunar dust

**Expect less visibility when you land on loose soil.** The lift engines throw dust out from beneath each bell. A tilted main engine or a thrust reverser can also kick up dust if the exhaust strikes the ground. The amount depends on delivered thrust, nozzle angle, distance to the ground and the surface under each jet.

Each depot has a paved apron 88 m across. The landing circle is still 48 m across. The paving continues along the taxi lane to the dock. A thin layer of dust remains on these surfaces. The same burn here lifts about 30% as much dust as it does on loose ground. The extra paving leaves the landing and docking limits unchanged.

Look low across the apron to see the ship cast a shadow through the dust. After cutoff, the grains continue outwards and fall back in a few seconds. The ship can fly clear while the dust still obscures the pad.

For a night launch, turn on **HEAD** and **NAV**, then press **V** and orbit the camera to face the nose. Look from just above the ship to see the two beams cross the sheets of dust. Lower the camera into the plume to see the red and green lights on the engine pods through the dust. Once the grains settle, the lamps still light the ground but the beams disappear.

## Steering modes

**Look down to the right and click a label on the sloped panel just ahead of the stick.** The orange tab slides up for TAXI, to the middle for RCS or down for GIMBAL. The selector routes the mouse stick, arrow keys and Q/E. The readout below PARK repeats the selection. PARK holds the ship in place. THRUST arms the engines independently.

New Game starts in RCS. The Warehouse and Forklift demos start in TAXI. The selector stays there through takeoff unless you move it. Lunar Departure and Cold and Dark start in RCS. Press C to go from TAXI to RCS or to switch between RCS and GIMBAL. Press F1 to check the controls.

| Mode | Vertical stick or up / down | Horizontal stick or left / right | Q / E | When you can steer |
| --- | --- | --- | --- | --- |
| TAXI | Forward / reverse | Front wheels | Idle | On the ground. Release PARK to drive. |
| RCS | Pitch | Roll | Yaw | In flight with thrust armed and fuel available, even while coasting |
| GIMBAL | Pitch | Yaw | Roll | While the main or lift engines deliver thrust |

**Try GIMBAL on the pad.** Press V, select GIMBAL and hold Q. Look at the orange nozzle rims at the rear. One tilts up and the other tilts down. Release Q to centre them. The nozzles can move up to 5 degrees from centre in about an eighth of a second, with THRUST armed and the engines idle.

Set the throttle above the white hover mark and hold Space to lift off. Once clear of the pad, move the stick sideways to turn the nose. The two lift nozzles tilt in opposite directions. As you add forward thrust with W, the main nozzles turn together. Start with small inputs. The main engines can turn the ship much faster at high throttle. Deflecting a nozzle can also change your flight path.

**Look down and hold the left or right pedal to yaw in RCS or roll in GIMBAL.** Q and E press the same pedals. With THRUST isolated, hold the left pedal or Space to brake. The thumb rocker only commands thrust.

**Switch back to RCS to steer during a coast.** As the engines spool down, the gimbals lose authority. The jets never take over automatically. Centring the stick lets the nozzles return to neutral. Use opposite input to stop a turn. With THRUST isolated, WASD moves the stick in TAXI and Space applies the service brake. With THRUST armed, WASD and Space command thrust. The mouse and arrows still follow the selector.

## Braking with the reversers

**Keep the nose pointed along your flight path to brake in reverse.** With the nozzles centred, reverse thrust acts along the ship’s axis. It cannot cancel sideways drift, and it will accelerate you backwards if you keep burning after you stop.

1. Release W. Drag the red **REV** lever up or press X once. If thrust is still fading, **SPOOL DOWN** shows until the main engine stops. The reversers ignore X during a commanded burn or a change of direction.
2. Wait one second for **DEPLOYING** to change to **REV DEPLOYED**. In chase view, the striped edges of the two hinged buckets meet behind each nozzle. The lift engines and manoeuvring jets remain available. If you hold W during the change, the main engine fires as soon as the mechanism locks.
3. Hold W and watch the forward speed fall. The buckets direct exhaust forward above and below each engine. Release W before you overshoot. Use the small jets for final adjustments.
4. Release W and drag **REV** down or press X again. Once the engine stops, **RETRACTING** changes to **MAIN FWD** after one second.

At high speeds you can also turn the ship around and use full forward thrust to brake.

For a level turn from rest in RCS, hold Q for five seconds and then E for five seconds. The first burn builds yaw rate and the second cancels it. At 7.2 degrees per second squared, that turns the ship 180 degrees. Keep enough lift during the turn to stay clear of the ground.

## What the pilot feels

**The same thrust on the same mass gives the same felt g in free flight on either world.** The seat pushes the pilot along with the ship. Gravity accelerates the pilot and ship together. With the engines off in free fall, the pilot feels weightless even as the ship picks up speed.

Near the surface, full vertical lift gives the pilot 1.25g. Subtract local gravity to find the upward acceleration relative to the ground. That leaves 0.25g on the practice planet and 1.09g on the moon. When parked, the landing gear supports the ship and the meter reads local gravity. All g readings use 9.81 m/s² as the reference.

The pilot leans back under thrust and forward under braking. The upper body pivots at the hips, the neck keeps the gaze nearly level and the seat gives slightly on touchdown. The same model responds to turns and bumps in the forklift. A spring and damper settle the view after each manoeuvre. Seat motion does not affect the chase view.

**Press F to stand up, even in flight.** The harness releases and the chair stays turned towards the left aisle. Walking moves the pilot relative to the deck. The stick centres and the thrusters run down as they do when you let go. The ship keeps its momentum and can still crash. Stand beside the chair and press F to sit down. The chair swivels forward as you settle in.

The five-point harness engages as you settle into the seat. A negative load takes up about 19 mm of slack before the straps stiffen. Travel stops at 38 mm. Inverted free fall leaves the pilot weightless. Walking still uses the deck as the floor in free fall. Floating and falls inside the ship are future work.

## Loose drinks

**Hard braking can throw coffee across the instruments even if the cup stays in its holder.** Try `./run --transfer`. Press **X** to deploy the reversers and scroll to 100% throttle. Wait for **REV DEPLOYED** and the actual throttle to catch up. Look down to the left, release the right mouse button and hold **W** for two seconds. Watch the water tip towards the nose and the lid spin off the cup.

A sharp impact or sustained load towards the lip can break the seal. The cup empties in one splash. Coffee sticks where it lands, including on the inside of the windscreen. The instruments keep working. You cannot wipe the stains away or pick up the drinks yet. Choose **Reset Scenario** in F3 to repeat the transfer with a fresh cup.

**To shake the drinks loose**, start the transfer again and hold **Left Ctrl** for about a second. The rubber fingers hold through gentle manoeuvres, but the downward jet can pull the ship out from under both drinks. Tap **D** and watch them tumble after they hit the ceiling. Free fall alone leaves them in place.

## Pilot blackout

**Ease off if your peripheral vision starts to darken.** Sustained thrust builds strain. Lower thrust lets the pilot recover. The seat supports the pilot better under forward acceleration than under the same load along the head-to-foot axis. The model uses acceleration in the ship frame. Speed and gravitational acceleration in free fall do not cause blackout.

In the current tuning, a rested pilot at 5.5g forward starts to lose peripheral vision after 6.4 seconds and passes out after 16 seconds. A second burn before full recovery can cause an earlier blackout. These timings are gameplay estimates. The model does not predict individual medical limits or injuries.

During the six seconds of unconsciousness, the pilot releases the flight controls. Thrust fades and the ship coasts. Any rotation continues. The selected throttle stays where the pilot left it. Sight returns over the last two seconds. Held keys take effect again when the pilot wakes. The ground can arrive first.

## The first landing

**Land inside the 24 m radius of Pad 02 at North Ridge.** The ship’s centre instrument shows surface distance and bearing relative to the nose. Its scope shows the pad in amber and horizontal drift in green. The top of the scope is ahead of the ship. Look through the lower windows to check your position over the pad. After landing, [back into the dock](freight.md#back-into-a-dock) and unload. The job stays open until the receiver signs.

Hold Shift and scroll to set 13% for a slight upward acceleration with Space held on the moon. The same throttle setting also scales the main engine.

**Pad 02 starts 7.2 degrees to the right of the nose.** In RCS, use E to start turning right and Q to stop the turn. A 120 m blast wall stands 90 m beyond the pad centre. Its painted 02 marks the approach. The wall spans 600 m, so flying straight ahead can still put you into it.

Set 100% at launch, hold Space immediately for two seconds and then hold W for five seconds. The ship reaches about 893 km/h and uses about half the starting fuel. If you coast, you hit the wall about 13 seconds after the lift command.

**Balancing gravity will not stop a descent.** If you are falling at 10 m/s, you will keep falling at about 10 m/s. Apply more thrust to slow down. Reduce it again as you reach the pad.

**Land with the gear down and locked.** Check the gear after orbital starts and before landing. If the gear is up, drag the small wheel above **WIPE 1X** down at least two seconds before touchdown. Check for green lamps and **GEAR DOWN**. Contact with the gear up or moving counts as a crash even at low speed.

**Keep each wheel assembly within 3 m/s down and 2 m/s of skid at touchdown.** Keep tilt within 12 degrees. A level ship can still skid if you leave it yawing. Pitch or roll can drive one leg down too fast. Hitting a beacon or building in flight destroys the ship.

A straight approach with less than 0.08 rad/s of rotation and less than about 8 degrees of pitch allows up to 12 m/s of forward roll. The wheels retain that speed on contact. Brake or leave room to slow down. Backwards motion, a fast turn or a steeper approach counts the full horizontal speed as skid.

The prototype uses one clearance measurement to detect contact. It then checks the ship centre and four wheel assemblies against the local surface. Each assembly sits 4.34 m from the centreline and 1.7 m ahead of or behind the centre. The suspension models weight transfer and compression after contact. The pilot has a solid footwell between the two lower windows. Look past either pedal to see the ground.

## Controls

Press F1 to pause and check the controls. F1 or Esc closes help. Press Esc during flight to pause or return to the main menu. The simulation keeps running when you switch apps. All thrust directions are relative to the ship.

| Input | Action |
| --- | --- |
| W / S | Fire the main engine / use a small jet to thrust backward |
| X | Deploy or stow the thrust reversers with the main engine idle |
| A / D | Strafe left / right |
| Space / Left Ctrl | Thrust up / down |
| T | Undock or dock the work phone |
| Click the screen beside the right armrest | Use the [flight computer](#flight-computer) |
| Click a cockpit switch | Operate the switch |
| Hold left mouse button on a knob and drag up / down | Increase / decrease the setting |
| Hold left mouse button elsewhere and move vertically / horizontally | Pitch / roll in RCS, pitch / yaw in GIMBAL |
| Release the left button | Free the pointer and centre the stick |
| Arrow keys | Move the stick without the mouse |
| C | Select RCS from TAXI or toggle [RCS and GIMBAL](#steering-modes) |
| M | Switch between virtual stick and impulse mode |
| Q / E | Yaw in RCS, roll in GIMBAL |
| Scroll wheel or minus / plus | Change main and lift throttle by up to 5 percentage points per wheel event or 5 per keypress |
| Hold Shift | Use fine horizontal jets and 20% rotation input. Adjust throttle in 1 point steps |
| 1 / 2 / 3 / 4 | Look forward / at the overhead panel / at the flight computer / at the left armrest |
| Right-drag | Look around the cab or orbit the ship in chase view. Release to keep the angle |
| Hold right mouse button and scroll | Zoom between 1× and 3× without changing throttle |
| Tap right mouse button | Return to view 1 and normal zoom, even from chase view |
| V | Switch between the cockpit and chase views |
| Esc / F1 | Pause menu / show controls |
| F3 or backtick | Open or close the [developer lighting menu](#developer-lighting-menu) |
| F5 | Start a new lunar dispatch |

**Release W before switching off fine control.** While the panel reads **FINE**, W uses a small forward jet even with the reversers deployed. Leaving fine control with W held fires the main engine in its selected direction. Lift stays available at the selected throttle in both modes.

**Hold the left mouse button away from the switches to move the stick on the right armrest.** Try it on the pad to check the travel. In flight, hold the stick off centre to apply torque. Release the button to centre the stick. The pilot must apply opposite torque to stop the rotation.

Virtual stick mode ignores small movements across the main axis. For example, a 100 pixel pull with 12 pixels of sideways movement gives pure pitch. Between 12 and 28 pixels, the horizontal command comes in gradually. At 28 pixels and above, both axes respond fully. The grip and the small indicator on the engine panel show the filtered command.

Press M for impulse mode. Each mouse movement with the left button held gives a short steering command. In GIMBAL, nozzle travel and engine output limit the impulse. Move the mouse back to counter the rotation.

For future controller support, map hardware to three translation axes and three rotation axes.

## Developer lighting menu

**Press F3 or the backtick key in either ship view to change the sunlight.** Drag the time slider or choose Dawn, Noon, Dusk or Night. The slider covers a 24-hour solar day at the starting pad. Default restores the morning light at 06:40.

Select **Cycle** to run a full day in 60 seconds. The cycle continues when you close the menu. Select **Stop cycle** or choose a time to hold the sun still. Reset Scenario keeps the setting for the next attempt. F5 restores the default.

The sun moves across the sky while the moon and pads stay fixed. The new angle affects shadows, glare, sunlight in the cockpit and the temperature of the roof. Flight, fuel consumption and warning lights keep their normal timing. F3 shows just the reset control in the warehouse, with the phone raised or during a crash. Choose **Reset Scenario** to restart New Game at the cockpit doorway or Warehouse at the staff entrance. The forklift shortcut returns you to the truck.

At night, follow the blue approach lights to the pad. Warm lights mark hangar doors. The red lights at the corners of each tower flash every 1.5 seconds. The red lights along the top of the North Ridge blast wall stay on.

**To watch the shift at Central, look up and left from the seat on Pad 01 (`./run --pad`).** Find the tower with the flashing red lights. Hold the right mouse button and scroll up to zoom in. Two controllers work at the desks while a dispatcher moves between terminals. Both lunar towers are closed to the player.

## Practice weather

**Run `./run --practice` to fly through moving weather.** On a fresh start, look ahead and slightly right for a dark rain shaft under a towering cloud. Fly towards it or wait about 12 minutes on the pad for the shower to arrive. The cockpit darkens in the shadow before rain hits the glass.

- Set 100% throttle and hold Space to climb. Low stratus and ground fog can hide the surface. Scattered cumulus occupies roughly 1,050–3,450 m. Cumulonimbus towers can reach 12 km.
- Look for rippled altocumulus around 5 km and wispy cirrus around 12 km. Choose Dusk and look back to the left. High clouds can stay lit after the pad goes dark.
- Press **F3** to switch from **Dynamic** to **Clear**, **Rain** or **Fog**. Clear keeps the atmosphere. Rain forces a shower. Fog puts a low bank on the pad. **Reset Scenario** keeps the selected weather and solar time. Changing the sunlight leaves weather on simulation time.
- To test the blades, choose Rain on the pad and click **WIPE 1X**. Try the interval, medium and fast settings on the wiper knob. Rain fades out as you climb through the cloud base. The glass dries a few seconds after you leave a shower.

**Choose a wind strength in F3 to practise crosswind approaches.** Calm is the default. Breeze, Windy and Gale push the ship after lift-off. The menu shows the current wind speed in metres per second. Watch the drift indicator and counter the push with manoeuvring jets. Gusts strengthen near storms and fade out by 18 km. The setting controls the wind on the ship. The cloud layers keep moving in Calm.

Wind applies a sideways force. The flight model still omits general aerodynamic drag, icing and atmospheric heating.

## Cockpit switches

**Press 2 for the overhead panel.** The top row controls [startup and shutdown](ship-systems.md). The lower bank groups the six exterior lights on the left and **PARK**, **ORBIT** and **THRUST** under **SERVICES** on the right. Press **1** to see the gear lever and the **LOCKS**, **HATCH** and **STAIR** indicators beside **CAB**.

**Use the pointer to operate the MF-10.** Look at the switch, release the right button and click it. Press V to look over the ship from behind. The flight controls still work. Return to the cockpit to read the instruments or operate switches.

| Marking | What it does |
| --- | --- |
| TAXI / RCS / GIMBAL | [Select stick control](#steering-modes) of the wheel motors and steering, manoeuvring jets or engine nozzles |
| HEAD / FLOOD | Light the route ahead / illuminate the ground under and around the ship |
| WIPE 1X | Run the two windscreen wipers once |
| Wiper knob | Drag up or down through OFF, AUTO, MED and FAST, or click to cycle. AUTO waits four seconds between sweeps. The blades park after switch-off. |
| TINT | Drag up to cut glare or down to clear the glass. The amber digits show the setting from 0 to 100%. |
| GEAR | Hold the left button on the wheel above WIPE 1X and drag up or down. The lamps show green when locked down and amber in transit. Check the position below TINT. Weight on the gear prevents retraction. |
| CAB | Switch the interior lights on or off. The instruments have their own backlights. |
| HAZ | Flash the amber hazard lights |
| NAV | Switch on steady red port, green starboard and white tail lights |
| BCN / STRB | Switch the red beacon / white strobes on or off |
| − / + on the thermostat | Set cabin temperature between 16 and 28 °C. IN shows cabin temperature. OUT estimates the temperature of the roof skin in sunlight or shade. |
| OPEN / CLOSE beside the phone | Raise or lower the glovebox shutter |

Sunlight enters through the windows. The window frames and wipers cast shadows. Increase the tint to cut glare and reduce the light entering the cabin. The screens stay lit when the cabin lights are off. Near the surface, the ground reflects some of the light from the exterior lamps into the cabin.

The [28 V meter](ship-systems.md#accessory-power) shows how much current the equipment draws. Try switching on the headlights while parked.

## Flight computer

**Switch on AVION overhead to power the flight computer and instruments.** The computer keeps its route when switched off.

**Dispatch 17 starts with North Ridge 02 active.** Press **3** to look down at the screen beside the right armrest. Click the screen to change the route. Flight continues while you work. Tap the right button to look forward again.

During taxi, the upper display shows ground speed and distance along the lane. The main display shows [the lane and sill alignment](freight.md#back-into-a-dock). Select RCS and arm **THRUST** for departure. The flight director follows the active waypoint. The work phone keeps the original assignment.

Try adding a waypoint before North Ridge while parked at Central.

1. On **ROUTE**, select **N RIDGE** and tap **INS**.
2. On **DATA**, choose **EAST**. The draft now takes you east of the direct path before turning back towards Pad 02.
3. Check the distances and arrival instructions on **LEGS**. Return to **ROUTE** and tap **EXEC** to activate the draft or **UNDO** to discard it. The main instruments follow the active route throughout the edit.

Use **+ ADD WAYPOINT** to append a leg. To replace a waypoint, select its row, open **DATA** and choose another. **DEL** removes the selected row. **DIR** proposes flying straight to that waypoint and keeps the legs after it. Fill empty legs and remove adjacent duplicates before executing. Delete every leg and execute to turn off guidance.

The computer holds four legs. Pass within 24 m horizontally of East or West to advance. Land safely on a pad or taxi onto it and stop. A diversion leaves the work order unchanged. When you accept a return job, enter Central on the computer yourself. Practice starts without a route and has no North Ridge.

**NAV** selects the velocity readout. Surface mode gives right, up and forward motion relative to the local ground. Inertial mode shows velocity along fixed X, Y and Z axes centred on Home. On the lunar pad it includes the moon’s orbital velocity. The choice leaves the ship's motion, active route and ground instruments unchanged.

**PERF** shows the active speed and height targets, time to the waypoint at the current closing speed and an estimate of the distance and fuel to stop horizontally. The estimate assumes the nose points along the track and full reverse thrust starts as soon as the reversers deploy. Allow extra distance for engine response and lower throttle. The fuel figure excludes lift and steering.

### Seat-mounted HUD

**In New Game a transparent plate swings in from the right side of the chair when you sit down.** Look through it to see magenta gates along the route and a ring around the landing pad. A chevron inside the rim points towards a target beyond the edge.

The plate stays with the seat as you lean. The projector uses your eye position to keep each gate lined up with the ground. If the line from your eye to the gate misses the glass, the gate disappears. Turn the ship to bring the route back onto the display. You can look past the glass to see the rest of the cockpit. The plate folds away when you stand up.

In TAXI, amber arrows lead out to the pad. After touchdown, face away from the dock and reverse along the teal lane. Centre the moving tick between the two posts. The lane changes to amber for the last three metres. Check the dashboard for the gap to the buffers.

On the moon, press **F3** in the cockpit and select **SEAT HUD** to stow or deploy the display. Close the menu with **F3**. Reset Scenario restores the starting setting.

## Cockpit guidance

**Follow the magenta bars on the central horizon to correct your flight path.** The vertical bar calls for motion left or right. The horizontal bar calls for more or less climb. Aim to centre both on the amber nose symbol. The computer never moves the controls. On the motion scope, bring the green velocity arrow towards the magenta circle. Turning the nose alone leaves your drift unchanged.

The top row shows the reference, heading and active waypoint. White numbers show actual ground speed in m/s and altitude in metres. Magenta numbers below them show targets. **BRAKE** means you exceed the planned speed. On the pad approach, aim for zero drift and a gentle descent. Check the [landing limits](#the-first-landing) and gear before touchdown.

**Green arrows show motion. Amber marks on the ship show which engines are firing.** During reverse braking the arrow can still point forward. The top view shows the direction of travel over the surface relative to the nose. **GND** gives total ground speed. The figures beside the ship give forward or aft speed and left or right drift. The side view shows climb or descent and gear clearance. Speeds are in m/s.

The left panel shows [requested and actual throttle](#left-armrest), the hover setting and the selected thrust direction. The lower bars show the force each engine delivers as a percentage of its rating. With several manoeuvring jets firing, **JETS** shows the highest output. The bottom row shows felt g and stick deflection.

The central instrument shows heading, pitch, tilt and the local horizon. The instrument to its right shows angular rates. Hold the right mouse button and look around to see how the instruments sit in the cockpit.

**FUEL** shows the percentage of a full cell remaining. Dispatch 17 starts at 18%. A controlled flight can leave about 9% at touchdown. The gauge turns red at 5%. When the cell runs dry, all thrusters cut out. The ship keeps moving and rotating.

STOP M estimates how much height the ship needs to arrest its descent with upward thrust at the current setting and attitude. It includes throttle travel and lift buildup. It assumes you hold Space from now on, with no other engines firing, and treats mass, attitude, lift nozzle angles and local gravity as constant. A red reading means there is too little room to brake. Red dashes mean the selected lift or remaining fuel cannot stop the descent. Later, show predicted paths and burns. The pilot still flies each manoeuvre.

## The moon and practice planet

Dispatch 17 starts on a moon with a radius of 150 km and surface gravity of 0.16g. The two pads are 2 km apart along the surface. Each has its own local vertical. The planet in the sky is Home. The distance between the centres is 4,000 km. A lunar revolution takes about 7 hours 26 minutes.

**Watch ALT M as you cross a crater rim.** It shows how far the landing gear is above the ground beneath the centre of the ship. The climb rate measures motion away from the centre of the moon. You can lose clearance while climbing. The AR gates follow the terrain at each gate. Check the ground between them yourself.

The same craters, ridges and boulders appear on every flight. Halfway from Central to North Ridge, the basin east of the route drops more than 150 m below its western rim. Low sunlight casts the floor into shadow. Both depots sit on graded terraces that extend 110 m from the pads. A narrower strip supports the ends of the North Ridge blast wall.

The practice planet has a radius of 600 km and surface gravity of 9.81 m/s². Its high density gives the pilot familiar weight and a short climb to orbital speed. The practice sky fades from blue to black as the air thins. The moon remains airless.

Use metres, kilograms, seconds and double precision. Let R be the planet radius, g the surface gravity and **r** the displacement from the planet centre.

| Quantity | Calculation |
| --- | --- |
| Gravitational parameter μ | gR² |
| Local up | **r** divided by its length |
| Height of a point above the sphere | length(**r**) − R |
| Gravitational acceleration | −μ **r** / length(**r**)³ |

On the practice planet, choose Clear, climb to 1,400 m and look left for snow on the ridge. Climb above 3 km to see the lakes and coastline ahead. Forest cover varies with moisture, latitude and height. Low clouds build more readily on the windward side of mountain ranges.

The practice pad has a level approach for 4 km. Water supports the ship at sea level. On both worlds, touchdown and taxi use one ground height beneath the ship centre. Individual wheels do not yet follow uneven ground.

## Journey times and gravity

Aim for roughly 10–30 minutes of play on many transfers. Most jobs link the home planet, its moon and stations. A trip to a Mars-like planet should feel like a big contract.

At 1g, a ship that accelerates for 15 minutes and brakes for 15 minutes covers about 7,940 km between stationary endpoints in empty space. Actual routes depend on the motion of both endpoints, gravity and time spent on approach. Fly representative routes before choosing the final distances or adding time acceleration during cruise.

The [transfer model](architecture.md#flight-between-worlds) calculates the moon’s position and velocity from simulation time. Home stays at the origin. Neither surface spins yet.

When adding surface rotation, account for the velocity of the pad at touchdown. Test for sudden changes in acceleration and check that station orbits remain stable. Full N-body simulation and relativity are outside the first design.
