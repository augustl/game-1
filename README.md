# Dock & Stock

[Play in your browser](https://game-1.crud.business/) · [Run locally](#browser-demo)

**[CC BY-NC-ND 4.0](LICENSE)** · © 2026 August Lilleaas. You may share unchanged copies for noncommercial purposes with attribution and make private, noncommercial modifications. The license does not permit commercial use or public distribution of adapted versions.

The [Creative Commons license](https://creativecommons.org/licenses/by-nc-nd/4.0/) covers the original code, shaders, game data, artwork and documentation in this repository. Third-party materials keep their own licenses, including the [MIT license for tomlc99](third_party/tomlc99/toml.h).

**Choose New Game, pick one of four looks, type a name and select Start Shift.** You start aboard a loaded MF-10 on Pad 01 at Central Freight. Walk forward with **W** until **F · SIT IN PILOT SEAT** appears. Press **F** to sit. The phone docks and the seat-mounted HUD swings into view.

**Scroll up three steps to 15% and hold Space to lift off.** Follow the [flight guidance](#first-flight) to North Ridge, 2 km away. Land on Pad 02, back into the receiving dock and [unload the pump](#unload-and-take-a-return-job). Scan the badge on the receiving desk to get paid. Run `./run --new-game` to skip character creation and use the default operator.

Choose **Demo / Test** in the bottom-left corner for experimental starts. Choose **Back** or press **Esc** to return. Click a button or use **Up**, **Down** and **Enter**. Each start creates a fresh session. Scenario flags such as `./run --forklift` and `./run --pad` skip the menu.

**Esc** pauses play. While using a training PC, **Esc** opens the school menu. Choose **EXIT PC** first to return to Dock & Stock. Choose **Resume** or press **Esc** again to continue. **Exit to main menu** discards the session, including your earnings. **F1** pauses play and shows the controls for your current activity. Press **F1** or **Esc** to close help.

The native game starts in borderless fullscreen. Press **F11** to switch to a resizable window and back. **Switching apps releases the controls and leaves the simulation running.** Press **Esc** before switching if you want to pause.

**Run `./run --maintenance` to troubleshoot a low oil pressure warning.** Check the two rows above the level lift placard. Press **F6** to start on the lift beside the main drive. Click the striped latch and try **TEST**. Right-drag to look down at the parts rack. The [service guide](docs/freight.md#service-the-main-and-lift-drives) covers the full repair.

**Run `./run --wash` to clean a dusty MF-10 in the [service lock](docs/freight.md#wash-the-mf-10).** Aim with the mouse. Hold the right button to foam the cargo door. Let it soak for two seconds, then hold the left button to rinse. Drive the lift with **WASD** and raise or lower it with **E/Q**. Press **V** to see the lift from outside.

**Try `./run --approach` for the last two minutes of a [lunar transfer](docs/flight.md#fly-between-worlds).** Leave the engines idle and watch the planet fill the windscreen. You will skim the clouds at about 9 km and climb back into space. Press **V** to look around the ship. For the whole 17-minute coast from the moon, run `./run --transfer`. Both starts give you full control and unlimited fuel.

**Run `./run --receiving` to start at the North Ridge dock.** The pump is aboard, the bridge is connected and you have 27 kg of fuel. Start with [unloading](#unload-and-take-a-return-job).

**Run `./run --orbit` to try [docking in lunar orbit](docs/flight.md#orbital-docking).** Press **2** and click **ORBIT**. Tap the right mouse button to look forward. Hold **S** until **CLOSE** reads about **+0.55 m/s**, then coast. Press **V** to watch the carriage catch the ship and pull it in. Click **ORBIT** again in the cab to release.

**Run `./run-web` to [play in a browser](#browser-demo).** Open <http://127.0.0.1:8742/> for the main menu or <http://127.0.0.1:8742/?start=pad> to fly straight away.

## Off Duty demo

**Off Duty is a separate residential prototype.** Choose **Demo / Test → Off Duty** or run `./run --quarters` to start in Flat 3C. There is no route to the warehouses. Jobs and licences stay in the session where you earned them.

Turn around to use the PC under the window. To explore Hab 03, walk up to the door and click **OPEN** on the right. Follow the painted arrows to Market or board the shuttle on the left. Press **F1** for local controls.

- [**Vector School**](docs/freight.md#vector-school) runs on the desk PC. Practise with the forklift or ship controls in a glowing grid world. Press **2** for the overhead switches and **1** to face forward. **Esc** opens the school menu. **RETRY** resets just the exercise. Click **EXIT PC** to leave the desk and check **LICENCE** on the phone.
- **Loop 01** runs between Homes and Market. Walk through the gates when the light turns green. Clear the doorway so the doors can close. The ride takes eight seconds. You can walk inside the car or check your phone. You can keep walking with the phone raised.
- **Hot Shift** heats pea soup or bean stew. Click your choice, wait for **TAKE MEAL** and click the tray with a free hand. Click the pack in your hand to eat. At home, click the teal mat under the window to put the pack down or pick it up. The machine holds six meals per session. There is no hunger meter.
- **Orbital Motors** displays a rotating model. Click **NEXT MODEL** to compare the PV-4 panel van, MF-10 day cab and MF-16 sleeper. The prices are examples. You cannot buy or lease a ship yet.
- **Load Board** shows sample waybills. Click **NEXT LOAD** to compare routes and pay.

## Try the work phone

**Press T to see the Ridge Water delivery in WMS Mobile.** The crew has already scanned the pump and confirmed pickup. The second task lists the delivery bin and receiver. Tap it to open the scanner.

You can walk with **WASD** and hold the right mouse button to look around while reading. Press **T** to put the phone away or bring it back. Click the **HOME** key below the screen to see your apps. Other flights start on the launcher. Try the stopwatch, call a depot or Home Freight, or open Wallet for your last four payments. Your current app stays open when you lower the phone.

**Open LICENCE to check your ratings.** Press **T** to return the phone to the vehicle dock. Dispatch 17 starts with Class C for surface flight and Class F for forklifts. Class C includes Class T for ground handling. After an opening crash you lose C but [keep T and F](docs/freight.md#driver-licence). You can still taxi the ship and drive the forklift. To regain C, use [Vector School](docs/freight.md#vector-school) at the **Operator Training** terminal on the wall behind the forklift.

**Open Store to download [Rush or Axle](docs/freight.md#premium-gig-apps).** Rush takes drivers with one signed delivery. Axle requires three. Book through the app and confirm pickup in WMS for extra pay. Downloads, accounts and receipts last until you reset or leave the session.

## From Bay 04 to Pad 01

**Choose Demo / Test → Warehouse or run `./run --warehouse` to load the pump yourself.** Start at the staff entrance and watch the phone boot into WMS Mobile.

1. Open the gig on your phone. Press **T** to lower it. Walk alongside either forklift with **WASD** and press **F** to sit. F07 is ready. To take F08, click the plug on its rear grille. Click its post to hang it up or click empty space to drop it.
2. Look for **A-2-03** on the right. On foot, tap **SCAN CRATE LABEL**, right-drag to aim at **SH-41001** and tap **READ CODE**. You can also scan at the ship. Use **W/S** to drive, **A/D** to steer and **E/Q** to raise and lower the forks. The address means row A, level 2, third position from the left as you face the row. Set the forks near **209 cm**, lift the pump clear, reverse out and lower it before turning. [Load Fleet 17](docs/freight.md#bay-04) through the bridge at the far end. Back the forks past the striped warehouse threshold, lower them and stop. Press **F** to get out.
3. Right-drag to look, then release and click the buttons beside the cargo opening. With the hatch open, step close to the pallet and click the striped yellow lever on its left. The jaws square the crate on the ball mat and lock over its base. Check for green flags on both sides. To report the pickup, tap **CONFIRM PICKUP** after a matching scan. Press **SHUT** under **HATCH**. When the shutter stops, click the yellow handle on its outside face to turn it to **LOCK**.
4. Stand clear and press **OPEN** under **AIRSTAIR**. Walk two metres past the top step. Look left and press **SHUT** under **AIRSTAIR**. Turn around and click the white handle on the door to lock it. Check for four green lamps on the aisle wall and press **DOCK**. Watch the bridge retract on the [BAY camera](docs/ship-systems.md#cargo-monitors).
5. Follow the left aisle to the front and turn right. Press **F** beside the pilot seat. The stick starts in **TAXI**. Check the bridge on the left monitor, then release **PARK** overhead. Hold the left mouse button and push the stick forward. Steer left or right to follow the yellow line. **WASD** and the arrows also move the stick. Brake with **Space**. If **PARK SET** lights up amber as you try to move, release the parking brake.
6. Stop near the centre of Pad 01 and set **PARK**. Select **RCS** ahead of the stick and arm **THRUST** overhead. See the [departure guide](docs/freight.md#disconnect-and-taxi) for the bridge controls and how to back in at North Ridge.

## First flight

**New Game starts on Pad 01 with RCS selected and THRUST armed.** Run `./run --pad` to start already seated. You have 18% fuel and a blast wall behind Pad 02. The centre instrument switches to [landing guidance](docs/flight.md#landing-display) on final approach. The docked work phone shows the assigned job. Press **T** to pick it up. Read the two tasks and tap the one you want to scan. Press **T** again to return it. The simulation keeps running.

**Listen for four short beeps when an amber warning appears.** Check the panel for **THROTTLE 0**, **PARK SET** or **SINK RATE**. Lower beeps speed up as you descend over a pad or reverse towards the dock.

**Choose Demo / Test → Cold and Dark or run `./run --cold` to [start the ship yourself](docs/ship-systems.md).** Press **2**. Switch on **BATT**, **FEED** and **COOL**. Once both pump readings turn green, hold **START** until **RUN**. Switch on **AVION** and arm **THRUST**. Press **1** to look forward.

**To see [lunar dust](docs/flight.md#lunar-dust), press V and drag the mouse up with the right button held to lower the camera.** Hold Space at 20% throttle for a few seconds. Look toward the low sun through the plume. For a night flight, press **2**, turn on **HEAD** and **FLOOD** and select Night with F3.

**The route follows a valley between two graded depots.** Halfway to North Ridge, look right for a deep impact basin. Press **V** and right-drag to see the rim. **ALT M** shows clearance over the [local terrain](docs/flight.md#the-moon-and-practice-planet). It drops as you approach rising ground, even in level flight.

**Press 4 to see the throttle on the left armrest.** Drag the orange grip up from 0% to 15% and hold **UP** on the thumb rocker to leave Pad 01. You can also scroll up three steps and hold **Space**. Press **1** to look forward. Watch **ACT** catch up to **SET** on the left dashboard display. The white line on each bar marks the setting for level hover. From idle, expect about two seconds before liftoff. On the practice planet, start at 85% and allow about three seconds. The throttle controls the main and lift engines. Manoeuvring jets work even at zero throttle.

**W** pulls the main trigger on the right stick. Thrust builds over a fraction of a second and fades briefly after release. To brake with the nose still pointing at North Ridge, release W, press **X** and wait for **REV DEPLOYED**. Hold **W** to apply reverse thrust. Release W and press X again to restore forward thrust. **S** always fires a small manoeuvring jet.

**In the pilot seat, press 1 to look forward, 2 for the overhead panel, 3 for the flight computer or 4 for the [throttle grip and reverse lever](docs/flight.md#left-armrest).** A quick right-click returns to the forward view at normal zoom, even from the chase camera.

**Right-drag to look around either cab. Scroll while holding the right button to zoom.** Release to keep the view and free the pointer. The arrow changes to a pointing glove over controls you can click. In the forklift, tap the right button to ease back to the normal view. Look below the instrument bank to see the pad through the two lower windows.

**Dispatch 17 already has a route to Pad 02.** The magenta bars on the horizon guide your flight path. White numbers show ground speed and altitude, with targets in magenta below them. You fly every manoeuvre. Press **3** to look down at the [flight computer](docs/flight.md#flight-computer). New Game enables the [seat-mounted HUD](docs/flight.md#seat-mounted-hud). Press **F3** in the cockpit to fold it away.

Click the [cockpit switches](docs/flight.md#cockpit-switches) and drag the knobs vertically. In flight, drag the small wheel above **WIPE 1X** up or down to move the landing gear. Hold the left mouse button elsewhere to pitch and roll in **RCS**. The [selector ahead of the stick](docs/flight.md#steering-modes) has three positions. **TAXI** drives and steers the wheels. **C** switches between the two flight settings. In **GIMBAL**, the stick controls pitch and yaw. Switch back to RCS to steer while coasting. The ship keeps moving and rotating when you release the controls. Sustained thrust can cause [pilot blackout](docs/flight.md#pilot-blackout). The [flight guide](docs/flight.md) explains the instruments, braking and landing limits.

Right-drag down to see your boots on foot or your hands at the controls. **F** moves you into or out of a seat. The ship keeps moving if you stand up during taxi or flight. **T** raises or lowers the phone. Press **F1** for the current controls. **V** switches between the cab and chase views in both vehicles. **Esc** pauses or resumes.

**Open F3 and click RESET SCENARIO to repeat the start.** New Game returns you to the cockpit doorway. Warehouse returns you to the staff entrance. You keep your licence and training results. **F5** keeps your character and starts Dispatch 17 with fresh ratings, or restarts Off Duty in the residential demo. Resets discard the current shift and its earnings.

Press **F3** or the backtick key to open the [developer menu](docs/flight.md#developer-lighting-menu). Choose **Night** to try the approach in the dark or **Cycle** to preview a full day in 60 seconds. Flight continues at normal speed.

`./run --forklift` skips the staff entrance and truck pool. You start in a forklift with the pump on the floor straight ahead. You can board the ship and fly. For an Earth-like world with unlimited fuel, run `./run --practice`. Press **F3** to switch between **Dynamic** weather, **Clear**, **Rain** and **Fog**. Choose a wind strength from Calm to Gale. Fly past the snow-covered ridge, test the wipers in a shower or [climb through the clouds](docs/flight.md#practice-weather) into space.

**Every warehouse pallet is fair game.** Run `./run --forklift` and look left of the pump for the [compressed gas rack](docs/freight.md#side-lane-stock). Scan it, load it or see what happens when you hit it with raised forks. The phone keeps Dispatch open while you take other jobs.

**Hold Shift to crawl up to a pallet.** Scroll to set the forklift’s travel speed limit. The green mark on the speedometer shows the limit and turns amber while you hold Shift. Start braking earlier with a raised load.

**Try [tipping the forklift](docs/freight.md#forklift-stability).** Pick up the iron ballast with the forks only partway in. Watch the rear wheels in **V** and lower the load with **Q** to regain steering. For a sideways roll, take a tight turn at speed with the pump raised high.

**Try `./run --forklift` to hear the warehouse.** The electric motor changes pitch as you drive. Raise the forks with **E** to hear the pump and lower them with **Q** to hear the return valve. After setting a pallet on the ship, lift the forks slightly off the deck before reversing to avoid scraping it.

**With the local sound pack installed, listen for the ship as you approach it in the warehouse.** The hum carries through the open doors and fades as you drive away. Each button clicks at its position on the panel. Hold **SHUT** until the motor stops, then let go to hear the button spring back.

**Press V during a burn to hear the difference between the cab and chase views.** The pilot hears the machinery through the hull even in vacuum. The lunar chase view is silent. On the practice planet, exhaust and wind fade as the air thins. Release **W** and press **X** to hear the turbine coast down, the hydraulics move and the reversers lock.

## Unload and take a return job

**At North Ridge, point west, stop and isolate THRUST.** Select **TAXI**, release **PARK** and [reverse along the yellow line](docs/freight.md#back-into-a-dock). The dashboard lights **DOCK RDY** as soon as the **BAY** camera has a picture. Stop and set **PARK**. Press **F**, walk down the left aisle and press **DOCK** on the wall to your right. Wait for **DOCKED**. The `--receiving` shortcut starts here.

1. Click the white handle on the airstair to unlock it. Press **OPEN** under **AIRSTAIR** and step down. Unlock the hatch with its yellow handle outside and press **OPEN** under **HATCH**. Click the striped lever beside the pallet to release the load.
2. If you still need to scan the pump, face its label. Press **T**, tap **SCAN CRATE LABEL**, right-drag to aim and tap **READ CODE**. Check the match. You can also scan before loading or after unloading. After a match, **CONFIRM PICKUP** on the work order records your report.
3. Put the phone away. Use **F** beside F12 in the lane. F13 is on charge by **LIFT SERVICE**. Raise the empty forks to about **117 cm**, drive into the pallet pockets, lift and reverse. [Set the pallet down](docs/freight.md#unload-and-get-paid) in the teal **IN-01** bin.
4. Face the ship and find **RECEIVING** on your right. Tap **SCAN DESK BADGE**, aim at **M. Dahl’s barcode** on the counter and tap **READ CODE**. Check the signed receipt for **360 credits**. Tap **GIGS** to take a valve block, a carton of core samples or both to Central.
5. [Exchange the fuel cell](docs/fuel-cells.md#exchange-a-cartridge) if needed. Pick and scan the return load. If you changed the cell, return to the pilot seat and hold **START** overhead until **RUN**. Set **CENTRAL 01** on the [flight computer](docs/flight.md#flight-computer) yourself. The dock reads your licence only.
6. At Central, deliver the freight and scan **S. Ito’s desk badge** once per order. Open **GIGS** again for a [new shipment](docs/freight.md#choose-a-return-load) from the same bin or tray back to North Ridge. Each trip has its own waybill and pay.

## Edit the opening shift

Edit [the shift file](data/shift.toml) and relaunch the game to change the freight order, return listings, pay, starting fuel or tower staffing. The game reads the file once at startup. Reset and F5 reuse the loaded shift. See [world and content](docs/architecture.md#world-and-content) for the available locations and limits.

## Build and test

On macOS, install the Xcode command line tools and these Homebrew packages. The scripts build the targets before running them.

```sh
brew install cmake sdl3 glslang spirv-cross
./test
./run
```

Run [`./lint`](lint) to check C++ changes against the [C++ subset](docs/cpp-subset.md). This separate check needs Python 3 and clang-tidy from LLVM 23 (`brew install llvm@23` on macOS).

Flight audio is optional. The prototype FLAC files in `assets/audio/` stay out of Git. To hear them, install FFmpeg (`brew install ffmpeg` on macOS) and run `./run` in the checkout that holds the files. The build converts each changed clip to 48 kHz stereo PCM under `build/audio/`. The forklift and warehouse sounds work without FFmpeg or the local recordings.

In T3 Code, import **Copy local assets** from [t3.json](t3.json) once per project. Before the agent starts in a new worktree, the script uses `rsync` to copy untracked files under `assets/` from the project root, including ignored files. Run it again in an existing worktree to fill in missing files. It leaves existing files alone.

Run `./run --player-smoke` to check the driver in both seats and on foot. Compare the view through the windscreen in `build/pilot-glass.png` with the forklift views in `build/driver-*.png`.

Run `./run --drinks-smoke` to capture [a coffee spill under reverse thrust](docs/flight.md#loose-drinks). Compare the waterline, flying lid and stains from the seat and aisle in `build/drinks-*.png`.

Run `./run --cold-smoke` to start from battery power, lift off and move the gear lever both ways. Inspect the panels in `build/cold-*.png`.

Run `./run --central-smoke` to capture the flat, concourse, shuttle, shops and exterior in `build/central-*.png`. Check the end of the concourse in `central-market.png` and the warehouse training terminal in `central-terminal.png` and `central-school.png`. The same run checks the overhead switches and nested pause menus and captures all seven exercises in `build/school-*.png`.

Run `./run --menu-smoke` to check scenario selection, pause and help. Inspect the title, pause and control reference screens in `build/menu*.png`.

Run `./run --transfer-smoke` to capture the lunar departure, both sides of the change of origin, cruise, atmosphere and low pass under `build/transfer-*.png`.

Run `./run --orbit-smoke` to capture the instruments, approach, capture stroke and release under `build/orbit-*.png`.

Run `./run --freight-smoke` to capture the work phone, receiving desk and side lanes. Check the launcher, relay call, downloads and broker screens in `build/phone-*.png`. Compare the gas rack before impact, during the leak and after it empties in `build/stock-*.png`.

Run `./run --dust-smoke` to compare liftoff on the apron and on loose soil. Check the headlight beams, then compare touchdown and settling at North Ridge. The script writes `build/dust-*.png` and measures chase view frame time.

Run `./run --lunar-bench` to measure rendering time in the forklift, cargo aisle, cockpit and lunar chase views. It uses a hidden window at the same size and pixel density as `./run`, with vertical sync off. Compare runs at the same output size with other GPU workloads idle. Each result averages 30 frames after warmup. The parked cockpit views can reuse the cabin image. The pans change the camera every frame to measure a full redraw. The last two views cover the flying coffee and the stained cockpit. It excludes simulation, scene preparation and first-use shader compilation.

Run `./run --weather-smoke` to capture practice weather from the pad to orbit under `build/`. It also checks the sharpness and movement of a snowy ridge during a slow camera pan. Use `./test -V` to see the content, flight replay, display stall, freight and audio test results. The replays expect the shipped Dispatch 17 settings. Headless tests need C99 and C++20 compilers, threads and CMake 3.21 or later. The repository includes the [TOML reader](third_party/tomlc99/toml.c).

Use `./run --smoke` to test mouse capture, cockpit switches and phone input in a hidden 1280 × 720 window. The test saves views under `build/` and measures the time from simulated input to the return of the frame presentation call. The measurement excludes hardware input and screen response time.

### Browser demo

**Run [`./run-web`](run-web), open <http://127.0.0.1:8742/> and select Play to download the game.** Use a desktop browser with WebGL 2, floating-point colour buffers, a mouse, a keyboard and a landscape display. Choose **New Game**, create a character and select **Start Shift**. Press **F1** for controls. **Esc** pauses the game. Reloading returns to the title page and discards the current shift.

Install CMake, glslang and SPIRV-Cross on the build machine. Activate the [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html) in your shell. We tested SDK 7.0.5. The first build downloads SDL 3. The script also recognises an SDK installed and activated in `build-web/emsdk`.

Add `?start=pad` to the URL for [first flight](#first-flight). Other starts use the same names as the native options without the leading dashes, including `cold`, `receiving`, `orbit`, `practice`, `approach`, `transfer`, `maintenance` and `wash`.

The title page cycles through two stills [captured in-engine](docs/rendering.md#refresh-the-title-page). **Play** starts the download, then the game shows the same loading stages as the native build. If the [local sound pack](#build-and-test) is present, it downloads the effects during **AUDIO**. Click the game or press a key to enable sound if the browser blocks autoplay. The forklift and warehouse sounds work even without the pack.

Run `./run-web --build-only` to build the static files in `build-web/demo/`. Serve that directory over HTTP or HTTPS. Rebuild after editing the shift file or shaders. The [browser renderer](docs/architecture.md#browser-rendering) uses the same simulation and scene data as the native game.

### Publish a playtest

**Run [`./deploy-web`](deploy-web) to publish the current checkout at `game-1.crud.business`.** It builds locally and uploads only `build-web/demo/` to Cloudflare Workers Static Assets. The build includes uncommitted edits and publishes any of the 14 named FLAC effects present in `assets/audio/`. The generated files stay out of Git.

The [packaging step](web/package.cmake) puts a hash of each asset’s contents in its filename. Browsers revalidate the title page and can reuse unchanged assets for a year. Each upload includes only the current files. If a tab was open during a deployment and Play fails, reload the page.

Install the Cloudflare CLI (`cf`, tested with 1.4.0) and set up the `crudbusiness` profile with access to Workers and the `crud.business` zone. The script selects this profile for each deploy, so you can leave another profile active. The [Cloudflare configuration](cloudflare.config.ts) sets the Worker name and domain.

1. Run `./deploy-web --dry-run` to build and check the asset directory without publishing.
2. Run `./deploy-web` to create or update the `game-1` Worker and attach the custom domain. Cloudflare manages DNS and TLS for the hostname.
3. Open `https://game-1.crud.business/?start=pad` and select **Play**. Press **V** to check the chase view and **T** to open the work phone.

### Check Vulkan on a Mac

**Use Metal during development.** Run the smoke test for the area you changed or use `./run --render-smoke` for the full set of native captures in `build/visual/metal/`.

**Run `./test-vulkan` before shipping or when investigating a Vulkan issue.** Start Docker Desktop first. The script renders the same views with Metal on the Mac and Vulkan in a Linux container. The first run downloads the build tools and compiles the shaders. Later runs reuse the Docker image and the build in `build-vulkan/`.

Open `build/visual/comparison.png` to see Metal on the left and Vulkan on the right. The check fails on low contrast or large colour differences across a frame. It averages 8 × 8 pixel blocks to tolerate small driver differences. Check the full-size images under `build/visual/` for fine details or errors shared by both builds.

The container uses Mesa Lavapipe to run Vulkan on the CPU. Compiling and rendering the scenes can take several minutes. This checks the Linux shader and draw paths without a frame rate requirement. It cannot verify hardware drivers or Windows.

### Native build

The game uses SDL 3.4 or later. The macOS build uses Metal. Linux and Windows builds target Vulkan and require a Vulkan driver, SDL3 development files, CMake and glslang on the search path. For a native CMake build, run the following commands from the project root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Run the `playground` executable in the build directory or its `Release` subdirectory. Keep the build directory in place. The executable reads the compiled shaders from there.

## Where this is going

**Next, make the shift resumable.** The two depots, three orders and credits last for one run. There are no saves, restocking or purchases yet.

## Design notes

- [Core game design rules](docs/game-design.md) explain how the player can leave a job open, change course and operate the same equipment from any start.
- [Playable milestones](docs/roadmap.md) set a flight or job to complete at each stage.
- [Flight and world design](docs/flight.md) covers controls, gravity and journey times.
- [Fuel cells](docs/fuel-cells.md) covers the opening fuel allowance and manual cartridge changes.
- [Ship systems](docs/ship-systems.md) describes an optional cold and dark start.
- [Freight operations](docs/freight.md) follows a pallet from the warehouse to a signed receipt.
- [Engine architecture](docs/architecture.md) explains how to run physics independently of rendering and test cockpit decisions without a GPU.
- [Renderer notes](docs/rendering.md) trace each view through the shaders and explain how to measure and debug a change.

See [project conventions](AGENTS.md) for writing and development guidance.
