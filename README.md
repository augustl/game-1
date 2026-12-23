# Space trucking

**Run `./run` to take Dispatch 17 from Central to North Ridge.** The two bases are 2 km apart on an airless moon. Land on Pad 02 to keep your pilot clearance. A crash before delivery puts you on the ground crew in Bay 04.

## First flight

The work phone starts in the magnetic dock with the destination and range in view. Press **T** to pick it up. Use the mouse to read the **Work Order** and **Waybill**. Press **T** again to return it. The simulation keeps running.

Central Freight’s MF-10 starts on Pad 01 facing North Ridge with the throttle at 100%. The plate above the throttle lists level lift settings for a 10 tonne ship. The HOVER gauge accounts for local gravity and ship mass. **Space** fires the lift engines. **W** fires the 5.5g main engine. Sustained thrust can cause [pilot blackout](docs/flight.md#pilot-blackout). The ship keeps moving and rotating when you release the controls. The [flight guide](docs/flight.md) explains the instruments, braking and landing limits.

Press **H** for the controls of the vehicle you are in. **V** changes the view. **P** pauses or resumes. **R** resets the flight or the [forklift shift](docs/freight.md#bay-04). After a crash on the first job, **R** skips the impact log and takes you straight to the forklift. **F5** starts Dispatch 17 again.

To start in the warehouse, run `./run --forklift`. For the original single-pad flight test at Earth gravity, run `./run --practice`.

## Build and test

On macOS, install the Xcode command line tools and these Homebrew packages. The scripts build the targets before running them.

```sh
brew install cmake sdl3 glslang spirv-cross
./test
./run
```

Use `./test -V` to see the flight replay, display stall and freight test results. Headless tests need only a C++20 compiler, threads and CMake 3.21 or later. Use `./run --smoke` to exercise phone input, capture game views under `build/` and measure the time from simulated input to the return of the frame presentation call. The measurement excludes hardware input and screen response time.

The game uses SDL 3.4 or later. The macOS build uses Metal. Linux and Windows builds target Vulkan and require a Vulkan driver, SDL3 development files, CMake and glslang on the search path. Only macOS has been tested. For a native CMake build, run the following commands from the project root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Run the `playground` executable in the build directory or its `Release` subdirectory. Keep the build directory in place. The executable reads both compiled shaders from there.

## Where this is going

The full game will follow a small freight ship through one fictional solar system. Load the cargo, plan when to brake, dock the ship and find the person who can sign for delivery. This prototype covers the first flight and one loading task. You stay in the vehicle for each job. Progress lasts for one session.

## Design notes

- [Playable milestones](docs/roadmap.md) set a flight or job to complete at each stage.
- [Flight and world design](docs/flight.md) covers controls, gravity and journey times.
- [Fuel cell design](docs/fuel-cells.md) describes the planned fuel supply, manual cartridge changes and braking reserves.
- [Ship systems](docs/ship-systems.md) describes an optional cold and dark start.
- [Freight operations](docs/freight.md) follows a pallet from the warehouse to a signed receipt.
- [Engine architecture](docs/architecture.md) explains how to run physics independently of rendering and test cockpit decisions without a GPU.

See [project conventions](AGENTS.md) for writing and development guidance.
