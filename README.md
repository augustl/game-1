# Space trucking

**Run `./run` to fly the first prototype.** Take off from Pad 01 on an airless planet, fly a few kilometres and try to land again. You control all six axes. There is no flight assistance.

## First flight

1. Leave thrust at 100%. Tap **Space** briefly for a small hop. The ship should settle back on the pad. Press **R** to reset after a crash.
2. Hold **Space** for about two seconds and release it. The ship rises about 6 metres before it falls back. Watch **ALT** on the left and vertical speed (**V/S**) on the right.
3. Press **Space** again as the altitude approaches **STOP DIST**. Start a little early to allow for reaction time. Release thrust as the descent slows. Aim for less than 3 m/s down, 2 m/s sideways and 12 degrees of tilt at touchdown.
4. Press **V** for the downward view. On the bottom scope, the amber circle shows the pad and the green line shows drift. The top of the scope is ahead of the ship. Hold **Shift** while using **W A S D** for small corrections. Release **W** before releasing **Shift** to avoid firing the main engine.

**W fires the 5.5g main engine.** Reverse thrust gives only 0.1g. For a fast stop, turn the ship around and use **W** again. The white mark on the thrust gauge indicates the 80% setting that roughly balances gravity with **Space** held and the ship level.

Press **H** for the controls. **P** pauses or resumes. Click to steer with the mouse. **Esc** releases it. The [flight guide](docs/flight.md#controls) covers both mouse modes.

## Build and test

On macOS, install the Xcode command line tools and these Homebrew packages. The scripts build the targets before running them.

```sh
brew install cmake sdl3 glslang spirv-cross
./test
./run
```

Use `./test -V` to see the flight replay and display stall results. Headless tests need only a C++20 compiler, threads and CMake 3.21 or later. Use `./run --smoke` to capture five views under `build/` and measure the time from simulated input to the return of the frame presentation call. The measurement excludes hardware input and screen response time.

The game uses SDL 3.4 or later. The macOS build uses Metal. Linux and Windows builds target Vulkan and require a Vulkan driver, SDL3 development files, CMake and glslang on the search path. Only macOS has been tested. For a native CMake build, run the following commands from the project root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Run the `playground` executable in the build directory or its `Release` subdirectory. Keep the build directory in place. The executable reads its compiled planet shader from there.

## Where this is going

The full game will follow a small freight ship through one fictional solar system. Load the cargo, plan when to brake, dock the ship and find the person who can sign for delivery. For now the pilot stays in the seat and the planet is stationary.

## Design notes

- [Playable milestones](docs/roadmap.md) set a flight or job to complete at each stage.
- [Flight and world design](docs/flight.md) covers controls, gravity and journey times.
- [Ship systems](docs/ship-systems.md) describes an optional cold and dark start.
- [Freight operations](docs/freight.md) follows a pallet from the warehouse to a signed receipt.
- [Engine architecture](docs/architecture.md) explains how to run physics independently of rendering and test cockpit decisions without a GPU.

See [project conventions](AGENTS.md) for writing and development guidance.
