# Dock & Stock

**Run `./run` to take Dispatch 17 from Central to North Ridge.** Pad 02 is 2 km away, slightly to your right. You have 18% fuel and a blast wall behind the landing pad. Land safely to keep your pilot clearance. A crash before delivery puts you on the ground crew in Bay 04.

## First flight

The work phone starts in the magnetic dock with the destination and range in view. Press **T** to pick it up. Use the mouse to read the **Work Order** and **Waybill**. Press **T** again to return it. The simulation keeps running.

**The MF-10 starts at 0% throttle.** Scroll up to 15% and hold **Space** to lift off from Pad 01. Watch **ACT** catch up to **SET**. The white mark shows how much lift you need to hover. On the practice planet, start at 85% instead. The throttle controls the main and lift engines. Manoeuvring jets work even at zero throttle.

**W** fires the main engine. Thrust builds over a fraction of a second and fades briefly after release. To brake with the nose still pointing at North Ridge, release W, press **X** and wait for **REV DEPLOYED**. Hold **W** to apply reverse thrust. Release W and press X again to restore forward thrust. **S** always fires a small manoeuvring jet.

**Right-drag to look around either cab. Scroll while holding the right button to zoom.** Release to keep the view and free the pointer. Tap the right button to ease back to the normal view. Look below the instrument bank to see the pad through the two lower windows.

Click the [cockpit switches](docs/flight.md#cockpit-switches) and drag the knobs vertically. Hold the left mouse button elsewhere to pitch and roll in **RCS**. Press **C** or click the [RCS / GIMBAL rocker](docs/flight.md#steering-modes) beside the 28 V meter to steer with the main and lift engines. In **GIMBAL**, the stick controls pitch and yaw. Switch back to RCS to steer while coasting. The ship keeps moving and rotating when you release the controls. Sustained thrust can cause [pilot blackout](docs/flight.md#pilot-blackout). The [flight guide](docs/flight.md) explains the instruments, braking and landing limits.

Press **H** for the controls of the vehicle you are in. **V** switches between the cab and chase views in both vehicles. **P** pauses or resumes. **R** resets the flight or the [forklift shift](docs/freight.md#bay-04). After a crash on the first job, **R** skips the impact log and takes you straight to the forklift. **F5** starts Dispatch 17 again.

Press **F3** or the backtick key in either ship view to open the [developer lighting menu](docs/flight.md#developer-lighting-menu). Choose **Night** to try the approach in the dark or **Cycle** to preview a full day in 60 seconds. Flight continues at normal speed.

To start in the warehouse, run `./run --forklift`. For an Earth-like world with unlimited fuel, run `./run --practice`. Press **F3** to switch between **Dynamic** weather, **Clear**, **Rain** and **Fog**. Choose a wind strength from Calm to Gale. Fly past the snow-covered ridge, test the wipers in a shower or [climb through the clouds](docs/flight.md#practice-weather) into space.

**Press V during a burn to hear the difference between the cab and chase views.** With the local sound pack installed, the pilot hears the machinery through the hull even in vacuum. The lunar chase view is silent. On the practice planet, exhaust and wind fade as the air thins. Release **W** and press **X** to hear the turbine coast down, the hydraulics move and the reversers lock.

## Build and test

On macOS, install the Xcode command line tools and these Homebrew packages. The scripts build the targets before running them.

```sh
brew install cmake sdl3 glslang spirv-cross
./test
./run
```

Flight audio is optional. The prototype FLAC files in `assets/audio/` stay out of Git. To hear them, install FFmpeg (`brew install ffmpeg` on macOS) and run `./run` in the checkout that holds the files. The build converts each changed clip to 48 kHz stereo PCM under `build/audio/`. A fresh clone runs silently.

In T3 Code, import **Copy local assets** from [t3.json](t3.json) once per project. Before the agent starts in a new worktree, the script uses `rsync` to copy untracked files under `assets/` from the project root, including ignored files. Run it again in an existing worktree to fill in missing files. It leaves existing files alone.

Run `./run --weather-smoke` to capture practice weather from the pad to orbit under `build/`. It also checks the sharpness and movement of a snowy ridge during a slow camera pan. Use `./test -V` to see the flight replay, display stall, freight and audio test results. Headless tests need only a C++20 compiler, threads and CMake 3.21 or later. Use `./run --smoke` to exercise mouse capture, cockpit switches and phone input, capture game views under `build/` and measure the time from simulated input to the return of the frame presentation call. The measurement excludes hardware input and screen response time.

The game uses SDL 3.4 or later. The macOS build uses Metal. Linux and Windows builds target Vulkan and require a Vulkan driver, SDL3 development files, CMake and glslang on the search path. Only macOS has been tested. For a native CMake build, run the following commands from the project root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Run the `playground` executable in the build directory or its `Release` subdirectory. Keep the build directory in place. The executable reads the compiled shaders from there.

## Where this is going

**Next, walk between the parked ship and the forklift.** The goal is to load one pallet, fly it to North Ridge, unload it and collect a signed receipt before taking freight into orbit. Today the flight and loading task are separate. You stay in the vehicle for each job. Progress lasts for one session.

## Design notes

- [Playable milestones](docs/roadmap.md) set a flight or job to complete at each stage.
- [Flight and world design](docs/flight.md) covers controls, gravity and journey times.
- [Fuel cells](docs/fuel-cells.md) covers the opening fuel allowance and plans for manual cartridge changes.
- [Ship systems](docs/ship-systems.md) describes an optional cold and dark start.
- [Freight operations](docs/freight.md) follows a pallet from the warehouse to a signed receipt.
- [Engine architecture](docs/architecture.md) explains how to run physics independently of rendering and test cockpit decisions without a GPU.

See [project conventions](AGENTS.md) for writing and development guidance.
